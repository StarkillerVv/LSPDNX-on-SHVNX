# Radar + ALPR — as built (2026-10-19)

**Current-state header corrections (item 16, 2026-10-20).**
The build pin below is this doc's original build; the shipped
state today differs in four summary points, corrected here and
in the sections they head: (1) the Tools page carries a shared
**Radius** row (row 4) — one radius (10–100 m, 5 m steps,
default 70) is both the radar range and the ALPR envelope;
(2) the radar lock model is **capture-per-vehicle** — every
speeder gets its own beep + feed card + 60 s blip (cap 4
standing captures), there is no single lock slot; (3)
**emergency vehicles are excluded** from both systems
(`ToolsEmergencyVehicle` — the emergency-fleet model table,
sirens running or not); (4) the radar readout is a single
**bottom-centre line** (`ToolsDrawRadarReadout`: "Speed
Radar: <speed> MPH/KPH", red over threshold) — the 62-draw
panel this doc's census-era text describes is retired.

Build: 479,232 B, SHA256 `408110d93bb8dc981909f0d1f4876bf4300f9795c636387d70de59d5b2ac6d4e`,
ModuleId `a801085973de9e6564024d3d8a210e5328242a74`, on baseline 3c1127f4 (headlight fix).
Fingerprint audit 5/5, signature audit PASS, post-checks PASS, byte-identical
double build. Implements docs/RADAR-ALPR-PREP.md (SpeedRadarLite + ALPRLite
1.5.4.3 ports) with StarkillerVv's menu decision: **Speed Radar toggle, ALPR
toggle, then DLS — on a new main-menu page "Tools"**.

## The Tools page (page 13, family 0, tab "Tools", title "LSPDNX - TOOLS")

Rows, in his order:
0 Speed Radar (On/Off) · 1 Radar Mode (Auto/Front/Left/Rear) ·
2 Radar Threshold (±5 steps, wraps 5–200) · 3 Radar Units (MPH/KPH) ·
4 Radius (shared radar range + ALPR envelope, clamped 10–100) ·
5 ALPR (On/Off) · 6–9 the DLS section (Stage / Config / Vehicle / Fleet Test).

- The DLS rows are the same `DlsMenuRow/AdjustRow/Footer` cores at offset
  `kToolsDlsBase = 6`; Fleet Test still fires on A at its row.
- Page 1 (DLS) keeps its number and row code — the defensive draw branch and
  the menu dispatch still serve it — but `MenuPageInMenu(1)` is now false:
  the standalone DLS page has left the main-menu cycle (same mechanism that
  retired pages 2, 7 and 9). The main menu is now {10 Scene, 13 Tools,
  15 Dispatch}.
- LB+Up opens on Tools (was DLS), stop or no stop; the Pullover menu
  opens only via LB + D-pad Left during a stop.
- Settings persist in a journaled store, tag **LXP9** (0x4C585039),
  `tools-a.bin`/`tools-b.bin`, stack-local in Run() like every other store.
  Words: radar on, ALPR on, mode, threshold, units. Defaults = the PC INIs:
  both on, Auto, 70, MPH. The threshold is stored in display units;
  flipping units converts it (×1.60934 / ×0.621371, re-rounded to the
  5-step grid) so the trap set is the trap kept.
- Self-test asserts the new shape: `MenuFamilyOf(13)==0`,
  `!MenuPageInMenu(1)`, `ToolsMenuRowCount()==10`.

## Shared gating

Both systems run only **on duty, in a DLS-fleet police vehicle** (the
CompuTeLink test: `OfficerVehicle` + `DlsFleetFor(VehicleModelKey)`), and
both **auto-suspend** through one predicate, `ToolsSuspended()`:
a traffic stop is active, or the menu / CompuTeLink shell / TM placement /
garage scene / Mark Position / fleet test owns the screen. **Pursuits and
callouts do not exist in the mod yet**, so their states cannot be read —
when those subsystems land, their states join this one predicate; that is
the seam, named here rather than faked. Blip housekeeping (expiry, the
stop claiming its flagged car) runs even while suspended.

## Speed Radar

- Sweep every 250 ms over the `GET_ALL_VEHICLES` census (own scratch
  buffer, ≤128 walked, out to the shared **Radius** — Tools row 4,
  clamped 10–100 m, default 70): candidates are driven cars (seated
  driver, **never an emergency vehicle**) in an active zone; the
  fastest wins. Zones are cruiser-heading quadrants
  (`ToolsZoneOf`, dominant-axis, 2 m deadband): Front / Left / Rear.
  Auto = cruiser under 0.5 m/s → Front+Rear (trap), moving → Front+Left
  (oncoming). Speeds `GET_ENTITY_SPEED × 2.23694` (MPH) / ×3.6 (KPH).
- Readout: a single **bottom-centre line**, drawn from standing state
  every frame (never rebuilt): `Speed Radar: <speed> MPH/KPH` at
  y 0.943, scale 0.45 — **red over threshold**, near-white otherwise.
  (This replaced the 62-draw panel — header, zone chips, big speed,
  LIMIT line — in the Speed Radar full-replace round; the FLAGGED
  hint rides the flag mirror below, not a panel.)
- Capture (per vehicle): a fastest-over-threshold target is
  **captured** — every speeder gets its own standing capture (cap
  4): alert beep, feed notification
  `Radar: <Model> (<Colour>) clocked <spd> (limit <thr>)`, a red
  60 s blip on the car, and the **flag** mirror (the newest live
  capture). A captured car cannot re-capture inside its own 60 s
  window; there is no single lock slot.
- **The stop link**: the pullover tick's acquisition sweep consults
  `ToolsFlaggedVehicle()` first — if the flagged car passes the ordinary
  `StopCandidate` test it becomes the sweep's target instead of the
  fan's pick. Nothing else changes: same horn/blip latch, same DLS
  stage-3 gate, same stop. While the flag is live the panel prints
  `FLAGGED: <model> - horn / siren blip to pull over`. When the stop
  begins on the flagged car, the tools tick retires the flag (the stop's
  own blip takes over); flags also expire at 60 s.
- The colour word comes from `GET_VEHICLE_COLOURS` through the 27 paint
  ids shipped MG itself names (`util_vehicle_catalog.sch`'s LSC table,
  inverted). A colour id outside that set prints the model alone —
  no guessed colour names.
- **Model names (2026-10-19, StarkillerVv: "i want the model name of
  the game")**: the `<Model>` in the lock notification and the
  FLAGGED hint is `VehicleModelName`'s display resolution — the
  game's own name for the model first
  (`GET_DISPLAY_NAME_FROM_VEHICLE_MODEL`, probe-gated, accepted
  strings copied into a 32-slot per-model cache so the per-frame
  hint never re-lookups), then the fleet table's key, then
  "unlisted". It never returns null (the CR-01 hardening at both
  sites stays). The DLS binding/fleet-test path keeps the separate
  `VehicleModelKey` table lookup — config filenames never see
  display strings.

## ALPR

- Scans are event-shaped since the optimization restructure (below):
  per quadrant (FL/FR/RL/RR vs cruiser heading, 45 m)
  the nearest vehicle is read — plate via `GET_VEHICLE_NUMBER_PLATE_TEXT`
  (through the records layer's `VehPlateOf`). Parked cars read too;
  the cruiser itself never does. A soft beep sounds per read.
- **Flags — rolled once per plate, remembered in the CompuTeLink vehicle
  cache** (`VehRec.alprFlag/alprSet`). The consult (`ToolsAlprFlagFor`):
  - Record already in the store (§19 stop roll, computer lookup, court):
    the flag derives from standing truth — priority stolen >
    registration > insurance > owner (one flag must win). Expired-vs-none
    splits 70/30 deterministically off the plate. Owner facts read
    through `ownerSeed` into the durable person records (wanted, then
    licence 0/1→none, 2→expired, 4→suspended, 5→revoked); with no
    person record, light deterministic rates (2% wanted, 5% licence).
  - ALPR-first (the read created the record): the full BejoIjo roll —
    20% hit; categories 25/25/15/10/25; subtypes none 30/expired 70,
    licence none 20/expired 50/suspended 30 — and the roll **writes the
    record**: paperwork/stolen booleans set from the flag, and owner
    flags create a durable person record (`RecEnsure` + save) carrying
    the wanted/licence state. The computer can never disagree with the
    ALPR afterwards.
  - The roll is a pure function of the plate (FNV-1a + xorshift stream),
    so it is stable across sessions; verified offline: 35 hits / 200
    synthetic plates (17.5%), category spread ≈ the INI weights.
- The CompuTeLink vehicle card gains an `ALPR` row (the flag text, same
  wording as the feed) whenever the plate has been read and flagged.
- Hit (flag ≠ 0): alert beep, feed `ALPR HIT: {plate} - {flag}`, a red
  alert card pinned at the top of the ticker, a red 60 s blip on the
  car. The INI's 30 s silence (`SilencePeriodAfterHit`) gates the alert
  actions after a hit; the ticker still records silenced reads.
  - Alert card lines (top → bottom): `ALPR HIT` title (0.32), the
    plate (0.40), the reason (flag text). The reason line's scale was
    raised 0.24 → 0.30 (StarkillerVv's photo order 2026-10-19: "Make
    alpr hit last row a little bigger so it can be read") with its top
    nudged 0.052 → 0.050 so the taller glyphs stay inside the same
    card box (0.148 × 0.064, position unchanged). Fit proof (tree
    metrics `kMenuK × MenuTextEm × scale`): the longest reason the
    system can produce, "Owner: licence suspended" (11.783 em),
    renders 0.1202 wide at 0.30 against the card's 0.148 — fits with
    margin (clip would start at 0.369).
- Ticker: right-edge stack of the last 6 reads as plate-style cards
  (plate, quadrant tag, status chip — green clear, amber expired-class,
  red hit), newest on top; the pinned alert card sits above them until
  it expires or its car despawns.
- Adaptation, documented (revised by the optimization restructure):
  a plate the ALPR read within 60 s is not re-read or re-rolled —
  the dedupe stamp (`VehRec.alprReadAt`) lives in the vehicle cache
  itself (the PC build re-reads continuously; beside a parked car
  that beeps every scan forever). The flag consult is cached either
  way.
- `stations.txt` gains a Tools line (reads / hits / overspeeds / sweeps).

## Natives (verified in dev_ng + shipped/original usage)

- `GET_ENTITY_SPEED` — commands_entity.sch:284, 0x207d53f9e0190691;
  also the TM spike/braking code's own call.
- `GET_VEHICLE_NUMBER_PLATE_TEXT` — commands_vehicle.sch:1341,
  0x80d16db58890b7bc; already probed as `g_cn.plateText` (CompuTeLink +
  the garage's plate write).
- `PLAY_SOUND_FRONTEND` — commands_audio.sch:594, 0x91dfc8f68f6d9b05;
  shipped usage openallinteriorsnx `mg_vendor.sc` with
  `"HUD_FRONTEND_DEFAULT_SOUNDSET"`.
- `GET_VEHICLE_COLOURS` — commands_vehicle.sch:1496, 0xdca20dba52b32eec;
  shipped usage `util_vehicle_catalog.sch`.
- `GET_ALL_VEHICLES` — the Traffic Manager's census probe, shared shape.
- Blips reuse `StopRemoveBlip` + the graveyard janitor (verified remover).

## First-use items for hardware

1. **Bee
...[truncated 713 chars]
## Optimization restructure (2026-10-19)

Build: 749,568 B, SHA256 `6d68b6f96abb5d04788d814c0af9522072afad31d4f51b7f6461d08e4660035b`,
ModuleId `ae9b2c59e08934d247eb43a9b366e86476248ac0`, on baseline 1415d814
(CompuTeLink build). Fingerprint 5/5, signature PASS, post-checks PASS,
byte-identical double build, TASK_ARREST_PED census 0 (source + binary).
StarkillerVv's order after crash #3: "try to make radar and maybe alpr
less resource hungry". Both systems now run on the Callouts
optimization contract. **Behaviour is unchanged** — same modes
(Auto/Front/Left/Rear), zones, threshold/units semantics and readings,
same lock rule (fire once per acquisition, peak tracked, 2.5 s release,
60 s flag), same beep + feed + blip outcomes, same ALPR flag weights
and outcomes, same Tools page rows and LXP9 settings.

- **One 250 ms poll does all the world-entity work** (`ToolsPoll`,
  `kToolsPollMs` — the shipped sweep timer's own value, now shared):
  the context probe (`ToolsContext`: player ped, officer vehicle,
  fleet test) runs at 4 Hz instead of every frame; the radar sweep
  runs inside the poll with the cruiser's coords fetched once and
  shared with the ALPR schedule. The sweep itself is untouched —
  same `GET_ALL_VEHICLES` census, same candidate walk (capped at
  128 existence checks per sweep, as shipped), same zone/speed math.
- **Per-frame work is housekeeping + panel draws only.** Flag/alert
  expiry and existence housekeeping still runs every frame (it did,
  and it is two bounded checks). The panels draw from state the poll
  cached: target/peak/zones are sweep outputs, and the zone chips
  read the sweep's cached active-zone triple instead of re-sampling
  `GET_ENTITY_SPEED` per frame. The draw gate re-checks
  `ToolsSuspended()` per frame — it reads only subsystem state (no
  natives), so the panels still vanish the same frame another UI
  takes the screen; leaving the cruiser is picked up at the next
  poll (≤ 250 ms, the poll class's accepted latency). With both
  systems off, the tick makes no Tools native calls beyond the
  housekeeping.
- **ALPR scans are event-shaped** — no continuous traffic sweeps.
  A scan is earned by: the context going live; the cruiser covering
  **10 m** since the last scan (new traffic inside the 45 m read
  envelope); or a **15 s backstop** (a car that pulls in beside a
  parked cruiser is still read, just not on a drumbeat). A 2 s
  minimum interval means no regime enumerates faster than the old
  fixed 2 s cadence. The scan itself is untouched (quadrant walk,
  nearest per quadrant, same envelope).
- **Dedupe lives in the plate store**: a read stamps
  `VehRec.alprReadAt`; a plate read within **60 s** is skipped
  before the flag consult — not re-read into the ticker, not
  re-beeped, not re-rolled (the roll was already remember-once in
  the record). This replaces the 6-deep ticker-ring cooldown,
  whose 10 s window forgot a plate after six intervening reads.
  Records the ALPR never read (stamp 0 — §19/computer-created)
  never dedupe. Alert re-fire on a lingering hit therefore spaces
  to the 60 s window (was ~30–40 s via the 30 s silence alone);
  the silence rule itself is unchanged.
- **Pre-audit hardening** (docs/CR3-RADAR-PREAUDIT.md), behaviour-
  preserving: **S-2** — the panel's FLAGGED hint reads the model
  cached in `g_tools.flagModel` when the flag was set (the sweep
  had just fetched it for the note); the draw path no longer calls
  `GET_ENTITY_MODEL` on the retained flag handle. **S-3** — the
  ALPR read loop re-checks `DOES_ENTITY_EXIST` at the top of each
  quadrant iteration before the plate/model natives. Everything
  the pre-audit marked SOUND is untouched.
- **Tripwire kept**: `ToolsEnumerate` is unchanged, so the
  stations.txt tools line still prints `enum calls/maxraw/maxbuf0/
  over/canary` exactly as before, fed by every poll enumeration.
- **Self-test**: PHASE7's three checks are pure (settings
  pack/unpack, ALPR roll determinism/distribution/truth, radar zone
  math) and are untouched — none depended on per-frame execution.

### Per-second native-call estimates (30 fps, downtown driving)

Estimates, derived from the tree's actual call sites; draw
primitives (the panels' rect/text natives, ~8 per text) are
excluded — they are unchanged by this restructure and are the
pre-audit's S-1 ledger, not this build's target. Candidate counts
use the hardware-observed census (maxraw 58, CR-03 session 2).

| State | Before | After |
|---|---|---|
| Context probe | 6/frame ≈ 180/s | 6/poll ≈ 24/s |
| Draw-path entity samples (zones speed + FLAGGED model) | ≈ 60/s | 0 |
| Radar sweep (census + ≤128-walk, ~240/sweep) | 4/s ≈ 960/s | 4/s ≈ 960/s (unchanged — already timer-class) |
| ALPR scan (~185/scan) | fixed 0.5/s ≈ 92/s | driving ≈ 0.2–0.5/s ≈ 37–92/s; parked ≈ 0.067/s ≈ 12/s |
| Flag/alert housekeeping | ≤ 60/s | ≤ 60/s (unchanged) |
| **Total, both on, driving** | **≈ 1,290/s** | **≈ 1,080/s**, of which the sweep is ~89% |

The honest shape of the win: the per-frame entity-call rate drops
from ~8/frame to housekeeping-only (~0–2/frame), the context probe
drops 7.5×, the ALPR drumbeat disappears (up to ~7.5× fewer scans
parked, plus ~6× fewer repeat reads of lingering plates via the
60 s store dedupe), and the retained-handle draw call is gone.
The radar sweep — already on its 250 ms timer in the shipped
build — was never the per-frame problem, and its cost is the
floor any census-based radar pays; shrinking it would mean a
smaller census, i.e. different behaviour, which the order
excluded.

## FLAGGED placement fix (2026-10-19) — stack re-anchored

StarkillerVv's report: the `FLAGGED:` readout under the
radar panel rendered out of the screen. Convicted in
source: the radar panel's anchor assumed the panel was
the last element in the stack — panel top 0.862, height
0.118, so the panel alone ended at y 0.980, and the
FLAGGED hint hung below it at y = top + h + 0.006 =
**0.986** (0.30 scale, font 0). A 0.30-scale line runs
~0.010 tall (kMenuK metric), so its glyphs ended at
~0.996–1.000+ — flush with or past the frame's bottom
edge, clipped on hardware.

Fix (placement only — content, format, colours and the
draw gates unchanged): the radar stack is now anchored
from its bottom edge. A `hintSpan` allowance (0.016 =
0.006 gap + the hint line) is reserved under the panel,
and the panel top is derived: `top = 0.980 − 0.016 −
0.118 = 0.846`. The hint is still placed from the
panel's drawn bottom in the same pass (`top + h +
0.006`), so the stack moves as a unit:

| element | before (y) | after (y) |
|---|---|---|
| radar panel | 0.862 – 0.980 | 0.846 – 0.964 |
| FLAGGED hint line | 0.986 – ~1.000 (clipped) | 0.970 – ~0.980 |
| stack bottom margin | none (overflow) | 0.020 |

The ALPR stack needed no change (verified, not assumed):
right-edge stack from y 0.300 — alert card 0.300–0.364,
ticker at most 6 cards × 0.045 step; worst-case bottom
0.637 with the alert pinned, 0.565 without — fully
in-frame in every combination.

## CR-03 draws-off TEST build (2026-10-19) — NOT production

Test build `e46159df…`, ModuleId `1ba66adf…` (745,472 B),
built on the optimization production build `6d68b6f9…`
for one purpose: discriminate pre-audit hypothesis S-1
(docs/CR3-RADAR-PREAUDIT.md) — the Tools per-frame panel
draws are the only mod activity feeding the game's render
pipeline that exists exclusively in the radar/ALPR ON
state, and CR-03 (game-side NVN command-buffer abort) has
fired four logged times, all on radar-on downtown drives.

- **The one change**: `kToolsDrawsOffForCr03Test`
  (src/main.cpp, early constants) = true. ToolsTick
  returns before the `ToolsDrawRadar` / `ToolsDrawAlpr`
  calls; the 250 ms poll, sweeps, scans, locks, dedupe,
  housekeeping, feed posts, beeps, flag/alert blips and
  the pullover flagged-car link all run identically.
  There is no radar/ALPR panel and no ALPR ticker on
  screen in this build — that absence IS the test.
- **Proof of condition**: stations.txt's tools line ends
  `… canary <n> draws=OFF (CR-03 test)`.
- **Restore production**: set the switch to false and
  rebuild (logic returns byte-identical to `6d68b6f9`'s),
  or simply reinstall the `6d68b6f9` NRO.
- **Reading**: install the test build, radar + ALPR on,
  sustained downtown drive. A CR-03 firing clears the
  draws and convicts pure driving exposure; a long clean
  drive implicates the draws.

**Fresh test build (2026-10-19, evening)** — the `e46159df`
build above predates the evening's production work, so the
same one-variable test was rebuilt on the current tree:
test `82d2bda5…`, ModuleId `9a025ad3…` (761,856 B), built
on production `0b9f52d9…` (checkpoint blips) and saved at
`build/tests/lspdnx-drawsoff-cr03.nro`. His crash reports
continued on the current lineage (20:11, sirens on / DLS
stage 2 correlation UNVERIFIED, no log yet) — the protocol
for this run matches his crashing runs: radar + ALPR on,
sirens on, DLS stage 2, sustained downtown drive.
Production `build/lspdnx.nro` was rebuilt after the test
and verified byte-identical to `0b9f52d9…` (switch back to
false, stamp string eliminated); FEATURES.md stays pinned
to production.

## Speed Radar FULL REPLACE (2026-10-19) — the pack's engine + presentation

StarkillerVv's orders: "Implement this one but remove 'lite' in the name"
(20:38), then "Replace" (20:42) — the old radar (custom F/L/R panel AND
its single-slot lock engine) is REMOVED wholesale; BejoIjo's SpeedRadarLite
1.5.4.3 spec, renamed **Speed Radar**, takes its place. Built on the
CompuTeLink gate build `30fa1cdb`. The pack's DLL is ConfuserEx-protected
(method bodies + string heap encrypted — ILSpy yields nothing legible),
so the spec was mined from the pack's INI + readme, as filed under
`lspdfr-nx/reference/pc-mods/SpeedRadarLite/`.

**Name rule.** The feature is "Speed Radar" everywhere — Tools page row,
feed card title, readout. "Lite" appears in NO user-visible string and
no new identifier: binary strings proof — `Speed Radar` ×3, and zero
occurrences of "lite" in any case in the whole binary.

**Engine — what the pack does, and what changed.**
- Verified identical, untouched: Auto gating (stopped → Front+Rear,
  moving → Front+Left, rear off; the sweep skips inactive zones before
  the speed read), the 250 ms timer poll (per-frame = draws only),
  threshold default 70 in ±5 steps, 60 s overspeed blip, MPH/KPH with
  conversion on flip, LXP9 persistence, suspension during stop /
  pursuit / callout, the Tools rows (Speed Radar / Radar Mode /
  Threshold / Units). The pack documents no range or cone figures, so
  the shipped 70 m envelope and 90° quadrant zones stand (see Radius,
  below, for the envelope becoming adjustable).
- **Capture model REPLACED.** Ours locked: the first speeder held a
  single slot (peak tracked, released 2.5 s after leaving the zones)
  and no second capture could fire while it held. The pack has NO
  lock: it beeps and notifies "when ANY vehicles exceed the speed
  threshold" and blips each speeding vehicle for BlipDuration
  (60,000 ms). Now: the sweep tracks the fastest reading overall
  (the readout target, as before) AND the fastest speeder not
  already captured; that vehicle captures — beep, capture card, its
  own 60 s blip in a 4-entry capture table (oldest evicted at
  capacity). A captured car cannot re-capture inside its own blip
  window (the window is its cooldown). Several captures stand at
  once; each capture is one event.
- **Seams preserved (flagged for his veto).** `flagVeh` and friends
  are now a *preference mirror* over the capture table — always the
  newest live capture — and every downstream consumer reads the same
  fields as before: `ToolsFlaggedVehicle()` (pullover targeting
  preference) is unchanged, and a stop beginning on the mirrored car
  retires exactly that capture entry (`ToolsClearFlag` — the stop's
  own blip takes over; other captures stand). The capture's model is
  cached in its entry (S-2: no native on a retained handle). The
  ALPR/plate-store one-truth rule is untouched (ALPR section below).
- The INI's display toggles (notification on/off, model+colour
  on/off, blip on/off) all default to yes = the shipped behaviour;
  they are not surfaced as Tools rows (not ordered).

**Presentation — before / after.**
- BEFORE: a custom bottom-centre panel (62 HUD/GRAPHICS calls per
  frame; 70 with the FLAGGED hint under it): panel rect + accent,
  "RADAR - <mode>" header, patrol speed, three F/L/R zone chips,
  the big target number, a LIMIT/LOCK line, and the FLAGGED hint.
  The overspeed event was a one-line ticker note
  (`Radar: <Model> (<Colour>) clocked <spd> (limit <thr>)`).
- AFTER: ONE bottom-right text line, `Speed Radar: {n} MPH` —
  moved to **bottom-centre** by his order 2026-10-19 21:53 ("Put
  the radar speed reader down in the middle of the screen"):
  the same DrawTextC element, anchor x 0.925 → 0.5, y 0.943 and
  everything else unchanged
  (unit follows the Units setting; value = the poll cache's live
  target speed, red while the live target is over threshold — the
  panel's one glance signal, kept). No target reads 0: the sweep
  zeroes the cache, and the readme ("the detected vehicle speed
  will be displayed") is silent on the no-target case — the line
  standing is the radar-live affordance. Same draw gates as the
  panel had (context live, !ToolsSuspended, radar on). The zone
  chips die with the panel; the FLAGGED hint dies with the panel —
  flag STATE, blips and the pullover preference live on in the
  engine, and the capture card carries the event.
- **Capture card** (replaces the one-line note at the same fire
  point, one post per capture, beep unchanged): the game's advanced
  feed notification on the callout card's machinery
  (`END_TEXT_COMMAND_THEFEED_POST_MESSAGETEXT`, probe-gated, plain
  ticker fallback with a "Speed Radar" head). Icon **CHAR_CALL911** —
  verified in the Switch texture census
  (`game_nx/census_update/all_textures.tsv`: char_call911.ntd,
  64×64, scaleform_generic.rpf); the census holds no dedicated
  badge CHAR texture, and CHAR_CALL911 is the badge-class icon this
  port verifies (it is the dispatch card's icon; the header text
  distinguishes the cards). The subtitle slot is empty (first use —
  hardware-check item). Body:
  `Speed Threshold: {n} MPH` · `Captured Speed: ~r~{n} MPH~s~`
  (value red) · `Model: {name}` (`VehicleModelName` — game name →
  fleet table → "unlisted", never null; the CR-01 guard stands) ·
  `Color: {colour}` (the 27-id `ToolsColourName` path; the line is
  omitted when the paint id is unlisted — the shipped rule: no
  guessed colour; the pack documents no missing-colour behaviour).

**Shared Radius (amendment, 2026-10-19 20:45).** ONE value drives
both systems. New Tools row 4 **Radius** — so ALPR moves to row 5 and
`kToolsDlsBase` 5 → 6 (the boot self-test's `ToolsMenuRowCount()==9`
term was updated to ==10: it pinned the old row count, the new truth
is 10; PHASE7's three terms pin settings/zones/ALPR logic, not the
presentation, and pass unchanged). Slider conventions: 10–100 m in
5 m steps, CLAMPED (no wrap — a range control jumping 100 → 10 on one
press would be hostile); the page-13 chevron census extends to
row ≤ 7 so Radius renders as a slider. Persisted in LXP9 word 5 (a
spare word): `ToolsSanitizeRadius` (≤0 → 70, clamp 10..100, 5-step
grid); a pre-amendment record loads with the **default 70** and every
other word untouched — the migration is asserted in
`ToolsStoreSelfTest` alongside the roundtrip. Measured
pre-amendment ranges: **radar sweep 70 m, ALPR envelope 45 m** —
they differed. The shared default ships at the radar's 70 m (his
amendment orders one value driving both), so **the ALPR envelope
converges 45 m → 70 m** at default; flagged here for his veto.
Wiring: the sweep's range term and the scan's envelope term both
read `g_toolsStore->radarRadius` at their existing poll points —
no per-frame reads; antenna gating untouched.
- **Feedback ring.** Adjusting the Radius row (a press that actually
  changes the value) arms a marker at the officer vehicle's position
  at that moment: `kMarkerRingType` (23, MARKER_RING_FLAT — the
  tree's ground-ring precedent) at z + 0.05, scale = diameter
  (2 × radius), colour (0, 120, 255) at alpha **100** (the duty
  marker's low-alpha blue), 1 s life, anchored — it does not follow
  the vehicle, and only a fresh adjustment re-arms it. It is drawn
  from ToolsTick ahead of the suspend gates (the adjustment happens
  with the Tools page open). Cost: one timer comparison per frame
  outside the window; one DRAW_MARKER per frame inside it.

**Draw accounting** (census method of docs/CR3-DRAW-CENSUS.md; a
text element = 8 HUD natives):
- Radar surface: 62/frame before (70 with FLAGGED) → **8/frame**
  after (one DrawTextC; no GRAPHICS, no TXD check).
- ALPR untouched: 1 idle, 135 max (alert pinned + 6 reads).
- New combined worst case: 8 + 135 = **143/frame** (was 205).
- New typical cruise (both on, 2 reads, no alert/flag): 8 + 37 =
  **45/frame** (was 99).
- The only other per-frame delta: capture housekeeping walks ≤ 4
  entries (an existence check per standing capture) in place of
  the old single flag check. Sampling stays on the 250 ms poll.

**ALPR is untouched** by this rework — draws, ticker, alerts, scan
schedule, dedupe, flag consult all as shipped. (Its envelope now
reads the shared Radius value; that is the amendment's wiring, not
an ALPR change.)

**Retest.** Radar on → bottom-centre `Speed Radar: {n} MPH` readout
live; clock an overspeed car → the Speed Radar feed card (threshold,
red captured speed, model, colour), beep, red 60 s blip; a second
speeder captures too, with its own card + blip, while the first
stands; Units/Threshold changes reflect in readout and card; the
FLAGGED panel hint is GONE by design (veto restores it); adjust
Radius → ring at the car sized to the new value for ~1 s, then gone;
radar reach and ALPR reads both follow the value; reboot → Radius
persists (and an old settings file loads it as 70). Then the CR-03
acceptance drive: stage 3 downtown, 622+ sweeps, on this draws-on
build.

## Emergency vehicles excluded (2026-10-19) — not radar / ALPR subjects

StarkillerVv's report (22:15): "Emergency vehicle should not be
subject to radar and alpr.. right now a police car his licence
suspended.." — the ALPR had scanned a police car at the station
and its plate record rolled the suspended-licence flag.

**The predicate.** One helper, `ToolsEmergencyVehicle(Vehicle)`
(src/main.cpp, above the radar section): the model is in the
tree's ONE emergency-fleet definition — the `kVehicleNames`
table behind `VehicleModelKey` ("the table names the emergency
fleet only": police / sheriff / FIB / riot / ranger / ambulance /
fire / air units). Deliberately NOT the pullover targeting's
filter: `StopCandidate` (and `ChkVehicleOk`) reject on
`IS_VEHICLE_SIREN_AUDIO_ON` — a service-STATE rule (an emergency
vehicle *with its siren running*), which by design leaves a
silent police car a valid stop candidate. His flagged car was
sitting at the station, sirens off; a siren-state test here
would not have closed the defect. A police car is an emergency
vehicle whether its sirens run or not, so both Tools systems
gate on the model class.

**Application points.**
- **Speed Radar** (`ToolsRadarSweep` walk): an emergency vehicle
  is skipped before the seat/speed work — it is never the live
  readout target, never a capture candidate, and never enters
  the capture table (so the preference mirror can never point
  at one either).
- **ALPR selection** (`ToolsAlprScan` quadrant walk): skipped
  before the position work — it does not even hold a quadrant
  slot against a civilian read behind it. No scan event, no
  plate-record creation or roll, no ticker row, no HIT.
- **ALPR read/alert guard** (the per-winner loop): the same test
  stands directly before the plate read, as the alert-path guard
  for records rolled before this fix.

**Pre-existing records.** The plate store is NOT wiped and no
record is edited: a record a pre-fix build rolled for an
emergency vehicle stays in the store (CompuTeLink's records flow
is untouched — a manual lookup is a different path), but it can
never surface as an ALPR read or HIT again, because the vehicle
is excluded at selection and again at the read/alert guard.
Suppression lives at the only paths that could alert on it.

**Untouched.** Civilian behaviour byte-for-byte (thresholds,
rolls, capture rules, dedupe, zones, the shared Radius), the
pullover's and checkpoint's own filtering, and CompuTeLink's
records flow for stopped vehicles.

**Retest.** ALPR + radar on, sit near traffic with police /
ambulance / fire traffic passing (and parked at the station) →
no reads, no captures, no flags on any emergency vehicle;
civilians read and capture exactly as before. The suspended
police car never recurs.
