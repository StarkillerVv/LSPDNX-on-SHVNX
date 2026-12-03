# BLOCKPICK AUDIT — the setting-12 block pick, and the cluster fix

Audit-then-build over `~/workspace/lspdnx-rewrite`, base tip `9c55eb51`
(reproduced byte-for-byte before any edit: SHA-256
`9c55eb514c70ed9502f61fbbcf18d1d3687b1559fcdddc3bddb3ba12fff07ea4`,
1,302,528 B, ModuleId `db516afd…`).

**Verdict: the duplicate picture is CONFIRMED — with one refinement.
In the convicted boot the pick was never per-id at all: the scan's
§7 early exit committed all nine ids to a single anchor run, and
that run was a complete, byte-exact copy of the table that the game
does not render from. One candidate was built (below).**

Candidate: **`8317f2cf`** — SHA-256
`8317f2cf2a7aa0c161111165796cb3ee4fb9b24a0bb76af6e25062011bb46337`,
1,302,528 B (⚠ **same size as the base `9c55eb51`** — the hash is
the only distinguisher), ModuleId `1066044dbb529a3cdc68335af7ed0659b93df850`.

---

## Phase 1 — audit

### How the scan records candidates (base tree, `src/dls_mem.cpp`)

- Regions are collected by an `svcQueryMemory` walk, sorted by base,
  deduped/clamped, dispositioned (`DmDecideDispositions`), then
  stable-partitioned by `DmBiasScanOrder` (:717) into scan classes:
  **type-5 heap regions first** (address order within class), then
  the main image's Scan regions, then other Scan regions. The
  stream matcher (`DmEvalF2`, :808) reports a block for a fleet id
  when it sees that setting's full 20-colour F2 run (records at
  0x48 stride, colours at +0x38); the implied block is
  `arrayBase − 0x48`.
- `DmNoteFoundBlock` (:330) dedupes by exact block address and
  appends to `g_dmBlocks[]` (cap 64). Two recording paths:
  1. **The §7 proof path.** An order-0 (RGB) note triggers
     `DmValidateTableAt` (:404): all nine fleet blocks derived
     from the candidate by the 0x5E8 pitch must pass the §6 check
     (`DmCheckBlock`) in full. On success the nine derived blocks
     are recorded and — in the base tree — **`DmFinishScan(true)`
     ends the scan immediately**. On failure the candidate is
     *not recorded* (only `rej=` increments) and the walk resumes.
  2. **The full-walk path.** If no proof ever lands, every F2
     strong (either colour order) is recorded individually, in
     walk order, unchecked.
- So per id there can be several recorded candidates after a full
  walk, but **exactly one per id after an early exit** — the
  anchor-derived one.

### The pick rule as shipped (`DlsMemBlockFor`, base :977)

1. First recorded candidate with the exact id and order 0;
2. else first recorded candidate with the exact id, any order;
3. else pitch-derivation from the nearest-id recorded block.

No step anywhere tests *liveness*. The only gate downstream is
`DmCheckBlock` (:1014) — header count == 20, header id == the
setting id, all 20 colour words byte-exact against the embedded
carcols signature — a **content** check. A complete duplicate
passes it by construction, and `DmValidateTableAt` (the same
check ×9 at pitch) cannot distinguish a complete duplicate from
the live table either. DLS-MEMORY §7.3 named this exact residual
exposure ("a SECOND COMPLETE table … that is not the live one")
and accepted it on run 10's evidence that the first canonical
run renders.

### The convicted session (his `stations.txt`, the FIB session)

`DLS table: scan=found ms=6210 early=1 blocks=9 tbl=1 rej=0` —
the scan finished by the proof path, zero rejects, exactly the
nine derived blocks of **one** anchor run. `blocks=9` also proves
no individual note preceded the proof: the found list was the
anchor run and nothing else.

`DLS stage: n=1 items=24 phases=8 steady=4 steadyon=0 bright=110`
publishes only when `DlsMemApplyMode` returns 1 (`DlsMemSync`,
the `r == 1` branch), and the counts are the applied mode's own.
They match the embedded fbi/fbi2 Stage 1 **exactly** (24 items,
8 phased, steady `1,6,17,18`, brightness 110 — counted from
`kDlsDefault_fbi`/`kDlsDefault_fbi2` in `src/dls_defaults.h`),
and the override files on his card (`dls-fbi.xml` /
`dls-fbi2.xml`, uploaded in the same batch) carry the identical
Stage 1 — so whichever source `DlsResolve` picked, the corrected
amber config is what applied. The config side is closed.

Apply returning 1 means: the picked block passed `DmCheckBlock`,
every write landed and read back, no latch fired (the
SETTING12-INVESTIGATION's Seam-1 latch blocks the apply at its
first line when set — it did not fire here), no rollback. The car
rendered the stock pattern at every authored stage anyway. The
only reading consistent with all of it: **the anchor run of that
boot is a complete byte-exact copy the game does not render
from** — the mapped carcols resource image class the lamp chat
named. (The `force on buf=0x887A37BE0` line in the same file is
the forcer's per-vehicle siren buffer, not the settings block;
it identifies the session, not the pick.)

### Why 12, while 1/13 render

The machinery has **no per-id component in an early-exit boot**:
one anchor supplies all nine blocks, so all nine share its fate
*per boot*. In the FIB boot the anchor was the duplicate; in the
boots where sheriff2 (1) and the Stanier (13) rendered, the
anchor was the live run. Which complete run anchors is decided
by which run's first order-0 strong the biased walk crosses
first — heap layout, not setting id. Id 12 is not special in the
machinery at all; it is simply the setting whose failure is
visible (its authored stages differ from stock the most, and it
was the one under test).

One open empirical point, stated plainly: the session file
exercises only setting 12, so the 1/13-good reports are
cross-boot evidence. If a *same-boot* split (sheriff2 rendering
while an FIB car shows stock, one boot, one scan) were ever
demonstrated, the single-anchor model would be falsified and the
hunt would have to move — but no code path in the tree can
produce a per-id split from an `early=1 blocks=9` found list.

Probe-era geometry, for the record: in runs 8 and 10 the F2
strongs exist in **exactly one region** — a type-5 heap region
of ~0x88e0000 B holding the nine blocks at exact pitch (run 10's
write test rendered from it). The duplicates in probe evidence
were F1-form structures (per-vehicle/pool siren data) and one
F2 fragment differing in a non-colour field (run 6.1) — never a
second complete F2 run. A complete F2 duplicate is therefore
transient: resident in some boots (the convicted one), absent
in others.

### Exposure of the other ids

- **All nine fleet ids, identically**, on any boot where a
  non-live complete run is crossed first. Nothing about 12 is
  privileged or protected.
- A second, quieter exposure exists on full-walk boots
  (`early=0`): under the shipped first-recorded rule, a lone or
  fragment candidate recorded *before* the live table for some
  id would win that id's pick and then fail `DmCheckBlock` at
  apply — the SETTING12-INVESTIGATION's precursor B (latch on
  first desire). The fix below closes this one too.
- Non-fleet setting ids never reach the pick
  (`SettingIndexOfId` gate).

### What was not the defect

The pitch derivation (not exercised in an early-exit boot — the
recorded blocks *are* the verified ones), the rate seam (killed
by the earlier investigation; no rate term exists in any check),
the latch (proven not fired by the stage line), and the §6.5
white-lamp rule (it gates lamp writes *inside* an apply; this
defect is upstream of the apply entirely).

---

## Phase 2 — the fix (candidate `8317f2cf`)

Two changes, both in `src/dls_mem.cpp`. The verify gate is
untouched — `DmCheckBlock` and `DmValidateTableAt` are byte-for-
byte as shipped; this changes *which* candidates are on record
and *which* of them is offered, never whether a block must
verify before a write.

### 1. Census — competing runs get recorded

`DmNoteFoundBlock` (now :338): a proven run is recorded as a
cluster (dedupe-aware) and the walk **continues** instead of
finishing. The scan finishes on the **second** proof
(`kDmMaxClusters = 2`, :327-328) or at the walk's natural end.
Rejected candidates are still never recorded; the fragment
protection is exactly as before. Consequence in the log: a boot
with a competing complete run now reads `blocks=18`; a boot
with a single run walks to the end (`early=0`, `ms=` longer
than the old ~6 s) — DLS desires pend and land when the scan
finishes, as they already do before any finish.

### 2. Cluster pick — `DlsPickBlockIndex` (:1035)

Factored as a pure function over the candidate addresses/ids/
orders/region classes, and `DlsMemBlockFor` (:1106) is built on
it. Two candidates share a cluster iff they are pitch-consistent
— `block − id × 0x5E8` (the table-origin key) equal. Clusters
are preferred:

1. **Heap clusters first** (every candidate's region type 5) —
   the live table is a heap allocation in every capture on
   record; a mapped resource image is a separate mapping, not
   the heap. This is the layer that answers the convicted
   geometry: the duplicate may be recorded first, but if it is
   a non-heap mapping, the heap table's cluster wins the pick.
2. **Most distinct fleet ids** — the live table is the complete
   run; fragments and lone staging copies can no longer shadow
   it for a shared id (this also kills precursor B above: a
   lone candidate recorded before the table no longer wins).
3. **Earliest recorded** — the standing tie-break.

Within the chosen cluster the standing rule applies verbatim
(order 0 first, then any order, first recorded first); clusters
are tried in preference order until one carries the id; if no
candidate carries it, the pitch derivation runs exactly as
before. With a single recorded run the pick reduces *exactly*
to the shipped rule. Derived blocks carry their anchor
candidate's region tag (the run's region as found).

**Stated limit:** if a competing complete run is *also*
heap-resident and complete, no content check can arbitrate it
(§7.3's residual) and layer 3 keeps the standing first-recorded
outcome. Even then the census changes the failure from invisible
to diagnosed: `blocks=18` in the log says a second complete run
was on record. The write-and-observe route was not taken (per
the brief); no probe writes exist anywhere in this change.

### Files changed

- `src/dls_mem.cpp` — census + cluster pick (only source file).
- `tools/host-suite/extract.py` — `DlsPickBlockIndex` added to
  the extraction list.
- `tools/host-suite/batteries.cpp.inc` — new battery
  "block pick (canonical cluster)", 12 checks: single-run shape
  == standing rule; convicted geometry (non-heap copy first,
  heap table second — heap wins every id); two complete heap
  runs (earliest wins — the stated limit); fragment shadowing;
  heap-beats-completeness with fall-through; within-cluster
  order preference; empty/absent.

### Gates

| Gate | Result |
|---|---|
| Base `9c55eb51` reproduced byte-for-byte pre-edit | PASS (SHA-256 `9c55eb51…`) |
| Fingerprint audit | 5/5 |
| Signature audit | PASS |
| Post-build checks | PASS |
| Clean == incremental | PASS — full `build.sh`, `build-inc.sh`, and a wiped-objects rebuild all produce `8317f2cf…`; the delivered source ZIP also rebuilds standalone to the identical NRO |
| Host suite | **250 passed, 0 failed** (238 baseline + 12 new block-pick checks) |
| Self-test census | Held — `selftest.cpp` untouched |

### Hardware rows (for StarkillerVv's boot)

- **fbi**: Stage 1 renders amber — rear group of four in strict
  alternation incl. lamp 11 lit amber and in sync, grille lamps
  dark as authored. Stage 2 renders as authored. Stage 3 stock
  (by design).
- **fbi2**: same rows as fbi (shared setting 12).
- **sheriff2** (setting 1) and **Stanier** (setting 13):
  unchanged-good, as controls.
- Log expectation: `DLS table:` — `blocks=18` if the competing
  run is resident this boot (census caught it; the pick then
  arbitrates), `blocks=9` with `early=0` and a longer `ms=` if
  it is not (single run, walked to the end — expected under the
  fix, not a failure). If an FIB car *still* shows stock with
  `blocks=18` on the line, the duplicate is heap-resident too
  and the stated tie-break limit is the live case — that log
  line is the evidence that separates the two.
