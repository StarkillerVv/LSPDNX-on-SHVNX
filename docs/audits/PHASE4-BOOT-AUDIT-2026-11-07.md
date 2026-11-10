# Phase 4 Boot Hang — Audit for Outside Review (2026-11-07)

## Background, in one paragraph

LSPDNX is a single C++ plugin (an .nro) for the Nintendo Switch port
of GTA V, built on ScriptHookV-NX. It is loaded manually from the MG
menu while the game is already running. On its first tick the plugin
fires the game's multiplayer-content load (`ON_ENTER_MP`), which
shows the "Entering Online" transition for ~10 seconds in a healthy
boot; afterwards the plugin requests its station interiors (IPLs),
runs a boot self-test, and scans the game's memory (731 regions) to
locate the siren-data table its DLS lighting engine writes to.
"Phase 4" is a migration of that lighting engine to a new config
format. Since Phase 4, the boot never completes.

## The three builds

All SHA-256 verified on disk at writing.

**Latest working build — `443095a7`** (the pre-Phase-4 tip)
- File: `lspdnx-443095a7.nro`, 991,232 B
- SHA-256: `443095a7577ba08d082243cd03b3b70ce8c5061af50a10e9ff3389e22c310cb8`
- Boots normally (confirmed on hardware 2026-11-07). Self-test
  census 181 checks.

**Broken builds — `e9838608` and `6be8ac43`** (Phase 4, and the
yield correction stacked on it; the two are the same file size)
- Files: `lspdnx-e9838608.nro` / `lspdnx-6be8ac43.nro`, 1,114,112 B each
- SHA-256: `e9838608ca9a40c96062427ada6acf8d3b8ef197c10a09a6ccc4297e9dfeddf8`
  / `6be8ac4331b89abd17ccba79323c6a4681e608803199dd2c120c957bf92a865c`
- Both hang identically (symptom below). Census 204 / 211.
- Phase 4 changed: `dls.cpp`, `dls.h`, `dls_mem.cpp`, `menu.cpp`,
  `ped_menus.cpp`, `selftest.cpp`, a comment-only touch in
  `core.cpp`, plus a new embedded-defaults source (14 authored DLS
  configs, one per emergency vehicle). Boot-relevant growth: the
  boot self-test gained the parse/compose checks over those 14
  files and a Breathe-forcer subsystem was added to the DLS engine.

**Temporary fix under test — Bisect C, `5ce3e2d9`**
- File: `lspdnx-5ce3e2d9.nro`, 1,114,112 B (same size again — hash only)
- SHA-256: `5ce3e2d9d3be339c4e346cb9ce3832251bee768cd3883dc964fe1d8e57736962`
- Built on the broken `6be8ac43` with ONE change: boot sequencing
  (details below). Delivered 2026-11-07 18:01; **not yet booted**.

## The symptom

The "Entering Online" transition never completes — left ≥10× the
healthy duration with no change. The picture keeps rendering. The
game was already running when the plugin was loaded manually (game
timer at 65 s, player in a vehicle on frame 1), so this is the
plugin's own first-tick MP load that stalls, not a cold boot.

## What the evidence shows

An instrumented diagnostic build (heartbeat line forced to the log
every second) produced the decisive log from a hanging boot:

- The boot self-test **finished** (`stage=done`).
- The DLS memory scan **completed** (731 of 731 regions; table found).
- The MRPD interior IPL **was requested**.
- After that, the plugin's main loop keeps spinning freely — frame
  counter at 4,152,961 and climbing, 120 frames between heartbeats —
  while the **game timer stays frozen at 0** and no player exists in
  the world.

In short: every piece of plugin work completes; the *game's* MP
transition never lands.

## Ruled out (and how)

- **Loading method** — manual MG-menu load on both the working and
  the hanging builds. Not a variable.
- **A second plugin interfering** — no other plugin on the card.
- **The new config parser looping** — the actual parser was
  host-compiled and run over all 14 real files plus every fixture:
  <0.1 ms per parse, 2,800 consecutive parses clean.
- **The per-frame DLS runtime** — Bisect A switched the entire
  per-frame DLS runtime (attach, sync, key handling, siren step,
  forcer) off; the build still hangs.
- **Self-test writes corrupting game state** — the boot self-test
  never writes the game's siren table; its probes fill a stack
  scratch instance only.
- **An unbounded loop in the new code generally** — every loop added
  since the working build was read; all are bounded (the one
  free-running loop is the main loop itself, by design).

## The standing theory

Sequencing, not content. On frame 1 the Phase 4 builds fire the MP
load AND start the (now much larger) boot self-test AND start the
731-region memory scan — all inside the game's transition window.
In that window the plugin's loop is not frame-paced against the
game, so the test and scan effectively run flat-out while the game
is trying to build its session. The working build's boot load is
far lighter (census 181 vs 211). The suspicion is that Phase 4
crossed a threshold of how much concurrent work the transition
tolerates — the game-side step that ends the transition never gets
what it needs, even though every plugin-side step reports done.

## The temporary fix (Bisect C, `5ce3e2d9`)

Owner's sequencing, built exactly as ordered:

1. The MP load fires first, on frame 1, as always.
2. The boot self-test and the DLS memory scan **stay parked** while
   "Entering Online" is up. The gate opens only when the MP load
   has settled: IPL requested, an MRPD interior form active, and
   the player back in the world.
3. The heavy work then runs in the world, at normal frame pacing.
   (The welcome screen follows the self-test, so it appears a few
   seconds later than usual on this build — expected.)
4. Safety net: if the settle signal never comes, a frame-counted
   fallback releases the parked work after ~90 s and logs
   `gate released by fallback`, so the plugin cannot sit dead.

Reading the result: if C boots, the contention theory holds and the
deferral becomes the permanent shape of the real Phase 4 candidate.
If C still hangs, the parked-work theory dies too, and the remaining
suspects narrow to load-time one-shot writes that persist in the
game after they complete — the audit trail (in the companion audit,
`PHASE4-AUDIT-2026-11-07.md`) lists them.

## Questions for the reviewer

1. Is there a mechanism other than contention by which *completed*
   load-time plugin work can prevent the game's script-driven MP
   transition from landing while the plugin's own loop free-runs?
2. In the Phase 4 diff, does anything write persistent game state
   before the transition completes (attach/apply paths that run at
   load, not per frame) that a post-completion state check would
   miss?
3. Can Bisect C's settle gate deadlock against itself — does any
   part of the parked work feed the signals the gate waits on?
4. If C boots: is deferral the right permanent shape, or should the
   self-test and scan instead be time-sliced across frames inside
   the transition window?

Materials: the three .nro files above, each with its exact source
archive — `lspdnx-src-443095a7.zip` (66 entries, SHA-256 begins
`e7f5b0c67a45cf11`), `lspdnx-src-6be8ac43.zip` (67 entries, begins
`f1da24f7132e4ca0`), `lspdnx-src-5ce3e2d9.zip` (67 entries, begins
`4b601a5d1e27ddfa`); the live source tree
`~/workspace/LSPDNX-on-SHVNX/` currently equals the `5ce3e2d9`
archive. Migration scope in
`docs/PHASE4-NEW-DLS-MIGRATION-PREP.md`; full-day audit in
`docs/PHASE4-AUDIT-2026-11-07.md`.
