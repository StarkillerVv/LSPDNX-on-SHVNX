# DOORLOCK FIXES — DESK AUDIT (remedy-by-remedy source verification)

**Authorization:** StarkillerVv, 2026-10-30 — "The next authorized review is
DoorLock D-1/D-2/D-3/D-5/D-6, using the historical source snapshots to compare
the DoorLock candidate against its immediate predecessor." **D-4 is excluded**
(policy question; not audited, no recommendation made on it). The EMS half of
the source pass is out of scope.

**Subjects.** Candidate `e968aaca…` (source ZIP `lspdnx-src-e968aaca.zip`);
immediate predecessor `b599a078` (v0.9.2, `lspdnx-src-b599a078.zip`); findings
from `docs/DOORLOCK-EMS-SOURCE-PASS.md` Part 1; builder claims from
`docs/DOORLOCK-FIXES-REPORT.md` treated as hypotheses, verified against the
snapshot sources and the game tree at `~/workspace/gtav-source/GTAV Source/`.

**Taxonomy note.** This is a desk audit. Every verdict below is *design
coverage verified from source*; nothing here is executed proof and nothing is
hardware evidence. PASS = implemented as specified and sound on what source
can settle · FAIL = defective or not as specified · NOT TESTED = cannot be
settled from source.

## Snapshot verification (method step 1)

- Whole-tree diff of the two ZIPs: file lists identical; **exactly 4 files
  differ** — `src/doorlock.cpp`, `src/doorlock.h`, `src/selftest.cpp`,
  `src/selftest.h` — matching the candidate's claim. The door catalog
  (`door_models.h`), build files and every other source are byte-identical.
- `doorlock.cpp` / `doorlock.h` are byte-identical between the `e968aaca` ZIP
  and every later snapshot in the chain (`124924b6`, `4ce790ce`, `d4b65bd1`,
  `64a72872`, `4a62ea51`), and identical to the live tree copies. The audit
  therefore quotes the `e968aaca` ZIP sources (line numbers below are from
  that ZIP) and they are also the current tree's text.
- All shipped constants the remedies interact with are unchanged:
  `kDoorMaxTracked = 64`, `kDoorEnforcePerTick = 8`, `kDoorEnforceRange =
  80.0f`, `kDoorInteractRange = 1.5f`, `kDoorSameFloorZ = 1.6f`,
  `kDoorFanLength = 2.8f`, `kDoorRayLength = 12.0f` (both ZIPs).

---

## D-1 — Cell aliasing: cell-awareness (detection + log)

**Verdict: PASS** (two minor findings, §Findings F-1/F-2 — detection is sound
but not provably complete; the pair marking is a single link, not a set).

**(a) As specified.** `DoorCellOf` / `DoorSameCell` (cand doorlock.cpp:321–333)
replicate the quantization; `RecordDoor` scans the table after every write,
marks both records (`Entry::cellPeer`) and logs the pair once via
`LogDoorPairLine("cellalias ", …)` (cand :883). Detection writes no door
state: the only writes in `RecordDoor` are the record itself and the two
`cellPeer` bookkeeping fields (cand :829–888). Record state (`.locked`) is
written at exactly one site in the file (cand :852, inside `RecordDoor`), so
record-time detection covers every state change there is.

**(b) Soundness — the quantization replication is correct.**
Game `CDoorSystem::GenerateHash32` (game Door.cpp:5715 ff.):

```cpp
pos.y += WORLDLIMITS_REP_YMAX;   // 8192.0f
pos.x += WORLDLIMITS_REP_XMAX;   // 8192.0f
zPart = (((s32)(rage::Floorf(pos.z + 0.5f))) + 200) / 4;
yPart = ((s32)(rage::Floorf(pos.y + 0.5f)));
xPart = ((s32)(rage::Floorf(pos.x + 0.5f)));
hash = zPart << 24 | yPart << 12 | xPart;
```

(WorldLimits.h:24–27: both offsets are exactly `8192.0f`.) Because the
offsets are whole metres, `floor(x + 8192 + 0.5) = floor(x + 0.5) + 8192`:
the candidate's offset-free triple (cand :321–326 — x/y `DoorFloorInt(v +
0.5f)`, z `(DoorFloorInt(z + 0.5f) + 200) / 4`) induces exactly the game's
x/y cell and z bucket relations, and the code comment's claim to that effect
is accurate. `DoorFloorInt` (cand :303–306) is a true floor (a plain cast
would truncate toward zero and mis-cell negative coordinates); the z
division is over a non-negative numerator for any door height (z ≥ −199.5),
so C++ truncation matches the game's integer division. Triple-equal ⇒
packed-hash-equal, so **every logged alias is a true engine sharing — no
false positives**.

**(c) Residual honesty.** The stated residual (engine cell still holds one
record, last write wins; enforcement correction still needs the player
within 80 m) is exactly what the code leaves standing — detection changes
nothing at the engine layer, by design. Two unstated residuals, both
log-only in consequence: **F-1** (packed-hash field overflow means the
triple relation is finer than true hash equality — a detection-completeness
gap) and **F-2** (single-slot `cellPeer` marking can suppress one re-log in
narrow stale-link cases). See Findings.

## D-2 — The two-native apply is not redundancy: documentation remedy

**Verdict: PASS.**

**(a) As specified.** No mechanism change (the diff's D-2 content is the
section-header account at cand doorlock.cpp:~70–97 and the enforcement-pass
comment "(D-2: this pass is the persistence mechanism, not a backup for
one…)" above the round-robin). Behaviour is otherwise untouched by this
finding's remedy.

**(b) Every clause verified against the game source:**

- *"SET_STATE_OF_CLOSEST_DOOR_OF_TYPE writes NO door-system record"* —
  game commands_object.cpp:2504 passes `addToLockedMap=false` to
  `ChangeDoorStateForScript`. ✓
- *"SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE is the record-writing pattern
  (addToLockedMap=true)"* — commands_object.cpp:2616 passes `true`;
  Door.cpp:2807 `bAddToDoorSystem = !pDoor && addToLockedMap`. ✓
- *"…only if the result is not SUCCESS calls CDoorSystem::SetLocked"* —
  commands_object.cpp:2618–2622: `if (result != CHANGE_DOOR_STATE_SUCCESS)
  CDoorSystem::SetLocked(...)`. ✓ And the dummy exception the header
  states: Door.cpp:~2870 — a dummy hit sets only `AssignBaseFlag(IS_FIXED,
  lockState)` and returns `CHANGE_DOOR_STATE_SUCCESS`, so the fallback
  never runs for it. ✓
- *"`CDoorSystem::Update` iterates only ms_doorMap"* — Door.cpp:5506 ff.:
  the update loop is over `ms_doorMap` only. ✓ Locked-map entries are
  never re-applied per frame by the engine, so the comment's conclusion —
  the enforcement pass *is* v5's persistence mechanism for streamed doors,
  not redundancy — is the true division of labour.

**(c) Residual.** None claimed and none found; the account now in the code
matches the source pass §1.3 on every checkable clause.

## D-3 — Unstreamed applies write only the dummy flag: tracked, completed live

**Verdict: PASS** on everything source can settle; **one sub-item NOT
TESTED** (F-3, dummy-vs-live resolution — unresolvable from source,
consequence bounded to shipped behaviour).

**(a) As specified.** `Entry::liveApplied` (cand doorlock.cpp, Entry struct
comment + field): set `true` in `RecordDoor` (cand :855), whose only
callers are the live targeting paths (first acquisition, toggle primary,
fan partner — verified in `DoorLockTick`, cand :1247–1330). In the
enforcement pass (cand :1380–1410): a visit that resolves the door live
lands the completing apply when `!liveApplied` — `ApplyDoorClosest` plus
`ApplyDoorUnstreamed` **in the same visit, not gated by the 1 s cadence**,
then sets `liveApplied = true`, stamps `lastUnstreamed`, and logs
`liveapply ` (cand :1386–1394). A visit that cannot resolve the door live
sets `liveApplied = false` *before* applying (cand :1403), so the record
never claims a full apply for a dummy-path visit.

**(b) Soundness.** Lifecycle is consistent: the flag is set only by
`RecordDoor` (live applies just issued) or by the completing apply itself;
cleared only by an unresolved enforcement visit; the completing apply is
exactly the shipped `ApplyDoorBoth` pair, in the shipped order. Cadence
interactions are clean — the completing apply stamps `lastUnstreamed`, so
it neither double-fires nor starves the normal 1 s unstreamed cadence that
follows. A record beyond the 80 m enforcement range is never visited, so
its flag is never cleared — but no applies happen there either, so no
false claim can arise. **Can a record claim `liveApplied` without a real
live apply?** Only through the F-3 ambiguity below; within the code's own
resolution model, no.

**F-3 (NOT TESTED from source).** Both the D-3 clearing and the D-6
resolution treat `GET_CLOSEST_OBJECT_OF_TYPE` + rounded-coords match as
"the door is live". Whether that native can return the *placement dummy*
for an unstreamed door cannot be settled from the sources available (the
sphere tick ships the identical pattern, so the question predates this
candidate). If it can, a never-streamed door would read as "live", the
completing apply would never be triggered by that route, and behaviour
degrades to exactly shipped v5 (dummy-flag applies) — no worse than the
pre-fix state, and the D-3 record claim would be wrong in that case only.
Settling it needs a hardware observation (the fix report's own D-3 row:
lock, unstream, return — a `liveapply` line on return is the positive
signal) or a dummy-object census of the native's result set.

**Minor (F-4).** A slid-open slider within range fails the coords match,
so its visit takes the not-live branch and clears `liveApplied`; when it
closes, the completing apply fires and logs `liveapply` although the door
was displaced, never unstreamed. The extra apply is harmless (it is the
record's own state); the log line overstates the cause in that one case.

**(c) Residual honesty.** The stated residual (no native path can write a
ratio/unsprung/auto-rate or a locked-map record for a never-streamed door)
is the engine's construction (dummy short-circuit, verified above) and the
code does not pretend otherwise. No unstated residual beyond F-3/F-4.

## The fan (§1.4) — acceptance test + width-scaled probe (D-5 prevention half)

**Verdict: PASS** (one minor theoretical note, F-5).

**(a) As specified.** `DoorFanJudge` (cand :718–734) runs on both sides
after the probes; a verdict-1 hit is re-measured from the targeted leaf's
bbox centre to the hit leaf's bbox centre (`DoorLeafCentre`, the shipped
helper) and demoted to verdict 4 ("rejected", logged with model + coords)
unless the pure predicate `DoorFanAccept` (cand :348–359) passes. Probe
length is `clamp(wP + 2.2, 2.8, 5.2)` (cand :768–771), floored at the
shipped 2.8 m. Winner selection is unchanged and considers only verdict-1
sides (cand DoorFanRun tail).

**(b) Soundness — numbers re-derived from the code.**
`DoorFanAccept(alongAbs, perpAbs, dzAbs, cosAbs, sumW)`: rejects
`sumW ≤ 0`; band `along/sumW ∈ [0.40, 1.25]` (bounds inclusive — `< 0.40`
and `> 1.25` reject); `perp ≤ 0.45`; `dz ≤ 0.35`; `cosAbs ≥ 0.85` (bound
inclusive). The width is the engine's own: `DoorModelWidthEng` (cand :580)
returns `max(-bboxMin.x, bboxMax.x)`, matching the game's pairing
derivation (`doorWidth = Max(bndBoxNegMinXV, bndBoxMaxXV)`, Door.cpp:1870)
and its script-search-radius definition (Door.cpp:2998 ff.). The band's
two authoring styles check out arithmetically: centre-authored leaves
(physical width W, engine width W/2 each, centres W apart) score ratio
1.0; hinge-authored leaves (engine width W each, centres W apart) score
0.5 — both mid-band. The heading test uses `DoorCos` of the heading
difference (cand :729–733); `DoorSin`/`DoorCos` range-reduce (cand
DoorSin body), so heading wrap at 0°/360° is handled, and the fabs makes
anti-parallel headings pass, as specified. Degenerate case is safe: with
the dims native unregistered, widths are 0, `sumW ≤ 0` rejects every hit,
and the fan simply never pairs (the fan doesn't run at all without dims —
`DoorFanRun` early-outs — so this is belt-and-braces). A hit whose centre
cannot be resolved is rejected, never assumed (cand :722).

**F-5 (minor, theoretical).** The probe cap (5.2 m) interacts with the
band top: two leaves of engine width ≈3 m each could only pair at centre
distances up to 1.25 × 6 = 7.5 m, beyond the ray's 5.2 m reach — the top
of their band is unreachable. No catalog door approaches that width (the
band/probe were sized on real door geometry), so this is a statement
about the formulas, not a live case; it is unstated in the fixes report.

**(c) Residual honesty.** The report's stated trade-offs are the code's:
a fully slid-open partner's centre is displaced along its plane, pushing
the ratio past 1.25 → rejected where v5 paired it (the self-test's 1.15
slid case passes, so part-open still pairs); three-leaf sets still pair
at most two per press (first hit per side, unchanged); a lone parallel
door inside ~1.25 × combined widths along the plane can still pair —
the report says exactly this. The engine's same-door-type test is not
replicated and the report says so.

## D-5 — Split pairs: prevention + detection (re-sync stopped, as ordered)

**Verdict: PASS.**

**(a) As specified.** Prevention = the fan above. Detection =
`DoorRecordsAreSplit` (cand :370–380: both used, states disagree,
horizontal distance² in [0.3², 3.2²], |dz| ≤ 0.35) run by `DoorSplitScan`
(cand :898–916) from the enforcement round-robin for every record in
rotation, **before** the 80 m range gate (cand DoorLockTick: scan, then
range check) — so detection covers records in and out of enforcement
range, as claimed. Logging is once per episode, keyed by
`splitPeer`/`splitPeerLocked`; the episode closes (key back to −1) when
no pair-like disagreement is found, so a later split of the same pair
logs again. **Detection never writes a state** — `DoorSplitScan` writes
only the two episode-key fields and the log line; verified by reading the
function end to end.

**(b) Soundness.** Episode semantics hold under the sequences checked:
state agreement closes the episode; a peer flip that creates a new
disagreement with a *different* first-found peer logs under the new key;
a third record surfacing after the first peer heals is picked up on the
next rotation. Two narrow log-miss edges (F-6, minor): the key is a slot
index, so if the peer's slot is evicted and reused by a different
pair-like record holding the same state, the new split is the "same"
episode to the key and goes unlogged; and the key stores the peer's
state but not this record's, so a flip of *this* record that re-creates
the same keyed disagreement does not re-log. Both are evidence-quality
nits in a 6-line log ring, not behaviour defects. The scan's
first-match return also means a record split against two peers reports
one at a time — acceptable, and the second surfaces once the first heals.

**(c) Residual honesty.** As stated: a split the strengthened fan still
misses persists until a press, now named in the log instead of maintained
invisibly. Confirmed accurate — enforcement continues to enforce each
record's own state (that is shipped behaviour, deliberately unchanged).
One framing datum for the re-sync ruling (below): the split band's top
(3.2 m) sits just above the tree's own spacing evidence ("nearest
separate door 3.0 m", sphere-tick comment), so the detector *by
construction* also fires on genuinely independent neighbouring doors —
the report's own caveat, confirmed in code.

## D-6 — Identity resolution: apply at the verified live position

**Verdict: PASS** (one documentation imprecision in the fixes report,
F-7).

**(a) As specified.** Enforcement (cand DoorLockTick :1360–1410) resolves
the record's live object first — `GET_CLOSEST_OBJECT_OF_TYPE` at the key
coords, radius 1.0, the sphere tick's own pattern (verified identical in
`DoorSphereTick`, cand :1140 ff.) — requires the object's rounded live
coords to equal the record key, and on success aims both applies at the
object's **live** coords; on failure it runs the exact shipped key-coords
apply. The toggle/acquisition/partner paths use `DoorLiveApplyPos` (cand
:597–614): same guards (entity exists, model matches, rounded live coords
match the key), live coords on success, key coords otherwise. Record keys
themselves are never rewritten — identity stays the targeting key, as
claimed.

**(b) Soundness — can enforcement now apply to a WRONG door the old code
wouldn't have touched?** The aim moves by at most the rounding slack
(< 0.05 m per axis from the key) whenever the guards pass, because the
live coords must round to the very key the shipped code applied at. The
native then rounds its search position to whole metres and picks the
closest exact-model door at its current transform: centred on the
verified leaf instead of a possibly stale key, the intended leaf wins
strictly more often; there is no aim the new code produces that the old
code's key-aim could beat. A neighbour can only be selected if it is a
same-model door inside the native's search radius of the *intended
leaf's own position* — which is the stated residual. One honest bound:
"verified" means the resolved object's rounded coords equal the key —
two distinct doors cannot share a 0.1-rounded position in practice, so
the resolution is as strict as the record system itself.

**(c) Residual honesty.** The code's residual is as stated: no readback
native exists, so a mismatch surviving both resolutions is undetectable
from v5; the window is the native's search radius around the live leaf,
not zero. **F-7 (minor, documentation):** the fixes report phrases that
radius as "~1 m". The game's `GetScriptSearchRadius` (Door.cpp:2998
ff.) is 1.0 m *base*, inflated by the door's width for sliding-horizontal
doors, by height for sliding-vertical, and by half-width + height for
garage doors — so for sliders and garages the residual window is larger
than "~1 m" (the same inflation is also what lets the natives find a
slid-open leaf from its key at all). The code is unaffected; the report's
number understates the slider/garage case.

---

## Findings list (all minor; no FAILs)

| # | Finding | Consequence |
|---|---------|-------------|
| F-1 | D-1 detection completeness: `GenerateHash32` packs z<<24 \| y<<12 \| x into fields the parts routinely overflow (xPart/yPart exceed 12 bits across most of the map; offsets are 8192). Distinct triples can therefore share one packed hash (e.g. compensating ~4096 m separations), and `DoorSameCell`'s triple comparison — finer than hash equality — will not flag those sharings. No false positives are possible. Unstated in the fixes report. | Log-only: an exotic cross-map aliasing would go unnamed. Both doors must be tracked records with precisely compensating cells; no behavioural effect (detection never writes state). |
| F-2 | D-1 `cellPeer` is a single slot index per record, not a set: in a 3+-door cell the marking is pairwise and order-dependent, and a stale peer index can suppress exactly one re-log when the first peer found equals the stale slot but is a different door. | Log-only evidence quality. |
| F-3 | D-3/D-6 "live" resolution cannot be proven from source to exclude the placement dummy (`GET_CLOSEST_OBJECT_OF_TYPE` semantics for unstreamed doors). If the dummy can be returned, the completing apply may never trigger for that door and the D-3 claim fails in that case — degrading to shipped v5 behaviour, never below it. | NOT TESTED from source; settles only by the hardware row the fixes report already stages. |
| F-4 | `liveapply` can also fire for a displaced-then-closed slider that was never unstreamed (the not-live branch clears `liveApplied` on any coords mismatch). | One log line overstates its cause; the apply itself is correct. |
| F-5 | Fan probe cap (5.2 m) vs acceptance-band top: for hypothetical ~3 m-engine-width leaves, centre distances in the upper band are beyond the ray. | Theoretical only; no catalog geometry reaches it. |
| F-6 | D-5 episode key (peer slot + peer state) can miss re-logging on slot reuse with same state, and doesn't key this record's own state flip. | Log-only evidence quality. |
| F-7 | Fixes report's D-6 residual says "the native's ~1 m script radius"; the game's radius is 1.0 m base + width/height inflations for sliding and garage doors. | Documentation precision only; code unaffected. |

**Regression surface.** Everything the diff changes is traceable to a
D-remedy: the fan judge + verdict 4 + probe-length scaling (fan remedy),
`DoorLiveApplyPos` aims on the three press paths and the enforcement
resolution (D-6), `liveApplied` bookkeeping + completing apply (D-3),
`cellPeer` marking + `cellalias` line (D-1), split scan + `split` line
(D-5), header/enforcement comments (D-2), and the self-test wiring. The
press flow shape (target → fan → apply both leaves the same tick),
markers/sphere tick, catalog, 1.5 m range, 80 m / 8-per-tick enforcement
cadence, and menu/vehicle early-outs are byte- or value-identical to the
predecessor. The enforcement loop performs one extra
`GET_CLOSEST_OBJECT_OF_TYPE` call per in-range record visit (the D-6
resolution itself); apply counts and cadence are unchanged. **Nothing
outside the remedies moved.**

## Self-test claims (census 172 → 175)

The three new Check2 lines are wired exactly as claimed (selftest.cpp
diff: three `Check2(...)` calls + report fields + the `PHASE1 doorlock
fixes cell=… fan=… split=…` line; selftest.h diff: three report fields;
predecessor Check2 count 153 → 156 by the diff's own arithmetic).

Do the checks exercise decision boundaries, or only happy paths?

- **DoorLockCellSelfTest** (cand :383–399) — boundary-weighted: same-cell
  accept; z across a bucket boundary (reject); x across the 1 m cell
  boundary at the .5 rounding edge, 100.4 vs 100.6 (reject); negative
  flooring, −0.4 vs −0.6 (reject) and −0.4 vs +0.4 (accept). It does not
  probe the exact z bucket edge (z ≈ 11.5) or a y boundary (same code
  path as x). Verdict: genuine boundary coverage, one axis short of
  exhaustive.
- **DoorFanAcceptSelfTest** (cand :401–418) — region coverage: both
  authoring styles accepted (ratio 1.0 and 0.5), slid partner at 1.15
  accepted; rejections exercised once per dimension — ratio 1.4,
  cos = 0 (perpendicular), perp 0.6, dz 0.5. It does **not** probe the
  exact band edges (0.40 / 1.25 / 0.45 / 0.35 / 0.85) nor the
  `sumW ≤ 0` guard. Verdict: every rejection dimension is exercised, at
  interior values; exact-edge behaviour is code-readable but untested
  by the check.
- **DoorSplitDetectSelfTest** (cand :420–440) — good predicate coverage:
  pair-like disagreement (accept), agreeing states, too far (5.0 m),
  wrong floor (dz 1.0), below min distance (same spot, 0 m), unused
  record. Band edges (0.3 / 3.2 / dz 0.35 exact) untested, and the
  *scan/episode* logic (`DoorSplitScan`'s once-per-episode keying) is
  not under test at all — only the pure predicate is. Verdict: the
  predicate is honestly tested; the episode machinery is design-covered
  only (see F-6).

Overall: the checks are real decision tests of the three pure seams, not
happy-path stubs; their gaps are exact-edge values and the non-pure
episode/scan layer, which no boot self-test of this shape could reach
without fixtures.

## The two open rulings — framed, not decided

### Ruling 1: D-5 automated re-sync — (i) last-press-wins / (ii) locked-wins / (iii) detection-only (current)

**What the code does today (iii):** detection + logging only; a split is
healed solely by a later press on either leaf, whose fan re-syncs both
records in the same tick (shipped press rule, preserved verbatim).

**What each option changes mechanically.**
(i) *Last-press-wins:* add a press timestamp to `Entry`, stamped in
`RecordDoor` — the single state-write site (cand :852), so coverage is
total by construction — and let `DoorSplitScan` (or a sibling pass)
overwrite the older record's state with the newer one's and apply it. The
scan already runs over every record in rotation; the change is local to
doorlock.cpp.
(ii) *Locked-wins:* in `DoorSplitScan`, on detecting a split, set the
unlocked record's `locked = true` and let the existing enforcement pass
apply it on its next visit (or apply immediately). Also local to
doorlock.cpp; no new fields.
(iii) *Detection-only:* no change.

**Evidence from this audit bearing on the choice.** The decisive fact is
geometric, and it cuts against both auto-heals equally: record geometry
cannot distinguish a true pair from two independent doors — the split
band [0.3, 3.2 m] × |dz| ≤ 0.35 contains the tree's own nearest-
separate-door spacing (3.0 m), so any auto-heal *will*, in some
configurations, overwrite a door the player set deliberately as a single.
The fixes report's stated reason for stopping stands confirmed in code.
Against that: splits are now *named* (model, coords, both states, once
per episode), so the frequency question is answerable from stations.txt
evidence after hardware time — if `split` lines turn out to be rare and
always true pairs, the cost side of (i)/(ii) shrinks; if they fire on
independent neighbours, (iii) is the only safe reading. Detection data
is sufficient to implement either heal safely *mechanically* (single
write site, full rotation coverage); what it cannot supply is the
pair-vs-neighbour discrimination, which is the actual risk. No option is
flagged as clearly unsafe by code evidence — the trade is the one the
fixes report already named.

### Ruling 2: D-1 state-merging — treat same-cell records as one v5 state

**What the code does today:** records stay independent; `cellPeer`
marking + the `cellalias` log are awareness only; each record is applied
and enforced on its own state, and the engine's single per-cell record
takes the last write (which, under continued enforcement, oscillates
with whichever record was applied most recently — the pass's "last write
wins" at stream-in, mitigated in range by enforcement re-applying each
record's own state through the same shared cell).

**What merging would change mechanically.** At `RecordDoor` (where
`DoorSameCell` is already computed for every write) and/or in the
enforcement pass: when a record is written, propagate its state to all
same-cell records; enforcement then applies one state per cell. Local to
doorlock.cpp; the detection seam is already in place.

**Evidence bearing on the choice.** Same-cell pairs require x and y in
one 1 m cell (or the F-1 packed-hash aliasing, which merging on the
triple relation would *not* capture) and z in one 4 m bucket. Given the
catalog spacing evidence (separate doors ≥ ~3.0 m apart horizontally),
horizontal same-cell pairs are essentially confined to (a) true
sub-metre pairs and (b) **stacked floors** — two doors at the same x/y
on levels inside one 4 m z bucket (cell blocks, parking structures).
Merging couples exactly case (b): locking the ground-floor record would
lock the record of the floor above, and the player's presses on either
would thereafter mean the merged state — the fixes report's "changes
what the player's presses mean for two distinct doors", made concrete.
The `cellalias` log now names every such pair when it forms, so, as
with Ruling 1, hardware evidence can show how often the situation
actually arises before the semantic change is priced.

---

## Verdict summary

| Finding | Verdict |
|---------|---------|
| D-1 cell-awareness | **PASS** (minors F-1, F-2) |
| D-2 documentation remedy | **PASS** |
| D-3 liveApplied tracking + completing apply | **PASS** (sub-item F-3 NOT TESTED from source; minor F-4) |
| Fan §1.4 acceptance + scaled probe | **PASS** (minor F-5) |
| D-5 split detection (re-sync stopped, as ordered) | **PASS** (minor F-6) |
| D-6 live-position applies | **PASS** (minor F-7, in the report's wording) |
| Regression surface | Nothing outside the remedies moved |
| Self-test claims | Three real seam checks, wired as claimed; exact-edge and episode-layer gaps noted |

Desk-level only: all PASSes are design coverage verified against the
snapshot sources and the game tree. Hardware behaviour (including the
F-3 question) remains NOT TESTED, per the fixes report's own staged
rows.
