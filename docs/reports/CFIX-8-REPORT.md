# CFIX-8 — CF-8: tackle completion reads "back up", not a bare timer

**Programme:** LSPDNX custody-chain audit fix chain (CF),
follow-up fix CF-8 (audit CC-F14), ordered by StarkillerVv
2026-11-16 ("Build CF-7/8/9 too").
**Base:** `6a7ba9e3b6c51be5fca7fe3b313c9e90827e110adf45d0d0f48e95fc69b78bba`
(CFIX-7; reproduced byte-for-byte before the first edit).
**Candidate:** `cb6265bffe1b57c9f99e1900eedc10fa3fd429e9bd6996a8a60f437db2518160`
· 1,323,008 B · ModuleId `279b34037abed81a07fb278e3f60ba9c956673a4`.
**Source ZIP:** `lspdnx-src-cb6265bf.zip`, SHA-256
`d9c6f4e6fe14b04ff2e9ea50395898c47f946af31cc251574804dc2869585ca7` —
every file verified byte-identical to the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.**
> This candidate is 1,323,008 B — the same size as the
> base `774173dc` AND CFIX-7 `6a7ba9e3`. Three builds, one
> size; the hash is the only distinguisher.

## Delta vs CFIX-7 — exactly 2 files

- `src/custody.h` — `CustodyNatives` gains one probe
  field, `isRagdoll`.
- `src/custody.cpp` — the probe line, the hash-catalogue
  line, and the `kCustTackled` completion condition.

## Mechanism (as convicted, CC-F14)

`CustodyTackle` ragdolls the target for 1,200–2,000 ms
and stamps `e.at = now + 2000`. Its own comment promises
the arrest "completes in the supervision cadence **when
he is back up**" — but the completion leg in the
supervision switch read nothing about the ped: it fired
on `now >= e.at` alone, a pure 2,000 ms timer. The timer
roughly matches the ragdoll it issues, so the exposure
was small — but the condition the comment names was
never read, and the arrest could complete over a man
still on the ground.

## The fix, as built

The leg now completes on:

```
(now >= e.at && !IS_PED_RAGDOLL(ped)) || now >= e.at + 4000
```

- `IS_PED_RAGDOLL` is dev_ng-verified
  (`commands_ped.sch:5261`, hash `0x32dcda1b2f8a0694`)
  and was already probed in-tree by backup_pursuit's EMS
  set; custody's probe table gains the same read
  (`g_cun.isRagdoll`), following the tree's probe-gated
  idiom.
- The hard cap at `e.at + 4000` completes the arrest
  anyway, so a ped stuck in a ragdoll loop can never
  hang the entry.
- **Disclosed fallback:** on a probe miss the read
  degrades to the timer alone — exactly the shipped
  behaviour — rather than blocking completion forever.
- A ped who dies inside the window never reaches this
  leg; the supervision head clear takes him first
  (unchanged).

## Gates

- Base `6a7ba9e3` reproduced byte-for-byte before
  editing.
- Fingerprint audit 5/5; signature audit PASS; post-build
  checks PASS.
- Clean build == incremental build, byte-identical
  (`cb6265bf…` both ways).
- Host suite **182 passed, 0 failed**.
- Self-test census held (no Check call sites
  added/removed). Headline unchanged.

## Hardware rows (StarkillerVv's verdicts)

1. Tackle a fleeing suspect: the "Arrested" feed +
   `tackle-complete` log now land when he is actually
   back on his feet — never while he is still ragdolled
   on the ground (and never more than ~2 s past the old
   timer, the hard cap).
2. Tackle as before in the normal case: completion feels
   the same (the ragdoll's own 1,200–2,000 ms window ends
   inside the deadline in the common case).
3. stations.txt still carries `tackle` at the tackle and
   `tackle-complete` at the completion — the gap between
   them is now the ragdoll's real length, not a flat
   2,000 ms.
