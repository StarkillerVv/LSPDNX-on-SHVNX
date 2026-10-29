# Tier 3 Callouts — Build Report (2026-10-29)

**Candidate:** `47f55301e1ab0ffdb0e34eeec7194dbc311ec4969651173c01e8cb5b8c005763`
**Size:** 950,272 B · **ModuleId:** `5e4af2c030f7a7387d2afaa826ca007f8d9544cf`
**Baseline:** Transport candidate `e1fa2c6a…` (946,176 B, census 170) — verified on disk before work (build/lspdnx.nro hash + full src/ manifest snapshotted). This candidate stacks on it; it does **not** join the accepted stack on delivery.
**Deliverables:** `~/workspace/lspdnx-47f55301.nro` · `~/workspace/lspdnx-src-47f55301.zip` (SHA-256 `8672b8434090622e4840de6a495b842b045a67de5e3984296f37d9c7b51fa7fa`, integrity-tested, changed files verified inside).

## What shipped

The 9 locked Tier 3 rows are now real descriptors (indices 83–91 in `kCalloutDescs`, tier field **4** — the descriptor tier field already used 3 for the Tier 2 pursuit family, so Tier 3 takes the next value; `CalloutMgrPass` maps tier fields 1/2/3/4 to Manager filter slots Tier 1 / 1.5 / 2 / 3). The 9 locked-roster entries are removed. All 9 flow through the normal path: weighted natural offers (`CalloutPickDesc`, anti-repeat ring + (arch,variant) cooldown unchanged), the game-rendered feed-post dispatch card with the token A/B line, `CalloutAccept`, and Manager force-start (`CalloutForceStart`). No new keybinds, no new subsystems.

**Backup integration is structural, not decorative.** On accept, a Tier 3 descriptor dispatches its own package of real Backup registry units **anchored at the scene** via the shipped `BackupRequestUnitAt` pipeline (the same anchored pipeline Better EMS rides), through a new seam in backup_pursuit.cpp: `BackupTier3Dispatch(descIdx, anchor…)` + `BackupTier3Arrived()`. The package replaces the generic arch/code auto-dispatch mapping **for these 9 descriptors only** (branch on `d.tier == 4` in `CalloutFinishAccept`); every other descriptor's Backup behaviour is byte-equivalent. `s.f[4]` records how many police units actually rolled. The scene tick posts "Dispatch: backup unit on scene" once when the first package unit reaches its scene.

## Per-callout design

**83 · Traffic Stop Backup** (A6 v18, Code 2, weight 6) — The A6 v8 supervisor-stop tableau (stopped car + seated driver, the stopping officer, his patrol car behind) with a **Patrol ×1 Code 2** package anchored at the stop. You are the second unit: Speak With Officer → Observe Stop (20 s dwell) / Leave. Backup beat: the dispatched unit joins the stop and the arrival note fires.

**84 · Traffic Stop Backup 2** (A6 v19, Code 3, weight 5) — Same stop tableau, hotter: the seated driver is **wanted** (PersonaF0 fx on the seat step; the shipped warrant-guarantee tick — owner-validated like Manhunt's — writes wanted into persona + record). Package **Patrol ×1 Code 3**.

**85 · Traffic Stop Backup 3** (A6 v20, Code 3, weight 5) — Same tableau, several-occupants fiction on the detail line; package **Patrol ×2 Code 3** — two units join the stop.

**86 · Traffic Stop Backup Required** (A6 v21, Code 3, weight 4) — Same tableau; package **State Patrol ×1 Code 3 + Patrol ×1 Code 2**. The fiction is enforced: the Observe dwell (the stop proceeding under cover) **does not accumulate until a package unit is on scene**. The gate opens anyway if nothing was sent at accept (registry full / denied, `f[4]==0`) or after 120 s, so a lost unit can never soft-lock the scene inside its 12-minute deadline.

**87 · K9 Backup Required** (A6 v22, Code 3, weight 5) — Subject standing at his car. Package **K9 ×1 Code 3** — the shipped Backup K9 unit, dog included (Backup fields real K9 units; what LSPDNX does not have is a *player-companion* dog — see Approximations). The **Search With K9** verb is gated on the K9 unit's arrival (same no-soft-lock terms as #86); the search finds contraband and unlocks Arrest (Contraband).

**88 · Prison Transport** (A1 v7, Code 2, weight 5) — A prison bus (`pbus`, the custody transport machine's own model) stopped with its crew: transport-officer driver seated, guard officer standing by, and a prisoner out of the bus hands-up under the guard's watch (the custody presentation primitive). Speak With Guard → Escort Transport (20 s observe dwell) / Leave. Package **Patrol ×1 Code 2** as escort cover. This is a scene tableau on shipped primitives — it does not start the custody transport machine (that machine carries the player's own prisoners; starting it for a scene prisoner would be a new subsystem).

**89 · Ambulance Escort** (A5 v5, Code 2, weight 5) — The ambulance itself (the stolen-family/EMS model), crewed by two paramedics (the loadout/backup tables' own paramedic model): driver seated, second standing by. Resolution is the A5 End-duty verb, labelled **Complete Escort**. Package **Patrol ×1 Code 2** as the second escort car.

**90 · Injured Cop** (A3 v3, Code 3, weight 5) — A downed officer by his patrol Stanier, hurt but alive (health 30, the A3 low-health pattern), his partner standing by for Question Witness. Package **Patrol ×2 Code 3**, and the dispatch also starts a real **EMS incident at the scene** (`EmsStartAt`, inside `BackupTier3Dispatch`): the ambulance's patient scan runs on its arrival, when the injured officer exists. Log & Clear remains as a second EMS route (if the incident is already running it reports "Scene logged with dispatch." — truthful, not a double dispatch).

**91 · Officer Shootout** (A2 v8, Code 3, weight 5) — Two carbine robbers (armour 50) at their car; on arrival both engage the officer (no compliance roll; a never-spawned robber leaves the G-11 stage-1 fallback). The threat sweep / custody claim resolves them, and casualties at scene end arm the shipped EMS suggestion. Package **SWAT ×1 Code 3 + Patrol ×1 Code 3** — the tier's heaviest response leads with SWAT, per the Chzy-remapped unit-type model.

## Counts (verified from source + self-test wants)

| Measure | Before | After |
|---|---|---|
| Descriptors | 83 | **92** |
| Per-tier (field 1/2/3/4) | 60 / 9 / 14 / 0 | **60 / 9 / 14 / 9** |
| Per-arch A1–A8 | 22/9/4/12/6/25/4/1 | **23/10/5/12/7/30/4/1** |
| Locked roster | 59 (9 T3 + 50 T4) | **50 (all T4)** |
| Manager total | 142 | **142** |
| Manager Tier 3 view | 9 locked | **9 startable** |
| Manager Tier 4 view | 50 locked | 50 locked (untouched) |
| Census (census.py) | 170 (9/10/151) | **170 (9/10/151) — unchanged** |
| Boot headline | passed=8 | passed=8 (no Check added/removed) |

PHASE9 updates: `CalloutsTableSelfTest` counts tier field 4 (`t3 != 9` fails) and the new arch wants; `CalloutMgrSelfTest` asserts locked Tier 3 = 0, Tier 4 = 50, tier partition {60, 9, 14, 9, 50}, and the new arch wants from the Manager's side. The PHASE9 report line now also prints `t2=` / `t3=` (`TestReport.coT3` added). The Tier 3 package table itself is exercised native-free inside the existing `BackupMatrixSelfTest` (counts/types/codes for all 9, K9 and SWAT spot-checks) — folded in deliberately so the census does not move.

## Changed files (6, all in the callout/Backup/self-test surface)

- `src/core.h` — the 9 descriptors (tier field 4) + table header comment. *Why here: `kCalloutDescs` is single-definition in core.h (TABLES.md).*
- `src/callouts.cpp` — locked roster −9; planners (A1 v7, A2 v8, A3 v3, A5 v5, A6 v18–22 — all **new-variant branches**, plus the A6 v8 branch condition widened to v18–21 with its body unchanged for v8); actions/objectives/question/detail lines for the new skins; FinishAccept Tier 3 seam branch; warrant guarantee widened to v19; tick arrival note + Required dwell gate; K9 search gate; Manager pass/label updates; PHASE9 self-test wants.
- `src/backup_pursuit.cpp` — `BackupTier3Package` (pure table), `BackupTier3Dispatch`, `BackupTier3Arrived`, slot tracking; package assertions inside `BackupMatrixSelfTest`.
- `src/backup_pursuit.h` — the two seam declarations.
- `src/selftest.h` / `src/selftest.cpp` — `coT3` report field + PHASE9 line prints t2/t3.

**Shipped-behaviour preservation:** every planner/action/tick change is gated on a new variant (7/8/3/5/18–22), a new descriptor index (≥83), or `d.tier == 4`. Existing variants take the same branches with the same rolls in the same order; the two condition widenings (A6 v8 planner/actions shared with v18–21; warrant guarantee +v19) execute their original bodies verbatim for the original variants. Custody/Transport code is untouched — the manifest diff confirms custody.cpp/h are byte-identical to the baseline.

## Natives / models

No new natives. New model hashes, all already proven in shipped code: `pbus` 0x885F3671 (custody transport), ambulance 0x45D56ADA + paramedic 0xB353629E (Backup/EMS tables + loadout tables), police Stanier 0x79FBB0C5 (stolen-cop skin), carbine 0x83BF0278 (shipped callout fx). TASK_ARREST_PED census: **0**. Vector3 only via existing planner/MakeVec paths.

## Approximations (disclosed)

- **K9:** the scene's K9 is a Backup K9 *unit* (officer + dog, the shipped type) that drives to the scene; there is no player-handled dog and no dog search animation — the search is resolved by the verb once the unit is on scene.
- **Prison Transport:** a tableau + escort dwell, not the custody transport machine (see #88).
- **Ambulance Escort:** the escort is completed by the End-duty verb at the scene; the ambulance does not drive a route with the player in convoy.
- **Traffic Stop Backup family:** the four skins share the v8 stop tableau; they differ in package, code, wanted state, the Required gate, and their detail lines — the same differentiation pattern the shipped roster uses (cf. the stolen family).

## Build gates

1. `./build-inc.sh` — fingerprint 5/5, signature PASS, post-checks PASS. (One compile error on the first attempt — Tier 3 assertions inserted before `bool ok` in BackupMatrixSelfTest — fixed by moving the block; the successful run recompiled callouts.cpp, backup_pursuit.cpp + core.h dependents dls/dls_mem/duty/pullover/ped_menus/menu.)
2. `./build.sh` clean — fingerprint 5/5, signature PASS, post-checks PASS; **byte-identical to incremental** (`cmp` clean). Tests NRO backed up before, restored after, verified `82d2bda5…`.
3. src/ manifest before/after — exactly the 6 files above changed; FEATURES.md, WEEKEND-ACCEPTANCE-SHEET.md and all frozen artifacts untouched; CHOREOGRAPHY-PREP.md not touched (not present in docs/ during this run).

## Hardware test rows (Manager force-start, on duty, one at a time)

1. **Traffic Stop Backup** — start it: a stopped car, its driver, an officer and a patrol car; a patrol unit drives up and "backup unit on scene" posts. Speak With Officer, then Observe Stop until it clears.
2. **Traffic Stop Backup 2** — same stop; the unit comes Code 3; the driver is the wanted one (records/computer agree after).
3. **Traffic Stop Backup 3** — same stop; **two** patrol units roll up.
4. **Traffic Stop Backup Required** — Observe Stop does nothing until a backup unit is on scene, then the stop proceeds. (If dispatch was full, it proceeds anyway — that is the no-soft-lock rule, not a bug.)
5. **K9 Backup Required** — Search With K9 refuses until the K9 unit arrives; after it does, the search finds contraband and Arrest opens.
6. **Prison Transport** — a prison bus with driver, guard and a hands-up prisoner. Speak With Guard, then Escort Transport until it clears.
7. **Ambulance Escort** — an ambulance with two paramedics; Complete Escort clears it; a patrol car joins as escort.
8. **Injured Cop** — a hurt officer by his patrol car, partner beside him; patrol units **and an ambulance** roll; Question Witness, Search Area, Log and Clear.
9. **Officer Shootout** — two armed men open fire when you arrive; a SWAT unit and a patrol unit roll; arrest or survive them to clear.

**Natural-offer sanity:** leave Available on at Normal frequency for a patrol session — Tier 3 calls should appear on the normal dispatch card among the others (they are 9 of 92 weighted rows, so this is **NOT FORCED** — absence in one session proves nothing; the Manager rows above are the deterministic test).

**Hard-to-stage / NOT FORCED:** the Required/K9 gates' 120 s fallback and the `f[4]==0` (registry-full) gate opening — staging a full Backup registry plus a lost unit on demand is impractical; both are desk-verified in source. The Injured Cop EMS double-route line ("Scene logged with dispatch") only shows if Log & Clear is pressed while the accept-dispatched incident is still running.
