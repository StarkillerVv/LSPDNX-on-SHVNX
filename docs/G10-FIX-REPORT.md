# G-10 FIX REPORT — strict coroner serialization (Option 1 + Option 3(a))

**Scope (his authorization, 2026-10-28):** the G-10 policy
decision — Option 1 (grant guard) + Option 3(a) (cross-incident
body exclusion) — implemented at exactly the two named sites in
`src/backup_pursuit.cpp`, and nothing else. Separate candidate
identity; the stage-22 candidate `b8f3c3b5…` remains its own
attributable baseline and its delivery files are untouched on
disk (verified below). Evidence baseline:
`docs/G10-CORONER-AUDIT.md`.

**His decision (binding, implemented verbatim):** retention of a
body beyond its originating incident is intentional and is
preserved; overwriting an unfinished hand-off and counting the
same body as a death in a second incident are not. Option 2 and
Option 3-as-written were rejected because both can release the
prior body while its coroner unit is still working (the unit's
work-end report reads the body helper live — a body/report
mismatch risk). **No hand-back-on-overlap behaviour is
introduced anywhere by this fix.**

**Candidate (new):**
`83cae20844d0892f1ab36636f0cd88e10da6c26d9eb310084e4947a3e7586dcf`
· 929,792 B · ModuleId `76fbb926760c260962453daaba55750628b465aa`
**Stack:** P1 + P2 + G-01 + G-02 + G-03 + G-04 + G-05 + G-13 +
G-13-sibling + G-13-stage-22 + G-10. **FEATURES.md still pins
`71984a4b…`.** Nothing in this report is hardware-executed;
runtime passage is the weekend run (framing at the end).

---

## Step 1 — The two changes (one file: src/backup_pursuit.cpp)

The full change is **2 diff hunks**, proven mechanically:
reverting the two hunks in a scratch copy reproduces a file
whose SHA-256 is exactly the pre-fix manifest hash
(`06b17a98…`), and `diff -u` between that reconstruction and the
tree shows exactly 2 hunks. Every other region of the file —
including the G-04 abort exits, `EmsDismissIncidentUnits`, the
body watch, and the report machinery — is byte-identical.

### Change 1 — Patient exclusion (the shared candidate filter)

`EmsCandidateAtScene` (post-fix :3177), after the existence
check:

```cpp
    if (!p || !ENTITY::DOES_ENTITY_EXIST(p)) return false;
    // G-10 (2026-10-28 gameplay audit): the retained coroner
    // body is a prior incident's hand-off, never this one's
    // patient. This filter is the one both consumers share —
    // EmsScanPatients (registration + the deceased increment)
    // and EmsCountCasualties (fire composition) — so excluding
    // the handle here keeps the body out of both.
    if (g_ems.coronerBody && p == g_ems.coronerBody)
        return false;
```

The exclusion keys on the ped handle equalling the retained
`g_ems.coronerBody` — nothing else. The crew/owned, animal and
radius exclusions below it are untouched, as is the
intra-incident dedup in `EmsPatientRegister`.

**Shared-filter determination (the casualty count is covered
by this one site — evidence, not assertion):**
`EmsCandidateAtScene` has exactly two callers in the whole tree
(tree-wide grep): `EmsScanPatients` (post-fix :3470) and
`EmsCountCasualties` (post-fix :3209). In `EmsScanPatients` the
filter is consulted **before** `EmsClassifyPed` and before
`EmsPatientRegister` / the `++e.deceased` increment (:3483) —
so the retained body can no longer be registered, classified
or counted by a later incident's scan. In `EmsCountCasualties`
the same filter precedes its `EmsClassifyPed(p) >= 0` count —
and that function has exactly one caller, `EmsStartAt`'s fire
composition (post-fix :3401). Both consumers are therefore
covered by the one named site; **no third site was needed and
none was added.** (No remainder to flag.)

### Change 2 — Grant guard (EmsBeginClearing)

`EmsBeginClearing` (post-fix :3809); the grant gate (post-fix
:3824):

```cpp
    // The dead go to the coroner chain (the shipped B7
    // service): one coroner unit, its body pick homed on the
    // first registered deceased patient. G-10 (2026-10-28
    // gameplay audit): strict serialization — while a prior
    // incident's hand-off is still retained (coronerBody != 0)
    // there is no new grant: this incident's deceased is
    // released at reset like any non-handed-off body, the
    // same silent no-grant outcome as a failed unit request
    // below. The guard opens again only when the body watch
    // clears coronerBody under its own rules.
    if (e.deceased > 0 && e.coronerBody == 0) {
```

(`e` is `g_ems` in this function, so `e.coronerBody` is the
retained hand-off field.) Inside the gate, the body pick, the
unit request and the three field writes are byte-identical to
pre-fix. When the guard refuses, the clearing proceeds exactly
as a no-grant clearing does today: the ambulance departure
programming below the block runs unchanged, and the incident's
deceased is released at `EmsResetIncident` like any
non-handed-off body (`EmsReleasePatient` hands it back — it is
not `g_ems.coronerBody`).

**Silence, matched exactly:** the only `Notify` in the grant
block is the success line, `"EMS: deceased left for the
coroner"` (post-fix :3840), posted only after a granted slot.
Both pre-existing no-grant outcomes — no deceased patient found
(`body == 0`) and unit request failed (`slot < 0`) — post
**nothing**. The guard's refusal therefore also posts nothing.
No new Notify was added.

---

## Step 2 — Preserved behaviour (explicitly untouched)

- **The body watch, including how the grant guard releases.**
  The guard is keyed on the live value of `coronerBody`; it
  re-opens when, and only when, the body watch clears that
  field **under the watch's existing conditions** — its slot's
  registry entry freed (`slotGone`), or the five-minute cap
  (`now - g_ems.coronerBodyAt > 300000`, post-fix :3904, in
  `EmsTick` :3893). This fix introduces **no separate timer**,
  and it does **not** reset, re-stamp or otherwise touch
  `coronerBodyAt` or the watch's timing; the only grant-time
  write to `coronerBodyAt` remains the pre-existing stamp on a
  successful grant. Scenario row (d) below holds *because* of
  this: the guard opens through the watch's own release, not
  through any new mechanism in this fix.
- The watch's `used`-only slot validation — unchanged (see the
  recorded-not-fixed list).
- The coroner unit lifecycle (generic dispatch, arrival work
  point, work, self-dismiss, supervisor free) — unchanged.
- Autopsy report handling — the `g_bk` report singleton's
  arming at work end and delivery in `BackupTick` — unchanged.
- `EmsCoronerBodyPed()`'s preference (retained EMS body first,
  else the callout A3 body) and every generic service
  work-point read through it — unchanged.
- **All G-04 behaviour** — the serial-gated
  `EmsDismissIncidentUnits`, the three abort exits and their
  Notify lines (`"EMS: response timed out - scene released"`
  :3935, `"EMS: work timed out - scene released"` :3994) —
  byte-identical; none of it lies in either hunk (2-hunk proof
  above).
- The manual coroner path (Services page) and its
  `"Coroner: already dispatched"` existence guard — unchanged.
- No serial field was added; no unit is dismissed
  automatically; no body is handed back on overlap; no E-05
  queue machinery exists or was added.

## Recorded findings NOT addressed by this fix (not claimed fixed)

- **Slot-reuse watch race** (audit §4 Scenario 3b): the watch
  validates `coronerSlot` by `used` alone — no type, no serial —
  so a freed-and-retaken slot can hold the body until the
  5-minute cap. Recorded; deliberately left as-is under his
  scope.
- **Generic-service homing** (audit Scenario 1 residual): any
  arriving generic service unit takes the retained body as its
  work point via the helper. Deliberate per the in-code
  comments; preserved.
- **Off-duty corner** (audit Scenario 4b): `coronerBody` alone
  does not set `anyActive`, so in a narrow window the chain
  crosses an off-duty boundary and releases on the next shift's
  first `EmsTick`. Self-healing; unchanged.
- **Manual-vs-incident double dispatch** (audit Scenario 5,
  reverse order): the manual path never stamps `coronerBody`,
  so an incident grant can still dispatch while a *manual*
  coroner unit is out (and the two work ends share the `g_bk`
  report singleton). The authorized guard keys on the retained
  hand-off field only; this cross-path case is recorded, not
  fixed.
- **Handle-reuse caveat** (audit §5): a stale `coronerBody`
  handle recycled by the engine aliases whatever ped now holds
  it; the new exclusion inherits this — it would exclude that
  handle from a scan while the stale value stands. No identity
  check exists on the coroner path; no evidence this occurs in
  practice.

## Accepted limitation (his words, documented — not a regression)

A second incident with a genuine death may receive **no
coroner** while the first hand-off is active. That is the price
of strict serialization: the live chain is never disturbed, and
the second incident's deceased is released at reset unexamined
— the same outcome the E-05 remainder already documents for
further bodies within one incident.

---

## Step 3 — Scenario audit (his acceptance table + (f)/(g))

| # | Scenario | Result after the fix |
|---|---|---|
| (a) | A's coroner chain active; incident B has a death | A's chain is **intact**: B's clearing reaches the grant gate with `coronerBody != 0` and skips it — no unit request, no field writes. A's body, slot and timestamp are never consulted for overwrite because the overwrite no longer exists on this path |
| (b) | B scans A's retained body | The shared filter excludes the handle **before** classification: body A is not registered as B's patient, B's `e.deceased` is not incremented for it, and B's `EV_EMS` report payload cannot count it. It is likewise absent from `EmsCountCasualties`, so it no longer inflates B's fire composition either |
| (c) | A's coroner completes normally | **Unchanged path**: unit works, self-dismisses, is freed at range; the next watch pass hands body A back and clears `coronerBody`/`coronerSlot`. Neither hunk touches this flow |
| (d) | B starts after A's body is released | B may dispatch its own coroner normally. The guard is keyed on the **live value**, not a latch: it opens because the watch cleared `coronerBody` under its existing conditions (slot freed, or the 300000 ms cap — see Preserved behaviour). No state from this fix needs resetting for B's grant to proceed |
| (e) | G-04 phase-0/1 abort | Serial-gated ambulance/fire cleanup **unchanged** — byte-evidence: the whole file's diff is the 2 hunks above (reconstruction hashes to the pre-fix `06b17a98…`); the abort exits, `EmsDismissIncidentUnits` and both timeout Notify lines lie outside both hunks |
| (f) | B's OWN body while A's chain is active | Registered and counted **normally** — the exclusion is handle-exact (`p == g_ems.coronerBody`), so B's own deceased passes the filter, classifies and increments as before. B simply receives no grant at its clearing — the accepted limitation, not an accounting error |
| (g) | Manual coroner request while a chain is retained but its unit freed | **Unchanged behaviour** (recorded cross-talk, not fixed): the manual path's own guard tests coroner-*unit* use only, so the request can proceed, and the manual unit adopts the retained body through `EmsCoronerBodyPed()` exactly as pre-fix |

---

## Step 4 — Self-test decision (honesty label: none added)

**No check added; census delta 0 (167 → 167**: Check 9 /
Check1 10 / Check2 148, recounted with
`.campaign/split/census.py`; **passed=8 preserved** by
construction — `selftest.cpp` is byte-identical per the
manifest).

Reasoning: both changed sites act on live state and live
natives — the filter calls `DOES_ENTITY_EXIST` /
`GET_ENTITY_COORDS`, and the grant gate sits inside a function
that requests units and reads entity coordinates. Neither
changed predicate exists as a pure function to exercise: the
filter test is a handle comparison against live `g_ems` state,
and the grant guard is one conjunct in `EmsBeginClearing`'s
live control flow. A boot check would have to write `g_ems`
(mutating live state) or call the functions over live entities
— both outside the framework's provably-side-effect-free
standard. (`EmsPatientRegister` does have a pure exercise
elsewhere in this file, but this fix does not change that
function, and it covers neither changed site; it is not
re-claimed here.) The two sites' runtime passage is
hardware-side (Step 6).

---

## Step 5 — Build + verify

- **Touched files: exactly 1** — `src/backup_pursuit.cpp`
  (`06b17a98…` → `56845d43…`). 48-file `src/` manifest
  before/after: the other **47 byte-identical** (including
  `selftest.cpp`, `custody.cpp`, `callouts.cpp`).
- **Incremental** `./build-inc.sh`: exactly **1 unit**
  recompiled (backup_pursuit.cpp; no header touched, no
  fan-out), relinked. **Clean** `./build.sh`: full rebuild.
  The two artifacts are **byte-identical** (`cmp` direct).
- **Identity:** SHA-256
  `83cae20844d0892f1ab36636f0cd88e10da6c26d9eb310084e4947a3e7586dcf`
  · size **929,792 B** (unchanged from the baseline — the
  change fits the same page) · ModuleId
  `76fbb926760c260962453daaba55750628b465aa`.
- **Audits:** fingerprint audit **5/5**, signature audit PASS,
  NRO post-checks PASS — on both runs.
- **TASK_ARREST_PED census: 0** (tree-wide grep).
- **Tests NRO restored** after the clean build:
  `build/tests/lspdnx-drawsoff-cr03.nro` back at `82d2bda5…`.
- **Baseline retained:** `~/workspace/lspdnx-b8f3c3b5.nro`
  re-hashed after delivery prep — still
  `b8f3c3b546a1a9b3f6847645cc960435e9b3b866a30e9340f1ac17a4dc91bb4a`.
  Untouched.
- **Delivery files:** candidate at
  `~/workspace/lspdnx-83cae208.nro` (SHA verified on disk
  against the build output); source tree at
  `~/workspace/lspdnx-src-83cae208.zip` (66 files,
  integrity-tested; its `backup_pursuit.cpp` hash-verified
  against the tree, `56845d43…`).

Nothing runtime is claimed by any line above.

---

## Step 6 — Hardware steps (weekend run; mapped to his acceptance table)

1. **Boot:** self-test `passed=8`, counted total **167**; the
   two disclosed TM refusal lines (G-01/G-03 probes) as before;
   this fix posts **no** boot line and **no** new feed line at
   any point (the guard's refusal is silent by design).
2. **Overlap — no second grant, no double count (rows a/b):**
   run an EMS incident with a death so a coroner is dispatched
   (feed: "EMS: deceased left for the coroner"). While that
   coroner is still en route or working, start a second EMS
   incident **near the first body** with a death of its own.
   Expected: the second incident's report/journal counts only
   its own death (the first body is not in its count); at its
   clearing there is **no** second "deceased left for the
   coroner" line and no second coroner unit — the first chain
   continues undisturbed and completes.
3. **Normal completion + watch release (row c):** let the
   first coroner finish (work, drive-off). The body is released
   by the watch as before — no behaviour change to observe
   beyond the chain completing exactly as it did pre-fix.
4. **Guard re-opens (row d):** after step 3, run a third EMS
   incident with a death → it dispatches its own coroner
   normally ("EMS: deceased left for the coroner" posts).
5. **G-04 spot-check (row e):** trigger a phase-0 or phase-1
   EMS abort (e.g. let a response time out) → the
   serial-gated ambulance/fire dismissal and the timeout feed
   lines behave exactly as in the G-04 build.
6. **Own-body accounting (row f):** in step 2's second
   incident, confirm its own death *was* registered and counted
   in its report (only the grant is withheld — the accepted
   limitation).

Standing caveat, as before: any scenario that cannot be staged
in reasonable attempts is recorded **untested, not passed**.
(The overlap in step 2 needs the second scene inside the first
body's ~50 m scan envelope while the first chain is still live
— the chain's natural life is short, so this may take staging
patience; if it cannot be arranged, rows (a)/(b) are exactly
such untested items and the source record stands on its own.)

---

## Stacking note + weekend framing

The accumulated candidate is now **P1 + P2 + G-01 + G-02 +
G-03 + G-04 + G-05 + G-13 + G-13-sibling + G-13-stage-22 +
G-10** at `83cae208…`. **FEATURES.md remains pinned to
`71984a4b…`** — promotion happens only on a full pass of the
weekend hardware acceptance, which is the final gate for the
whole stack. Next on his order after this scope's review:
G-06 + G-07, jointly (persona slot lifetime and identity
collisions) — not started here.
