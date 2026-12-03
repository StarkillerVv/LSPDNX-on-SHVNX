# CFIX-4 — CF-4: pending-only dedupe on filing

**Programme:** LSPDNX custody-chain audit fix chain (CF), fix CF-4
(audit CC-F4).
**Base:** `a6ed724456b56621b7b616dbc9876912dca36ae313046fcf71652435154587c3`
(CFIX-3; reproduced byte-for-byte before the first edit).
**Candidate:** `ae52f1435258cfd4aa5881a55dc6ad122ae07e821485497c63e1e15860f070fe`
· 1,368,064 B · ModuleId `8d4fca4718cebd51c4903df897c1e0bff7dc22e2`.
**Source ZIP:** `lspdnx-src-ae52f143.zip`, SHA-256
`6b565775351de049f5b337f21fa80361a7f17c6b30e15551122d68fabd6e3fa0` —
every file verified byte-identical to the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.**
> 1,368,064 B is now shared by CFIX-3 and CFIX-4. Only the
> hash tells them apart.

## Delta vs the CFIX-3 tree — exactly 1 file

- `src/records_computelink.cpp` — `RecCaseFindPending`, the
  twin check inside both `RecFile*` wrappers, and the
  "Already on file" branch in both picker rows.

## The defect (convicted, CC-F4)

`RecCaseAdd` appended with no existence check of any kind
(CC-P4 §5a), so two filings of one act — a picker re-press,
or a callout verb plus the picker — both persisted. Once
decided, duplicates count individually in `RecPriorCountIn`,
and priors drive both the conviction roll (85 + 3×priors,
cap 98) and the sentence multiplier (100 + 10×priors, cap
200): duplicate filings **manufacture criminal history**. PC
has no dedupe either, but its delete-by-identifier bug makes
its duplicates drop each other — matching PC's shape would
import the bug without its accidental brake. The audit
argues dedupe as a fix, not a divergence.

## The fix

- **Pending-only scope.** `RecCaseFindPending(seed, kind,
  idx)` finds a twin only among **pending** (state 0) cases.
  While the first filing is unprocessed, a second identical
  filing is mechanically the same act — `RecCase` carries no
  clock to tell two incidents apart (the identity gap CF-10
  addresses next). Once the first is decided, a later
  identical charge is a new incident and files normally.
- **Funnel refusal.** Both `RecFileCitation` and
  `RecFileCharge` check the twin before `RecCaseAdd`: on a
  twin they append nothing, push no journal event, and
  return true — the case *is* on file, so every caller's
  success semantics (ticket tally, callout verbs, pursuit
  evading) stay truthful in substance while the docket stays
  singular. The CF-3 deferred count is not skipped by the
  charge-side early return in any reachable sequence (the
  filing that created the twin already ran it; a booking
  that could stamp the marker requires `CustodyHasCharge`
  false, impossible while a kind-1 twin stands) — the proof
  is recorded in the code comment.
- **The officer is told.** Both CompuTeLink picker rows
  check the twin first and post **"Already on file:
  \<name\>"** instead of a second "filed" line — the picker
  re-press is the common case, and silently succeeding was
  the audited shape.

## Gates

- Base `a6ed7244` reproduced byte-for-byte before editing.
- Fingerprint audit 5/5; signature audit PASS; post-build checks
  PASS.
- Clean build == incremental build, byte-identical
  (`ae52f143…` both ways).
- Host suite **182 passed, 0 failed**.
- Self-test census held (no Check call sites added/removed).
  Headline unchanged.

## Hardware rows (StarkillerVv's verdicts)

1. File a charge from CompuTeLink, then press the same
   charge row again while it is still pending: the feed
   says **"Already on file: …"** and the docket shows one
   case, not two.
2. Process that case in court, then file the same charge
   again: it files normally (a new incident) — decided
   cases do not block.
3. A callout/pursuit filing of an act, followed by the same
   act from the picker while pending: still one case; the
   man's priors at his next court processing count the act
   once.
4. Two *different* charges (or a charge + a citation of a
   different index) file side by side exactly as before.
