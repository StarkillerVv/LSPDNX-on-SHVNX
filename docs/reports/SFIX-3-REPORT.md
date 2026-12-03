# SFIX-3 — SF-3: filing honesty (ticket spent on filing; events fire for what filed)

**Programme:** LSPDNX traffic-stop audit fix chain (SF), fix SF-3
(audit F-1 + F-16, one seam).
**Base:** `a0d3ea37dad13bba272af760ca7d78fd10c3d34d3706aa90736a85229d2f56fa`
(SFIX-2; reproduced byte-for-byte before the first edit).
**Candidate:** `1215436c15df03272e15c6993bc413bb1eefa51e02244e07588f79f94b5305da`
· 1,359,872 B · ModuleId `567f9374d80e06719d2d960d6af0db3f2b2c595e`.
**Source ZIP:** `lspdnx-src-1215436c.zip`, SHA-256
`e6b2677abeca9f65ec76ee0294160f2bcfd873f8f390e297a87900138c7c493c` —
every file verified byte-identical to the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.**
> 1,359,872 B is now a **ten-way** collision. Only the hash
> tells them apart.

## Delta vs the SFIX-2 tree — exactly 1 file

- `src/ped_menus.cpp` — one pass over `StopIssueTicketCore`:
  the spend, both events and the selection-clear now key on
  the filed set the filing loop collects.

## The defects (convicted, F-1 + F-16)

**F-1.** `SubTicketIssued() = true;` executed *before* the
`RecFileCitation` loop. A fully-refused filing (docket or
person store full) left the encounter's only citation consumed
under a feed line that honestly said "No citations filed."
LSPDFR+ increments `Citations` **once, as part of the ticket
action itself** (T-4) — the count and the ticket are the same
act, so the spent-before-filing shape cannot occur there;
LSPDNX split the act (latch, then per-offence filings) and put
the latch on the wrong side of the split.

**F-16.** The `EV_OFFENCE` loop iterated the *selected* mask
while the filing loop `continue`d past refusals — so on exactly
the partial-failure stops the tally machinery was built to
describe, the journal claimed offences the docket never took.
`EV_TICKET` fired unconditionally too. The feed and log lines
were honest (they print the tally); the journal was not.

## The fix

The filing loop now collects the **filed set** (`filedMask`,
one bit per landed offence — it already knew per-offence
success). Everything downstream keys on it:

- `SubTicketIssued() = true` only when `filedCount > 0`;
- `EV_TICKET` fires only when `filedCount > 0`;
- `EV_OFFENCE` iterates the **filed** mask, not the selected
  one;
- the selection clears only on a landed filing.

Partial filings keep today's behaviour exactly (latch set,
mask cleared — re-issue would double-file the landed
offences). On a fully-refused filing nothing is spent, no
event fires, and the selection stands: "No citations filed"
becomes a **retryable refusal** — the officer can make docket
room and issue again in the same encounter. All three
`ticketIssued` readers (the issue-core guard, the
offence-toggle guard, the Issue Ticket row label) behave
identically or strictly better under the gate (TS-P4 V-9).
The core is shared stop/contact (`SubTicketIssued` is the
shared accessor), so the contact ticket's identical shape is
fixed by the same pass (TS-P4 V-9's completeness note).

Recorded, not changed (audit §4 of TS-3): the citation
*denominator* divergence — PC counts ticket actions, LSPDNX
counts filed cases. Both are internally consistent; the model
itself PLAYS.

## Gates

- Base `a0d3ea37` reproduced byte-for-byte before editing.
- Fingerprint audit 5/5; signature audit PASS; post-build checks
  PASS.
- Clean build == incremental build, byte-identical
  (`1215436c…` both ways).
- Host suite **182 passed, 0 failed**.
- Self-test census held (no Check call sites added/removed).
  Headline unchanged.

## Hardware rows (StarkillerVv's verdicts)

1. Normal ticket (one or several offences, docket has room):
   files, spends, and reports exactly as before.
2. Fill the docket/person store, then issue: feed says "No
   citations filed", the Issue Ticket row does **not** show
   Issued, the offence selection is still standing — free
   docket room and issue again in the same stop: it files.
3. Partial filing (room for some offences only): the filed
   ones land, the ticket spends, and the journal's EV_OFFENCE
   entries name only the offences that filed.
