# AUDIT-D — Scenarios: Backup + Pursuit (READ-ONLY)

Date: 2026-10-20 · Auditor: audit child D (1 of 11) · Method: source vs.
design docs only — no edits under `src/`, no build, no fix.

## Pin

- Tree: `~/workspace/LSPDNX-on-SHVNX`
- `build/lspdnx.nro` SHA256
  `78bc6999542f73e1925cda8b9589a7669f5367209497fd82057fe1db477e1aa2`
  — **re-verified by hash in this audit, matches the pin.**
- `src/main.cpp` 39,226 lines — matches pin. `src/backup_tables.h` 240 lines.
- Specs verified against: `BACKUP.md`, `PURSUIT.md`, `docs/BACKUP-PREP.md`,
  `docs/PURSUIT-PREP.md` (incl. §2b), `docs/PR-OVERHAUL-PATCH.md` §B1–B8/§P1–P2,
  generator `tools/gen_backup_tables.py`, `src/dw_tables.h`.

## Verdict summary

| Section | Verdict |
|---|---|
| 1. Matrix v2 (11×6) | PASS-WITH-FINDINGS (F-D01, F-D09) |
| 2. Unit lifecycle / caps / dress | PASS |
| 3. Stop-parking queue | PASS-WITH-FINDINGS (F-D10, F-D11) |
| 4. Felony / K9 / Panic / Auto-panic / Auto-dispatch | PASS-WITH-FINDINGS (F-D04, F-D08, F-D12) |
| 5. Denial paths census | PASS-WITH-FINDINGS (F-D03, F-D04, F-D05) |
| 6. Pursuit latches / phases / endings | PASS-WITH-FINDINGS (F-D02, F-D14) |
| 7. Roadblocks §2b + L-01 | PASS-WITH-FINDINGS (F-D03, F-D06) |
| 8. Pursuit panel | PASS |

**No Crash-grade finding in Area D.** Two minor Leak-grade (streaming-ref)
findings. Everything else Logic/Cosmetic as graded below.

---

## 1. MATRIX v2 — cell-by-cell

Verified `src/backup_tables.h` against the generator rules in
`tools/gen_backup_tables.py` (LSPDFR `backup.xml`/`regions.xml` + PR
`DefaultRegions.xml`/`SpecialUnits.xml`):

- **Types/regions:** 11 types × 6 regions, 66/66 division cells parsed —
  **no cell has an empty vehicle pool or an empty ped pool in the table
  itself** (machine-checked). Spawn distances ∈ {150, 200, 250} in every
  cell, as `BackupMatrixSelfTest` (main.cpp:36384) also asserts.
- **Agency matrix** (`kBackupMatrix`, backup_tables.h:26–38) matches the
  documented generation rule: backup.xml verbatim; missing cells resolve
  to the region's LocalPatrol agency (hence MountChiliad = 15/SAPR for
  every type); K9/Coroner take the LocalPatrol agency row, Bike the
  StatePatrol row.
- **Capability flags** exact: `kBackupTypeFlags = {15,15,3,3,15,7,1,1,0,0,0}`
  (backup_tables.h, generator TYPES table) = pursuit(1)+felony(2)+code_2(4)
  for Patrol/State/K9, Bike 7 (no roadblock), SWAT/NOOSE 3,
  air 1, services 0, roadblock(8) only on Patrol/State/K9.
- **Pool composition at request** (`BackupPickVehicle` main.cpp:32527,
  `BackupPickPed` 32582): PR pool weighted pick **intersected** with the
  agency loadout fleet / loadout peds for patrol-family types; services
  and air take the PR pool direct; fallbacks = agency's first
  vehicle-bearing loadout (pax 25) / loadout-0 peds (freemode-skipping
  wrap-scan). Both pickers return `false` only when pool **and** fallback
  are empty, and both failure exits in `BackupRequestUnitImpl`
  (main.cpp:32889) route to the named denials via `BackupDenyFeed`
  (32873): `"no vehicle staffed in this region"` / `"no officer staffed
  in this region"`. **PASS on the routing.**
  Note: with the shipped tables + loadouts those two denials are
  defensive — I found no (type, region, agency) combination in-tree
  where both pool and fallback are simultaneously empty. They exist
  for table/loadout drift, and they are wired correctly if reached.
- Exceptions: **F-D01** (two zone-table entries are dead, so part of the
  Chiliad column is unreachable by zone) and **F-D09** (Cayo column is a
  LocalPatrol division fallback for all 11 types).

## 2. UNIT LIFECYCLE

Per type, in `BackupSuperviseUnit` (main.cpp:33480) + `BackupSpawnUnit`
(33051) + `BackupDeployUnit` (33186) + `BackupDismissUnit` (33287) +
`BackupFreeUnit` (32833):

- **Pipeline** request → staged load (250 ms supervision, 6 s deadline →
  "unavailable - unit stood down") → spawn at road node at matrix
  distance (behind-anchor bearings first) → drive-in (C3 28 m/s +
  native siren, C2 15 dark, C1/services 13 dark) → deploy (siren off,
  crew out, guard points, 2 s targeted-assist beat) → dismiss (board,
  5 s warp fallback, wander off, release at 130 m ground / 250 m air /
  90 s; EMS depart modes exempt per Better-EMS rules). Drive-in
  failure: one re-task, settle ≤30 m, else "could not reach - stood
  down". Crew all dead → slot freed; vehicle destroyed on scene → crew
  continues on foot, wreck forgotten. **All as documented. PASS.**
- **Caps:** `BackupFindSlot` (32484) — ground slots 0–3, air slot 4
  separate in both directions; Partner is a separate slot outside the
  registry (`BackupPartnerTick` 33907) and is **not counted**. PASS.
- **Dismiss-one / Dismiss-all sweep ONLY the Backup registry:** Units
  page rows map through `BackupUnitRowSlot`/`BackupDismissUnit`, and
  Dismiss-all (main.cpp:36338 area, page 21) loops `kBkSlotCount`
  only. Tow (§20) and Custody transport are separate subsystems never
  in this registry — structural, not a filter. PASS.
- **Services through this menu:** Fire/Coroner ride the generic
  pipeline at Code 1 with timed work (Fire 20 s; Coroner 20 s, 6 s
  no-body look; autopsy report armed at clear, posted +40 s in
  `BackupTick`); the Services **EMS row is the Better-EMS incident**
  (`EmsManualCall`), not the generic service — as `BACKUP.md` states.
  Generic ambulance (Group package) work = 15 s. PASS (one exception:
  F-D13, EMS-chain second coroner).
- **Dress rule:** freemode pair (`0x705E61F2`/`0x9C9EFFD8`) excluded in
  `BackupPickPed` **both stages** — pool-intersection skip (32590s) and
  loadout-0 fallback wrap-scan (32618s, freemode-only loadout falls
  through to the named denial). `SET_PED_DEFAULT_COMPONENT_VARIATION`
  at driver (main.cpp:33100), passenger (33110), and partner (33923),
  before arming in each case. K9 dog exempt (no components). PASS.
- **Air:** spawn 300 m/+120 m, `TASK_HELI_MISSION` CIRCLE, hover 55,
  height 45/min-terrain 30, re-task at 60 m anchor drift, night
  spotlight 20:00–06:00, dismiss = fly-out. PASS.

## 3. STOP-PARKING QUEUE

- **Geometry** (`BackupStopParkPoint`, main.cpp:32777): officer-vehicle
  frame via `GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(ov, (-1.0, -dist, 0))`
  (fallback composes the same point from forward/right vectors) —
  **x = −1.0 left**, slot 0 at `lenOfficer/2 + lenUnit/2 + 1.5 m` behind,
  further slots `lenUnit + 1.5 m` per slot, lengths from
  `GET_MODEL_DIMENSIONS` (4.6 m fallbacks), park heading = officer
  vehicle's heading. **Occupied point steps BACK** along the same line
  (`IS_ANY_VEHICLE_NEAR_POINT(pt, 2.5)`, up to 3 extra steps of
  `lenUnit + 1.5`), never sideways. PASS, with F-D10 for the
  exhaustion fallback.
- **Settling:** drive issued at **TargetRadius 1.0 m** for stop units
  (6.0 m others, main.cpp:33160s spawn block); supervision arrival
  radius **3 m** stop / 9 m generic; stall-creep: speed <0.5 m/s and
  ≥3 m out → re-task on a **2 s** beat at radius 1.0. Deadline
  fallbacks unchanged. PASS, with F-D11 on the deploy heading gate.
- **Scope:** stamp in `BackupRequestUnitImpl` (32952s): any unanchored,
  non-roadblock, non-pursuit, non-air, non-service ground request while
  `StopActive()` (phase ≠ 0 — **not** gated on Stopped, so pull-over-phase
  requests are stamped and resolve at spawn against the settled stop).
  Covers Assist Patrol/State/K9, Tactical SWAT, Panic/Group patrol cars,
  auto-panic, Dispatch suggestion — all ride the one unanchored path.
  Anchored/roadblock/pursuit/air/services correctly excluded. PASS.
- **Dismissal on stop end:** `StopEnd` (14129) → `BackupOnStopEnd`
  (33345) once per stop: non-fled ends dismiss by stamp immediately
  through the normal registry exit; **fled** ends defer —
  `PursuitStartFromStop` (37173) calls `BackupStopTransferToPursuit`
  (33367) only on a taken latch (units gain `pursuit=true`, stamp
  cleared), and `BackupTick`'s sweep (35970s) dismisses unclaimed
  deferrals **2 s** after the deferral stamp. Matched by `startedAt`
  stamp throughout (`BackupDismissStopUnits` 33326). PASS.

## 4. FELONY STOP / K9 / PANIC / AUTO-PANIC / AUTO-DISPATCH

- **Felony** (`BackupFelonyStart` 34075, `BackupFelonyTick` 34125):
  gated on an active stop at **phase 2 (Stopped)**, driver seated in
  seat −1, `!orderedOut`, no felony already running. Occupants
  enumerated seats −1/0/1/2 and ordered out **one at a time**. The
  hands-up is the **LAST** task in the tick for an in-position occupant
  (34190s: walk `TASK_GO_STRAIGHT_TO_COORD` owns him until ≤2 m, then
  `TASK_HANDS_UP(3000)` re-issued only when `GET_IS_TASK_ACTIVE` says
  it's gone) — the shipped same-pass-overwrite bug is fixed in source
  as documented. Advance signal is `CustodyHasEntry` — the player
  claims each occupant via Ped→Custody; felony itself never claims.
  Abort on vehicle speed >3 m/s, stop end/vehicle change, or A toggle.
  PASS (menu wording exception: F-D12).
- **K9** (`BackupK9UnitBeat` 34415, `BackupK9SearchStart` 34251,
  `BackupK9Tick` 34306): dog spawns at deploy beside the car, heels at
  officer (>3.5 m re-task), attacks **only** a fleeing custody ped or
  a combat-with-player callout ped, both ≤20 m. The Assist K9 row
  doubles as Search (label flips to "Search" when a dog is on scene,
  same row activation branches request vs. search). Subject reach
  order: ordered-out stop driver ≤5 m → custody ped ≤5 m → stop car
  ≤6 m. Rolls reuse the officer search pools/odds (frisk 25%,
  vehicle `kSearchFindPct` = 20%) and fire the same journal events.
  Indication = SIT attempt with stand-still fallback — but see F-D08:
  the SIT branch is effectively unreachable as written. PASS-WITH-FINDING.
- **Panic package** (`BackupRequestPackage(true)` 34477): PR table
  verbatim — LocalPatrol ×3 + StatePatrol ×2, Code 3, cap-bound (5th
  request hears the cap denial). PASS on composition; the success
  feed is unconditional — F-D04.
- **Auto-panic** (`BackupAutoPanicTick` 34619, `PanicDecide` pure +
  self-tested): trigger = vitals (health+armour) drop on the 250 ms
  beat; attribution = freshest `GET_TIME_PED_DAMAGED_BY_WEAPON` over
  `src/dw_tables.h` — **40 rows, exactly 3 `panicIgnore` (Fire-
  Extinguisher 0xB3944533, Flare 0x47757124 via the duplicate-hash OR
  rule, Stun_gun 0x3656C8C1)**, verified in the table and in
  `BackupPanicSelfTest`; unlisted-weapon fallback
  `HAS_PED_BEEN_DAMAGED_BY_WEAPON(ped,0,0)`; record cleared at arm
  and after every processed event; all three natives probe-gated as
  a set (fail-closed). Packages via `BackupRequestUnit` (Patrol ×2 /
  SWAT ×1 / NOOSE ×1, INI defaults patrol-only). **Cooldown 120 s**
  (`kPanicCooldownMs`), started when a base/escalate decision fires
  even if the cap eats every unit. Escalation: OnScene/Airborne
  combat-capable tiers only (services tier −1), lowest enabled tier
  strictly above heaviest present, else highest enabled reinforces.
  Settings persisted in **LXP11** w[2] bit-pack under w[3] "AUPN"
  sentinel, legacy records unpack to INI defaults. PASS, except the
  escalate dispatch's unchecked result — F-D04(b).
- **Auto-dispatch suggestion** (`BackupAutoCountForArch` 34754,
  `BackupOnCalloutAccepted` 34763): archetype map A7→Patrol ×1 C3,
  A2→Patrol ×2 C3, others none. Toggle persisted LXP11,
  **default OFF** (`BackupStoreData.autoDispatch = 0`). OFF → Dispatch
  suggestion live **30 s** (`suggAt = now + 30000`), `BackupSuggestion-
  Accept` sends via `BackupDispatchUnits`. PASS.

## 5. DENIAL PATHS — caller census

`BackupDenyFeed` (32873) is emitted **inside** `BackupRequestUnitImpl`,
so the named line — cap ground `"at capacity (4 ground)…"`, cap air
`"(1 air)…"`, no-vehicle, no-officer, plus the post-accept lines
(spawn `CREATE_VEHICLE`/`CREATE_PED_INSIDE_VEHICLE` failure and load
timeout, both `"unavailable - unit stood down"` in `BackupSpawnUnit`
33051 / `kBkLoading` supervision; enroute exhaustion `"could not
reach - stood down"`) — reaches every caller through one channel.
Caller census (all `BackupRequestUnit*` call sites in main.cpp):

| Caller | Return handling | Silent? |
|---|---|---|
| Menu rows pp.17–20 (36246s) | ignores; denial is the feed | No |
| Panic/Group packages (34488/34495) | ignores per request | No — but F-D04(a) |
| Auto-panic base (34607s) | counts `>= 0` as `sent` | No |
| Auto-panic escalate (34596) | **ignores** | Feed posts, but caller lies — F-D04(b) |
| Pursuit joins (34733/34746) | checks `>= 0`, backs off 8 s (ground) | No — air: F-D05 |
| Dispatch units / suggestion (34761/34785) | ignores; denial is the feed | No |
| EMS anchored (35289/35315/35762) | checks `< 0`; EMS adds own line | No (double line, cosmetic) |
| Roadblock (37674) | checks `< 0` per type, tries next type | **Over-reports** — F-D03 |
| Partner (33857s toggle) | own picker, own line `"Partner: no officer available"` | **Excepted, as specified** |

The one documented silent precondition stands: `PlayerReady` failing
at request entry returns −1 with no line (BACKUP.md §Denial reasons) —
verified in source (32896). No other caller swallows a −1 silently.

## 6. PURSUIT — latches, phases, endings

- **Latches only, no ambient:** `PursuitStart` (37096) refuses when
  `g_pu.active`; funnel for exactly two entries —
  `PursuitStartFromStop` (37173, called from `StopScenarioRoll` after
  `StopEnd(kStopFled)` + the original wander call, handles captured
  before teardown, main.cpp:14408s) and `PursuitStartFromCallout`
  (37184; T2 skins via `CalloutChaseFlee`, busy latch → stage 22
  unlatched flee on the distance rule, HSP stage-21 150 m intercept).
  PASS.
- **Phases** (`kPursuitPhases` 36870s, `PursuitPhaseAt`): P1 0–30 s
  **26 m/s style 786469 (AVOIDCARS)** · P2 30–90 s **33 m/s 786468** ·
  P3 90 s+ **40 m/s 786468**; drive re-issued only on phase change /
  bail / surrender recovery; phase ≥3 (or level 5) raises the seam's
  `escalated`. PASS.
- **Bail → foot mode** (`PursuitBail` 37382): driveable/engine ≤0,
  post-strip crawl <4 m/s for 5 s, pinned ≥8 s with officer ≤25 m and
  no box. Foot endings (custody claim / death / 30 s no-visual) are
  supervised above the `bailed` early-return in `PursuitTick500`. PASS.
- **Surrender:** spec is speed <0.5 m/s **sustained 4 s** with
  ≥2 officer vehicles ≤12 m (player car + pursuit-flagged unit cars —
  roadblock units not counted, correctly, they aren't `pursuit`).
  The geometry/count is right; the *sustained* term is not — F-D02.
  Surrender hold pins forward speed, retries `PursuitClaimSuspect`
  every beat, resumes the chase if speed >3 m/s. PASS apart from F-D02.
- **PIT:** Backup page 18 row 4 is the readout; authorisation at
  phase 2 (`pitAuthorized` + "Dispatch: PIT authorized" once, in
  `PursuitTick500`); contact sampled <4.5 m on 500 ms beats, judged
  at contact end (yaw >35° **and** scrub >40%, 3 s judgement
  cooldown); effect roll **P2 25% / P3 40%** (`PursuitPitChancePct`),
  alternating tyre-burst / engine-kill. PASS.
- **Spike strip ahead:** page-18 row → `PursuitRequestSpike` (37408):
  TM `p_stinger_03` ~30 m ahead on suspect heading, across travel
  (+90°), staged load 4 s deadline, one live, registered in the TM
  placed set with the pursuit owner flag, deleted by handle at every
  ending (`PursuitStripCleanup` 37263). Bursts friend and foe alike
  (documented TM behaviour). PASS.
- **Endings:** all funnel `PursuitFinish` (37321): seam cleared
  first, strip + deployment cleanup, blip removed, `EV_PURSUIT = 21`
  (api.h:108) pushed at start (b=0) and finish (b=ending), stats in
  **LXP12** (pursuits at latch; won/lost/PITs at their events).
  Arrested (1) files the evading charge via `RecFileCharge` **by
  name** — `"(F)Fleeing Traffic Stop"` (stop origin) /
  `"(F)Evading Arrest"` (callout), skipped + logged when no persona
  seed. Lost (2, 30 s no-visual; officer 150 m, air unit 250 m holds
  visual) and Given-up (4: off-duty / officer down / owning scene
  ends) both call `PursuitWriteWanted` — live persona `wanted = 1`
  **and** durable record (`RecEnsure` + `RecPersonsSave`). Wrecked
  (3) stats-only + arms the EMS casualty suggestion. PASS, with
  F-D14 on the wanted write's silent edge.

## 7. ROADBLOCKS §2b

- **Timing:** automatic first at **90 s**, then ≥**60 s** between
  deployment starts (`kPuFirstAutoMs`/`kPuDeployGapMs`, auto trigger
  in `PursuitDeployTick500` 37895; never on foot / surrendered / while
  one stands). **Manual row exempt from the 90 s allowance — the
  flagged deviation still stands as documented:** `PursuitDeployStart
  (bool manual)` (37610) applies *no* elapsed or gap check to either
  trigger; the manual path differs only in its no-spot/success feed
  wording, and a manual start stamps `lastDeployAt`, so the automatic
  trigger cannot stack behind it. (Symmetrically, a manual start is
  also not gap-bound after a previous deployment resolves — bound
  only by one-at-a-time. Consistent with PURSUIT.md's wording.)
- **Levels 1–5** (`PursuitLevelAt`, `PursuitLevelEvent` 37522):
  +1 per 90 s on the clock (capped, never falls), +1 instantly on
  officer down (watch-list of registry crew + partner handles, death
  reported once even if Backup frees the slot first), shots fired
  (`IS_PED_SHOOTING`, 10 s refractory), block bypassed. Level drives
  composition only; phases still drive suspect speed/PIT. The
  documented consequence holds: first auto block (90 s) is always a
  level-2 composition; L1 exists only for an early manual deploy.
- **Composition** (`kPuBlockComps` 36926s, `PursuitBlockCompFor`):
  L1 1 car + 4 cones · L2 2 cars · L3 + strip at 40% (−3 m) ·
  L4 6 cones + 2 funnel barriers (−25 m shoulders, angled) ·
  L5 + 4 span barriers; night adds 2 work lights at any level.
  Cumulative and self-tested (`PursuitLevelSelfTest`). Funnel =
  approach-shoulder barriers, not side-road intersection blocks —
  the documented §2b deviation, still as shipped.
- **Cars via `BackupRequestRoadblockUnit`** (33032): registry units
  in every respect, anchor = block spot (~250 m node ahead, re-probe
  350 m if <120 m out), custom across-road park (lateral ∓2.1 m,
  heading +90°), preference order Patrol→State→K9 gated on flag 8,
  **not** pursuit-flagged; on deploy the crew squares the car and
  kills the engine. Props via the TM placed set under the pursuit
  owner flag (`PursuitDeployProp` 37737s). **PASS, with F-D03**
  (preference loop's spurious denials) **and F-D06** (model refs on
  failure paths).
- **Cleanup / L-01 re-verified:** `PursuitDeployCleanup` (37293)
  walks **both** registered kinds — `depProps[]` handles via
  `TmDeletePlacedAt`, `depSlot[]` via `BackupDismissUnit` (guarded
  on the slot still holding a roadblock unit) — and is called from
  the endings funnel (`PursuitFinish`, all four endings), the bypass
  despawn (>150 m), the routed-away stand-down (>250 m, no approach),
  and every `PursuitDeployFail` path. **Grep re-verification of the
  L-01 construction claim: the pursuit section (main.cpp:36715–38482)
  contains ZERO `CREATE_VEHICLE` / `CREATE_PED` calls** — the only
  grep hits are the two comment lines asserting exactly that
  (37288–89). Its only creations are `CREATE_OBJECT` for the manual
  strip (37442) and composition props (37737), both TM-registered.
  Claim **stands**. (Max composition = 6 cones + 2 funnel + 4 span +
  2 lights + 1 strip = 15 props < `depProps[16]`, so the recording
  cap in `PursuitDeployProp` cannot strand a prop with current
  tables — noted, not a finding.)

## 8. PANEL

`PursuitDrawPanel` (38289): **w 0.300, h 0.056, x 0.016, rows at
scale 0.27** (title at top+0.002, status at top+0.027, both through
`MenuFitScale`), **bottom anchor 0.790** solo (top 0.734); when the
dispatch panel is drawable (`g_co.state == kCoActive && scene.used`)
it stacks above it at bottom 0.703 (0.790 − 0.081 − 0.006). Drawn
only from `PursuitTick`, skipped while a menu is open or no pursuit
is active; content rebuilt on 500 ms beats only.
**Draw calls per frame: 4 primitives** — `ToolsPanelRect` (1 sprite
or rect fallback, 28415), 1 `DRAW_RECT` header band, 2 `DrawText`
(title + status) — matching PURSUIT.md's "2 texts + 2 rects".
PASS, exactly as specced in the tasking.

---

## Findings

### F-D01 — Logic — Two Chiliad zone entries are dead; Mt Chiliad summit / PalFor resolve to Blaine, never Chiliad
`src/backup_tables.h:197–198,207,214`; `src/main.cpp:32434` (`BackupZoneEq`),
`32446` (`BackupRegionForZone`).
The zone table carries case-distinct duplicates from regions.xml —
`"MTCHIL"→2 (Blaine)` before `"MTChil"→4 (Chiliad)`, and `"PALFOR"→2`
before `"PalFor"→4` — but the runtime compare is **case-insensitive**
and first-match wins, so both spellings of both ids resolve to Blaine
for any casing the game returns. These are the *only* two
case-insensitive collisions in the 96-zone table (machine-checked).
Scenario: player on the Mt Chiliad summit (zone `MTChil`) or in the
PalFor tract requests backup → region resolves Blaine, agency/units
come from the Blaine column; the Chiliad (SAPR) column is reachable
only via `CMSW`/`CANNY`. `BackupMatrixSelfTest` checks `CMSW` only,
so the self-test cannot see this. (BackupRegionAt, used by roadblock/
EMS anchors, shares the function and the defect.)

### F-D02 — Logic — Surrender's "sustained 4 s stationary" is neither sustained nor re-checked at trigger
`src/main.cpp:38242–38264`.
`boxedSince` is set when boxed && speed <0.5, but is cleared **only**
when `!boxed` — not when the suspect moves while still boxed. The
trigger below it checks only `now - boxedSince >= 4000`, with no
current speed/boxed re-check. Scenario: suspect boxed and stationary
3.9 s, pulls away at 8 m/s with two officer cars still within 12 m
(still "boxed") → next 500 ms beat surrenders him *while driving*:
engine off, forward speed pinned, hands-up tasked. Discontinuous
stationary fragments also accumulate toward the 4 s across a
moving interval, contrary to PURSUIT-PREP §1 / PURSUIT.md
("stationary ~4 s"). Contrast `stillSince` in the same function,
which is correctly reset on any speed ≥0.5.

### F-D03 — Logic — Roadblock preference loop posts a named denial for every fallback type it tries
`src/main.cpp:37655–37690` (loop) with `32873`/`32896s` (denial inside
the shared request path).
For each car, `PursuitDeployStart` tries Patrol → State → K9 until
one succeeds; **each failed attempt posts its own `BackupDenyFeed`
line**, although the request as a whole has not been denied.
Scenarios: (a) ground cap full → one Roadblock tap produces three
"at capacity" lines (one per type) plus "roadblock denied - no unit
available" — four feeds for one denial; (b) Patrol staffing-empty in
the block's region but State succeeds → block deploys *and* the
player was told "Patrol - no vehicle staffed in this region";
(c) two-car composition where car 1 takes the last ground slot →
car 2's three failed tries post three cap lines for a deployment
that succeeds short (the shortfall itself is only logged).

### F-D04 — Logic — Two package success feeds are unconditional on the request results
(a) `src/main.cpp:34477–34492`: `BackupRequestPackage(true)` ignores
all five return values, then always posts `"Backup: PANIC - all
available units rolling"` and logs `panic 5` — with the cap already
full, the player gets five cap denials followed by a false
"all units rolling".
(b) `src/main.cpp:34593–34601`: `BackupAutoPanicDispatch` escalation
branch ignores the `BackupRequestUnit` result, always posts
"escalating, heavier units rolling" and logs the dispatch; the
caller (`34619s`) has already consumed the 120 s cooldown. The
base-package branch in the same function counts `sent` correctly —
the escalate branch is the inconsistent one.

### F-D05 — Logic (latent) — Air auto-join has no failure backoff; a picker refusal would re-fire every tick
`src/main.cpp:34720–34749`, called from `BackupTick` at 35967 —
**before** the 250 ms supervision gate, i.e. once per Run loop.
The ground join backs off 8 s on failure; the air branch re-tests
`airJoinFor != pursuitSince && air slot free` with no timer, so any
request failure that leaves the air slot free (picker-empty class)
re-runs `BackupRequestUnit` — and its `BackupDenyFeed` — on the
next frame, indefinitely, for the rest of the escalated pursuit.
With the shipped tables the air pick succeeds in every region
(direct pool + non-freemode fallback), so this is latent, not
currently reachable; it is one table edit away from a feed flood.

### F-D06 — Leak (minor, streaming refs) — Roadblock prop models are released only on the success path
`src/main.cpp:37698–37704` (requests), `37814–37817` (releases, inside
`PursuitDeployPlaceProps` only), `37293` (`PursuitDeployCleanup` —
no model releases).
`PursuitDeployStart` requests cone/barrier/strip (+work-light at
night) models in parallel with the drive-in, but the matching
`SET_MODEL_AS_NO_LONGER_NEEDED` calls exist only in
`PursuitDeployPlaceProps`, which runs when the first car sets.
Every stage-1 failure — "couldn't get set in time", "unit couldn't
make it", 90 s timeout, and any pursuit ending while the deployment
is still rolling (`PursuitFinish` → `PursuitDeployCleanup`) — leaves
all requested model refs held for the session. No entity leaks;
the four models simply never unload. Repeated failed deployments
stack refcounts on the same four models.

### F-D07 — Leak (minor, streaming ref) — K9 dog model requested per request, never released
`src/main.cpp:33008` (`REQUEST_MODEL(0x431FC24C)` in the request
path), `32833` (`BackupFreeUnit` releases only `vehModel`/`pedModel`).
Every K9 request (including ones that time out in staging or are
dismissed) leaves the shepherd model ref held. Same class as F-D06,
smaller (one model).

### F-D08 — Logic — K9 SIT indication: the sitting anim dict is never requested, so the SIT branch cannot fire from this code
`src/main.cpp:32241` (probe only), `34355–34375` (indication).
`g_bkn.reqAnimDict` is probed and never called anywhere in the
Backup section — nothing ever requests
`creatures@rottweiler@amb@world_dog_sitting@base`. The indication
therefore always takes the documented fallback (`TASK_STAND_STILL`
4 s, same feed) unless the game happens to have the dict loaded for
its own reasons. Behaviour stays honest (feed + indication-by-pause),
but the PR-default SIT that BACKUP.md describes is dead code as
shipped; the doc's "first-use watch" frames it as a port unknown
when the proximate cause is the missing request.

### F-D09 — Logic (latent, unreachable regions) — Cayo division column is the LocalPatrol fallback for all 11 types; NY shows the same pattern in part
`src/backup_tables.h` CayoPerico cells (all 11 identical:
`{250, {0x132D5A1A, 0x711D4738}, {70,30}, {33,60}, {0xB3F3EE34}, {100}}`);
generator fallback in `tools/gen_backup_tables.py` (`division()`
None → LocalPatrol division of the same region).
An Ambulance/Fire/Air request in Cayo would field LocalPatrol cars
and peds, not an ambulance/firetruck/helicopter — the type flavour
is lost at the data level, not the picker level (the pickers take
service/air pools direct, but the "pool" itself is patrol data).
BACKUP.md documents the *agency*-matrix fallback for missing cells;
the *division* fallback to LocalPatrol for non-patrol types is not
called out. Impact is nil on this port (Cayo and North Yankton are
unreachable, per BACKUP.md), and the agency column for Cayo remains
type-correct — graded latent. `BackupMatrixSelfTest` checks only
that *some* vehicle/ped exists per type across all regions, so it
cannot catch a per-cell flavour swap.

### F-D10 — Logic (edge) — Stop-queue exhaustion / officer vehicle gone at spawn falls back to the generic park point
`src/main.cpp:32777–32820` (`BackupStopParkPoint` returns false after
4 occupied steps, or immediately if `g_stop.officerVeh` is gone),
`33140–33147` (`BackupSpawnUnit` fallback to `BackupParkPoint`).
The generic point alternates sides of the anchor and snaps to the
nearest road node — precisely the two behaviours BACKUP.md's stop
section states do not exist on the stop path ("no road-node snap
anywhere on this path", queue "on the officer's side of the road
by construction"). Scenario: a stop with a full queue and traffic
occupying all four step-back points (or the officer vehicle
despawned between request and spawn) parks that stop unit across
the road, mid-lane-snapped, like the pre-fix builds. Rare, but it
silently breaks the section's headline guarantee instead of e.g.
deploying short or standing the unit down.

### F-D11 — Cosmetic — Stop-unit deploy heading square gates on 9 m, not the 3 m arrival point
`src/main.cpp:33205–33216`.
A stop unit that settles via the deadline path (deploy-where-it-sits
≤30 m) is squared in place to the officer vehicle's heading whenever
it is within **9 m** of its queue point — a unit that stopped 5 m
short in its approach lane is rotated in place without closing the
distance. Visual only; the arrival/creep machinery itself (F-§3)
is correct.

### F-D12 — Cosmetic — Felony row advertises "Needs backup", but felony start requires no backup
`src/main.cpp:36113` (row value `"Needs backup + a stopped car"`) vs.
`34075` (`BackupFelonyStart` has no unit-presence gate; felonyMoved
may be empty) and BACKUP.md ("If no unit is present the procedure
still runs — the player is the gunpoint"). The row understates
availability; a player with no units on scene may never try it.

### F-D13 — Logic (minor) — EMS clearing can field a second coroner, bypassing the menu's one-coroner rule
`src/main.cpp:35755–35770` (`EmsBeginClearing` requests a coroner
unconditionally when deceased > 0) vs. Services row (36317s), which
refuses while any coroner unit is live. The EMS-chained coroner also
competes for the single B7 report slot (documented overwrite) and
the ground cap. Scenario: menu coroner already working a body +
an EMS incident resolves with deceased → two coroner units out;
whichever clears second overwrites the pending autopsy report.

### F-D14 — Logic (minor, edge) — "Wanted flag filed" can be a no-op with no log when the persona seed never resolved
`src/main.cpp:37215–37232` (`PursuitWriteWanted`), `37339–37348`
(finish feeds).
The live write requires `persona.used && persona.ready`; the durable
write requires `seed != 0`. If neither holds (persona slot unresolved
at the latch and never resolved — the tick re-resolves the seed once
per beat, so this needs the persona machinery to have failed for
that ped throughout), a Lost/Given-up ending writes wanted
**nowhere** and logs nothing, while `PursuitFinish` still posts
"Suspect lost - wanted flag filed" / "Pursuit terminated - suspect
wanted". Contrast `PursuitFileEvading` in the same section, which
logs its no-seed skip. The pursuit's own feed therefore overstates
the record in exactly the case ALPR/CompuTeLink would later miss him.

---

## Coverage notes (what was NOT independently re-derived)

- The PR/LSPDFR source XMLs themselves were not re-diffed cell-by-cell
  (66 cells × weights/pax); the in-tree table was verified against the
  *generator's stated rules* and internal consistency. A data error
  faithfully generated from the XMLs would not be caught by this area.
- Dispatch-page rendering of the two suggestion rows (Backup + EMS)
  lives outside the Backup/Pursuit sections; only the suggestion
  state machines, lifetimes (30 s), and accept paths were audited here.
- No hardware behaviour is asserted anywhere in this doc — all
  verdicts are source-level, per the audit's read-only scope.
