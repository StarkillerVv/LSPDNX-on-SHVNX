# PFIX-6 — PF-6: join passenger latch (the BF1 join gap)

**Programme:** LSPDNX pursuit-endings audit fix chain (PF), fix PF-6
(audit §6.1, re-verified by P-P4 §5.2).
**Base:** `137f2330067c28200be1ca640452075d940fdc370f4a90bb3a763258ad93f8dd`
(PFIX-5; reproduced byte-for-byte before the first edit).
**Candidate:** `02740123bd0f756f0fb721675ce326ec1157a5cfb414e862d5a7e24453371967`
· 1,359,872 B · ModuleId `732332532d986fcbf19d89d72ab930ec944b3d69`.
**Source ZIP:** `lspdnx-src-02740123.zip`, SHA-256
`5d89514ee206ce27fbd4822c04d2e9a14d2dc5360c0e0d1ec9817c5e42dc2632` —
every file verified byte-identical to the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.**
> 1,359,872 B is now a **seven-way** collision (`3f830eab` /
> `b15176f3` / `f79af273` / `7842b623` / `3c1e2b7d` / `137f2330` /
> this one). Only the hash tells them apart.

## Delta vs the PFIX-5 tree — exactly 1 file

- `src/backup_pursuit.cpp` — one call in the join branch of
  `PursuitStart`, plus its comment. Nothing else.

## The defect (convicted)

At a fresh start, `PursuitLatchPassengers` seats each passenger
(seats 0..2) in his own suspect slot; the join branch of
`PursuitStart` never called it. A joined suspect's passengers
were never latched, never counted, and had no pursuit endings at
all — while the same car's occupants at a fresh start are full
suspects. PC's membership is per-Ped (E-8); a passenger is a
member or he is nothing, and the join made him nothing by
omission.

## The fix

One call — the join branch now calls
`PursuitLatchPassengers(veh, PursuitNow(), origin)` immediately
after its `PursuitLatchSuspect`, exactly as the fresh branch
does. The function already degrades correctly at the cap (it
breaks when `PursuitFreeSlotIn` finds no slot), so a join into a
nearly full pursuit latches the driver and skips the passengers
— the same degradation a fresh 4-cap latch already has. Joined
passengers get the full per-suspect treatment the fresh latch
gives: own slot, own persona ensure, the 1-in-4 armed roll, and
every pursuit ending (each now logging its PF-0 reason).

Not folded in (the audit notes it, and it is not an endings
gap): the `PursuitDriveIssueFor` passenger drive-task
double-issue (Batch 2 nuance) — a drive-task question that
predates the join gap on the fresh path too.

## Gates

- Base `137f2330` reproduced byte-for-byte before editing.
- Fingerprint audit 5/5; signature audit PASS; post-build checks
  PASS.
- Clean build == incremental build, byte-identical
  (`02740123…` both ways).
- Host suite **182 passed, 0 failed**.
- Self-test census held (no Check call sites added/removed).
  Headline unchanged.

## Hardware rows (StarkillerVv's verdicts)

1. Start a pursuit, then have a second car with passengers join
   it (same origin): stations.txt logs "pursuit: passenger
   latched" for the joiner's passengers, and the panel's live
   count includes them.
2. A joined passenger can now end every way a fresh one can —
   claim, bail, exhaustion, death (`ending 5`), loss — each
   with his own resolve line.
3. Join into a 3-suspect pursuit with a 2-passenger car: the
   driver latches, the passengers degrade off at the cap, no
   error, no fifth slot.
