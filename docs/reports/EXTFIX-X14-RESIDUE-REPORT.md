# EXTFIX-X14-RESIDUE — the Open Carry records-hit clause tells the truth

**Order:** StarkillerVv, 2026-11-14 ("Fix the X-14 Open Carry line").
**Base:** `911233d572ea43cdf671ca06bcb24e31e072312061011ea56b4b442fad8527c8` (EXTFIX-B7, the extended-scan programme tip).
**Candidate:** `56fa00e075866ca8f486fd8e8d1c4c44df1e7d8f6d337eb5d84a9ee0a98dccab` · 1,163,264 B · ModuleId `59508014…` · badge v0.9.4.
**Source ZIP:** `lspdnx-src-56fa00e0.zip`, SHA-256 `d8e38c17726572fe42d5a03425ccd75dda0e7b12f1fc23dbfeb7f1177b3d444a`, 76 entries.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** This candidate is
> 1,163,264 B, exactly the size of its base `911233d5` (B7). Two delivered
> builds share this size; only the hash tells them apart.

## The defect (EXTENDED-MASTER Delta-4 residue)

EXTFIX-B2 made the Open Carry callout verb read the subject's own firearm
traits. But the failed line's second clause — *"and the ID flags a records
hit"* — still fired for **every** unlicensed carrier, resting on a comment's
population argument (the unlicensed population overlaps the wanted residue),
not on the subject's own wanted flag. An unlicensed, non-wanted carrier was
told there was a records hit when his record had none.

## The fix (the recorded one-line shape)

The clause is now decided by a pure predicate,
`CalloutOpenCarryHitClause(carries, licensed, wanted)` =
`carries && !licensed && wanted`, fed at the site by the subject's own
record: the seed trait pair the verb already reads, plus the persona's
wanted flag read off his resolved record via `FindPersona` with the
`p && p->ready` guard — exactly the generic Check ID branch's read, a few
lines below in the same verb. A read, never a write/ensure.

- **Unlicensed carrier, wanted** → `No permit - and the ID flags a records hit.` (unchanged line, now true).
- **Unlicensed carrier, not wanted** → `No permit.` — the permit failure stands on the unlicensed carry alone; stage (2) and the `f[1]` latch are byte-identical to before.
- **Licensed carrier** (stage 1, "Permit in order") and **no-carry** ("No permit on record") branches: untouched.
- **No resolvable persona:** if the seed itself doesn't resolve, the verb never reaches the failed line — it says "No record available to check against." and the scene waits at stage 0, as shipped. Inside the failed branch (seed resolved), the wanted read is guarded: an unreadable flag enters the predicate as `false`, so the line lands on the no-clause wording `No permit.` — with no record readable behind the subject, no hit is claimed. (`CalloutPedSeed` returns a seed only for a used + ready persona, so the guarded case is belt-and-braces; the guard is what makes the claim impossible rather than merely unreachable.)

The population-argument comment at the site is rewritten to describe the
new condition and to record what it replaced (X-14 residue fix, 2026-11-14).

## Delta vs the `911233d5` ZIP — exactly 3 files

- `src/callouts.cpp` — the clause decision + the site comment; the predicate defined beside `CalloutPedSeed`.
- `src/callouts.h` — the predicate's declaration (needed so the self-test TU can pin it; same pattern as `CalloutNameHas`). This is the one file beyond the brief's callouts.cpp + selftest expectation, and the declaration is the whole of its change.
- `src/selftest.cpp` — the pin (below).

## Self-test

The predicate's full 8-cell truth table is pinned inside the existing
firearm-traits `Check2` (folded in, the B1–B7 pattern): the
(carries, unlicensed, wanted) cell is the clause's only home.
**Census 116, delta 0.** Boot headline `passed=8` preserved.

## Gates

- Base reproduced byte-for-byte before any edit (`911233d5…`, fingerprint 5/5, signature PASS, post-checks PASS).
- Clean build: fingerprint **5/5** · signature **PASS** · post-checks **PASS**.
- Clean == incremental **byte-identical** (`56fa00e0…` both ways).
- Host suite **162/0** — plainly: it covers the pure DLS decision functions only; this fix is pinned by the boot battery and proven by the hardware row below.
- **Rebuilding from the delivered ZIP alone reproduces the delivered NRO byte-for-byte** (verified in a scratch dir).

## Hardware row

At an Open Carry callout, press Check ID on the carrier:

- an unlicensed carrier who is **not** wanted → `No permit.` — no records-hit claim;
- an unlicensed carrier who **is** wanted → `No permit - and the ID flags a records hit.`

Bring stations.txt + selftest.txt (passed=8 expected).
