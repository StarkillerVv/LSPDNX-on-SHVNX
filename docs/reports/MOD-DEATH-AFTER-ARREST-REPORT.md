# Mod death after an arrest — instrumented build `1f207b29`

**Base:** `3836b0d3` (reproduced byte-for-byte before editing).
**Candidate:** `1f207b29` — SHA-256
`1f207b2976df7daecb2065f1963bbbb99abf4c66f2d4bc546c9e5cc8421bd20a`,
1,224,704 B, ModuleId `7a6f7296…`.
**Verdict up front: no defect was convicted.** The code read plus
StarkillerVv's logs do not name the defect, so per the task order
this build does NOT ship a guessed fix — it instruments the tick so
the next run convicts the death. This build changes no behaviour.

## The report (2026-11-15 11:11)

While playing he caught someone on the radar, made an arrest, and
when he came back in the car everything from LSPDNX stopped
working — only blips were left. The game kept running.

## What the evidence means

**The truncated stations file is NOT the footprint of the death.**
`stations_13_p0rl.txt` is exactly 4095 bytes — the `SaveStationLog`
composition buffer is `char buf[4096]` (duty.cpp:1592), so the file
is the buffer filled (4095 chars + NUL) and the mid-line cut
("...toggle=1 ow") is the buffer filling mid-composition of the last
ring line. The save completed normally and wrote exactly its cap.
`selftest_11_0e49.txt` is exactly 2047 bytes and literally ends with
the writer's own marker `"TRUNCATED\n"` (selftest.cpp:2849) — a
deliberate 2048-byte cap. Both truncations are benign buffer caps,
not a tick dying mid-write.

**"held reopen suppressed why=menu" is benign.** `HeldReopenWatch`
(ped_menus.cpp:503–525) logs once per change when the held-ped
prompt is suppressed; `why=3` = a menu session owns the pad. It
blocks nothing itself. It does tell us a menu WAS open between grab
and place (the Custody menu he used to place).

**The negative seed is not a bug.** Vinnie Lee's seed -1801075253
is a `uint32_t` printed signed; all seed derivation uses unsigned
arithmetic (`seed % 50u` etc.). The store bins decode sanely
(valid tags, sane generations — persons 163→164, callouts 31→32;
records structurally intact). No corruption in the durable state.

**The tick read found no hang.** `Run()` is `for(;;)` + `WAIT(0)`;
the only early-continue is the pause menu. Every path in the
arrest window is a bounded state machine with timeouts:
`CustodyTick` incl. `CustodySupervise` (all states — `kCustSeated`
only maintains cuff presentation and checks the vehicle exists),
`StopServiceTick` (Load/Enroute/Pause/Depart, all with timeouts
and fail-loud paths), `BackupDismissUnit`, `DutyCarLockTick`,
`DlsTick` attach (guarded). No recursion in the tick path; the
`while` loops grepped across src are bounded string scans or
count-decrementing loops. Menu capture is per-frame only
(`DISABLE_CONTROL_ACTION` lasts one frame), so a closed menu
releases input automatically — and a stuck-open menu would be
VISIBLE; he reported no stuck visible menu.

**The re-entry tone theory is dead.** The DLS instance persists
across exit/re-entry (detach only when the vehicle ceases to
exist), so getting back in the car does NOT re-run
`DlsToneValidate` / `DlsToneResolveSet`. Nothing in the re-entry
path re-reads the SoundSet.

**What the runtime says about the shape.** The plugin's `Run` is a
ScriptManager fiber with a 64 KiB stack; `guards_ok` checks the
fiber SP and guard words at `WAIT(0)`, and a failed guard sets
`entry.cancel = true` — the fiber finishes, the plugin stops, the
game keeps running. That matches "everything stopped, only blips
left" exactly. A segfault would crash the game (it didn't). A
tight-loop hang would freeze the game (it didn't). So the live
candidates are: fiber cancelled at WAIT (stack guard), or a
yielding wedge somewhere in the loop. Neither is convicted from the
code — the ring's last lines show the tick alive at the last save
("muted tap: unmute, tone reset to Wail" twice, siren toggling), so
the death is after the last save and no log line names it.

## The mechanism built

A tick heartbeat plus a watchdog fiber, all in `src/core.cpp`:

- **Heartbeat.** The main loop stamps `(frame, section, done)` every
  iteration. `frame` increments at loop top (including the
  pause-menu continue, so a frozen frame means the fiber stopped
  iterating). `section` is the section the loop is currently INSIDE;
  `done` is the last section that RETURNED. 15 sections: loop-top,
  render-pin, menu, station, duty, tools, dls, pullover, custody,
  callouts, pursuit, backup, garage, apply, draw. `heartbeat.txt`
  is overwritten every second from the tick, regardless of log
  dirtiness, so a frozen file means the loop stopped — not that
  nothing was logged. One line:
  `frame=<n> section=<name> done=<name> timer=<ms>`.
- **Watchdog.** A second cooperative script, registered once through
  the runtime's own `scriptRegisterAdditionalThread` API (gated on
  the `SHV_NX_CAP_MULTIPLE_SCRIPTS` capability bit, which v1.4.1
  sets; the sdk-parity example registers from `Main()` the same
  way). It wakes every frame and samples the heartbeat at most once
  per game second. The game timer freezes across loads and the MP
  transition, so no sample — and no stall verdict — is taken while
  it is frozen; a stall is only named while the game itself is
  running. Stall = the main frame unchanged across 5 sampled
  seconds. The stall line goes to `stall.txt` (written ONLY on a
  stall, so it persists, repeated every 30 s while stalled); the
  alive line goes to `watchdog.txt` every 60 s (proving this fiber
  is alive even when the main loop is healthy).
- **Reading the result.** At a stall, `section != done` names the
  section the loop died inside; `section == done` names a death at
  the yield (WAIT) after that section completed. The watchdog's own
  `WAIT(0)` advancing proves the ScriptManager is still scheduling;
  a frozen main frame with a live watchdog proves the MAIN fiber
  died, not the manager. A one-time `tick watchdog: registered`
  (or `unavailable`) line is pushed into the stations ring at boot
  as proof the instrument is live. All disk writes are from
  game-thread fibers only (the nn::fs TLS rule); one small file per
  write.

## Files changed

Exactly **one**: `src/core.cpp` (heartbeat state + section enum +
name helper + `HeartbeatSave` + `TickWatchdog` + registration +
29 section/done stamps in `Run()`). No new TU — still 20 units.

## What did NOT change (stated)

The callout accept fix, the 5-tone cycle, the L3 hold, the locker,
the welcome screen, and the v0.9.5 badge are untouched. No game
logic, input, DLS, custody, callout, backup, or menu behaviour
changed anywhere — the instrument only stamps three globals and
writes three small files. This build does not fix the death; it
names it on the next run.

## Gates

- Base `3836b0d3` reproduced byte-for-byte before editing
  (SHA-256 `3836b0d3…`, 1,220,608 B, ModuleId `f8ce0796…`).
- Fingerprint audit 5/5, signature audit PASS, post-checks PASS
  (clean build and incremental build).
- Clean == incremental byte-identical (`cmp` clean).
- Self-test census **129 held** (Check2 110 / Check1 10 / Check 9).
- Host suite **182/0 held** (nothing removed or weakened).
- Candidate: `1f207b29`, 1,224,704 B — new unique size (no collision
  with the 1,220,608 B three-way). Verify by SHA-256 anyway.
- Source ZIP: `~/workspace/lspdnx-src-1f207b29.zip`
  (SHA-256 `fc7182569e2c52b3ff384a62da35e5dc1594d68f0a0aa3214fc7a0f0a0a5a5ab`,
  76 files; `src/core.cpp` in it carries `TickWatchdog` +
  `HeartbeatSave`).

## Hardware rows (StarkillerVv)

Repeat the exact sequence on `1f207b29`:

1. Radar catch → stop → breathalyzer + drug swab → order out →
   frisk → arrest → grab → place → seated → tow → back in the car.
2. Then: open the main menu (LB + D-pad Up), cycle a siren stage
   (D-pad Left tap), cycle a tone (D-pad Down tap), and wait for a
   callout offer. All four must still respond.
3. Send back: `heartbeat.txt` + `watchdog.txt` + `stall.txt` (all
   three sit next to `stations.txt` in
   `switch/gtav-scripthook/settings/lspdnx/`) + `stations.txt` +
   `selftest.txt`. Check `stations.txt` for the one-time
   `tick watchdog: registered` line — that proves the instrument
   was live.

Reading the files:

| Files | Meaning |
|---|---|
| `stall.txt` exists | Main tick stalled; its `section`/`done` name where it died. |
| No `stall.txt`, `heartbeat.txt` frozen, `watchdog.txt` advancing | Main fiber dead, watchdog alive; the last heartbeat line names the last section at the last save. |
| `heartbeat.txt` + `watchdog.txt` both frozen | Both fibers down (or the manager); send both files anyway. |
| No stall, mod keeps working | The death did not reproduce on this run — the instrument stays in (it costs nothing) and the next run is the next chance to catch it. |
