# G-10 Audit — EMS Coroner Cross-Incident Behaviour

**Date:** 2026-10-28. **Order:** StarkillerVv, G-10 audit-first
authorization (2026-10-28): establish the coroner's cross-incident
behaviour, ownership and cleanup rules from the source, and return
the policy question **before** any implementation. **This audit
changes no source.** The `src/` tree was manifest-verified
byte-identical to candidate `b8f3c3b5…` before and after the audit
(48 files). **Evidence baseline:** `docs/GAMEPLAY-AUDIT-TRIAGE.md`
Finding G-10 (CONFIRMED as a source-supported risk) and the
originating audit's G-10 entry; `docs/G04-FIX-REPORT.md` for the
abort landscape. All line citations are to the **current** tree
(`src/backup_pursuit.cpp` unless another file is named).

**Headline:** the coroner hand-off is a **singleton that lives in
the incident struct but is not owned by the incident lifecycle**.
Retention across incident boundaries is deliberate (the in-code
comments say so, §6). The defects the audit substantiates are
narrower than "the body is global": (1) a later incident's clearing
can **overwrite** a still-live hand-off without consulting it,
orphaning the earlier body permanently; (2) the retained body is
**not excluded from a later incident's patient scan**, so it can be
re-registered, re-counted as the later incident's death, and
re-handed to a second coroner chain; (3) the body watch validates
its coroner slot by `used` alone — no type, no serial. Three
policy options are laid out in §7; **the choice is his.**

---

## 1. Coroner state map (his Q1: global or incident-specific?)

Neither, cleanly. Every coroner field sits inside the single EMS
incident struct, but the incident's own reset does not clear them —
they form a hand-off slot that outlives the incident that filled it.

| State | Where | Notes |
|---|---|---|
| `coronerBody` (Ped) | `EmsState` field, backup_pursuit.cpp:3027; struct at :3005, instance `g_ems` at :3034 | The body handed to the coroner chain |
| `coronerSlot` (int32) | :3028 | Raw `g_bk.units[]` slot of the coroner unit. **No serial, no type tag** |
| `coronerBodyAt` (int32) | :3029 | Grant timestamp (game timer); drives the 5-minute watch cap |
| The coroner **unit** | `g_bk.units[coronerSlot]`, generic `BackupUnit` | Dispatched by the generic request path (`BackupRequestUnitAt`, :990-994). It is **never EMS-stamped**: the `u.ems / u.emsRole / u.emsSerial` writes exist only for the ambulance (role 1, :3387-3389) and the fire unit (role 2, :3343-3345). The G-04 ownership gate (`EmsUnitOwned`/`EmsUnitLive`, :3092-3101) therefore never covers it |
| The unit's work point | `u.guardX/Y/Z` + `u.workStage/workAt` on the unit | Set once at arrival from `EmsCoronerBodyPed()` (`BackupOnScene`, :1213-1233) |
| The autopsy report | `g_bk.reportPending / reportAt / reportSeed / reportGender / reportNamed` (BackupState, :288-292) | A **second singleton**, in the Backup state, not the EMS state. Armed at a coroner unit's work end (:1640-1653), delivered in `BackupTick` (:4054-4072) ~40 s later |
| Incident serial | `EmsState.serial` (:3007), from `++g_emsSerial` (:3035, stamped :3373) | Exists (G-04) but is **never** stamped on, or checked against, any coroner state |

The body accessor is `EmsCoronerBodyPed()` (:3109-3114, declared
:344): the retained `g_ems.coronerBody` if it exists, **else the
callout A3 body** (`CalloutRolePed(kCoRoleBody)`). Every generic
service consumer reads the body through this one helper, so the
retained EMS body takes precedence over the callout body
**everywhere, for every service type, until the watch releases
it**.

**Answer to Q1:** ownership is *structurally* incident-resident but
*behaviourally* global-singleton: one body, one slot, one report
can be in flight at a time, none of them is tagged with the
incident that created them, and the incident lifecycle (start /
reset) neither claims nor clears them. Only the body watch
(`EmsTick`) and duty-end teardown (`EmsTeardown`) ever clear them.

---

## 2. Field census (every read/write, classified)

All sites are in `src/backup_pursuit.cpp`. (Tree-wide grep for
`coroner` also hits `backup_tables.h:20,25,41,130` — the
`kBkCoroner` type and its staffing rows; `callouts.cpp:3040-3055`
— the A3 "Log the scene" action, which enters the coroner chain
only by starting an EMS incident via `EmsStartAt`; and
`custody.cpp:1815` — a comment, no state. **No coroner state exists
outside `g_ems` / `g_bk` in this file.**)

### `g_ems.coronerBody`
| Site | Class | What |
|---|---|---|
| :3822 | **grant (write)** | `e.coronerBody = body` in `EmsBeginClearing` |
| :3110-3112 | work (read) | `EmsCoronerBodyPed()` preference |
| :3258 | cleanup (read) | `EmsReleasePatient` skips the entity hand-back for this ped |
| :3278-3280 | cleanup (read) | `EmsTeardown` hands the entity back |
| :3283 | reset (write) | `EmsTeardown` clears it to 0 |
| :3884-3891 | watch (read) | Watch tests it and hands the entity back on release |
| :3895 | watch (write) | Watch clears it to 0 |

### `g_ems.coronerSlot`
| Site | Class | What |
|---|---|---|
| :3823 | **grant (write)** | `e.coronerSlot = slot` |
| :3885-3888 | watch (read) | `slotGone` = out of range **or `!g_bk.units[coronerSlot].used`** — the only validation of the slot anywhere |
| :3284 | reset (write) | `EmsTeardown` sets -1 |
| :3896 | watch (write) | Watch sets -1 |

### `g_ems.coronerBodyAt`
| Site | Class | What |
|---|---|---|
| :3824 | **grant (write)** | `e.coronerBodyAt = now` |
| :3889 | watch (read) | `now - coronerBodyAt > 300000` — the 5-minute cap |
| — | — | **Never cleared** by the watch or by teardown (both clear only body/slot). Inert: every read is gated on `coronerBody != 0`, and the grant re-stamps it |

### The coroner unit's body reads through `EmsCoronerBodyPed()`
| Site | Class | What |
|---|---|---|
| :1216 | work | `BackupOnScene`: **every** non-EMS service unit (ambulance / fire / coroner, `BackupIsServiceType(u.type) && !u.ems`, :1213) takes this body as its work point; a coroner with no body gets the short 6 s "a look, then clears" timer (:1229-1230) |
| :1637 | work | At a coroner unit's work end, the helper is read **live** to arm the autopsy report (persona seed of whatever body the helper returns *at that moment*, :1640-1653) |

### What never touches coroner state
- `EmsResetIncident` (:3261-3275) — writes **no** coroner field.
- `EmsStartAt` (:3356-3411) — writes **no** coroner field; its only
  gate is `if (g_ems.active) return false;` (:3358).
- `EmsDismissIncidentUnits` (G-04, :3872-3877) — ambulance/fire
  slots only, serial-gated; the coroner unit is unreachable by it.

---

## 3. Incident-transition table (his Q2)

| Boundary | `coronerBody` | `coronerSlot` | `coronerBodyAt` | The coroner unit |
|---|---|---|---|---|
| **Grant** — `EmsBeginClearing` (:3801-3830), reached only from phase 1 when all patients resolve (:3985-3988) | **Overwritten** with the first registered deceased patient (:3812-3818, :3822) | **Overwritten** with the new unit's slot (:3823) | **Re-stamped** (:3824) | A **new** unit is requested (`BackupRequestUnitAt(kBkCoroner,…)`, :3819-3820). **No check for an already-live coroner unit or a retained body anywhere in the gate** (the gate is: `e.deceased > 0` + a deceased patient whose ped exists + the request returning a slot, :3810-3824) |
| **Normal completion** — phase-3 exits (hospital arrival :3999-4015, en-route timeout :4016-4024, nothing-transported :4025-4030), each ending in `EmsResetIncident` | Retained | Retained | Retained | Untouched; it lives its generic unit lifecycle (work → self-dismiss at work end, :1663 → Leaving → freed at range by the supervisor, :1737-1741) |
| **`EmsResetIncident`** (all callers) | Retained | Retained | Retained | Untouched. Registered patients are released (:3265-3266), but `EmsReleasePatient` skips the entity hand-back for the coroner body (:3256-3258) — see the wording correction in §5 |
| **The three G-04 abort exits** (ambulance stood down :3905-3914; phase-0 timeout :3916-3929; phase-1 work timeout :3978-3986) | Retained | Retained | Retained | **Not dismissed**: `EmsDismissIncidentUnits` reaches only `ambSlot`/`fireSlot` through the serial gate (:3872-3877), and the coroner unit carries no serial. An aborting incident's *own* grant cannot exist yet (grant is phase-3-entry; aborts are phase ≤ 1) — but a **previous** incident's chain can be fully live at an abort and passes through it undisturbed |
| **Manual dismissal of the coroner unit** (Units page row, :4442; dismiss-all, :4449+) | Retained until the slot is actually **freed** | Retained | Retained | `BackupDismissUnit` (:1235+) puts it in `kBkLeaving`; `used` stays true while it drives off; the supervisor frees the slot at range / 90 s stage clock (:1721-1744, free at :1737-1741; `BackupFreeUnit` clears `used`, :759-789). The watch releases the body on its next pass after the free |
| **Manual coroner request** (Services page, :4423-4432) | Unchanged (a retained body is *adopted* by the manual unit through the helper, :3110-3112) | Unchanged | Unchanged | Refused with "Coroner: already dispatched" if **any** coroner-type unit is `used` (:4425-4430). The guard is on the manual path only — the incident grant has no equivalent |
| **Duty end / player death** — `BackupTeardownAll` (:1328-1355) from `BackupTick` (:4041-4047), calling `EmsTeardown` (:1354) | Handed back if it exists, then **cleared** (:3278-3283) | **Cleared** to -1 (:3284) | **Not cleared** (stale, inert) | Every unit freed first (:1329-1331), then teardown clears the chain. Clean — subject to the `anyActive` corner in Scenario 4 |
| **Body watch release** — top of `EmsTick` (:3884-3898), before the incident gate (:3900) | Handed back, **cleared** (:3890-3895) | **Cleared** to -1 (:3896) | Not cleared (inert) | Untouched by the watch itself |

The watch runs on the Backup supervise cadence (250 ms,
`kBkSuperviseMs` :179; `EmsTick` called at :4086 after the gate at
:4074-4075) and only while `BackupTick` reaches it — on duty,
player ready. Off duty it does not run; teardown is the off-duty
clearing path instead.

---

## 4. Cross-incident scenario traces (his Q3)

### Scenario 1 — Body outlives incident A into incident B (the designed path)
A clears with a death: grant stamps body A / slot / timestamp
(:3822-3824); A posts its report and resets — fields retained.
Coroner unit A drives in, takes body A as its work point at
arrival (:1216), works, arms the autopsy report at work end
(:1640-1653), self-dismisses (:1663), is freed at range
(:1737-1741); the next watch pass hands body A back and clears the
fields (:3890-3896). Meanwhile B starts freely — `EmsStartAt`
gates only on `g_ems.active` (:3358) — and, having no deaths,
never touches the chain. **This trace is safe, and it is the one
the in-code comments describe** (§6). Residual cross-talk inside
it: any *generic* service unit that arrives anywhere while body A
is retained (a manually requested fire truck, a package ambulance)
takes body A as its work point (:1213-1233) — its crew walks to
the corpse; a fire unit's work-end line is unaffected (it does not
read the body), a generic ambulance posts its "patient loaded"
variant line. Cosmetic, but it is the previous incident's body
being worked by an unrelated service.

### Scenario 2 — Second death while the watch is active (the defect trace)
Precondition: body A still retained (unit A en route / working /
Leaving) and incident B's scene is within the candidate envelope
of body A — the scan gathers nearby peds around B's ambulance
driver and merges the live callout scene's peds
(`EmsGatherCandidates`, :3159-3175), then applies the 50 m scene
radius (`kEmsPatientRadius` :2870; test at :3195-3196).
1. **Re-registration.** B's scan (`EmsScanPatients`, :3460-3480)
   tests each candidate with `EmsCandidateAtScene` (:3187-3197).
   Its exclusions are: crew/owned peds, custody entries, animals,
   radius. **There is no exclusion for `g_ems.coronerBody`.**
   `EmsClassifyPed` classes any dead ped `kEmsClsDead`
   (:3133-3134). Body A registers as B's patient. (Intra-incident
   dedup exists — `EmsPatientRegister` refuses a ped already in
   the *current* registry, :2971-2972 — but A's patient entry was
   released at A's reset, so nothing protects B's registry.)
2. **Re-count.** Registration increments **B's** `e.deceased`
   (:3479). B's incident report and its `EV_EMS` journal payload
   (`deceased << 8`, `EmsPostReport`, PushEvent at :3787-3788) count body A a
   second time. **The triage's double-count claim is verified**
   (§5). The same body is also counted a second time in
   `EmsCountCasualties` at any later incident start inside the
   envelope (:3199-3216) — that figure feeds fire composition,
   not the report.
3. **Re-hand or orphan at B's clearing.** B's body pick takes the
   *first* registered deceased (:3812-3818):
   - If that is body A: the grant requests a **second coroner
     unit** (unit A may still be out — the grant has no existence
     check; `BackupFindSlot` is capacity-only, :410-417) and
     re-stamps all three fields to the new unit. A second autopsy
     report for the same persona can be armed (:1640-1653;
     delivery :4054-4072).
   - If that is B's own body: the grant overwrites all three
     fields with body B. **Body A is now referenced nowhere.**
     The watch tracks body B; teardown hands back only the
     current `coronerBody` (:3278-3284). Worse, body A is B's
     registered patient, and at B's reset `EmsReleasePatient`
     hands it back to the engine (`p != g_ems.coronerBody`,
     :3258) **while coroner unit A may still be travelling to it
     or working it** — its arrival work point and work-end report
     read the helper live, so unit A re-homes to body B / the
     callout body, and body A can be engine-recycled under it.
   - In **every** overwrite sub-case, if body A was *not*
     re-registered by B, it is simply orphaned: never handed
     back by any code path — it remains a mission entity (set at
     A's scan, :3472-3473) with no owner, indefinitely.

### Scenario 3 — Coroner unit dismissed mid-operation
The player dismisses unit A (Units page / dismiss-all). The unit
goes `kBkLeaving` (:1254); the watch does **not** release the body
at dismissal — its test is the registry entry's `used` flag
(:3885-3888), which clears only when the supervisor frees the
slot at range or the 90 s stage clock (:1737-1741). The body is
therefore retained for the drive-off interval, then released —
bounded, and exactly the rule the watch's comment states. Two
edges: (a) if the player dismisses unit A and B's clearing grants
before unit A's slot frees, the grant overwrites the fields —
Scenario 2's orphan, with unit A still driving off; (b) **slot
reuse race**: if unit A's slot is freed and re-taken by *any* unit
before the next watch pass (250 ms cadence), `slotGone` reads
false — the watch has no type or serial check to tell the new
tenant from the coroner — and the body is retained until the
5-minute cap (:3889) or that unit's free. Self-healing at the
cap; bounded.

### Scenario 4 — Duty end with a body pending
(a) **Unit still out:** `anyActive` is true (a unit is `used`,
:4032-4036), so going off duty (or dying) runs
`BackupTeardownAll` (:4041-4047): all units freed, then
`EmsTeardown` hands the body back and clears body/slot
(:3276-3285). Clean.
(b) **The corner:** unit A already freed, the watch has not yet
run, and nothing else is active. `coronerBody` alone does **not**
set `anyActive` (:4032-4036 enumerates partner/felony/suggestion/
report/units only), so `BackupTick` returns at the off-duty gate
(:4048-4052) without teardown and without `EmsTick`. The three
fields survive the off-duty period untouched; on the next shift's
first `EmsTick` the watch sees `slotGone` and releases the body
immediately. Retention across the duty boundary in a narrow
window — self-healing, no leak, but the chain is *not* cleared at
duty end in this window, contrary to the tidy picture in (a).

### Scenario 5 — Manual coroner cross-talk (for completeness)
A manual coroner (Services page) is refused only while a coroner
*unit* is used (:4425-4430). If unit A has been freed but body A
is still retained (watch pending), the manual coroner spawns and
— through the helper's preference (:3110-3112) — works body A and
arms body A's autopsy report at its work end. In the reverse
order (manual coroner out first; an EMS incident then clears with
a death), the grant spawns a **second** coroner unit unchecked.
Both units' work ends arm the *same* `g_bk` report singleton
(:1643-1653): the later arming overwrites the earlier seed/time,
so at most one report is delivered per arming window — for
whichever body armed last — unless the first report delivers
before the second arms, in which case two reports fire.

---

## 5. Verdicts on the prior record

**Triage G-10 clauses** (each against the current tree):
- "No standalone global; fields of `g_ems`" — **CONFIRMED**
  (:3027-3029).
- "Old body/slot can remain after the incident becomes inactive"
  — **CONFIRMED** (reset writes no coroner field, :3261-3275).
- "A new incident is not blocked while the chain is active" —
  **CONFIRMED** (:3358).
- "The candidate filter does not exclude the retained body" —
  **CONFIRMED** (:3187-3197).
- "`EmsBeginClearing` can overwrite the body/slot" —
  **CONFIRMED-WITH-CORRECTION** (the triage's own correction
  stands): the overwrite is gated — `deceased > 0`, a registered
  deceased patient whose ped exists, and a successful unit
  request (:3810-3824) — but the gate **never consults the
  existing `coronerBody`/`coronerSlot` value**; when it passes,
  the overwrite is unconditional.
- "Generic service work points consult the global helper" —
  **CONFIRMED** (:1213-1233, :1637).
- "Can re-register the old corpse / spawn a second coroner / make
  another service work on the previous body" — **CONFIRMED** as
  code paths (Scenarios 1, 2, 5), each with its stated
  preconditions; none is reachable in the non-overlapping common
  case.
- "The retained body can be re-registered and re-counted as a
  second incident's death" — **CONFIRMED** (Scenario 2, steps
  1-2: :3460-3480 + :3479; report payload, PushEvent at :3787-3788).

**G-04 report claims** (re-verified as instructed):
- "The abort paths are phase ≤ 1, before any coroner dispatch" —
  **CONFIRMED** for the aborting incident's own grant: the grant
  is reachable only through `EmsBeginClearing`, called only from
  phase 1 on resolved patients (:3985-3988) and itself the
  phase-3 entry; the three abort exits (:3905, :3916, :3978) all
  precede or bypass it. A *previous* incident's chain can be live
  at an abort — and is provably undisturbed by it (no coroner
  field or unit is reachable from `EmsDismissIncidentUnits` or
  `EmsResetIncident`).
- "`EmsResetIncident`'s hands-off treatment of `coronerBody` is
  preserved exactly" — **CONFIRMED** (:3261-3275).
- "The `EmsTick` coroner watch keeps tending a previous
  incident's body independently" — **CONFIRMED**, with the gating
  nuance of §3: the watch runs before the incident gate
  (:3884-3900) but only inside `BackupTick`'s on-duty,
  player-ready, 250 ms-cadence path (gate :4074-4075; `EmsTick` called :4086).
- G-04's parenthetical "the coroner's body keeps its
  registration, by design" — **CONFIRMED-WITH-CORRECTION**:
  `EmsReleasePatient` clears the patient registration
  unconditionally (`pat.used = false`, :3253); what is kept is
  the *entity* — the `SET_PED_AS_NO_LONGER_NEEDED` hand-back is
  skipped (:3256-3258). The body is unregistered as a patient and
  `g_ems.coronerBody` is its only remaining reference. (The same
  imprecision is in the in-code comment at :3256-3257.) No
  behavioural consequence for the G-04 fix.

**Within one incident**, no double-count exists: the scan runs
once per incident, the register dedups by ped (:2971-2972), and
the dies-under-treatment increment fires once per patient as the
entry resolves `Left` (:3610-3628). The double-count is purely
cross-incident.

**Handle-reuse caveat** (bounded note, same class as G-12): if
the engine deletes the retained body and recycles its handle, the
stale `coronerBody` aliases a live ped — the helper's existence
check (:3110-3111) passes and a service can be homed on a living
ped until the watch hands the handle back. No identity check
exists on the coroner path. No evidence this occurs in practice;
recorded so the guarantee is not overstated.

---

## 6. Intent evidence (his Q4) — fact vs inference

**CODE FACT** (in-code comments and design text in the tree):
- Cross-incident retention is **deliberate**: the watch's comment
  reads "runs with no incident too (the hand-off outlives the
  incident): the body releases when its coroner unit's registry
  entry is freed, or after five minutes regardless"
  (:3880-3883).
- Retention until the chain completes is **deliberate**: "The
  coroner's body keeps its registration until the coroner chain
  is done with it (EmsTick watches the slot)" (:3256-3257 —
  wording per the §5 correction).
- The singleton grant is the **stated design**: "The dead go to
  the coroner chain (the shipped B7 service): one coroner unit,
  its body pick homed on the first registered deceased patient"
  (:3806-3808); the EMS design summary says the same
  (:2840-2846). Further bodies in the same incident are released
  unexamined at reset — the documented E-05 remainder
  (`docs/AUDIT-FLAW-REGISTER.md`, E-05: "the clearing/coroner
  flow is a single-body machine… Extending it would require
  queuing bodies and re-dispatching as the slot frees — a
  restructure"). **The multi-body queue is parked by his call and
  is not scoped by any option below.**
- The helper's global preference is **deliberate**: "an
  EMS-registered deceased patient first (the hand-off), else the
  callout A3 body — the shipped behaviour everywhere else"
  (:3106-3108; also :341-344).

**INTENT INFERENCE** (labelled as such; not source-established):
- Whether a later incident's clearing was *intended* to overwrite
  a still-live chain **cannot be established from the source.**
  The grant gate's silence about the existing value is consistent
  with both "serialization was assumed complete by then" and
  "the overlap was not considered". No comment addresses the
  overwrite, the scan's missing exclusion, or the absence of a
  coroner-existence check on the grant (contrast the manual
  path, which has one, :4425-4430).
- The timing usually hides the overlap — a chain's natural life
  (drive-in + 20 s work + drive-off) is shorter than a full
  second incident's respond + work cycle — so the unsafe window
  needs either scene proximity (Scenario 2) or a quick second
  clearing (Scenario 2/3 overwrite). That the window is narrow
  is a fact of the constants; that it was *relied on* is
  inference.

**Answer to Q4:** serialization is deliberate **and** safe in the
non-overlapping case it was designed for. In the overlapping
case it produces incorrect cross-incident cleanup in two
provable ways — the orphaned/never-handed-back body (and its
early hand-back variant under a still-working unit), and the
double-counted death — neither of which any comment sanctions.

---

## 7. Policy options (his Q5) — smallest first, no winner declared

None of these implements the E-05 multi-body queue; none changes
the watch's 5-minute cap or the helper's preference order. All
preserve Scenario 1 (the designed serialization) except where
stated.

### Option 1 — Guard the grant (refuse while a chain is live)
In `EmsBeginClearing`'s grant block, skip the request and the
field writes when `g_ems.coronerBody != 0`. The new incident's
deceased is then simply not handed off — the same silent
no-grant outcome that already occurs when the unit request fails
(slot < 0, :3819-3829) — and is released at reset like any
non-handed-off body.
- **Touch set:** `EmsBeginClearing` only (:3810-3829); optionally
  one log/Notify line in the existing idiom.
- **Preserves:** the watch, the helper, the chain lifecycle, all
  unit behaviour; the live chain is never disturbed.
- **Changes:** a second incident with deaths during a live chain
  gets no coroner (its body is engine-released at reset,
  unexamined — the E-05 remainder outcome, extended to a
  cross-incident case).
- **Does not fix:** scan re-registration / double-count
  (Scenario 2 steps 1-2 — B would count body A and could still
  pick it first, only to have the grant refuse); generic-service
  work-point homing on the retained body; the slot-reuse watch
  race.
- **Risk:** lowest. One gate at one site; failure mode is a
  pre-existing one.

### Option 2 — Serial-tag the chain and gate the seams
Add one field (`coronerSerial`) to `EmsState`, stamped from
`e.serial` at the grant. Then: (a) `EmsCandidateAtScene` / the
scan excludes the retained body while its tag names a *prior*
incident; (b) the watch additionally requires the slot's unit to
be `type == kBkCoroner`; (c) the grant, when overwriting a live
chain, first hands the prior body back (the watch's own release
lines) before re-stamping — no orphan.
- **Touch set:** `EmsState` (:3005-3032, one field),
  `EmsBeginClearing` (:3810-3829), `EmsTick` watch
  (:3884-3898), `EmsCandidateAtScene` or `EmsScanPatients`
  (:3187-3197 / :3460-3480), `EmsTeardown` (:3276-3285, clear
  the tag).
- **Preserves:** a new incident can still get its coroner while
  a prior chain is live; the prior body is handed back
  deterministically at the hand-off moment instead of leaking.
- **Changes:** the prior chain's unit loses its body mid-flight:
  if it has not yet arrived, its arrival work point reads the
  helper and re-homes to the *new* body; if it is already
  working, its work-end report read finds the new body or none
  ("no body at the scene" line). The double-count closes (the
  scan exclusion); the watch race closes (the type check).
- **Risk:** medium. Most sites of the three; the mid-work body
  swap for the prior unit is a visible behaviour change that
  would need a hardware check.

### Option 3 — Ratify serialization; close only the accounting defects
Keep the overwrite and retention exactly as designed. Two narrow
closures: (a) **double-count** — exclude the currently retained
`coronerBody` from patient registration during a scan. No new
state is needed for this: a scan runs in phase 0→1, strictly
before its own incident's grant (phase-3 entry), so any
`coronerBody` visible at scan time belongs to a prior incident by
construction. (b) **orphan** — at the grant, before re-stamping,
hand back a retained prior body (the watch's release lines), so
an overwrite never strands it.
- **Touch set:** `EmsScanPatients` registration loop
  (:3460-3480) or `EmsCandidateAtScene` (:3187-3197), plus
  `EmsBeginClearing` (:3810-3829).
- **Preserves:** full serialization — second-coroner dispatch,
  work-point preference, chain lifecycle — and the designed
  hand-off.
- **Changes:** a prior body is handed back at the *new* grant
  rather than at its own chain's completion (its unit may still
  be en route and then arrives to the new body or none — the
  same sub-case as Option 2(c), without the tag); B no longer
  counts or re-picks A. The slot-reuse watch race and
  generic-service homing remain as designed/accepted.
- **Risk:** low-medium. Two sites; the hand-back-at-grant is the
  only behavioural novelty.

---

## 8. Decision point

The source establishes: retention is intended; the overwrite,
the un-excluded scan, and the `used`-only watch are not addressed
by any intent evidence in the tree. **His choice:**

- **Option 1** if the coroner chain should be strictly serial —
  a live chain is never disturbed, at the price of no coroner
  for an overlapping second incident, and the double-count
  remains open (would need Option 3(a) added to close it).
- **Option 2** if cross-incident correctness should be enforced
  by ownership — every seam gated, at the price of the largest
  touch set and a mid-work body swap for the displaced unit.
- **Option 3** if serialization stands as designed — only the
  two provable accounting defects (double-count, orphaned body)
  close, and the rest of the overlap behaviour is accepted as
  the design's character.

No option is implemented by this audit. Whichever is chosen
becomes its own scoped fix under a separate GO, with the
accumulated candidate (`b8f3c3b5…`) and `FEATURES.md`'s pin
unchanged until the final hardware gate.
