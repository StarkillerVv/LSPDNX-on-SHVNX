# Flee/Shoot Reporting Semantics Fix — Post-v0.9 Audit Findings 1 + 2

**Candidate:** `lspdnx-64a72872.nro`
**SHA-256:** `64a728721ca3724d4abdb1871a2133d8eb2127415e5bec731772f909398fcb8d`
**Size:** 978,944 B — **the same byte size as both `4ce790ce` and `d4b65bd1`. Size and filename cannot tell these three apart; verify the SHA-256 before copying to SD.**
**ModuleId:** `9f1aede771c98e0709d3e64154f49ad1f21bff48`
**Baseline:** `d4b65bd158c102a2e3c55817a827ab61959bfecd7698083f6c0100288a3b4b9a` (post-audit v2), verified on disk before editing.
**Scope:** reporting semantics only. The branch distribution, the shoot gate, the split constants, the car-fire task machinery, the flee funnels and the standoff are untouched — see §5.

This candidate implements the two corrections from the 2026-10-30 post-v0.9 audit that put the flee package on HOLD: a shots-fired claim may no longer rest on scenario selection (Finding 1, car branch) or on task issuance (Finding 2, foot branch). Both branches landed on the **observation route** — the rewording fallback was not needed on either branch, because a reliable in-tree firing witness exists (§2). No shots-fired claim anywhere in the tree now rests on selection or issuance alone.

---

## 1. The journal's documented meaning — determination

Before touching anything, the `EV_SCENARIO` encoding was read where the tree documents it:

- `src/api.h:72` — `EV_SCENARIO = 8, // a = outcome (0 comply, 1 flee by car, 2 flee on foot, 3 shoot outcome), b = driver ped`.
- `src/pullover.cpp` (the roll's own header comment) — "The journal point is the RESOLUTION, here at the stop: EV_SCENARIO a = 3 with the branch named in the scenario log line … the car branch executes later, inside the pursuit, but **the outcome was decided here**, and the journal's one-event-per-arrival invariant leaves it no second home."

**Determination: a = 3 is documented, in both places, as the shoot OUTCOME selected at the stop's resolution — not as shots fired.** Per the audit's own correction text ("Keep the scenario journal if that is its documented meaning"), the journal therefore **stays at selection, value and timing unchanged**, and this build corrects the feed (and completes the stations record) only. No consumer anywhere in the tree reads `a = 3` as "shots were fired" (the journal is consumed generically; nothing enumerates the scenario `a` value), so no consumer is left inconsistent by keeping it.

The stations scenario line is the same class of record as the journal — the outcome decided at the resolution — so the selection lines (`scenario=shoot car`, `scenario=shoot foot`) also stay where they are, exactly like their sibling outcome lines (`scenario=fleeveh (wanted)`, `scenario=fleefoot (residual)`). What the stations record was missing, and now has, is the **fired / not-fired close-out** for each shoot branch (§3, §4).

---

## 2. The observation signal — chosen, verified, and its limits

**Chosen: `IS_PED_SHOOTING` on the suspect ped**, probed through the flags the tree already latches for this exact native (`g_sn.isShooting` stop-side, `g_pun.shooting` pursuit-side). **No new native is introduced by this fix.**

Verification, per standing native discipline:

- **dev_ng:** `commands_ped.sch:3799` — `NATIVE FUNC BOOL IS_PED_SHOOTING(PED_INDEX PedIndex) = "0xe323e6755636a70e"`.
- **SDK:** `include/natives.h:15744–15746` — `inline bool IS_PED_SHOOTING(Ped pedId)` invoking the same hash `0xe323e6755636a70e`.
- **Already trusted in-tree for exactly this semantic:** the standoff's first-shot watch (pullover.cpp, probed at :207), `BackupCrewShooting` (backup_pursuit.cpp, probed at :5155), and — the strongest precedent — **the pursuit's own level engine** (`PursuitLevelTick500`, backup_pursuit.cpp), whose comment reads "Shots fired by the suspect … one burst of fire is one event" and which escalates the pursuit level off `IS_PED_SHOOTING(u.ped)` on its 500 ms beat. The fix uses the tree's established firing witness, for the same meaning, in the same systems.

**Candidates that lost:**

- **Weapon-damage records** (`GET_TIME_PED_DAMAGED_BY_WEAPON` on the officer/crew; the game's last-damage record): they prove a **hit**, not a shot. A miss is still a shot fired, so either record as the sole gate under-reports by construction. They remain what they already are in the tree — corroboration inside the standoff's first-shot watch — and are not used as a gate here.
- **Rewording (the audit's fallback):** not needed. A reliable witness exists on both branches, so both branches observe. The rewording route would have been the landing only if the witness had failed verification.

**Sampling limits, stated honestly:**

- The native reads an *instantaneous* state; a burst that starts and ends entirely inside one sampling interval is unseen.
- **Car branch:** sampled every **250 ms** (see §3 for the host choice). Drive-by bursts at `kPuCarFireFrequency = 100` run seconds at a time while the officer is inside the 50 m abort range, and the window is the pursuit's whole life — many samples. The realistic miss is a pursuit that ends before any sample lands inside a burst. A miss closes the window **unobserved**: the line simply never posts. The failure direction is under-claiming, never over-claiming.
- **Foot branch:** the supervising tick (`StopScenarioTick`) runs **every frame**, so the witness is polled at frame rate across the task's 2.5 s fire window. A shot that begins and ends between two frames is not a real case for an aimed-shoot task of that duration; coverage of the window is effectively complete.

---

## 3. Finding 1 — car branch

### Before (baseline `d4b65bd1`)

In `StopScenarioRoll` (pullover.cpp, baseline :1518–:1530), at the moment the shoot outcome was *selected*:

- journal: `PushEvent(EV_SCENARIO, 3, drv)` — correct under §1, unchanged.
- stations: `StopLogCp("scenario=shoot car")` — outcome record, unchanged.
- **feed: `Notify("Shots fired - driver fleeing!")` at baseline pullover.cpp:1522 — posted at selection**, before `StopScenarioFleeCar` even attempted the pursuit latch.

If the latch then failed, the stations record added `scenario=shoot car (no pursuit latch - fire unowned)` — but the feed had already told the player shots were fired by a driver who was simply fleeing. The same false claim stood if the drive-by natives were unprobed (the adoption logs "drive-by unprobed — suspect will not fire"; the feed line had still posted).

### After

- **Selection (pullover.cpp:1548 area):** the feed now posts `Notify("Driver fled!")` — the same line every other flee-by-car branch posts at its resolution, and the only claim true at that moment. Journal and stations selection line unchanged (§1).
- **Observation watch (new `PursuitCarFireObserveTick`, backup_pursuit.cpp:6751):** while a car-fire pursuit is live and firing is not yet observed, the watch polls `IS_PED_SHOOTING(g_pu.ped)`. On the first true sample it sets `PursuitState.carFireShotsSeen` (backup_pursuit.cpp:5296), posts `Notify("Shots fired - driver fleeing!")` **once** (the shipped wording, now true at the point it posts) and logs `scenario=shoot car (shots observed)`.
- **Host and cost:** the watch rides **Backup's 250 ms supervision beat** (`BackupTick`, call at backup_pursuit.cpp:4228, beside the auto-panic vitals poll) rather than the car-fire section's own 500 ms tick — one native call per beat, on the one suspect, only until first observation. A forward declaration at backup_pursuit.cpp:4161 keeps the definition with the car-fire section it belongs to.
- **Window bounds — the pursuit's own life, nothing extended:**
  - Latch fails → no pursuit exists, no adoption, **no window ever opens**; the stations `(no pursuit latch - fire unowned)` line already records that case, and no shots claim was made.
  - Pursuit ends (any ending) → `PursuitFinish` closes the window: if `carFire && !carFireShotsSeen`, it logs `scenario=shoot car (shots never observed)` (backup_pursuit.cpp:5824) immediately after the drive-by teardown and before the state reset. (Where the adoption already logged "drive-by unprobed", the finish line pairs with it: *would not fire* at adoption, *never observed* at close — both true, at their own beats.)
  - Bail or surrender → the poll stands down (its guards mirror `PursuitCarFireTick500`'s own: bailed/surrendered pursuits no longer run car fire); `PursuitFinish` remains the single close-out point, so the record closes exactly once.
  - The pursuit's machinery, beats and endings are untouched — the watch only *reads* pursuit state and posts at observation.

## 4. Finding 2 — foot branch

### Before (baseline `d4b65bd1`)

`StopShootFootTick` stage 0, on the driver exiting with a live officer: it issued `TASK::TASK_SHOOT_AT_ENTITY(q.ped, q.officer, kShootFootFireMs, 0)` and **immediately posted `Notify("Shots fired!")` (baseline pullover.cpp:1665)** — the claim rested on issuance alone. The stations record carried the selection line `scenario=shoot foot` and, on the never-exited degrade path, `scenario=shoot foot (no shots - fled)`.

### After

- **Issuance (pullover.cpp stage 0):** the task is issued exactly as before — same target, same 2,500 ms `Time`, same firing type — and **nothing posts**. A comment at the site records why.
- **Observation (stage 1, pullover.cpp:1719–1724):** each frame, if firing is not yet seen and the probe is latched, the tick polls `IS_PED_SHOOTING(q.ped)`; on the first true it sets the new `shotsSeen` field on `StopShootFootSeq` (pullover.cpp:1634, reset in `StopShootFootArm`), posts `Notify("Shots fired!")` once, and logs `scenario=shoot foot (shots observed)`.
- **Window bounds — the sequence's own, unmoved:** stage 1 still ends at exactly `kShootFootFireMs + kShootFootSettleMs` (2,500 + 750 ms) from stage entry, observed or not. The task's life is **not extended one tick** for confirmation. At the close: if unobserved, the stations record gains `scenario=shoot foot (shots unobserved)` (pullover.cpp:1726–1727); then the shipped `Notify("Driver fled!")` + `StopShootFootFlee()` run exactly as before.
- The sequence's early stand-downs (ped dead/gone, custody claim) are unchanged and post nothing — they never carried a shots claim, and still don't.

### Reviewed and deliberately unchanged: the standoff's shots line

The standoff's return-fire path posts its own `Notify("Shots fired!")` (pullover.cpp:1793). It was read for the same defect and does **not** have it: that line posts only when a first shot has been **observed** — the shooter's `IS_PED_SHOOTING` (the officer's own, or a crew member's via `BackupCrewShooting`), or the driver's `HAS_PED_BEEN_DAMAGED_BY_WEAPON` record (cleared at standoff start, so a hit showing there happened during the standoff) — immediately before the suspect's return fire is issued. The claim is observation-grounded as shipped; the audit's findings did not name it, and it is untouched.

---

## 5. What did not change

- The shoot gate formula (`carries ∧ (¬licensed ∨ wanted ∨ felony-warrant)`), the split constants (`kShootCarSharePct = 60`, foot 20, standoff remainder 20), the residual flee rates (2.4% car / 0.6% foot), the persona firearm derivation — all as shipped in `4ce790ce`/`d4b65bd1`.
- The car-fire machinery: `TASK_DRIVE_BY` issuance, abort range (50 m), frequency (100), the underneath-task pattern, adoption and teardown.
- The flee funnels, the standoff's behaviour, and every ending.
- `EV_SCENARIO`'s value (a = 3) and its timing (at the resolution) — per the §1 determination.
- **Files changed: exactly two** — `src/pullover.cpp` and `src/backup_pursuit.cpp` (48-file src manifest, before/after: only these two hashes move). No header changed; the observation watch's declaration is an in-file forward declaration.
- **Self-test:** no self-test expectation encoded the old messages or their timing (verified by grep: selftest.cpp's shoot references are the classify/split-band checks only), so **no counted check was changed, removed, or added**. The observation logic is native polling with no honest pure seam, so no new check was invented to decorate it.

## 6. Gates

- **Baseline verified** before editing: tree NRO + delivered copy both `d4b65bd1…`.
- **Incremental build:** audits pass; **exactly 2 units recompiled** (`backup_pursuit.cpp`, `pullover.cpp`); relink.
- **Clean `./build.sh`:** fingerprint audit **5/5**, signature audit **PASS**, post-checks **PASS** — and `cmp` against the incremental NRO: **byte-identical**.
- **Census:** 179 counted checks, unchanged (Check 9 / Check1 10 / Check2 160, recounted with `.campaign/split/census.py`); boot headline **passed=8** preserved (no self-test code touched).
- **`TASK_ARREST_PED` census: 0.**
- **Tests NRO restored:** `build/tests/lspdnx-drawsoff-cr03.nro` = `82d2bda5…` after the clean build.
- Switch hardware: **NOT TESTED** — the rows below are his.

## 7. Hardware rows (simple words)

Both shoot branches are rare by design — the gate needs an armed driver who is unlicensed, wanted, or felony-warranted — so rows 1 and 2 are **opportunistic**: they score when a stop happens to roll them, and NOT FORCED otherwise.

1. **Car branch (opportunistic).** Pull over a driver the gate catches, and the dice pick the car branch. At the stop, the feed now says only **"Driver fled!"** — no shots claim. During the chase, once he actually starts firing from the car, **"Shots fired - driver fleeing!"** appears, once. If the pursuit ends without him ever firing (he stayed out of range, or gave up first), that line **never appears**, and stations.txt closes the pursuit with `scenario=shoot car (shots never observed)`. If he does fire, stations.txt shows `scenario=shoot car (shots observed)` at the moment of firing.
2. **Foot branch (opportunistic).** The gate catches a driver and the dice pick the on-foot branch. He gets out and the shoot task is issued — **no line at that moment**. When he actually fires, **"Shots fired!"** appears; then he breaks and runs, and **"Driver fled!"** follows as before. If the window runs out with no shot (for example the officer is down first), no shots line was ever shown, and stations.txt records `scenario=shoot foot (shots unobserved)`.
3. **Regression glance.** Ordinary flee-by-car (wanted or the 3% residual) still posts "Driver fled!" at the stop, exactly as before. The standoff still behaves as shipped — its shots line still follows an observed first shot.
