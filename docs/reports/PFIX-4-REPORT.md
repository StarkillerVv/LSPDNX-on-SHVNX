# PFIX-4 — PF-4: death gets its own ending (kPuEndDead = 5)

**Programme:** LSPDNX pursuit-endings audit fix chain (PF), fix PF-4
(audit §3; P-P4 §4 confirmations folded in).
**Base:** `7842b623657b67461aff7ba9f34116b3a59a73fece731a4475211443362c2592`
(PFIX-3; reproduced byte-for-byte before the first edit).
**Candidate:** `3c1e2b7d88d1e913f001d6f8d81edb6f090681692766cb91cf099a8dc6d30952`
· 1,359,872 B · ModuleId `95430e5e6511207ec537bf105eac514ae6dc69e6`.
**Source ZIP:** `lspdnx-src-3c1e2b7d.zip`, SHA-256
`034cae10da958b30326cd36e7e3de92f5bdadc1f57540cedcbe815d38ef95b32` —
every file verified byte-identical to the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.**
> 1,359,872 B is now a **five-way** collision (`3f830eab` /
> `b15176f3` / `f79af273` / `7842b623` / this one). Only the hash
> tells them apart.

## Delta vs the PFIX-3 tree — 6 files

- `src/backup_pursuit.cpp` — `kPuEndDead = 5`; the Pass-1 death
  check resolves it; the filing's Dead case (session `dead`
  counter, no charge/wanted); the EMS arm re-keyed Wrecked →
  Dead; the close and continuation feed lines; battery pin.
- `src/backup_pursuit.h` — `PursuitLogState.dead`.
- `src/duty.cpp` — the session aggregate's pursuit line gains
  `dead <n>` beside `wrecked`.
- `src/api.h` — the EV_PURSUIT contract comment gains "5 dead".
- `src/callouts.h` / `src/callouts.cpp` — the end-reason enum
  gains `kCoEndChaseDead` ("chase-dead", appended so every
  existing value keeps its number); the stage-20 mailbox switch
  gains `case 5` → outcome 0 with the new reason.
- `src/selftest.cpp` — the reason-count pin moves 41 → 42
  (see Counts, below).

## The defect (convicted)

Suspect death booked as `kPuEndWrecked` everywhere: feed, session
log and durable stats all called a death a wreck; the EMS
casualty arm rode on the wreck value; and the stage-20 mailbox
mapped the value to the callout's outcome 0 under the reason
`chase-wrecked`. A session's records could not distinguish
"suspect died" from "car wrecked" anywhere. PC's end report
tallies **killed** as its own column beside apprehended and
outstanding (E-8). Death was Wrecked's only producer (P-P4 §4.1).

## The fix

- **New ending `kPuEndDead = 5`** — additive to the EV_PURSUIT
  contract (existing consumers read 0–4; no array is sized by
  the ending value and every switch over it has a default,
  P-P4 §4.4).
- The Pass-1 death check resolves `kPuEndDead` (PF-0 reason
  unchanged: `suspect-dead`).
- **Filing:** session counter `dead += 1` (published in
  duty.cpp's aggregate beside `wrecked`); no charge, no wanted;
  `PursuitStatsOutcomeFor(Dead)` → 0 — neither won nor lost
  (PC's "killed" is neither apprehended nor outstanding, and
  LXP12 has no dead counter, so the durable format stays
  byte-stable).
- **EMS arm re-keyed** from Wrecked to Dead — one condition;
  since death was Wrecked's only producer, the arm's caseload is
  unchanged. A wreck with a live driver bails; the casualty at
  the scene is the dead man.
- **Feed:** close line "Pursuit over - suspect dead";
  continuation "Suspect dead - pursuit continues".
- **Mailbox:** stage-20 `case 5` → outcome 0 (unchanged — the
  sweep's all-dead precedent) with the new callout-side reason
  `chase-dead`, so the scene's log stops calling the death a
  wreck too.
- **`kPuEndWrecked` (3) is left producerless and reserved** —
  the same specified-but-unproduced status the callout enum
  carries for `choreo-timeout-end` / `choreo-abort-end`. Nothing
  ever produced a wreck resolution: the vehicle-disabled case
  has always gone to the bail, not to a resolution.

## Counts — one legitimate change, reported per the standing rule

The callout end-reason enum grows 41 → **42** values (the
audit's stated whole cross-system cost: "the callout reason
enum gains one value"). The self-test's pin inside the existing
Check2 (`kCoEndReasonCount == 41`) is updated in place to 42,
with its comment. **No Check call sites were added or removed** —
the self-test census of call sites is unchanged, and the boot
headline is unchanged. The new value is appended at the end of
the enum, so all 41 existing reasons keep their numbers (the
reason is logged by name and not persisted by value).

## Gates

- Base `7842b623` reproduced byte-for-byte before editing.
- Fingerprint audit 5/5; signature audit PASS; post-build checks
  PASS.
- Clean build == incremental build, byte-identical
  (`3c1e2b7d…` both ways).
- Host suite **182 passed, 0 failed**.
- Self-test census held (call sites unchanged; one pin's
  constant updated in place, above).

## Hardware rows (StarkillerVv's verdicts)

1. Kill a fleeing suspect (single-suspect pursuit): feed reads
   "Pursuit over - suspect dead"; stations.txt shows
   `pursuit resolve reason=suspect-dead ending 5` and the
   session pursuit line counts `dead 1`, `wrecked 0`.
2. Multi-suspect: one dies — "Suspect dead - pursuit continues";
   the pursuit stands on the others.
3. The EMS suggestion still arms at the dead suspect's position.
4. Callout chase (stage 20) where the suspect dies: the scene
   ends outcome 0 with `reason=chase-dead` in its end line —
   no longer `chase-wrecked`.
5. A suspect whose car is merely disabled still bails on foot
   exactly as before (no ending-3 or ending-5 resolution).
