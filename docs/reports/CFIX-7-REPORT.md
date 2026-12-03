# CFIX-7 — CF-7: keeper release measures from the pair, not the dropoff point

**Programme:** LSPDNX custody-chain audit fix chain (CF),
follow-up fix CF-7 (audit CC-F13), ordered by StarkillerVv
2026-11-16 ("Build CF-7/8/9 too").
**Base:** `774173dc3ece7129b994a85e4e1185f84526e1af5bfc22dafcc1ba7c92edf39f`
(the CF chain tip; reproduced byte-for-byte before the
first edit).
**Candidate:** `6a7ba9e3b6c51be5fca7fe3b313c9e90827e110adf45d0d0f48e95fc69b78bba`
· 1,323,008 B · ModuleId `979b8e08ecf514e403d42eb913f28ee45be61ea6`.
**Source ZIP:** `lspdnx-src-6a7ba9e3.zip`, SHA-256
`6be484965b15343817460d7d928b9c373ff4638515873a935bc60e90554b0cd2` —
every file verified byte-identical to the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.**
> This candidate is 1,323,008 B, exactly the base
> `774173dc`'s size. The hash is the only distinguisher.

## Delta vs the CF chain tip — exactly 1 file

- `src/custody.cpp` — the keeper idle leg's `far`
  measurement only. No other site touched.

## Mechanism (as convicted, CC-F13)

After a booking, the guard + prisoner pair walks into the
station from the dropoff point, but stays the booking
machine's until the keeper window ends: the officer 120 m
away, or the 60 s stamp (`cleanAt`) running out. The idle
leg in `CustodyBookTick` measured the 120 m from the
**dropoff point** (`kCustodyDrops[g_book.drop]`) — where
the pair *started*, not where it *is*. The pair walks
away from that point toward the inside point, so driving
off in the direction they walk put the officer 120 m from
the dropoff while the pair was still right beside him,
and the release landed mid-walk, wherever they stood
(cc4-verification: "the pair can be released mid-walk,
wherever they stand").

## The fix, as built

`far` now measures the officer's distance from the
**pair**: `g_book.prisoner`'s live coords when the handle
exists, falling back to the dropoff point when it is gone
(the audit's exact fallback). Everything downstream is
untouched, per the audit's narrowing:

- The pure rule `CustodyBookKeeperDue` is byte-for-byte
  unchanged, and its `CustodyTransportSelfTest` pin with
  it — `far` is its input; only the input's referent
  moved.
- The 60 s arm stays exactly as stamped at the places.
- The CF-6 keeper-release log line is unchanged —
  `by=far` now means far *from the pair*, `by=time`
  unchanged.

## Gates

- Base `774173dc` reproduced byte-for-byte before editing.
- Fingerprint audit 5/5; signature audit PASS; post-build
  checks PASS.
- Clean build == incremental build, byte-identical
  (`6a7ba9e3…` both ways).
- Host suite **182 passed, 0 failed**.
- Self-test census held (no Check call sites
  added/removed). Headline unchanged.

## Hardware rows (StarkillerVv's verdicts)

1. Book a prisoner at a dropoff, then drive away *along
   the pair's walk-in direction*: the pair is no longer
   released while still near you — stations.txt carries
   `custody keeper-release … by=far` only once you are
   120 m from the pair itself.
2. Book a prisoner and stay near the pair past the
   minute: release still lands on the 60 s arm —
   `custody keeper-release … by=time`.
3. Cells booking (mode 1) behaves the same: the release
   tracks the walking pair, not the MRPD dropoff point.
