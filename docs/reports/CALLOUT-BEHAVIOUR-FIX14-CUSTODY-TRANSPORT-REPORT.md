# Behaviour Fix 14 — Custody / transport NPCs (Batch 2: B-8, B-9, B-19)

**Candidate:** `560e1b55`
**NRO SHA-256:** `560e1b551151875d9403d4397848c1fc1f61b2a19d9a74a666592cb45f6dc642`
**NRO size:** 1,216,512 B
**ModuleId:** `5a1b160fda35120ed5a5572d17032a7258450bdf`
**Source ZIP SHA-256:** `8b8ba72e4319da1a143145403fb303421577ffed306718f93c0489b94ab714cc`
**Base:** BF5 candidate `cef0de3e` — reproduced byte-for-byte (clean build) before any edit.
**Date:** 2026-11-15

Batch 2's sixth and final build (BF6). The audit is `BATCH2-MASTER.md` §§2–4
(`~/workspace/lspdnx-parity-audit/batch2/`); this build covers the S6
system (custody / transport NPCs) only. B-1 (megaphone) is PARKED by his order
and untouched here. With this build every fixable row of the Batch 2 audit
is closed at source level.

## Gates

- Fingerprint audit: **5/5**; signature audit: **PASS**; post-checks: **PASS**.
- Clean build == incremental build, **byte-identical** (`560e1b55…`).
- Self-test census: **128** (Check 9 + Check1 10 + Check2 109) — **unchanged
  from BF5**. The new pins are `if (...) return false;` lines inside the
  existing `CustodyTransportSelfTest`, so they add no Check sites.
- Host suite: **162 passed, 0 failed**.

## Files changed (exactly 2)

| File | Change |
|---|---|
| `src/custody.cpp` | B-8 delivery walk-out (`kPtxDeliver` stage + `PtxDeliver*` machine), B-9 escort follow (ped-level follow factor, take rewrite, follow-theft watchdog), B-19 cells walk-in (guard spawn factored + reused, freeze removed, pair-owned release, keeper-due pure rule), self-test pins |
| `src/custody.h` | `deliverN` field on `CustodyTransport`; stale attach comments on the escort sampler fields corrected to follow |

No new native was introduced. Every task / probe used already existed in-tree
(`TASK_FOLLOW_TO_OFFSET_OF_ENTITY`, `TASK_LEAVE_VEHICLE`,
`TASK_GO_TO_COORD_ANY_MEANS`, `IS_ENTITY_DEAD`, `GET_ENTITY_SPEED`,
`SET_PED_AS_NO_LONGER_NEEDED`).

## B-8 — Transport delivery is a teleport of a record → the prisoners walk out

**Before:** at the dropoff the van's passengers booked while still seated,
then the van drive-wandered off with them aboard and released them at
120 m. The delivery of the *people* was invisible.

**Now:** after the records book (exactly as shipped — `CustodyBookRecord`
per prisoner, same truthfulness gate, same "booked" feed), the escort and
every prisoner step out of the van, the escort walks to the dropoff point
at the walk-back pace (1.0 m/s) and the prisoners follow him (the B-9
follow), and they are released as no-longer-needed at the door. The van
then leaves empty — the driver re-enters (van) or the escort returns to
his seat (bus) and it drives off by the shipped Depart leg.

The machine is a new stage, `kPtxDeliver = 12`, with a pure step advance
(`PtxDeliverNextStep`, pinned in the self-test):

- **Step 0 — exit:** the escort + every prisoner get `TASK_LEAVE_VEHICLE`.
  The walk starts when all are out, or when the 6 s exit cap expires
  (whoever is still seated rides along as shipped — a stuck exit never
  stalls the job).
- **Step 1 — walk:** a prisoner still in his seat gets his exit re-issued;
  the escort's progress to the target is the stuck read (the escort's own
  1.0 m / 4 s sampler, arrival 2.5 m; 20 s walk cap). Arrival or expiry
  releases where they stand.
- **Step 2 — release:** the walked-out prisoners are released per ped and
  their slots zeroed, so Depart never releases them twice.

Two edge routes, both kept:

- **Deliver in place (stuck twice en route):** the records book wherever
  the van stopped, then the walk-out releases the prisoners beside the van
  itself — the van's own position is the walk target, so the step-out IS
  the handoff. The 90 s timeout / relocate / deliver-in-place fallback
  behaviour is unchanged.
- **Escort dead or gone mid-walk:** the prisoners are released where they
  stand and the van leaves by the Depart leg alone (a dead driver cannot
  drive it; it sits until the Depart cap releases it — the shipped
  in-place shape).

The re-enter legs know a delivery happened: after the walk-out they enter
Depart instead of driving back to the dropoff (`deliverN > 0` — a job
delivers at most once). A duty-off or mid-walk failure releases already-
booked delivered prisoners as no-longer-needed instead of stranding a
booked man at the station with keep-task latched
(`CustodyTransportFail`).

New stations lines: `transport deliver walk-out n=<n> atDropoff=<0/1>`
and `transport deliver done n=<n>`.

## B-9 — Escort carries the prisoner → the prisoner follows the escort

**Before:** the escort's take attached the prisoner 0.55 m to his side
(`ATTACH_ENTITY_TO_ENTITY`), and an attach watchdog re-attached on loss.
PC's Arrest Manager has the suspect *follow* the cop — 1 m behind at
1.33f, the cop opening the door.

**Now:** the take issues the prisoner's own follow task —
`TASK_FOLLOW_TO_OFFSET_OF_ENTITY`, the custody Follow task already
in-tree (1.3 m behind at 2.0, with the shipped go-to fallback when the
follow probe misses) — behind the escort. The door point and the
direct-load enter task are unchanged.

- **The watchdog is the Follow leg's own theft rule:** on the 500 ms
  sample beat, a prisoner standing still (speed < 0.1 m/s) AND left
  > 3.0 m behind the escort on two consecutive samples spends ONE
  re-issue of the follow task (the Held leg's rule, same shape); a second
  loss is a sub-leg failure (the §3.4 fallback). The sample math is
  factored pure (`PtxFollowMissNext`, `PtxFollowTheftDue`) and pinned.
- **The cuff package survives the change** — as prop + flag, never the
  pose. A pose task would replace the follow task (the movement-state
  idiom), so the take re-presents with pose off
  (`CustodyPresent(e, false)`): the cuff prop and the IsHandCuffed flag
  never leave him through the walk, and the cuffed idle returns when he
  stands again (at the door, on the return to standing, on the arrest
  leg). An uncuffed prisoner presents nothing — the follow alone carries
  him (the shipped "grab survives uncuff" rule, inherited).
- **The detach site is the follow's:** `PtxEscortDetach` now clears the
  prisoner's follow task (E-04 discipline — a movement task issued for
  the state being left must not survive ownerless into the next one)
  instead of detaching an entity. Every caller replaces the task at once
  (the enter task, a fresh take) or returns the ped through
  `CustodyToStanding` (which clears again), so the clear never strands a
  walking prisoner. `CustodyGrabAttach` stays for the Grab verb + the
  Held leg only.
- A follow probe miss (neither the follow task nor its go-to fallback
  exists) is an escort failure like any other: the §3.4 fallback.

New stations line: `transport escort follow ped=<model>` (one per take).

## B-19 — Cells booking is a teleport + freeze → the pair walks in

**Before:** on foot within 2 m of the MRPD cells point, with the prisoner
within 3.5 m, the pair faded out and the prisoner was teleported to the
cells point and FROZEN there until the officer was > 120 m away. No
guard, no walk.

**Now:** after the fade the prisoner is placed at the MRPD dropoff point
and walks in with a guard beside him — the guard booking's own walk
(1.4 m/s, drop → rear door → cells corridor), and both are released at
the keeper window (120 m / 60 s) exactly as a guard booking pair is.
The freeze is gone: **no `FREEZE_ENTITY_POSITION` is ever set in the
cells path now** (the ring loop's unfreeze calls remain as the wrap's own
defence, and are no-ops).

- **The guard is included, per his decision — reuse the guard spawn.**
  The spawn is factored out of the guard booking
  (`CustodyBookSpawnGuard`: prison guard model, 1.2 m beside, mission
  entity, keep-task, events blocked, in the prisoner's own relationship
  group, facing him) and used by both bookings; the cells start now
  requests the guard model at fade-out, as the guard start does, so the
  spawn usually lands instead of degrading. If the model never streamed
  in, he walks in alone; the booking still writes.
- **The pair owns the prisoner** (unlike the shipped place, which zeroed
  him): the idle cleanup's pair leg releases guard + prisoner at the
  keeper window through the pure due rule (`CustodyBookKeeperDue`:
  far OR now >= cleanAt — pinned in the self-test) and clears his
  cell-ring slot (`CustodyBookRingForget`), so the ring never holds a
  handle the pair leg already handed back. The 4-cell ring and the
  oldest-release wrap are unchanged; the ring loop skips pair-owned peds.
- **The walk-in is mode-blind:** `CustodyBookWalkAway` lost its
  `mode != 0` gate — the cells pair walks the same drop-indexed table
  (drop 1 is MRPD, whose inside point is the cells point itself). The
  "four of the five stations have no enterable interior" caveat is
  unchanged: for guard bookings the closed door stops them at the
  threshold, as before; cells booking is MRPD-only.
- Duty-off teardown releases the pair and forgets the ring slot, as for
  guard bookings.

### Design deviation — stated plainly, not buried

The brief's literal instruction was "walk the prisoner from the cells
point to his per-station inside point". **That is a zero-length walk as
written.** The cells point IS the per-station inside point:
`kCustodyCellsX/Y/Z` (464.44, −1007.45, 25.56) is byte-identical to
`kCustodyBookIn[1].p` — the route's end is its own start. So the walk
that exists is **dropoff → cells**, the guard booking's own route
(hardware-proven in `54ed17c9`), and this build places the prisoner at
its start (the MRPD dropoff point) and walks him in along it. No
coordinates were invented. The walk-in log line is the guard booking's
own: `book-walk-in drop=1 to=464,-1007`.

## What was NOT changed (stated gaps)

- **Transport spawn/drive numbers:** 85 m spawn-back, 15.0 m/s en route,
  17.0 m/s return drive, 10 m drop distance, 120 m despawn — all as
  shipped.
- **Dropoff points** and the **guard booking mode 0** — untouched.
- **Booking record writes:** `CustodyBookRecord` is byte-identical; the
  booking truthfulness gate, the "No charges on file" line, and the
  keeper window (120 m / 60 s) are unchanged. The transport booking
  still writes while the prisoners are seated, as shipped — only the
  visible ending changes.
- **No escape / struggle behaviour was added.** The no-escape construction
  matches the readable PC source (Arrest Manager has none) — E-9.
- **The cuffed pose during the delivery walk-out** is the shipped booking
  teardown: at booking the prop and the pose task are removed and the
  IsHandCuffed flag stays (`CustodyClearEntry(idx, false)`), exactly as
  the shipped Depart ride-along. The prisoners walk out with the flag
  only — no new presentation was invented for the freed entries.
- **The escort's door point, the direct-load enter/warp ladder, the
  §3.4 fallback, and the loading/seat assignment** are unchanged.
- **The megaphone (B-1)** is parked by his order and untouched.
- **Held rows from the Batch 2 audit that no build closes:** X-12 B-4
  outfits (needs his doctrine ruling), X-16 backup-officer personas
  (no fix ordered), court publication scheduling + case identity
  (no fix ordered), G-D2 cross-session residue (accepted).

## Hardware rows (boot the BF6 tip; selftest.txt + stations.txt)

1. **B-9 follow — take:** Request Transport with an escort, one prisoner.
   The prisoner should walk 1.3 m behind the escort to the van (not
   glued to his side). Stations line `transport escort follow ped=<model>`
   appears once per prisoner. He stays cuffed (prop visible) through the
   whole walk.
2. **B-9 follow — theft:** on the walk-back, let the prisoner fall behind
   (or block him): after two still + > 3 m samples the follow re-issues
   once; a second loss drops him to the direct load. The walk-back must
   never leave him standing mid-route with no task.
3. **B-8 walk-out (van):** transport 1–2 prisoners to MRPD. At the
   dropoff the van stops, both step out, the escort walks them to the
   door and they vanish into the game — the van leaves EMPTY. Stations
   lines `transport deliver walk-out n=<n> atDropoff=1` then
   `transport deliver done n=<n>`. The booking feed ("<name> booked")
   appears while they are still seated, as before.
4. **B-8 walk-out (bus):** same with Request Transport (bus). After the
   walk-out the escort returns to his seat and the bus leaves.
5. **B-8 deliver in place:** strand a transport (reroute the van twice
   so it cannot reach the drop). The records book where it stopped and
   the prisoners step out beside the van (`atDropoff=0`).
6. **B-19 cells walk-in:** on foot at MRPD, prisoner in custody, use the
   cells booking. He should appear at the dropoff with a guard beside
   him and walk in toward the cells corridor — NOT frozen mid-cell.
   Stations line `book-walk-in drop=1 to=464,-1007` after the fade.
   Both stay until you are 120 m away or 60 s pass, then both are the
   game's.
7. **B-19 guard booking (regression):** the seated guard booking must
   behave exactly as before (guard 1.2 m beside, walk-in, same keeper
   window) — the factored spawn is shared, so a regression here convicts
   the factor.
8. **No-freeze sweep:** after any cells booking, the prisoner must never
   stand frozen in the cell; after any transport, no prisoner is left
   standing at the station with no custody state (open the custody menu —
   no orphaned entry).
