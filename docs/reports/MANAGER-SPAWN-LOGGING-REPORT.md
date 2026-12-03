# Manager-spawn logging — build report

Candidate `a9bba676` — SHA-256
`a9bba676898dd62c4d63169ffe580fcf6d2fd5295bb7dc474a726af6ee8c5587`,
1,232,896 B (new unique size, no collision), ModuleId `fbf9370d…`.
Base `af11d9a0` reproduced byte-for-byte before editing.
Delivered 2026-11-15.

## What this build is

Instrumentation, no guessed fix. StarkillerVv's follow-up named the
specific earlier manager start that failed in the 11:50 session:
Hostage Situation, "nothing on the scene", before Aggressive Driver
(which did spawn). This build is the go-ahead for the logging the
manager investigation proposed
(`docs/CALLOUT-MANAGER-SPAWN-INVESTIGATION.md`), so the next manager
session names the failing leg for any start that puts nothing on
scene.

## Hostage-specific check — no defect convicted

Read before building, from the code (not inferred from the log):

- Descriptor (`src/core.h:951`): tier 5, arch A2, variant 90,
  code 3, spot 1 (store), sheet 0. The `sheet` field defaults to
  -1 (`CalloutDesc::sheet = -1`, `src/callouts.h:30`), so only
  the two pilot rows take the sheet path.
- Spot (`CalloutFindSpot`, `src/callouts.cpp:3952`): the store
  pick (3 nearest stores, 80–1200 m band) falls through to the
  generic road-node picker when no store is in band — a store
  miss cannot fail the scene on its own. Only a failure of
  both pickers fails the accept, and that failure logged
  nothing until this build.
- Plan (`CalloutPlanScene`, sheet branch): the sheet casts 3
  peds (taker / hostage / accomplice, offsets (0,0) / (0,0.9) /
  (2.2,2.2)) + 1 civilian-pool vehicle — 4 steps against a
  cap of 8 (`kCoBuildMaxSteps`). The taker and accomplice
  carry the pistol (`0x1B06D571`).
- Build (`CalloutDriveBuild`): per-step failure is tolerated
  and the build continues; only a total failure (0 entities
  from a non-empty plan) aborts via the G-11 gate, which logs
  `callout buildfail` and notifies. A vehicle-model failure
  cannot zero the scene.
- Beats / Director: task issuance only. `ChoreoDegrade` clears
  tasks and hands the actors to archetype behaviour — it never
  deletes a ped. The 300 m rule
  (`src/callouts.cpp:7404`) ends the scene as FLED only when
  the already-created principal strays >300 m from the anchor;
  it cannot empty a scene at spawn.

No Hostage-specific defect is convicted from the code, so none
was fixed. The logging below covers it: a Hostage failure next
time shows up as a refusal, a spot failure, a `buildfail`
(0/N), or an end line — instead of silence.

## What was built

### (1) Manager-start refusal lines

`CalloutMgrActivateEntry` (`src/callouts.cpp`): every refusal
now writes its gate into the callout log, in addition to the
Notify it already posted. New helper `CalloutMgrRefuseLog`:

- `callout mgr refused '<name>' gate=locked '<lock>'` — a
  gated (Tier 4 locked) row; the lock text is included.
- `callout mgr refused '<name>' gate=off-duty`
- `callout mgr refused '<name>' gate=scene-live` — a live
  scene or a pending offer blocks the start.
- `callout mgr refused '<name>' gate=pursuit` — C-F4.

A tap with no selection (`descIdx < 0`) still logs nothing —
there is no callout to name.

A start that passes the gates pins its head in
`CalloutForceStart` (manager-only caller):

- `callout mgr start '<name>'`

### (2) Spot-failure line

`CalloutAccept`: a `CalloutFindSpot` failure now logs, next
to the "unable to route" Notify:

- `callout spot fail '<name>'`

This fires for offer-accepts too — same failure class, same
trace.

### (3) Survival mechanism — a dedicated callout ring

The shared 32-line Pullover ring (`kStopLogEntries = 32`,
`src/duty.cpp:1164`) is not enlarged: the 4096-byte
`SaveStationLog` composition buffer already fills in a busy
session, so a bigger ring would only truncate its own newest
lines (and push the rest of the file out). Instead, callout
lines move to their own ring, following the exact StopLog /
DoorLock ring pattern in `src/duty.cpp`:

- `kCalloutLogEntries = 24` lines × 128 chars, own head/count.
- `CalloutLogCp()` mirrors `StopLogCp()` (declared in
  `src/pullover.h` beside it).
- `LogCalloutEvents()` prints a `Callout events:` section in
  `SaveStationLog`, right after the Pullover section and
  before the DLS scan / DLS runtime flood — so it always
  lands, and what gets truncated earlier is DLS flood lines,
  not callout lines.
- 24 lines holds about four full callout lifecycles
  (mgr start, accepted, spot edge, built, arrive, end);
  the section's printed size stays inside the composition
  budget in a busy session (Pullover ≈ 2.3 KB in, callout
  section ≈ 1.3 KB, leaving room for the DLS scan).

All seven callout line sites moved from `StopLogCp` to
`CalloutLogCp` (no other callout-line writers exist anywhere
in `src/`):

- `CalloutLog` — `callout accepted / code4 / ended /
  abandoned / officerdown / timeout / buildfail / expired /
  declined '<name>' outcome N`
- `callout built '<name>' #i=h@x,y,z … peds=n/m`
- `callout arrive '<name>' built=n/m alive=n/m`
- `callout spot edge '<name>' off N m`
- `callout spot bench / atm '<name>' found / none`
- `callout blip re-asserted`
- `choreo <kind> sheet=<name> beat=N` (still gated by
  `g_choreoLogMute` — the §7 dry run writes no log lines)

The Pullover section now holds only pullover / pursuit /
backup / duty-car-lock lines.

### One more silent end, traced

The off-duty teardown (`CalloutsTick`, outcome 8) is the
second outcome-8 path and the only one that left no trace
(the G-11 buildfail already logs `buildfail`). It now logs
before ending:

- `callout ended-silent '<name>' outcome 8`

## Files changed (3)

- `src/callouts.cpp` — 7 line-site switches, refusal helper +
  4 refusal sites, mgr-start line, spot-fail line,
  ended-silent line.
- `src/duty.cpp` — callout ring + `CalloutLogCp` +
  `LogCalloutEvents` + its `SaveStationLog` call.
- `src/pullover.h` — `CalloutLogCp` declaration.

## Gates (all green)

Base `af11d9a0` reproduced byte-for-byte first. Clean build:
fingerprint 5/5, signature PASS, post-checks PASS.
Incremental build byte-identical to clean (`cmp`, same
SHA-256). Rebuild from the delivered source ZIP reproduces
the NRO byte-for-byte. Census **129 held** (no `Check*`
call sites added or removed). Host suite **182/0**.

## What did NOT change (stated)

Callout accept behaviour, the A/B box lift, the red-dot
blip, the 5-tone cycle, the L3 hold, the locker, the welcome
screen, the heartbeat/watchdog instrumentation, the v0.9.5
badge, the 32-line Pullover ring, the 4096-byte station-log
buffer. No game logic changed anywhere — logging only.

## Hardware rows

Use the Callout Manager to start Hostage Situation, then
Aggressive Driver, then one more callout — in that order —
and send the full `stations.txt` afterwards. The new
`Callout events:` section must show, per start, the trail
`mgr start → accepted → built → arrive → code4/ended`, and
for any start that puts nothing on scene one of these must
name the leg instead:

- `mgr refused … gate=scene-live / pursuit / off-duty /
  locked` — the tap was denied before it started.
- `spot fail` — no place resolved.
- `built … peds=0/N` (+ `buildfail`) — creation failed.
- `arrive … built=N/N alive=0/N` — created, then removed.
- `ended-silent … outcome 8` — duty ended under the scene.

## Reading table (for the next empty scene)

| Lines present | Verdict |
|---|---|
| `mgr refused` | gate denied the start — named in the line |
| `mgr start` then `spot fail` | spot resolution failed |
| `mgr start` then `built peds=0/N` + `buildfail` | creation failed |
| `built N/N` then `arrive alive=0/N` | created, removed before arrival |
| `built N/N` then `arrive alive=N/N` | peds exist — look where the blip points, not at the anchor |
| `ended-silent outcome 8` | off-duty teardown ended it |
| `mgr start` with no later line at all | the build is still parked on a streaming model, or the scene is live — send the file with the session still running |
