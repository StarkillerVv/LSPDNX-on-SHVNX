# PHASE 4 HANG — INSTRUMENTED DIAGNOSTIC (heartbeat build)

**DIAGNOSTIC ONLY — logging only, no behaviour change. This build joins
no stack and is never a release.** Built 2026-11-07 on candidate
`6be8ac43` (the Phase 4 migration + yield correction), which hangs the
game on the "Entering Online" MP transition on hardware. Its sibling
`e9838608` hangs the same way; `443095a7` (pre-Phase-4 tip) boots fine.

- Candidate SHA-256: `7d9dc034cf2bff7374fb74fdb8c8dceeb6c2a1f0666b864e4f85fbc268ba5711`
- Size: 1,118,208 B — new size, **no collision** with `e9838608` /
  `6be8ac43` (1,114,112 B) or the 991,232 B family.
- ModuleId: `462ed716523569b8f3977821a7b9b28dcb88f74d`

## Why this build exists

The desk audit of the whole Phase 4 diff found **no** infinite or
frame-dependent loop — every new loop is bounded. The `6be8ac43` boot
self-test **completed** on hardware (its selftest.txt was written, with
Phase 4 readings), so frames ran at least through the staged test. His
captured stations.txt may be an early dirty-gated save, so the actual
stall point is unknown. Two inference rounds are spent; this build
instruments the loop so the next log convicts the branch.

## What the heartbeat records

Changed files vs `6be8ac43`: **`src/core.cpp` only** (49-file manifest;
the two extern declarations for duty.cpp's IPL globals live in core.cpp
beside the existing file-local extern pattern — no header touched).

At the tail of the `Run()` loop (after `++g_frameNo`, before `WAIT(0)`),
once per ≥1000 ms of game time (first frame fires immediately), the loop
formats ONE line, appends it to the stop-log ring via the existing
`StopLogCp`, and forces the stations.txt save via the existing
`StationLogFlush` — so the line reaches the file even if nothing else
in the session ever marks the log dirty again. The heartbeat is plain
formatting + those two existing calls: no new file APIs, no loops
beyond the formatter's, nothing that can block.

Sample line (fields below) as it appears in stations.txt under
"Pullover events":

```
hb f=1234 t=56789 stage=done scan=run ph=2 idx=137 reg=3/11 sync=0/0/0/3 ipl=1/1/0/0 pr=1 veh=0 dls=0/3
```

| field | source (in-tree names) | meaning |
|---|---|---|
| `f` | `g_frameNo` | main-loop iterations completed — proves the loop is still turning |
| `t` | `GET_GAME_TIMER()` | game time — proves the game clock is advancing |
| `stage` | `SelfTest::stage` (`done` at ≥4) | boot self-test progress / completion |
| `scan` | `g_dlsScanLog.state` | run / found / nf (not found) — the DLS table locate outcome |
| `ph` | `g_dlsMem.phase` | scan machinery phase (0 walk, 2 scan, 3 done) |
| `idx` | `g_dlsMem.scanIdx` | scan region cursor — moves between heartbeats if the scan is progressing |
| `reg` | `g_dlsMem.regionsDone` / `regionsScanned` | regions finished / total this scan |
| `sync` | `g_dlsMem.apActive/apWritten/apId/apStage` | DlsMemSync applied state (active/written/setting id/stage) |
| `ipl` | `g_mrpdMpEntered/g_mrpdMpRan/g_mrpdIplRequested/g_mrpdIplForm` | MrpdIplTick state: MP step entered / ON_ENTER_MP ran / IPL requested / IPL form (0 none, 1 primary, 2 underscore) |
| `pr` | `PlayerReady(ped)` | player ped live this second |
| `veh` | `OfficerVehicle(ped)` | player in a vehicle 0/1 |
| `dls` | `g_dls.veh`, `g_dls.stage` | the player DlsInstance DlsTick maintains (bound 0/1, current stage) — DlsTick returns no marker of its own |

One-shot transition lines (stage advance / scan found / first sync /
first bound tick) were **not** added: every one of those transitions is
directly visible as a field change between consecutive heartbeats,
which is the same evidence with less code in the loop.

Known diagnostic limits, stated plainly:

- The heartbeat rides the Run loop. If the loop itself stops turning,
  the file simply stops growing new `hb` lines — that absence IS the
  signal, and the **last** `hb` line + the selftest.txt tail bracket
  the stall.
- While the pause menu is active the loop takes its existing
  `WAIT(100)` branch and no heartbeat fires; irrelevant to a boot hang.
- `t` is game time: if the game clock itself freezes, `f` keeps
  counting in real frames while `t` stands still — the pair separates
  "loop stalled" from "clock stalled".

**Disclosure (timing):** the only behavioural footprint is the one the
spec asks for — one extra ring line and one stations.txt compose+write
per second (the log's pre-existing maximum save cadence is already
1 s). No loop, test, native call, or subsystem behaviour was changed;
selftest.cpp is byte-identical, census **211 unchanged**.

## How to run it (simple words)

1. Copy **lspdnx-7d9dc034.nro** to the card as the LSPDNX plugin
   (check the SHA-256 above — the size is new, but verify anyway).
2. Start the game and load in as usual.
3. When "Entering Online" appears, **leave it a full 60 seconds**.
   Do not press anything.
4. Kill the game (Home → close software).
5. Send back **stations.txt zipped** (it will be bigger than usual —
   the heartbeat writes it every second, that's the point) plus
   **selftest.txt**.

## How to read the result

- **No `hb` lines at all** → the loop never completed its first
  second: the stall is at/before the first frames (boot path, before
  the staged test) — contradicts the 6be8ac43 self-test evidence and
  would reopen the boot path.
- **`hb` lines run, then stop; last line has `stage` < done** → the
  loop died inside the staged self-test at that stage.
- **`hb` lines run with `stage=done`, then stop** → the loop died
  after the test, in a per-frame tick — the fields on the last line
  (scan cursor moving or frozen, ipl state) name the neighbourhood.
- **`hb` lines keep coming for the whole 60 s** (`f` and `t` both
  climbing) → the plugin's loop is alive and turning; the transition
  stall is then **game-side**, and the fields show what the plugin was
  waiting on (`ipl=1/1/0/0` forever = entered + ran, IPL never
  requested because PlayerReady never held post-transition; `pr`
  flipping tells that story directly).
- **`idx`/`reg` frozen across heartbeats with `scan=run`** → the table
  scan is stuck at one cursor; **`idx`/`reg` advancing** → it is
  progressing and is not the stall.

## Gates

- Incremental (`build-inc.sh`) and clean (`build.sh`) **byte-identical**
  (`cmp` direct), SHA-256 above.
- Fingerprint audit **5/5**, signature audit **PASS**, post-checks
  **PASS** on both runs.
- Manifest vs the `6be8ac43` snapshot: exactly **1 file changed**
  (`src/core.cpp`), none added/removed.
- Census **211 unchanged** (zero self-test changes); tests NRO
  `82d2bda5…` preserved; `TASK_ARREST_PED` census **0** (source + binary).
- Hardware NOT TESTED — this build exists to be run once, for its log.
