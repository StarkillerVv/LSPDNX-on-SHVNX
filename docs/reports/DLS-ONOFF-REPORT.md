# DLS ON/OFF OPTION — build report (2026-11-01)

StarkillerVv's spec (2026-11-01): a saved DLS setting, default **On**.
On = everything exactly as today. Off = the player's car runs the stock
siren only, and (Off mode only) a traffic stop initiates only while the
siren is sounding and ends when the lights are switched off.

## Candidate

- **SHA-256 `091c777a5c7bc675f4488d5ce75ee8098e5552a39841ab972b3a55556341ed3f`**
- Size **991,232 B** — ⚠ the same size as the diagnostic `369e7af9`;
  the SHA-256 is the only distinguisher. Verify before copying to SD.
- ModuleId `8bd0728ac59a713f9ab5ab2832219b037eba609f`
- File: `~/workspace/lspdnx-091c777a.nro`
- Source ZIP: `~/workspace/lspdnx-src-091c777a.zip`
  (SHA-256 `0ba5eddbde047a543a2ff9ba011a48ce07fedba4db193a3c0baeb845d9aa7cfd`,
  66 entries, integrity PASS, contents verified == tree)

## Baseline proof (Step 0)

The tree carried the diagnostic backup instrumentation (candidate
`369e7af9`). `src/backup_pursuit.cpp` was restored from
`~/workspace/lspdnx-src-748260fb.zip`; afterwards the whole `src/`
tree diffed **empty** against that snapshot and the sorted
per-file SHA-256 listing hashed identically
(`62866f4f…` both sides). The candidate is therefore
**748260fb + this feature only**: the 48-file manifest delta below
does not include `backup_pursuit.cpp`.

## Changed files (8 of 48) — one line each

- `src/tools.h` — pack/unpack prototypes widen 6 → 7 values.
- `src/tools.cpp` — word 6 pack/unpack + sanitize; the legacy-record
  case inside the existing `ToolsStoreSelfTest` now also proves
  word 6 == 0 decodes as DLS On, and an Off value round-trips.
- `src/core.h` — `ToolsStore` gains `dlsOff` (word 6), wired into
  Load/Save.
- `src/dls.h` — declarations: `DlsEnabled()`, `DlsSirenGateState()`.
- `src/dls_mem.cpp` — the predicate + gate-state helper, the tap
  gate, the Off-entry teardown, the DlsTick steering, and the
  menu row (count 4 → 5, row 4 "DLS", its adjust, Stage/Config
  inert while Off).
- `src/ped_menus.cpp` — the stop initiation gate (ctx term +
  gate-state siren read) and the siren-off watcher's mode-aware
  sample.
- `src/pullover.cpp` — StopBegin / StopEnd blip-baseline reads
  routed through `DlsSirenGateState` (the gate's own units).
- `src/selftest.cpp` — one expected constant in the existing
  Check1 menu check: `ToolsMenuRowCount() == 10` → `== 11`,
  because the Tools page's DLS section genuinely gains the row.
  No check added or removed.

`tools/` and the build scripts are byte-identical to the baseline.

## Store design + backward compatibility

The setting rides the existing LXP9 tools store
(`SavedSettings<8>`, tools-a.bin / tools-b.bin), word 6 — a word
`ToolsPack` previously always wrote as zero and `ToolsUnpack`
ignored. **Off is the marked state:** `dlsOff = 1` is stored;
zero/absent means On.

- A v0.9.3 tools file (no field; word 6 == 0 by construction)
  loads with `dlsOff = 0` → **DLS On**. Proven in-source by
  `ToolsStore::Load` (field initialiser 0, overwritten only from
  the unpacked word) and exercised by the extended legacy case
  in `ToolsStoreSelfTest` (hand-built pre-field record
  `{1,1,0,70,0,0,0,0}` → `lv[6] == 0` required, and the round-trip
  vector carries `dlsOff = 1` through pack→unpack).
- No record at all → the field initialiser stands → On.
- The flip saves immediately (`st->Save()` in the row adjust),
  like the Tools page's other persisted rows.

## The predicate

`bool DlsEnabled()` (dls_mem.cpp) = `!g_toolsStore ||
!g_toolsStore->dlsOff` — a missing store reads as the default,
On (the boot window before Run publishes the store). Every
Off behaviour keys off this one predicate.

## Off-mode write cessation — every DLS write site, named

Player-car write sites of the DLS runtime and how each is gated:

1. **Settings-table writes** (`DlsMemApplyMode`: sequence records,
   header BPM word, head/tail words, colour words) — reachable
   only through `DlsMemSync` with a wanted id. DlsTick now passes
   `DlsMemSync(dlsOn, …)`: while Off the desire is inactive, so
   the sync performs the full snapshot restore
   (`DlsMemRestoreApplied` — the Stage 3 path's own machinery)
   **exactly once** if a block was written, clears its applied
   state, and every later call returns at the
   `!apActive && !wantId` guard. No compose/BPM/head-tail write
   can occur while Off.
2. **Siren-owner writes** (`DlsSirenTick`: the siren="off" stage
   latch's `SET_VEHICLE_HAS_MUTED_SIRENS` asserts and
   `SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON`) — `DlsSirenTick` is not
   called while Off. The one hazard — a latch already holding the
   car when the flip lands — is released **once** at entry by
   `DlsOffEnterInstance`, applying `DlsSirenStep`'s own Auto/exit
   row (the manual toggle's current latent back onto the vehicle,
   ACT_AS_IF restored to the live engagement), then the latch
   record is cleared. Log line: `siren rt: latch released (DLS
   off)`.
3. **Buffer-pin array writes** (`DlsPinTick`) — not called while
   Off; `DlsPinStandDown()` runs at entry and in the Off branch
   (when disengaged it is bookkeeping only — it writes no memory;
   any pin content inside the settings block is undone by the
   sync's snapshot restore above).
4. **Indicator stepping** (`DlsRunInstance`:
   `SET_VEHICLE_INDICATOR_LIGHTS` driven by the stage's indicator
   items) — not called while Off; a pair left driven mid-pattern
   is stood down once at entry with the same two off-writes
   `DlsShutdownInstance` uses.
5. **Stage changes** — the D-pad Left tap is gated inside
   `DlsDleftCycleTap` (no step, no "DLS: N" feed); the menu
   Stage and Config rows return inert while Off (before any
   instance mutation).
6. **The one surviving siren touch, by spec:** the D-pad Left
   **hold** mute toggle (`DlsDleftFireHold` —
   `SET_VEHICLE_HAS_MUTED_SIRENS` only, on a deliberate hold) is
   NOT gated; the tap/hold classifier keeps running in Off so
   the hold classifies exactly as today.

Deliberately NOT gated (named so the scope is explicit):

- `HeadlightTick` — not part of the DLS runtime.
- The garage-preview siren audition's own `DlsMemSync` calls in
  duty.cpp — a separate sync owner that already outranks the
  instance sync in On mode; unchanged in both modes.
- `DlsMemTick` — the boot table locate; reads memory, writes
  nothing to any car.
- Backup AI / callouts / custody — never DLS-driven; untouched.

Entering Off at boot or car entry with the setting already Off:
nothing was ever applied in that regime (any earlier apply was
restored at the flip that turned the setting off, by the sync in
that same tick — the sync is not seating-gated), so the restore
is vacuous and the cessation argument holds from the first tick.

## Pullover wiring in Off mode

- **Initiation gate** (ped_menus.cpp idle branch): the ctx term
  `g_dls.stage == 3` becomes
  `(DlsEnabled() ? g_dls.stage == 3 : sirenNow)`, where in Off
  `sirenNow` is the **sounding** state (see below). Consequences,
  all intended: a stop can latch only on a tick where the siren
  sounds; the gesture window cannot outlive the sound (a muted
  or silenced car fails ctx and the window dies with it —
  silently, the stage gate's own refusal shape); the blip edge
  in Off is the sounding rising edge (siren switched on and
  audible). On mode's gate is the unchanged Stage 3 term.
- **The gate's siren read** `DlsSirenGateState(veh, nativeOn,
  nativeAudioOn)`: On → `DlsSirenEffectiveOn` (the long-standing
  effective read); Off → `nativeOn && nativeAudioOn` (raw
  `IS_VEHICLE_SIREN_ON` + `IS_VEHICLE_SIREN_AUDIO_ON`).
- **Baselines**: StopBegin's prime and StopEnd's readback now
  use the same gate read, so the baseline and the idle sample
  speak the same state in both modes (the §11 edge arithmetic
  is preserved).
- **Stop end** (the armed + debounced siren-off watcher in
  ped_menus.cpp): On → the effective state, exactly as before;
  Off → the **raw** `IS_VEHICLE_SIREN_ON` sample. Lights
  switched off reads off → `StopEnd(kStopSirenOff)` with the
  same `end why=sirenoff` semantics; a mute (audio off, system
  still on) reads on → the stop holds. The watcher has no
  dependency on the DLS latch in Off (the latch cannot exist
  there — `DlsSirenTick` never runs).
- **Toggling mid-stop**: the flip touches no stop state — the
  watcher reads the mode per sample, so a stop live at the
  flip simply continues under whichever end rule the current
  mode gives it (in Off, lights-off ends it — that IS its
  rule). Initiation-only stands: no flip starts or ends a stop.

## On-mode neutrality — every shared-path hunk

- **DlsTick sync call**: the argument is `dlsOn`, which is
  `true` whenever the setting is On (the default and the only
  state pre-feature builds knew) → identical call.
- **Siren/pin/run-instance block**: gated on `dlsOn` in an
  `&&` with the pre-existing scene-owns term; with On the
  condition reduces to the shipped one.
- **DlsDleftCycleTap**: one early return under `!DlsEnabled()`;
  unreachable while On.
- **Menu adjust**: the row-4 branch and the Off guard both sit
  outside the On path; rows 0/1 behave identically while On.
  The Stage/Config rows' display is untouched.
- **Idle gate (ped_menus)**: On → `DlsSirenGateState` returns
  `DlsSirenEffectiveOn(cur, nativeOn)` — the identical value
  the shipped expression computed; ctx takes the
  `g_dls.stage == 3` arm. One added cost: the audio native is
  read (read-only) to fill the helper's third argument when
  its probe passed; the On branch discards the value.
- **Watcher (ped_menus)**: On → `DlsSirenEffectiveOn(officerVeh,
  sirenNative)` with `sirenNative` carrying the shipped
  expression's exact short-circuit value. Identical sample.
- **StopBegin / StopEnd baselines**: On → the helper returns
  the effective read, as shipped (plus the same discarded
  read-only audio query as the gate).
- **Store pack/unpack**: words 0–5 pack, unpack and sanitize
  identically; word 7 still zeroed. Word 6 is new payload in a
  previously-zero word. `ToolsStore`'s other fields and their
  Load/Save order are untouched.
- **Self-test**: census unchanged (below); the Check1 menu
  expectation moves 10 → 11 only because the row count it
  verifies genuinely grew by the new row.

## Self-test

- Census **181 — unchanged** (Check 9 / Check1 10 / Check2 162,
  `.campaign/split/census.py`). The persisted-default proof
  rides **inside the existing** PHASE7 tools-settings check
  (`ToolsStoreSelfTest`): the round-trip vector now carries the
  Off marker as its 7th value, and the pre-field legacy record
  must decode word 6 as On. No new check was added.
- Side-effect sweep (per the standing discipline): the extended
  self-test still does pack/unpack on stack arrays only — no
  store instance, no setter, no persisted write. The menu pin
  change asserts a *count*, nothing else.

## Gates

- Incremental `./build-inc.sh`: fingerprint **5/5**, signature
  audit **PASS**, post-checks **PASS**; 15 units recompiled
  (the core.h / tools.h fan-out: core, selftest, doorlock,
  tools, records_computelink, traffic_manager, custody,
  callouts, backup_pursuit, dls, dls_mem, duty, pullover,
  ped_menus, menu).
- Clean `./build.sh`: same audits PASS; output **byte-identical**
  to the incremental build (direct `cmp`).
- Tests NRO preserved: `.campaign/lspdnx-drawsoff-cr03.nro`
  = `82d2bda5…` after both builds.
- `TASK_ARREST_PED`: 0 in source, 0 in the binary.
- Badge strings in the binary: "v0.9.3" ×1, "v0.9.2" ×0.

## Hardware rows (simple words) — NOT TESTED

Everything above is source-level. These rows are StarkillerVv's
to run:

1. **Fresh boot, setting never touched:** DLS is On — stages,
   the "DLS: N" tap cycle and the Stage 3 stop rule all work
   exactly as on v0.9.3.
2. **Flip DLS Off in the menu** (DLS page, last row): the car
   goes stock at once — a lit stage's pattern/BPM/head-tail
   restore to stock, a siren="off" stage's mute/has-siren_on
   latch is given back. Stage keys and the Stage/Config menu
   rows now do nothing.
3. **Off, in the car:** L3 works the stock siren. Hold D-pad
   Left: the sound mutes/unmutes, same as before.
4. **Off, stops:** with the siren sounding, a stop can start
   (blip it on, or horn-tap while it sounds). With the lights
   on but the sound muted, no stop starts. During a stop,
   muting does NOT end it; switching the lights off DOES —
   the usual "Traffic stop ended".
5. **Flip back On:** stages, the cycle and the Stage 3 stop
   rule are back, on the car and stage as they stand.
6. **Reboot:** whichever way the switch was left is the way it
   boots — and a tools file saved by v0.9.3 (never heard of the
   switch) boots with DLS On.
