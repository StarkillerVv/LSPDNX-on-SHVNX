# G-14 Inventory — Remaining minor findings, graded for ruling (2026-10-29)

**Investigation and inventory ONLY** under StarkillerVv's GO of
2026-10-29. No implementation, no source edits, no builds: the
48-file `src/` manifest was hashed before and after this
investigation and is **byte-identical** to the accepted
`32b18a73` tree (verified at delivery, §7). Every line reference
below is against that tree. Accepted baseline for the weekend
campaign: **`32b18a73`**; FEATURES.md stays pinned to `71984a4b`
regardless of any ruling here.

## 0. Sources of record — and where the brief diverged from them

The authority is the audit snapshot's G-14 section
(`~/workspace/user/files/LSPDNX-Deep-Gameplay-Audit-Progress-2026-10-28_0_k5vg.md`,
"G-14 — Additional hardening / coverage items"). It contains
**exactly five bullets**, mapped to inventory items as follows:

| # | Snapshot bullet (condensed) | Item | State |
|---|---|---|---|
| 1 | `TmCloseTick()` resets its stage on model timeout/cancellation without an obvious matching `SET_MODEL_AS_NO_LONGER_NEEDED()` | **I-A** | OPEN (narrowed to two exits) |
| 2 | `TmSceneLoad()` / `TmPlaceConfirm()` need capacity-aware registration; the loader's success counter should only count successfully registered objects | **I-E** | **ALREADY FIXED by G-02/G-03** |
| 3 | `EmsScanPatients()` fixed 8-patient registry, player added after NPC candidates, 2D-only candidate radius | **I-B** | OPEN in parts |
| 4 | Backup auto-dispatch / group-package messages and logs sometimes report requested counts without checking how many actually dispatched | **I-C** | HALF already fixed (D-F04); 3 sites OPEN |
| 5 | Persisted-record parser hardening questions remain **outside** the currently authorized Phase 2 patch scope | — | NOT an item: the snapshot's own text excludes it (see §6 boundary) |

**Divergences between the tasking brief's summary and the
snapshot, stated explicitly as instructed:**

- **I-C "3 named sites":** the snapshot names **no sites and no
  count** — it says only "messages and logs sometimes report
  requested counts." The census below finds exactly **three
  still-open sites** (plus three already fixed under an earlier
  defect tag), so the brief's count converges with the tree,
  but the sites are identified by this investigation, not by
  the snapshot.
- **I-D "Close Road-during-load observation":** this is **not
  a snapshot G-14 bullet**. Its provenance is the G-02/G-03-era
  record and the inventory order itself. It is inventoried in
  full as briefed (§5), with its provenance flagged.
- **I-A "clear-cancel path":** the snapshot says
  "timeout/cancellation" without naming the cancelling path.
  In the current tree the cancellation exit is `TmClearSet`
  (traffic_manager.cpp:448). The brief and the snapshot agree
  in substance.

A note on the second source: the in-tree
`docs/GAMEPLAY-AUDIT-TRIAGE.md` ends mid-G-10 — literally
mid-sentence, with a truncation artifact baked into the file —
so it contains **no G-11…G-14 triage sections**. Its only G-14
substance is the headline observation that "G-14's dispatch
counts were already half-fixed under an earlier defect tag,"
which §4 confirms and names (D-F04).

---

## 1. I-A — Close Road barricade model: request unmatched on two exits

**(a) Finding, from source.** The barricade model is
`kTmBarricadeModel = 0xf7752d66` (`prop_barrier_work05`,
traffic_manager.cpp:515, 519). It is requested at the press
(traffic_manager.cpp:576, when `TmCloseRoadPress` sets
`closeStage = 1`) and re-requested every tick while stage 1
waits for the load (:581-582). It is released at exactly one
place: :619, on the loaded path, after the spawn loop —
unconditionally there, so even a zero-registration spawn still
releases. Every exit of the close-road lifecycle, audited:

| Exit | Line | Releases? |
|---|---|---|
| Model loads, spawn loop runs (any count) | :619-625 | **Yes** (:619) |
| **Model timeout (5 s deadline)** — stage 1 → 0, "barricades unavailable" Notify | :583-588 | **NO — leak** |
| **Clear Scene while stage 1** — `TmClearSet` zeroes `closeStage` | traffic_manager.cpp:448 | **NO — leak** |
| Reopen press (stage 2 → 0) | :524-538 | Already released at spawn |
| Stage-2 reconcile (line removed by hand) | :629-646 | Already released at spawn |
| Press refused pre-stage (no node / > 60 m / cap) | :545-571 | Never requested |

The in-file precedent makes the omission conspicuous:
`TmLoadCancel` releases its wanted model on cancel (:798-802),
the loader releases per record on skip and on spawn
(:847, :859), placement confirm releases on both outcomes
(:1189-1197), and the pursuit roadblock — which uses the
**same model** (`kPuBarrierModel`, backup_pursuit.cpp:5786) —
requests at :5987 and releases at :6058. Close Road's two
exits are the only unmatched requests in the model's three
producers.

**(b) Reachability.** Timeout: press Close Road and have the
model not load within 5 s of continuous re-requesting — a
small, commonly-resident prop, so this needs genuine streaming
distress; **edge frequency**. Clear-cancel: press Clear Scene
(or load a scene, which calls `TmClearSet`) inside the ≤ 5 s
deploying window — a deliberate two-action sequence in a short
window; **edge frequency**. No conjunction with other defects
is required for either.

**(c) Gameplay impact.** Grade: **resource-leaking
(technical), cosmetic-scale in effect.** The unmatched hold is
on one small prop model. Nothing becomes visible, no state is
corrupted, no count is wrong. Under flag semantics the model
stays pinned until an incidental release — and incidental
releases are common, because the same model is the catalog's
"Police Barricade" prop (tm_tables.h:51) and the roadblock
barrier: placing one, or running a roadblock, releases it.
Under a strict-refcount reading, the house pattern everywhere
(request per tick, release once) already leaves the model
held after a successful close, so the two exits are no worse
than the shipped norm. Either reading: worst case is one
small prop's streaming residency for some or all of a session.

**(d) Performance/resource cost.** One prop model
(`prop_barrier_work05`, a single work-barricade `.ndr`) held
resident — tens of KB of streaming budget, no per-frame cost.
**Not accumulating in distinct resources:** repeated timeouts
re-hold the same single model; there is no second resource to
leak.

**(e) Recommendation — NARROW FIX (my preference; the ruling
is his).** Price: `src/traffic_manager.cpp` only, 2 hunks,
~3 lines — `SET_MODEL_AS_NO_LONGER_NEEDED(kTmBarricadeModel)`
on the timeout exit, and the same call in `TmClearSet`
guarded by `closeStage == 1` before it is zeroed (guarded, so
a stage-2 clear does not post a spurious second release).
Behavioural risk: negligible — releasing a model never
despawns already-created objects; created barricades are
unaffected. Pure seam: **none** (streaming residency is
native-side state); no self-test is proposed, census 169
unchanged. The alternative, if he prefers zero further TM
churn before the weekend, is documented acceptance with this
wording: *"An unmatched streaming hold on prop_barrier_work05
can persist after a Close Road model timeout or a Clear
during deployment; the model is small, shared with two
disciplined producers, and incidentally released by ordinary
play. Accepted as cosmetic."* My reason for preferring the
fix: it is the inventory's only resource-leak-class item, the
fix is three lines with an in-file precedent (`TmLoadCancel`),
and it removes a standing exception to a discipline the rest
of the file demonstrably keeps.

**(f) Hardware observability.** **None.** No HUD, feed, or log
surface exposes model residency; observing it would need a
streaming-budget probe that does not exist. This item should
**not** acquire a weekend hardware row under any ruling.

---

## 2. I-B — EmsScanPatients: the 8-patient registry, player-last, 2D radius

**(a) Finding, from source.** All in backup_pursuit.cpp.

- **Cap:** `kEmsMaxPatients = 8` (:2869); the patient registry
  is `EmsState::patients[8]` (:3023). `EmsPatientRegister`
  (:2974-2992) refuses duplicates and overflow with `-1`.
- **One-shot scan:** `EmsScanPatients` (:3458) runs **once**
  per incident — its only call site is the phase-0 beat where
  the ambulance is first deployed (:3952-3953), and its own
  header says "find and register the patients (once)." There
  is no re-scan on any later beat.
- **Order:** candidates are gathered by
  `EmsGatherCandidates` (:3165-3180): up to 16 nearby peds in
  `GET_PED_NEARBY_PEDS` return order (engine order, not
  distance-sorted by this code), then up to 4 live callout
  scene peds appended **after** them — although the gathering
  comment calls the callout peds "the primary casualty
  source." The scan registers in that order (:3463-3499),
  silently skipping any registration that returns `-1`
  (`if (idx < 0) continue;`, :3481-3482). **The player is
  registered last of all**, after the NPC loop (:3501-3514),
  under the same silent guard (`if (idx >= 0)`, :3509).
- **Deceased undercount (folded observation):** the
  `++e.deceased` for a dead-class patient runs only on
  successful registration (:3497, inside the registered
  branch). A dead casualty refused by the cap is not counted
  either, so the incident's own deceased figure — which the
  post-report prints — inherits the overflow.
- **Radius:** `kEmsPatientRadius = 50.0f` (:2870, INI
  PatientRadius heritage). `EmsCandidateAtScene`
  (:3182-3199) tests **2D only**: `dx² + dy² <= 50²` against
  the incident anchor; the candidate's z is read but never
  compared. The same file knows the 3D pattern —
  `EmsFireNear` checks `dz` within ±30 m (:3228-3233) — the
  patient filter does not use it. The shared filter also
  feeds `EmsCountCasualties` (:3201-3221, fire composition),
  which counts **without** the 8-cap — so fire composition
  can be sized by a casualty count the registry will never
  hold (noted for completeness; the practical consequence is
  nil, since the fire rule keys on "> 2 patients").

**(b) Reachability.** The cap binds only with **≥ 9
classifiable casualties inside 50 m at the single scan
moment**: mass-casualty scenes (explosion aftermath, a big
pile-up, a shootout scene) — **edge frequency**, and whoever
loses the one pass is out **for the whole incident** (no
later scan re-offers the slot; resolved patients do not free
registry entries for re-registration mid-incident, because
registration only happens in the scan). Player omission needs
the same overflow **plus** the player below 90 % health at
scan time — a conjunction, but a plausible one: the player
calls EMS precisely because a scene hurt them. The 2D
over-inclusion needs a classifiable casualty (dead / injured
/ ragdoll) horizontally within 50 m but vertically separated
— bodies on a bridge above the scene, in an underpass below
it, on a rooftop or upper floor: Los Santos' interchanges
make the geometry common; the casualty-classification
requirement keeps it **edge**.

**(c) Gameplay impact.** Three sub-grades:
- **Player-last ordering: misleading-by-omission, the sharp
  edge of this item.** The player is an *advertised* patient
  (the code's own INI mapping: `TreatPlayerInjuries = true`,
  threshold 0.9, :3501-3502). In a full registry the player
  silently gets no treatment and no hospital run while up to
  eight ambient NPCs are treated — the one patient whose
  omission the player can actually feel.
- **The 8-cap itself: state-limiting, not corrupting.**
  Unregistered NPC casualties are simply never treated,
  loaded, or counted; the incident still resolves truthfully
  over the patients it holds (`EmsPatientsResolved` only
  knows registered patients), so the failure is absence, not
  a false report — except the deceased undercount above,
  which makes the post-report's deceased figure wrong by the
  overflow amount in exactly those scenes.
- **2D radius: bounded mis-inclusion.** A vertically
  separated casualty can be registered and assigned a medic
  who can never get within reach: the treatment beat pushes
  `treatAt` +2 s per beat while the medic is en route
  (:3725-3727), and the incident stalls until the phase-1
  work timeout — 180 s — aborts it through the G-04 cleanup
  (dismissal + report, :3998-4012; the in-code B-03 comment
  describes exactly this stall shape). Bounded and
  self-healing, but one bad registration can cost a whole
  incident and three minutes.

**(d) Performance/resource cost.** Negligible in all three
parts: one scan per incident over ≤ 24 candidates; the
registry is fixed-size. The 2D stall's cost is gameplay time
(the 180 s timeout), not frame cost.

**(e) Recommendation — SPLIT RULING (my preference; each part
separately his to rule).**
- **Player ordering — NARROW FIX.** Move the player's
  registration block ahead of the NPC loop in
  `EmsScanPatients` (1 file, 1 hunk, ~10 lines moved, no new
  logic). The player then competes for the registry first —
  fitting, since the player is the incident's caller and its
  only guaranteed witness. Behavioural risk: registration
  order also orders medic assignment, so in sub-cap scenes
  nothing changes at all; in overflow scenes an ambient NPC
  takes the omission the player used to take. Pure seam:
  `EmsPatientRegister` is already pure and self-test-driven
  ("the self-test drives these on a local array," :2970-2973),
  but the *ordering* lives in the native-bound scan — no new
  test is honestly available without factoring a seam, and
  none is proposed; census 169 unchanged.
- **The 8-cap — DOCUMENTED ACCEPTANCE**, wording: *"The EMS
  patient registry holds 8 patients per incident by design
  (kEmsMaxPatients). Casualties beyond the eighth at the
  scan moment are not treated or counted in that incident.
  Accepted as a capacity limit, in the same class as the
  Traffic Manager's 250-prop registry."* Raising the cap is
  a feature change, not a correction: downstream shapes
  (two medics per unit, two ambulance bunks with the
  vanish-on-third-load pattern at :3540-3560) already assume
  a bounded registry.
- **2D radius — DOCUMENTED ACCEPTANCE**, wording: *"Patient
  candidacy uses the INI's 50 m PatientRadius as a 2D
  distance from the incident anchor; vertical separation is
  not considered. A vertically separated casualty can be
  registered and can stall the incident until its 180 s work
  timeout aborts it cleanly. Accepted: the radius is the
  inherited Better EMS semantics, the failure is bounded and
  reported, and a z-term would change EmsCountCasualties'
  fire composition as well."* Deferral alternative: revisit
  only if a hardware stall is ever actually observed and
  attributed to this filter.

**(f) Hardware observability.** Partial, and not worth a
dedicated row. Staging nine simultaneous casualties is an
artificial scene; the player-omission case could be noticed
opportunistically in a genuine mass-casualty callout during
the weekend EMS rows, and the 2D stall would present only as
a work-timeout abort indistinguishable from other stalls.
Record both as **opportunistic / NOT FORCED** observations on
the existing EMS rows, not as new rows.

---

## 3. I-E — Loader / placement capacity counting (snapshot bullet 2)

**(a) State in the current tree: ALREADY FIXED, by G-02/G-03**
(candidate `a05b3b8f`, signed off 2026-10-28; the triage's
G-02 section describes the pre-fix state). Evidence:

- `TmRegisterPlaced` returns `bool`, `false` at the 250 cap
  with nothing recorded (traffic_manager.cpp:407-408), and
  its header comment states the contract the snapshot bullet
  asks for.
- `TmLoadTick` increments `loadSpawned` **only** on
  successful registration (:874-875); a refusal deletes the
  created object and increments the separate `loadFull`
  counter (:876-890); a create failure counts as
  `loadSkipped` (:891-893). The completion line reports the
  three counts distinctly: "N placed, M skipped (model
  unavailable), K skipped (scene full)" (:810-826).
- `TmPlaceConfirm` checks the registration (:1179-1180); on
  refusal it deletes the prop, releases the model, and
  refuses with "Traffic Manager: scene is full (250 props)"
  (:1181-1194). On success its feed prints the live
  `placedCount` (:1198-1205) — a registry fact, not a claim
  about the attempt.
- The remaining registration callers are likewise checked:
  Close Road (:609-615), checkpoint home ensure (:2050) and
  checkpoint deploy (:2338, with its own `++g_chk.skipped`).

**(b)–(d)** Reachability, impact, and cost were G-02/G-03's
subject and are closed; the capacity-truth behaviour is
already on the weekend sheet (the "188 placed, 62 skipped"
row) under that scope.

**(e) Recommendation — NO ACTION.** Recorded here so the
inventory can honestly say the snapshot bullet is exhausted:
it was fixed before G-14 was ever scoped, and re-inventorying
it as open would double-count G-02/G-03's delivery.

**(f) Hardware observability.** Already covered by the
G-02/G-03 weekend rows; no G-14 row.

---

## 4. I-C — Dispatch counts: half fixed under D-F04, three sites open

**(a) Finding, from source.** All in backup_pursuit.cpp. The
snapshot bullet's class is: a message or log states (or
implies) a dispatched count that was never checked against
the requests' results. `BackupRequestUnit` returns the slot
or `-1`, and refused requests post their own named denial
feeds (`BackupDenyFeed`, :811, called at :838, :858, :868) —
so at every site below, the *per-request* story reaches the
player; what diverges is the summary record.

**Already fixed under the earlier defect tag D-F04** (the
triage headline's "half-fixed"; the fix comments are in the
tree):

| Site | Evidence |
|---|---|
| Panic package (`BackupRequestPackage(true)`) | Counts actual `sent` (:2500-2510); the success line posts only when `sent > 0`; `BackupLog("panic", sent, 0)` logs the actual |
| Auto-panic escalation | Counts the actual dispatch (:2616-2628); line and log post only when the unit really rolled |
| Auto-panic base packages | Counts `sent` across the enabled packages; `BackupLog("autopanic", 0, sent)` logs the actual (:2632-2646) |

One residual at a fixed site, recorded for completeness: the
auto-panic base **feed line** — "Dispatch: AUTO-PANIC -
officer under fire, backup rolling" (:2645) — posts
unconditionally, even when `sent == 0` (every request denied
at a full registry). It carries no numeral, so it is outside
the snapshot's "report requested counts" wording strictly
read, but it asserts rolling when nothing rolled, in the same
family. The escalation branch right above it gates its line
on `sent > 0`; the base branch does not. Classified here as
a **residual nuance of a fixed site**, ruleable with I-C.

**Still open — exactly three sites:**

| # | Site | What is reported | Divergence | Surface |
|---|---|---|---|---|
| C-1 | **Group package** (`BackupRequestPackage(false)`, :2512-2519) | `BackupLog("group", 2, 0)` — the constant requested count | Both `BackupRequestUnit` results (Ambulance, LocalPatrol) are discarded; the log claims 2 whether 0, 1, or 2 units rolled | **Log only** (the branch posts no feed line) |
| C-2 | **Callout auto-dispatch** (`BackupOnCalloutAccepted`, :2796-2804, via `BackupDispatchUnits`, :2793-2796) | Feed "Dispatch: backup rolling (auto-dispatch)" (:2801) + `BackupLog("autodispatch", arch, count)` with the requested count (1 or 2) | `BackupDispatchUnits` is `void` and discards every result; the feed line posts **before** the requests run, so it asserts rolling even when the cap eats all of them | **Feed + log** |
| C-3 | **Dispatch suggestion accept** (`BackupSuggestionAccept`, :2819-2825) | `BackupLog("suggestion", arch, count)` with the requested count | Same discarded-results helper; the suggestion *text* itself ("Patrol Code 3 x2", :2813-2817) is a request description shown before acceptance and is truthful as such — only the post-accept log overclaims | **Log only** |

Checked and **not** sites: the roadblock dispatch line
(:6003) follows a single successful request and carries no
count; the EMS dispatch log (`BackupLog("ems", fireOk ? 1 :
0, known)`, :3416) logs the fire request's actual result;
manual single-unit menu requests report per-unit outcomes
only. The census over every `BackupLog` call in the file
(22 sites) found no other count-reporting dispatch record.

**(b) Reachability.** Each open site needs the registry to
refuse at least one requested unit at dispatch time: the
four-slot ground cap full (the common case — a busy scene
with units already out), or a type-level denial (no staffed
vehicle/officer in the region). C-2 additionally needs
auto-dispatch enabled and an A7/A2 Code-3 callout accepted
in that state. **Frequency: ordinary-play edge** — not a
conjunction of rarities; a full registry during a busy shift
is a normal state, and C-2 is the site a player will meet
first.

**(c) Gameplay impact.** Grade: **misleading, log-weighted.**
C-1 and C-3 falsify only the stations log — the record he
reads back after a session — by a constant or requested
number. C-2 also falsifies the live feed: "backup rolling"
with no unit rolling can send the player into a callout
expecting support that is not coming, until the absence
itself corrects them. No state is corrupted; dispatches
themselves behave identically — only their reporting lies.
This is the same defect family as G-09's (feedback must not
claim what the state doesn't hold), at lower stakes: nothing
durable is promised, only presence.

**(d) Performance/resource cost.** None. Reporting only.

**(e) Recommendation — NARROW FIX (my preference; the ruling
is his).** Price: `src/backup_pursuit.cpp` only, ~15-20
lines across 3-4 hunks, copying the D-F04 pattern the same
file already established: `BackupDispatchUnits` returns the
actual sent count; the group branch counts its two results
and logs the actual; the suggestion log takes the actual;
C-2's feed line posts only when `sent > 0` (with the denials
already telling the refusal story, exactly as the panic
package leaves it). Optional fourth hunk, separately
ruleable: gate the auto-panic base feed line on `sent > 0`
for symmetry with its own escalation branch. Behavioural
risk: **none to dispatch behaviour** — only to what is
announced and logged. Pure seam: none natural (the results
are live dispatch outcomes); the D-F04 sites set the
precedent of counting without a self-test, and none is
proposed here; census 169 unchanged. Documented-acceptance
alternative, if he prefers to close G-14 with no further
backup_pursuit churn: *"Group-package, auto-dispatch, and
suggestion logs record requested rather than dispatched
counts, and the auto-dispatch feed line posts before the
requests run. Per-request denial feeds remain truthful.
Accepted as a reporting inaccuracy."* My reason for
preferring the fix: the pattern, the wording discipline, and
the precedent all exist in the same function family — this
is completing D-F04, not new design.

**(f) Hardware observability.** **Yes, cheaply, as a desk
check** — no dedicated row needed: after any weekend session
with a full registry, the returned stations.txt can be read
against the units actually on scene (the `group` /
`autodispatch` / `suggestion` log lines vs the `request` /
denial lines around them). C-2's feed line is visible in
play if the conjunction occurs naturally. Opportunistic, not
a staged row.

---

## 5. I-D — Close Road during a scene load (provenance: not a snapshot bullet)

**(a) Finding, from source.** `TmCloseRoadPress`
(traffic_manager.cpp:521-578) has **no `g_tm.loading`
check**. It is the odd producer out: `TmSceneSave` refuses
during a load ("a scene is still loading", :658-663, the
G-01 guard) and `TmPlaceStart` refuses during a load
(:1052), while Close Road checks only its own stage, player
readiness, native availability, and an instantaneous cap
headroom test (`placedCount + 4 > kTmMaxPlaced`, :552-555).
What the current tree does with a mid-load press, traced
both directions:

- **Close during load:** stage 1 runs concurrently with
  `TmLoadTick`. Both producers register through the checked
  `TmRegisterPlaced`: the close tick deletes on refusal
  (:609-615), the loader deletes and counts `loadFull`
  (:876-890). **No orphan, no false count, no shared state**
  — `closeStage`/`closeObjs` and the loader's fields are
  disjoint, and `TmLoadCancel` does not touch the closure.
  The G-02/G-03 correction's deferral precedent for the
  pursuit roadblock (`PursuitDeployPlaceProps` waits out
  `g_tm.loading`) is *not* mirrored here, but Close Road
  doesn't need it for integrity: its spawn is a single
  checked burst, not a staged composition.
- **Load during close:** `TmSceneLoad` calls
  `TmClearSet(false)`, which zeroes `closeStage` and deletes
  the barricades as ordinary scene props (:446-449) — by
  design: the header comment (:507-514) makes closure props
  unflagged player props that Clear treats like any
  placement. Consistent, announced by the load's own line.
- **The one rough edge — silent zero-registration:** the
  press-time headroom test is instantaneous. If the registry
  fills between the press and the spawn tick — the in-flight
  load is the most likely filler, but checkpoint deployment
  or pursuit props can do it too — every registration is
  refused and deleted, `closeCount == 0`, and the tick exits
  at :624-626 setting `closeStage = 0` **with no Notify at
  all**. The player heard "closing the road ahead" (:577)
  and then silence: no "road closed," no failure line. The
  timeout exit (:583-588) notifies its failure; this exit —
  reachable without any load — does not. A partial line
  (1-3 of 4) posts "road closed" over a partial closure,
  the best-effort shape G-11's D6 accepted for callouts but
  never ruled on for TM.

**(b) Reachability.** The interaction itself: any Close Road
press during the seconds a scene load runs — **ordinary**
(and harmless, per above). The silent outcome additionally
needs the registry to actually fill during the ≤ 5 s model
wait — a **conjunction** (load + near-cap registry, or
another producer racing the same window); outside a load it
needs the same fill from checkpoint/pursuit producers.

**(c) Gameplay impact.** The interaction: **none** — graded
**tolerated by construction** post-G-02/G-03. The silent
zero-registration exit: **misleading-by-silence, minor** —
the player believes a closure may be deploying; nothing is
deployed, and the next press starts fresh (stage is 0), so
the state self-corrects on the player's next input. No
corruption in either part.

**(d) Performance/resource cost.** None.

**(e) Recommendation — DOCUMENTED ACCEPTANCE for the
interaction; NARROW FIX for the silence (separately
ruleable; both my preferences).** No loading guard should be
added: refusing Close Road during a load would punish a
seconds-long TM state for no integrity gain — the same
reasoning the G-02/G-03 record used to defer, rather than
refuse, the roadblock. Acceptance wording: *"Close Road may
be pressed during a scene load. Both producers register
through the checked path with delete-on-refusal and truthful
counts, so the interaction is tolerated by construction; a
scene load started during a closure clears the closure's
props as ordinary scene props, by design."* The silence fix,
if he wants it: one Notify on the `closeCount == 0` exit
(:624-626) mirroring the timeout exit's wording family —
1 line, same file, naturally bundled with I-A's delivery if
both are authorized (same function). No seam, no test,
census unchanged.

**(f) Hardware observability.** The interaction needs no row
(it is benign by construction). The silent outcome is
observable only inside its conjunction — **NOT FORCED**;
opportunistic notice on the weekend TM rows at most.

---

## 6. Completeness sweep — the G-14 bundle is exhausted

The snapshot's G-14 text was re-read end-to-end against this
inventory. Its five bullets map to I-A, I-E, I-B, I-C, and
the exclusion note below — **nothing in the bullet list is
unaccounted for.** Additional candidate items found during
the sweep, each dispositioned:

- **Auto-panic base feed line posts when `sent == 0`** —
  folded into I-C as the residual nuance of a D-F04-fixed
  site (§4), separately ruleable as an optional fourth hunk.
- **EMS deceased undercount on registry overflow** — folded
  into I-B (§2a): the count increments only on successful
  registration, so the post-report inherits the overflow.
- **`EmsCountCasualties` counts past the 8-cap** — folded
  into I-B (§2a) as an internal divergence with nil practical
  consequence (the fire rule keys on "> 2").
- **Close Road partial line posts "road closed"** — folded
  into I-D (§5a); a best-effort-presentation question, never
  ruled on for TM.
- **The snapshot G-12 text's handle-reuse sentence** — not
  G-14: it belongs to the separately tracked recycled-handle
  persona defect row, as already recorded. Not inventoried.
- **The snapshot coverage table's DLS lamp entry and custody
  transport test** — not G-14 bullets: the lamp question is
  the long-standing separate DLS item, and the transport test
  is G-05's hardware row. Not inventoried.

**Boundary, stated explicitly.** G-14 does **not** include:
the `records_computelink.cpp:72/:114` cast-before-check rider
(his separate review), the recycled-handle persona
inheritance defect, G-07 packages E/F (HOLD, migration
design first), the timer-wrap deferral (accepted limitation),
or the parked E-05 multi-body coroner queue. On the one
apparent conflict: the snapshot's fifth G-14 bullet *mentions*
the parser-hardening / rider territory — but only to record
that those questions "remain outside the currently authorized
Phase 2 patch scope" and that no rider or timer-wrap changes
were made. Read as written, that is an **exclusion note, not
an inventory item**, and it agrees with the boundary above;
it is flagged here rather than silently absorbed, per
instructions. No other snapshot text expands G-14's scope.

---

## 7. Summary — the ruling table

| Item | Substance | Grade | Recommendation | Files if fixed |
|---|---|---|---|---|
| **I-A** | Barricade model request unmatched on timeout + clear-cancel exits | Resource leak, cosmetic-scale | **NARROW FIX** (~3 lines, in-file precedent) or documented acceptance (wording in §1e) | traffic_manager.cpp |
| **I-B1** | Player registered last; silently omitted from a full registry | Misleading-by-omission | **NARROW FIX** (player block before the NPC loop, ~10 lines moved) | backup_pursuit.cpp |
| **I-B2** | 8-patient registry cap (+ deceased undercount rides it) | Capacity limit | **DOCUMENTED ACCEPTANCE** (wording in §2e) | — |
| **I-B3** | 2D-only 50 m patient radius | Bounded mis-inclusion, 180 s backstop | **DOCUMENTED ACCEPTANCE** (wording in §2e) | — |
| **I-C** | 3 open sites report requested dispatch counts (group log; auto-dispatch feed + log; suggestion log) + 1 residual feed nuance | Misleading, log-weighted | **NARROW FIX** (~15-20 lines, the D-F04 pattern) or documented acceptance (wording in §4e) | backup_pursuit.cpp |
| **I-D1** | Close Road pressable during a scene load | Tolerated by construction | **DOCUMENTED ACCEPTANCE** (wording in §5e); no guard | — |
| **I-D2** | Zero-registration close exits silently | Misleading-by-silence, minor | **NARROW FIX** (1 Notify line; bundles with I-A) | traffic_manager.cpp |
| **I-E** | Loader/placement capacity counting | — | **ALREADY FIXED by G-02/G-03** — no action | — |

If every narrow fix above were authorized, the combined
touch set is two files (traffic_manager.cpp for I-A + I-D2,
backup_pursuit.cpp for I-B1 + I-C), each item separately
attributable, no self-test honestly available for any of them
(all four fixes report or release native-side state; the
counting and ordering logic they touch has no factored pure
seam today), census 169 unchanged throughout. No hardware row
is owed by any item: I-A is unobservable, I-B/I-D2 are
opportunistic-only, I-C is a stations.txt desk check.

**State after delivery of this inventory:** no source file
was modified (48-file manifest byte-identical before/after,
re-verified at delivery); the accepted baseline remains
`32b18a73`; implementation of every recommendation above
remains **UNAUTHORIZED** pending his per-item rulings. Once
G-14 is ruled, the remaining gate is the cumulative Switch
acceptance campaign.
