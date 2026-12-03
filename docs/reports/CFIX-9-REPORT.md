# CFIX-9 — CF-9: booking start force-releases a live pair instead of refusing

**Programme:** LSPDNX custody-chain audit fix chain (CF),
follow-up fix CF-9 (audit CC-F6), ordered by StarkillerVv
2026-11-16 ("Build CF-7/8/9 too").
**Base:** `cb6265bffe1b57c9f99e1900eedc10fa3fd429e9bd6996a8a60f437db2518160`
(CFIX-8; reproduced byte-for-byte before the first edit).
**Candidate:** `18fc33ad58d4ddac2976932ed16a30ef4e1333a816f3232906c61a59f789bd30`
· 1,318,912 B · ModuleId `83739b7fd2c43ab4b9ae24f60032716032e924f4`.
**Source ZIP:** `lspdnx-src-18fc33ad.zip`, SHA-256
`49bb0bbcd4563cc43874eb2901e9bbe5f38cf3868f2559ecbd6de961a3d0028e` —
every file verified byte-identical to the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.**
> This candidate is 1,318,912 B — the same size as
> CFIX-SCHED `5d9c8816`. The hash is the only
> distinguisher.

## Delta vs CFIX-8 — exactly 1 file

- `src/custody.cpp` — the pair release factored into
  `CustodyBookReleasePair()`; the idle leg calls it; both
  booking starts force-release instead of refusing.

## Mechanism (as convicted, CC-F6)

Both booking starts (`CustodyBookGuardStart`,
`CustodyBookCellsStart`) refused with "Booking already
in progress" while a previously booked pair was still
live in its keeper window (up to 60 s, or until the
officer left). The refusal's original purpose was E-02:
a start overwrites the `g_book` pair handles, so starting
over a live pair would orphan it. But once a pair is
*booked*, the keeper window only holds the handles for
the walk-in/release theatre — the refusal protected
nothing, and a second seated prisoner could not book on
the same drive to the station.

## The fix, as built

- The idle leg's release block is factored, byte-for-byte
  the same operations, into `CustodyBookReleasePair()`:
  `CustodyBookReleasePed` on guard + prisoner,
  `CustodyBookRingForget` on the prisoner, handles
  (guard / prisoner / veh) zeroed. The idle leg now calls
  it after its unchanged CF-6 log line, so the keeper
  release is behaviour-identical.
- Both starts replace the refusal with the force-release:
  a live pair is released on the spot, then the start
  proceeds through its normal record gate, fade and
  placement. The "Booking already in progress" line is
  gone from the tree.
- E-02's anti-orphan purpose is preserved by
  construction: the handles are always *released* before
  they are reused, never overwritten.
- **Not factored:** `CustodyBookTeardown`'s release is a
  different shape (the prisoner is released only in the
  Hold stage, split by entry ownership) and is untouched,
  as is `CustodyBookPlaceAbort`'s handle zeroing.

## Gates

- Base `cb6265bf` reproduced byte-for-byte before
  editing.
- Fingerprint audit 5/5; signature audit PASS; post-build
  checks PASS.
- Clean build == incremental build, byte-identical
  (`18fc33ad…` both ways).
- Host suite **182 passed, 0 failed**.
- Self-test census held (no Check call sites
  added/removed). Headline unchanged.

## Hardware rows (StarkillerVv's verdicts)

1. Book a prisoner, drive a second seated prisoner to a
   dropoff *inside the first pair's keeper window* (within
   the minute, still nearby) and book him: no "Booking
   already in progress" — the first pair is released
   where it stands (guard + prisoner handed back, walk
   cut short) and the second booking proceeds normally.
2. Same at the MRPD cells door (cells start): the second
   booking proceeds the same way.
3. Book one prisoner and do nothing else: the keeper
   release is unchanged — `custody keeper-release …
   by=far|time` at the window, exactly as before.
4. The first pair's prisoner is never stranded: after the
   force-release he stands as a normal game ped (no
   frozen/kept pair left at the dropoff).
