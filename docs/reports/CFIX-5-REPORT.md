# CFIX-5 — CF-5a + CF-5b: the two CUS-11 crossings closed

**Programme:** LSPDNX custody-chain audit fix chain (CF), fix
CF-5 (audit CC-F7 + CC-F5 — the CUS-11 residue; the audit
ranks and presents the two halves together, and CC-P4 §3d
proves CF-5b's halves are one interdependent fix).
**Base:** `ae52f1435258cfd4aa5881a55dc6ad122ae07e821485497c63e1e15860f070fe`
(CFIX-4; reproduced byte-for-byte before the first edit).
**Candidate:** `f8aaf8ac9c477d2d7e248eb29ed21f724f86f2e853cadaebc56a0406845fb3e2`
· 1,372,160 B · ModuleId `0635137375124cb9d02066a9bc3c72b3344adce2`.
**Source ZIP:** `lspdnx-src-f8aaf8ac.zip`, SHA-256
`8c4b57d6222cae308b53f94d68f85a8016d3966bda7b5e868eb509a06d493e96` —
every file verified byte-identical to the built tree.

> ⚠ **SIZE — verify by SHA-256, never by size.** This
> candidate is 1,372,160 B (custody.cpp's growth crossed a
> segment boundary again). Unique at this size so far; the
> hash remains the only reliable distinguisher.

## Delta vs the CFIX-4 tree — exactly 1 file

- `src/custody.cpp` — `CustodyBookRecord` (return before the
  clear), the two booking places (re-gate + abort + assert
  log), `PtxDeliverBegin` (per-prisoner return capture +
  refused routing), and the ToDrop second-timeout branch
  (fail instead of deliver-in-place).

## The defects (convicted, CC-F7 + CC-F5)

PC's one bright line: **every silent completion is gated on
the prisoner physically reaching a named place or leaving
the player's awareness — PC never skips the journey.**
LSPDNX crossed it in exactly two places:

1. **Deliver-in-place (CC-F7).** After the transport van's
   90 s timeout, a +25 m relocate, and a second timeout,
   `PtxDeliverBegin(now, false)` booked every prisoner at
   whatever arbitrary roadside point the van had stopped.
2. **The refused booking that still handed over (CC-F5).**
   `CustodyBookRecord` ran `CustodyClearEntry`
   unconditionally and all three call sites ignored its
   return — on a store refusal the entry cleared, the
   prisoner was handed over, and nothing was written.

## CF-5a — deliver-in-place loses the booking

The ToDrop second-timeout branch no longer calls
`PtxDeliverBegin(now, false)`. It logs the refusal
(`transport stuck twice - delivery refused, prisoners
returned unbooked`), runs the transport's own fail funnel
(`CustodyTransportFail(true)` — seated prisoners placed
beside the van, every prisoner returned via
`CustodyTransportReturnPrisoner` to standing custody or
his officer's-car seat, unit released), and posts
"Transport could not reach the dropoff - prisoners
returned, not booked". Nobody is stranded (the entries stay
live; the officer re-drives or re-dispatches) and no booking
exists for a place that isn't a station. `PtxDeliverBegin`'s
false form is retired with its only caller.

## CF-5b — a booking that cannot write cannot hand over

Three coordinated changes (CC-P4 §3d: neither half works
alone for mode 2):

- **`CustodyBookRecord` returns before the clear.** On
  `wrote == false` it posts "Booking not recorded.", syncs
  the records log, and returns false with the entry intact.
  The success path is byte-for-byte the shipped shape.
  (Disclosed detail: the charges-less feed invite now posts
  only on a completed booking — on a refusal it would invite
  filing for a man who was never booked; the entry survives
  for the retry instead.)
- **Modes 0/1 re-gate before the teleport.** Both places
  re-run `CustodyRecordReady(e)` — the starts' own gate —
  before any placement. On failure the new
  `CustodyBookPlaceAbort` fades back in, posts the starts'
  refusal line ("Booking unavailable - no record for this
  ped"), zeroes the pair handles and idles the machine; the
  entry is untouched in its seated/standing state. Both
  places also capture the booking's return as a
  belt-and-braces assert: a false logs
  `custody book-refused-place …` (instrumentation gap 6,
  landed here). Per CC-P4 C-2, the modes-0/1 window is
  practically unreachable and its seed-0 sub-case impossible
  post-gate — this half is defence in depth, stated as such.
- **Mode 2 routes the refused.** `PtxDeliverBegin` captures
  each prisoner's booking return **before** `g_ptx.count`
  is zeroed. A refused prisoner is placed beside the van and
  routed to `CustodyTransportReturnPrisoner` — released from
  the van as a live custody entry at the station, not walked
  out as a booked man; the machine's ped/idx lists are
  compacted to the booked set, and if nobody booked, there
  is no walk-out at all (the van departs empty). This is the
  chain's one live refusal window (gate at commit, delivery
  minutes later against a since-filled store) and it is now
  closed the same way.

## Gates

- Base `ae52f143` reproduced byte-for-byte before editing.
- Fingerprint audit 5/5; signature audit PASS; post-build checks
  PASS.
- Clean build == incremental build, byte-identical
  (`f8aaf8ac…` both ways).
- Host suite **182 passed, 0 failed**.
- Self-test census held (no Check call sites added/removed).
  Headline unchanged.

## Hardware rows (StarkillerVv's verdicts)

1. Ordinary bookings in all three modes (guard place, cells
   place, transport delivery) behave exactly as before —
   booked line, feed, walk-in, keeper window.
2. Transport delivery with a full person store at arrival:
   the refused prisoner steps out beside the van as a **live
   custody entry** (custody page still lists him, unbooked);
   the booked prisoners walk out as before. He can then be
   booked by hand at that station.
3. A transport van that gets stuck twice on the way: the job
   now ends with "Transport could not reach the dropoff -
   prisoners returned, not booked", the prisoners stand
   beside the van in custody, and **no** booking was written
   (check the person cards: Arrests unchanged).
4. Re-dispatch transport for those returned prisoners (or
   drive them yourself): the delivery completes and books
   normally at the station.
