# CFIX-3 — CF-3: deferred arrest count for late-filed charges

**Programme:** LSPDNX custody-chain audit fix chain (CF), fix CF-3
(audit CC-F3).
**Base:** `a64a5ec4b0e3da262924890dd38527e937fc450ae4c93c31989cdd6450973c53`
(CFIX-2; reproduced byte-for-byte before the first edit).
**Candidate:** `a6ed724456b56621b7b616dbc9876912dca36ae313046fcf71652435154587c3`
· **1,368,064 B** · ModuleId `7c7c080ae1b5ae0339693206646d1f819df260d4`.
**Source ZIP:** `lspdnx-src-a6ed7244.zip`, SHA-256
`66547db3c0f948644ff2902b22cba796d0280161c067e119a136d1cd2fd6f5cf` —
every file verified byte-identical to the built tree.

> **SIZE CHANGE — the collision streak ends here.** This
> candidate is 1,368,064 B (+8,192 over every prior chain
> candidate): the `RecPerson` struct gained a field, shifting
> the records arrays' layout. It is the only candidate at
> this size so far — but keep verifying by SHA-256 anyway;
> later CF candidates stack on this layout.

## Delta vs the CFIX-2 tree — 3 files

- `src/records.h` — `RecPerson.bookedUncounted`.
- `src/records_computelink.cpp` — the marker's pack/unpack
  (bit 24 of persons word 1) and the deferred count inside
  `RecFileCharge`.
- `src/custody.cpp` — `CustodyBookRecord` stamps the marker
  on a charges-less booking, in the booking's own save.

## The defect (convicted, CC-F3)

Decision 1 (his pick, 2026-11-14 — not re-litigated) counts
an arrest only when a charge case exists at the booking
instant: `CustodyHasCharge` is read exactly once, inside
`CustodyBookRecord`. But the booking's own feed line invites
the officer to "file charges from the computer" afterwards —
and that invited filing could never retro-count the arrest:
the case filed, priors accrued, and `arrests` never moved
(CC-P4 §4a: custody's increment is the sole production
writer of the counter). The defect is the timing, not the
rule.

## The fix

- **Marker.** A charges-less booking stamps
  `bookedUncounted` on the person's record in the same save
  as the booking. It packs into **bit 24 of persons word 1**
  — the spare byte above `arrests` (bits 16-23), the same
  trick `arrests` itself used (CC-P4 §4b) — so the persons
  layout and store version are unchanged, and records saved
  before this fix read 0 (nothing owed).
- **Deferred count.** `RecFileCharge`, on a landed charge
  filing, checks the marker: if it stands, it performs the
  deferred `arrests + 1` (same 255 cap as the booking's own
  increment), clears the marker, and saves the persons store
  — exactly once per marker, the clear riding the same
  write. Citations never trigger it (kind 1 only, matching
  `CustodyHasCharge`'s own rule).

The count now lands exactly once per booking regardless of
filing order: filed-before counts at booking (the standing
path), filed-after counts at filing. Known bound of the
specced shape, disclosed: the marker is one bit, so two
charges-less bookings before any filing owe one deferred
count between them — that is the audit's named shape (the
alternative, deriving the debt at filing time, is not
derivable from anything the record keeps).

## Gates

- Base `a64a5ec4` reproduced byte-for-byte before editing.
- Fingerprint audit 5/5; signature audit PASS; post-build checks
  PASS.
- Clean build == incremental build, byte-identical
  (`a6ed7244…` both ways).
- Host suite **182 passed, 0 failed**.
- Self-test census held (no Check call sites added/removed).
  Headline unchanged. The pack/unpack roundtrip batteries
  pass with the new bit (marker defaults 0 in every existing
  fixture).

## Hardware rows (StarkillerVv's verdicts)

1. Arrest a man with **no** charges filed, book him (feed
   shows the "file charges from the computer" line), then
   file a charge from CompuTeLink: his person card's Arrests
   count goes to **1** at the filing.
2. File the charge **before** booking instead: the count
   lands at the booking, as today — and the later filing of
   a second charge does not add another (marker never
   stood).
3. Book charges-less, then file only a **citation**: no
   arrest count (citations never trigger it); file a charge
   afterwards: the count lands then.
4. Save/reload across the booking→filing gap: the owed count
   survives (the marker is durable) and still lands at the
   filing.
