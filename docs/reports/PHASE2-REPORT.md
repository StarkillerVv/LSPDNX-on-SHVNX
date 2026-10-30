# LSPDNX Phase 2 — ELS lighting (Route A) + LSPDFR station garages

Built 2026-10-17, cumulative in the single NRO on top of Phase 1 + all
Phase 1.5 additions (menu capture v2, MRPD/sheriff access, DoorLock,
station blips keeper, MRPD wanted-free zone — this build supersedes
`78537c67…` for hardware testing).

**Build:** `build/lspdnx.nro` — **126,976 B**, SHA256
`603504c424eed47cbfa4ef903ebda255d4019a90f3ff9a5998ae61a64398e326`,
ModuleId `6a93f6bf0d5097ab73c553be22edf0a0f04c9010`, build.sh post-checks
PASS (NRO0 magic, 4096-aligned size, non-zero stamped ModuleId, no
global-ctor dynamic tags).

## A. VCF store + parser

- **Filename contract (the ELS rule: filename = model, no in-file model
  field).** A VCF for model `<name>` is read from the plugin settings
  namespace as **`vcf-<name>.xml`**, which lands on SD at:

  ```
  switch/gtav-scripthook/settings/lspdnx-vcf-<name>.xml
  ```

  So the POLICE.xml override is exactly
  **`switch/gtav-scripthook/settings/lspdnx-vcf-police.xml`** — drop
  Lt.Caine's POLICE.xml (or any community VCF renamed to its model)
  there and it wins over everything built in. Model names are the
  lowercase game model names (`police`, `sheriff`, `police2`, …).
- **Resolution order** per model: SD file → embedded POLICE.xml (model
  `police` only) → generic fallback derived from POLICE.xml's config
  (policy **1B**) for any other model in the name table (all loadout
  vehicles + the stock police set incl. `police4` and `riot` — 31
  models). Models outside the table are not ELS-equipped. Results are
  cached per model (8 slots, recycled); resolution happens once, when
  the player enters the vehicle — never per frame.
- **Parser**: a small find-based XML reader (~250 lines, no DOM) for the
  schema-note subset: EOVERRIDE Extra01–12 (`IsElsControlled`,
  `AllowEnvLight`, `Color`, `OffsetX/Y/Z`), group sections
  (`LightingFormat`, `ExtrasActiveAtLstg2`, SECL `DisableAtLstg3`,
  PresetPatterns / ForcedPatterns / ScanPatternCustomPool),
  MISC (slicktop, arrowboard, steady burn, `DfltSirenLtsActivateAtLstg`,
  Takedowns, SceneLights), CRUISE (`DisableAtLstg3`, `UseExtras`),
  ACORONAS (5 groups × pattern + L/R colours), SOUNDS tone strings.
  Comments are stripped in place; attributes may be in any order.
  Malformed or missing files parse-fail soft → treated as "no VCF"
  (fallback), never a crash. Forced patterns and scan pools are parsed
  and stored but dormant in v1 (no horn/tone triggers exist yet);
  siren tone strings are parsed into the Vcf for the same reason.
- **Embedded POLICE.xml**: the upload's production VCF, content-verbatim
  from `docs/ELS-VCF-SCHEMA.md`'s appendix, parsed by the same code path
  as SD files at first use.

## B. Pattern engine

**Standing Route A caveat: VCFs carry pattern IDs, not sequences — the
timed choreography lives in ELS.asi and is not recoverable. The pattern
library below is a reconstruction of the stock looks, implemented as
data: a pattern is a looped list of steps on the 38 ms clock (coronas
40 ms), each step a bitmask of the group's extras in group-local bit
order.** A VCF pattern ID indexes its (group, format) family table
modulo table size; ID 0 is the family's signature pattern. A disabled
preset — POLICE.xml and the fallback disable them all — selects ID 0,
which is therefore what the shipped config actually runs.

| Group | Format family | Patterns | Character |
|---|---|---|---|
| PRML (extras 1–4) | leds | 6 | double-blink alternate, single alternate, all-strobe, outer/inner, scan, pair alternate |
| PRML | strb | 3 | double-flash alternate, quad strobe, outer/inner strobe |
| PRML | rota | 3 | chase L→R, chase R→L, pair sweep |
| PRML | dro1 / dro2 / dro3 | 2 / 2 / 1 | extra 1 (or 1+2) static, rest flashing |
| PRML | chp | 2 | outer pair steady + inner flash; slow pair alternate |
| WRNL (extras 5–6) | leds | 3 | double-blink alternate, single alternate, together |
| WRNL | strb | 2 | double-flash alternate, together strobe |
| WRNL | chp | 2 | slow alternate, together |
| SECL (extras 7–9) | leds | 4 | chase, all-flash, outer alternate, ping-pong |
| SECL | strb | 2 | all-strobe, outer strobe |
| SECL | traf | 4 | sweep →, sweep ←, centre-out, split flash |
| SECL | arrw | 3 | build-left arrow, build-right arrow, full flash |
| SECL | marq | 2 | chase marquee, ends+centre alternate |
| SECL | chp | 1 | outer alternate |
| SECL | drct | 2 | centre-out, build-up |
| Coronas (per group) | halogen (IDs 1–10) | 3 variants | slow alternate family |
| Coronas | strobe (IDs 11–20) | 3 variants | double-flash alternate family |
| Coronas | LED (IDs 21–30) | 3 variants | fast alternate family |

44 group patterns + 10 corona behaviours covering the full 0–30 corona
ID space (family by ID range, variant by position in family).

**Engine** (slot 0 of a 4-slot instance array = the player's vehicle;
the array is where AI instances attach later):

- Attach when the player enters an ELS-equipped vehicle: all
  controlled extras forced off, stage 0. The instance keeps running
  when the player steps out (ELS behaviour — a lit car stays lit);
  entering a different ELS vehicle shuts the old one down cleanly
  first. Entering a non-ELS vehicle changes nothing.
- **Stage semantics** (guide p.12): LSTG1 = SECL (+ steady burn);
  LSTG2 = SECL + PRML **LO** — only the `ExtrasActiveAtLstg2` extras
  (1 and 4 in POLICE.xml), PRML env intensity halved — + strobe/LED
  coronas; LSTG3 = all groups (SECL off if its `DisableAtLstg3`),
  WRNL, halogen coronas join, siren unlocked; cruise auto-off at 3 if
  the VCF flags it. Stage 0 = all ELS extras off + cruise per VCF.
- **Stage control: D-pad Left** cycles 0→1→2→3→0, only while the
  player is the **driver** of the ELS vehicle and the menu is closed;
  one feed line per change ("ELS: Stage 2").
- **Outputs**: `SET_VEHICLE_EXTRA` only on step changes (the wrapper's
  third parameter is `TurnOff` — inverted semantics handled), plus a
  500 ms re-assert pass (`IS_VEHICLE_EXTRA_TURNED_ON` vs desired) for
  the game's repair/damage extra resets. Env light:
  `DRAW_LIGHT_WITH_RANGE` per frame for lit extras with `AllowEnvLight`,
  anchored at the EOVERRIDE offsets via
  `GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS`, coloured by the VCF colour
  names. ACORONAS on the 40 ms clock: indicators are per-side exact
  (`SET_VEHICLE_INDICATOR_LIGHTS` per side; front/back groups share the
  side); headlights and tail lights have no per-side native, so a
  wig-wag step lights the pair together (`SET_VEHICLE_LIGHTS` 2/1,
  restored to 0 when the group deactivates; tail via
  `SET_VEHICLE_TAIL_LIGHTS`, restored from `GET_VEHICLE_LIGHTS_STATE`).
  **ReverseLights has no stock native — parsed and stepped, no output
  in v1.** Corona env glow: a small range light at each lit housing,
  scaled by the Crna classes, gated to `LodCoronaInitDistance` of the
  player.
- **Menu toggles** (Duty menu → **ELS page**, LB/RB flip pages):
  SECL / WRNL / Cruise as Auto-On-Off tri-states (manual On wins over
  stage rules incl. SECL `DisableAtLstg3`; Off kills the group at any
  stage), Takedowns and Scene Lights as On/Off when the VCF allows
  them (rows show `n/a` otherwise). Footer shows vehicle, stage, and
  VCF source (SD file / built-in / fallback). Takedowns = forward
  `DRAW_SPOT_LIGHT` flood from the lightbar + mirrored white env glow
  at the front quarters when `Mirrored`. Scene = two side floods
  (`IlluminateSidesOnly`) or one all-around sphere.
- **Steady burn approximation**: extras 10–12 (the ELS-controlled
  extras in no pattern group) held on from stage 1 when
  `UseSteadyBurnLights` is set. POLICE.xml ships it `false`, so this
  only affects custom VCFs that enable it.
- **Siren (approximation, flagged)**: at stage 3, while the player is
  in the vehicle, the stock vehicle siren is switched on
  (`SET_VEHICLE_SIREN`); leaving stage 3 or the vehicle switches it
  off. Tone blending (AdvancedHookV on PC) is not reproduced.

**Lighting defaults provenance**: the engine's global lighting table
(`g_elsLight` in main.cpp) mirrors ELS.ini's [ LIGHTING ] section, and
its built-in values are **StarkillerVv's "BETTER ELS Reflections"
ELS.ini** (uploaded 2026-10-17), not the stock all-1.0 multipliers —
so the light spill matches his tuned look out of the box:

| Value | Stock ELS.ini | Built-in (Better ELS) |
|---|---|---|
| EnvLtMultExtraLts Siz / Rng / Int | 1.0 / 1.0 / 1.0 | **1.3 / 0.3 / 1.8** |
| EnvLtMultTakedwns Siz / Rng / Int | 1.0 / 1.0 / 1.0 | 1.0 / 1.0 / 1.0 |
| EnvLtMultCrnaHalo Siz / Rng / Int | 1.0 / 1.0 / 1.0 | **1.0 / 0.5 / 1.1** |
| EnvLtMultCrnaOthr Siz / Rng / Int | 1.0 / 1.0 / 1.0 | **0.5 / 0.75 / 1.0** |
| LodCoronaInitDistance | 10.0 | 10.0 |
| Flash delays main / corona | 38 / 40 ms | 38 / 40 ms (unchanged) |

The multipliers scale the engine's all-1.0 reference constants per
light class: extras → range 7.0 m × 0.3 = **2.1 m**, intensity 3.0 ×
1.8 = **5.4** (tighter, hotter spill — the Better ELS look; cruise
draws at × 0.35 of that, stage-2 LO halves PRML again); headlight
corona glow → 2.5 m / 2.2; other corona glow → 2.25 m / 1.5; takedown
spot → falloff 40 m, intensity 8, cone angles scaled by Siz; scene
floods scale with the Takedowns class. `Siz` has no analogue in
`DRAW_LIGHT_WITH_RANGE` (it sizes corona sprites on PC), so it is
applied where a size knob exists (the spot cone) and carried in the
table for the rest. The table is one struct so a settings-folder
ELS.ini reader can override fields later — **no ini reader is built
in this phase**, per the task.

## C. Garages (LSPDFR-style)

- **Zone**: a station's `GaragePosition`, 3D distance ≤ **12 m**
  (garages sit below/inside stations). Sandy and Paleto carry no
  garage position in the decomp data (spawn only), so their zone
  anchors on the spawn position; Beaver Bush and Bolingbroke have
  neither and have no garage. 9 of 11 stations are garage-capable
  (asserted by the self-test).
- **Garage page**: while in a zone, the menu gains a third page
  (LB/RB flip: Duty → ELS → Garage). The page belongs to whichever
  station's zone the player is standing in; the vehicle list is the
  player's current agency (duty resolution: explicit selection wins,
  else the duty agency) + selected loadout — the same
  `DisplayAgency()` the Duty page uses.
- **Rows**: one per loadout vehicle (label = model name; value =
  `take` / `out` for the currently spawned one / `on duty only`),
  plus **Store Vehicle** when an LSPDNX vehicle exists.
- **Take a vehicle** (A on a row): staged, WAIT-free model load like
  the duty apply (5 s deadline, failure notified). On load:
  `CREATE_VEHICLE` at the station's `GarageSpawnPosition` with its
  spawn heading, `SET_VEHICLE_ON_GROUND_PROPERLY`,
  `SET_ENTITY_AS_MISSION_ENTITY` (no despawn), plate text **`LSPDNX`**
  (implemented — `SET_VEHICLE_NUMBER_PLATE_TEXT` is clean in this
  SDK), the previously spawned LSPDNX vehicle is deleted first (one
  tracked handle at a time), and a feed line confirms
  ("LSPDNX: police2 ready in the garage"). The spawned vehicle is a
  normal ELS vehicle: get in and it attaches per §A/B.
- **Store Vehicle**: the tracked vehicle within 30 m of the garage
  anchor is deleted (return-to-garage) with a confirmation; if it is
  elsewhere, a feed line says so. Storing works off duty; a tracked
  handle whose entity vanished (destroyed) clears itself silently.
- **Duty gating (implementer's choice, as briefed)**: the Garage page
  is available in-zone regardless of duty, but **taking a vehicle
  requires ON DUTY** — off-duty rows read `on duty only` and A posts
  the hint. (LSPDFR gates the whole garage; the page-visible variant
  keeps the store path reachable after a shift ends.)

## D. Self-test

`selftest.txt` header is now "(phase 2)" and gains a PHASE2 section
(failure also fails the boot notification):

```
PHASE2 els vcf extras=12 prml_lo=1,4 hl_pattern=1 OK
PHASE2 fallback sheriff src=3 OK
PHASE2 garage stations=9
PHASE2 PASS
```

Checks: the embedded POLICE VCF parses through the production parser
(12 ELS-controlled extras, PRML LO pair 1+4, cruise mask = extras 1+4,
headlight corona pattern 1 / tail 0); the fallback resolves for
`sheriff` (src=3, or src=1 if an SD VCF for sheriff exists); 9
garage-capable stations in the table.

## Hardware script

1. Install the new `lspdnx.nro` (and the mount-fixed host, as before).
   **Optional**: copy POLICE.xml to
   `switch/gtav-scripthook/settings/lspdnx-vcf-police.xml`.
2. Boot; confirm the self-test PASS notification and the PHASE2 lines
   in `settings/lspdnx-selftest.txt`.
3. Go **on duty at Mission Row** (Downtown station).
4. Head to the MRPD garage (below the station, ~434, −1014, 29). Open
   the menu (LB + D-pad Up), flip with **RB** to the **Garage** page,
   take a vehicle — it appears at the garage spawn with plate LSPDNX.
5. Get in. **D-pad Left** through the stages (best at night):
   Stage 1 — amber advisor chase (extras 7–9). Stage 2 — advisor +
   lightbar outer pair only (extras 1+4, dimmer env). Stage 3 — full
   bar + rear warning lights + headlight wig-wag + stock siren while
   seated. Stage 0 / back round — everything off except the dim cruise
   pair (extras 1+4 steady).
6. Menu → **ELS page**: the footer names the vehicle, stage and VCF
   source (`fallback`, or `SD file` if you did step 1's copy). Try
   SECL Off at stage 3, Cruise Off, Takedowns and Scene Lights on.
7. Drive back into the garage zone, Garage page → **Store Vehicle**:
   the car is deleted ("Vehicle stored"). Take another vehicle: the
   previous one is replaced, never duplicated.
