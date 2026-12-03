# CFIX-10 — CF-10: court identity (filed play-clock stamp)

**Programme:** LSPDNX custody-chain audit fix chain (CF), fix
CF-10 (audit CC-F12, identity half).
**Base:** `f8aaf8ac9c477d2d7e248eb29ed21f724f86f2e853cadaebc56a0406845fb3e2`
(CFIX-5; reproduced byte-for-byte before the first edit).
**Candidate:** `57dc923ea0b1aa69c290f5650938748fb321798920caeb4d27c12b8426075f40`
· 1,372,160 B · ModuleId `03361c9d7930be3036f1b7e5c83474fb60469bad`.
**Source ZIP:** `lspdnx-src-57dc923e.zip`, SHA-256
`2682a1268441095673c51b4f8eaabdb7d4fb8984c7979c46c15ccfbf555b99cd` —
every file verified byte-identical to the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.**
> 1,372,160 B is now shared by CFIX-5 and CFIX-10. Only the
> hash tells them apart.

## Delta vs the CFIX-5 tree — 2 files

- `src/records.h` — `RecCase.filedAt`.
- `src/records_computelink.cpp` — the stamp packed into the
  state word's spare bits, written at `RecCaseAdd`, and the
  filed-age suffix on the court list label.

## The defect (convicted, CC-F12 identity half)

`RecCase` was {seed, kind, idx, fine, state, jail, susp,
used} — no ID, no date, no linkage. LSPDFR+'s one structural
advantage is the time axis: its identity is a composite
(name + DOB + crime + **filing timestamp**), so two filings
of the same charge are distinguishable *as filings*. LSPDNX
could not tell two filings apart at all — the gap CF-4's
pending-only dedupe scope is shaped by (with no clock on the
case, a pending twin is mechanically the same act).

## The fix

- **The stamp.** `RecCaseAdd` — the one funnel every filing
  in the tree passes — stamps `filedAt = g_playClockSec`
  (the play clock, the tree's own time unit; the audit's
  named shape). Every case filed from this build carries
  its filing moment.
- **No layout change.** The stamp packs into the spare bits
  of the state word (state needs 3 bits; the stamp takes
  the 29 above, clamped — ~17 years of accumulated play),
  so the docket layout marker and store version are
  unchanged: cases saved before this fix decode identically
  with a 0 (unstamped) stamp, and nothing is wiped.
- **The label.** The Court pending list now renders the
  filed age beside the name/charge/fine:
  " · filed just now" / " · filed 12m ago" /
  " · filed 2h 05m ago", computed at render from the play
  clock. Unstamped (pre-CF-10) cases show no suffix. Two
  filings of the same charge now read as two filings.

Not built (the audit's own boundary): the arrest-link half
of CC-F12 — tracing a case to the custody entry / stop /
callout that produced it — is **not buildable at this
size**: the filing sites hold no common provenance token to
stamp, and the custody entry carries no provenance field.
It stands as the remaining gap after CF-10, recorded in the
audit for a future provenance pass.

The scheduling half of CC-F12 is the separate CFIX-SCHED
candidate, built next in this chain on StarkillerVv's
2026-11-16 ruling (adopt PC scheduling).

## Gates

- Base `f8aaf8ac` reproduced byte-for-byte before editing.
- Fingerprint audit 5/5; signature audit PASS; post-build checks
  PASS.
- Clean build == incremental build, byte-identical
  (`57dc923e…` both ways). (One compile fix was needed
  mid-cycle: the age-suffix helper is templated on the
  label's StrBufT capacity — the row label is a 192-char
  buffer, not the 640-char StrBuf.)
- Host suite **182 passed, 0 failed**.
- Self-test census held (no Check call sites added/removed).
  Headline unchanged.

## Hardware rows (StarkillerVv's verdicts)

1. File a charge and a citation, open Court: both rows show
   " · filed just now"; keep playing and reopen later —
   the ages advance on the play clock ("filed 12m ago").
2. Two filings of the same charge against the same man
   (file, let it be decided, file again): the pending list
   shows the new filing with its own age — the two filings
   are distinguishable.
3. A docket saved before this build loads with its cases
   intact; those rows show no age suffix (unstamped), and
   processing them works exactly as before.
4. Save and reload: filed ages survive (the stamp is
   durable) and keep advancing from the same origin.
