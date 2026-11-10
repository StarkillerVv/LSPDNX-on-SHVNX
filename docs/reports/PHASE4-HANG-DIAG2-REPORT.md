# PHASE 4 HANG — DIAGNOSTIC #2 (markers inside the boot self-test)

**Diagnostic only — logging only, no behaviour change, joins no stack, never a release.**

- Candidate: `5913222d447696c0975c4f6e4187663bf52b89204a88242bf2614222c010a4f9`
- Size: 1,118,208 B — ⚠ **same size as diagnostic #1 (`7d9dc034`)**; SHA-256 is the only distinguisher.
- ModuleId: `b1ab5ba2915804be882706306016c2e9b3f776eb`
- Baseline: diagnostic #1 `7d9dc034` (tree verified byte-identical to `lspdnx-src-7d9dc034.zip` before editing).
- Changed files vs that baseline: **exactly 2** — `src/selftest.cpp`, `src/core.cpp`. Nothing else.
- Census: **211 unchanged** — zero check lines added, removed, or edited (verified by diff: the selftest diff contains no Check/Check1/Check2 line). Boot headline passed=8 unaffected by construction (markers are not checks; the report path is untouched except one log line in front of the file write).

## Why this build exists

Diagnostic #1's heartbeat proved the main loop completes frame 1 (self-test boot-stage = 1, ON_ENTER_MP ran) and then never reports again in 60 s. The boot self-test's `Step()` is one stage per frame: case 0 (agency exercise) completed on frame 1, so the stall sits in case 1, case 2, case 3, a subsystem tick, or the WAIT. Cases 1–2 are pre-existing code that boots fine on `443095a7`; the new Phase 4 occupants all live in **case 3** — above all its Phase 2 DLS section (embedded builds, fixture parses, the 14-file corpus loop, the sheriff `DlsResolve`, the V2/Stanier compose blocks, the forcer pures, the `DlsAttach` probes). The XML parser itself is already **host-cleared**: the tree's real `ParseDlsText`/`BuildEmbeddedDls` ran on a host harness over all 14 real files, the embedded literals, and every fixture — all parses < 0.1 ms, no timeouts. What a host cannot clear is anything that calls the real ScriptHookV-NX file API — the sheriff `DlsResolve` in its Phase 4 form reads `dls-sheriff.xml` via `scriptReadFile`, and is a named suspect for exactly that reason.

Diagnostic #2 puts a named marker at every bracket of that suspect zone. Each marker is one stop-log ring line plus a **forced** `stations.txt` save (the mechanism diagnostic #1 proved reaches the file even when nothing else moves). The last marker in the file names the block the boot died in — or, if all markers appear, proves the test finished and the stall is after it.

## Marker map

All markers are written by two file-local helpers in `src/selftest.cpp` (`DiagMk` / `DiagMkN`) that touch nothing but the log: `StopLogCp(line)` + `StationLogFlush()`.

| Marker | Placed | Brackets |
|---|---|---|
| `mk step1` | top of `Step()` case 1 | agency verify + PERSONA_ENSURE |
| `mk step2` | top of `Step()` case 2 | persona licence / citations |
| `mk step3` | top of `Step()` case 3 | the whole monster case (PHASE1–PHASE10) |
| `mk step-done` | `Step()` exit, when the stage advanced during the call | one full case completed |
| `mk step3-dls` | start of case 3's Phase 2 DLS section | entry into the DLS blocks |
| `mk emb` | immediately before the embedded-police `BuildEmbeddedDls` | embedded default build |
| `mk fix` | immediately before the first fixture (`kDlsTestXml`) | all fixture parses + siren-step table + pin blocks (host-cleared zone) |
| `mk sync-pre` | immediately before the first probe `DlsAttach` | the `DlsAttach` probe pair |
| `mk sync-post` | immediately after the second probe `DlsAttach` + its checks | attach probes done |
| `mk resolve-pre` | immediately before `DlsResolve(sheriff)` | **the named suspect** (SD file read via the real SHVNX API) |
| `mk resolve-post src=N` | immediately after `DlsResolve` returns | resolve returned; N = the source it resolved from (1 = SD file, 2 = embedded) |
| `mk corpus<i>` (i = 0..13) | end of each corpus-loop iteration | corpus file i parsed + asserted; the LAST corpus marker names the file it died on |
| `mk corpus-done` | immediately after the corpus loop | all 14 defaults + the ambulance/firetruk no-config checks done |
| `mk compose` | before the V2 compose + Stanier transcription blocks | compose blocks |
| `mk force` | before the breathe-forcer pure-decision blocks | forcer pures |
| `mk report` | immediately before `WriteSelfTestFile()` at case 3 completion | the self-test report file write |

Files in corpus order (for reading `mk corpus<i>`): 0 police, 1 sheriff, 2 police2, 3 police3, 4 police4, 5 fbi, 6 fbi2, 7 sheriff2, 8 pranger, 9 riot, 10 policeold1, 11 policeold2, 12 policet, 13 policeb.

### Heartbeat change (src/core.cpp)

Diagnostic #1's `hb` line fired only on game time (≥1000 ms). If the game timer freezes during the MP transition, that rule can never fire again even while frames keep iterating — an ambiguity in diagnostic #1's result. The heartbeat now fires on **either** rule: ≥1000 ms of game time **or ≥120 frames** since the last heartbeat, same line format. Consecutive `hb` lines with climbing `f=` but a frozen `t=` prove the loop is alive and the timer is stopped; no further `hb` lines at all (while `mk` markers are also absent) prove the loop itself stopped.

### Timing footprint (disclosed)

Each marker is one ring line plus one synchronous `stations.txt` write — roughly two dozen extra file writes spread across the boot test's frames, and heartbeats at most every 120 frames thereafter. No logic, condition, deadline, or call is changed anywhere; the parser, `DlsResolve`, and every check are byte-identical in behaviour to diagnostic #1. Markers in retrying cases (case 2 / case 3 before the player is ready) can repeat — that is expected and harmless in a 32-line ring; the *last* lines are the evidence.

## How to read the outcome

- **Last marker is `mk corpus<i>` (or none of the corpus markers, with `mk resolve-post` present):** died inside corpus file i+1's build/parse — read with the host-clearance in mind (the parse is proven on host; a death here points at the embedded-data path on console, not the parser loops).
- **`mk resolve-pre` present, `mk resolve-post` absent:** died inside `DlsResolve(sheriff)` — the SHVNX file-API read is convicted; the fix scopes to the resolve/SD-read path.
- **`mk sync-pre` present, `mk sync-post` absent:** died inside the `DlsAttach` probes.
- **`mk fix` present, `mk sync-pre` absent:** died in the fixture/siren-step/pin span (host-cleared code — would redirect the hunt to on-console data, e.g. the snapshot the compose reads).
- **`mk compose` / `mk force` last:** died in the compose/Stanier blocks or the forcer pures respectively.
- **`mk report` present but no fresh selftest.txt:** died in the report file write itself.
- **All markers through `mk report` + `mk step-done`, heartbeat lines keep coming with `f=` climbing:** the self-test FINISHED — the stall is after the test (a subsystem tick or the transition itself), and the heartbeat fields (`scan=`, `ipl=`, `pr=`) name what it waited on.
- **`hb` lines continue with `f=` climbing but `t=` frozen:** the loop is alive and the game timer is frozen in the transition — a very different fix conversation than a dead loop.
- **Nothing after the frame-1 heartbeat and no `mk step1`:** the stall is in frame 2 before the test's Step — a subsystem tick ahead of `test.Step()` in `Run()`.

## Gates

- Incremental build recompiled exactly 2 units (core.cpp, selftest.cpp); clean `./build.sh` **byte-identical** to the incremental (`cmp` direct): `5913222d…`.
- Fingerprint audit **5/5** + signature audit **PASS** + post-checks **PASS** on both runs.
- Manifest vs the `7d9dc034` snapshot: exactly `src/core.cpp` + `src/selftest.cpp` differ; 49-file tree, no additions/removals.
- Tests NRO `.campaign/lspdnx-drawsoff-cr03.nro` = `82d2bda5…` preserved. `TASK_ARREST_PED` census 0 in source and binary. Marker strings verified present in the built NRO.
- Source ZIP `lspdnx-src-5913222d.zip` — 67 entries (same recipe as baseline), integrity-checked, contents == tree.

## The run (simple words)

1. Copy `lspdnx-5913222d.nro` to the card — **check the SHA-256 first** (it is the same size as the previous diagnostic; the size tells you nothing).
2. Load the game, then load the mod manually from the MG menu, exactly like the last runs.
3. When "Entering Online" comes up, **leave it a full 60 seconds, untouched**. Kill the game.
4. Send **stations.txt zipped** (plus selftest.txt if handy).

The last `mk` line in stations.txt is the answer: it names the exact block the boot died in, and the fix gets built for that block only.
