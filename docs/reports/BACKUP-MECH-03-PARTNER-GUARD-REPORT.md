# Backup mechanics #3 — partner prisoner guard = nearest, not first

Candidate: `7cfbccddd4430de300d17539dcb201be880bfbef60b7feccf9c668ac59002812`
· 1,105,920 B · ModuleId `1b8d32efbc80f54b2191a5b12ae7e87a5f3fb248`
Base: `6ffcdd370924ffc3d25021083cf893c2301ef008f6a19607b414b6ecb55f3702`
(clean-built and reproduced byte-for-byte before any edit; badge stays
v0.9.4). Source: proposal #3 in
`~/workspace/lspdnx-parity-audit/BACKUP-MECHANICS.md` ("Pick the
distance-nearest custody entry within 20 m", axis 4) and disagreement 4
in `mechanics-lspdnx.md`. Items #1 (response speeds) and #2 (arrival
ramp) are untouched — see the manifest note below.

⚠ Size collision: 1,105,920 B is four-way among delivered NROs in
`~/workspace` (`5956ab2c`, `6ffcdd37` — the base, `d606691d`, and this
candidate `7cfbccdd`). The SHA-256 is the only identity.

## A framing note (what is actually selected)

The partner is a single officer (`g_bk.partnerPed`); there is no pool
of officers to pick from. The selection this fix changes is **which
prisoner the partner guards**: the eligible set the code scans is the
custody array, and distances are measured from the **player**. That is
the proposal's own text ("distance-nearest custody entry within
20 m"), and it is what makes FEATURES' "guards your nearest prisoner"
true — disagreement 4 is resolved on the document's side.

## The selection site and its old rule, precisely

`BackupPartnerTick` in `src/backup_pursuit.cpp` (partner stage 2,
player and partner both on foot; branch priority in the tick: riding
with the player > traffic-stop post > **prisoner guard** > shoulder
follow). The old prisoner-guard scan:

- Scans custody slots `0 .. kCustodyCap−1` (cap 4) **in slot order**.
- Skips entries with `state == kCustFree`, a null ped, or a ped that
  no longer exists. Those skips are the whole eligibility test.
- The **first** remaining entry is the only candidate ever examined —
  the loop `break`s unconditionally after it. If that entry's ped is
  strictly within 20.0 m (2D, x/y) of the player, the partner guards
  it: target = prisoner position + 1.2 m in world +x, stopDist 0.5 m,
  `hold`, `TASK_TURN_PED_TO_FACE_ENTITY(partner, prisoner, 500)`,
  leading to `TASK_GUARD_CURRENT_POSITION(25.0, 5.0, true)`.
- If that first entry is **beyond** 20 m, no prisoner guard posts at
  all that beat — even if a later slot holds a prisoner 2 m away. A
  nearer prisoner in a later slot was likewise never considered.

## The change (selection only)

The loop now scans the whole custody array and keeps the smallest
squared 2D distance to the player; the pick is applied once after the
scan (same target offset +1.2 m x, same stopDist 0.5, same face task,
same guard task). Everything else is deliberately identical:

- **Eligible set unchanged**: same skips (free slot / null / dead ped).
- **Bound unchanged**: the proposal's bound is the code's existing
  one — a custody entry counts only strictly inside 20 m of the
  player; if none is inside, no prisoner guard posts and the partner
  falls back to the shoulder follow, exactly as before. (A far entry
  no longer *vetoes* nearer ones — that was the first-match bug, not
  a bound rule.)
- **Tie-break**: strict `<`, so an exact distance tie keeps the
  earliest slot — the old pick.
- Guard behaviour once posted, the stop-post branch, the riding
  branch, the shoulder follow, `BackupOfficerAssist`, the unit
  officers' `BackupOfficerGuard`, and the whole custody side are
  untouched.

## Cadence and flapping

The pick is **not** one-shot: it re-runs on every partner supervision
beat (`kBkSuperviseMs` = 250 ms), the same cadence the old scan ran
at. Flapping is avoided structurally, not by added state:

- Held prisoners are stationary, so while the player stands still the
  distances are constant and the nearest pick cannot alternate.
- The partner's movement code only re-tasks him when he is more than
  `stopDist + 1.2` = 1.7 m from the *current* target point. If two
  prisoners stand close together and the pick changes between them,
  the new target lies inside that deadband of the post he already
  holds — no new walk is issued and he stays posted. A pick change
  moves him only when the nearer prisoner is somewhere materially
  different, which is the feature working, not oscillation.
- Exact ties resolve deterministically to the earliest slot.

## Gates

- Base reproduced: clean build of the untouched tree =
  `6ffcdd37…` byte-for-byte before the edit.
- Fingerprint **5/5** · signature **PASS** · post-checks **PASS**.
- Clean == incremental **byte-identical** (incremental recompiled
  exactly one unit: `backup_pursuit.cpp`).
- Host suite **160 passed / 0 failed** — unchanged total; its scope
  is the pure DLS decision functions, the partner guard is a live
  path and is not host-covered (proof = the hardware rows below).
- Census **115, unchanged** (Check 9 / Check1 10 / Check2 96;
  `backup_pursuit.cpp` carries 0 self-test call sites; delta 0).
- Manifest diff vs the `6ffcdd37` source ZIP: exactly **one file** —
  `src/backup_pursuit.cpp` — and inside it a single hunk region (the
  partner prisoner-guard block, ~lines 2048–2094). Items #1/#2 code
  in the same file is byte-identical to the base. The new source ZIP
  (`lspdnx-src-7cfbccdd.zip`, SHA-256
  `22e775581f663c146e4839bf640ae3b6b22c088af735d52babd811592ec64d81`,
  888,855 B, 76 files) was verified entry-by-entry byte-identical to
  the built tree.

## Hardware proof rows

1. **Nearer beats earlier.** Two prisoners held near a scene: the one
   in the earlier custody slot is farther from you (~15 m), the
   later-slot one is nearer (~4 m); partner active, both of you on
   foot → the partner posts as guard beside the **nearer** prisoner
   (the +1.2 m offset post, facing him). Before this build he guarded
   the earlier slot's prisoner.
2. **Bound holds.** The only prisoner is >20 m away → no prisoner
   guard posts; the partner stays at your shoulder. And the
   companion case the old code got wrong: a >20 m prisoner in slot 0
   with a near prisoner in a later slot → the near one is guarded
   now (previously the far first entry vetoed him).
3. **Single partner case unchanged.** One prisoner within 20 m →
   the partner guards him exactly as before: same post, same offset,
   same facing.
