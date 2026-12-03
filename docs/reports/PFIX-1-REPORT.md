# PFIX-1 — PF-1: PUR-14 (GivenUp trigger hygiene + disengage booking)

**Programme:** LSPDNX pursuit-endings audit fix chain (PF), fix PF-1
(audit §2; P-P4 §1 corrections folded in).
**Base:** `3f830eab694de382f77a42812d087e39032844829e279cabf6de67cfadf5240b`
(PFIX-0; reproduced byte-for-byte before the first edit).
**Candidate:** `b15176f3a8e1009e8796ab8e71dabf3c2195b62f6feccc6f79041eb78f8100ec`
· 1,359,872 B · ModuleId `46cc26fd771e4dd263eef23b06386fcdb594a679`.
**Source ZIP:** `lspdnx-src-b15176f3.zip`, SHA-256
`8a6be34a9c0d648fec1c3dd25224c686b9e8205c3f24845ee43db01a7189059f` —
every file verified byte-identical to the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.**
> 1,359,872 B is shared by PFIX-0 (`3f830eab`) and this candidate
> (`b15176f3`). Only the hash tells them apart.

## Delta vs the PFIX-0 tree — exactly 1 file

- `src/backup_pursuit.cpp` — two sustain counters in
  `PursuitState`; the Pass-0 producers gated on them; GivenUp
  split out of Lost's filing case (files nothing);
  `PursuitStatsOutcomeFor(kPuEndGivenUp)` 2 → 0; the boot
  battery's hardcoded expectation moved with it (P-P4 §1.6);
  the feed line's text; stale comments corrected.

## The defect (convicted, PUR-14)

The "Pursuit terminated - suspect wanted" line had exactly three
producers — `!g_core.onDuty` and `IS_ENTITY_DEAD(officer)`, each
sampled **once** on the 500 ms beat, and `PursuitEndFromCallout` —
and GivenUp then booked the full escape package (wanted write +
session lost + durable lost) on **every** live suspect through the
filing path it shared with Lost. A one-beat duty/death flicker
ended a healthy close pursuit for all suspects at once and filed
each of them as an escapee. No distance path to GivenUp exists.

## The fix — two halves

**Trigger hygiene.** Both tick producers now require the state to
hold on **two consecutive beats** (`givenUpDutyBeats` /
`givenUpDeadBeats` in `PursuitState`, the tree's own
`depStillBeats >= 2` idiom; reset on any beat where the state
does not hold; zeroed with the state at close/start, so they
cannot leak into the next pursuit). A genuine off-duty or death
persists indefinitely and costs exactly one beat (500 ms); a
one-beat flicker closes nothing. **No suspect-state guard,
deliberately:** PC's terminate frees even a surrendered suspect
(E-11) — the defect was the spurious firing and the booking,
never that GivenUp can fire. The callout producer keeps no guard:
its independent surface (the Dispatch End verb) is a deliberate
press, PC's terminate shape.

**Booking.** GivenUp files **nothing** per suspect — no wanted
write, no charge, no session `lost`, and
`PursuitStatsOutcomeFor(kPuEndGivenUp)` → 0 (neither won nor
lost), so duty.cpp's session aggregate stops folding terminations
into `lost` by construction. The LXP12 durable format is
untouched (it has no given-up counter). What stands unchanged:
the close itself, the `EV_PURSUIT` event, and mailbox value 4 —
the callout scene still maps it to outcome 2 with its own
`chase-givenup` reason, which is the scene's booking of its own
ending, not a suspect record. The feed line now reads
**"Pursuit terminated"** — it drops the wanted claim it no
longer performs.

P-P4 §1.5 verified no runtime consumer depends on the old
filing (mailbox, EV_PURSUIT, duty aggregate, durable counters,
wanted readers); §1.6's seam addition — the boot battery's
literal `PursuitStatsOutcomeFor(kPuEndGivenUp) != 2` expectation —
is updated to `!= 0` in this same build.

## Gates

- Base `3f830eab` reproduced byte-for-byte before editing.
- Fingerprint audit 5/5; signature audit PASS; post-build checks
  PASS.
- Clean build == incremental build, byte-identical
  (`b15176f3…` both ways).
- Host suite **182 passed, 0 failed**.
- Self-test census held (no Check call sites added/removed in
  `selftest.cpp`; the moved expectation lives inside the existing
  `PursuitLatchSelfTest` battery). Headline unchanged.

## Hardware rows (StarkillerVv's verdicts)

1. **The PUR-14 repro:** in a close pursuit, flicker off duty
   for a single beat (or any one-beat duty/death transient):
   the pursuit must NOT end. Sustained off duty (≥ 2 beats,
   ~1 s): it ends, feed reads "Pursuit terminated", and
   stations.txt shows `reason=givenup-off-duty`.
2. After a terminated pursuit, check the suspects' records:
   **no wanted flag, no lost count** — the session summary's
   pursuit line no longer folds the termination into `lost`.
3. Officer death mid-pursuit: same disengage, log names
   `givenup-officer-dead`; suspects carry no booking.
4. Dispatch End on a chase-linked callout: pursuit terminates
   immediately (no sustain — deliberate press), log names
   `givenup-callout-end`, scene still books `chase-givenup`.
