# TAKE-OUT-OF-VEHICLE-REPORT — Custody row 6 gains "Take Out of Vehicle" (prep 5)

**Order:** StarkillerVv's pick, queued 2026-11-13 — prep
`~/workspace/lspdnx-parity-audit/WEEKEND-FIX-PREP-5-TAKE-OUT.md`. The gap
his question found: a custody ped placed in a vehicle could only leave
the seat via booking or a full Release. The movement verbs already
refused a seated ped with "Remove ped from vehicle" — now a verb
performs the removal, and custody is kept.

**Candidate:** `7e59bc7d9cc2f21e48bf5eca99c4db1d5bf365ffc145815a1e086ad603275a03`
· 1,101,824 B · ModuleId `01558bc679dbc33fcc610bf0ee01f4a267a9fd4d`
· base: the untouched tree first reproduced
`5462a00392221b7a0aee931e2e2ad423034d1ff7c037cab658831b5e8bb8727b`
byte-for-byte; badge stays v0.9.4.

⚠ **Size collision:** 1,101,824 B is now **six-way** among the NROs in
`~/workspace` — `68973ffb`, `d1bfc9c8` (closed script-play takeover-era),
`bf13c0c6` (bridge Amendment 1), `390f3aea` (pullover-gate removal),
`5462a003` (the base), and this candidate. The SHA-256 is the only
identity.

**Gates:** fingerprint 5/5 · signature PASS · post-checks PASS · clean ==
incremental byte-identical (the incremental recompiled 11 units — every
custody.h includer) · host suite **160 passed / 0 failed**, unchanged —
the suite covers the pure DLS functions; the custody live paths are not
host-covered, and this build's proof is the hardware rows below · census
**114, unchanged** (Check 9 / Check1 10 / Check2 95 — the change adds no
self-test call sites).

**Manifest diff vs the `5462a003` ZIP:** the 76-file list is identical;
contents differ in exactly two files — `src/custody.cpp` and
`src/custody.h`. The bridge, the pullover-gate state and the whole
weekend stack are byte-identical to the base.

## The verb

**Row 6, per entry state** — what the row was and what it is now:

| Subject's entry state | Row before | Row now |
|---|---|---|
| `kCustSeated` | "Place in Vehicle" / value "Seated"; pressing it refused "Ped is already in a vehicle" | **"Take Out of Vehicle"** / value "Seated"; pressing it runs `CustodyTakeOut()` |
| Every other state (no entry, detained, arrested, held, follow, entering, transport, tackled) | "Place in Vehicle" / value "Place"; `CustodyPlace()` with its shipped refusals | Unchanged — same label, same value, same `CustodyPlace()` |
| `kCustExiting` (new, transient) | — | "Place in Vehicle" / value "Place"; `CustodyPlace()` now refuses "Ped unavailable" while the exit completes (≤ the 5 s deadline) |

Activation dispatches on the page subject's entry: seated →
`CustodyTakeOut()`, anything else → `CustodyPlace()`. `CustodyTakeOut()`
re-checks defensively: no entry → "Not in custody - detain or arrest
first" (CustodyPlace's own wording); `kCustTransport` → "Transport
already pending" (the prep's mirrored refusal); any other non-seated
state delegates to `CustodyPlace()` so its wording stays single-sourced.

**The exit:** `TASK::TASK_LEAVE_VEHICLE(subject, e.veh, 0)` — the exact
call `CustodyRelease()`'s seated leg uses (custody.cpp:1464; the new call
is :1431), same flags, probed via the same `g_sn.leaveVeh`. One task
issuance, one frame — nothing else is tasked alongside it. The entry
moves to the new interim state **`kCustExiting` = 10** with a 5 s
deadline (`e.at`), the `kCustReleasing` leg's own shape.

**Completion** is supervised on the existing 500 ms cadence
(`CustodySupervise`), in a new `kCustExiting` leg modelled on
`kCustReleasing`:

- Exit complete = the tree's honest read, `IS_PED_IN_ANY_VEHICLE(ped,
  false)` false (probe-gated on `g_p2n.inAnyVeh`) — never the sticky
  `GET_VEHICLE_PED_IS_IN`. On completion the entry settles through
  **`CustodyToStanding`**: `state = e.base` (detained/arrested on foot),
  `e.veh = 0`, `e.seat = -1`, hold/watch reset, the leaving task cleared,
  and the cuffed package re-presented if the entry's cuff decision wants
  it. Stations log: `takeout` at issuance, `takeout-done` at the settle.
- **Vehicle gone mid-exit:** a deleted vehicle reads him out on the same
  honest read, so the settle is identical (ToStanding clears veh/seat
  regardless). If the read somehow still holds him at the deadline with
  no vehicle standing, the deadline settles him through ToStanding with
  no teleport — there is nothing to stand beside.
- **Still seated at the deadline** (the leave task refused): the
  `kCustReleasing` leg's teleport — he is placed beside the car
  (`veh.x + 2.0f`) — then the same ToStanding settle. He stays in
  custody, on foot, either way.
- While exiting, the cuffed presentation is maintained on the cadence,
  as in the Entering leg ("the package rides the move").

**Cuff decision untouched:** nothing in the verb or the leg reads or
writes `e.cuffed`. A cuffed prisoner exits cuffed and is re-presented
cuffed by the settle; an uncuffed one exits uncuffed. Only the
Cuff / Uncuff row changes the decision mid-custody — the custody cuff
rule stands.

## The new state, censused against every existing consumer

`kCustExiting` is transient (one leave task, ≤5 s), so each state
consumer was checked; the ones that gained the state sit beside
`kCustTackled`/`kCustReleasing` in their "Ped unavailable" class:

- **Gained `kCustExiting`:** `CustodyMoveGate` (Grab/Follow refuse "Ped
  unavailable" mid-exit — the "Remove ped from vehicle" refusal is
  unchanged for seated/entering), `CustodyCuffToggle`, `CustodyPlace`,
  `CustodyTransportRequest`, the transport batch-eligibility loop (a
  mid-exit prisoner is not a batch candidate), `CustodyCellsContext` and
  the `CustodyHolds` cells leg (a mid-exit ped is not yet an on-foot
  prisoner at the cells point).
- **`CustodyRelease`:** its seated branch now also takes `kCustExiting`
  — a Release pressed mid-exit converts the take-out into the release:
  the same leave call re-issues (one task, that frame), the state
  becomes `kCustReleasing`, and the shipped leg completes the unwind.
- **Deliberately unchanged:** `CustodyPedBusy` (seated and releasing
  are not "busy" either; exiting sits with them), `CustodyArrestClassify`
  (a detained entry mid-exit upgrades its base in place and lands
  arrested on foot — the shipped escort-upgrade shape: only his base
  changes), the booking contexts (the dropoff hand-over requires
  `kCustSeated` exactly; an exiting entry is not bookable), the
  duty-off unwind (state-generic: it clears every entry), and the
  Grab/Follow "Remove ped from vehicle" wording — it still names
  exactly what row 6 now does, so the wording needs no change.
- `CustodyStateText` gains "Leaving vehicle" for the Subject row.

Out of scope, per the prep: booking (dropoff removal) and Release's own
seated leg are otherwise untouched.

## Hardware proof rows (prep 5, verbatim)

1. Arrest + cuff a ped, Place in Vehicle, Take Out of Vehicle → he
   exits, stays cuffed, custody entry intact (menu shows his on-foot
   state), Grab works immediately after.
2. Two prisoners seated → take out one → only the subject exits; the
   other stays seated with his entry unchanged.
3. Place → take out → place again (same or another car) → clean
   re-entry, correct seat, no stuck "Seated" state.
4. His scene flow end to end: place him, run checks, Take Out,
   Release → he walks free on the spot, no record written. (And the
   pre-existing shortcut — Release straight from the seat — still
   behaves exactly as today.)

Source-proven only until these run.
