# G-09 Design/Policy Audit — Citation actions ignore durable filing failures (2026-10-28)

**AUDIT ONLY — zero source edits, zero builds.** Method: every claim
re-verified in the CURRENT tree (candidate `37a4d348`, …+G-10+A+B+C+
C-EMS+D) with file:line evidence; the 48-file `src/` manifest was
hashed before and after the audit and is byte-identical. Baseline
triage: `docs/GAMEPLAY-AUDIT-TRIAGE.md` §G-09 (CONFIRMED-WITH-
CORRECTION). This audit confirms the triage, corrects one part of
its defect shape, and deepens three areas the triage did not cover:
the seed-0 route to the phantom counter (no saturation needed), the
counter's two conflicting documented units, and the custody booking
contrast (pre-checked, but its final confirmation ignores the write
result). FEATURES.md NOT touched.

---

## 1. The callees — what "filing" is, and how it can fail

All durable docket writes in the tree pass through exactly two
functions; `RecCaseAdd` (the only docket-append primitive) has **no
callers outside them** (grep-verified):

- `RecFileCitation(seed, citIdx, fineOverride)` —
  records_computelink.cpp:273–297, returns `bool`.
- `RecFileCharge(seed, chargeIdx)` —
  records_computelink.cpp:298–325, returns `bool`.

Both share one shape: refuse `seed == 0` / index out of range; if
no durable person record exists, create one via `RecEnsure` and
refuse if that fails; append the case via `RecCaseAdd` and refuse
if that fails; only then push `EV_CITATION_FILED` /
`EV_CHARGE_FILED`, save the docket, and (citations only) re-sync
the live counter. **The journal events are truthful by
construction** — they fire only on success, inside the callee.

Failure modes, enumerated from the callees:

| # | Mode | Where | Reachability |
|---|------|-------|--------------|
| F1 | `seed == 0` | RecFileCitation:275 / RecFileCharge:300 (and RecEnsure's own Gate B refusal, records_computelink.cpp:156–165) | **Not saturation-dependent.** Seed-0 personas are generated in normal play (G-06/07 audit: born license-Suspended + Wanted). Any filing attempted against one fails by construction, at any store state. |
| F2 | Docket full | `RecCaseAdd` returns −1 (records_computelink.cpp:256–272) | Free slot first, then evict a DECIDED case; −1 only when all `kRecCaseCap = 48` (records.h:19) cases are **pending**. Reachable in a long session that accumulates unprocessed cases; also reachable **mid-ticket** whenever remaining headroom (free + decided-evictable) is smaller than the items left to file. |
| F3 | Persons store full | `RecEnsure` returns −1 (records_computelink.cpp:156–195) | Only for a **first-ever** filing (record creation): free slot first, then LRU-evict a record with no pending cases; −1 only when all `kRecPersonCap = 40` (records.h:17) records hold pending cases. A person who already has a durable record cannot fail this way. |
| F4 | Index out of range | citIdx / chargeIdx bounds in both callees | **Unreachable today.** The computer picker is table-bounded; the stop mapping `kClOffenceCitation[15]` (compulite_tables.h:641–643) is all within [0, 118) and asserted by a standing self-test (selftest.cpp:1984–1991); callout/pursuit indices come from name searches that only return found entries. |

One internal partial state worth naming: when `RecEnsure`
succeeds but `RecCaseAdd` then fails (F2 striking a first-ever
filing), the filing returns `false` **but a durable person record
now exists** — created and saved, carrying the live persona's
license/wanted/timesStopped, with no case behind it
(records_computelink.cpp:279–291). The record's existence is not
itself a false claim; it is the same state `RecOverlayPersona`
creates at generation. But any fix that reasons "failure ⇒
nothing landed" is wrong at this seam.

"Record not found" is **not** a failure mode of `RecFile*` — both
callees ensure-or-create inline. It is a handled refusal at the
two surfaces that look records up directly (custody §2.5,
computer §2.6).

---

## 2. Filing-path census — path × callee × return checked? × confirmation behaviour

### 2.1 The four ignoring sites (the G-09 defect)

| # | Path | Callee call | Return | Player told on failure |
|---|------|-------------|--------|------------------------|
| I1 | **Stop ticket** — `StopIssueTicketCore`, ped_menus.cpp:1805 (shared by the Pullover window form and the Stop-The-Ped form) | `RecFileCitation(p->seed, kClOffenceCitation[i], kOffences[i].fine)` per selected offence, ped_menus.cpp:1845–1848 | **Discarded**, per item | "Citation issued - $N" posts unconditionally (ped_menus.cpp:1856–1859), N = the FULL selected-offence total |
| I2 | **Callout citation** — `kCoActCite`, callouts.cpp:2937–2952 | `RecFileCitation(seed, idx, -1)`, callouts.cpp:2945 | **Discarded** | "Citation filed in CompuTeLink." (callouts.cpp:2946) + `CalloutEndScene(0, true)` — the scene ends on the claimed success, so no retry is possible |
| I3 | **Callout vehicle ticket** — `kCoActTicketVeh`, callouts.cpp:2978–2999 | `RecFileCitation(rec.ownerSeed, idx, -1)`, callouts.cpp:2990 | **Discarded** | "Ticket filed on the vehicle owner." (callouts.cpp:2991). The truthful degradation already exists in this same branch — "Ticket written on the windshield." (callouts.cpp:2993) — but fires only when there is no owner seed / no citation index, never when the filing itself fails |
| I4 | **Pursuit evading charge** — `PursuitFileEvading`, backup_pursuit.cpp:5401–5412, called from the arrested ending, `PursuitFinish` backup_pursuit.cpp:5594 | `RecFileCharge(u.seed, idx)`, backup_pursuit.cpp:5411 | **Discarded** | **Nothing about the charge at all.** The ending's line is "Pursuit over - suspect in custody" (backup_pursuit.cpp:5597) — true about custody, silent about the charge. This is the inverse defect shape: not a false confirmation but a silent loss; the design comment (backup_pursuit.cpp:5393–5396) states the charge is filed through this call, and the loss surfaces only later, when the computer shows no charge for the suspect |

Guards that DO exist at the ignoring sites (they refuse *other*
things, truthfully): I2 refuses when `seed == 0` or no citation
index matches ("No record available to file against",
callouts.cpp:2944–2949) — so a seed-0 subject can never be lied
about at a callout; I3 falls back to the windshield line when
`ownerSeed == 0`; I4 skips and logs when `u.seed == 0`
("pursuit: evading charge skipped (no persona)",
backup_pursuit.cpp:5404–5407). **I1 is the only site with no seed
guard at all** — §3.2.

### 2.2 The two checked sites (the in-tree contrast)

CompuTeLink's own filing rows branch on the result and mirror the
exact success/failure wording pair:

- Citation: `if (RecFileCitation(rec.seed, row.action, -1))` →
  "Citation filed: <name>", else **"Docket full — citation not
  filed"** (records_computelink.cpp:1421–1430).
- Charge: `if (RecFileCharge(rec.seed, row.action))` →
  "Charge filed: <name>", else **"Docket full — charge not
  filed"** (records_computelink.cpp:1435–1444).

The subject record comes from `CompSubjRecord`
(records_computelink.cpp:829–851): durable record if one exists,
else a view synthesized from the live persona; `subjSeed == 0`
refuses before any filing is attempted ("No subject record",
records_computelink.cpp:1422) — so the computer structurally
cannot file against a seed-0 person. One imprecision at the
checked site, recorded for completeness: the single wording
"Docket full" also covers F3 (the *persons* store could not
create the record), which is a different store. The line is
truthful that the filing failed; it is imprecise about which
capacity refused it.

### 2.3 Custody booking — pre-checked design, unchecked final write (adjacent, deeper than triage)

Booking is not a `RecFile*` filing — it increments the durable
record's `arrests` — but it is a durable person write with a
player confirmation, so it belongs in this census:

- `CustodyRecordReady` (custody.cpp:797–803) is consulted BEFORE
  any hand-over sequence starts: seed 0 refuses; an existing
  record or a successful `RecEnsure` (its return **is** checked,
  custody.cpp:802) passes. Design comment states the intent: "a
  prisoner is never handed over into a void" (custody.cpp:793–796).
- `CustodyBookRecord` (custody.cpp:810–865) re-finds/re-ensures
  at write time and tracks `wrote` honestly (custody.cpp:822–831),
  returning it. **All four callers discard the return**
  (custody.cpp:1657, 1693, 2641, 2674), and inside the function
  the feed line "<name> booked" (custody.cpp:852–855) and
  `EV_BOOKED` (custody.cpp:836) fire **regardless of `wrote`**.
  The stations.txt line is truthful even on failure (it prints
  the actual `arrests=` value, custody.cpp:843–848); the feed
  line is not gated.
- Residual window, honestly sized: `wrote == false` requires the
  record to be absent at book time AND all 40 person slots
  pending-holding at that instant — after a ready-check that
  passed. Between check and write, the subject's pending-free
  record would have to be LRU-evicted by other creations and
  the store then saturated with pending-holding records. This
  is a constructible but genuinely narrow race, unlike I1–I4,
  which misreport at plain saturation (and I1 at seed 0). A
  fix may reasonably include or exclude it; it is flagged here
  so the decision is made knowingly, not discovered later.

### 2.4 Other durable person-writes (checked — census closure)

These write durable person state outside `RecFile*`; all check
their ensure: pursuit lost/given-up wanted write,
`RecEnsure` gated `ri >= 0` (backup_pursuit.cpp:5430–5440 —
note its feed lines "Suspect lost - wanted flag filed" /
"Pursuit terminated - suspect wanted", backup_pursuit.cpp:5600–
5610, claim "filed" while the durable half can in principle
fail F3 and only the live half lands; the live persona IS
marked, so the claim is half-true — recorded as an adjacent
observation, not a G-09 filing); callout threat-sweep fled leg
(callouts.cpp:3717–3725, `ri >= 0` checked); callout warrant guarantee (callouts.cpp:4092–4100, `ri >= 0` checked); ALPR plate-owner flag application (tools.cpp:241–249, `pr >= 0` checked). Court outcomes write record fields only for cases that exist in the docket — no case, no outcome — so no phantom can originate downstream. Generation overlay (`RecOverlayPersona`, records_computelink.cpp:213–240) and stop mirroring (`RecMirrorStops`, :242–255) create/mirror under their own checked idioms and make no player-facing filing claim.

One unchecked ensure with **no** confirmation consequence: the EMS incident report (backup_pursuit.cpp:3806–3817) discards `RecEnsure`'s return and sets its `any` flag regardless, so a save may run with nothing newly ensured. No counter, line, or payload claims a per-patient record landed (the EV_EMS payload counts treated/transported — incident facts), and the Gate C-EMS owner validation gates the read itself. Benign; listed so the census is complete, not because it needs a fix.

**Census total for `RecFile*`: 6 call sites — 2 checked (computer), 4 ignored (I1–I4).** Matches the triage count; I4's shape is corrected from "misreport" to "silent loss".

---

## 3. Confirmation truth, per case

Cases: **(a)** everything files · **(b)** SOME items of a multi-item ticket fail · **(c)** ALL items fail · **(d)** no durable record exists and its creation is refused (F3), or the subject is seed 0 (F1).

### 3.1 I1, the stop ticket — the only multi-item path, and the only counter

Sequence (ped_menus.cpp:1837–1862): `p->citations += 1` and `g_core.dirty = true` run **before** the filing loop; `SubTicketIssued() = true` spends the ticket regardless of outcome; the loop files per offence, discarding results; `EV_TICKET` + one `EV_OFFENCE` per selected offence fire unconditionally; "Citation issued - $N" (N = full selected total) posts; the stations.txt line (`StopLogTicket`, ped_menus.cpp:1860–1862) prints the live citation count, the SELECTED offence count, the full total, and ALL selected offence names.

- **(a) All file** — confirmation true. Counter: any successful filing ends in `RecSyncLiveCitations` (records_computelink.cpp:204–209, called at :294), which **overwrites** the live counter with the durable case count — so the +1 pre-increment is provisional and the final value is per-CASE, not per-ticket (see §3.3).
- **(b) Some file** — the counter ends truthful (sync ran; it equals the durable case count, which rose only by the items that landed). **The confirmation still overclaims**: the $ total includes the unfiled offences' fines, the log names all selected offences and the selected count, while the docket holds only the filed subset. The driver leaves with a ticket the court record only partially holds.
- **(c) All fail** — no sync ever runs, so the provisional +1 becomes permanent: **the phantom** (§3.2). Confirmation claims the full total; zero cases exist.
- **(d) No record + creation refused** — identical to (c) per item (F3 refuses inside each `RecFileCitation`). With seed 0 (F1) it is (c) **by construction, at any store state** (§3.2).

### 3.2 The phantom counter — what advances, how far, where it's read

- **What advances**: exactly one counter — the live persona's `citations` (PersonaRec), +1 per issued ticket, set dirty for persistence with the persona layer. No durable counter advances (the docket simply has no case). `SubTicketIssued` also advances (the stop's one-ticket allowance is spent on a ticket that filed nothing) — an interaction-state cost, listed for completeness.
- **The triage hypothesis, verified and bounded**: "the phantom +1 survives only when EVERY filing in the ticket fails" is **correct for the counter** — any single success triggers the re-sync that restores truth. It is **incomplete as a defect description**: case (b) keeps a truthful counter but an untruthful confirmation and log (§3.1), and case (d)-seed-0 makes "every filing fails" the *guaranteed* outcome rather than a saturation tail-risk.
- **The seed-0 amplifier**: I1 has no seed guard. `SubjectPersona()` returns the seed-0 persona like any other; every `RecFileCitation` then refuses on its first test. Citing a seed-0 driver produces the full success surface — "Citation issued - $N", EV_TICKET, log line, +1 counter — with zero durable cases, **in a fresh session with empty stores**. Repeated stops of seed-0 subjects stack +1 each time (one ticket per stop is the only limiter), so the live count can drift arbitrarily far from the durable 0. Every other path refuses a seed-0 subject truthfully (I2/I3 guards, I4 skip-log, custody ready-check, computer "No subject record"). Why the stop path has no seed check cannot be established from source; it simply has none.
- **Resync**: the phantom survives until the next successful filing for that seed from ANY path (computer included), the persona's regeneration overlay (`p.citations = RecCitationCount(seed)`, records_computelink.cpp:231), or session end (the pool is session-only). It is not written into LXP7/LXP8.
- **Where the lie becomes visible** — the readers of the live counter: the stop's own **"Citations" readout** at the window (pullover.cpp:2357–2358, prints `p->citations`); the **stations.txt stop log** (ped_menus.cpp:1860–1862); the **persona API getter** `PF_CITATIONS` (core.cpp:640). The computer reads the **durable** layer (cases in LXP8; no citations field exists on RecPerson — the count is derived by `RecCitationCount`). So after an all-fail ticket the stop readout and the computer **disagree about the same person**, which is precisely what the records module's own design statement says must never happen: *"PersonaRec.citations is always the record's citation-case count, so the stop readouts and the computer can never disagree about a person"* (records_computelink.cpp:20–22). In the all-fail state that invariant is false.
- **Interaction events**: `EV_TICKET` / `EV_OFFENCE` fire on all-fail too. By their API documentation they denote the interaction act ("walk-up citation", api.h:73), not a durable filing — unlike `EV_CITATION_FILED`, which is success-only. Whether the journal should record a ticket whose filings all failed is a semantics question for the policy decision, flagged here rather than asserted as a defect.

### 3.3 The counter's two documented units (the partial-failure semantics, in the code's own words)

Two design statements govern the same field and they do not agree:

- Stop side (§17, ped_menus.cpp:1799–1804): *"ONE citation per stop however many offences it carries… Citations + 1 → EV_TICKET → …"* — the counter is **per-ticket**.
- Records side (records_computelink.cpp:20–22): the counter *"is always the record's citation-case count"* — **per-case**, maintained by re-sync on every successful filing.

The code satisfies the second whenever ≥1 filing lands (the sync overwrites the +1 with the case count — so after a fully-filed 3-offence ticket the readout rises by 3, not 1) and satisfies the first only in the all-fail case, where the +1 stands with no cases behind it. **The phantom is exactly the seam between the two meanings.** Any fix must first choose which unit the field carries; the wording fixes alone do not settle it. (Which meaning was intended cannot be established beyond these two comments — both are in-tree, both are deliberate-looking, and they conflict. Stated, not adjudicated.)

### 3.4 I2 / I3 / I4 truth table

- **I2** — single item. (a): true. (c) by F2/F3: "Citation filed in CompuTeLink." with no case, and the scene ends — the false confirmation is also the scene's closing act. (d)-seed-0: unreachable (guard refuses truthfully).
- **I3** — single item against the plate owner's seed. (a): true. (c) by F2/F3: "Ticket filed on the vehicle owner." with no case; the scene ends either way. The honest fallback line exists in-branch but is wired to the wrong condition (no-seed/no-index instead of filing-failed). (d)-seed-0: unreachable (ownerSeed 0 takes the windshield branch).
- **I4** — single charge. No confirmation exists to falsify; the loss is silent in (c)/(d) alike. The pursuit stats that advance at that ending (`arrested`, store `won`) describe the pursuit outcome, not the charge, and are true.

---

## 4. Failure-mode reachability in normal long-session play

- **F2 (docket, 48 pending)** — the pacing mode. Pending cases are only consumed by player-driven court processing; decided cases self-evict. A long shift that files faster than it processes reaches 48 pending legitimately, after which EVERY ignored site misreports (I2/I3/I4) or partially files (I1) until cases are processed. Partial failure (b) begins earlier, as soon as headroom < items in a ticket.
- **F3 (persons, 40 pending-holding)** — slower to reach (needs 40 distinct persons each holding an unprocessed case, with no free slot), and only strikes first-ever filings. Combined F2+F3 is the steady state at the end of the longest sessions.
- **F1 (seed 0)** — independent of session length entirely; frequency is whatever the seed generator's zero rate is in live play (G-06/07 established seed-0 personas occur; a rate cannot be derived from source).
- **F4** — unreachable (§1).

Frequency ordering in practice: I1-via-F1 can occur in the first hour; I1–I4 via F2 need a saturated docket; F3-only failures are the rarest. None of the four requires an exotic setup beyond "a long shift" (F2/F3) or "the wrong driver" (F1).

---

## 5. Policy options (no winner declared)

All packages leave the seed system, both store formats, and both capacities untouched unless explicitly labelled. None requires migration: the live counter is session state, and the durable stores' contents keep their meaning under every package. **Flagged meaning-change**: any package that changes what `PersonaRec.citations` counts (§3.3) changes what EXISTING mid-session readouts show for already-filed history — the durable cases themselves are untouched, but the field's unit is a visible semantic, and the choice should be made as a decision, not as a side effect.

### Option 1 — Truthful confirmation at the ignoring sites (message and counter follow actual filings)

- **Touch set**: ped_menus.cpp (I1), callouts.cpp (I2, I3), backup_pursuit.cpp (I4); optionally custody.cpp (§2.3 gating) as a named extension. Callees unchanged. Shape: capture each result; count successes at I1; per-site failure wording mirroring the computer's pattern ("Docket full — citation not filed" family, or per-cause wording — note §2.2's imprecision: one wording for two stores; this package can adopt the existing wording verbatim for consistency or split it, his call). I3's failure case routes to the existing windshield line or a filed/not-filed pair. I4 gains a failure line (log at minimum; feed line is a new player-visible string — his call). I2's scene-end on failure is a sub-decision: end anyway with a truthful line, or leave the scene open for retry.
- **Counter sub-decision (required, §3.3)**: **1a** — the counter follows durable filings: remove or reconcile the pre-increment so an all-fail ticket leaves the count unchanged and any success leaves the sync's case count (this makes the records-side invariant true in all cases and retires the per-ticket unit). **1b** — keep the per-ticket interaction counter and fix only wording: the stop's count then means "tickets issued at the window" while the computer's means cases — the disagreement in (c) becomes documented semantics rather than a lie, but the readout-vs-computer divergence remains by design.
- **Player sees**: (a) unchanged. (b) a confirmation that matches what landed (exact wording per his pick — e.g. issued-total reduced to filed items, or a "partially filed" line). (c) a not-filed line; under 1a the readout never moves. (d) same not-filed treatment; seed-0 at I1 gets a truthful refusal for the first time.
- **Trade-offs**: smallest behavioural delta; keeps the ticket-spent interaction contract (the ticket is still issued/spent even when the docket refuses — only the claims change, except under the I2 retry sub-decision). Self-testable in the crafted-state idiom the triage noted (fill the docket synthetically, assert refusal + line selection).

### Option 2 — All-or-nothing ticket semantics (a ticket files completely or not at all)

- **Touch set**: ped_menus.cpp primarily (pre-flight inside `StopIssueTicketCore`); I2/I3/I4 are single-item and already effectively atomic per item — for them this package reduces to Option 1's truthful refusal. Pre-flight is exact, not racy: filing is synchronous on a single-threaded tick, so counting free + decided-evictable docket slots and ensuring the person record BEFORE item 1 decides the whole ticket deterministically. (The alternative, file-then-roll-back, needs a docket-removal primitive that does not exist; not recommended as the mechanism — stated so the space is complete.)
- **Player sees**: (a) unchanged. (b) **cannot occur**. (c)/(d): a refusal line ("Docket full — citation not issued") and — the real contract change — **the ticket is NOT spent**: the offence selection survives and the player can retry after processing court cases. The driver no longer always leaves with a ticket.
- **Counter**: the §3.3 decision is still required (per-ticket vs per-case), but the phantom cannot occur under either unit, since a spent ticket always filed completely.
- **Trade-offs**: strongest truth guarantee; largest gameplay-semantics change (stop flow, one-ticket-per-stop guard, and the §17 design comment all change meaning); the refusal can strand a stop's offence workflow at saturation until the player detours to court. No format/migration impact.

### Option 3 — Accept and document

- **Touch set**: none (documentation only — this audit, plus a known-limitations note wherever the project keeps them, in the family of the accepted timer-wrap deferral).
- **Player sees**: exactly today's behaviour, including the (b) overclaim, the (c) phantom, the seed-0 guaranteed phantom at I1, I4's silent loss, and the readout-vs-computer disagreement that contradicts the records module's stated invariant.
- **Trade-offs**: zero build/hardware cost; the divergence remains reachable in ordinary long sessions (F2) and at any time (F1 at I1). If chosen, it should be chosen knowing the invariant comment at records_computelink.cpp:20–22 remains false in the all-fail state — accepting the behaviour means also accepting that the comment overstates the guarantee, or amending the comment (a documentation-only edit, still a source change — flagged as such).

### Explicitly NOT in any package

Raising `kRecPersonCap` / `kRecCaseCap` is a **format decision** (the caps shape the LXP7/LXP8 payloads and their load clamps, records_computelink.cpp:44, 84), not a truth fix — saturation would still misreport, just later. It is available only as a separately labelled decision, never smuggled into Option 1 or 2.

---

## 6. Boundaries — what is NOT G-09

- **Seed identity (G-07 E/F)** — held; no seed-formula or migration content here. F1 is treated purely as a filing-refusal cause whose existence Gate B already ratified.
- **Gate B's seed-0 refusal** — accepted, not re-litigated. This audit examines what callers *claim* when the refusal reaches them, not the refusal itself.
- **The records_computelink.cpp:72/:114 cast-before-check rider** — his separate review; not examined, not folded in.
- **Store capacity increases** — a format decision (§5), not a G-09 fix component.
- **The pursuit wanted-write feed wording** (§2.4) and the EMS report's discarded ensure (§2.4) — adjacent observations recorded for the register; neither is a G-09 filing and neither is required by any package above.
- **Court processing itself** — downstream of cases that exist; no defect alleged.

## 7. Closing statements

- **No source was changed by this audit** — the 48-file `src/` manifest is byte-identical before and after; the only file written is this report (`docs/G09-CITATION-AUDIT.md`).
- **Candidate `37a4d348` remains the accumulated baseline**; nothing in this audit is built, stacked, or gated yet.
- **FEATURES.md untouched** (still pinned to `71984a4b…`).
- **The fix awaits his policy decision** — specifically: the package (1 / 2 / 3), the §3.3 counter unit if Option 1, the I2 scene-end sub-decision, I4's failure surface (log vs feed), and whether the §2.3 custody gating rides along or stays a register item.
