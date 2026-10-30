# Transport F-1 correction — PtxEscortUncommitCar tail decision

**Scope:** the §3.2 defect F-1 from the Transport Options 1+2 audit
(`docs/TRANSPORT-AUDIT.md`), corrected under StarkillerVv's ruling of
2026-10-30 08:22. One file changes: `src/custody.cpp`. Nothing else.

## Candidate identity

| | |
|---|---|
| Baseline | `4a62ea5129c73400459c51cf9d38dcbeecf706eed30dad93caff925c9c80ea13` — 987,136 B (F5 remedy) |
| Candidate | `79b7d1d318e7d87cb4ecf29164ee46267c26447d546d0c516737438895385d8c` — 987,136 B |
| ModuleId | `743cd6dfa3c8c721d94ce9d8278491c85ca8499f` |
| Source ZIP | `lspdnx-src-79b7d1d3.zip` — SHA-256 `77126ebf6d61b45a1bfe2f799dc21ddca9dd3d5e4763b29cad937e77d4832a42`, 66 entries, integrity-tested, custody.cpp verified inside |
| Census | **180, unchanged** (Check 9 / Check1 10 / Check2 161) |

⚠️ **Size collision:** the candidate is 987,136 B — exactly the baseline's
size. SHA-256 is the only distinguisher; verify it before copying to SD.

## The ruling (his words in substance, 2026-10-30 08:22)

Preserve the current un-commit, compaction, and prisoner-state restoration
logic. Change only the tail decision:

| State after un-commit | Required outcome |
|---|---|
| `count == 0` | Fail cleanly; retain the existing notification |
| `count > 0 && loading >= count` | Call `PtxCollectionDone`; continue with prisoners already aboard |
| `count > 0 && loading < count` | Call `PtxEscortBeginTo(now)`; collect the next prisoner |

Invariant: a failed collection of one prisoner must not discard an
otherwise completable batch. The distinction between a prisoner still
seated in the officer's vehicle and one already standing outside it is
preserved.

## The defect (audit F-1)

The pre-correction tail (custody.cpp, baseline) was:

```cpp
    if (g_ptx.count == 0 || g_ptx.loading >= g_ptx.count) {
        Notify("Transport could not collect the prisoner");
        CustodyTransportFail(true);
        return;
    }
    PtxEscortBeginTo(now);
```

`loading >= count` after the removal means every prisoner still in the
batch is already loaded aboard — collection *complete* — yet the job
failed as a whole, discarding the aboard prisoners (the fail funnel
returned them all to standing custody) and posting the sole-prisoner
feed line for multi-prisoner jobs. It contradicted prep §3.2 and the
function's own header comment.

## The correction (the entire diff)

Two hunks, both inside `PtxEscortUncommitCar`'s neighbourhood in
`src/custody.cpp` — 2 lines removed, 14 added (net +12):

```diff
@@ -2809,7 +2809,9 @@
 // back to his seated entry (state only; the entry was
 // never touched otherwise) and the job continues with its
 // remaining prisoners; if he was the only one, the job
-// fails clean with its named feed.
+// fails clean with its named feed. PtxCollectionDone is
+// defined below; the un-commit tail completes through it.
+void PtxCollectionDone(int32_t now);
 void PtxEscortUncommitCar(int32_t now) {
     const int32_t i = g_ptx.loading;
     const int32_t idx = g_ptx.idx[i];
@@ -2829,11 +2831,21 @@
     g_ptx.ped[g_ptx.count] = 0;
     g_ptx.seatOf[g_ptx.count] = -1;
     g_ptx.escFromCar = 0;
-    if (g_ptx.count == 0 || g_ptx.loading >= g_ptx.count) {
+    if (g_ptx.count == 0) {
+        // He was the only one: the job has nobody left.
         Notify("Transport could not collect the prisoner");
         CustodyTransportFail(true);
         return;
     }
+    if (g_ptx.loading >= g_ptx.count) {
+        // Everyone still in the batch is already aboard —
+        // the failed prisoner was the last un-loaded one,
+        // so the collection is complete: the same advance
+        // decision PtxEscortLoaded makes. Failing the job
+        // here would discard the prisoners already loaded.
+        PtxCollectionDone(now);
+        return;
+    }
     PtxEscortBeginTo(now);
 }
```

**Named adjustment (inside custody.cpp, per scope):** the new branch
calls `PtxCollectionDone`, which is *defined below* the un-commit
(custody.cpp:2854) and had no forward declaration. Hunk 1 adds the
one-line declaration `void PtxCollectionDone(int32_t now);` at :2814,
immediately above the un-commit — the file's own forward-declaration
pattern (cf. the transport block at :832–837). No definition moved, no
other declaration touched.

The un-commit body above the tail — the seated-entry restoration
(`e.state = kCustSeated`, custody.cpp:2815–2824), the compaction loop
(:2825–2829), the slot clearing and `--count` (:2830–2832), the
`escFromCar` reset (:2833) — is byte-identical to the baseline. The
function's header comment already described the corrected behaviour;
the code now matches it.

## Branch-by-branch trace (corrected code)

State at the tail: `i = g_ptx.loading` was the failed §3.2 prisoner's
batch index. Indices `[0, i)` are prisoners already confirmed loaded
aboard (`PtxEscortLoaded` advances `loading` past each confirm,
custody.cpp:2903). The compaction shifted every later prisoner one slot
down and `--count` shrank the batch, so at the tail: `[0, i)` aboard,
`[i, count)` still to collect, and `i ≤ count` always.

Both entry points reach the tail the same way — `kPtxEscortTo` in
`CustodyTransportTick`: escStep 0, escort cannot reach the officer's car
(:3330 — exit never issued), and escStep 1, exit deadline with the
prisoner still in the car (:3371).

**Branch A — `count == 0` (custody.cpp:2834).**
Selected when the batch held exactly one prisoner (the failed one).
`Notify("Transport could not collect the prisoner")` (:2836) — the
existing notification, unchanged — then `CustodyTransportFail(true)`
(:2837): silent fail (no second feed line), seated extraction beside
the unit, detach, per-prisoner return, crew stand-down, unit release,
machine reset (:2145). Control leaves the transport machine idle.

**Branch B — `count > 0 && loading >= count` (custody.cpp:2840).**
Since `i ≤ count`, this is exactly `i == count`: no un-loaded prisoner
remains; everyone left in the batch is aboard. `PtxCollectionDone(now)`
(:2846) — collection complete; see the continuation proof below.

**Branch C — `count > 0 && loading < count` (fall-through, :2849).**
Slot `i` now holds the next un-loaded prisoner (compacted into place).
`PtxEscortBeginTo(now)` (:2697) starts his walk-to, recomputing
`escFromCar` from *his* entry — a standing prisoner is walked to
standing; another §3.2 prisoner re-arms the car-collection path. This
branch's behaviour is identical to the pre-correction code, which
reached the same call whenever the combined fail condition was false.

## Continuation proof (Branch B reaches normal delivery)

`PtxCollectionDone` (custody.cpp:2854) is the *same* function the
normal, never-un-committed collection completes through — entered from
`PtxEscortLoaded` when the last confirm advances `loading` to `count`
(:2908–2909) and from the `kPtxEscortLoad` guard (:3443). Branch B adds
a third entry into the one completion path; there is no shortcut and
no second completion path.

From there, the ordinary delivery stages, unchanged:

- **Van:** driver re-enters (`TASK_ENTER_VEHICLE` / warp fallback),
  stage → `kPtxReenter` (:2854 ff.). **Bus:** stage → `kPtxEscortRet`;
  the escort takes the first free passenger seat (his spawn seat may
  hold a prisoner — the audit-verified disclosed approximation,
  prisoner seat mapping untouched).
- `kPtxEscortRet` (:3469): escort seated, lost, or seatless → the job
  drives on regardless — `CustodyTransportDrive(drop)` → `kPtxToDrop`.
- `kPtxReenter` (:3523): driver in seat −1 (warp ladder as backstop) →
  `CustodyTransportDrive(drop)` → `kPtxToDrop`.
- `kPtxToDrop` (:3553): at the drop point, **every committed prisoner
  books through `CustodyBookRecord(idxs[i], 2)`** (:3577) — the
  wrote-gated booking path this lineage inherits from the frozen
  candidate, per passenger, exactly as a normal collection's delivery
  (the stuck-twice in-place delivery at :3610 runs the same loop).
  `count` zeroes, the driver wanders off, stage → `kPtxDepart`.
- `kPtxDepart` (:3618): booked prisoners ride along; at distance or
  the depart cap the unit and crew are released and the machine
  resets.

The prisoners aboard in Branch B are indistinguishable from normally
loaded ones at every stage above: same batch arrays, same booking
loop, same release. Nothing about capacity, dispatch, seat assignment,
escort timing, or booking was touched.

## Regression trace — the single-prisoner failure case

Sole prisoner, §3.2 collection fails (either entry point above):

1. Restoration leg (untouched): his entry, still `kCustTransport`,
  returns to `kCustSeated` — he stays seated in the officer's car
  under a seated custody entry; `transport-collect-miss` logs.
2. Compaction (untouched): batch 1 → 0.
3. Tail: Branch A — the *same* `Notify` + `CustodyTransportFail(true)`
   the pre-correction combined condition produced for this state.
4. The fail funnel (untouched) runs with `count == 0`: its
   per-prisoner loops are no-ops; detach is a no-op (the §3.2 prisoner
   was never attached); crew stand-down, unit release, reset proceed
   exactly as before. The seated-vs-standing distinction in the return
   path (`CustodyTransportReturnPrisoner`, :2019 — a prisoner still
   physically in his commit vehicle goes back to `kCustSeated`,
   otherwise `CustodyToStanding`) is not on this path and not edited.

**Pre-correction behaviours that change — exactly two:**

1. Multi-prisoner jobs with `loading >= count > 0` after an un-commit
   no longer fail the whole job; they complete and deliver the
   prisoners already aboard.
2. Those jobs no longer post the sole-prisoner line "Transport could
   not collect the prisoner"; the line now posts only when the batch
   is genuinely empty (Branch A).

**No fourth behaviour changes.** Branch C's call, the restoration,
compaction, logging, and every other transport path are byte-identical
in behaviour; the 48-file manifest (below) confines the source change
to this one function's tail plus its one-line declaration.

## Census discipline (his instruction)

No self-test was added and the census was **not** raised: it recounts
at **180** (Check 9 / Check1 10 / Check2 161), identical to the
baseline. `src/selftest.cpp` and `src/selftest.h` are byte-identical
to the baseline (manifest). The correction is covered by the traces
above, not by a padded count.

## PROPOSAL ONLY — a native-free regression seam (not implemented)

The tail decision is a pure function of the two post-removal values
`(count, loading)`. It could be factored, inside custody.cpp, into a
small pure helper — e.g. `PtxUncommitTail(count, loading)` returning
an enum {Fail, Done, Next} — with the un-commit calling it, and one
self-test check asserting the three branches at their boundary inputs:
`(0, 0) → Fail`, `(2, 2) → Done`, `(3, 3) → Done`, `(3, 1) → Next`,
`(3, 2) → Next`. That would pin the ruled table mechanically without
natives or a live machine. It is recorded here as a proposal for a
separate decision; per instruction it was **not** implemented and the
census was not raised for it.

## Gates

- Baseline verified pre-edit: both build dirs at `4a62ea51…`
  (987,136 B); the pre-edit tree custody.cpp (SHA-256 `a2d67122…`) is
  byte-identical to the custody.cpp inside `lspdnx-src-4a62ea51.zip`.
- Incremental `./build-inc.sh`: **1 unit recompiled — custody.cpp**
  (custody.h untouched, nothing fans out); fingerprint 5/5, signature
  PASS, post-checks PASS.
- Clean `./build.sh`: fingerprint 5/5, signature PASS, post-checks
  PASS.
- **Incremental vs clean: byte-identical** (`cmp` direct) — both
  `79b7d1d318e7d87cb4ecf29164ee46267c26447d546d0c516737438895385d8c`.
- 48-file `src/` manifest before/after: **custody.cpp is the only
  changed file** (`a2d67122…` → `aa8f89ea…`).
- Census 180, unchanged; `TASK_ARREST_PED` occurrences in `src/`: 0.
- Tests NRO restored after the clean build and verified:
  `build/tests/lspdnx-drawsoff-cr03.nro` = `82d2bda5…`.

## Hardware row (NOT FORCED — the audit's reserved §3.2 row)

On the Switch: start a bus batch (2+ prisoners) where one prisoner is
collected from the officer's own car, let the others load aboard
first, then make that car's collection fail (the exit never
completes). Simple words: **the bus now leaves with the prisoners
already aboard and delivers them, instead of the whole job failing
and everyone being put back on the pavement.** The un-collected
prisoner stays seated in the officer's car, in custody, exactly as
before. Hardware NOT TESTED by this build.
