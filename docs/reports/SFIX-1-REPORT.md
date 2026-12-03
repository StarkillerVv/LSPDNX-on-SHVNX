# SFIX-1 — SF-1: book the refused-latch flee (+ G-1 refusal logging)

**Programme:** LSPDNX traffic-stop audit fix chain (SF), fix SF-1
(audit F-4; TS-P4 corrections C-1 and C-3 folded in; the G-1
instrumentation gap rides with it, as the audit pairs them).
**Base:** `02740123bd0f756f0fb721675ce326ec1157a5cfb414e862d5a7e24453371967`
(PFIX-6, the PF chain tip; reproduced byte-for-byte before the
first edit).
**Candidate:** `b45ca51fdecb5cdddcb946b6ac0ce5bb405c6777faaca2850128eba30c7d9029`
· 1,359,872 B · ModuleId `7174e259b0e5a4e47714724f597d22a8a58b8263`.
**Source ZIP:** `lspdnx-src-b45ca51f.zip`, SHA-256
`2f9916aa7abf24ab0789b97d3e1ffc4c35d7b6ce35a6851b4405f84f182fe1db` —
every file verified byte-identical to the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.**
> 1,359,872 B is now an **eight-way** collision (the whole PF
> chain plus this one). Only the hash tells them apart.

## Delta vs the PFIX-6 tree — 3 files

- `src/backup_pursuit.cpp` — the two unlatched writer variants
  beside the latched writers.
- `src/backup_pursuit.h` — their declarations.
- `src/pullover.cpp` — the refusal branch inside
  `StopScenarioFleeCar`: log + book, then return false as before.

## The defect (convicted, F-4)

`StopScenarioFleeCar` runs `StopEnd(kStopFled)` first, then the
wander, then `PursuitStartFromStop`. A refused latch (origin
mismatch — a callout pursuit live; pair already latched; no free
slot) returned false to a stop that no longer existed: **no
wanted write, no evading charge** — the flee booked nothing under
any outcome, and backup's deferred dismissal fell to the
supervision sweep over an unbooked fugitive. On PC the case
cannot exist: the flee conversion always builds the chase with
driver + all passengers and sets the fled flag (T-11) — the
booking is inseparable from the flee. And the refusal was logged
on only **one of five** flee-car paths (G-1, widened by TS-P4
C-3: the standoff no-exit degradation at pullover.cpp:2856 also
discards the return).

## The fix

Inside the funnel, on `!PursuitStartFromStop(...)` (the one seam
all five flee-car callers pass through):

1. **Log** — `StopLogCp("scenario=flee car (no pursuit latch)")`,
   in the funnel per G-1's spec, covering all five paths; the
   shoot-car caller keeps its more specific "fire unowned" line
   as well.
2. **Book** — the evading charge and the wanted write, via
   **unlatched variants of the pursuit's own writers**
   (`PursuitFileEvadingUnlatched` / `PursuitWriteWantedUnlatched`):
   the writers touch only ped / personaSlot / seed / origin, so
   a stack suspect record carries the flee into the exact
   latched bodies — X-4 persona force (ensure-and-generate,
   Gate C) included — with the origin pinned to
   `kPuOriginStop`, so the charge is "Fleeing Traffic Stop",
   the name a stop latch's own filing would use. No duplicated
   filing logic anywhere.

**Owned asymmetry (TS-P4 C-1, and StarkillerVv's order covers
it):** this books **both** writes at refusal, which is strictly
more than a taken-latch lost ending books (wanted only — and
since PF-1, a given-up ending books neither; a wrecked ending
books neither either). The taken-latch path splits its booking
by ending; a refused flee has no ending, so it is booked whole,
as "the flee completed uncaught". This is a booking decision,
not parity, and the report does not present it as parity.
No double-booking: within one flee the funnel runs once
(TS-P4 V-3); a later, distinct flee by the same driver is a
second offence, not a double-book.

Residue accepted and stated by the audit: a shoot-car refuser
keeps the pistol the gate gave him — he is at least a wanted man
with an evading charge; the fire stays unowned, as logged.
Backup needs no change: the sweep dismissal stands, now over a
properly booked fugitive. The entities-gone return (nothing
exists to book) is unchanged and silent, as before — TS-P4 V-2
confirms the reachable refusal set is the three latch shapes.

## Gates

- Base `02740123` reproduced byte-for-byte before editing.
- Fingerprint audit 5/5; signature audit PASS; post-build checks
  PASS.
- Clean build == incremental build, byte-identical
  (`b45ca51f…` both ways).
- Host suite **182 passed, 0 failed**.
- Self-test census held (no Check call sites added/removed).
  Headline unchanged.

## Hardware rows (StarkillerVv's verdicts)

1. Flee a stop while a callout pursuit is live (the origin
   refusal): stations.txt shows `scenario=flee car (no pursuit
   latch)`; the driver's record carries the **Fleeing Traffic
   Stop** charge and the **wanted** flag (check him on
   CompuTeLink / a later encounter).
2. Same refusal via slots-full and pair-already-latched: same
   booking, same log line.
3. A normal taken latch books exactly as before — charge at an
   arrested ending, wanted at a lost ending, nothing duplicated
   from the refusal path.
4. The standoff no-exit degradation flee now logs the refusal
   line too (it was one of the silent four).
