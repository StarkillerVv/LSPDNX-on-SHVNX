# Damage-Model Source Read — the real bullet-damage computation, and the Deadly Weapons probe redesigned on paper (2026-10-29)

**Paper only.** This report reads the game's own source; it builds
nothing, probes nothing, and edits nothing in the LSPDNX tree. The
frozen candidate `9a992f69` and the unreviewed candidate `dc2eb6f0`
are unaffected. The Deadly Weapons damage model remains
**research-gated** pending StarkillerVv's ruling on the redesign in
§§4–5.

**Subject of the read.** The damage model from
`docs/DEADLY-WEAPONS-PREP.md` §2 (SuperPyroManiac's Deadly Weapons
4.0.1.0, defaults as ported): everyone 200 HP, the player dies at
100; fixed damage per hit by body part × armour (player torso
40/10, head 200, limbs 25; NPC torso 67/25, limbs 50); weapon-type
multipliers on top (rifle ×1.5, shotgun ×2, sniper ×2, pistol/SMG
×1, per-weapon table); a ±15 randomizer; scope = the player plus
LSPDNX cops and suspects, the ambient world untouched. The prep
gated implementation behind a hardware **discovery spike**, because
how the engine computes damage — and whether a plugin can observe
hits well enough to re-apply a different model — was unknown. This
read settles the first half from source and re-scopes the spike to
what only hardware can settle.

**Ground truth.** The GTA V build 2699 source tree at
`~/workspace/gtav-source/GTAV Source/src/dev_ng/` (read-only for
this pass). All game citations below are paths inside that tree.
The LSPDNX tree's 48-file `src/` manifest was hashed before and
after this read and is byte-identical; the only files written are
this report and its root copy.

**One boundary stated up front:** the source tree contains the
damage *code* and the *schemas with their default values* for
every data field the code reads. It does **not** contain the
shipped per-weapon data (no weapons metadata exists in the tree —
the only `WEAPONS.XML` present is an audio-prototype mock). Every
place this report says "per-weapon data" or "per-model data", the
mechanism and the schema default are source fact; the value the
Switch build actually ships is a §6 unknown the redesigned probe
must measure.

---

## 1. The computation, end to end — one bullet hit on a ped

The pipeline has four stages: **fire** (the damage value is fixed
when the bullet is created), **impact** (firer-side scaling and
distance falloff), **ped calculator** (attacker/victim stat
modifiers, bone scaling, special-ammo and armour accounting), and
**application** (health/armour pools and the death thresholds).
All arithmetic is `float`, all of it deterministic — see §1.5 for
the random-component verdict.

### 1.1 Base damage — a per-weapon data field

- At fire time the bullet's damage is
  `params.fApplyDamage` if the caller supplied one, else
  **`CWeaponInfo::GetDamage()`**
  (`game/weapons/Weapon.cpp:2921`, `CWeapon::FireDelayedHit`).
- `GetDamage()` returns `m_Damage * m_WeaponDamageModifier`
  (`game/weapons/info/WeaponInfo.h:460`). `m_Damage` is a field
  of `CWeaponInfo`, a parser-populated class whose schema is
  `game/weapons/info/weaponinfo.psc:137` (`<float name="m_Damage"/>`
  — no schema default; the value comes entirely from the shipped
  weapons metadata). So base damage is **data-driven per weapon**,
  not a code constant and not a per-class constant.
- Each attached weapon component then scales it once:
  `m_Components[i]->ModifyDamage(fDamage)` (Weapon.cpp:2922–2925),
  which multiplies by the component's `CWeaponDamageModifier`
  (`game/weapons/components/WeaponComponent.h:348–355`;
  `CWeaponDamageModifier::ModifyDamage` is a single multiply,
  `game/weapons/modifiers/WeaponDamageModifier.h`, schema
  `weapondamagemodifier.psc`, default 1.0). Attachments such as
  suppressors are where these live. Composition is multiplicative,
  in component order (order is immaterial — all factors commute).
- The resulting value is stored on the bullet
  (`CBullet(..., fDamage, ...)`, Weapon.cpp:2994ff) and passed
  unchanged to impact processing
  (`CBullet::ComputeImpacts` → `CWeaponDamage::DoWeaponImpact(...,
  m_fDamage, ...)`, `game/weapons/Bullet.cpp:1271`).
- **Shotguns:** each pellet is its own `CBullet` carrying the
  **full** per-weapon damage — the weapon's `Damage` is a
  per-pellet value, and a blast's total is pellets-connected ×
  per-pellet. The batch size is `GetBulletsInBatch()` (weapon
  data). One asymmetry with teeth: **a non-player shooter fires
  half the batch** (`uBullets >>= 1`, Weapon.cpp:3041).

### 1.2 Impact stage — firer personality factor, then falloff

`CWeaponDamage::DoWeaponImpact` (WeaponDamage.cpp:107) processes
each shape-test hit:

1. **Firer personality factor** (WeaponDamage.cpp:122–139,
   applied at :496, `fDamage = fApplyDamage * fDamageMod`): only
   when the **firing ped is a player ped**. The factor is the
   firer model's personality damage mod for the weapon's group —
   pistol → `GetHandGunDmgMod()`, rifle → `GetRifleDmgMod()`,
   SMG → `GetSmgDamageMod()`, anything else → 1.0. These are
   per-ped-model data (`CPedModelInfo::PersonalityData`; schema
   inits 1.0, range 0.01–2.0, `game/modelinfo/PedModelInfoData.psc:377–382`
   region). An NPC firer gets **no** factor here — NPC scaling
   lives in the calculator (§1.3) instead.
2. **Special case:** an underwater weapon hitting a swimming ped
   or a head/torso bone multiplies by a further 5.0
   (WeaponDamage.cpp:511). Noted for completeness; no LSPDNX
   weapon is in this class.
3. **Distance falloff** — `ApplyFallOffDamageModifier`
   (WeaponDamage.cpp:1949–1989, called at :518). See §1.4.
4. **Caller-supplied ped multiplier:** if the impact caller passed
   an `sDamageModifiers`, ped hits multiply by its
   `fPedDamageMult` (WeaponDamage.cpp:525). For ordinary gunfire
   this pointer is null (factor 1.0); it is a scripted/explosion
   pathway, not part of the bullet norm.
5. The hit is handed to `DoWeaponImpactPed` (WeaponDamage.cpp:1991),
   which calls `GeneratePedDamageEvent` (WeaponDamage.cpp:727)
   with the value unchanged. That function computes the shot
   distance `fDist` (weapon position to hit position, :776–790),
   sets the `DF_AllowHeadShot` flag if the weapon's
   recoil-accuracy test passes
   (`CWeaponInfo::GetDoesRecoilAccuracyAllowHeadShotModifier`,
   WeaponInfo.cpp:1400 — spread-scaled accuracy against a
   per-weapon threshold, victim-class variant), constructs
   `CPedDamageCalculator` with the damage as its raw value
   (WeaponDamage.cpp:829), and calls
   `ApplyDamageAndComputeResponse`.

### 1.3 Ped calculator — the modifier stack, in application order

`CPedDamageCalculator::ApplyDamageAndComputeResponse`
(`game/event/EventDamage.cpp:211`) runs three accounting steps
over `m_fRawDamage`, in this order, then applies the result
(§1.6). **Every factor below is a multiply applied in exactly
this sequence.**

**Step A — `AccountForPedDamageStats` (EventDamage.cpp:1582):**

1. *(Network game only)* victim is a player →
   × `CWeaponInfo::GetNetworkPlayerDamageModifier()`; victim is
   a ped → × `GetNetworkPedDamageModifier()` (both schema-init
   1.0, weaponinfo.psc:195–196). The Switch port's story-mode
   context is not a network game; these do not apply there.
2. **Attacker factor:**
   - Attacker is the **local player** → × special-ability damage
     multiplier if one is active, then ×
     `CPlayerInfo::GetPlayerWeaponDamageModifier()`. That
     modifier defaults to 1.0 (`game/Peds/PlayerInfo.cpp:1312`)
     and is **script-settable state** (native
     `SET_PLAYER_WEAPON_DAMAGE_MODIFIER`,
     `game/script/commands_player.cpp:4003`) — story scripts set
     it during the campaign (the code itself cites ×0.72 as a
     live example, EventDamage.cpp incendiary-estimation comment
     at :479 region). Its value during LSPDNX free play is
     whatever the running scripts last set: a §6 unknown.
   - Attacker is an **NPC** → ×
     **`CPedDamageCalculator::GetAiWeaponDamageModifier()` =
     0.33 by default** (EventDamage.cpp:93–94:
     `sm_fAiWeaponDamageModifierDefault = 0.33f`), then, if the
     weapon is armed, × the attacker's combat-behaviour float
     `kAttribFloatWeaponDamageModifier` (per-ped AI data,
     normally 1.0). The 0.33 is also script-settable (native
     `SET_AI_WEAPON_DAMAGE_MODIFIER`, commands_ped.cpp:3166,
     registered :13733), so its live value is likewise
     script-state-dependent. Melee uses a sibling modifier,
     default 1.0 (EventDamage.cpp:91–92).
3. **Victim factor (player victims only):** × special-ability
   defense multiplier if active, then ×
   `CPlayerInfo::GetPlayerWeaponDefenseModifier()` — default 1.0
   (PlayerInfo.cpp:1313), script-settable
   (`SET_PLAYER_WEAPON_DEFENSE_MODIFIER`,
   commands_player.cpp:4012). NPC victims have **no** defense
   factor at this step.
4. **Bone scaling** — §2.3. Head: conditional multiplier
   (player shooters only). Torso: none. Limbs: × the weapon's
   `HitLimbsDamageModifier` (schema init 0.5, weaponinfo.psc:143).
   Lightly-armoured bone: × `LightlyArmouredDamageModifier`
   (schema init 0.75, weaponinfo.psc:145) — §2.3.

**Step B — `AccountForPedAmmoTypes` (EventDamage.cpp:2165):**
special (Mk II-era) ammunition only: FMJ × 0.9, incendiary × 0.9
(victim-class variants exist in the tunable table,
EventDamage.cpp:127–151, and are equal-valued in code). Normal
ammunition: no factor.

**Step C — `AccountForPedArmourAndBlocking`
(EventDamage.cpp:2189):** hollow-point bonuses (×1.75 against an
unarmoured victim; ×0.9 against an armoured one; revolver-Mk2
variant ×1.25) and the armour accounting of §2.2.

### 1.4 Distance falloff — the curve, exactly

`ApplyFallOffDamageModifier` (WeaponDamage.cpp:1949–1989):

- Distance = |victim **entity position** − weapon position| —
  measured to the ped's origin, not to the hit point. (The
  headshot taper in §2.3 uses a different distance: weapon
  position to hit position. The two can disagree by the ped's
  own extent; both are as the code has them.)
- Per-weapon data: `DamageFallOffRangeMin`,
  `DamageFallOffRangeMax`, `DamageFallOffModifier`
  (weaponinfo.psc:205–207; the modifier's schema init is 1.0,
  the ranges have no init — data must supply them). The ranges
  are pre-scaled by the weapon-info's own falloff-range modifier
  and by any attached component's `CWeaponFallOffModifier`
  (`ModifyRange`/`ModifyDamage`, both single multiplies, schema
  defaults 1.0 — `game/weapons/modifiers/WeaponFallOffModifier.h`).
- The curve is **piecewise, with a flat tail**:
  - `d ≤ RangeMin` → damage unchanged (×1).
  - `RangeMin < d < RangeMax` → **linear interpolation** from
    full damage down to `damage × FallOffModifier`:
    `Lerp((d−Min)/(Max−Min), dmg, dmg×mod)`.
  - `d ≥ RangeMax` → damage × FallOffModifier, **flat** — there
    is no continued decay beyond max range.
- Melee weapons and melee-with-projectile cases skip falloff
  entirely.

So the falloff story the prep needed is: a plateau, a linear
ramp, and a floor — per-weapon data values, one multiply at the
floor. There is no exponential curve and no distance-based
randomness.

### 1.5 Random component — absent from the arithmetic

Verified across all three stages: no random call touches the
damage value anywhere in `CWeapon::FireDelayedHit`,
`CWeaponDamage::DoWeaponImpact`/`GeneratePedDamageEvent`, or
`CPedDamageCalculator`'s accounting steps. The only random calls
in the ped-impact path are cosmetic/reaction rolls (a 0.5 writhe
dice, WeaponDamage.cpp:2193; fire-start chances for incendiary
effects; a hat-knockoff roll) — none feeds back into health or
armour. **Bullet damage on this engine is a deterministic
function of (weapon data, firer, victim, bone, distance, script
modifier state).** The DW model's ±15 has no engine counterpart;
it is purely the DW author's layer (see §3).

### 1.6 Application — pools, thresholds, and where the numbers land

`ComputeWillKillPed` (EventDamage.cpp:2291) converts the final
raw damage into pool deltas:

- `fHealthLostAfterArmour = MAX(0, m_fRawDamage − m_fArmourLost)`
  — armour accounting (§2.2) has already set `m_fArmourLost` and
  deducted the armour pool inside Step C.
- If health-after ≥ the victim's **injured threshold**:
  `ChangeHealth(−fHealthLostAfterArmour)` — plain damage.
- Else, if health-after ≥ the victim's **dying threshold** and
  the victim is eligible to become injured rather than die:
  injured state, same health deduction.
- Else: killed — health set to 0.
- Thresholds are **per-ped data** from the ped's
  `CHealthConfigInfo` (schema `game/Peds/HealthConfig.psc:6–14`:
  `m_DefaultHealth` init **200**, injured init 50, dying init
  50, fatigued init 100). Individual ped models override them in
  data; the values a given LSPDNX ped actually carries are §6
  material.
- Force-death rules (`ComputeWillForceDeath`,
  EventDamage.cpp:2639) bypass the arithmetic for specific
  states (a cowering or seated ped, a ped already in the writhe
  task taking any further damage, `DF_ForceInstantKill`) — and
  **never apply to a player victim** (the function returns false
  immediately for `pVictim->IsPlayer()`).
- There is **no final rounding or clamping** of the damage value
  itself: pools are floats; integer presentation happens in the
  HUD/native layer (`GET_ENTITY_HEALTH` returns an int). Close
  to zero, the only quantisation an observer sees is that
  rounding — which the probe design in §5 budgets for.

### 1.7 What the game retains about a hit (the observation substrate)

Decisive for the probe redesign, so stated here with the
pipeline: when a ped takes damage, the calculator writes a
**single-slot last-damage record** on the victim —
`SetWeaponDamageInfo(damager, weaponUsedHash, timeMs, bMelee)`
and `SetWeaponDamageComponent(hitComponent)`
(EventDamage.cpp:1300–1301, inside `ComputeWillUpdateDamageTrackers`).
Separately, `CWeaponDamage::SetLastSignificantShotBone`
(WeaponDamage.cpp:4091–4116) records the last **significant**
shot bone — head/neck bones, and torso bones for gun hits; limb
hits do not update it. Script natives read this retained state:
`GET_TIME_PED_DAMAGED_BY_WEAPON` (per-weapon-hash timestamp,
commands_ped.cpp:5602), `GET_PED_LAST_DAMAGE_BONE`
(registered commands_ped.cpp:13730), and the
`HAS_PED_BEEN_DAMAGED_BY_WEAPON` / `CLEAR_PED_LAST_WEAPON_DAMAGE`
pair LSPDNX already ships for auto-panic (usage and probe-gating
at src/backup_pursuit.cpp:149–151, :2539–2702).

What the game does **not** retain: the damage **magnitude** of
any hit, a queue of hits, or a per-hit bone log. The only
magnitude evidence anywhere is the victim's health/armour pools
themselves, before and after. Any per-hit model must therefore
reconstruct hits from (pool deltas between polls) × (the
single-slot attribution record) — which is exactly the
observe-and-reconcile route the prep named, with its structural
limit visible in the source: **two hits inside one poll interval
merge into one delta with only the later hit's attribution
surviving.**

---

## 2. Armour, headshots, and ped-vs-player asymmetries

### 2.1 The asymmetry table (every difference the code states)

| # | Asymmetry | Mechanism | Citation |
|---|---|---|---|
| A1 | **NPC-inflicted gun damage is scaled to 0.33** by default; player-inflicted is not | Global `sm_fAiWeaponDamageModifier` (default 0.33) applied to every non-player attacker's raw damage; script-settable at runtime | EventDamage.cpp:93–94, :1582ff (Step A.2); commands_ped.cpp:3166 |
| A2 | Player-inflicted damage × the player's **weapon damage modifier** (default 1.0, script state) | `CPlayerInfo::GetPlayerWeaponDamageModifier()` | PlayerInfo.cpp:1312; commands_player.cpp:4003 |
| A3 | Player victims × the player's **weapon defense modifier** (default 1.0, script state); NPC victims have no equivalent | `GetPlayerWeaponDefenseModifier()` | PlayerInfo.cpp:1313; commands_player.cpp:4012 |
| A4 | Player **firer** also gets a personality group factor (pistol/rifle/SMG) from his ped model's data; NPC firers get A1 + their combat-behaviour float instead | §1.2 step 1 vs §1.3 Step A.2 | WeaponDamage.cpp:122–139 |
| A5 | **Headshot damage bonus exists only when the shooter is a player** | The multiplier branch requires `pInflictorPed->IsPlayer()`; an NPC shooter's head hit is flagged `m_bHeadShot` with **no multiplier at all** | EventDamage.cpp Step A.4 (§2.3) |
| A6 | **Helmet soak protects only player victims** — a helmeted player's first headshot(s) are disregarded (flag set, no bonus) | Helmet branch requires `pVictim->IsPlayer()`; armoured helmets allow a tunable number of hits (2) | EventDamage.cpp Step A.4 (§2.3) |
| A7 | **The player skips the injured band**: a player whose post-hit health falls below his injured threshold dies; an NPC in the same band becomes injured (writhe) and dies only below the dying threshold | `bWillDieRatherThanBecomeInjured` includes `pVictim->IsAPlayerPed()` | EventDamage.cpp:2291ff (`ComputeWillKillPed`) |
| A8 | Force-death states never apply to the player | `ComputeWillForceDeath` early-out | EventDamage.cpp:2639 |
| A9 | **Non-player shotgun shooters fire half the pellet batch** | `uBullets >>= 1` for non-player firers | Weapon.cpp:3041 |
| A10 | Network-game-only factors (per-weapon network player/ped damage modifiers, network limb modifier) | Gated on `NetworkInterface::IsGameInProgress()` | EventDamage.cpp Step A.1/A.4 |

A1 is the single largest number in the whole system for LSPDNX
purposes: **stock, a suspect's bullet does roughly a third of
its printed damage to anyone, before any other factor** — and a
cop's bullet (also an NPC's) does the same to a suspect. The
player's bullets are unscaled by A1. Almost every "feel"
difference between the stock game and the DW model traces back
to this row and to the per-weapon data values.

### 2.2 Armour — how a hit splits

From `AccountForPedArmourAndBlocking` (EventDamage.cpp:2189),
applied **after** bone scaling (the split is bone-blind: the
bone changed the raw number upstream; this step never learns
which bone was hit):

- Skipped entirely when: the hit carries `DF_IgnoreArmor`, the
  victim's armour is 0, or the weapon's data flags it
  **armour-penetrating** (`GetIsArmourPenetrating()`) — in that
  last case the full raw damage reaches health and the armour
  pool is untouched.
- Otherwise, with `A` = victim's current armour points and
  `e` = the victim ped model's **armour efficiency**
  (personality data; schema init 1.0, range 0.01–2.0,
  PedModelInfoData.psc:377):
  - The armour pool can absorb `A × e` damage points.
  - **Absorbed case** (`raw ≤ A×e`): armour loses `raw / e`
    points; **health loses 0**.
  - **Overflow case** (`raw > A×e`): armour loses all `A`
    points (pool → 0); health loses `raw − A×e`.
  - Net health rule for both cases: **`healthLost =
    max(0, raw − A_before × e)`**, with the armour pool paying
    `min(A_before, raw / e)` in the absorbed case and everything
    in the overflow case.
- **Armour-piercing special ammo** inverts the shape: raw damage
  passes to health in full, and armour additionally loses
  `raw × 0.20` (the AP bonus tunable, EventDamage.cpp:127).
  Hollow-point modifies raw before the split (×1.75 unarmoured /
  ×0.9 armoured victim, §1.3 Step C).
- Weapon **type** changes the split only through the
  armour-penetrating flag and the special-ammo types — there is
  no per-class armour behaviour for ordinary ammunition.
- The player's armour pool behaves identically; the only
  player-specific armour code is bookkeeping (last-armour-lost
  timestamp). LSPDNX-relevant consequence: a vest is a *pool
  with an efficiency multiplier*, not a damage percentage —
  its protection is absolute until the pool is spent, then zero.

### 2.3 Headshots and bone handling

- **Which bones count:** `CPed::IsHeadShot`
  (`game/Peds/ped.h:549`) — in a non-network game (the port's
  context): **BONETAG_HEAD or BONETAG_NECK**. Torso =
  root/pelvis/spine/clavicle set (flagged only, no multiplier).
  The limb set for the limb factor is hands, feet, upper/fore
  arms, thighs, calves (EventDamage.cpp Step A.4 switch).
- **The bonus is a multiplier, not an instant-kill rule.** When
  it applies: `raw *= 1 + HeadShotDamageModifier`, where the
  modifier and its range gate are per-weapon data with
  **victim-class variants** (`…Player` vs `…AI`): schema inits
  are Min 5 m / Max 40 m / Modifier 3.0 for the Player variant
  (weaponinfo.psc:133–136) and placeholder 1000s for the AI
  variant (weaponinfo.psc:129–132) — shipped values are data
  (§6). Inside the range window the bonus **tapers linearly**:
  full `1 + mod` below Min distance, `1 + mod × (1 −
  (d−Min)/(Max−Min))` between Min and Max, and **no bonus at
  all beyond Max**. The distance here is weapon-to-hit-point
  (§1.2), unlike falloff's weapon-to-ped-origin.
- **Four gates** must all pass for the bonus (EventDamage.cpp,
  Step A.4): the shooter is a player (A5); the
  `DF_AllowHeadShot` flag is set — itself gated by the weapon's
  recoil-accuracy test (WeaponInfo.cpp:1400), so wild hip-fire
  can fail it; the damage type is bullet; and the victim lacks
  the `NoCriticalHits` ped flag. An NPC shooter's head hit
  fails the first gate and does un-multiplied damage — **stock,
  an NPC cannot headshot-bonus anyone, including the player.**
- **Helmet:** a player victim wearing a helmet prop has the
  first headshot disregarded entirely (no bonus, helmet flag
  set); an armoured helmet tolerates a tunable 2 hits
  (EventDamage.cpp Step A.4). Armour-piercing ammo that ignores
  helmets is the stated exception.
- **Why headshots still kill:** with shipped data values, `1 +
  mod` on a rifle-class base damage exceeds a ped's remaining
  health in the ordinary case, so the kill arrives through the
  normal threshold arithmetic of §1.6 — arithmetic, not a rule.
  A low-damage weapon at long range (bonus tapered to ×1)
  does **not** kill with a head hit. DW's flat "head = 200,
  instant" is therefore a *stronger and simpler* rule than the
  game's (see §3).
- **Lightly-armoured bones:** if the hit bone's clothing slot
  carries the `PV_FLAG_LIGHTLY_ARMOURED` variation flag (vests
  and similar, per-model/per-outfit data), raw ×=
  `LightlyArmouredDamageModifier` (schema 0.75)
  (`CPed::IsBoneLightlyArmoured`, Ped.cpp:9137; applied in
  Step A.4). This is a *clothing-data* effect, separate from the
  armour pool of §2.2, and it stacks multiplicatively with it.

---

## 3. Cross-check — DW's model against the real quantities

Verdicts: **MIRRORS** = the DW number is (to within tuning) a
real game quantity; **APPROXIMATES** = same shape, different
mechanism or value; **INVENTION** = the DW author's layer with
no engine counterpart. The last column is what an implementation
on this port would have to do about it — *override* (substitute
its own value for the engine's) or *observe* (read the engine's
quantity and use it).

| DW parameter | Real game quantity | Verdict | Implementation implication |
|---|---|---|---|
| Everyone has 200 HP | `CHealthConfigInfo` default health is 200 (HealthConfig.psc:6); each ped model's data may set its own | **MIRRORS** (the schema default) | *Observe/set:* max-health is settable per ped; matching DW = ensuring scoped peds sit at 200 max. No computation override needed |
| Player dies at 100 (100 usable) | The player **does** skip the injured band and dies at his *injured threshold* (A7); the threshold value is per-model data (schema init 50; the player characters' shipped config is what fixes the real number — §6) | **MIRRORS the mechanism; the exact 100 is unverified data** | *Observe first:* the probe (§5) measures the player's actual death floor. If it is already ~100, DW's number is a pure mirror and costs nothing; if not, the floor must be imposed by the reconcile layer (treat ≤100 as dead), since thresholds are not a plugin-writable quantity |
| NPC torso 67 (unarmoured) | No per-part absolute table exists. A stock NPC torso hit = weapon `Damage` × firer stack (×0.33 if the firer is an NPC, A1; ×1 + player modifiers if the player) × falloff | **INVENTION** (a replacement scale, not a found value) | *Override:* reconcile must substitute DW's fixed number for the engine's computed delta, per (victim class, part, armour state) |
| NPC torso 25 (armoured) vs 67 | The game's armour is the §2.2 pool formula — protection depends on remaining pool × efficiency, not a fixed alternate number | **APPROXIMATES** (matches the game only at one pool level) | *Override:* reconcile emulates DW's flat armoured number while armour > 0, reading armour state per hit |
| Player torso 40 / 10 | Same formula as NPCs; the only player-specific armour code is bookkeeping. DW's armoured ratio (0.25) is stronger than its NPC ratio (0.37) | **INVENTION** (both numbers and the class difference) | *Override,* as above, keyed to the player victim class |
| Head 200 (instant) | A conditional, distance-tapered multiplier (player shooters only, A5) whose product usually exceeds health | **APPROXIMATES** (same outcome in the common case; DW removes the conditions — range taper, shooter class, helmet, low-damage weapons) | *Override:* reconcile treats any attributed head hit on a scoped victim as lethal. Note this deliberately diverges from stock for **NPC shooters**, whom the engine never bonuses (A5) |
| Limbs: player 25 / NPC 50 | One per-weapon limb factor applied to the same base (schema 0.5). DW's ratios (25/40 = 0.625; 50/67 ≈ 0.75) differ from each other and from any single weapon factor | **INVENTION** (absolute replacement values) | *Override,* keyed by the retained hit component (§1.7) |
| Weapon-type multipliers: rifle ×1.5, shotgun ×2, sniper ×2, pistol/SMG ×1 | No victim-side weapon-class multiplier exists. Class enters only through each weapon's own `Damage` data and the **firer's** personality group mods (§1.2). Shotgun ×2 has a partial echo: per-pellet full damage means a connected blast already multiplies by pellet count — and NPC shooters fire half the batch (A9) | **INVENTION** (as multipliers on fixed part numbers) | *Override:* classification by weapon hash/group at reconcile time. The shipped 40-entry DW table (`src/dw_tables.h`, currently carrying hash + PanicIgnore) is the natural home for the per-weapon factor; group natives cover weapons outside the table |
| Randomizer ±15 | **No random term exists** in bullet damage (§1.5) | **INVENTION** (pure DW layer) | *Override:* the reconcile layer adds its own RNG per applied hit. Consequence for the probe: stock deltas must be *exactly* repeatable — a free determinism test (§5) |
| Scope: player + LSPDNX cops/suspects only | The engine's global knobs are the wrong shape for this scope: the AI modifier (A1) is global to all NPC fire, and the player damage/defense modifiers (A2/A3) apply to *every* victim of the player / every attacker of the player, ambient included | **Consistent with the engine's structure only via reconcile** | *Observe + override per ped:* the scoped route is per-victim reconcile on tracked peds (the prep's route (a)). Using the engine's own modifier natives to fake the model would leak outside the scope — ambient peds shot by the player, or shooting LSPDNX peds, would be affected contrary to the prep's "ambient world keeps stock damage" |

**Net reading of the cross-check.** DW is not a tuning of the
engine's model; it is a **replacement arithmetic** (fixed part
numbers × class factors × a randomizer) laid over the engine's
deterministic float stack. Only the 200 HP frame and the
player's death-floor mechanism genuinely mirror game
quantities. That is good news for implementation design: the
reconcile layer does not need to *understand* the engine's
stack per hit — it needs to (1) detect the hit and its
attribution, (2) measure the engine's total delta, (3) refund
it, and (4) apply DW's number instead, on scoped victims only.
Steps (1) and (2) are exactly what the probe must prove
possible; the engine's stack matters to the probe only because
it makes the *unmodified* game's deltas predictable enough to
verify the observation route against (§5).

---

## 4. Probe redesign — the prep's planned measurements, ruled one by one

The prep did not enumerate measurements as a checklist; it
posed the spike as a set of open questions (§2 of the prep:
the two candidate routes, the attribution data they would rely
on, and the scheduling note that the spike exists because "the
model needs damage events (who was hit, where, by what)" and how
damage is computed was unknown). Enumerated faithfully, the
spike's planned measurements were:

- **P1 — The computation itself.** Measure/derive how the engine
  turns a bullet hit into a health/armour delta, well enough to
  predict or supplant it.
- **P2 — Route (a) observation completeness.** Whether polling
  health deltas of the player and engaged peds, attributed via
  the game's last-damage data, sees every hit that matters.
- **P3 — Route (a) attribution sufficiency.** Whether the game's
  retained last-damage data identifies who was hit, by what
  weapon, and where (bone) — per hit.
- **P4 — Route (a) reconcile timeliness.** Whether the
  observe → attribute → re-apply loop can run fast enough, per
  hit, for the substituted model to be the one the player
  experiences (no visible stock-damage frame, no death processed
  by stock rules before the correction lands).
- **P5 — Route (b) memory tables.** Find the engine's
  damage/weapon tables in memory (the DLS-table pattern) and let
  the engine do the math with altered inputs.
- **P6 — Scope feasibility.** Whether observation can be limited
  to the player + LSPDNX cops/suspects with the ambient world
  untouched, at acceptable cost.

Rulings:

| # | Ruling | Grounds |
|---|---|---|
| P1 | **SETTLED BY SOURCE — drop** | §§1–2 are the computation, end to end, with citations: base data field → component factors → firer personality → falloff (plateau/linear/floor) → attacker factor (0.33 AI default) → victim defense (player only) → bone (head conditional multiplier, limb factor, lightly-armoured factor) → ammo-type → armour pool formula → threshold application. Deterministic; no random term (§1.5). Nothing about the *shape* of the computation remains for hardware to discover |
| P2 | **HARDWARE-ONLY — keep, narrowed** | Source settles the structural bound (§1.7): attribution is single-slot, magnitude is pool-delta only, so hits inside one poll interval merge. What source cannot settle: the Switch build's actual poll cadence achievable from a plugin tick, whether the shipped binary's retained-record behaviour matches this source exactly, and real fire-rate merging frequency in LSPDNX scenes. This becomes the §5 completeness cells |
| P3 | **SETTLED BY SOURCE in structure — drop as a discovery question, keep as a §5 verification row** | The retained record provably carries damager entity, weapon hash, hit component, and per-weapon timestamps (§1.7), plus the significant-bone record; the natives that expose them are the same ones the shipped auto-panic already uses and that auto-panic's hardware history proves readable for its (coarser) purpose. What remains is not "does the data exist" but "does it survive until the poll under automatic fire" — that is P2's question, measured in §5 |
| P4 | **HARDWARE-ONLY — keep, sharpened** | Source sharpens the risk into a named race: the engine applies damage **in the same impact processing** that writes the retained record, and death is decided inside `ComputeWillKillPed` (§1.6) — a reconcile that polls afterwards can refund a delta but cannot un-decide a stock death that already fired (injured/death state, ragdoll, event cascade). Whether the poll can beat the *visible* consequences (death cam, ped marked dead) is a port-latency fact, not a source fact. §5 measures it directly with lethal-delta cells |
| P5 | **SETTLED BY SOURCE as unnecessary — drop** | Route (b)'s premise was "let the engine do the math" with altered table inputs. The math (§§1–2) shows the inputs are per-weapon/per-model data fields plus three script-state modifiers — and DW's model (§3) does not correspond to any setting of those inputs: no falloff range, limb factor, or armour efficiency reproduces fixed per-part absolutes with a ±15 randomizer. Altering tables could not produce DW's model even if the tables were found. The memory route is therefore not a shorter path to *this* model; it survives only as a general technique, not as a DW requirement. (Locating the shipped tables' addresses was never a source question anyway — §6) |
| P6 | **SETTLED BY SOURCE in structure — drop** | Observation cost is per-tracked-ped native reads; the engine computes ambient damage natively whether or not anyone watches. The shipped auto-panic already polls the player through the same natives (§1.7). Nothing in the pipeline forces global observation. Residual perf at LSPDNX's tracked-ped counts is an ordinary soak item for the implementation phase, not a discovery measurement |

**What the spike shrinks to:** P2 and P4 — observation
completeness and reconcile timeliness on the real hardware,
checked against predictions the source now makes exact. That is
a *verification* probe, not a discovery spike. §5 specifies it.

---

## 5. The verification probe — predict-then-check spec (design level)

**Purpose.** Prove or refute, on the Switch build, the two
things the DW implementation's route (a) stands on: (i) the
shipped binary computes bullet damage as §§1–2 describe, with
measurable constants; (ii) a plugin poll can observe and
attribute hits completely and fast enough to substitute a
different model on scoped peds. No DW numbers are applied by
this probe; it measures the stock game.

**Observation method (fixed for all cells).** The probe polls
its staged victims at a fixed cadence (the cadence the eventual
implementation would use; record the achieved cadence, do not
assume it). Per poll, per victim: health, armour, the retained
attribution record (weapon hash + hit component via the §1.7
natives), and a frame/time stamp. Every staged shot is logged
by the *shooter side* as ground truth (weapon, target bone
zone, measured distance, time). A hit counts as **observed**
if a pool delta appears within one poll interval of the shot;
**attributed** if the retained record's weapon and component
match ground truth for that hit (for merged hits: attribution
of the latest constituent is the expected outcome — see the
merging cells).

**Calibration first (per weapon, per shooter/victim class).**
Because shipped per-weapon data values are not in the source
tree (§6), absolute predictions are impossible until the probe
measures each test weapon's effective base. Calibration cell:
point-blank (inside falloff plateau and inside headshot Min)
torso shots, player → unarmoured NPC, five repeats. The
measured delta **D(W)** is that weapon's effective base for the
whole matrix (it folds in the weapon's `Damage`, component
factors, and the live player-modifier state). Everything else
is predicted as a **ratio to D(W)** — which is what makes the
matrix falsifiable despite the unknown data: the source fixes
the *ratios* even where data fixes the *scale*.

**The matrix.** Weapons: one each of pistol, SMG, rifle,
shotgun, sniper (from the shipped DW 40-table so results map
onto the implementation's classification). Victims: unarmoured
NPC, armoured NPC (full pool), the player (unarmoured and
armoured). Shooters: the player, and an NPC. Distances:
plateau (< falloff Min), mid-ramp, beyond Max — per weapon,
established by a preliminary distance sweep (itself a check:
the sweep must show plateau → linear → flat, §1.4).

| Cell family | Prediction (from source) | Pass criterion |
|---|---|---|
| Determinism: 5 identical torso hits (fresh victim each) | Identical deltas, exactly (§1.5 — no random term) | All five deltas equal, ±0 after integer rounding |
| Falloff shape: delta vs distance sweep | Plateau, then linear ramp, then **flat** floor at ×FallOffModifier | No decay beyond the floor onset; ramp monotone linear within rounding; floor ratio constant across two far distances |
| Limb ratio: limb delta / torso delta, same weapon/distance | A single constant = the weapon's limb factor, distance-independent | Ratio constant (±rounding) at plateau and beyond-Max distances |
| Head, player shooter → NPC, inside Min distance | Ratio = 1 + headshot modifier (a constant > 1, weapon-specific); expected lethal at rifle-class D(W) | Ratio constant across repeats; taper visible in the Min–Max window (ratio → 1.0 at Max, = 1.0 beyond) |
| Head, **NPC shooter** → any victim | **Ratio exactly 1.0** (A5 — no bonus) | Head delta == torso delta (±rounding) at every distance. Any bonus falsifies the source–binary match |
| AI scaling: NPC → NPC torso delta vs player → NPC D(W) | Ratio = the live AI modifier (0.33 if script state is default) × combat attribute (≈1) | Ratio constant across all five weapons; the constant's value recorded (0.33 expected; a different constant means script state differs — still a structural pass, flagged) |
| Player victim: NPC → player torso delta vs NPC → NPC | Ratio = the live player defense modifier (1.0 if default) | Constant across weapons; value recorded |
| Armour: successive hits on a full pool, torso | Health delta = max(0, raw − A_before × e); armour delta per §2.2; e solved from the first two hits must predict the rest | Predicted health/armour deltas match (±rounding) for the whole drain sequence; the hit that empties the pool splits exactly as the overflow case predicts |
| Armour + head/limb | Same armour formula on the bone-scaled raw (split is bone-blind) | §2.2 formula holds with the bone cell's raw substituted |
| Shotgun: single-pellet vs connected-blast deltas | Per-pellet delta == the weapon's single-bullet prediction; blast total == pellets-connected × per-pellet; NPC shooter's blast shows the half-batch (A9) in pellet count, not in per-pellet size | Per-pellet equality (±rounding); totals consistent with counted pellets |
| Player death floor: reduce the player by controlled deltas | Death occurs at one consistent internal health floor across weapons (A7 mechanism); the floor's value is measured, not assumed — the DW cross-check's open 100 question (§3) is answered here | Floor constant across ≥2 weapons; value reported |
| NPC thresholds: reduce an NPC by controlled deltas | An injured (non-lethal) band exists between dying and injured thresholds for models whose config separates them; death below the dying threshold | Band behaviour matches the victim model's measured thresholds; no death above the dying threshold |
| Merging: two hits inside one poll interval (automatic fire at closest spacing) | One merged delta; attribution = the **later** hit's weapon/component (§1.7 single-slot) | Merged delta == sum of the two single-hit predictions; attribution matches the later hit. (This cell passing *defines* the implementation's documented limit; failing — e.g. delta ≠ sum — would break reconcile outright) |
| Simultaneity: two shooters, different weapons, same interval | Merged delta == sum; attribution = whichever hit landed last | As above |
| Lethal race (P4): a staged hit whose stock delta is lethal to a scoped victim, reconcile loop running at implementation cadence | Record: does any stock death consequence become visible/irreversible before the poll that would refund it? (death state, ragdoll, kill attribution) | Reported as measured — this cell has no pass/fail against source; it prices route (a)'s known weakness. A "clean" result (refund lands before any visible consequence) is the only outcome that lets the implementation promise DW lethality exactly; any visible stock death sets the implementation's documented limit (DW numbers govern non-lethal hits exactly; lethal outcomes may resolve by stock rules first) |

**Green-light for the DW implementation** (all required):
every structural cell passes (determinism, falloff shape, limb
constancy, the A5 head-ratio = 1.0 cell, armour drain,
merging-as-sum); calibration D(W) is stable across two
sessions; attribution matches ground truth for every
non-merged hit and for the later constituent of every merged
hit; and the lethal-race cell's outcome is known and accepted
as the implementation's stated limit.

**Send-back outcomes** (any one): a structural falsification
(decay beyond the falloff floor, an NPC-shooter head bonus,
non-determinism, an armour split the §2.2 formula cannot fit)
— meaning the shipped binary's data or code path diverges from
this source and the model must be re-derived from measurement;
or attribution gaps for non-merged hits at the implementation
cadence — meaning route (a) cannot see what it must correct,
and the implementation returns to design (slower-cadence
scoping, fewer tracked peds, or abandonment of per-hit
substitution in favour of a coarser model) rather than to
another discovery spike.

---

## 6. What remains unknown — the honest list

1. **Every shipped per-weapon data value.** `Damage`,
   falloff ranges and modifier, limb factor, lightly-armoured
   factor, headshot distances and modifiers (both victim
   variants), batch counts, armour-penetrating flags. The
   source tree holds the schema and code defaults only; the
   weapons metadata itself is not in the tree. The §5
   calibration exists precisely because of this gap.
2. **Per-ped-model data values.** Personality damage mods and
   armour efficiency, combat-behaviour weapon-damage attribute,
   and each model's health config (max health, injured/dying
   thresholds) — including the two values with DW consequences:
   the **player characters' injured threshold** (is the death
   floor really 100?) and the thresholds of the cop/suspect
   models LSPDNX actually spawns. Schema defaults are known
   (200 / 50 / 50); shipped values are not.
3. **Live script-modifier state during LSPDNX play.** The
   player weapon damage/defense modifiers and the global AI
   weapon damage modifier all default to 1.0 / 1.0 / 0.33 and
   are all settable by the game's own scripts at runtime. What
   story-mode scripts leave them at during the free play
   LSPDNX inhabits — and whether anything changes them
   mid-session — is observable only on hardware (the §5 AI and
   player-victim ratio cells measure the composites).
4. **Port fidelity of the natives and pools.** Whether the
   Switch build's `GET_ENTITY_HEALTH`/`GET_PED_ARMOUR`
   rounding, the retained-record natives' behaviour, and the
   achievable plugin poll cadence match the source's
   implications. (The same natives are hardware-proven for
   auto-panic's coarser purpose; per-hit fidelity is the open
   part.)
5. **Whether the shipped binary was built from exactly this
   source.** The tree is build 2699's; the §5 structural cells
   are the check. A falsification there reopens derivation from
   measurement — it would not invalidate §§1–2 as a description
   of this source, only as a description of the binary.
6. **Memory-route addresses.** Route (b) is dropped as
   unnecessary (P5), but for the record: nothing in the source
   tree speaks to where `CWeaponInfo` instances sit in the
   Switch binary's memory; that was always binary work.
7. **Melee, explosives, fire, fall and vehicle damage** follow
   sibling pipelines (melee has its own modifier family;
   explosions their own manager) that this read deliberately
   did not trace — DW's model as prepped is a gun-damage model.
   If a future ruling extends DW's scope to those damage
   types, they need their own read.

---

## State

Paper only: no probe was built, no code was written, no LSPDNX
source file was touched (48-file `src/` manifest byte-identical
before and after this read). The frozen candidate `9a992f69`,
the unreviewed candidate `dc2eb6f0`, and the weekend acceptance
sheet are unaffected. The Deadly Weapons **damage model remains
research-gated**: the auto-panic half stays shipped as built
(2026-10-19), and the damage half awaits StarkillerVv's ruling
on the §4 redesign and the §5 verification probe. The original
discovery spike, as designed in the prep, is superseded by this
read: its central question (P1) is answered by the source, two
of its questions (P5, P6, and P3 as a discovery question) are
closed, and what remains is the bounded verification matrix of
§5.
