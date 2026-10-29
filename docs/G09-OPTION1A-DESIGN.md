# G-09 Option 1a — Implementation Design (2026-10-28)

**DESIGN ONLY — zero source edits, zero builds.** Source edits
remain on HOLD until StarkillerVv reviews the completed audit
(`docs/G09-CITATION-AUDIT.md` §§1–7) and this design. Method:
every claim re-verified in the CURRENT tree (candidate
`37a4d348`) with file:line evidence; the 48-file `src/` manifest
was hashed before and after this design work and is
byte-identical. FEATURES.md NOT touched.

**Policy baseline (his rulings, 2026-10-28):** Option 1a —
truthful confirmation, counter follows successful durable
filings; no all-or-nothing transactions. Each successfully filed
offence counts individually (3/3 → +3, 2/3 → +2, 1/3 → +1,
0 → +0 with an explicit no-filing report). I2 failure keeps the
scene active. I3 failure reports the filing failure and never
claims the owner was ticketed. I4 failure is a stations.txt log
line only. OUT: custody booking gating, capacity changes, the
records :72/:114 rider, allocation/eviction/seed/format changes.

**The design's central safety property: the records layer is
not modified at all.** `RecFileCitation`, `RecFileCharge`,
`RecCaseAdd`, `RecEnsure`, `RecSyncLiveCitations`,
`RecCitationCount`, `RecOverlayPersona` — zero changes. Every
change is caller-side at the four ignoring sites, plus one
design comment (§17) whose documented unit the ruling retires.
The callees already return the truth and already maintain the
counter correctly on success; G-09's defect was never in them.

---

## 1. Counter-read census — every reader and writer of the counter

`PersonaRec.citations` (live field, core_types.h:11–24; no unit
comment on the field itself). Exhaustive by grep over all
`.citations` / `->citations` in `src/*.cpp` + `src/*.h`:

| # | Site | Role | Unit assumed today | Verdict under the per-filing unit |
|---|------|------|--------------------|-----------------------------------|
| W1 | ped_menus.cpp:1837 `p->citations += 1` (+ `g_core.dirty = true` :1838) | Writer — the pre-increment | **Per-ticket** | **REMOVED** — the fix's core logic change (§2.iii) |
| W2 | records_computelink.cpp:206 `RecSyncLiveCitations` — `live->citations = RecCitationCount(seed)`, sets `g_core.dirty` | Writer — callee-side sync on every successful citation filing (:294) | Per-case | **No change.** Becomes the counter's sole internal writer on the filing path — it IS the 1a mechanism |
| W3 | records_computelink.cpp:231 `RecOverlayPersona` — `p.citations = RecCitationCount(p.seed)` | Writer — generation overlay | Per-case | No change |
| W4 | core.cpp:686 PF_CITATIONS setter — `if (v < 0) return; p->citations = v;` (+ dirty) | Writer — external API override (Phase-2 hardened: reject-before-assign) | Unit-neutral (arbitrary ≥ 0) | No change. An external set can desync live-vs-durable until the next W2/W3 — pre-existing API semantics, not a G-09 path; documented here so the invariant claim in §5 is scoped honestly |
| R1 | pullover.cpp:2355–2358 — stop window readout, label "Citations", `value.Num(p->citations)` | Reader | Unit-neutral label | No change — becomes truthful in all cases once W1 is gone |
| R2 | ped_menus.cpp:1861 — `StopLogTicket(…, p->citations, count, total, names)`, defined duty.cpp:1029 (`ticket target=… citations= offences= total=$ names=`) | Reader (log) | Prints whatever the field holds; the other three args are selected-values today | Call-site values change (§3, I1): post-loop counter + filed count/total/names. Definition and format unchanged in the base design |
| R3 | core.cpp:640 PF_CITATIONS getter — `return p.citations` | Reader (API) | Unit-neutral | No change |
| R4 | selftest.cpp:2920 — `poolCites += pr.citations` (pool state aggregate) | Reader (self-test) | Unit-agnostic (sums the field; the self-test files no tickets) | No change |
| D1 | ped_menus.cpp:1799–1804 — the §17 design comment: *"ONE citation per stop however many offences it carries… Citations + 1 → EV_TICKET → …"* | Documentation of W1 | **Per-ticket** | **Wording change REQUIRED** — the comment is overwritten to the per-filing unit as part of the I1 touch (comment-only sub-item, same precedent as Gate D's pullover.cpp comment correction) |
| D2 | records_computelink.cpp:20–22 — *"…PersonaRec.citations is always the record's citation-case count, so the stop readouts and the computer can never disagree about a person"* | Documentation of W2/W3 | Per-case | No change — 1a makes this statement true in all cases (§5) |
| D3 | api.h:49 — `PF_CITATIONS = 3, // counter, >= 0, no upper bound; PERSONA_SET rejects negatives` | API documentation | Unit-neutral ("counter") | No change — the word "counter" survives either unit |
| D4 | api.h:73 / :82–87 — EV_TICKET *"walk-up citation"*, EV_OFFENCE *"one entry per offence on an issued citation"* | Event documentation | Interaction-act | No change proposed; see the EV decision point in §3-I1 |
| D5 | FEATURES.md:339–340 — *"One citation per stop however many offences; every offence files its own case into the CompuTeLink docket at the §19 fine"* | Player-facing feature doc | Describes the interaction (one ticket per stop — **preserved**) and the filing structure; does not state the counter field's unit | **Flagged, NOT in the touch set.** FEATURES.md is pinned to `71984a4b…` and is re-pinned only at promotion; its filing sentence describes intended behaviour that 1a makes truthful-by-report (failures are reported, never silent). No edit is proposed or permitted in this fix |
| D6 | docs/AUDIT-F-TRAFFIC.md (historical audit text quoting the old line) | Historical record | — | No change — past audits are not live spec |
| N1 | records.h:99 `RecLogState.citations` — *"citation cases on file (all states)"* | **Different field** (durable log aggregate over `g_recCases`, records_computelink.cpp:142–147) | Per-case by construction | Namesake only — listed to prevent confusion; untouched |

**Census conclusion:** exactly one logic-bearing writer
assumes the retired unit (W1) and exactly one live document
states it (D1). Every reader is unit-neutral and becomes
truthful without change. The compatibility audit he required
therefore passes with a two-item delta: remove W1, rework D1.

---

## 2. Exactly-once proof — the counter under the proposed change

**Mechanism recap (unchanged callees):** `RecFileCitation`
(records_computelink.cpp:273–297) returns `false` on seed 0 /
index range (F1/F4), on `RecEnsure` refusal (F3), and on
`RecCaseAdd` refusal (F2) — in every failure case BEFORE any
counter write. On success only, it appends the case, pushes
`EV_CITATION_FILED`, saves, and calls
`RecSyncLiveCitations(seed)`, which **assigns**
`live->citations = RecCitationCount(seed)` (kind-0 cases, all
states, for that seed). The counter is never incremented by
the records layer; it is *re-derived* from the durable count.

**(i) A successful filing moves the counter exactly once —
via the sync, never via a caller increment.** The design adds
NO caller-side increment anywhere (his explicit warning,
honoured as a design rule). Proof by invariant induction over
a ticket: let C₀ = the subject's counter and D₀ = the durable
case count for the seed when `StopIssueTicketCore` is entered.
Post-fix invariant (established in §5): every internal writer
leaves C = D, so C₀ = D₀. Each successful filing appends
exactly one case (the callee is all-or-nothing per call —
audit §1) and then assigns C := D, so after k successes
C = D₀ + k, exactly. Each failure assigns nothing. At ticket
end, C − C₀ = number filed — his accounting table (+3/+2/+1/0)
holds as a theorem of the sync mechanism, not as caller
arithmetic. The caller's filed-count tally (§3) is used ONLY
for the confirmation line and the log, never written to the
counter — the two cannot double-count because only one of
them (the sync) writes the field.

**(ii) Failed filings move the counter zero times, in every
audit §3 case:**
- (a) all file — covered by (i); delta = selected count.
- (b) partial — failures interleave with successes; each
  failure returns before the sync call, so the sync runs
  exactly once per success and the final value is D₀ + filed.
  Headroom shrinking mid-ticket (F2 striking item 2 of 3)
  changes nothing structurally: item 1 synced, items 2–3
  refused silently by the callee, counter ends at D₀ + 1.
- (c) all fail — no sync ever runs; with W1 removed, no other
  write exists on the path; delta = 0. **The phantom is
  closed at its only source.**
- (d) F3 (record creation refused) — the refusal happens
  inside the callee before any case or sync; delta = 0.
- (d)-F1, the seed-0 subject at I1 — every call refuses on
  the callee's first test; delta = 0 at any store state, in a
  fresh session included. (The design deliberately does NOT
  add a seed guard at I1: the callee's refusal plus the
  truthful none-filed line in §3 covers the case, and adding
  a guard would change which line a seed-0 stop produces —
  an unrequested behaviour choice. Flagged here so the
  omission is a decision, not an oversight.)
- The RecEnsure-succeeds-but-RecCaseAdd-fails seam (audit §1):
  a durable person record now exists, but the filing returns
  `false` BEFORE the sync — the counter reflects durable
  CASES (unchanged), exactly as required. The record's
  existence is not a counter event under the per-filing unit.

**(iii) The pre-increment's removal — and everything that
reads the field between it and the loop's end today.** W1
(ped_menus.cpp:1837–1838) is deleted as a pair (increment +
its dirty set; see (iv)). Complete census of reads of
`p->citations` inside that window today: exactly one — the
`StopLogTicket` argument at :1861, evaluated AFTER the loop.
No EV payload carries the counter (`EV_TICKET` carries ped +
persona slot; `EV_OFFENCE` carries offence id + ped — api.h:73,
:82). No menu state, no other function reads the field during
the loop; the filing loop itself reads only `p->seed`. After
the change, the :1861 read sees the post-loop value = D₀ +
filed (by (i)) — truthful for the log's `citations=` field
with no change to what the log call passes. In case (a) that
value is byte-identical to today's post-loop value (today's
sync overwrites the +1 in exactly the same way), so the log
line in the full-success case does not change at all.

**(iv) The dirty flag.** Today's `g_core.dirty = true` at
:1838 is paired with the increment. What dirty drives: the
core tick's `dutyStore.Save()` throttle (core.cpp:2030–2033)
— the duty store, which does not persist the persona pool or
the counter (the pool is session-only, G-06/07 audit). The
design's rule: **dirty follows the counter write, and the
counter write is owned by the records layer** —
`RecSyncLiveCitations` sets `g_core.dirty = true` itself
(:208) on every success. Therefore: on all-fail, the ticket
path sets NO dirty (it mutated no counter and no persona
state; the stop-state changes it does make — offence mask
cleared, `SubTicketIssued` spent — never set `g_core.dirty`
today either). On any success, dirty arrives via the sync,
as today. Removing :1838's dirty set loses no save: there
was never a counter value to save, and post-fix there is no
phantom value to persist even if the pool were persisted.

**(v) `SubTicketIssued` — preserved behaviour, stated
explicitly.** The spend (`SubTicketIssued() = true`,
ped_menus.cpp:1839) stays exactly where it is, unconditional
on filing outcome, and the "Citation already issued this
stop" guard above it is untouched. Option 1 keeps the
interaction contract: a ticket whose filings all failed is
still the stop's one ticket. Option 2's un-spending was
rejected by his ruling and is NOT introduced by any part of
this design.

**Bounded caveat — seed collision (G-07 property, not a
G-09 change):** the sync resolves its target by seed
first-match (`RecLivePersona`), while the stop resolves its
subject by slot + ped (Gate C validation). Under a live seed
collision, the sync can assign a *different pool entry's*
counter than the stop's `p` — pre-existing records-layer
behaviour (the audit's `RecLivePersona` first-match finding),
identical before and after this fix, and the reason §5's
invariant is stated for the non-colliding case. 1a neither
worsens nor repairs it; E/F remain held.

---

## 3. Touch set, per site (design-level sketches)

Files: **ped_menus.cpp** (I1 + D1 comment), **callouts.cpp**
(I2 + I3), **backup_pursuit.cpp** (I4). Conditional fifth:
**selftest.cpp** + the ped_menus domain header, ONLY for the
§4 classify seam. **duty.cpp** only under the optional log
extension (decision point L2 below) — NOT in the base design.
Records files: **zero changes** (§0).

### I1 — Stop ticket (`StopIssueTicketCore`, ped_menus.cpp:1805)

Before (essence, :1837–1862): pre-increment + dirty; spend;
loop discards results; EV_TICKET + EV_OFFENCE × selected;
mask cleared; `Notify("Citation issued - $" + total)`;
`StopLogTicket(…, p->citations, selectedCount, total,
selectedNames)`.

After (sketch):
```
filedCount = 0; filedTotal = 0; filedNames = ""
// W1 + its dirty: deleted. Spend stays (v).
SubTicketIssued() = true;
for each selected offence i:
    if (RecFileCitation(p->seed, kClOffenceCitation[i],
                        kOffences[i].fine)) {
        ++filedCount; filedTotal += kOffences[i].fine;
        append kOffences[i].logName to filedNames;
    }
EV_TICKET; EV_OFFENCE × selected;   // unchanged — decision point E1
SubOffenceMask() = 0;
Notify(confirmation line — below);
StopLogTicket(modelKey, model, p->citations /* post-loop */,
              filedCount, filedTotal, filedNames);
```
The selected-names pre-build (:1828–1835) is replaced by the
in-loop filed-names build (the mask is not cleared until
after the loop, so in-loop accumulation is safe). This is a
restructure inside the one function only.

**Proposed confirmation strings** (ASCII style matches the
existing line; `$` totals are filed fines only):
- Full success (filed == selected): **decision point S1** —
  (S1-a, RECOMMENDED) keep the existing line verbatim:
  `"Citation issued - $T"` — in this case T IS the actual
  filed total, so the preserved line is truthful, and the
  "retain existing success behaviour" instruction holds
  literally. His accounting table's "3 citations filed;
  actual total fine" is satisfied semantically.
  (S1-b) adopt a count-bearing form for all cases:
  `"Citations filed: 3 - $T"`. One-line difference; his pick.
- Partial (0 < filed < selected):
  `"Citations filed: 2 of 3 - $T"` (T = successful fines
  only) — his table's wording shape ("2 of 3 citations
  filed; successful fine total").
- None (filed == 0): `"No citations filed"` — his table's
  words, cause-neutral on purpose: the none case includes
  F1 (seed 0), where any "docket full" wording would be a
  new lie. This is why the design does NOT mirror the
  computer's "Docket full — citation not filed" at I1.

**Log line:** base design passes filed values into the
existing `StopLogTicket` fields (`citations=` post-loop
counter, `offences=` filedCount, `total=$` filedTotal,
`names=` filedNames). In case (a) the emitted line is
byte-identical to today's (§2.iii). **Decision point L2:**
the selected count then survives only in the partial feed
line. (L1, base) accept that — the log's fields uniformly
mean "what filed", consistent with the counter change.
(L2, optional) extend `StopLogTicket` with a `selected=`
segment emitted when filed < selected — one extra file
(duty.cpp), a log-format change. NOT in the base design;
his call.

**Decision point E1 — EV_TICKET / EV_OFFENCE stay
unconditional (design position: KEEP).** api.h documents
them as interaction-act events ("walk-up citation"; "one
entry per offence on an issued citation" — the citation IS
issued at the window; the interaction happened). The
durable-filing truth already has its own journal event,
`EV_CITATION_FILED`, success-only inside the callee.
Filtering EV_OFFENCE to filed-only would change the
journal's documented meaning and the EV_TICKET→EV_OFFENCE
pairing downstream consumers (Traffic Policer note,
api.h:85) rely on. The design keeps both unconditional and
flags it here as a noted decision point, per the audit §3.2
— if he wants the journal to mirror filings, that is a
separate semantics ruling, not a G-09 silent change.

**D1 comment rework (in the same touch):** the §17 header
comment (ped_menus.cpp:1799–1804) is overwritten to the
per-filing unit: one ticket per stop (interaction rule,
unchanged); the counter counts durable citation filings and
is maintained by the records layer's re-sync; the sequence
description drops "Citations + 1 →" and describes
file → tally → confirm-what-filed. Comment-only; no other
text in the function header changes meaning.

### I2 — Callout citation (`kCoActCite`, callouts.cpp:2937–2952)

Before: on `seed && idx >= 0` — file (discarded), success
line, `CalloutEndScene(0, true)`; else the truthful refusal
line (unchanged by this design).

After (sketch):
```
if (seed && idx >= 0) {
    if (RecFileCitation(seed, idx, -1)) {
        Notify("Citation filed in CompuTeLink.");  // unchanged
        CalloutEndScene(0, true);                  // unchanged
    } else {
        Notify("Docket full - citation not filed.");
        // NO EndScene: the scene stays active (his ruling).
    }
} else {
    Notify("No record available to file against");  // unchanged
}
```
**Proposed failure string:** `"Docket full - citation not
filed."` — adopts the checked computer site's wording family
(records_computelink.cpp:1428) for cross-surface consistency,
in callouts' plain-ASCII style. Honest imprecision, inherited
from that existing site (audit §2.2): the line also covers F3
(persons-store refusal). Seed 0 cannot reach this call (the
existing guard), so no F1 wording problem exists here —
unlike I1. Alternative if he prefers cause-neutrality:
`"Citation not filed."` — flagged, one-word decision.

**Retry-safety trace (required by his ruling):**
1. The cite case writes NO latch, flag, or scene field
   before or after the filing call today — contrast the
   ID-check case in the same switch, which writes
   `s.f[2] = 1.0f` on completion. Nothing in the failure
   branch writes scene state either (the sketch above
   changes no `s.` field).
2. The action's availability is computed from archetype /
   variant / description conditions only (the `add(kCoActCite,
   …)` sites, callouts.cpp:2540, :2625–2629, :2706); none
   reads a cite-consumed flag, because none exists. With the
   scene still active, the row is offered again under the
   same conditions that offered it the first time.
3. A second press re-enters the same case, recomputes seed
   and idx from live scene state, and calls
   `RecFileCitation` again. The failed attempt filed nothing
   (the callee appends only on its success path), so a retry
   success files **exactly once** — duplication would require
   a call that both appended a case and returned `false`,
   which the callee's shape makes impossible.
4. On retry success, the success line + `CalloutEndScene(0,
   true)` run exactly as today — the scene ends once, with
   the same outcome code, and the action cannot be pressed
   again because the scene is over.
5. While the scene stays active after a failure, every
   other action (arrest, warn, leave, tow…) remains
   available — his ruling's stated purpose ("choose another
   action") — and the scene's normal lifecycle (including
   its deadline) is untouched; failure extends nothing.
6. The pre-existing refusal path (seed 0 / no index →
   "No record available to file against", scene already
   stays active today) is byte-identical.

### I3 — Callout vehicle ticket (`kCoActTicketVeh`, callouts.cpp:2978–2999)

Before: on `idx >= 0 && rec.ownerSeed` — file (discarded),
`"Ticket filed on the vehicle owner."`; else `"Ticket
written on the windshield."`; `CalloutEndScene(0, true)`
runs unconditionally for BOTH outcomes today.

After (sketch):
```
if (idx >= 0 && rec.ownerSeed) {
    if (RecFileCitation(rec.ownerSeed, idx, -1)) {
        Notify("Ticket filed on the vehicle owner.");  // unchanged
    } else {
        Notify("Citation not filed - docket full.");   // proposed
        // scene-end: OPEN SUB-POINT below
    }
} else {
    Notify("Ticket written on the windshield.");       // unchanged,
}                                                      // unchanged meaning
CalloutEndScene(0, true);   // placement per the sub-point
```
**Proposed failure string:** `"Citation not filed - docket
full."` — reports the durable filing failure (his ruling),
claims neither an owner ticket nor a windshield ticket.
The windshield line remains EXCLUSIVELY the no-owner-seed /
no-citation-index outcome: a physical ticket written
because there is no durable owner to file against. The two
outcomes are never converted into one another (his ruling):
a filing failure does not fall back to the windshield line,
and the windshield outcome is never described as filed.
(The F3 imprecision note from I2 applies to the "docket
full" wording here identically.)

**OPEN SUB-POINT — does the scene end on an I3 filing
failure? His ruling settles I2 explicitly, not I3. Both
shapes, with consequences:**
- **Shape A — end the scene anyway** (the
  `CalloutEndScene(0, true)` stays unconditional, as today).
  Consequences: the action's lifecycle shape is preserved
  exactly — BOTH of its existing outcomes are scene-terminal,
  so terminal-on-failure is consistent with the action's own
  design; the failure line is the scene's closing word; no
  retry is possible, but an in-scene retry could not succeed
  anyway until docket capacity frees, which happens at the
  computer/court, outside the scene. Cost: the player cannot
  pivot to another action on this vehicle (tow / run plate)
  within the same scene after a filing failure.
- **Shape B — keep the scene active on failure** (EndScene
  only on filed / windshield outcomes). Consequences:
  mirrors his I2 ruling and its rationale — the player can
  choose another action on the same vehicle, or retry the
  ticket if capacity frees while the scene lives. Cost: it
  changes this action's lifecycle (today there is NO
  outcome of `kCoActTicketVeh` that leaves the scene
  active), and a failed press followed by scene timeout
  resolves through the generic deadline path instead of
  this action's outcome-0 ending.
- **Recommendation (for his decision, not decided here):**
  Shape B, for consistency with the I2 ruling's stated
  principle — a filing failure should not by itself end the
  player's scene; the failure is a records-capacity event,
  not a scene outcome. Shape A is the conservative
  alternative if he weights this action's terminal-by-design
  shape more heavily. The implementation sketch above is
  written so either shape is a one-line placement of the
  existing `CalloutEndScene` call.

### I4 — Pursuit evading charge (`PursuitFileEvading`, backup_pursuit.cpp:5401–5412)

Before: seed 0 → log `"pursuit: evading charge skipped (no
persona)"` and return (unchanged by this design); idx found
→ `RecFileCharge(u.seed, idx)`, result discarded, silence.

After (sketch):
```
if (idx >= 0 && !RecFileCharge(u.seed, idx))
    StopLogCp("pursuit: evading charge not filed (no docket capacity)");
```
**Proposed log line (exact):**
`pursuit: evading charge not filed (no docket capacity)` —
same `StopLogCp` channel and "pursuit: evading charge …"
prefix family as the existing skip line (backup_pursuit.cpp:
5404). "No docket capacity" is cause-neutral between F2 and
F3 (both are capacity refusals; F1 cannot occur — the seed-0
case already returned above; F4 cannot occur — the index
came from the name search). Log ONLY: no `Notify` is added
anywhere in `PursuitFileEvading` or `PursuitFinish`; the
arrested ending's `"Pursuit over - suspect in custody"`
(backup_pursuit.cpp:5597) is untouched and remains true.
Untouched sub-path, stated explicitly: `idx < 0` (the charge
name not found in the table) stays silent — that is a
table-data condition, not a filing failure, and logging it
is outside his ruling's scope.

---

## 4. Self-test plan (honest carryability)

**What CANNOT be boot-tested, stated plainly:** cases
(a)/(b)/(c)/(d) end-to-end against the real filing path.
Exercising `RecFileCitation` from the boot self-test would
write the player's actual durable stores (a real person
record, a real docket case, real SD saves via
`RecPersonsSave`/`RecCasesSave`), and synthetically filling
the real docket to force F2 mutates the same live state.
That is exactly the defect class the Phase-1 self-test fix
removed (boot test mutating live player state). No such test
is proposed, promised, or smuggled into the census delta.

**What CAN be carried — the line/tally decision as a pure
seam:** the only genuinely new decision logic in the fix is
I1's outcome classification: (selectedCount, filedCount) →
{kFiledAll, kFiledPartial, kFiledNone}, which selects the
confirmation line and the log values. If the implementation
factors it as a pure helper in ped_menus.cpp with its
declaration in the ped_menus domain header — the
`CustodyArrestClassify` / `PersonaReclaimPick` precedent —
then **+1 Check2** asserts the matrix: (3,3)→All, (3,2)→
Partial, (3,1)→Partial, (3,0)→None, (1,1)→All, (1,0)→None,
plus the guard that filed > selected classifies as None of
the above / is unreachable by construction (mask bits are
filed at most once each). Expected census delta: **+1
(168 → 169)** under the factored shape; if the implementation
keeps the classification inline instead, the delta is 0 and
the report must carry the honest no-test label, as G-05 /
G-10 did. The design RECOMMENDS the factored shape (the
partial-failure branch is the fix's core new logic and the
precedent exists), but the census claim in the eventual fix
report must match whichever shape actually ships.

**Not testable by construction, resting on §2's proof +
hardware:** the exactly-once property itself (an invariant
of the unchanged callee, not of new code), I2's retry trace
(scene-state reasoning), I3's line selection (a single bool
branch), I4's log line (a single bool branch). The fix's
hardware sheet should carry: a saturated-docket stop ticket
(partial + none outcomes and the readout value), a seed-0
subject ticket (none line, readout unmoved), an I2 failure
with scene still active and a successful later action, and
an I4 failure's stations.txt line — all long-session
scenarios, several legitimately NOT FORCED if the setup
cannot be staged.

---

## 5. Compatibility + non-goals

**Existing saves:** no migration, no format contact. The
counter is session-only pool state; LXP7/LXP8 contents and
meanings are untouched; durable cases filed before the fix
count identically after it (`RecCitationCount` is unchanged),
and a persona regenerated post-fix overlays `citations`
from the durable count exactly as today (W3). A phantom
value in a *running* pre-fix session does not survive into
the fixed build (pool resets at restart; the fixed build
never creates one).

**The never-disagree invariant becomes true in all internal
cases:** post-fix, every mod-internal write to the live
counter is an assignment OF the durable count (W2 sync, W3
overlay) or zero-initialisation / Gate D reclaim reset, and
W1 — the only write that was not — is deleted. Therefore
after any internal operation, live counter = durable count
for that seed, and the stop readout (R1, live) and the
computer (durable) cannot disagree — records_computelink.cpp:
20–22's statement becomes accurate without editing it.
Scoped honestly by two pre-existing properties, neither
introduced nor worsened by 1a: W4 (an external API set can
write an arbitrary value until the next sync/overlay) and
the §2 seed-collision first-match caveat (G-07, held).

**Non-goals honoured (his OUT list):** custody booking
final-write gating — untouched, remains a separate tracked
defect (audit §2.3); LXP7/LXP8 capacities — unchanged;
records :72/:114 rider — not examined, not touched; record
allocation algorithm, case eviction policy, seed formula,
court-case format — all unchanged (the records layer has
zero edits, §0); unrelated custody flow — untouched.

**Success-path preservation — the explicit statement he
required:** at all four sites, the full-success behaviour is
byte-identical to today under the base design —
- I1: same EV_TICKET/EV_OFFENCE sequence, same spend, same
  mask clearing, same confirmation line (S1-a), and a
  byte-identical log line (§2.iii). The only success-path
  text that changes is the §17 design COMMENT (D1), which
  documents the retired unit — a documentation correction
  of the Gate D pullover-comment kind, not a behaviour.
- I2: same line, same `CalloutEndScene(0, true)`.
- I3: same line; scene-end placement identical under either
  sub-point shape (the sub-point concerns only the FAILURE
  path's scene state).
- I4: no success-path output exists today and none is added.
Every other delta in this design is confined to paths where
a filing failed — which is the defect being fixed. If he
picks S1-b, the I1 full-success line changes by his own
decision, recorded as such, not as a design assumption.

---

## 6. Closing statements

- **Design only.** No source was changed by this work — the
  48-file `src/` manifest is byte-identical before and
  after; the only file written is this design
  (`docs/G09-OPTION1A-DESIGN.md`).
- **Candidate `37a4d348` remains the accumulated baseline;**
  nothing here is built, stacked, or gated yet.
  **FEATURES.md untouched** (still pinned to `71984a4b…`).
- **Open decision points for his review, collected:**
  S1 (I1 full-success wording: keep vs count-bearing),
  L2 (log selected-count extension: base no vs optional
  duty.cpp touch), E1 (EV_TICKET/EV_OFFENCE unconditional —
  design position KEEP, flagged for confirmation),
  I2 failure wording (capacity-specific vs cause-neutral),
  and the **I3 scene-end sub-point** (Shape A end-anyway vs
  Shape B stay-active — design recommends B, his ruling
  decides).
- **Implementation awaits his GO** after he reviews the
  completed audit §§3–5 and this design.
