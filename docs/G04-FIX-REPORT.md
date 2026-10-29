# G-04 Fix Report — EMS Stranded-Unit Cleanup

**Date:** 2026-10-28. **Order:** StarkillerVv, explicit GO on G-04 only
(2026-10-28), governed by his 7-step execution plan: audit the lifecycle
first, define the safe recovery point from the source evidence, then the
smallest fix. **Evidence baseline:** `docs/GAMEPLAY-AUDIT-TRIAGE.md`,
Finding G-04 (CONFIRMED — both 180 s timeout paths and the
ambulance-stood-down path call `EmsResetIncident`, which clears the
incident's slot references without dismissing the still-live `u.ems`
units; no cap eviction exists, so a stranded unit blocks one of 4 ground
slots until manual dismissal or duty end).

**Scope executed:** exactly G-04. Excluded per his boundaries and left
untouched: automatic cap eviction (none added), G-05 custody-transport
unwind, G-13 arrest routing, the G-14 `EmsScanPatients` items, and G-10
coroner ownership (the abort paths are phase ≤ 1, before any coroner
dispatch; `EmsResetIncident`'s hands-off treatment of `coronerBody` is
preserved exactly — the `EmsTick` coroner watch keeps tending a previous
incident's body independently, as before).

**New candidate:** NRO SHA-256
`3e9ccaf52b3a8a22594d7c4cb277b6b97ad88056813d5fd0d013af7a8f3102ba`,
925,696 B, ModuleId `5d62a793449bbfee90216e0e27146c81a816bfc0`.
The hash moved off `a05b3b8f…` deliberately — this is a behaviour fix,
not a refactor. `FEATURES.md` was NOT touched (it still pins
`71984a4b…`).

**Stacking note:** this NRO stacks on the `a05b3b8f…` tree and contains
all fixes so far: Phase 1 (non-destructive self-test), Phase 2
(defensive validation), G-01 (scene-save guard), G-02, G-03 (+ its
correction), and G-04. Per StarkillerVv's 2026-10-28 plan, the weekend
run is the final acceptance gate for the **accumulated** candidate —
this stack is on that path, and promotion remains blocked until the
acceptance checks pass against it.

---

## Step 1 — Lifecycle audit (what the source actually does)

All line numbers in this section are the pre-fix tree (the code as
audited; the fix's own lines are cited post-fix in Step 3).

### The registry and the ground cap

Backup units live in `g_bk.units[5]` (`backup_pursuit.cpp:249`):
slots 0..3 are ground, slot 4 is the single air slot
(`kBkGroundCap = 4`, `kBkSlotCount = 5`, :176-177). Allocation is
`BackupFindSlot` (:410-417): the first `!used` ground slot, or -1 at
cap — there is **no eviction anywhere**; a request at cap is denied
with "at capacity (4 ground) - dismiss one first"
(`BackupRequestUnitImpl`, :843-852). Unit states (:180-185):
`kBkLoading` (models streaming), `kBkEnroute`, `kBkOnScene`,
`kBkLeaving` (dismissed: driving off), `kBkAirborne`.

### Dispatch and the ownership stamp

`EmsStartAt` (:3344) requests the ambulance via
`BackupRequestUnitAt(kBkAmbulance, …)`; on success it sets
`e.active = true`, **`e.serial = ++g_emsSerial`** (:3359), `phase = 0`,
`ambSlot = slot`, and stamps the unit: `u.ems = true`,
`u.emsRole = 1`, **`u.emsSerial = e.serial`**,
`u.releaseFar = 200.0f` (:3379-3384). `EmsSendFire` (:3325) does the
same for the fire unit (`emsRole = 2`, `e.fireSlot`). The `BackupUnit`
fields are declared at :241-243 with the design note: *"this unit is
fielded by an EMS incident and the incident machine owns its crew on
scene."*

**Ownership rule as found:** a unit belongs to the incident iff
`EmsUnitLive(slot, role)` holds (:3083-3088): slot in range,
`u.used && u.ems && u.emsRole == role && u.emsSerial == g_ems.serial`.
The incident serial is a per-incident token from a monotonically
increasing counter (`g_emsSerial`, :3036), stamped at dispatch and
nowhere else. This predicate is already the gate used by the
stood-down check, the phase-3 exits, and `EmsCollectMedics`
(serial-gated scan, :3482).

### Arrival and patient handling

The supervisor (`BackupSuperviseUnit`, :1432) drives units:
Loading → spawn when models land (or feed + `BackupFreeUnit` at the
staging deadline); Enroute → park-point drive (EMS units use the
banded response-speed model), arrival → `BackupDeployUnit`. At deploy
time an `ems` unit is **never given a generic work timer** — the
service work block is gated `BackupIsServiceType(u.type) && !u.ems`
(:1213-1215). On scene, the supervisor's service branch hits
`if (u.ems) break;` (:1608-1614): *"the incident machine drives this
crew"* — the generic service-work timer whose expiry self-dismisses
ordinary service units (:1626, :1662) never runs for an EMS unit. The
only pre-break exit in that branch is whole-crew death (:1604-1606 →
`BackupFreeUnit`).

The incident machine (`EmsTick`, :3844, 500 ms cadence) drives the
crews instead: phase 0 waits for `EmsUnitDeployed(ambSlot, 1)`, then
scans/registers patients (`EmsScanPatients`), creates the speed zone,
and enters phase 1. Phase 1 runs `EmsWorkBeat` (medic assignment,
treatment, loading — a loaded patient's ped is seated in the
ambulance and handed to the game, `pat.ped = 0`, `EmsLoadPatient`
:3514). When `EmsPatientsResolved` holds, `EmsBeginClearing` (:3796)
opens phase 3: it sets each unit's departure (`departMode` 1 =
hospital run / 2 = return pace, `releaseFar` 200) and calls
**`BackupDismissUnit(slot, false)`** on the ambulance (:3834) and,
`EmsUnitLive`-checked, on the fire unit (:3836-3841). Phase 3 then
frees the ambulance on hospital arrival (:3948-3955) or on the
300 s en-route timeout (:3956-3962), or — with nothing transported —
just reports and resets (:3963-3968); departures release on their own
Leaving rules at 200 m.

### The dismissal machinery the fix reuses

`BackupDismissUnit(slot, announce)` (:1234) is the registry's normal
exit: it early-returns on `!u.used || u.state == kBkLeaving` (so it is
idempotent), silences the siren, and sets `state = kBkLeaving`. The
supervisor's Leaving branch then resolves the unit from **every**
state it can be dismissed in:

- *Loading* (vehicle not yet spawned): `!u.veh` →
  `BackupFreeUnit` on the next beat — slot freed, model requests
  released by the free.
- *Enroute*: crew already seated; boarding completes immediately;
  the unit drives off and `BackupFreeUnit` fires at `releaseFar`
  (200 m for EMS units) or `stageAt + 90000`.
- *OnScene*: crew boards via `TASK_ENTER_VEHICLE` with the 5 s warp
  fallback, then as Enroute.
- The `departMode == 1 && !depArrived` exemption from range/clock
  release applies only to the hospital run — a state the abort
  paths never set (departure modes are written only by
  `EmsBeginClearing`), so abort-dismissed units always release on
  range/clock.

`BackupFreeUnit` (:759) is the immediate release: blip removed, crew
peds tasked-clear and handed back, vehicle and both models released,
slot struct zeroed; it early-returns on `!u.used`. Manual dismissal
(menu p.21, :4390-4403) calls `BackupDismissUnit` with no `ems`
guard — it catches stranded units, but only if the player thinks of
it. `BackupTeardownAll` (:1328) frees **every** unit, then
`EmsTeardown` (:1354) — the only automatic backstop, and it fires
only at off-duty / player death (`BackupTick`, :3990-3994).

### The three abort exits — what stranding leaves held

`EmsResetIncident` (:3248-3261) removes the speed zone, releases the
registered patients (`EmsReleasePatient` — the coroner's body keeps
its registration, by design), and clears incident scalars:
`active`, `phase`, `ambSlot = fireSlot = -1`, fire flags, counters.
It does **not** touch `e.serial`, any unit, or the coroner fields.
Its 7 call sites classify as: teardown (safe — units freed first),
three phase-3 exits (safe — units freed or dismissed first), normal
clearing is *not* a reset caller (it dismisses, then phase 3 resets),
and the three abort exits below — the defect, exactly as triaged:

1. **Ambulance stood down** (:3870-3875): `phase <= 1 &&
   !EmsUnitLive(ambSlot, 1)` → Notify + log + bare reset. The
   ambulance is gone by construction (freed, or its slot
   re-dispatched); a live **fire unit is never checked**.
2. **Phase-0 response timeout** (:3877-3880): `now - phaseAt >
   180000` → bare reset, **silent** (no Notify, no log). Both units
   strand (ambulance Loading/Enroute or already self-dismissed into
   Leaving by the supervisor's own reach-failure path; fire unit in
   any dispatched state).
3. **Phase-1 work timeout** (:3933-3935, `kEmsWorkTimeoutMs =
   180000`): bare reset, silent — its own comment admitted *"nothing
   freed or reported beyond what that reset does."* Both units
   strand OnScene, mid-work.

After any of the three, the held resources are:

| Resource | State after a bare reset |
|---|---|
| Ground slot (0..3) | `used` forever — `BackupFindSlot` never returns it; at cap every new ground dispatch is denied for the rest of the shift |
| Unit struct | state frozen (OnScene / Enroute / Loading), `ems = true`, role + serial intact — the serial still equals `g_ems.serial` until the *next* incident increments it, but nothing will ever query that slot again (`ambSlot/fireSlot` are -1) |
| Crew peds | driver (+ pax) keep their last tasks at the scene; medics frozen mid-registry (`pat.medic` links die with the patient release, the peds do not move) |
| Vehicle | parked at the scene, mission-held; its unit blip stays on the map (blips are removed only in `BackupFreeUnit`) |
| Models | `vehModel` / `pedModel` requests held (released only in `BackupFreeUnit`) |
| Departure fields | `departMode 0`, `releaseFar 200` — dead values: the state never becomes Leaving, so no release rule ever evaluates them |
| Incident side | `active = false` → `EmsTick` returns at the top; patients released, zone removed — the incident forgets the units entirely |

## Step 2 — The safe recovery point, and the ownership identity

**Recovery point:** the three abort exits themselves, immediately
before `EmsResetIncident()` — the last moment the incident still
knows its slot numbers. Not the timeouts alone: the stood-down exit
is an abort of the same shape (incident ending with a live unit it
owns), and the audit confirmed it strands the fire unit. No other
point qualifies: a supervisor-side sweep would have to guess which
`ems` units are orphaned (a unit between `EmsStartAt`'s stamp and
the incident's first tick is legitimately owned-but-unqueried), and
cap eviction was explicitly excluded by the order.

**Ownership identity:** the incident **serial** — the token the code
already stamps at dispatch (`u.emsSerial = e.serial` in `EmsStartAt`
/ `EmsSendFire`, from `++g_emsSerial`) and already gates on in
`EmsUnitLive`. **No new state field was needed or added.** Before
releasing anything, the cleanup re-checks `EmsUnitLive(slot, role)`
at the abort moment, so:

- a unit freed and re-dispatched under a newer serial fails the
  check and is never touched;
- a slot since taken by a non-EMS unit (patrol etc.) fails the
  `u.ems` term;
- a unit already `kBkLeaving` (supervisor reach-failure dismissal,
  manual dismissal) makes `BackupDismissUnit` a no-op;
- after the reset, the incident's slots read -1, so a repeated
  cleanup selects nothing — the cleanup is idempotent by
  construction, and both primitives it composes (`BackupDismissUnit`,
  and `BackupFreeUnit` downstream) carry their own `used`/state
  guards against double-release.

## Step 3 — The fix (smallest change at the confirmed paths)

Three files changed. In `src/backup_pursuit.cpp`:

**(a) The ownership gate, extracted pure** (post-fix :3092-3101).
`EmsUnitLive`'s body moves verbatim — same operand order, same
checks — into `EmsUnitOwned(const BackupUnit* units, int32_t slot,
int32_t role, int32_t serial)`, parameterized on the registry array
and serial exactly as `BackupFindSlot` is; `EmsUnitLive` becomes the
one-line runtime binding. This is the tree's own dry-run pattern
("the runtime passes g_bk.units; the self-test passes a local
array"), and it exists so the gate the cleanup depends on is
provable without live entities (Step 5). Behaviour of every
existing `EmsUnitLive` caller is identical.

**(b) One shared abort helper** (post-fix :3857-3881):

```cpp
void EmsDismissIncidentUnits() {
    if (EmsUnitLive(g_ems.ambSlot, 1))
        BackupDismissUnit(g_ems.ambSlot, false);
    if (EmsUnitLive(g_ems.fireSlot, 2))
        BackupDismissUnit(g_ems.fireSlot, false);
}
```

This is `EmsBeginClearing`'s dismissal pattern, minus the departure
programming (an abort has no hospital run to preserve; the units
take the stock Leaving release at their dispatch-time
`releaseFar = 200`).

**(c) The three abort exits** (before → after):

*Stood down* (:3903-3913) — reporting unchanged; the helper is
inserted between the log and the reset:

```cpp
    if (e.phase <= 1 && !EmsUnitLive(e.ambSlot, 1)) {
        Notify("EMS: ambulance stood down - scene released");
        BackupLog("emsabort", e.phase, 0);
        EmsDismissIncidentUnits();          // G-04: the fire unit
        EmsResetIncident();
        return;
    }
```

(The ambulance itself fails `EmsUnitLive` here by construction —
that is the trigger — so the helper's ambulance call selects
nothing; the fire call is the operative one.)

*Phase-0 response timeout* (:3915-3926) — was a silent bare reset:

```cpp
        if (now - e.phaseAt > 180000) {
            Notify("EMS: response timed out - scene released");
            BackupLog("emsabort", e.phase, 1);
            EmsDismissIncidentUnits();
            EmsResetIncident();
            return;
        }
```

*Phase-1 work timeout* (:3971-3986) — was a silent bare reset whose
comment admitted it; the comment now describes the abort exit, and
the body matches phase 0's with its own line:

```cpp
        if (now - e.phaseAt > kEmsWorkTimeoutMs) {
            Notify("EMS: work timed out - scene released");
            BackupLog("emsabort", e.phase, 1);
            EmsDismissIncidentUnits();
            EmsResetIncident();
            return;
        }
```

The two Notify lines mirror the stood-down line's shape ("EMS: …
- scene released") — the EMS feed family already in use
("EMS: ambulance stood down - scene released", "EMS: on scene",
"EMS: no ambulance available"). The log keeps the existing
`emsabort` tag; the third word distinguishes the cause
(0 = stood down, as today; 1 = timeout, new). No message anywhere
else was reworded.

**What dismissal does to a phase-1 scene, precisely:** patients in
Wait/Treat/Load states are released by the reset's existing
`EmsReleasePatient` loop, unchanged; a Loaded patient's ped was
already handed to the game at load time (`pat.ped = 0`), so the
departing ambulance carries no tracked patient reference; medics
mid-treatment receive the same boarding transition a manual
dismissal or `EmsBeginClearing` issues today. Nothing about
treatment, transport, or the hospital run is altered — those paths
are byte-identical (Step 4).

In `src/core.h`: one declaration, `bool EmsAbortSelfTest();`,
beside the other EMS self-tests (:95). In `src/selftest.cpp`: one
`Check2` call in stage 3 (:2070-2078). Nothing else — see the
manifest gate below.

## Step 4 — Exit-path audit (after the change)

Every path that ends an incident or removes a unit, checked for
registry consistency and double-release safety:

| # | Exit path | Units' fate | Consistent? |
|---|---|---|---|
| 1 | Normal clearing (`EmsBeginClearing`) | amb + fire dismissed with departure programming | unchanged — the pattern the helper mirrors |
| 2 | Phase 3, hospital arrival | `BackupFreeUnit(ambSlot)`, then reset | unchanged; helper not called |
| 3 | Phase 3, en-route timeout (300 s) | `BackupFreeUnit` if `EmsUnitLive`, report, reset | unchanged |
| 4 | Phase 3, nothing transported | departures already issued at clearing; report, reset | unchanged |
| 5 | **Stood down (phase ≤ 1)** | ambulance gone by construction; **fire now dismissed (serial-checked) before reset** | **fixed** |
| 6 | **Phase-0 timeout** | **both units dismissed (serial-checked), failure reported, then reset** | **fixed** |
| 7 | **Phase-1 work timeout** | **both units dismissed (serial-checked), failure reported, then reset; patients released by the reset's existing loop** | **fixed** |
| 8 | Fire stood down en route (ambulance on scene, phase 0) | `BackupDismissUnit(fireSlot)` + `fireSlot = -1` in the phase-0 body | unchanged; a later abort's helper call on `fireSlot = -1` selects nothing |
| 9 | Manual dismissal (menu p.21, single / all) | `BackupDismissUnit` directly, no `ems` guard | unchanged; a dismissed ambulance later triggers path 5 (once freed) or 6/7 (if still Leaving at a timeout, the helper's call no-ops on `state == kBkLeaving`) — no double-dismiss is possible |
| 10 | Crew death (supervisor, OnScene) | `BackupFreeUnit` when the whole crew is down | unchanged; an ambulance freed this way triggers path 5 next `EmsTick`, which now also releases the fire unit |
| 11 | Duty end / player death (`BackupTeardownAll`) | every unit `BackupFreeUnit`'d first, then `EmsTeardown` → reset | unchanged; helper not involved, nothing left for it to select |
| 12 | Supervisor staging / reach failures | Loading deadline → feed + free; Enroute reach failure → feed + dismiss | unchanged; both compose safely with paths 5-7 as shown above |

Double-release safety rests on three independent guards, all
pre-existing: `BackupDismissUnit` returns on `!used || Leaving`;
`BackupFreeUnit` returns on `!used` and zeroes the slot;
`EmsUnitOwned` refuses out-of-range, unused, non-EMS, wrong-role,
and wrong-serial slots. The helper adds no fourth mechanism and
removes none.

## Step 5 — Self-test (with honesty labels)

**Shipped: one check** (+1 `Check2`, stage 3, beside the other EMS
dry runs). `EmsAbortSelfTest()` (post-fix backup_pursuit.cpp:4830)
runs the ownership gate over a **local** `BackupUnit` array — no
natives, no live state, no feed output — and proves the selection
the abort cleanup is allowed to make:

- the incident's own ambulance (slot 1, role 1, serial 7) and fire
  unit (slot 3, role 2, serial 7) are selected;
- role confusion selects nothing (ambulance ≠ fire role, reverse);
- a newer incident (serial 8) does not own serial 7's units, and
  after the slot's unit is re-stamped serial 8 (freed and
  re-dispatched), the serial-7 gate no longer claims it — the
  delayed-cleanup protection, exercised directly;
- a non-EMS unit is never selected, whatever its stale
  role/serial fields hold;
- a freed (`!used`) slot and out-of-range slots (-1,
  `kBkSlotCount`) are refused.

**Labels:** the gate logic is **code-verified** — it compiles into
the candidate under `-Werror`, follows the PHASE10 dry-run idiom
(`BackupRegistrySelfTest` / `EmsPatientsSelfTest` are the same
shape), and its execution is a pure function evaluation. The check
itself **executes only on the Switch** (no runtime exists in this
workspace); no passage is claimed here. The dismissal mechanics —
tasking live crews into the Leaving resolution — **cannot be
dry-run** and are not claimed as tested; they are covered by the
hardware steps in Step 7. Unlike the G-01/G-03 probes, this check
posts nothing to the feed: the boot feed gains no new line.

**Census** (recounted with `.campaign/split/census.py`): Check 9,
Check1 10, Check2 146 → **147**; total **165 → 166**, delta **+1**
(the single G-04 `Check2`). No Phase 0 `Check` sites added or
removed — **passed=8 stands**.

## Step 6 — Build and verification

**Touched files (3):** `src/backup_pursuit.cpp`,
`src/core.h` (one declaration), `src/selftest.cpp` (one check).
SHA-256 manifest over all 48 files under `src/`, before vs after
(re-verified after the builds): exactly those 3 differ —
`backup_pursuit.cpp` `746f7367…` → `097cb346…` (the pre-image hash
is the G-03-correction file, matching the accepted tree),
`core.h` `e7c493f8…` → `fe305ec9…`,
`selftest.cpp` `d5387638…` → `95c28dd4…` — the other 45 files are
byte-identical. The full unified diff (181 lines) is appended as
this report's Appendix, generated against the pre-fix copies whose
hashes match the pre-manifest byte-for-byte, so the diff is exact.

**Builds — byte-identical pair.** `./build-inc.sh build`
(recompiled 15 units — the `core.h` declaration rebuilds the
graph) and clean `./build.sh` both produced:

- SHA-256 `3e9ccaf52b3a8a22594d7c4cb277b6b97ad88056813d5fd0d013af7a8f3102ba`
- 925,696 B, ModuleId `5d62a793449bbfee90216e0e27146c81a816bfc0`
- `cmp` confirms byte-identity directly.

Fingerprint audit **5/5 PASS**, signature audit PASS, NRO
post-checks PASS (both runs). `TASK_ARREST_PED` census in `src/`:
**0**. Tests NRO restored after the clean build:
`build/tests/lspdnx-drawsoff-cr03.nro`, SHA-256
`82d2bda5f719d035e1f467a94ddb9ad44f3e7c35017d5b7621f0102a40e9dcf3`.
`FEATURES.md` untouched (still pins `71984a4b…`).

## Step 7 — Hardware acceptance steps (StarkillerVv, weekend)

1. **Boot.** Flash candidate `3e9ccaf5…`. Confirm the self-test
   still reports **passed=8**; the two TM refusal probe lines
   appear as before (G-01/G-03) and **no** new feed line comes
   from the G-04 check. `selftest.txt` shows the stage-3 census
   at 166 with no FAILED.
2. **Stood-down abort (the quick deterministic one).** Call EMS
   to a scene where the fire unit also rolls (fire or MVA
   scene). While both are responding or on scene, open the
   Backup page and dismiss the **ambulance**. Expected: feed
   line "EMS: ambulance stood down - scene released", and the
   fire unit **departs** (crew boards, truck drives off) instead
   of staying parked at the scene. Once it has cleared range,
   request ground backup up to the cap: all four slots must
   accept — no "at capacity" denial from the aborted incident.
3. **Phase-1 work timeout.** Start an EMS incident and keep the
   medics from resolving it (a patient they cannot reach — the
   B-03 geometry). At ~180 s expect "EMS: work timed out -
   scene released"; both crews board and depart. Then, as in
   step 2, prove all four ground slots are reusable.
4. **Phase-0 response timeout.** Call EMS and leave the response
   unable to complete (e.g. call from a spot the unit cannot
   reach; the supervisor may first post its own "could not
   reach - stood down"). At ~180 s expect "EMS: response timed
   out - scene released" and no EMS unit left in the Backup
   registry once departures finish.
5. **Normal-path regression.** A plain EMS call: response,
   on-scene line, treatment, patient loaded, hospital run,
   report lines ("Transported to …"), incident closes. Manual
   dismissal of a non-EMS unit during an incident is
   unaffected. End duty with an EMS unit out: teardown frees
   everything; the next shift's Backup page is empty.

## His six acceptance criteria — addressed explicitly

1. **A timed-out, stranded unit no longer permanently consumes a
   ground slot.** Both timeouts (and the stood-down abort) now
   dismiss the incident's units before the reset; dismissal
   resolves through the supervisor's Leaving machinery to
   `BackupFreeUnit` from every unit state (Loading / Enroute /
   OnScene — Step 1), returning the slot to `BackupFindSlot`.
2. **Active or valid EMS operations are not prematurely
   terminated.** The helper runs only on the three abort exits,
   where the incident is already ending; treatment, transport,
   the hospital run (including the Leaving branch's
   `departMode == 1` exemption), and `EmsBeginClearing` are
   byte-identical.
3. **No unrelated unit or newer assignment is released
   accidentally.** Every release is gated by `EmsUnitOwned`
   (used + ems + role + the incident serial stamped at
   dispatch); a re-dispatched, non-EMS, wrong-role, or freed
   unit fails the gate — proven in the dry run (Step 5).
4. **Cleanup leaves no stale ownership or orphaned resources.**
   Dismissal is the registry's normal exit: crew boards, vehicle
   departs, blip and models are released by `BackupFreeUnit` at
   range; the incident's slots read -1 after the reset; a
   departing unit's stale serial can never match a future
   incident (serials only increment — `EmsCollectMedics` is
   serial-gated too).
5. **Failure is communicated clearly.** Both timeouts were
   silent; they now post an EMS feed line in the stood-down
   line's own shape and log `emsabort` with a timeout reason
   word. The stood-down path keeps its existing line.
6. **Normal dispatch, patient care, transport, manual
   dismissal, and end-of-duty behavior still work.** Those
   paths are outside the diff (Step 4's table: rows 1-4, 8, 9,
   11 unchanged) and are exercised by hardware step 5.

## Status

Candidate only. `FEATURES.md` stays pinned to `71984a4b…`;
promotion remains blocked until the weekend hardware acceptance
passes against the accumulated candidate (`3e9ccaf5…` at this
point in the stack). G-05 and G-13 are **not** in this change and
remain unstarted, per the scope order.

## Appendix — exact source diff (3 files, 181 lines)

```diff
--- a/src/backup_pursuit.cpp
+++ b/src/backup_pursuit.cpp
@@ -3080,11 +3080,24 @@
     g_emsn.delPed = nativeIsAvailable(0x05cb75c0837196f9ULL);
 }
 
-bool EmsUnitLive(int32_t slot, int32_t role) {
+// The incident-ownership gate, pure over a registry array
+// (the BackupFindSlot pattern: the runtime passes g_bk.units
+// + the live incident serial; the self-test dry run passes a
+// local array). A unit belongs to an incident only while it
+// is used, EMS-flagged, in the asked role, and still stamped
+// with that incident's serial — the serial EmsStartAt /
+// EmsSendFire wrote at dispatch. A unit freed and
+// re-dispatched since (any other serial, or not EMS at all)
+// is not the incident's to release.
+bool EmsUnitOwned(const BackupUnit* units, int32_t slot,
+                  int32_t role, int32_t serial) {
     if (slot < 0 || slot >= kBkSlotCount) return false;
-    const BackupUnit& u = g_bk.units[slot];
+    const BackupUnit& u = units[slot];
     return u.used && u.ems && u.emsRole == role &&
-           u.emsSerial == g_ems.serial;
+           u.emsSerial == serial;
+}
+bool EmsUnitLive(int32_t slot, int32_t role) {
+    return EmsUnitOwned(g_bk.units, slot, role, g_ems.serial);
 }
 bool EmsUnitDeployed(int32_t slot, int32_t role) {
     return EmsUnitLive(slot, role) &&
@@ -3841,6 +3854,27 @@
         BackupDismissUnit(e.fireSlot, false);
     }
 }
+// G-04 abort cleanup: the incident's own units, dismissed
+// before an abort exit resets the incident. EmsResetIncident
+// alone only forgets the slot numbers — the crews keep
+// used && ems with no incident left to drive them (the
+// supervisor's on-scene branch defers to the incident
+// machine, and an EMS unit is never given the generic work
+// timer), stranding them in their ground slots for the rest
+// of the shift. The dismissal is EmsBeginClearing's own
+// pattern, gated by EmsUnitLive — slot + ems flag + role +
+// the incident serial stamped at dispatch — so only units
+// this incident still owns are released: a unit freed and
+// re-dispatched under another serial (or for another
+// purpose) is never touched, and a unit already Leaving
+// makes BackupDismissUnit a no-op. Idempotent: after the
+// reset the slots read -1, so a second run selects nothing.
+void EmsDismissIncidentUnits() {
+    if (EmsUnitLive(g_ems.ambSlot, 1))
+        BackupDismissUnit(g_ems.ambSlot, false);
+    if (EmsUnitLive(g_ems.fireSlot, 2))
+        BackupDismissUnit(g_ems.fireSlot, false);
+}
 void EmsTick(Ped playerPed, int32_t now) {
     ProbeEmsNatives();
     // Coroner body watch — runs with no incident too (the
@@ -3871,11 +3905,21 @@
     if (e.phase <= 1 && !EmsUnitLive(e.ambSlot, 1)) {
         Notify("EMS: ambulance stood down - scene released");
         BackupLog("emsabort", e.phase, 0);
+        // G-04: the ambulance is gone by construction, but a
+        // live fire unit is this incident's to release —
+        // dismiss it before the reset forgets its slot.
+        EmsDismissIncidentUnits();
         EmsResetIncident();
         return;
     }
     if (e.phase == 0) {
         if (now - e.phaseAt > 180000) {
+            // G-04: the abort exit dismisses the incident's
+            // units and reports the failure first — the bare
+            // reset stranded both crews, silently.
+            Notify("EMS: response timed out - scene released");
+            BackupLog("emsabort", e.phase, 1);
+            EmsDismissIncidentUnits();
             EmsResetIncident();
             return;
         }
@@ -3927,10 +3971,14 @@
         // a patient the medic can never get within 4 m of
         // pushes treatAt +2 s per beat forever and the
         // incident — and the EMS slot — never resolves.
-        // Expiry exits through phase 0's timeout path: the
-        // bare incident reset, nothing freed or reported
-        // beyond what that reset does.
+        // Expiry exits through the abort cleanup (G-04):
+        // the incident's units are dismissed and the failure
+        // reported before the reset — the bare reset alone
+        // stranded both crews in their ground slots.
         if (now - e.phaseAt > kEmsWorkTimeoutMs) {
+            Notify("EMS: work timed out - scene released");
+            BackupLog("emsabort", e.phase, 1);
+            EmsDismissIncidentUnits();
             EmsResetIncident();
             return;
         }
@@ -4774,6 +4822,54 @@
         ok = false; // second call, nothing held back
     return ok;
 }
+// G-04 dry run (pure — no natives): the abort cleanup's
+// ownership gate over a local registry. The dismissal itself
+// tasks live crews and cannot run dry; what CAN be proven
+// here is the selection the cleanup is allowed to make —
+// exactly this incident's two units, and nothing else.
+bool EmsAbortSelfTest() {
+    bool ok = true;
+    BackupUnit units[kBkSlotCount] = {};
+    // Incident serial 7: its ambulance in slot 1, its fire
+    // unit in slot 3.
+    units[1].used = true;
+    units[1].ems = true;
+    units[1].emsRole = 1;
+    units[1].emsSerial = 7;
+    units[3].used = true;
+    units[3].ems = true;
+    units[3].emsRole = 2;
+    units[3].emsSerial = 7;
+    if (!EmsUnitOwned(units, 1, 1, 7)) ok = false;
+    if (!EmsUnitOwned(units, 3, 2, 7)) ok = false;
+    // Role confusion selects nothing: the ambulance is not
+    // the incident's fire unit, nor the reverse.
+    if (EmsUnitOwned(units, 1, 2, 7)) ok = false;
+    if (EmsUnitOwned(units, 3, 1, 7)) ok = false;
+    // The serial is the ownership token: a newer incident
+    // (serial 8) does not own serial 7's units — and once
+    // the slot's unit has been freed and re-dispatched
+    // under serial 8, the serial-7 abort must not claim it.
+    if (EmsUnitOwned(units, 1, 1, 8)) ok = false;
+    units[1].emsSerial = 8;
+    if (EmsUnitOwned(units, 1, 1, 7)) ok = false;
+    if (!EmsUnitOwned(units, 1, 1, 8)) ok = false;
+    units[1].emsSerial = 7;
+    // A non-EMS unit (a patrol unit) is never the
+    // incident's, whatever its stale role/serial fields say.
+    units[0].used = true;
+    units[0].ems = false;
+    units[0].emsRole = 1;
+    units[0].emsSerial = 7;
+    if (EmsUnitOwned(units, 0, 1, 7)) ok = false;
+    // A freed slot is nobody's.
+    units[3].used = false;
+    if (EmsUnitOwned(units, 3, 2, 7)) ok = false;
+    // Out-of-range slots are refused.
+    if (EmsUnitOwned(units, -1, 1, 7)) ok = false;
+    if (EmsUnitOwned(units, kBkSlotCount, 1, 7)) ok = false;
+    return ok;
+}
 
 // ===========================================================================
 // Pursuit (PURSUIT.md) — the chase the Phase 3 flee outcomes and
--- a/src/selftest.cpp
+++ b/src/selftest.cpp
@@ -2067,6 +2067,15 @@
                 Check2(bkEmsPatientsOk);
                 const bool bkEmsComposeOk = EmsComposeSelfTest();
                 Check2(bkEmsComposeOk);
+                // G-04: the abort cleanup's ownership gate,
+                // dry-run over a local registry — the serial
+                // token selects exactly the incident's own
+                // ambulance + fire unit and nothing else (a
+                // re-dispatched or non-EMS unit is never
+                // claimed). The dismissal itself tasks live
+                // crews; it is hardware-verified, not dry-run.
+                const bool bkEmsAbortOk = EmsAbortSelfTest();
+                Check2(bkEmsAbortOk);
                 // Pursuit (PHASE11): the latch table's shape
                 // (two latch points, one struct), the phase
                 // profile table's escalation invariants, and
--- a/src/core.h
+++ b/src/core.h
@@ -92,6 +92,7 @@
 bool EmsTablesSelfTest();
 bool EmsComposeSelfTest();
 bool EmsPatientsSelfTest();
+bool EmsAbortSelfTest();
 // Pursuit (Pursuit section, after Backup): the two latch points
 // (the stop's flee-car outcome, callout-born chases), the Backup
 // page's Pursuit rows, ToolsSuspended's suspension term, the
```
