# CFIX-1 — CF-1: booking clears wanted

**Programme:** LSPDNX custody-chain audit fix chain (CF), fix CF-1
(audit CC-F1 — the audit's largest flag).
**Base:** `bc5cb42f8df8f584f9afc8e25170287eb0af29200e75aa03172462c973a370a6`
(SF chain tip; reproduced byte-for-byte before the first edit).
**Candidate:** `92c909d4e9fd27e20741c9207400ed18c80078e4f56d841e531397d00038ada8`
· 1,359,872 B · ModuleId `e6cbaaf38132142365ce3a891701b4175a1ce240`.
**Source ZIP:** `lspdnx-src-92c909d4.zip`, SHA-256
`d9fd15af3f45a1d52b7d654527fa25078dacf7bd618a3c4954f9665d508fa3e6` —
every file verified byte-identical to the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.**
> 1,359,872 B is now a **sixteen-way** collision. Only the
> hash tells them apart.

## Delta vs the SF-tip tree — exactly 1 file

- `src/custody.cpp` — inside `CustodyBookRecord`'s wrote
  branch: the durable clear rides the booking's own save, the
  live persona is cleared in the same act, and the booked log
  line gains `wanted=cleared` when the flag stood.

## The defect (convicted, CC-F1)

No writer in the chain cleared `wanted` — not arrest, not
booking, not court, not release (CC-P4's full-tree census:
every `wanted = 1` writer writes both stores in the same act,
no copy path can present a 0). PC never clears it either —
but PC's flag feeds *dice* (a resistance chance), while
LSPDNX's is a **deterministic**, dice-free leg of
`ScenarioClassify`: a once-wanted man flees — or shoots, if
carrying — at **every future stop, forever**, until
persona/record eviction. The chain's largest state leak, and
custody is the only system positioned to clear it: booking is
the one point every processed prisoner passes exactly once.

Why booking, per the audit: not arrest (a released unbooked
man must not launder his flag — PC's own release refusal
marks *handover*, not arrest, as the point of no return), and
not court outcome (press-driven court may never process the
case; a dismissal would raise an unanswerable question).
Release does not clear; detain never touches it.

## The fix

In `CustodyBookRecord`, on the slot-obtained branch, beside
the Decision-1 arrests increment:

- `g_recPersons[slot].wanted = 0` before the same
  `RecPersonsSave()` — the clear rides the booking's existing
  save, no new write path.
- The live persona is cleared in the same act via
  `RecLivePersona(seed)` and the tree's direct field-write
  idiom (`lp->wanted = 0`) — **CC-P4 correction C-1 folded
  in**: there is no booking-time mirror helper;
  records_computelink.cpp:375 is the generation-time overlay
  (sole caller GeneratePersona) and calling it would also
  rewrite the live licence/timesStopped/citations. It is not
  called.
- Observability (instrumentation gap 5, landed with this
  fix): the booked line gains ` wanted=cleared` when the flag
  stood — the clear is visible in the log it changes, exactly
  once per booking.

A refused booking (`wrote = false`) clears nothing: the clear
lives inside the slot branch, upstream of the save. (The
refused-booking handover itself is CF-5b's fix, later in this
chain.)

## Gates

- Base `bc5cb42f` reproduced byte-for-byte before editing.
- Fingerprint audit 5/5; signature audit PASS; post-build checks
  PASS.
- Clean build == incremental build, byte-identical
  (`92c909d4…` both ways).
- Host suite **182 passed, 0 failed**.
- Self-test census held (no Check call sites added/removed).
  Headline unchanged.

## Hardware rows (StarkillerVv's verdicts)

1. A wanted suspect (fled a stop, or ALPR-flagged) is
   arrested and **booked**: stations.txt's booked line for
   him carries `wanted=cleared`. Stop him again afterwards:
   he no longer auto-flees/shoots on the wanted leg — he is
   judged on his current facts.
2. A wanted suspect arrested and **released unbooked**: his
   wanted flag stands — the next stop's roll still treats
   him as wanted.
3. A never-wanted suspect booked: no `wanted=cleared` on his
   booked line; everything else about the booking is
   unchanged.
