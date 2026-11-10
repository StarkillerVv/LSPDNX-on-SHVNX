# DPAD-DOWN BLOCK 2 — the recording prompts survived in the driver's seat

**Order:** follow-up to the 2026-11-09 D-pad Down block.
StarkillerVv's photo (2026-11-10 00:09) + confirmation
(00:12): on `8cacdeb7`, **in the driver's seat** of an
emergency vehicle, holding D-pad Down still opens the game's
recording hint pair — "A Start Recording" / "Y Turn On
Action Replay" over the minimap. The tones themselves are
fixed; this residue was the only remaining item.

**Candidate:** SHA-256
`e04b8f482bacff3d83004a20940ace71eafc6b665ae2dea6d49be0770ff97848`
· 1,085,440 B · ModuleId `3cd8f4e82028716526e8fea045fadc6a5395a57a`
⚠ **Size collision, now six-way:** 1,085,440 B is shared
with `3ae19147` / `f0a6c370` / `bdd42cc7` / `2d7f62fa` /
`8cacdeb7` — the SHA-256 is the only identity. Verify
before copying to SD.
**Supersedes:** `8cacdeb7` (tone counter address fix).
This build is `8cacdeb7` plus the block-context widening
below, nothing else (source manifest vs the delivered
`8cacdeb7` ZIP: exactly **one** file changed,
`src/dls_mem.cpp`).
**Base fidelity:** the untouched tree was clean-built
first and reproduced
`8cacdeb71ae5bd53e84c54ee4016767c991d9deb7f6c16c03754558f430f892c`
byte-for-byte; then the fix was applied.

## ⚠ CORRECTION (2026-11-10, after delivery — read first)

A late-completing full-tree search found the prompt
pair's drawer **inside** the source drop, in a subtree the
desk step missed (`script/dev_ng/singleplayer/`, not
`script/dev_ng/Code`). It reverses one conclusion below
and one hardware promise:

- The pair is drawn by the SP character-selector script,
  **`selector.sc`** (TheFeed posts `REC_FEED_1` "Start
  Recording" / `REC_FEED_0` "Turn On Action Replay",
  selector.sc:2609-2619), gated on
  `IS_SELECTOR_UI_BUTTON_PRESSED(FALSE)`
  (selector.sc:2521/2539). With that FALSE argument the
  function (selector_public.sch:153) returns TRUE on
  `IS_CONTROL_PRESSED(PLAYER_CONTROL, INPUT_CHARACTER_
  WHEEL)` **OR `IS_DISABLED_CONTROL_PRESSED(PLAYER_
  CONTROL, INPUT_CHARACTER_WHEEL)`** — the feed trigger
  reads the **disabled** state of control 19 **by
  design**. Disabling 19 therefore does **not** suppress
  the pair; it satisfies the trigger's second leg. The
  "read path — disables DO reach every ioValue reader"
  section below is true of ioValue readers in general and
  **false for this reader**, and hardware rows 1–3 below
  are wrong wherever they promise "no recording prompts":
  **this build does not remove the prompts in any car.**
- What this build **does** fix stands: the character
  **wheel** itself reads the button enabled-only (the
  selector display path passes `bCheckPlayerControl =
  TRUE`, selector.sc:677/1035/1241), so the disable kills
  the wheel wherever the block runs — and the widening
  extends that from the 14 config models to every
  emergency vehicle in the fleet table, where previously
  (ambulance/firetruk et al.) not even the wheel was
  blocked. His photo is consistent with exactly this:
  wheel already dead in his config car, prompts alive.
- The game's own suppression for the pair exists and is
  narrow: the script PROC
  `DISABLE_REPLAY_RECORDING_UI_THIS_FRAME()`
  (script_MISC.sch:1263) sets the script global
  `g_sSelectorUI.bReplayFeedDisabledThisFrame`, which
  `IS_REPLAY_RECORDING_UI_SAFE_TO_USE()` checks first
  (selector.sc:854). It is a the original PROC, not a native
  — but the SHVNX host exposes script globals
  (`getGlobalPtr(int)`, ScriptHookV-NX/include/
  extensions.h:53), so a per-frame plugin write of that
  one global in the driving context is the game's own
  suppression, with zero residue (the selector clears
  the flag itself every frame it is not set,
  selector.sc:706). It is gated on one unproven input:
  the **global index** of that field in build 2699's
  selector layout, derivable only from the compiled
  selector script (RPF extraction + bytecode analysis).
  That derivation is a separate research step, NOT part
  of this build. Until it lands, the prompts on a Down
  hold are vanilla selector behaviour — they appear on
  any sustained hold in SP, block or no block.

The original text below is preserved as written; the
gating audit in it remains correct as far as it goes (it
convicts why the block — and with it the wheel block —
could not run in config-less emergency vehicles), but its
read-path section and the hardware sheet's prompt
promises are superseded by this correction.

## Desk verdict (convicted before building)

### 1. What draws the pair, and what input gates it

- The pair is the game's Rockstar Editor help, driven by
  the **INPUT_REPLAY_\* control family** — on this pad the
  secondary start/stop control (289,
  `INPUT_REPLAY_START_STOP_RECORDING_SECONDARY`) reads held
  while D-pad Down is held. Conviction chain, all previously
  established and re-verified for this build: the dev_ng
  `commands_pad.sch` CONTROL_ACTION enum (288/289/302/170
  counted directly, reproducing core.h's constants); the
  flaw register's G-12 entry (his photo, 2026-10-19 22:12 —
  the same pair surfaced under a plain menu-navigation
  hold); the original build's own menu capture, which
  disabled exactly 288 / 289 / 302 against the same leak
  (`lspdnx/globals.sc`, `LSPDNX_MENU_CAPTURE_INPUT`).
- The pair's exact drawing routine is **not in the source
  drop**: the SP script sources are absent from the 2699
  tree, and a full-text sweep of the C++ tree finds **no
  C++ consumer** of 288 / 289 / 302 outside
  `CReplayControl`, whose own text keys (REC_FEED_*,
  REPLAY_RECORDING — the only replay strings present in
  `elf_main.elf`) are feed tickers, not this pair. The
  drawer is therefore a game script or the frontend movie,
  reached through the ioValue layer either way — which is
  what the next point settles.
- **Read path — disables DO reach every ioValue reader.**
  `ioValue::GetValue` (rage/base/src/input/mapper.cpp)
  returns `CENTER_AXIS` for a disabled input unless the
  reader explicitly passes `F_READ_DISABLED`; the script
  native `IS_CONTROL_PRESSED`
  (`CommandIsControlPressed`, game/script/commands_pad.cpp)
  reads `GetValue(action).IsDown()` with default options,
  and `CReplayControl`'s frontend-control accessors
  (`GetReplayStartStopRecordingSecondary().IsDown()`,
  game/control/replay/ReplayControl.cpp:536-537) go through
  the same ioValue. So a block that is actually running —
  family disabled in groups 0+2 — suppresses the trigger
  on every evidenced read path. (The one `F_READ_DISABLED`
  reader in the vehicle code is the horn path in
  Vehicle.cpp, a different surface; `DISABLE_ALL_CONTROL_
  ACTIONS`' replay side effect — `CReplayControl::
  SetControlsDisabled`, an out-of-control latch — was
  considered and rejected: it cannot be used per-action and
  disabling ALL actions while driving would kill driving
  input itself.)

### 2. Was the block running? — the gating audit (the conviction)

The shipped block sat in `DlsTick` **below** the instance
gate, as:

```cpp
if (!in.veh || !in.cfg) return;
...
if (driving && cur == in.veh) DlsDownBlockInput();
```

The DLS instance binds only when `DlsResolve` returns a
config for the current car's model (dls.cpp): an SD
`dls-<model>.xml` if present, else the **embedded default
set — 14 models**. Auditing that gate against the fleet
name table (`kVehicleNames`, dls.cpp — 31 models, "the
emergency fleet only") gives the states where the player
can be in the driver's seat of an emergency vehicle while
the block **cannot run at all**, siren on or off, DLS
master setting irrelevant:

- **Config-less emergency models never bind an instance:**
  `ambulance` and `firetruk` — both config-less **by
  design** (Phase 4: "ambulance + firetruk get NOTHING") —
  plus `pbus`, `riot2`, `police5`, `policeb2`, `polmav`,
  `buzzard`, and the `pol*` online models (polimpaler5/6,
  poldorado, polcaracara, polterminus, polgauntlet,
  poldominator10, polcoquette4, polgreenwood, polfaction2),
  which are named in the fleet table but carry no embedded
  default. In any of these cars `in.veh` stays 0, the
  early return fires every tick, and `DlsDownBlockInput`
  is unreachable.
- **A stale binding closes it in any other car:** the
  instance is not detached by entering a config-less car
  (by design — the lit car keeps its pattern), so
  `cur == in.veh` is false there and the block stays off
  for the whole drive.
- Ruled out by the same audit: `PlayerReady` is a trivial
  predicate (ped exists, not dead — true throughout any
  drive), and the seat native behind `driving`
  (`GET_PED_IN_VEHICLE_SEAT`) is proven live by the tone
  surface in the same build, which computes `driving`
  identically and held FAST all evening. The DLS master
  setting is also not a suspect: the block was placed
  before the `dlsOn` predicate and was never gated on it.

His test context beyond "driver's seat of an emergency
vehicle" is unknown — but it does not need to be known:
the gate above is a proven hole in the ordered context
("when in an emergency vehicle"), wide enough to contain
the photo, and it is the only evidenced one.

## The fix

One call site moved, one gate widened — the id set, the
capture, and every consumer are untouched:

- `DlsDownBlockInput()` itself is **unchanged**: 187 / 19 /
  20 plus `CaptureReplayControls()` (170 / 288 / 289 /
  296–328 / 349), groups 0+2.
- The call now sits in `DlsTick` **immediately after the
  `driving` computation, before the instance gate**, gated
  on a context computed from the current vehicle alone:

```cpp
if (driving && cur &&
    VehicleModelKey(uint32_t(ENTITY::GET_ENTITY_MODEL(cur))))
    DlsDownBlockInput();
```

  `VehicleModelKey` is the tree's own emergency-fleet
  definition (it names the 31-model emergency fleet only;
  nullptr = not an emergency vehicle). The block therefore
  now runs while he is driving **any** recognised emergency
  vehicle — config or config-less, siren on or off, DLS
  setting on or off, instance bound or not — and still
  ends the same frame he leaves the driver's seat or the
  vehicle stops being an emergency model. For config cars
  the relative order is unchanged: the block still
  precedes the Down classifier in the same tick (disable
  first, then sample through the disable), so the tone tap
  and the mute hold read exactly as before.
- Nothing else changed: no DLS config was given to
  ambulance/firetruk (their lights/tones remain stock —
  this is an input block only), the Down classifier, the
  tone machinery (0x1356 counter, state-observed
  re-entry), the mute model, `DlsSirenStep`, Phase 4, the
  megaphone and the icons are all untouched.

Stated plainly, the one residue this fix cannot speak to:
if a hold **begins on foot** (stock by design) and
continues into the seat, a prompt posted during the
on-foot frames lives out its own display time — the block
stops it being refreshed from the first seated frame, but
no input-side fix can un-post what vanilla already posted.
A hold that begins in the driver's seat is covered from
its first frame.

## Gates

- Fingerprint audit **5/5** · signature audit **PASS** ·
  post-checks **PASS** (both builds).
- Clean build == incremental build **byte-identical**
  (`e04b8f48…` from both; the incremental recompiled
  exactly one unit, `dls_mem.cpp`).
- Host suite **154 passed / 0 failed** (unchanged — no
  host-covered function was touched).
- Self-test census **112, unchanged** (no Check sites
  added; this is a runtime input block).

## Hardware sheet

Setup: Sapphire pack installed as usual; this NRO loaded.

1. **Police car (config car — the Stanier), siren OFF:**
   hold D-pad Down ~2 s → **no recording prompts, no
   character wheel.** (No mute/tone expected with the
   siren off — this row is purely the block.)
2. **Same car, siren ON, sounding stage** (Stage 2 on the
   Stanier; Stage 1 is mute-authored): hold D-pad Down
   ~2 s → mute toggles ("Siren muted" feed line), **no
   prompts, no wheel**. Tap Down → the tone still cycles.
   Hold again → unmute, still clean.
3. **Ambulance or fire truck** (the config-less pair —
   the newly covered context): get in the driver's seat,
   siren on or off, hold D-pad Down ~2 s → **no recording
   prompts, no character wheel.** Lights and siren stay
   completely stock in these two — only the Down leak is
   blocked.
4. **Civilian car:** hold D-pad Down ~2 s → **stock**:
   the character wheel surfaces exactly as vanilla.
5. **On foot:** hold D-pad Down → **stock**, as vanilla.
6. Bring back `stations.txt` if anything above misbehaves.

## Deliverables

- `lspdnx-e04b8f48.nro` — SHA-256
  `e04b8f482bacff3d83004a20940ace71eafc6b665ae2dea6d49be0770ff97848`,
  1,085,440 B (⚠ size collision above — verify the hash).
- `lspdnx-src-e04b8f48.zip` — SHA-256
  `58e49938b23ccd69638024271dccbd6c65a3554e3b70b31e38a4eb933386b613`,
  857,800 B; the built tree (74 files, the `8cacdeb7`
  ZIP's list), contents verified byte-identical to the
  built tree.
- This report at `docs/DPAD-DOWN-BLOCK-2-REPORT.md`
  (+ root copy `DPAD-DOWN-BLOCK-2-REPORT.md`).
