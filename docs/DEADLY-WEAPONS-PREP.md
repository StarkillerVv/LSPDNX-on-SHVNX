# Deadly Weapons — prep (2026-10-19)

Source: Deadly Weapons 4.0.1.0 by SuperPyroManiac (filed in the
library; mined from its INI + Damage/WeaponTypes/Weapons.yml).
CORRECTION to the main-chat addon list: this plugin is NOT
"suspects draw on you" — it is **damage realism + automatic panic
backup**. Two components, very different costs:

## 1. Auto-panic backup (buildable now — no research)

**STATUS (2026-10-19): BUILT** — build 712,704 B, SHA256
`23edafa8…`, ModuleId `882ced95…`; see BACKUP.md "Auto-panic".
Data correction found while building: Weapons.yml holds **40
weapon entries in 201 lines** — the "201 entries" below was
the file's line count. The ported table is the data-exact 40
(`tools/gen_dw_tables.py` → `src/dw_tables.h`). §2 (the
damage model / probe) remains scheduled LAST, research-gated,
untouched by the auto-panic build.

When the player takes gunfire damage, dispatch auto-responds —
no menu, no key press:
- Packages (INI toggles, multiple allowed): **Code 3 patrol**
  (default on) · **SWAT** · **NOOSE** (our equivalent: the state/
  heavy tier). They ride the Backup pipeline and respect the
  unit caps; if units are already on scene, panic escalates
  (adds the heavier package) instead of duplicating.
- **Cooldown 120 s** between panic dispatches.
- Per-weapon **PanicIgnore** flags in the weapons table (40
  entries ported as data — see the status note above):
  harmless causes never trigger it.
- This is the automatic sibling of the PR patch's manual Panic
  row (B2) — both exist: you can call it, and the game calls it
  for you when you're hit and busy bleeding.
Slot: with the Backup build (it IS backup logic).

## 2. Damage model (spike first — research-gated)

DW's model, ported as data (defaults = his tuned values):
- Everyone has 200 HP; **the player dies at 100** (100 usable),
  peds die at 0.
- Damage per hit by body part × armor: player torso 40 unarmored
  / 10 armored · head 200 (instant) · limbs 25 · NPC torso 67
  unarmored / 25 armored, limbs 50. Armor is decisive.
- Weapon-type multipliers on top: rifle ×1.5, shotgun ×2,
  sniper ×2, pistol/SMG ×1 — per-weapon table (Weapons.yml).
- Randomizer ±15 so no two fights are arithmetic.
**SCHEDULING (his word, 2026-10-19 05:40): the damage probe is
done AT THE END OF THE MOD — after the 4-phase audit, the final
item of the whole build.** (Auto-panic in §1 is unaffected: it is
plain Backup logic and builds with Backup.)
**Implementation is the gated part**: the model needs damage
events (who was hit, where, by what). Candidate routes, in
order: (a) observe + reconcile — poll health deltas of the
player and engaged peds on a timer, attribute via the game's
last-damage data, re-apply the difference; (b) memory-route —
find the engine's damage/weapon tables like the DLS table and
let the engine do the math. Route is chosen by a SPIKE with a
hardware verdict, same discipline as the probes — the prep
promises the model and the panic, not the hook.
**Scope**: player + our cops + our suspects. The ambient world
keeps stock damage (perf and safety).

## 3. Balance posture

His numbers are hardcore for the player (2–3 unarmored torso
hits end a shift) and generous to armored suspects (8 torso
hits) — that asymmetry is the plugin's identity: vest up, use
cover, call panic early. Values ship as his defaults; a
Settings row set (Realistic damage ON/OFF, Auto-panic ON/OFF,
packages) lives with the Backup settings so it can be tuned
after the first hardware soak.
