# G-05 Fix Report — Custody Transport Failure Unwind

**Date:** 2026-10-28. **Order:** StarkillerVv, explicit GO on G-05
only (2026-10-28) — a standalone scope, kept separate from G-04
and G-13. **Evidence baseline:** `docs/GAMEPLAY-AUDIT-TRIAGE.md`,
Finding G-05 (CONFIRMED-WITH-CORRECTION). **Scope executed:**
exactly G-05. Excluded per his boundaries and left untouched:
G-13 arrest routing, G-04/EMS, the normal completed transport,
the user-Cancel path's behaviour, request/ETA/watchdog/reroute/
fallback behaviour, and every non-transport custody verb.

**New candidate:** NRO SHA-256
`6cd6150f01d7a909fb74a3bd58db926e38f55b6525905d1f357df47a5f85acd4`,
925,696 B, ModuleId `1bd1336f141257064b0356daf03d85802e4235a9`.
The hash moved off `3e9ccaf5…` deliberately — this is a behaviour
fix, not a refactor. `FEATURES.md` was NOT touched (it still pins
`71984a4b…`).

**Stacking note:** this NRO stacks on the `3e9ccaf5…` tree and
contains all fixes so far: Phase 1 (non-destructive self-test),
Phase 2 (defensive validation), G-01 (scene-save guard), G-02,
G-03 (+ its correction), G-04 (EMS stranded-unit cleanup), and
G-05. Per StarkillerVv's 2026-10-28 plan, the weekend run is the
final acceptance gate for the **accumulated** candidate — this
stack is on that path, and promotion remains blocked until the
acceptance checks pass against it.

**Relation to the triage — no material difference.** The live
tree matches the triage's description clause for clause (the
fail path *does* call `CustodyTransportReleaseUnit`; the
prisoner extraction is missing entirely; the driver block is
absent). Two refinements of the triage's "~15 lines" sketch,
both forced by the code and flagged here rather than slipped
in: (1) the extraction is keyed on the machine's own seated
definition (`CustodyTransportSeated`) and uses the warp half
of the release pattern, not the task half — the reason is in
Step 2; (2) the driver parity block is keyed on the driver's
existence, not on the stage, because `CustodyTransportFail`
also fires for an inbound unit and at duty teardown, where the
same unwound-driver defect stands. Neither refinement widens
the fix beyond the fail path.

---

## Step 1 — Audit (what the source actually does)

All line numbers in this section are the **pre-fix** tree.

### The machine and what "committed" means

Custody transport is a singleton state machine over
`g_ptx` (`CustodyTransport`, custody.h): capacity 2 prisoners
(`idx[2]` / `ped[2]`), stages `kPtxLoad` (models streaming) →
`kPtxEnroute` → `kPtxWalkup` (driver walks to the lead
prisoner) → `kPtxLoading` (prisoners board one at a time,
`g_ptx.loading` = the index currently boarding) →
`kPtxReenter` (driver gets back in) → `kPtxToDrop` →
`kPtxDepart` (booked prisoners ride out, unit released at
distance). The tick is `CustodyTransportTick`
(custody.cpp:2167).

Committing (`CustodyTransportRequest`, :2080) sets the entry's
state to `kCustTransport` and records it in `g_ptx.idx/ped`.
**The entry stays `kCustTransport` for the whole job** — it
never takes `kCustSeated`/`kCustEntering`, and its `veh`/`seat`
fields are never written by the machine. "Seated" is a
machine-level fact, not an entry field: prisoner *i* is seated
iff `CustodyTransportSeated(i)` (:2088) reads him in rear seat
1 or 2 of `g_ptx.veh` via `GET_PED_IN_VEHICLE_SEAT`. Prisoners
with index `< g_ptx.loading` are *confirmed* seated (the
machine advanced past them on that check); the prisoner at
index `== g_ptx.loading` is walking to the door, entering, or
— after the warp fallback — seated-but-unconfirmed until the
next tick's check.

Boarding itself (:2437-2490): `TASK_ENTER_VEHICLE` at seat
`loading + 1`; on the 6 s deadline (`kPtxEnterMs`) the warp
fallback fires (`TASK_WARP_PED_INTO_VEHICLE`, step 0 → 1) with
a 3 s confirmation beat; still unseated after that →
`CustodyTransportFail(false)`. Driver re-entry (:2492-2527)
has the same shape: enter task, warp fallback, then Fail.

### The fail path and the Cancel path, clause by clause

`CustodyTransportFail(bool silent)` (:1896-1907) is the
machine's single failure funnel — 12 call sites: model-load
timeout (:2250), vehicle/ped creation failure (:2275, :2288),
enroute unit lost (:2344), arrival-watchdog exhaustion
(:2383), walkup driver lost (:2393), the two loading fails
(:2482, :2486), the two re-entry fails (:2514, :2517), drop-leg
vehicle lost (:2526), the committed-list validation abort
(:2237, silent), and off-duty teardown (`CustodyTick`, :3143,
silent). Pre-fix it did exactly three things: `CustodyToStanding`
on each still-committed entry, `CustodyTransportReleaseUnit()`,
`CustodyTransportReset()` — plus `Notify("Transport
unavailable")` unless silent.

`CustodyToStanding` (:927-944) is pure bookkeeping: grab
detach, blip off, `state = base`, `veh = 0`, `seat = -1`,
watch resets, a task clear (E-04: kills a leftover movement
task), cuffed re-presentation. **It contains no vehicle exit**
— no `TASK_LEAVE_VEHICLE`, no warp.

`CustodyTransportCancel` (:1961-1990) is the parity reference.
Its entry handling is Fail's, word for word (its own comment
says so). What Cancel does that Fail did not:

| Clause | Cancel | Fail (pre-fix) |
|---|---|---|
| Committed entries → `CustodyToStanding` | yes (:1971) | yes (:1902) |
| Driver `CLEAR_PED_TASKS` | **yes (:1980)** | **no** |
| Driver `SET_PED_KEEP_TASK(false)` | **yes (:1981)** | **no** |
| Driver `SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(false)` | **yes (:1982-84)** | **no** |
| Model release on the pre-spawn stage | yes (:1967-68) | n/a — Fail's pre-spawn call sites release the models themselves (:2250-53) |
| `CustodyTransportReleaseUnit()` | yes (:1985) | yes (:1904) |
| Player line | "Transport cancelled" | "Transport unavailable" |

And the asymmetry the triage sharpened: **Cancel can never
face a seated prisoner** — `CustodyTransportCancellable`
(:1941-1951) only holds before the first boarder. Every path
that *can* face one runs through Fail. What ReleaseUnit alone
does (:1849-1866) is blip-off + `SET_PED_AS_NO_LONGER_NEEDED`
/ `SET_VEHICLE_AS_NO_LONGER_NEEDED` — while the driver was
spawned with keep-task and event-blocking set true
(:2293-2296) and may hold a live drive task. Neither was
unwound.

### The extraction idiom census (how this tree takes a ped out of a vehicle)

- **`CustodyRelease` (:1284-1294)** — the prisoner's only
  leave-vehicle path: if the entry is `kCustSeated` /
  `kCustEntering` with a live `e.veh` (probe `g_sn.leaveVeh`),
  `TASK_LEAVE_VEHICLE(subject, e.veh, 0)`, entry →
  `kCustReleasing` with a 5 s deadline.
- **The `kCustReleasing` supervision leg (:2999-3026)** —
  completes when `!IS_PED_IN_ANY_VEHICLE(ped)`; at the
  deadline, if still seated, it **warps him beside the car**
  (`SET_ENTITY_COORDS` to the vehicle's coords + 2.0 in x)
  and unwinds in the same pass.
- The driver leaves the unit the same task way at arrival
  (:2356, `TASK_LEAVE_VEHICLE(g_ptx.driver, g_ptx.veh, 0)`).
- `SET_ENTITY_COORDS` is also the drop-leg's own recovery
  (vehicle reposition, :2580-84).

No novel native is introduced by the fix: `SET_ENTITY_COORDS`,
`CLEAR_PED_TASKS`, `SET_PED_KEEP_TASK`,
`SET_BLOCKING_OF_NON_TEMPORARY_EVENTS` are all shipped calls
in this file, probe-gated exactly as at their existing sites.

### Why no later tick repairs the defect

After the reset the transport tick is dead (`kPtxIdle` return,
:2168). `CustodySupervise`'s standing legs (Detained :2794,
Arrested :2847) contain no seat/vehicle check; the only
seat-consistency checks are keyed to `kCustEntering`
(:2936-2946) and `kCustSeated` (:2970-2983) — states the
victim no longer holds. The standing-but-seated entry stays
inconsistent until a player verb or an entry clear touches
him. (Confirmed as triaged.)

---

## Step 2 — The fix (src/custody.cpp only)

One forward declaration (`CustodyTransportSeated`, :769) so
the fail path can use the machine's own seated check, and two
blocks inside `CustodyTransportFail` (post-fix :1916). Nothing
else in the function — the entry loop, ReleaseUnit, Reset, and
the "Transport unavailable" line are byte-identical.

**(a) Extraction pre-pass — before the standing loop.** If the
unit's vehicle still exists, each committed prisoner the
machine itself counts as seated (`CustodyTransportSeated(i)`
— the same seats 1/2 query the boarding confirmation uses) is
warped beside the van with the `kCustReleasing` fallback's
own call: `SET_ENTITY_COORDS` at the vehicle's position,
offset +2.0 in x with a 1.5 m per-prisoner stagger so two
prisoners don't land on the same point. Only then does the
existing loop run `CustodyToStanding`.

Why the warp and not the release path's task: the task half of
`CustodyRelease`'s pattern completes in the `kCustReleasing`
leg, whose terminus is `CustodyClearEntry` — a *release*. A
fail victim must end in standing *custody*; routing him
through `kCustReleasing` would free his entry. And a bare
`TASK_LEAVE_VEHICLE` issued inside Fail cannot complete at
all: `CustodyTransportReset` retires the machine in the same
call, and `CustodyToStanding`'s own task clear (E-04) would
revoke the exit task before it executed — the ped would stay
seated under a standing entry, the exact defect. The warp is
the only same-tick completion the tree has, it is the
precedent the supervision leg itself falls back to, and it
makes the end state atomic: ped physically beside the van,
*then* the entry reads standing — never the reverse order,
never a window between them.

Prisoners not confirmed seated need no extraction and get
none: a prisoner still walking to the door has an enter task
in flight, which is `CustodyToStanding`'s documented clear
case; a prisoner whose warp was refused was never seated —
the machine's own check order (seat query first, deadline
second, same tick) guarantees `Seated(i)` was false at the
fail instant for the current boarder. The existence guard on
`g_ptx.veh` mirrors the `kCustSeated` leg's resolution of the
same situation (vehicle gone → standing): with no vehicle
there is no seat a query can name him in.

**(b) Driver parity block — after the entry loop, before
ReleaseUnit** (Cancel's order). Verbatim Cancel discipline,
probe gates and all: if the driver exists, `CLEAR_PED_TASKS`,
`SET_PED_KEEP_TASK(false)`,
`SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(false)`. Keyed on the
driver's existence rather than Cancel's stage split, because
Fail also fires with a live inbound unit (enroute/watchdog/
validation aborts — driver mid-drive-task, keep-task standing)
and at off-duty teardown; at the pre-spawn fail sites the
driver handle is 0 and the block no-ops, exactly as Cancel's
`else-if` doesn't fire there. (Cancel's pre-spawn model
release is not duplicated: Fail's own pre-spawn call sites
already release both models before calling Fail.)

**Reporting:** unchanged. Fail already posts "Transport
unavailable" on every non-silent call — the fail family's
existing line, matching Cancel's "Transport cancelled" shape.
No message was added, removed, or reworded.

---

## Step 3 — Exit-path audit (after the change)

| # | Path | Registry state after | Physical state after | Unit state after | Verdict |
|---|---|---|---|---|---|
| 1 | Success: load → drop → book → depart | entries booked via `CustodyBookRecord`; count zeroed | prisoners ride out in the van (the game's) | released at distance / depart cap | **unchanged** — outside the diff |
| 2 | User Cancel (pre-boarding only, by `CustodyTransportCancellable`) | entries standing (base) | nobody aboard — unreachable with a seated prisoner by construction | driver stood down by Cancel's block; unit released | **unchanged** — the reference, not a target |
| 3 | Fail pre-spawn (model timeout :2297, create-vehicle :2322, create-ped :2335 — post-fix lines) | entries standing | no van, or an empty van with no driver (create-ped); nobody seated — extraction pass no-ops | driver handle 0 → parity block no-ops; models already released by the call sites | consistent; no-op-safe |
| 4 | Fail with unit inbound (enroute lost :2391, watchdog exhausted :2430, validation abort :2284 silent) | entries standing | prisoners never boarded (machine hasn't reached Walkup/Loading); extraction no-ops | **driver now stood down** (tasks cleared, keep-task/blocking reset) before release — pre-fix he was handed back mid-drive-task with both flags standing | **fixed (driver clause)** |
| 5 | Fail in Walkup (driver lost :2440) | entries standing | prisoners standing at the scene; driver gone by construction → parity block no-ops | unit released | consistent; no-op-safe |
| 6 | Fail at the first boarder (Loading i = 0: enter deadline with no warp probe, or post-warp confirmation :2529/:2533) | entry standing | boarder walking/entering (enter task cleared by `CustodyToStanding`, the E-04 case) or never seated (warp refused; `Seated(0)` false at the fail tick by the machine's check order) — extraction no-ops | driver stood down, unit released | consistent — proves the unwind is safe when nobody has boarded |
| 7 | **Fail after one seated (Loading i = 1 boarding fails)** | both entries standing (base) | **prisoner 0 warped beside the van in the same tick, before his entry reads standing**; prisoner 1 walking (task cleared) | driver stood down, unit released | **fixed — the headline defect** |
| 8 | **Fail at driver re-entry (Reenter :2561/:2564)** | both entries standing | **both prisoners warped out beside the van (staggered 1.5 m)**; driver walking to the door or warped into seat −1 unconfirmed — tasks cleared by the parity block either way | driver stood down, unit released | **fixed** |
| 9 | Fail with the van gone mid-drop (ToDrop :2573) | entries standing, unbooked | vehicle no longer exists → extraction skipped by the existence guard; no seat query can name a prisoner in a nonexistent vehicle, and the `kCustSeated` leg resolves vehicle-gone → standing the same way. (What the engine does with occupants of a deleted vehicle is engine-side, outside the mod's registry — the same boundary the pre-existing seated leg accepts.) | driver stood down if he exists; release no-ops on the dead handle | consistent within the mod's control; engine boundary noted |
| 10 | Off-duty / not-ready teardown (`CustodyTick` :3190, silent Fail) | every entry `CustodyClearEntry`'d by the teardown loop immediately after | seated prisoners (mid-Loading duty drop) warped beside the van by the extraction pass, then released with all entries | driver stood down instead of keep-task standing | consistent; the warp is transient bookkeeping under a full release, and strictly safer than leaving a ped seat-registered in a released van |
| 11 | Reroute despawn (`CustodyTransportDespawnUnit`) | entries untouched | unit replaced with only its driver aboard by construction (reroute fires in Enroute, before any boarding) | fresh unit spawns closer | **unchanged** — not a Fail path |

Double-application safety: Fail's effects are single-shot by
construction — `CustodyTransportReset` zeroes `g_ptx.count`
and the unit handles, so a second Fail (e.g. teardown after a
tick fail) iterates zero prisoners and finds no driver; the
extraction warp targets only entries still `kCustTransport`
with a matching ped, the same guard the pre-fix loop used.

---

## Step 4 — Self-test decision (honesty labels)

**No new self-test check was added. Census delta: 0.**

Reasons, under the established standard (a check ships only
if provably side-effect-free): every decision in the corrected
path is a live-entity native query (seat occupancy via
`GET_PED_IN_VEHICLE_SEAT`) or a native effect
(`SET_ENTITY_COORDS`, the task/flag resets) — there is no
pure bookkeeping seam to extract without inventing one.
Contrast G-04, where the ownership gate was already a pure
predicate over a registry array and could be dry-run verbatim.
The one pure guard in the path — the committed-entry match
(`state == kCustTransport && ped == g_ptx.ped[i]`) — is
byte-identical to the pre-fix guard. Calling
`CustodyTransportFail` itself from the boot test would mutate
live `g_ptx`/`g_custody` state and post feed lines, violating
the standard. The dismissal/extraction mechanics are therefore
**hardware-verified only** (Step 6), not dry-run — the same
disposition as the G-03 correction.

**Census** (recounted with `.campaign/split/census.py`):
Check 9, Check1 10, Check2 147; total **166 → 166**, delta
**0**. No `Check` (Phase 0) sites added or removed —
**passed=8 stands**. `src/selftest.cpp` is byte-identical
(manifest gate below). One expectation to set: this fix adds
**no** boot feed line (no probe was added).

**Code-verified (not runtime-claimed):** compiles under
`-Werror` in both builds; fingerprint audit 5/5 and the
signature audit pass in both runs; the corrected fail path
executes only on the Switch.

One residual corner, stated plainly: the extraction is keyed
on `CustodyTransportSeated`, which depends on the `seatPed`
probe — the same probe the machine's own boarding
confirmation depends on. If that probe ever missed while a
prisoner was physically aboard via the enter task alone, both
the confirmation and the extraction would read him unseated.
That dependency is pre-existing and machine-wide (boarding
itself cannot complete without the probe), not introduced by
this fix.

---

## Step 5 — Build and verification

**Touched files (1):** `src/custody.cpp` only — one forward
declaration (:769) and the two blocks in
`CustodyTransportFail` (post-fix :1916). SHA-256 manifest over
all 48 files under `src/`, before vs after (re-verified after
the builds): exactly one file differs — `src/custody.cpp`
`966c8133…` → `8c703e19…`; the other 47 are byte-identical.
The full unified diff (71 lines) is appended as this report's
Appendix, generated against the pre-fix copy whose SHA-256
matches the pre-fix manifest byte-for-byte
(`966c81332fb2f316ece620cccb424368eca5c18484fa93e1f80022c545254079`),
so the diff is exact.

**Builds — byte-identical pair.** `./build-inc.sh build`
(recompiled exactly 1 unit: `custody.cpp`) and clean
`./build.sh` both produced:

- SHA-256 `6cd6150f01d7a909fb74a3bd58db926e38f55b6525905d1f357df47a5f85acd4`
- 925,696 B, ModuleId `1bd1336f141257064b0356daf03d85802e4235a9`
- `cmp` confirms byte-identity directly.

Fingerprint audit **5/5 PASS**, signature audit PASS, NRO
post-checks PASS (both runs). `TASK_ARREST_PED` census in
`src/`: **0**. Tests NRO restored after the clean build:
`build/tests/lspdnx-drawsoff-cr03.nro`, SHA-256
`82d2bda5f719d035e1f467a94ddb9ad44f3e7c35017d5b7621f0102a40e9dcf3`.
`FEATURES.md` untouched (still pins `71984a4b…`).

**Untouched statement.** `CustodyTransportCancel`,
`CustodyToStanding`, `CustodyRelease`, the supervision legs,
the request/watchdog/reroute/drop/depart stages, and every
other custody verb are outside the diff (the appendix shows
the single hunk set). G-13 (arrest routing), G-04/EMS, timers,
DLS, other gameplay systems, and production configs:
untouched.

---

## Step 6 — Hardware acceptance steps (StarkillerVv, weekend)

1. **Boot.** Flash candidate `6cd6150f…`. Confirm the
   self-test still reports **passed=8** and `selftest.txt`
   shows the stage-3 census at 166 with no FAILED. The two TM
   refusal probe lines appear as before; this fix adds no new
   boot line.
2. **Normal two-prisoner transport (regression).** Two
   prisoners committed; the unit loads both, drives to the
   drop, both book ("Transported…"/booking lines as usual),
   the unit departs and despawns. Custody list empties exactly
   as before this fix.
3. **User-cancel (regression).** Request transport for one or
   two prisoners and Cancel from the Custody page while the
   unit is still inbound (before anyone boards): "Transport
   cancelled", entries back to standing, the unit leaves and
   despawns, and transport can be re-requested for the same
   prisoners immediately.
4. **The headline repro — second boarding fails.** Two
   prisoners; request transport and let prisoner 1 board.
   Make prisoner 2's boarding fail: he must stay unseated
   through the enter window (6 s) *and* the warp confirmation
   (3 s) — in practice, wedge him where the van's rear door
   can't be reached and the warp can't land him (e.g. pinned
   in a physics corner / held in a doorway the van can't
   serve). Honest expectation-setting: the warp fallback makes
   this deliberately hard to force — if it does not fire in
   reasonable attempts, record that and rely on steps 2–3 plus
   code inspection; do not claim the visual check passed. If
   it fires: expect "Transport unavailable", and **prisoner 1
   standing beside the van in custody** — not seated inside a
   departing/ambient van; both entries still read detained/
   arrested (not released, not booked); the driver walks away
   from the van clean (no stuck drive task, no circling);
   transport shows no longer pending, and a fresh transport
   can be requested for both.
5. **Single-prisoner transport (regression).** One prisoner,
   full cycle, as in step 2.
6. **Spot-check the driver on an inbound abort.** Request
   transport, then go off duty at a point while the unit is
   still inbound (or let the arrival watchdog exhaust on a
   wedged route): after the abort the driver must not sit in
   a parked van at the scene indefinitely with his task
   standing — he hands back to the game and the van despawns
   at distance, as a cancelled unit does.

---

## Status

Candidate only. `FEATURES.md` stays pinned to `71984a4b…`;
promotion remains blocked until the weekend hardware
acceptance passes against the accumulated candidate
(`6cd6150f…` at this point in the stack). G-13 is **not** in
this change and remains unstarted, per the scope order.

---

## Appendix — exact source diff (src/custody.cpp, 71 lines)

```diff
--- /tmp/g05/custody.cpp.before	2026-10-28 11:33:03.277243337 +0000
+++ src/custody.cpp	2026-10-28 11:33:25.707859905 +0000
@@ -766,6 +766,7 @@
 void CustodyTransportTick(Ped officer, bool ready, int32_t now);
 bool CustodyTransportCancellable();
 void CustodyTransportCancel();
+bool CustodyTransportSeated(int32_t i);
 
 // Any charge case on file for a seed (pending or decided) —
 // booking's charges prompt reads it: the prep's intake files
@@ -1893,7 +1894,43 @@
 // Fail clean: committed prisoners who are still ours go back
 // to standing custody; the unit is released; nothing keeps
 // ticking.
+// G-05 (2026-10-28): the unwind must match physical reality.
+// A fail can land with a prisoner already seated in the van —
+// a later boarding failed, or the driver's re-entry did —
+// and ToStanding alone is bookkeeping: it never takes him
+// out of the vehicle. So a seated prisoner is first put
+// beside the van, with the warp the kCustReleasing leg's
+// deadline fallback uses (SET_ENTITY_COORDS at the unit's
+// position, same tick, before the standing reset below), so
+// no entry ever reads standing while its ped still sits in
+// the released unit. A task-based exit cannot run here: the
+// reset below kills the machine that would watch it, and
+// ToStanding's own task clear would revoke the exit task
+// before it executed. Prisoners still walking to the van
+// need no extraction — their enter task is ToStanding's
+// documented clear case. The driver is stood down with the
+// Cancel path's block before the release — tasks cleared,
+// keep-task and event blocking reset: he was spawned with
+// both set (spawn, below), and ReleaseUnit alone hands him
+// back with them standing on a possibly live drive task.
 void CustodyTransportFail(bool silent) {
+    if (g_ptx.veh && ENTITY::DOES_ENTITY_EXIST(g_ptx.veh)) {
+        const Vector3 vp =
+            ENTITY::GET_ENTITY_COORDS(g_ptx.veh, false);
+        for (int32_t i = 0; i < g_ptx.count; ++i) {
+            const int32_t idx = g_ptx.idx[i];
+            if (idx < 0 || idx >= kCustodyCap) continue;
+            CustodyEntry& e = g_custody[idx];
+            if (e.state == kCustTransport &&
+                e.ped == g_ptx.ped[i] &&
+                CustodyTransportSeated(i))
+                ENTITY::SET_ENTITY_COORDS(
+                    e.ped,
+                    MakeVec(vp.x + 2.0f + 1.5f * float(i), vp.y,
+                            vp.z),
+                    false, false, false, true);
+        }
+    }
     for (int32_t i = 0; i < g_ptx.count; ++i) {
         const int32_t idx = g_ptx.idx[i];
         if (idx < 0 || idx >= kCustodyCap) continue;
@@ -1901,6 +1938,16 @@
         if (e.state == kCustTransport && e.ped == g_ptx.ped[i])
             CustodyToStanding(e);
     }
+    if (g_ptx.driver &&
+        ENTITY::DOES_ENTITY_EXIST(g_ptx.driver)) {
+        ProbeStopNatives();
+        if (g_sn.clearTasks) TASK::CLEAR_PED_TASKS(g_ptx.driver);
+        if (g_sn.keepTask)
+            PED::SET_PED_KEEP_TASK(g_ptx.driver, false);
+        if (g_sn.blockEvents)
+            PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(g_ptx.driver,
+                                                      false);
+    }
     CustodyTransportReleaseUnit();
     CustodyTransportReset();
     if (!silent) Notify("Transport unavailable");
```
