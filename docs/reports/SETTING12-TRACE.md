# SETTING12-TRACE — why setting 12 applies but never renders

**Candidate `9937c53c`** (listen-only probe — no behaviour change)
SHA-256 `9937c53c415cc2b32962222c814e2b6ab7ef9fd9026a87adc2b067ca84dbeae1` · 1,306,624 B (new size — no collision with the 1,302,528 B pair `9c55eb51`/`8317f2cf`) · ModuleId `f7092c8ad9a8fcba17b50c044657aa60ca85745f`
Base: `8317f2cf`, reproduced byte-for-byte before any edit.

## The settled facts this trace works under

On `8317f2cf`, the session log reads `DLS table: scan=found ms=30931 early=0 blocks=9 tbl=1 rej=2` — the census walked to its natural end and recorded exactly ONE run of 9 blocks; no competing copy existed in the walked space. In that same boot: sheriff2 (setting 1) Stage 1 renders authored; the FIB cars (setting 12) render stock at Stages 1 and 2, while setting 12's Stage 1 apply returns 1 (stage line published: items=24 phases=8 steady=4 bright=110), writes read back clean, `DmCheckBlock` passes on the picked block, no latch. Three theories were already dead (white-lamp colour-only write as the whole story; the re-verify latch for his session; the duplicate-anchor pick) and were not revived.

## Phase 1 — Seam A: within-run addressing for id 12 — **KILLED from code**

**Which nine ids the run holds, and their slot order.** The fleet set is `kSigIds = {1, 2, 4, 5, 6, 7, 8, 12, 13}` (`src/dls_mem.cpp:167`) — NOT contiguous: id 12 sits after a gap (9, 10, 11 are not fleet settings). Every address derivation in the tree works in id VALUES at the table pitch `kDmSettingBlockSize = 0x5E8` (`src/dls_mem.h:12`); the list index of an id is never used as a pitch multiplier anywhere:

- The F2 matcher identifies a found strong's setting by matching its full 20 strided colour words against the embedded signature rows (`DmEvalF2`, dls_mem.cpp:845-882) — content, not position.
- The census record derives all nine blocks from a proven anchor as `anchor + (id − anchorId) × 0x5E8` with id values (`DmNoteFoundBlock`, dls_mem.cpp:380-384).
- The table proof does the same per id (`DmValidateTableAt`, dls_mem.cpp:441-447), and the cluster pick's origin key is `block − id × 0x5E8` (`DlsPickBlockIndex`, dls_mem.cpp:1046).
- `DlsMemBlockFor`'s fallback derivation from the nearest found block also uses `(id − fb.settingId) × 0x5E8` (dls_mem.cpp:1140).

**The verify is independent truth, not derivation constants.** Before the first write to an id, `DlsMemApplyMode` runs `DmCheckBlock(id, block, …)` (dls_mem.cpp:1160-1178), which requires: header count word (+0x00) == 20; header id word (+0x0C) == the setting id VALUE; and all 20 colour words == `0xFF000000 | SigColor(s, i, 0)` — the embedded carcols signature for that setting (the same table the build's signature audit unmasks byte-exact against `kDlsFleet`). `DmValidateTableAt` runs this same check for every fleet id at its pitch offset before a run is recorded at all.

Consequence: under a packed-by-index layout, the block at `(12 − anchorId) × 0x5E8` would carry a different header id and different colours, and both the table proof and the apply-time gate would fail. They pass. The one honest caveat — the recorded candidate for 12 was itself pitch-derived at census time — is covered by exactly this: the apply-time gate checks the target's CONTENT against carcols truth, not against the derivation. There is no derivation in the code under which id 12's apply target is a different slot than the game's id-12 slot while the gate passes. **Seam A is killed.**

## Phase 1 — Seam B: post-apply clobber via the single-slot snapshot — **KILLED from code**

The snapshot is a single slot (`g_dlsMemSnap` / `g_dlsMemSnapId` / `g_dlsMemSnapValid`, dls_mem.cpp:424-428), but every restore is keyed to it:

- `DlsMemRestoreApplied` (dls_mem.cpp:1199-1213) writes the snapshot back to `m.apBlock` ONLY when `g_dlsMemSnapValid && g_dlsMemSnapId == m.apId`, and `m.apBlock` is assigned at the end of the same `DlsMemApplyMode` call that (re)took the snapshot for that id. Snapshot owner, applied id and restore target cannot drift apart.
- `DlsMemSync` restores only on a desire transition — no desire, id change, or cfg change (dls_mem.cpp:1785) — and clears the applied state in the same breath (no-desire path, :1787-1797). A stage cycle on the same id+cfg never restores; the stock-stage (`wantDefault`) branch restores the SAME id it holds (:1805).
- The two-car walk, both directions: car switch runs `DlsShutdownInstance` → `DlsMemReleaseAll` → restore of the OLD car's id (guard passes: snapshot owner == applied id == that car's setting) BEFORE `DlsAttach` binds the new car (`DlsTick`, dls_mem.cpp:5570-5576; `DlsShutdownInstance`, :2077-2097). The new car's first apply then re-verifies (snapshot id differs) against its own pristine block, retakes the snapshot under its own id, and writes. Stage-off (hold) is a no-desire sync: restore of the same id, state cleared.
- The garage scene's sync calls are fenced: `SceneSirenReset` releases the desire through `DlsMemSync(false, …)` — restore + state clear — before the instance resumes (duty.cpp:3750-3759; `SceneSirenTick`, duty.cpp:3963-3975).
- The only other `DlsMemWriteSnapshotBack` callers are `DlsMemApplyMode`'s partial-write paths (dls_mem.cpp:1692, 1708, 1734): they run BEFORE an apply completes, end in `return -1`, and make Sync fail-latch WITHOUT publishing the stage line. The settled facts (stage line published, apply returned 1) exclude them for his session.
- A full grep confines every writer of the snapshot and of table blocks to the paths above; the self-test composes against a synthetic image and never applies.

So no path writes stock bytes back over id 12's block after a successful apply while leaving the reconciler believing it is written — the clobber-then-no-reapply shape has no producer in this code. One residual honesty note: `DlsMemSync`'s already-exactly-there early return (dls_mem.cpp:1778-1781) means a clobber originating OUTSIDE this code (the game itself, or a writer nobody has traced) would never be re-asserted. That is not Seam B as posed — and it is precisely what the probe below measures. **Seam B is killed as a code path; the question it leaves is empirical, so Phase 2 took the probe path.**

## Phase 2 — the probe (built, because neither seam convicted)

Listen-only. No writes to the table, no reconciler state touched — reads and log lines only. All changes are in `src/dls_mem.cpp` (probe block + five hooks), `src/dls_mem.h` (two declarations) and `src/duty.cpp` (the stations.txt print).

**Watched words** — eight words every apply writes: the FlashSeq (+0x20) and colour (+0x38) words of lights 0, 1, 2 and 12 (record base `0x48 + light×0x48` from the block base). The block's literal first eight words (+0x00…) are never written by any apply (count, id, RotationSeq…), so they cannot discriminate anything; the watched set is the first written words that can. Lights 0-2 are front/bar lamps on every fleet car; light 12 (lamp id 13) is the rear-group lamp whose stock-vs-authored values differ most on setting 12.

**What it logs** (own 24-line ring, printed into stations.txt as a `DLS probe:` section directly under the `DLS table:` line — a dedicated ring because the shared DLS runtime ring turns over too fast to hold a conviction):

- On every successful apply (`DlsMemSync` r == 1; the pre-words are captured inside `DlsMemApplyMode` after the §6 verify, before the write loops):
  - `probe apply id=<id> stg=<stage> blk=<address>`
  - `probe pre id=<id> w=<8 hex words>` — the block before the apply
  - `probe post id=<id> w=<8 hex words>` — the block after the apply
- Re-reads of the watched block, each logged as `probe recheck id=<id> via=<how> rev=<mask> w=<8 hex words>`:
  - `via=delay` — ~3 s after the apply, from `DlsMemTick` (one shot per apply);
  - `via=trans` — at the next desire change (stage press, stage-off, car change of desire), fired at `DlsMemSync` entry BEFORE that call restores or rewrites anything;
  - `via=release` — at `DlsMemReleaseAll` (vehicle gone / instance shutdown), before the restore.
  - `rev=` is the bitmask of watched words that are back at their PRE-apply (stock) value while differing from their POST-apply value.
- Setting 1 is logged identically whenever a setting-1 car is used — it is the control, same code path, no special-casing. Garage-scene audition applies go through the same Sync and are logged the same way.

Per-frame cost: one boolean check in `DlsMemTick` plus one in `DlsMemSync`; all reads and formatting happen on apply/transition events and the single delayed re-read.

## Gates

| Gate | Result |
|---|---|
| Base `8317f2cf` reproduced byte-for-byte pre-edit | PASS (SHA-256 `8317f2cf…`, 1,302,528 B, ModuleId `1066044d…`) |
| Fingerprint audit | 5/5 |
| Signature audit | PASS (9 settings × 20 colours; model→setting map consistent) |
| Post-build checks | PASS |
| Clean == incremental | PASS — `build.sh` and wiped `build-inc.sh` both produce `9937c53c…` |
| Source ZIP standalone rebuild | PASS — ZIP extracted into a fresh tree copy rebuilds to the identical NRO |
| Host suite | 250 passed, 0 failed (held at baseline; no battery covers the probe's log-only seams) |
| Self-test census | Held — `selftest.cpp` is byte-identical to base; the probe adds no self-test lines |

Source diff vs base: `src/dls_mem.cpp` (probe + hooks), `src/dls_mem.h` (declarations), `src/duty.cpp` (log print) — nothing else.

## Hardware rows — what to do and what each outcome proves

Keep the session focused (the probe ring holds 24 lines; one apply + its rechecks is 5 lines):

1. **Control first — sheriff2 (setting 1).** Enter Stage 1, wait ~5 s, cycle to Stage 2, wait ~5 s, cycle to Stage 3, then back to Stage 1.
2. **Then an FIB car (setting 12).** Enter Stage 1, watch the rear for ~5 s, cycle 2 → 3 → 1 the same way.
3. **Send back the `DLS probe:` section of stations.txt** (it sits right under the `DLS table:` line), plus whether the FIB rear still showed stock.

Reading the lines:

- **id=12 `post` == `pre`** (the apply changed none of the watched words) → contradicts the r==1 readbacks; would reopen addressing (Seam A) despite the trace.
- **id=12 rechecks `rev=0x00000000` with `w=` still equal to `post`, car still renders stock** → the block KEEPS the authored words and the game doesn't render them: neither seam — the hunt moves to the render binding itself (what the game actually reads for these cars).
- **id=12 recheck `rev=` nonzero** → something reverts the block after a successful apply. `via=delay` means it happened within ~3 s with no input (a writer outside the reconciler — game-side or untraced); `via=trans`/`via=release` timestamps it to the next press or the car switch.
- **Control id=1**: expected `post` ≠ `pre` and `rev=0x00000000` throughout. If the control ALSO shows `rev` nonzero, the reversion is global, not per-id — a different hunt entirely.
