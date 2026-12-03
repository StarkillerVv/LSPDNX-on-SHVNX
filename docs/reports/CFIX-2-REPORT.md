# CFIX-2 — CF-2: booking stamp for the F-1 Prison Transport poll

**Programme:** LSPDNX custody-chain audit fix chain (CF), fix CF-2
(audit CC-F2).
**Base:** `92c909d4e9fd27e20741c9207400ed18c80078e4f56d841e531397d00038ada8`
(CFIX-1). Base reproduction note: the first CF-2 cycle was
interrupted by a service restart that wiped `/tmp` (including
the old candidate script); the base was re-proven by building
the CF-1 source ZIP (`lspdnx-src-92c909d4.zip`) standalone —
it reproduces `92c909d4…` byte-for-byte, post-checks PASS —
and a tree diff confirmed the CF-2 delta touches exactly the
five files below. The candidate script now lives durably at
`~/workspace/auditfix/candidate.sh`.
**Candidate:** `a64a5ec4b0e3da262924890dd38527e937fc450ae4c93c31989cdd6450973c53`
· 1,359,872 B · ModuleId `1a2516251729a66d0a4f81391ee40fdc0e3dee66`.
**Source ZIP:** `lspdnx-src-a64a5ec4.zip`, SHA-256
`ac7e00873066417d44aa9775b58f151695b91587f74342d8742fce0c04cf57d6` —
every file verified byte-identical to the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.**
> 1,359,872 B is now a **seventeen-way** collision. Only the
> hash tells them apart.

## Delta vs the CFIX-1 tree — 5 files

- `src/custody.h` / `src/custody.cpp` — the last-booking
  stamp {seed, at} + its read-only accessors.
- `src/callouts.h` — two scene fields (claimSeed / claimAt)
  and one appended end reason, `kCoEndPrisonerNotBooked`.
- `src/callouts.cpp` — the claim latch, the stamp-gated
  stage-2 poll, the reason's name ("prisoner-not-booked").
- `src/selftest.cpp` — the end-reason count pin updated in
  place inside its existing check (42 → 43; no call sites
  added/removed — the PF-4 pattern).

## The defect (convicted, CC-F2)

F-1 Prison Transport's stage-2 poll ended the scene
`CalloutEndScene(1, true, kCoEndArrestVerb)` — arrest-success —
on **any** custody-entry clear: the officer releasing the
prisoner mid-delivery, the prisoner dying in custody, and the
off-duty teardown all satisfied it identically. A
silent-complete at the seam: the ending was satisfied by a
state (entry absence) reachable through at least three
non-booking paths.

## The fix

The poll now reads entry *disposition*, not absence:

- **The stamp.** `CustodyBookRecord` — the one funnel all
  three booking modes pass (CC-P4 §2c: exactly three call
  sites) — writes a custody-owned last-booking stamp
  {seed, game-timer ms} on `wrote`, exposed read-only as
  `CustodyLastBookedSeed()` / `CustodyLastBookedAt()`.
- **The claim latch.** When the F-1 claim moves the scene to
  stage 2, the scene latches the subject's persona seed and
  the claim time (`claimSeed` / `claimAt`, plain scene
  members cleared by the funnel's struct reset).
- **The poll.** Entry gone (and the booking sequence not
  owning him) ends outcome 1 **only** when the stamp names
  the latched seed at or after the claim time. Otherwise the
  scene ends on the new non-arrest ending
  `kCoEndPrisonerNotBooked` (outcome 0). The `g_book`
  ownership hold is exactly as before.

**Why not EV_BOOKED** (the audit's considered-and-rejected
alternative, CC-P4 §2b): the journal is a 32-slot ring with
no reader and no per-consumer cursor — a poll that must not
miss its event cannot ride a ring that wraps under ordinary
play. EV_BOOKED still pushes at the booking, as before; the
stamp is the in-tree contract.

**Disclosed pick — the new end reason.** The audit specifies
the ending's family ("its non-arrest ending, the
subject-lost family") and outcome class, not an enumerator.
No existing reason names this ending honestly
(choreo-vanished claims a vanish — wrong for a deliberate
release; sweep-dead claims a death), so one was appended,
`prisoner-not-booked`, at the enum's end — the PF-4
precedent. The reason count moves 42 → 43 and its boot pin
was updated in place; the self-test call-site census is
unchanged.

## Gates

- Base `92c909d4` reproduced byte-for-byte (from its source
  ZIP, standalone clean build — see the base note above).
- Fingerprint audit 5/5; signature audit PASS; post-build checks
  PASS (asserted from the clean build's own output).
- Clean build == incremental build, byte-identical
  (`a64a5ec4…` both ways).
- Host suite **182 passed, 0 failed**.
- Self-test census held (no Check call sites added/removed);
  the end-reason count pin moved 42 → 43 with the appended
  reason, disclosed above. Headline unchanged.

## Hardware rows (StarkillerVv's verdicts)

1. Prison Transport: claim the prisoner, drive him to a
   station, book him — the call ends as a successful arrest
   exactly as before (callout log reason `arrest-verb`).
2. Claim the prisoner, then **release** him mid-delivery:
   the call now ends `prisoner-not-booked`, **not** as an
   arrest success.
3. Claim the prisoner and let him die in custody (or go
   off duty with him unbooked): the call ends
   `prisoner-not-booked`, never arrest-success.
4. Book an unrelated prisoner at a station while an F-1
   transport is live: the F-1 call does **not** end — the
   stamp names the other man.
