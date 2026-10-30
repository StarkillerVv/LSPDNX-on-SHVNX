# DOORLOCK FIXES — REPORT

**Build:** DoorLock v5 remedies for the DoorLock+EMS source pass's by-construction
findings (docs/DOORLOCK-EMS-SOURCE-PASS.md, Part 1). Ordered by StarkillerVv,
2026-10-30. Own candidate, stacked on the v0.9.2 badge build. The EMS half of
the pass is out of scope — no EMS code is touched. D-4 is StarkillerVv's policy
(default-unlock overrides authored `startsLocked`), **not** a defect — that
behaviour is untouched, exactly as shipped.

- **Baseline:** `b599a078416435b142e9d2d86ec9a02a2d3f9cbd931c274e87bbc83a6352fa2b`
  (966,656 B, v0.9.2 badge build), verified before editing — a no-op incremental
  run reproduced it (0 units, audits PASS).
- **Candidate:** `e968aaca8ea30937101df131bf17c213b0f24d00fba87cdc9ddf4fa17e312d7c`,
  **974,848 B** (+8,192 over baseline — two page-alignment pages of new code),
  ModuleId `514bd39105f828e10cd7aa8ec853d9489e28c43e`.
- **Files changed (48-file `src/` manifest, before/after): exactly 4** —
  `src/doorlock.cpp`, `src/doorlock.h` (three self-test declarations),
  `src/selftest.cpp` + `src/selftest.h` (the counted-check wiring; justified:
  counted checks live there, as in every prior campaign). The door catalog
  (`door_models.h`), the marker behaviour, the 1.5 m interaction range and the
  press-time interaction shape (target → fan → apply both leaves the same tick)
  are byte-identical / unchanged. No pullover/STP file is touched.
- **Gates:** incremental build PASS (8 units recompiled: doorlock.cpp,
  selftest.cpp + the doorlock.h/selftest.h header fan-out into core, duty,
  pullover, callouts, backup_pursuit, traffic_manager); clean `./build.sh`
  **byte-identical** to the incremental NRO (`cmp` clean); fingerprint audits
  5/5, signature audit PASS, post-checks PASS on both runs.
- **Census: 175** (Check 9 / Check1 10 / Check2 **156**) — three new counted
  checks, each a pure seam, named per finding below (D-1 cell, fan acceptance,
  D-5 split). Boot headline passed=8 stands (the core stage checks are
  untouched). New self-test line: `PHASE1 doorlock fixes cell=OK fan=OK split=OK`.
- **TASK_ARREST_PED census 0** (source and binary). Tests NRO restored and
  verified `82d2bda5…`. Frozen `9a992f69`, the weekend sheet, FEATURES.md
  (71984a4b pin) and all delivered artifacts verified untouched.

**Shipped invariants the pass found clean, all preserved:** no
registration-family natives (no `ms_doorMap` interaction — the native set is
unchanged; the D-6 resolution reuses `GET_CLOSEST_OBJECT_OF_TYPE`, already
probed for the fallback sweep and the sphere tick); smooth-lock ratio 0.0
usage; the per-leaf native apply path; no stored pair state — pairing is
still re-derived at every press. The new record fields are bookkeeping for
the remedies: `cellPeer`/`splitPeer` are log-episode markers that never
influence an apply; `liveApplied` gates only the D-3 completing apply's
timing, which is that remedy itself.

---

## D-1 — Locked-map cell aliasing: cell-awareness (detection + log)

**Remedy as implemented.** v5 now computes the engine's locked-map cell for
every record, replicating `CDoorSystem::GenerateHash32`'s quantization
(verified against the game function body, Door.cpp:5715): x/y floor to 1 m
cells, z floors into 4 m buckets as `(floor(z + 0.5) + 200) / 4` — the pure
seam `DoorCellOf` / `DoorSameCell`. After every `RecordDoor` write, the table
is scanned: if another record falls in the same cell (the engine key carries
no model, so the two records share ONE engine record, last write wins), both
records are marked (`Entry::cellPeer`) and the pair is logged **once** in
stations.txt:

`cellalias 0x<modelA> @(x,y,z) <state> <-> 0x<modelB> @(x,y,z) <state>`

**Preserved.** Record keys (model + 0.1-rounded coords), both apply patterns,
enforcement, the toggle flow. Detection writes no door state.

**Residual limit, plainly.** The engine cell still holds exactly one record
and the last write still wins at the engine layer; two same-cell doors can
still adopt each other's recorded state at stream-in (the `LinkDoorObject`
adoption path has no model check), and v5's enforcement correcting it still
needs the player within 80 m. What changed: v5's records no longer *silently*
claim independence — the aliasing is detected and named in the log. The
stronger remedy — treating same-cell doors as one v5 state — is a design
decision the pass does not make; it was **not** improvised (see Stopped
items). Counted check: `DoorLockCellSelfTest` (bucket/cell boundaries,
negative-coordinate flooring).

**Hardware row (staging needed).** Track two different catalog doors that
stand within a metre of each other — or stacked within one 4 m z bucket at
the same x/y (two floors of a cell block) — and check stations.txt for the
`cellalias` line naming both. If no natural same-cell pair can be found in
the world, this row is NOT FORCED — the seam itself is boot-verified by the
cell self-test.

## D-2 — The two-native apply is not redundancy: documentation remedy

**Remedy as implemented.** No mechanism change — the pass found the shipped
supervision **sound** ("as shipped this is sound… it is a property of v5's
supervision, not of the natives"). The defect was the account the code gave
of itself, which invited a future change to remove the "redundant-looking"
half. The door section header and the enforcement comment now state the true
division of labour, with the pass's citations: `SET_STATE_OF_CLOSEST_DOOR_
OF_TYPE` writes **no** door-system record (immediate `ScriptDoorControl`
only); `SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE` is the record-writing
pattern, with the dummy-path exception D-3 covers; `CDoorSystem::Update`
never re-applies locked-map entries per frame (it iterates only the
registration map v5 never touches) — **the enforcement pass is v5's
persistence mechanism for streamed doors, not a backup for one.**

**Preserved.** Everything behavioural.

**Residual.** None new; the fact now stands in the code where a future edit
will meet it. **Desk-only — no hardware row.**

## D-3 — Unstreamed applies write only the dummy flag: tracked, completed live

**Remedy as implemented.** A record now knows whether its state has ever
been fully applied to the **live** door: `Entry::liveApplied`. It is set at
`RecordDoor` (whose only callers are the live targeting paths — acquisition,
toggle, fan partner). An enforcement visit that cannot resolve the door live
marks it false — applies in that state land on the placement dummy's
`IS_FIXED` flag at best, and the record now says so. The first visit that
resolves the door live again lands the **completing apply**: both patterns at
once, the unstreamed pattern *not* held to the usual 1 s cadence, so a real
locked-map record exists from that visit on. The completion logs one line:
`liveapply 0x<model> @(x,y,z) <state>`.

**Preserved.** The unstreamed enforcement cadence otherwise; the dummy-flag
behaviour itself (a locked door still shows its state on stream-in via
`IS_FIXED`, as shipped); first-acquisition and toggle applies.

**Residual limit, plainly.** v5 still cannot write a target ratio, unsprung
flag, auto rate, or a locked-map record for a door that never streams in —
the native path does not exist (the dummy short-circuits it by construction).
What changed is that the record no longer claims a full apply happened, and
completion is prompt and logged instead of incidental to the round-robin.

**Hardware row (staging needed).** Lock a door, leave until it unstreams
(walk well past streaming range), return: on your return, stations.txt gains
a `liveapply` line for that door and the door holds its state. Stream
distance is the game's, so the row is staged by walking, not forced.

## The fan (§1.4 risk cases) — acceptance test + width-scaled probe

Shared by D-5's prevention half. Shipped v5 accepted **any** catalog hit on
either probe as the partner. Now, before a hit may pair, it must pass an
acceptance test shaped on the game's own pairing test (expected position
derived from the leaf's width + orientation), implemented as `DoorFanJudge`
over the pure predicate `DoorFanAccept`:

- the hit leaf's bounding-box centre is resolved (`DoorLeafCentre`, the
  shipped helper) and measured against the targeted leaf's centre: the
  along-plane distance must sit in **[0.40, 1.25] × (wP + wQ)**, where
  w = the engine's own doorWidth, `max(-bboxMin.x, bboxMax.x)`. The band
  covers both authoring styles — centre-authored leaves (ratio 1.0) and
  hinge-authored leaves (ratio 0.5) — and rejects §1.4's lone door down
  the wall (two 1 m leaves at the old 2.8 m reach score ~1.4);
- perpendicular offset of the centre from the fan line ≤ 0.45 m;
- centre height difference ≤ 0.35 m;
- heading parallel or anti-parallel: |cos Δheading| ≥ 0.85 — this is what
  rejects the perpendicular side door of an adjacent cell;
- the probe length itself now scales with the targeted leaf's engine
  width, `max(2.8, wP + 2.2)` capped at 5.2 m (the asymmetric-pair case:
  the fixed 2.8 m did not scale at all).

A hit that fails is **verdict 4 — "rejected"** — in the toggle log, with its
model and coords (`L rejected 0x... @(...)`); the toggle proceeds as a
single, exactly the shipped no-partner fallback. A hit whose centre cannot
be resolved is rejected too: acceptance is verified, never assumed.

**Case coverage.** Unrelated neighbour: rejected by the distance band and,
when perpendicular, the heading test. Asymmetric pairs: width-scaled probe +
the two-authoring-style band, from either side. Sliding pairs: the same
test on live centres — a partner slid part-open shifts the ratio (the
self-test's 1.15 case passes); a partner slid fully open can now be
**rejected where shipped v5 paired it** (logged, single toggle) — a stated
trade-off of testing geometry at all. Three-or-more-leaf sets: unchanged —
at most two leaves pair per press (the probe stops at the first hit per
side); the leftover leaf's disagreement is what D-5 detection now names.

**Residual.** A lone door standing within ~1.25 × the combined engine
widths along the plane, parallel and level, can still pair — down from
"anything within 2.8 m", not zero. The engine's same-door-type test is not
checkable from v5's native set and is not replicated. Counted check:
`DoorFanAcceptSelfTest` (both authoring styles, slid partner, far
neighbour, perpendicular neighbour, off-line centre, wrong floor).

## D-5 — Split pairs: prevention + detection; automated re-sync STOPPED

**Remedy as implemented (two parts).**
(a) *Prevention* — the fan above: fewer misses, fewer splits formed.
(b) *Detection* — the pure predicate `DoorRecordsAreSplit` (two used records,
opposite states, horizontal distance 0.3–3.2 m, |dz| ≤ 0.35) runs over the
record table from the enforcement round-robin (`DoorSplitScan`, every record
in rotation, in or out of enforcement range). A detected split logs **once
per episode** in stations.txt — `split 0x<modelA> @(…) <state> <-> 0x<modelB>
@(…) <state>` — keyed by `Entry::splitPeer`/`splitPeerLocked`; the episode
closes when the records agree again, so a later split of the same pair logs
again. Detection never writes a state.

**Stopped sub-item — automated re-sync.** The pass establishes that nothing
re-syncs a split and that only a later press heals one; it does **not** say
which leaf's state a supervisor heal should impose, and record-level
geometry cannot tell a true pair from two independent doors standing
pair-like (adjacent cell doors are the standing example). Auto-healing on
that geometry could silently change a door the player set deliberately, so
the heal was **not improvised**. Options for StarkillerVv's ruling:
(i) *last-press-wins* auto-heal (add a press timestamp per record; matches
the shipped press rule "the targeted leaf's new state re-syncs both");
(ii) *locked-wins* (a split resolves to locked — security-favoured, but can
re-lock a door the player unlocked as a single when the fan missed);
(iii) *detection-only* (this build's state; healing stays by press, as
shipped).

**Preserved.** Splits heal exactly as shipped — a press on either leaf,
whose fan then re-syncs both in the same tick.

**Residual.** A split the strengthened fan still misses persists until a
press, as shipped — but it now names itself in stations.txt instead of
being maintained invisibly by enforcement. Counted check:
`DoorSplitDetectSelfTest` (pair-like disagreement, agreeing states, too
far, wrong floor, same spot, unused record).

**Hardware rows.** (1) A pair where the fan used to miss (asymmetric pair
from the narrow side; three-leaf frontage): press it — the pair toggles
together, or the toggle line in stations.txt shows `rejected`/`miss`
naming what the fan saw. (2) If a split does form, stations.txt gains the
`split` line naming both records and their states; pressing either leaf
heals it, as before.

## D-6 — Identity resolution divergence: apply at the verified live position

**Remedy as implemented.** Enforcement no longer applies blind at the
record key. Each visit first resolves the record's live object —
`GET_CLOSEST_OBJECT_OF_TYPE` at the key coords, radius 1.0 (the sphere
tick's proven pattern) — and requires the object's rounded live coords to
match the record key. On a verified resolution the apply is aimed at the
object's **live coords**, so the natives' own closest-match (whole-metre
search position, exact model, closest at current transform) is centred on
the intended leaf: in a dense same-model run the intended leaf is now at
distance ~0 from the search centre instead of competing from a possibly
stale key. The toggle path does the same through `DoorLiveApplyPos` for
the targeted leaf, the first-acquisition apply, and the fan partner — live
coords under the fan's own identity guards (entity exists, model matches,
rounded live coords match the key), falling back to the key coords
otherwise.

**Preserved.** Record keys (identity is the targeting key, exactly as
shipped — only the apply's aim moved); unresolved records (unstreamed, or
displaced past their key — a slid-open slider) keep the exact shipped
key-coords apply; enforcement cadence and ranges; the sphere/marker path
(untouched, and the source of the resolution pattern).

**Residual limit, plainly.** There is still no readback: no native in v5's
set reports which door a state command landed on, so a mismatch surviving
*both* resolutions — two same-model doors inside the native's ~1 m script
radius of the live position itself — is undetectable from v5. The window
shrunk from "the native's radius around a possibly stale key" to "the
native's radius around the intended leaf's current position"; it is not
zero, and no v5-level mechanism can make it zero.

**Hardware row.** In a dense same-model run (a cell block), lock and unlock
several adjacent same-model doors one at a time: each press should move
the door in front of you, and the white sphere should sit on the door you
locked — never its neighbour. The resolution mechanism itself is the
sphere's own, already hardware-proven in v5; this row settles that the
apply now follows it.

## D-4 — Policy, untouched

Default-unlock on first acquisition still overrides placement-authored
`startsLocked`, as StarkillerVv's declared rule requires. v5 still has no
representation for "the game had this locked before I arrived" — recorded
in the pass as a policy-vs-data divergence, and left exactly there.

---

## Stopped items (rulings requested, behaviour left as shipped)

1. **D-5 automated re-sync** — options (i) last-press-wins, (ii)
   locked-wins, (iii) detection-only (implemented). See D-5 above.
2. **D-1 state-merging** — the stronger remedy for cell aliasing would
   treat two same-cell records as one v5 state (locking one locks the
   other's record). The pass does not make that call, and it changes what
   the player's presses mean for two distinct doors; detection + logging
   shipped instead. Ruling requested if he wants merging.

## Deliverables

- NRO: `~/workspace/lspdnx-e968aaca.nro` (hash above, verified on disk).
- Source ZIP: `~/workspace/lspdnx-src-e968aaca.zip` (src/ + tools/ +
  build scripts, integrity-tested; all 4 changed files verified
  byte-identical inside).
- This report: `docs/DOORLOCK-FIXES-REPORT.md` + hash-identical root copy.
