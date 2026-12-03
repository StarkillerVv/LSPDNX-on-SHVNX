# SETTING-12 INVESTIGATION — why no authored stage lands on fbi/fbi2

Read-only source pass over `~/workspace/lspdnx-rewrite` (tree tip `9c55eb51`,
which contains the `d0398ad1` white-lamp full-record fix). No edits, no build.

Hardware facts under investigation: on `9c55eb51`, FIB Stage 1 is still wrong
**and Stage 2 is also stock** on both FIB cars (Stage 3 stock is by design);
sheriff2 (setting 1) Stage 1 is good. So on setting 12 the applies never land
at all — the white-lamp branch is not the story (it only gates individual lamp
writes inside an apply that already passed the gate; `DlsColorRuleSkipsLamp`,
dls_mem.cpp:1469-1473).

Verdicts up front:

- **SEAM 1 (re-verify latch) — mechanism CONVICTED from code; attribution to
  his session NEEDS THE LOG.** The trap exists exactly as described, is
  permanent, has no in-session recovery, and is armed by two traced
  precursors. One log field (`vfail=`) decides whether it fired in his
  session; two more (`RESTOREFAIL`, `early=`) discriminate the precursors.
- **SEAM 2 (rate 200 vs 220) — KILLED from code.** The rate word enters no
  verify, gate, snapshot or apply decision anywhere in the DLS memory path,
  and setting 12's signature row decodes clean against the other rows.

Supporting facts verified along the way: `DlsSettingIdForModel` maps fbi → 12
and fbi2 → 12 (dls.cpp:575); setting 12 **is** in the signature table
(`kSigIds = {1, 2, 4, 5, 6, 7, 8, 12, 13}`, dls_mem.cpp:167, index s=7); every
apply in the mod — instance (dls_mem.cpp:5669), garage-scene audition
(duty.cpp:3970), detach (duty.cpp:3757) — funnels through the single
reconciler `DlsMemSync`. The only other `DmWriteWord32` writer in the file
(dls_mem.cpp:3812) writes the siren **tone set's** FAST sound field, not a
settings block.

---

## SEAM 1 — the re-verify latch

### The gate and the latch (dls_mem.cpp:1494-1512)

```cpp
int32_t DlsMemApplyMode(int32_t id, const DlsMode& mode, bool newFormat) {
    ...
    if (g_dlsMemIdState[id] == 2) return -1;              // latched: forever
    const uint64_t block = DlsMemBlockFor(id);
    if (!block) return -1;
    if (!g_dlsMemSnapValid || g_dlsMemSnapId != id) {     // re-verify trigger
        if (!DlsMemVerifyBlock(id, block)) {
            g_dlsMemIdState[id] = 2;                      // permanent
            ++m.verifyFails;
            ...
            return -1;
        }
        g_dlsMemIdState[id] = 1;
        g_dlsMemSnapId = id;
        g_dlsMemSnapValid = true;
    }
    ... lamp writes ...
}
```

`g_dlsMemIdState` has exactly three touch points in the whole tree
(dls_mem.cpp:386 declaration, :1504 set-to-2, :1509 set-to-1). **Nothing ever
resets an entry to 0** — not a stage change, not a car change, not a duty
cycle (`DlsMemReleaseAll`, :1725-1735, doesn't touch it), not the garage
scene, and not a rescan (the locate scan runs once; `DlsMemTick` parks at
phase 3 permanently). Once id 12 latches, the only recovery is an NRO/game
restart. That answers (c): **no in-session recovery exists.**

### (d) What the signature actually compares — DmCheckBlock (dls_mem.cpp:1022-1043)

The verify reads the whole 0x5E8 block into the snapshot buffer and checks
exactly three things:

1. word at +0x00 == 20 (light count),
2. word at +0x0C == the setting id,
3. all 20 colour words, at +0x48 + i·0x48 + 0x38, ==
   `0xFF000000 | SigColor(SettingIndexOfId(id), i, 0)` — byte-exact against
   the embedded carcols colours.

Nothing else is compared: **not** flash/phase/f18/speed/tail/corona words,
**not** the header rate word at +0x2C, **not** the head/tail header words.
So the only authored writes that can break a later re-verify are **colour
words that differ from the stock word**. fbi Stage 1 is exactly that: it
authors amber `FF4800` across the rear group over stock `FF0300` / `000AFF` /
`FFFFFF` (lamp 11) / `47A0FF` (lamp 15) — a block carrying Stage 1 writes
fails the check at the first authored lamp. (Secondary contributor: a stage
with brightness ≠ 100 rescales even unauthored lamps' colour words,
dls_mem.cpp:1395-1397; at brightness 100 the scaling is the identity and
unauthored lamps write their snapshot colour back unchanged.)

### (a) The sequence, in plain steps

State: one snapshot slot (`g_dlsMemSnap` + `g_dlsMemSnapId`), written **only**
inside `DlsMemApplyMode`, after a successful verify, before that call's lamp
writes (:1509-1511). Restores never change it.

1. Apply id X: snapId ≠ X → verify block X (must be stock) → snapshot := X's
   stock bytes, snapId := X → authored writes land on block X.
2. Stage change on the same car (same id, same cfg): no restore (the stage
   is rewritten in place), snapId still X → **no re-verify** → apply proceeds
   from the stock snapshot. Safe.
3. Car/id change, cfg change, detach, vehicle-gone: `DlsMemSync` /
   `DlsMemReleaseAll` restore **first** — `DlsMemRestoreApplied` writes the
   snapshot back over `m.apBlock`, but only if `g_dlsMemSnapId == m.apId`
   (:1055-1068). Block X returns to stock before the snapshot slot is allowed
   to move. Then the new id verifies against its own stock block. Safe —
   **as long as the write-back succeeds.**
4. The hole: `DlsMemWriteSnapshotBack` can fail (range no longer writable,
   or readback mismatch, :1040-1053). The restore then sets the sticky
   `m.restoreFailed = true`, clears `apWritten` — **and leaves block X
   carrying its authored colour words, with no record of which block is
   dirty.** The same end state is reachable via a mid-apply write fault
   whose snapshot-back also fails (the `(void)`-cast calls at :1548/:1564/
   :1590 discard the result and don't even set `restoreFailed`).
5. Any later apply takes the snapshot slot for another id (snapId moves).
   The dirty block X is now unowned and unrestorable (a restore keys off
   snapId == apId, which can never be true for X again while its block is
   dirty).
6. The officer returns to a car on setting X: snapId ≠ X → re-verify →
   `DmCheckBlock` hits the authored colour words → **fail → IdState[X] = 2,
   permanently.** Every subsequent apply for X returns −1 at the latch;
   `DlsMemSync` fail-latches per (id, stage, cfg) and posts the feed line
   *"DLS: setting verify failed - stage not applied"* once per new desire
   triple (:1713-1718).

So yes: a re-verify **can** run against a block still carrying authored
writes — exactly when a restore or snapshot-back silently failed earlier.
Within the reconciler's discipline that failure is the *only* dirty-block
path; every orderly transition restores before the snapshot moves.

There is a second, independent precursor that needs no prior landing at all:

- **First-apply failure on the picked block (full-walk scans only).** The
  scan's colour matcher (`DmEvalF2`, :806-848) records a block for an id when
  it finds the 20 signature colours in sequence — it never checks the header
  count/id words that `DmCheckBlock` requires. A recorded **order-1 (BGR)**
  match is stored individually (:386ff fall-through in `DmNoteFoundBlock`);
  if the scan finishes by the full walk (`early=0`) and id 12's only recorded
  block is such a copy (or the pitch derivation from the nearest found block
  doesn't land on the live block), `DlsMemBlockFor` returns it (pass 1,
  :978-999) and the first verify fails on the colour or header words →
  latch on the **first** FIB desire of the session, nothing ever having
  landed. The early exit forecloses this: an order-0 candidate only ends the
  scan when `DmValidateTableAt` proves **all nine** derived blocks pass the
  full §6 check (:403-419), and `DlsMemBlockFor` prefers the recorded order-0
  entry — so with `early=1`, a first-apply verify failure on a pristine
  block is impossible in code.

One latent hazard, stated for completeness: `DmCheckBlock` fills
`g_dlsMemSnap` with the candidate block's bytes *before* checking, so a
failed verify leaves the failing block's bytes in the buffer while
`g_dlsMemSnapId` still names the previous id. In every traced `DlsMemSync`
flow the restores run before any verify that could clobber the buffer, so
this is not a live path today — but the buffer/snapId pair is one future
call-site away from restoring the wrong bytes onto a block.

### (b) Do the two FIB cars poison each other?

Stronger than poisoning: **there is only one of everything.** The settings
table holds one block per *setting id*, not per car — fbi and fbi2 both
resolve to setting 12 and write the same block at the same address. There is
one `g_dlsMemIdState[12]`, and the single snapshot slot is global across all
ids. A latch on 12 kills both FIB cars identically; an apply for one *is* an
apply for the other. (The same is true of setting 1, shared by
police2/police4/sheriff2/pranger/riot, dls.cpp:573-578 — which is why
sheriff2 working also proves id 1's state is healthy.)

### Smallest fix shape (described only — Seam 1's design flaw is convicted)

1. **Candidate iteration before latching:** in `DlsMemApplyMode`, when the
   `DlsMemBlockFor` candidate fails `DmCheckBlock`, walk the remaining
   recorded blocks for the same id (order-0 first, then any order) and apply
   against the first that verifies; set state 2 only when no recorded
   candidate verifies. The gate is not weakened — every candidate still
   passes the full §6 check before a single word is written — but a stale
   copy can no longer permanently outrank the live table. This kills
   precursor B outright.
2. **Restore-failure retry:** when a snapshot write-back fails, keep the
   (id, block) pair as a pending-restore record instead of dropping it on
   the floor; the next `DlsMemSync` for that id retries the write-back from
   the still-held stock snapshot *before* any verify is contemplated. This
   closes precursor A at its source (today the failure is a sticky flag and
   a dirty block nobody owns).

---

## SEAM 2 — the rate angle: KILLED

Every place the setting's rate could enter a decision was checked:

- `DmCheckBlock` never reads +0x2C. Its own comment (dls_mem.cpp:1005-1011)
  documents that an earlier `== 220` gate — generalised from Stanier-only
  probing, i.e. the Oct 18 precedent — **was removed** precisely because it
  rejected every other id on first write; the rate "is NOT checked".
- The scan matcher (`DmEvalF2`) and the early-exit proof
  (`DmValidateTableAt`) are colour-only; no rate term exists in either.
- The rate's only live use is as a **write value**: `DlsStageRateWord`
  (:1174-1178) picks what an apply writes at +0x2C — the stage's boost
  (3520), else its authored `bpm=`, else the snapshot's stock word. It is
  compared against nothing.
- `DlsMemActiveRate()` (duty.cpp:4412-4420) reads the active block's rate
  word purely to print `rate=` in the self-test line; its comment states it
  outright: "Diagnostic only — the rate is per-setting data (150..300
  across the fleet), never a gate."
- A grep for rate constants across `dls_mem.cpp` finds no other gate: the
  remaining "220" hits are comments and one unrelated selector-index note
  (:5250).

Gate data for id 12 itself: the signature table carries **colours only** (no
rate word, no masks beyond the XOR obfuscation, which is a pure function of
(s, i) shared by all rows). Decoding row s=7 with `SigMask` yields 20 colours,
**all** inside the known 16-colour fleet set — no garbage, no outliers:
`FF0300 000AFF FF0300 000AFF FF0300 FF0300 000AFF 000AFF FF0300 FFFFFF FFFFFF
FF0300 FF0300 000AFF 47A0FF 000AFF FF0300 000AFF FF0300 000AFF` — the white
pair `FFFFFF` sits at lamps 10/11 (indices 9/10) exactly as the code's colour
rule expects for settings 2 and 12 (:1096-1100), and lamp 15 is `47A0FF`,
matching the lamp chat's byte-exact carcols decode. Rows 1 and 13 decode to
the same kind of set with no structural difference. **Setting 12's rate of
200 cannot fail any check that settings 1/13 pass at 220, because no such
check exists.**

---

## The log lines that decide it

Two files carry DLS state; both are rewritten as the session runs, and the
counters are cumulative for the session (never decremented), so the copies
he sends after a session hold the session's final truth.

**stations.txt** (duty.cpp `LogDlsScan`, :1427-1470):

```
DLS table: scan=found ms=<scanMs> early=<0|1> blocks=<n> tbl=<anchorId> rej=<rejects>
DLS stage: n=<stage> items=<n> phases=<n> steady=<n> steadyon=<0|1> bright=<n> boost=<0|1> bpm=<n> siren=<n> pin=<0|1>
```
(or `DLS stage: none written` when no stage is currently applied — the stage
line is set only by a successful apply, :1686-1712, and cleared on detach /
stock hold.)

**selftest.txt** (selftest.cpp:2901-2933), the counter line:

```
PHASE2 dlsmem scan=found blocks=<n> ms=<ms> early=<0|1> rej=<n> tbl=<anchorId>@<hex>
PHASE2 dlsmem id=<apId|-> stage=<apStage|-> applies=<n> restores=<n> vfail=<n> <OK|RESTOREFAIL> rate=<n>
```

Field semantics that matter: `vfail=` is `g_dlsMem.verifyFails`, incremented
**only** at dls_mem.cpp:1505 — i.e. only when a real `DmCheckBlock` fails.
The latch's early return (:1499) does **not** increment it. `applies=` counts
successful applies across **all** ids; `id=`/`stage=` show the desire applied
at file-write time; `RESTOREFAIL` is the sticky restore-failure flag
(:1064); `rate=` is diagnostic only (see Seam 2).

### Decision table for his session's lines

| Observation | Verdict |
|---|---|
| `vfail=0` | **Seam 1 cleared for this session.** No verify ever failed, so the latch never fired; applies on 12 were either never desired or failed for a non-gate reason. Look outside the two seams (desire/config side). |
| `vfail≥1` | **Seam 1 fired.** At least one real verify failure happened; from that moment id 12 (if it was the failing id) is dead for the session. Discriminate the precursor below. |
| `vfail≥1` **and** `RESTOREFAIL` | **Precursor A**: a restore/snapshot-back failed, a block was left dirty, and a later re-verify latched it. Fits best if a FIB stage visibly landed earlier in the session (in the car or in the garage audition) before dying. |
| `vfail≥1`, no `RESTOREFAIL`, `early=0` | **Precursor B** territory: full-walk scan; id 12's picked block was never whole-table-validated (order-1 copy or bad derivation), or the mid-apply write-fault variant of A (which doesn't set the flag). |
| `vfail≥1`, no `RESTOREFAIL`, `early=1` | The whole table — block 12 included — passed the full §6 check at scan time, so the failure was a **dirty re-verify** (precursor A class), not a bad block pick. |
| Feed showed *"DLS: setting verify failed - stage not applied"* while cycling FIB stages | Corroborates a failure/latch (posted once per new id+stage+cfg desire that fails, :1713-1718). Absence proves nothing — the feed queue can drop posts. |

Note the one gap in the log's vision: `vfail=` is global, not per-id. With
sheriff2 applying cleanly in the same session, a `vfail≥1` alongside "only
the FIB cars fail" points at id 12 by elimination; a session where he drives
*only* the FIB cars makes it direct.

## What the Stanier Stage 2 check separates

Stanier is `police`, setting **13** (duty roster map, dls.cpp:573) — a
different id from both sheriff2's 1 and the FIB cars' 12. Stage desire,
compose and apply are setting-agnostic: one `DlsMemSync` → `DlsMemApplyMode`
path serves every id, and for declared configs the stock stage is Stage 3,
so Stage 2 is an authored stage on every car.

- **Stanier Stage 2 lands** → the stage-2 machinery (desire generation,
  declared-stage compose, header writes) is proven live on a second setting
  id. The FIB Stage 2 failure is then local to id 12's state — gate, latch
  or block pick — i.e. Seam 1 territory, and only Seam 1 territory.
- **Stanier Stage 2 is also stock** → no per-id mechanism can explain it:
  IdState is per-id, and sheriff2's Stage 1 landing already proves the apply
  path works. A fleet-wide Stage 2 failure would be a different defect class
  (stage-2 desire never generated, or Stage 2 misclassified as stock) and
  would demote Seam 1 to explaining at most the FIB Stage 1 half — with
  `vfail=` arbitrating even that.

## Bottom line

Seam 2 is dead. Seam 1 is a real, permanent, code-convicted trap with two
traced ways to arm it, but convicting it *for his session* takes one number:
**`vfail=` on the `PHASE2 dlsmem` line of selftest.txt** (with `RESTOREFAIL`
and `early=` on the same two lines naming the precursor). If `vfail=0`, both
named seams are cleared and the hunt moves to the desire/config side.
