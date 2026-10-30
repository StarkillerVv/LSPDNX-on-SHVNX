# Next NRO — stage feed single-instance + self-test buffer fix (2026-10-18)

Build: [build/lspdnx.nro](sandbox://workspace/LSPDNX-on-SHVNX/build/lspdnx.nro) — **131,072 B, SHA256 `90234c1f10e62471db84c0219b28d92f18853cd565f515be4b19b5693a72cedd`, ModuleId `119be458577beb550c100e4f58d7c5b39e048456`** — fingerprint audit 5/5 PASS, signature audit PASS, post-checks PASS, byte-identical across two consecutive rebuilds. Two scoped changes only; Phase 1, the DLS memory write path, and the garage rework are untouched.

## 1. Stage feed text is single-instance

StarkillerVv's spec: "delete previous stage text when hitting a new one."

**Call-site census (before):** exactly one stage-change announcement exists — the D-pad Left cycle handler in `DlsTick` posting `"DLS: Stage N"` through the shared stacking `Notify()`. The menu-page Stage row adjust (`DlsMenuAdjustRow`) changes the stage silently today and stays silent. The only other DLS post is the verify-failed error (line ~4693), which is an error notification and keeps stacking, as do all duty/garage/door posts.

**Change:** a new `NotifyStage()` sits next to `NotifyDoor()` and mirrors it exactly — it keeps the last stage feed handle (`g_stageFeedHandle` / `g_stageFeedPosted`), retires it with `HUD::THEFEED_REMOVE_ITEM` (hash `0x35a0954fc4dc4cad`) before posting the new stage's text, and stores the new handle from `END_TEXT_COMMAND_THEFEED_POST_TICKER`. The D-pad handler now calls `NotifyStage(m.buf)`; nothing else changed. Handle lifetime follows NotifyDoor's proven semantics (retire-on-next-post; removing an already-expired handle is a harmless no-op). The remove-native availability probe was factored into a shared `ThefeedRemoveReady()` used by both door and stage paths — same probe, same degrade-to-stacking behavior if the native is unregistered.

**Now replaces vs stacks:** stage announcements (including the return to stage 0, which posts through the same handler) replace; duty, garage, door, self-test and DLS error notifications stack exactly as before.

## 2. Self-test report truncation fix

**Diagnosis ( byte-exact ):** StarkillerVv's latest `lspdnx-selftest.txt` is **639 bytes** — precisely the 640-byte `StrBuf` filled to capacity−1, clipped right after `"\nPHASE2 "`. The garage-roster and dlsmem rows grew the composed report past 640.

**Change:** `StrBuf` is now `StrBufT<kCap>` (capacity as a template parameter; `using StrBuf = StrBufT<640>` keeps every existing user — menu rows, feed messages — byte-identical in size and behavior). The self-test writer composes into `ReportBuf = StrBufT<2048>`. Both writers of the file (boot self-test completion and the live dlsmem rework on state change) call the same `WriteSelfTestFile()`, so both paths get the new capacity.

**Fit, verified by construction:** his clipped file (639 B) + the clipped tail (`PASS\nPHASE1 PASS\n`, 17 B) = **656 B** for the full report as composed today; at the absolute widest field widths (16-digit Hex64 anchor, 10-digit counters) it stays ≈710 B. Capacity 2048 = ~3.1× headroom, so the written file now ends with the complete `PHASE2 PASS\nPHASE1 PASS\n` tail.

**Tripwire:** `StrBufT` gained an `overflowed` latch set the first time any character is dropped (Add/Num/Hex/Hex64). If the report ever outgrows 2048 anyway, `WriteSelfTestFile()` overwrites the tail with `TRUNCATED\n` before saving — a clipped report now says so in the file instead of ending mid-line unnoticed.

## Hardware check (3 lines)

1. Install the new `lspdnx.nro` (stock v1.1, routeb probes out), take any DLS car, siren on.
2. Tap D-pad Left repeatedly through the stages: the feed should only ever show the **newest** "DLS: Stage N" line — the previous one disappears, never a stack.
3. Send back `lspdnx-selftest.txt`: it should now end with the full `PHASE2 PASS` / `PHASE1 PASS` lines, and all counters (`dlsmem`, garage roster=14) read as before.

## 3. Verify-gate fix: the +0x2C word is a per-setting rate, not 220 (2026-10-18)

Build: [build/lspdnx.nro](sandbox://workspace/LSPDNX-on-SHVNX/build/lspdnx.nro) — **135,168 B, SHA256 `c788fce0e9a2c2dbcdd122694e691a6b4c6956a8878b92cc01c1bf211d79caa6`, ModuleId `ddf7660bb6a41de6ff73909d083471ae4282a9c9`** — fingerprint audit 5/5 PASS, signature audit PASS, post-checks PASS, byte-identical across two consecutive rebuilds. §1 (stage feed) and §2 (buffer) are unchanged in this build; this section is the only delta on top of `90234c1f…`.

**The bug.** `DlsMemVerifyBlock` — the §6 first-write gate — required the settings-block header word at +0x2C to equal **220** for every setting id. That value came from Stanier-only probing (setting 13) and was over-generalized into an identity check. The word is a **per-setting sequencer rate**, not a constant.

**Evidence (offline, run 6.1 captures re-derived for this fix).** Header records in `routeb-diff/run61/routeb-diff-scan-cand-24..31.bin`, blocks at 0x5E8 pitch, word at header+0x2C — identical for each id in every capture it appears in:

| id | rate | id | rate | id | rate |
|----|------|----|------|----|------|
| 1  | 220  | 6  | 200  | 11 | 150  |
| 2  | 200  | 7  | 220  | 12 | 200  |
| 3  | 160  | 8  | 150  | 13 | 220  |
| 4  | 180  | 9  | 150  | 15 | 300  |
| 5  | 150  | 10 | 150  |    |      |

**Hardware consequence (confirmed across two sessions).** Only ids whose rate is 220 could ever pass the gate: police (13) and police2 (1) applied stages; **police3 (id 2, rate 200) failed verify on first write** (`vfail=1`), the id latched bad, and no stage ever applied on the Interceptor — exactly the "no stage applies at all" StarkillerVv reported twice.

**The fix.** The `== 220` equality is removed from `DlsMemVerifyBlock`. The identity gate is unchanged otherwise: header count == 20, header id == the expected setting id, all 20 color words byte-exact vs the embedded carcols table. The field is now named in code — `kDmRateOff` (header +0x2C) — and commented as the per-setting rate word, observed for diagnostics and never gated on. Snapshot/restore untouched: the whole-0x5E8 write-back already preserves the header verbatim.

**Diagnostics.** The dlsmem self-test row gains a trailing `rate=<n>`: the ACTIVE id's rate word, read live from its located block header by `DlsMemActiveRate()` at file-write time (0 when no id is active or the block is not located). Same composed row, same `WriteSelfTestFile()` path — the next per-id surprise is now self-diagnosing from the file alone.

### Updated hardware check (Interceptor)

1. Install the new `lspdnx.nro` (stock v1.1, routeb probes out); take the **Interceptor (police3)**, siren on, with `lspdnx-dls-police3.xml` in settings/ as before.
2. Cycle D-pad Left: **Cruise → Stage 2 → Stage 3 must now apply** — patterns change per stage and the Stage 3 headlight wig-wags are visible (previously: nothing applied at any stage).
3. Send back `lspdnx-selftest.txt`: the dlsmem row should show `id=2` with `rate=200` (the run 6.1 value; the live read is authoritative), `vfail` staying **0** across the whole walk, and `applies` counting up. The §1/§2 checks still apply: only the newest "DLS: Stage N" line in the feed, and the file ends with the full PASS tail.

## 4. The DLS fleet test (2026-10-18)

On top of everything in §1–§3 (same NRO line, nothing replaced): an automated per-car test that walks the whole DLS fleet through the ordinary stage machinery, StarkillerVv's idea — his save spawns him in a `police` Stanier, so the test can delete/warp/spawn its way through every model. A per-id regression like the §3 verify gate would fail this in one run instead of hiding behind one dark car.

**Where it lives.** DLS page, new row 4: **Fleet Test**. Press **A** on it to start. The test runs with the menu open; **B / closing the menu aborts** (cleanly — see end state). Start gates: the siren-table scan must have located the table (else the feed posts `Fleet test: table not located yet` and nothing starts), not in a cutscene, and any current vehicle stationary (`Fleet test: stop the vehicle first`). Progress posts through the single-instance feed — one `Fleet test 4/16 police4 …` line at a time, never a stack. While it runs, the DLS stage rows are inert (the test owns the stage) and duty changes are refused (`Fleet test running - finish or abort it first`).

**The walk.** The 16 fleet models in fleet-table order: police, police2, police3, police4, policeb, policet, policeold1, policeold2, sheriff, sheriff2, fbi, fbi2, riot, pranger, ambulance, firetruk. Per model:

1. **Retire first.** The previous car is deleted BEFORE the next model loads: the player steps out beside it (a coordinate warp out of the seat) and the car is deleted unoccupied. His pre-test Stanier is retired the same way at start. Between models the test owns no car; it never owns more than one.
2. **Staged load.** `REQUEST_MODEL` with a ~5 s deadline. Timeout = `spawn=LOADFAIL` (doubles as the port-existence census), next model.
3. **Clear-spot spawn.** No fixed forward offset — the save can leave him anywhere, and the fleet includes genuinely big vehicles. The clearance radius is per model: half the horizontal diagonal of its real dimensions (`GET_MODEL_DIMENSIONS`). Candidates ring the player — 8 headings (front, front diagonals, sides, back diagonals, back) × 3 distances (radius + 3.5 / 8 / 14 m) — so successive cars distribute around him instead of lining up nose-to-tail in one lane. A candidate is clear when no vehicle, ped or object is inside the footprint circle (`IS_ANY_VEHICLE_NEAR_POINT` / `IS_ANY_PED_NEAR_POINT` / `IS_ANY_OBJECT_NEAR_POINT`) and the ground there is at his level (±3.5 m, `GET_GROUND_Z_FOR_3D_COORD`). First clear candidate wins; the spawn is sanity-checked after being put on the ground (still near the candidate, still at ground level) and a bad landing is deleted while the search moves on — a failed placement never leaves a half-spawned entity. No clear candidate = `spawn=NOROOM` (distinct from LOADFAIL); a clear candidate whose creation fails everywhere = `spawn=CREATEFAIL`.
4. **Warp in.** Driver seat, engine on, siren ON with sirens MUTED (`SET_VEHICLE_HAS_MUTED_SIRENS`) — the test is quiet.
5. **Resolve.** The normal DLS machinery attaches to the car as usual: the test records the setting id, the config source (`sd` / `embedded` / `none`) and the id's rate word (header +0x2C, read live). No config within 3 s = FAIL with stages `SKIP`.
6. **Stage walk.** Stages 1 → 2 → 3 → 0 driven through `g_dls.stage` — the exact code path the D-pad and menu use; `DlsMemSync` does the table writes and the verify/snapshot gates are untouched (the test's whole point is exercising them per id). ~1.2 s dwell per stage, counters sampled around each: applies must increase (`OK`), an all-apply-default stage is the legitimate exception (`DEFAULT`, recorded, not faked), no increase without either = `NOAPPLY`, **any verify-fail increase = `VFAIL` and the model FAILs** (remaining stages `SKIP`). The stage-0 return must be accounted by restores if anything was written (`restore=OK`/`FAIL`).

**Pause / abort.** Stepping out of the test car mid-walk pauses it (`Fleet test paused - re-enter the test car`, the stage stays applied); back in resumes; ~10 s out aborts. Closing the menu aborts at any point; a model caught mid-walk gets its line with verdict `ABORTED`.

**End state — complete or aborted, always the same:** stage 0 restored and settled, the test car deleted, a fresh `police` Stanier spawned through the same clear-spot search, the player warped into it (the state his save starts in), and the feed posts `Fleet test done: N/16 PASS` (or the aborted equivalent). He is never left car-less or owning a test car. (Degenerate fallbacks, documented for honesty: if the clear-spot ring somehow finds no room for the Stanier it is forced in ahead of him; if the Stanier model itself would not stream back in after two retries the test finalizes without it — `police` is his save's own spawn car, so that path should be unreachable.)

**riot2 census (17th entry, spawn-only, never scored).** After the 16, the test tries the RCV the same way. StarkillerVv's ground truth: riot2's DLC isn't loaded in the port, so the expected line is exactly `riot2 spawn=LOADFAIL EXPECTED (DLC not loaded)`; the summary keeps the 16-model score and notes the census separately (`| riot2 census: …`). If the model ever does load, the spawn is proven, the car deleted, and the line records it as present — riot2 has no DLS setting, so no stage walk either way.

**Report — `settings/lspdnx-fleettest.txt`** (overwritten as the test progresses, finalized at the end; the only table writes in the whole run go through the normal stage machinery):

```
LSPDNX fleet test (phase 2)
table=found anchor=13@<address> blocks=9
start applies=… restores=… vfail=…
police3 id=2 spawn=OK cfg=sd rate=200 s1=OK s2=OK s3=OK restore=OK PASS
riot2 spawn=LOADFAIL EXPECTED (DLC not loaded)
PASS 16/16 failed: none | riot2 census: LOADFAIL EXPECTED (DLC not loaded)
```

One line per model, fields: `id=`, `spawn=` (OK / LOADFAIL / NOROOM / CREATEFAIL), `cfg=`, `rate=`, `s1=`/`s2=`/`s3=` (OK / DEFAULT / NOAPPLY / VFAIL / SKIP), `restore=`, verdict (PASS / FAIL / ABORTED). The summary line is `PASS n/16` (prefixed `ABORTED ` when it applies) listing the failed models by name.

### Hardware script

1. Install the new `lspdnx.nro` (stock v1.1; everything from §1–§3 is in it unchanged — the boot self-test is untouched). Keep `lspdnx-dls-police3.xml` in settings/ so police3 exercises the `cfg=sd` path.
2. Load the save, go **on duty** wherever it spawns (you start in the Stanier — that's the pre-test car the test retires and replaces). Make sure you're **stopped**.
3. Open the menu (LB + D-pad Up), go to the **DLS** page, highlight **Fleet Test**, press **A**.
4. Watch it cycle: feed lines count `Fleet test n/16 <model>`; each car appears at a clear spot around you (not lined up in front), you're warped in with the muted siren on, and its stages run ~1.2 s apiece. The whole run is roughly 2 minutes. Leave the menu open — closing it aborts (which is also worth trying once mid-run to see the clean abort + fresh Stanier).
5. At the end you should be sitting in a fresh Stanier with `Fleet test done: N/16 PASS` in the feed.
6. Send back **`lspdnx-fleettest.txt`** and **`lspdnx-selftest.txt`** from `switch/gtav-scripthook/settings/`. Expected first run: every model `PASS` (police3 with `cfg=sd rate=200`), the riot2 census line reading `LOADFAIL EXPECTED (DLC not loaded)`, and `PASS 16/16` — plus the selftest's `dlsmem` rows showing `vfail=0` for the whole walk.
