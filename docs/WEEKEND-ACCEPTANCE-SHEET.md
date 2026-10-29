# Weekend hardware acceptance — frozen candidate 9a992f69

**This sheet supersedes `~/workspace/WEEKEND-ACCEPTANCE-ACCUMULATED.md`
(pinned to the G-09 candidate `1332bcbc…`) and its earlier pins, the
Oct 27 consolidated sheet (`362e39ee…`), and the G-08/G-09 re-pin
drafts. It re-pins the same base structure to the final candidate
below. The numbered gameplay-audit campaign (P1, P2, G-01…G-14,
custody-booking) is CLOSED at source-review level; this run is the
only remaining gate. No further source changes are authorized
before its results are reviewed.**

## PIN BLOCK — candidate identity (verified on disk)

- **Candidate NRO:** SHA-256
  `9a992f69df794c474da83b3b0cbc8df7b6e704c837e2afc1943ebe759af1effe`,
  **937,984 B**, ModuleId `051439fe02d60db30fda7b1d6aeee2d4e056904a`.
  (SHA-256 + size re-verified against
  `~/workspace/lspdnx-9a992f69.nro` at sheet assembly,
  2026-10-29. **Install the hash-named file** — the delivery rule
  adopted after the stale-attachment incident on the G-02/G-03
  correction. Candidates from G-13 onward were 929,792 B, the
  custody candidate 933,888 B, this one 937,984 B: size tells you
  nothing — install by hash only.)
- **Stack contained:** Phase 1 self-test repair + Phase 2
  defensive fix (F1+F2) + G-01 + G-02 + G-03 (+ its correction) +
  G-04 + G-05 + G-13 (verb route + pursuit gate) + G-13 sibling
  (threat sweep) + G-13 stage-22 correction + G-10 (Option 1 +
  3(a)) + G-06/07 Gate A (existence refusal) + Gate B (seed-0
  refusal) + Gate C (custody / pursuit / callout owner
  validation) + Gate C-EMS (personaOwner) + Gate D (lazy slot
  reclamation) + G-09 (Option 1a truthful citation confirmation)
  + G-08 (Option (i) scanner prefilter) + G-11 (D1–D7 fail-open
  construction rulings) + G-12 (write-only capture-model removal)
  + custody-booking truthfulness (Option A) + G-14 final
  hardening (I-A, I-B1, I-C ×3 + residual, I-D2; acceptances
  I-B2 / I-B3 / I-D1 recorded as limitations).
- **NOT in this build:** G-07 E/F (seed widening / migration —
  HELD, separate design required). The recycled-handle persona
  inheritance hazard is explicitly **not** resolved by Gate D or
  anything else in this stack. The records_computelink:72/:114
  rider, the timer-wrap deferral, and parked E-05 remain
  separately tracked — closing this campaign does not silently
  resolve them.
- `FEATURES.md` still pins `71984a4b…`. Promotion stays blocked
  until this sheet passes against this candidate (see Section E).

## Boot expectations (before any check)

- Self-test headline: **passed=8**, stage-3 census **169**, no
  FAILED in `selftest.txt`. **Capture the complete
  `selftest.txt`** and return it with the results.
- Expect **two** Traffic Manager refusal feed lines during the
  boot test — G-01 save probe: "Traffic Manager: a scene is still
  loading"; G-03 probe: "Traffic Manager: a checkpoint is still
  deploying" — probes firing, **not faults**.
- No other scope in the stack adds a boot or feed line: G-04,
  G-05, the whole G-13 family, G-10, Gates A–D, G-08, G-11, G-12,
  custody-booking and G-14 all post nothing at boot.
- Census history, so the per-scope reports' boot steps read
  correctly: 166 through G-05 → **167** at G-13 (+1 Check2,
  custody classify matrix) → **168** at Gate D (+1 Check2,
  reclaim picker matrix) → **169** at G-09 (+1 Check2,
  StopTicketClassify seam). Boot steps quoted inside individual
  fix reports carry their own era's number; **169 is the
  expectation everywhere on this candidate.**
- Diagnostic caveat (Phase 2): several stage-3 probes are joined
  with `&&` in one Check2 — a failure names the first failing
  input only; later probes in that compound did not run that
  boot.

## Scoring discipline (binding)

- **PASS** = executed and expected behaviour observed.
- **FAIL** = executed, gate violated.
- **NOT TESTED** = environment / evidence unavailable.
- **NOT FORCED** = the staging conjunction could not be produced
  — recorded as untested, **never as passed**.
- Source-level checks are **not** hardware passes. Nothing in
  this sheet is hardware-verified until verdicts exist.

## Close-out (do this once, at the end)

Pull `selftest.txt` + `stations.txt` **once, at the end, before
rebooting**. Report verdicts in this sheet's PASS / FAIL /
NOT TESTED / NOT FORCED format. The stations.txt pull is also
what the G-14 desk check (C.17) and the custody-booking log check
(C.16) read from.

---

## Section A — His five checks (Phase 1 + Phase 2 acceptance)

*Source: `docs/SELFTEST-FIX-REPORT.md`, `docs/AUDIT-P2-FIX-REPORT.md`;
structure carried from the superseded accumulated sheet §A.*

Conclusive only from a non-default starting state: if a previous
build already reset you to agency 2 or citations 3, set a fresh
non-2 agency / note the real citation count on Boot 1 first. The
single EV_AGENCY_CHANGED journal entry the self-test itself
writes is by design (append-only ring) — its presence alone is
not a failure.

1. **A1 — Agency survives two restarts:** agency is **not** 2,
   and the preset model / preset index / loadout survive two
   restarts unchanged.
2. **A2 — Citations unchanged:** the persona citation count is
   **not** reset to 3 and is unchanged after startup **and**
   after the self-test runs.
3. **A3 — Self-test:** headline **passed=8**, census **169**, no
   FAILED in `selftest.txt`.
4. **A4 — Selections usable:** the surviving agency / preset /
   loadout selections are usable in gameplay.
5. **A5 — No drift:** one further normal restart — no unintended
   change to any of the above.

```
A1 Agency ≠ 2, preset/loadout survive
   two restarts:                        PASS / FAIL
A2 Citations ≠ 3, unchanged after
   startup and after self-test:         PASS / FAIL  (starting value: __)
A3 Self-test passed=8, census 169:       PASS / FAIL
A4 Selections usable in gameplay:       PASS / FAIL
A5 Further restart, no drift:           PASS / FAIL
```

## Section B — Spot checks carried over

*Source: superseded accumulated sheet §B; B1 per
`docs/STAGE1-STANIER-SPEC.md` and the settled 2026-10-24 stage
model.*

1. **B1 — Stanier DLS stage walk:** the car starts at **Stage 3**
   (stock) on game launch. Walk the cycle **0 → 1 → 2 → 3 → 0**;
   the feed reads **`DLS: N`** at each step. Stage 0 of the
   embedded default config is the declared Stanier steady look
   (every siren lamp steady, tails off, heads Auto, BPM 3520).
   **Siren-off traffic test:** on a `siren="off"` stage the
   lights burn with audio muted and AI traffic does **not**
   yield (the c42f58a8 mechanism: siren engaged, muted,
   act-as-if off).
2. **B2 — One pullover:** full stop flow end to end.
3. **B3 — One callout:** natural offer (feed-post dispatch card),
   accept, run to conclusion.
4. **B4 — One pursuit:** latch, run, conclude.

```
B1 Stanier walk 3→0→1→2→3→0, "DLS: N",
   siren-off traffic does not yield:    PASS / FAIL
B2 One pullover (full stop flow):       PASS / FAIL
B3 One callout (natural offer):         PASS / FAIL
B4 One pursuit:                         PASS / FAIL
```

---

## Section C — Per-scope rows (stack order)

### C.1 — G-01: save-during-load refusal

*Source: `docs/G01-FIX-REPORT.md`, "Hardware test steps (SAFE
version)". Disposable slot only — never a valued scene.*

1. Save a 100+ prop scene in a disposable slot; note the count
   in the "scene *N* saved (*N* props)" line.
2. Load it; **while loading**, choose Save Scene on the same
   slot. Expect: "Traffic Manager: a scene is still loading",
   no save. Let the load finish with its normal completion line.
3. Clear, reload fresh: prop count must match step 1.
4. With no load in flight, save once more: the usual "scene *N*
   saved (*N* props)" line — ordinary saves unchanged.

```
C1.1 Save-during-load refused:          PASS / FAIL
C1.2 Reload count matches:              PASS / FAIL
C1.3 Ordinary save unchanged:           PASS / FAIL
```

### C.2 — G-02 + G-03 (incl. the roadblock correction)

*Source: `docs/G02-G03-FIX-REPORT.md`, "Hardware test steps" +
the appended CORRECTION's hardware step (see Conflicts note 1 —
the correction governs row C2.3).*

1. **Capacity truth:** DUI checkpoint home deployed (62 fixtures
   standing). Load a scene saved elsewhere with 250 props.
   Expect: `scene loaded - 188 placed, 62 skipped (scene full)`.
   Then Clear Scene: **zero orphan props** remain.
2. **Checkpoint overlap, both directions:** load running → open
   a DUI checkpoint: expect `DUI Checkpoint - a scene is
   loading`, no deployment. Checkpoint deploying (stage 1) →
   load a scene: expect `Traffic Manager: a checkpoint is still
   deploying`, no load; the checkpoint then opens normally.
3. **Roadblock resume revalidation (correction case):** during
   a pursuit, request a roadblock and wait until a unit reports
   set (deployment pending, `set > 0`). Start loading a large
   TM scene. While it loads, let the suspect drive **past** the
   intended roadblock position. When the load finishes, the
   roadblock must **not** be placed — expect the dispatch denial
   ("roadblock couldn't get set in time") and no composition
   appearing behind the suspect. **Control case:** the same
   sequence without driving past (suspect still approaching
   when the load ends) places the composition normally.
4. **Clear under a standing roadblock:** roadblock + spike
   strip standing → Clear Scene. Props go; pursuit continues
   with no spike outcome from the deleted strip and no
   misbehaviour in the deploy outcome watch.

```
C2.1 188 placed / 62 skipped, no orphans:  PASS / FAIL
C2.2 Checkpoint overlap refused both ways: PASS / FAIL
C2.3 Roadblock denied after load (suspect
     passed); control places normally:     PASS / FAIL
C2.4 Clear under roadblock clean:          PASS / FAIL
```

### C.3 — G-04: EMS stranded-unit cleanup

*Source: `docs/G04-FIX-REPORT.md`, Step 7.*

1. **Stood-down abort (deterministic):** EMS scene where the
   fire unit also rolls. While both respond / are on scene,
   dismiss the **ambulance** from the Backup page. Expect feed
   "EMS: ambulance stood down - scene released" and the **fire
   unit departs** (crew boards, truck drives off). Once clear,
   request ground backup to cap: all **four** slots accept, no
   "at capacity".
2. **Phase-1 work timeout:** EMS incident with a patient the
   medics cannot reach. At ~180 s expect "EMS: work timed out -
   scene released"; both crews board and depart; four slots
   reusable again.
3. **Phase-0 response timeout:** EMS call the unit cannot
   complete. At ~180 s expect "EMS: response timed out - scene
   released"; no EMS unit left in the Backup registry once
   departures finish.
4. **Normal-path regression:** plain EMS call end to end —
   response, on-scene, treatment, patient loaded, hospital run,
   "Transported to …" report, incident closes. Manual dismissal
   of a non-EMS unit during an incident still works. End duty
   with an EMS unit out: teardown frees everything; the next
   shift's Backup page is empty.

```
C3.1 Stood-down: fire departs, 4 slots free: PASS / FAIL
C3.2 Work timeout ~180s, slots reusable:     PASS / FAIL
C3.3 Response timeout ~180s, registry clean: PASS / FAIL
C3.4 Normal EMS path + manual dismiss
     + duty-end teardown:                    PASS / FAIL
```

### C.4 — G-05: custody transport failure unwind

*Source: `docs/G05-FIX-REPORT.md`, Step 6 — run in his priority
order (see Conflicts note 2). Success and Cancel are preservation
targets — regressions there fail this section just as the
headline case does.*

1. **Normal two-prisoner transport (regression):** both
   prisoners load, drive to the drop, both book, unit departs
   and despawns; custody list empties exactly as before.
2. **User-cancel (regression):** request transport, Cancel from
   the Custody page while the unit is still inbound (before
   anyone boards): "Transport cancelled", entries back to
   standing, unit leaves and despawns, transport re-requestable
   immediately.
3. **Single-prisoner transport (regression):** one prisoner,
   full cycle, as in step 1.
4. **Inbound-abort driver check:** request transport, then go
   off duty while the unit is still inbound (or let the arrival
   watchdog exhaust on a wedged route): after the abort the
   driver must not sit in a parked van at the scene indefinitely
   with his task standing — he hands back to the game and the
   van despawns at distance, as a cancelled unit does.
5. **Headline repro — second boarding fails (only if
   triggerable):** prisoner 1 boards; prisoner 2 must stay
   unseated through the enter window (6 s) *and* the warp
   confirmation (3 s) — e.g. wedged where the van's rear door
   can't be reached and the warp can't land him. **Honest
   caveat:** the warp fallback makes this deliberately hard to
   force. If it fires: expect "Transport unavailable",
   **prisoner 1 standing beside the van in custody** (not seated
   inside a departing van), both entries still detained/arrested
   (not released, not booked), driver walks away clean (no stuck
   drive task, no circling), transport no longer pending, and a
   fresh transport requestable for both. If it won't fire in
   reasonable attempts, record **NOT FORCED** — do NOT claim the
   visual check passed.

```
C4.1 Normal 2-prisoner transport:          PASS / FAIL
C4.2 User-cancel inbound, re-requestable:  PASS / FAIL
C4.3 Single-prisoner regression:           PASS / FAIL
C4.4 Inbound-abort driver stands down:     PASS / FAIL
C4.5 Second boarding fails: prisoner 1
     standing beside van, entries intact,
     driver clean, re-requestable:         PASS / FAIL / NOT FORCED
```

### C.5 — G-13: arrest upgrade (verb route + pursuit gate)

*Source: `docs/G13-FIX-REPORT.md`, Step 6.*

1. **Headline (verb route):** A4 callout with a Driver subject.
   Before using the callout page, run a formal Stage-3 traffic
   stop on the driver, order him out, **Detain** him, then end
   the stop (entry preserved). Open the callout page and press
   **Arrest**. Expect: the custody entry now reads **arrested**
   (cuffed presentation), **EV_ARRESTED** in the journal exactly
   once, scene concludes as arrested.
2. **Repeat-press:** on an A2/A7 scene, arrest a subject, then
   press Arrest on him again. Expect: one entry, exactly one
   EV_ARRESTED total, no duplicate feed arrest line.
3. **No-entry regression:** ordinary callout arrest with no
   prior custody entry behaves exactly as before (claim, cuffs,
   scene concludes).
4. **Pursuit seam:** start a pursuit, let the suspect bail,
   detain him through the custody verbs while the pursuit is
   still open, then let the custody gate conclude it. Expect:
   pursuit concludes arrested **with** the entry upgraded to
   arrested and EV_ARRESTED in the journal. Control: a normal
   surrender (boxed-in) still concludes arrested as before.
   **Ratified corner:** a detained entry in transport
   bookkeeping (Blocked) must **NOT** conclude the pursuit —
   the pursuit stays open.
5. **Detain stays detain:** outside any callout/pursuit
   conclusion, detaining a ped and doing nothing else leaves
   him detained — the upgrade fires only from the
   arrest-conclusion sites, never from a tick on its own.

*If the headline repro cannot be staged in reasonable attempts
(the stop must land on the callout's driver specifically),
record it NOT TESTED / NOT FORCED — do not burn session time
forcing it.*

```
C5.1 A4 detain → Arrest verb upgrades entry,
     scene + journal agree:                PASS / FAIL
C5.2 Repeat Arrest press idempotent:       PASS / FAIL
C5.3 No-entry arrest regression:           PASS / FAIL
C5.4 Pursuit detain → arrested conclusion
     with entry upgraded; Blocked stays
     open:                                 PASS / FAIL
C5.5 Detain alone never upgrades:          PASS / FAIL
```

### C.6 — G-13 sibling: threat sweep requires an arrested entry

*Source: `docs/G13-SIBLING-FIX-REPORT.md`, Step 6.*

1. **Detained does not close (headline):** A2 or A7 scene —
   detain the robber/subject through the custody verbs (do NOT
   arrest). The scene must stay **open** while his entry reads
   detained — no Code 4 card, no arrested count. Then arrest
   him (callout Arrest row or Custody page) → the scene closes
   outcome 1 within a beat, entry arrested, EV_ARRESTED in the
   journal.
2. **A4 stage 7:** let the MVA driver bolt, catch and detain
   him → scene stays open at stage 7; arrest via the Custody
   page → closes as arrested, entry agreeing.
3. **A6 v0 stage 3:** warrant subject flees at Check ID; catch
   and detain → call stays open; arrest via the Custody page →
   closes outcome 1.
4. **Control cases (unchanged):** a threat arrested outright
   (no detain first) closes the scene as before; a threat who
   dies closes outcome 0; a threat who gets > 300 m away closes
   outcome 2 with the wanted record.
5. **Negative control:** detain a callout threat, then release
   him and leave him nearby — the scene must not close as
   arrested; it ends only by another condition or the deadline.

```
C6.1 Detain alone leaves scene open;
     verb arrest closes it:                PASS / FAIL
C6.2 A4 stage-7 detain holds, arrest
     closes:                               PASS / FAIL
C6.3 A6 v0 stage-3 detain holds, arrest
     closes:                               PASS / FAIL
C6.4 Controls (arrest / death / fled)
     unchanged:                            PASS / FAIL
C6.5 Release-and-leave negative control:   PASS / FAIL
```

### C.7 — G-13 stage-22: unlatched chase scan

*Source: `docs/G13-CHASE22-FIX-REPORT.md`, Step 6. Stage 22
exists only when the pursuit latch refuses (a pursuit already
running elsewhere). Reachable skins: A4 v9–11, A6 v9–16, and
A6 v17 (High Speed Pursuit intercept).*

1. **Detained does not conclude (headline):** take a chase
   callout (A4 v9–11 or A6 v9–16 skin) **while another pursuit
   is already running elsewhere**, so the latch refuses and the
   driver flees unlatched (stage 22) — or take High Speed
   Pursuit and let the intercept latch refuse the same way.
   Catch the driver and **detain** him (do NOT arrest). The
   scene must stay **open** — no Code 4 card, no arrested
   count — while his entry reads detained. Then arrest him
   (Custody page) → the scene concludes outcome 1 within a
   beat, entry arrested, EV_ARRESTED in the journal.
2. **Outright-arrest control (unchanged):** same stage-22
   setup, arrest the driver without a detain first → the scene
   concludes outcome 1 as before.
3. **Other chase outcomes still reachable:** an unlatched
   driver who is never caught gets > 300 m away (or despawns)
   → outcome 2; a driver who dies → outcome 0.
4. **Negative control:** detain the stage-22 driver, then
   release him and stay nearby — the scene must not conclude
   as arrested; it ends only via a census outcome (he leaves →
   outcome 2, or a later arrest → outcome 1).

*If the latch-refusal setup cannot be arranged in reasonable
attempts, record **NOT FORCED** — do not burn session time
forcing it.*

```
C7.1 Stage-22 detained stays open,
     arrest concludes:                     PASS / FAIL / NOT FORCED
C7.2 Outright-arrest control:              PASS / FAIL / NOT FORCED
C7.3 Fled / death outcomes reachable:      PASS / FAIL / NOT FORCED
C7.4 Release negative control:             PASS / FAIL / NOT FORCED
```

### C.8 — G-10: coroner serialization (Option 1 + 3(a))

*Source: `docs/G10-FIX-REPORT.md`, Step 6.*

**Accepted limitation, not a regression:** while incident A's
coroner hand-off is live, incident B may register and count its
own deceased but gets **no** coroner grant. The guard has no
timer of its own — it re-opens only when the existing body
watch clears `coronerBody` (slot freed, or the five-minute
cap). The guard's refusal is silent by design; this fix posts
no feed line at any point.

**Staging caveat:** the overlap rows need the second scene
inside the first body's ~50 m scan envelope while the first
chain is still live, and the chain's natural life is short —
rows C8.1–C8.3 may take staging patience. If they can't be
arranged, record them NOT TESTED / NOT FORCED, not passed.

1. **Overlap — no second grant, no double count:** run an EMS
   incident with a death so a coroner is dispatched (feed:
   "EMS: deceased left for the coroner"). While that coroner
   is still en route or working, start a second EMS incident
   **near the first body** with a death of its own. Expect:
   the second incident's report/journal counts only its own
   death (the first body is not registered as its patient and
   not counted); at its clearing there is **no** second
   "deceased left for the coroner" line and no second coroner
   unit — the first chain continues undisturbed.
2. **Own-body accounting:** in step 1's second incident,
   confirm its **own** death *was* registered and counted in
   its report (the exclusion is handle-exact — only the grant
   is withheld).
3. **Normal completion + watch release:** let the first
   coroner finish (work, drive-off). The body is released by
   the watch exactly as before — no behaviour change beyond
   the chain completing as it did pre-fix.
4. **Guard re-opens:** after step 3, run a third EMS incident
   with a death → it dispatches its own coroner normally
   ("EMS: deceased left for the coroner" posts).
5. **G-04 regression:** trigger a phase-0 or phase-1 EMS abort
   (e.g. let a response time out) → the serial-gated
   ambulance/fire dismissal and timeout feed lines behave
   exactly as in C.3.

```
C8.1 Overlap: A's chain intact, B gets
     no grant, A's body not re-counted:    PASS / FAIL / NOT FORCED
C8.2 B's own deceased counted, grant held: PASS / FAIL / NOT FORCED
C8.3 A completes, watch releases body:     PASS / FAIL
C8.4 After release, B's coroner dispatches: PASS / FAIL
C8.5 G-04 abort cleanup unchanged:         PASS / FAIL
```

### C.9 — G-06/07 Gate A (existence refusal) + Gate B (seed-0 refusal)

*Sources: `docs/G0607-A-REPORT.md` §"Hardware note",
`docs/G0607-B-REPORT.md` §"Hardware note". Neither gate has a
stageable hardware scenario — both rest on source review plus
the two standing observations below. Do not invent a staging
attempt for either.*

1. **Gate A — boot contract:** Gate A is behaviour-invisible in
   normal play: every ensure in real gameplay targets a ped
   that exists, so no feed line, menu, or flow changes. Its
   only observable contract is the standing one — boot
   self-test **passed=8** with the persona stages passing
   (covered by A3). If `passed=8` ever failed on the persona
   stage, that would be Gate A's regression signature.
2. **Gate B — store behaviour:** on this candidate, seed-0
   generations (a ped generated on the x + y ≈ 0 diagonal) no
   longer add unreachable records to the persons store or
   trigger its save — visible only by inspecting the store/log
   across a session, not in gameplay. If the persons store
   were found accumulating seed-0 records on this candidate,
   that would be Gate B's regression signature. Desk
   observation only; no scenario is staged.

```
C9.1 Gate A: passed=8, persona stages
     pass (rides A3):                      PASS / FAIL
C9.2 Gate B: no seed-0 accumulation in
     the persons store (desk check):       PASS / FAIL / NOT TESTED
```

### C.10 — G-06/07 Gate C + Gate C-EMS (owner revalidation)

*Sources: `docs/G0607-C-REPORT.md` §9, `docs/G0607-CEMS-REPORT.md`
§8.*

Gate C's three sites and the C-EMS fourth site are **inert in
normal play by proof, not by a stageable scenario** — there is
no hardware repro for a check that cannot fire under the
never-recycled pool, and none is claimed. Their evidence is
source review. The one observable surface that must remain
identical is a **transported EMS patient's incident report**
(Notify counts + the durable record touch) — that is exercised
by the normal EMS path at C3.4. No separate row is staged here;
score C3.4 and record this subsection as covered by it.

```
C10.1 Transported-patient report unchanged
      (rides C3.4):                        PASS / FAIL
```

### C.11 — Gate D: lazy persona-slot reclamation

*Source: `docs/G0607-D-REPORT.md` §§4, 6 (see Conflicts note 3).
Gate D is the first **non-inert** gate. The two controls are
**distinct observations** — neither may be inferred from the
other, and neither from source review.*

1. **Positive control (reclaim works):** in one long session,
   exhaust the 16-slot persona pool (stops / contacts / EMS /
   callout subjects), let at least one slotted ped despawn or
   leave existence, then engage a 17th ped. Expect: the 17th
   ped gains a working identity — stops count, custody links
   and books, tickets file — instead of the pre-D silent
   unlink.
2. **Negative control (no live slot taken):** exhaust the pool
   with all 16 owners still live, then engage a 17th ped.
   Expect: refusal as before (the −1 path) — no live ped's
   identity is displaced, and the 16 existing personas behave
   unchanged.

```
C11.1 17th ped gains identity after a
      dead slot frees:                     PASS / FAIL / NOT FORCED
C11.2 17th ped refused while all 16
      owners live, none displaced:         PASS / FAIL / NOT FORCED
```

### C.12 — G-09: truthful citation confirmation (Option 1a)

*Source: `docs/G09-FIX-REPORT.md` §9 (see Conflicts note 4).
All failure rows are long-session setups staged by docket
saturation; the full-success regression is the always-runnable
check.*

1. **Full-success regression:** issue a normal multi-offence
   stop ticket. Expect: the line reads exactly
   `Citation issued - $T`, and the citation counter rises by
   the number of offences actually filed.
2. **Saturated-docket stop ticket, partial:** fill the docket
   toward 48 pending, then issue a multi-offence ticket with
   headroom for only some items → partial line
   `Citations filed: k of n - $T` over successful fines only;
   the window "Citations" readout rises by exactly the filed
   count; the computer shows exactly those cases.
3. **Saturated-docket stop ticket, none:** at 48 pending, issue
   any ticket → `No citations filed`; readout unmoved; no new
   case in the computer.
4. **Seed-0 subject ticket:** cite a seed-0 driver (any store
   state, fresh session included) → `No citations filed`;
   readout unmoved. Staging depends on encountering a seed-0
   persona — if none can be produced in the session, this row
   is **NOT FORCED**, recorded untested, not passed.
5. **I2 failure (callout Cite):** at a full docket, use a
   callout Cite action → `Citation not filed.` and the callout
   scene **stays active** (no scene end on failure); then
   complete the scene through a different action (or free
   docket capacity and cite successfully — exactly one case
   filed).
6. **I3 failure (callout vehicle Ticket, Shape B):** at a full
   docket, use a callout vehicle Ticket action →
   `Citation not filed.`, scene **stays active**, NOT a
   windshield ticket; then take another vehicle action in the
   same scene. (Success / windshield branches still end the
   scene, as before.)
7. **I4 failure (pursuit evading charge):** at a full docket,
   end a pursuit in an arrest → stations.txt carries
   `pursuit: evading charge not filed (no docket capacity)`;
   the feed shows only `Pursuit over - suspect in custody`;
   the computer shows no evading charge for the suspect (and
   shows it after a later successful filing path, if
   exercised). Log-only by ruling — no feed line is expected.

```
C12.1 Full-success ticket: line + counter
      match filed offences:                PASS / FAIL
C12.2 Partial: filed count/total truthful: PASS / FAIL / NOT FORCED
C12.3 None at 48 pending:                  PASS / FAIL / NOT FORCED
C12.4 Seed-0 subject ticket:               PASS / FAIL / NOT FORCED
C12.5 I2 failure keeps callout active:     PASS / FAIL / NOT FORCED
C12.6 I3 failure keeps scene active:       PASS / FAIL / NOT FORCED
C12.7 I4 stations.txt line, no feed line:  PASS / FAIL / NOT FORCED
```

### C.13 — G-08: scanner prefilter (Option (i))

*Source: `docs/G08-FIX-REPORT.md` §8. Switch performance was
UNVERIFIED at source level — the call-count increases are
upper-bound static estimates, not frame-time claims. Hardware
acceptance has exactly two halves; neither is claimed until
observed:*

1. **Missed-target recovery:** in dense scenes, targets the old
   prefix-capped sweeps could starve out (vehicles beyond the
   old 128/96 enumeration prefix) are now reached — check in
   each of the four surfaces: **checkpoint** (S5), **spike
   strip** (S3, R = 123.0 m), **speed radar** (S1), **ALPR**
   (S2). A speeder / flagged vehicle deep in a dense vehicle
   pool that the pre-fix build would have missed is detected.
2. **Visible hitching:** watch for visible hitching in those
   same dense checkpoint / strip / radar / ALPR scenes — the
   prefilter pays one coords call per existing enumerated
   entry, and any frame cost shows here first if it shows
   anywhere.

*Unstageable density is recorded untested / NOT FORCED, never
passed.*

```
C13.1 Missed-target recovery (dense
      checkpoint / strip / radar / ALPR): PASS / FAIL / NOT FORCED
C13.2 No visible hitching in dense
      scenes:                              PASS / FAIL / NOT FORCED
```

### C.14 — G-11: fail-open callout construction (D1–D7)

*Source: `docs/G11-FIX-REPORT.md` §8. No shipped descriptor is
known to fail deterministically; rows 3–6 depend on narrow
streaming/timing windows.*

1. **Total-failure refusal surface:** a call whose construction
   fails totally must NOT be presented as a successful
   dispatch. Expect: feed `Dispatch: unable to raise that
   call.`, **no** accepted-stat increment, **no** Backup
   response, and a `buildfail` line in stations.txt. Most
   plausibly forced via the **Callout Manager** (the
   investigation's amplifier surface). A8/A5 v3 intentionally
   empty plans remain valid and must still accept normally.
2. **Hazards on a created A4 vehicle:** unchanged — both
   indicator sides light, exactly as before.
3. **Driver-failure tow abort:** a tow whose driver fails to
   spawn aborts silently (posts nothing), releases the truck,
   and Tow can be pressed again.
4. **Mid-tow-build scene end:** end a scene while its tow is
   still building → no orphaned truck/driver left at the spawn
   point.
5. **Tow during a props build:** press Tow during a foreign
   (props) build phase → no tow starts and the props build
   completes (the D5 refusal is silent by design).
6. **A2 v7 stage-1 fallback:** an A2 v7 whose gunman never
   spawned now reaches the stage-1 rows (the A2/A7 fallback)
   instead of sitting at stage 0.

*Rows 3–6 are likely **NOT FORCED** on a normal session —
recorded as untested if they cannot be staged, never as
passed.*

```
C14.1 Total-failure refusal: feed line,
      no stat, no Backup, buildfail log:   PASS / FAIL / NOT FORCED
C14.2 Hazards unchanged on created A4
      vehicle:                             PASS / FAIL
C14.3 Driver-abort releases truck,
      Tow re-pressable:                    PASS / FAIL / NOT FORCED
C14.4 Mid-tow-build scene end: no orphan:  PASS / FAIL / NOT FORCED
C14.5 Tow-during-props refused, props
      complete:                            PASS / FAIL / NOT FORCED
C14.6 A2 v7 stage-1 fallback:              PASS / FAIL / NOT FORCED
```

### C.15 — G-12: write-only capture-model removal

*Source: `docs/G12-FIX-REPORT.md` §7.*

**No G-12-specific hardware row exists, and none is staged.**
The write-only claim is a static fact and the removal's
invariance rests on it; this candidate's hardware exposure is
nil beyond the cumulative stack's pending validation. The
Speed Radar capture card keeps rendering its model from the
sweep-local value, as it did pre-fix — that surface rides the
ordinary radar use in B/C.13 and needs no separate verdict.
Do not score this subsection PASS on its own.

### C.16 — Custody-booking truthfulness (Option A)

*Source: `docs/CUSTODY-BOOKING-FIX-REPORT.md` §§3, 5.*

1. **Success branch (rides the ordinary custody rows):** every
   ordinary booking on this sheet — guard hand-over, cells,
   transport delivery (C.4) — must show the `"<name> booked"`
   feed line, the EV_BOOKED journal event, and the stations
   log line carrying **`wrote=1`**. Claim strength, stated
   once: `wrote` proves the record slot was obtained and the
   save was **invoked** — `RecPersonsSave()` returns no
   status, so storage success is not independently verifiable
   at this layer, on hardware or anywhere else.
2. **Charges prompt preserved:** where its existing condition
   holds (no charge case on file for the subject), the
   "No charges on file for …" prompt still follows the booking
   line, exactly as before.
3. **Failure branch — PRE-MARKED NOT FORCED:** the failure
   surface (no EV_BOOKED, exactly one `Booking not recorded.`
   line, charges prompt still following, log `wrote=0`) requires
   the investigation §3.3 conjunction — the subject's cold
   record evicted inside the Ready→Book window **and** all 40
   person records pending-holding at the Book instant. It is
   recorded here in advance as **expected untested /
   NOT FORCED** — never to be scored as passed without staging
   it. No hardware failure was reproduced at source level and
   none is claimed.

```
C16.1 Ordinary bookings: booked line +
      EV_BOOKED + log wrote=1:             PASS / FAIL
C16.2 Charges prompt preserved:            PASS / FAIL
C16.3 Failure branch:                      NOT FORCED (pre-marked)
```

### C.17 — G-14: final hardening (desk check only — NO new rows)

*Source: `docs/G14-FIX-REPORT.md` §6.*

No G-14 hardware row is owed. The corrections ride the
existing EMS, Traffic Manager, backup, and callout rows above:

1. **I-C desk check (after the session, from the close-out
   stations.txt pull):** read the `group` / `autodispatch` /
   `suggestion` / `autopanic` log lines against the `request` /
   denial lines around them — each must record the number of
   units that **actually** dispatched, not the requested
   count. Correction 6's feed gate is also visible in play if
   a full-registry auto-dispatch occurs naturally: no
   "backup rolling" line when nothing rolled.
2. **I-B1 (player-first EMS registration)** binds only in the
   ≥ 9-casualty overflow conjunction, and **I-D2** (Close Road
   zero-registration Notify: "Traffic Manager: road closure
   failed (scene full)") only in the registry-fills-during-
   the-model-wait race: both are **opportunistic / NOT
   FORCED** observations on the existing EMS (C.3) and TM
   (C.1/C.2) rows — never to be scored as passed without
   staging them.
3. **I-A (barricade model release)** exposes no HUD, feed, or
   log surface — streaming residency is not observable without
   a probe that does not exist. **No row is claimed for it.**

The documented acceptances stand as adopted limitations under
any verdict: **I-B2** (8-patient EMS registry cap), **I-B3**
(50 m 2D PatientRadius; a vertically separated casualty can
stall an incident to its clean 180 s work-timeout abort),
**I-D1** (Close Road may be pressed during a scene load —
tolerated by construction, no guard).

---

## Section D — NOT FORCED register

Every row pre-judged unstageable or opportunistic, collected in
one place so nothing gets silently scored as passed. A row that
*does* get staged and executed moves out of this register and
is scored on its evidence.

| Row | Item | Why it is pre-judged |
|---|---|---|
| C4.5 | G-05 second-boarding failure | The warp fallback makes the failure deliberately hard to force (prisoner must stay unseated through the 6 s enter window **and** the 3 s warp confirmation) |
| C5.1 | G-13 headline repro | Conditional: unstageable only if the Stage-3 stop cannot be landed on the callout's driver specifically in reasonable attempts |
| C7.1–C7.4 | Stage-22 latch refusal | Requires a chase callout (A4 v9–11 / A6 v9–16 / A6 v17) **while another pursuit is already running elsewhere** so the latch refuses |
| C8.1–C8.2 | G-10 coroner overlap | Second scene must sit inside the first body's ~50 m envelope while the first coroner chain (short natural life) is still live |
| C11.1–C11.2 | Gate D controls | Long-session pool-exhaustion stagings; if the session never exhausts 16 slots under the required liveness conditions, they are untested |
| C12.2–C12.7 | G-09 failure rows | Stageable only via deliberate docket saturation (48 pending) in a long session; if saturation is not staged, they are untested — **not** passed on source evidence |
| C12.4 | G-09 seed-0 ticket | Depends on encountering a seed-0 persona; may be unproducible in the session |
| C13.1–C13.2 | G-08 density rows | If genuinely dense scenes cannot be produced, the density is unstageable |
| C14.1 | G-11 total-failure refusal | No shipped descriptor is known to fail deterministically; manager-forcing is the most plausible route, not a guaranteed one |
| C14.3–C14.6 | G-11 rows 3–6 | Narrow streaming/timing windows (driver spawn failure, mid-build scene end, build-phase overlap, gunman spawn miss) |
| C16.3 | Custody-booking failure branch | Requires the §3.3 conjunction (cold-record eviction inside the window **and** all 40 person records pending-holding at the Book instant) |
| C17.2 | G-14 I-B1 / I-D2 | ≥ 9-casualty overflow conjunction / registry-fills-during-model-wait race — opportunistic only |
| C9.2 | Gate B store observation | Desk evidence only; if the store/log is not inspected, it is NOT TESTED, not passed |

**Explicitly not rows at all:** G-14 I-A (unobservable without
a streaming probe — C.17.3) and G-12 (no hardware row exists —
C.15). Neither may acquire a PASS from this run.

---

## Section E — Promotion block (ONLY on full PASS)

**These are post-acceptance actions for Muse, NOT steps to run
on the Switch.** They execute only when this sheet passes in
full against candidate `9a992f69…`:

1. **Re-pin `FEATURES.md`** from `71984a4b…` to
   `9a992f69df794c474da83b3b0cbc8df7b6e704c837e2afc1943ebe759af1effe`.
2. **Refresh the Drive source zip** — file ID
   `1dogln1Wqw_vGydmFoCzVTVX9aijhNLZf` — replacing the
   campaign-closeout `lspdnx-src-71984a4b.zip` with
   `lspdnx-src-9a992f69.zip`, with the new hash
   (`9a992f69…`, ModuleId `051439fe…`) recorded.
3. Until both are done, `71984a4b…` remains the pinned
   FEATURES baseline and every candidate in the stack remains
   an attributable baseline, not a promoted build.

---

## Consolidation notes — conflicts found and how the sheet resolved them

1. **G-02/G-03 roadblock-during-load (report vs its own
   correction).** The G02-G03 report's original hardware step 4
   said roadblock props "wait and land whole once the load
   finishes". The appended CORRECTION (the review defect that
   produced the signed-off candidate `a05b3b8f…`) establishes
   the opposite for the suspect-passed case: viability is
   revalidated on the resume tick — late-denial / timeout
   checks run in their original order **before** placement —
   so a suspect who passed during the load gets the denial and
   **no** composition. **The sheet follows the correction**
   (later text governs): row C2.3 is written from the
   correction's own hardware step, including its control case.
2. **G-05 step order (report vs his priority order).** The
   G05 report's Step 6 lists the headline boarding-failure
   repro fourth, before the single-prisoner regression and the
   inbound-abort driver check. His sign-off priority order —
   normal 2-prisoner transport → user Cancel → single-prisoner
   regression → inbound-abort driver check → headline repro if
   triggerable — governs C.4's numbering.
3. **Gate D report on disk ends at §7.** Both copies of
   `docs/G0607-D-REPORT.md` (and the workspace-root copy) end
   at §7 "Self-test"; the §8/§9 sections its introduction
   references ("runtime passage is the weekend run (§9)") are
   not present in either copy. Rows C11.1/C11.2 are therefore
   stated from the report's §4 exhaustion-correctness cases
   (all-16-live → the −1 refusal preserved bit-for-bit;
   ≥ 1 dead slot → the first post-exhaustion ensure reclaims
   and succeeds) as carried by the superseded accumulated
   sheet's §I — flagged here rather than silently presented as
   quotations of a §9 that is not on disk.
4. **G-09 rows (fix report vs the superseded sheet).** The
   superseded accumulated sheet's §J scored the I2/I3/I4
   failure rows "natural only / NOT FORCED" and omitted the
   staged partial/none stop-ticket rows. The G09 fix report's
   §9 — the later, scope-owning text — gives concrete staging
   for all of them (fill the docket to 48 pending) and marks
   only the seed-0 row NOT FORCED. **The sheet follows the fix
   report**: C12.2–C12.7 are staged rows with a NOT
   FORCED fallback (registered in Section D), and C12.1 keeps
   the full-success regression both texts agree on.
5. **Boot refusal lines (G-01 report vs G-02/G-03 report).**
   The G01 report's boot step expects **one** TM refusal line
   (its own probe; G-03 did not exist yet). The G02-G03 report
   expects **two**. The pin block follows the later report:
   two lines are expected on this candidate, neither is a
   fault.
6. **Per-era census numbers.** Individual fix reports' boot
   steps cite census 166 (G-04/G-05), 167 (G-13 family, G-10,
   Gates A/B/C/C-EMS) and 168 (Gate D) — each correct for its
   own candidate. The frozen candidate's expectation is **169**
   throughout this sheet; no report is wrong, and the sheet
   does not propagate the older numbers into any row.

*Sheet assembled 2026-10-29 from the reports named per section.
Assembly touched no file under `src/` (48-file manifest
verified byte-identical to the accepted candidate's source ZIP
before and after assembly) and built nothing.*
