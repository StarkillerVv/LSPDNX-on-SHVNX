# PFIX-3 — PF-3: surrendered-but-Lost guard + wreck/strip surrender-revoke guards

**Programme:** LSPDNX pursuit-endings audit fix chain (PF), fix PF-3
(audit §4 + the P-P4 §8.1/§8.2 interaction defect as its sibling).
**Base:** `f79af2733c7dc5eabd6d58e6bd36eb9d45a0b048e84cfbe336612af396102a7e`
(PFIX-2; reproduced byte-for-byte before the first edit).
**Candidate:** `7842b623657b67461aff7ba9f34116b3a59a73fece731a4475211443362c2592`
· 1,359,872 B · ModuleId `44f7a22bbc4c19552ce30ea77263d338101cbede`.
**Source ZIP:** `lspdnx-src-7842b623.zip`, SHA-256
`8d66790966b74cb8a92dd538e3114ff7e563179796ee84255476eb5b7e6ff54e` —
every file verified byte-identical to the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.**
> 1,359,872 B is now a **four-way** collision (`3f830eab` /
> `b15176f3` / `f79af273` / this one). Only the hash tells them
> apart.

## Delta vs the PFIX-2 tree — exactly 1 file

- `src/backup_pursuit.cpp` — one condition in Pass 2's loop
  (surrendered suspects refresh `lastVisualAt` and skip the Lost
  test) and one guard on each of Pass 3's wreck and strip-crawl
  legs (`!s.surrendered`).

## The defects (convicted)

**Surrendered-but-Lost.** Pass 2 (visual accounting) ran for every
live suspect, including a **surrendered** one whose claim never
landed. A boxed, engine-off, hands-up suspect whose officer stayed
> 150 m away for 30 s resolved **Lost + wanted**: the visual rule
was evaluated before the Pass-3 surrender hold and resolved him
outright. The visible state (a man standing surrendered beside his
car) and the booking (escaped, wanted) contradicted each other.
PC's escape ladder filters on alive, unarrested suspects **in the
evade task** — a surrendered suspect is in the surrender task, not
evading.

**Surrender revoked by dice (P-P4's kill).** Pass 3's wreck leg and
strip-crawl leg ran *before* the surrender hold, neither guarded
`s.surrendered`, and both conditions persist after the surrender
they produced (the car stays undriveable; the crawl clock keeps
accumulating). A wreck-triggered in-car surrender whose claim was
out of range — the normal case — was **re-rolled at 50% every
beat** (strip: 25% once the crawl clock matured); a lost re-roll
called `PursuitBailSuspect`, clearing `surrendered` and bailing
him. The surrender was revoked by dice within a beat or two; won
re-rolls spammed the "Suspect surrendering in the car" feed/log
lines. The claim survives only for the pinned trigger (its leg
sits below the hold) and for boxed (its trigger is below the hold
too) — neither needed a guard.

## The fix

- **Pass 2:** a suspect whose `s.surrendered` stands refreshes
  `s.lastVisualAt = now` and skips the Lost test. Refresh rather
  than bare skip, so if the surrender later cancels — the Pass-3
  break-and-drive at > 3.0 m/s — his escape clock restarts from
  the cancellation, not from a stale pre-surrender stamp
  (P-P4 §3.2 confirmed the argument). The rejected alternative
  (moving the claim retry ahead of Pass 2) would have moved every
  other suspect's accounting with it.
- **Pass 3 wreck leg:** `if (wrecked && !s.surrendered)` — a
  wrecked surrendered car falls through to the surrender hold,
  which already owns him (speed pinned, claim retried, break
  cancels).
- **Pass 3 strip-crawl leg:** `if (s.stripHit && speed < 4.0f &&
  !s.surrendered)` — same guard, same reason.

One condition in one loop, one condition per leg — the audit's
whole shape.

## Gates

- Base `f79af273` reproduced byte-for-byte before editing.
- Fingerprint audit 5/5; signature audit PASS; post-build checks
  PASS.
- Clean build == incremental build, byte-identical
  (`7842b623…` both ways).
- Host suite **182 passed, 0 failed**.
- Self-test census held (no Check call sites added/removed).
  Headline unchanged.

## Hardware rows (StarkillerVv's verdicts)

1. Box a suspect in until he surrenders in the car, then stay
   > 150 m away for over 30 s without claiming him: he must
   **stay surrendered** — no "Suspect lost" ending, no wanted
   flag, no `reason=no-visual` line for him.
2. Wreck a suspect's car so the surrender roll wins, then stay
   out of claim range: exactly **one** "Suspect surrendering in
   the car" line, and he never bails afterwards — the surrender
   stands until claimed or he breaks and drives.
3. Same for a spike-strip crawl surrender.
4. Break-and-drive: a surrendered suspect who drives off still
   accrues his 30 s escape clock from the break, as before.
