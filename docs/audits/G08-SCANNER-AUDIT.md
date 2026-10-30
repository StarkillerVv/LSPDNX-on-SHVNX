# G-08 Scanner Audit — Pool-walk caps consume the budget before the distance test (2026-10-28)

**AUDIT / MEASUREMENT ONLY — zero source edits, zero builds.** Method: every claim re-verified in the CURRENT tree (accepted candidate `1332bcbc`, …+G-10+A+B+C+C-EMS+D+G-09) with file:line evidence; the 48-file `src/` manifest was hashed before and after this audit and is byte-identical. Baseline triage: `docs/GAMEPLAY-AUDIT-TRIAGE.md` §G-08 (CONFIRMED). This audit confirms the triage in the current tree with fresh line numbers, completes the census beyond the triage's named sites, quantifies the frame-cost side as far as source analysis honestly allows, and lays out the options. No fix — and no instrumented measurement build — is authorized by this document. FEATURES.md NOT touched.

---

## 0. The enumeration idiom (shared by every site in this audit)

Every whole-pool scan in the tree uses exactly one native: `VEHICLE::GET_ALL_VEHICLES`, called with a size-prefixed scratch buffer (`buf[0]` = capacity; the native fills handles from index 1 and returns the count). There are **four call sites** in the entire tree (grep-verified, `src/*.cpp` + `src/*.h`):

| Call site | Buffer | Buffer cap | Feeds |
|---|---|---|---|
| `ToolsEnumerate()` — tools.cpp:534–556 | `g_toolVehBuf[258]` (tools.cpp:479) | 256 | Radar loop + ALPR loop (each consumer re-enumerates) |
| `TmStripTick` — traffic_manager.cpp:1375–1378 | `g_tmVehBuf` (traffic_manager.cpp:106) | 512 (`kTmVehPoolCap`, traffic_manager.cpp:42) | Strip loop |
| `TmTrafficTick` — traffic_manager.cpp:1488–1491 | same TM buffer | 512 | Braking loop |
| `ChkScanCandidate` — traffic_manager.cpp:2496–2499 | same TM buffer | 512 | Checkpoint loop |

There is **no** `GET_ALL_PEDS` / `GET_ALL_OBJECTS` anywhere in the tree. Ped and object discovery is probe-based (`GET_CLOSEST_PED`, `GET_PED_NEARBY_PEDS`, `GET_CLOSEST_VEHICLE`, raycasts) or uses tracked handles — see the completeness table in §1.3. The whole-pool class is therefore exactly: **4 enumeration sites feeding 5 loops**.

Two properties of the idiom matter for everything below:

1. **The cap does not bound the enumeration.** `GET_ALL_VEHICLES` copies up to the buffer cap (256 / 512) regardless of any `walked` counter; its game-side cost is paid in full by every scan. The `walked` caps bound only the *per-entity work after enumeration* — and they bound it by **terminating the loop**, so entities past the prefix cost nothing that cycle.
2. **The order is the native's order, and nothing orders it.** The SDK binding is a bare inline wrapper (`natives.h:24785` in the SHVNX SDK) with no ordering documentation; no site sorts, distance-orders, or rotates the buffer. What can be claimed from source: the order is *not* proximity order, and no code makes it so. What cannot be claimed: any specific correlation (spawn recency, slot reuse) — that is game-pool internals, not established by anything in this tree, and this audit does not assert it.

---

## 1. Scanner census

Classification: **(a)** cap increments before the distance/relevance test (the alleged defect) · **(b)** cap increments after a distance test (budget on relevant work only) · **(c)** no pool walk / no prefix cap.

### 1.1 The five enumerated-vehicle loops

| # | Site | Cap | Increment position | Cadence | Consumer |
|---|------|-----|--------------------|---------|----------|
| S1 | **Tools radar** — `ToolsRadarSweep`, loop tools.cpp:798, `++walked` :802 | 128 | After null / cruiser / existence skips; **before** dead test (:803), emergency test (:807), driver-seat test, coords + radius test | Every Tools poll: 250 ms (`kToolsPollMs`, tools.cpp:454) while on duty in a fleet cruiser with radar on (tools.cpp:1119, 1188–1190) | Speed readout target (fastest per zone) + overspeed capture candidates (beep, card, 60 s blip) |
| S2 | **Tools ALPR** — `ToolsAlprScan`, loop tools.cpp:913, `++walked` :917 | 128 | After null / cruiser / existence skips; **before** dead test, emergency test, coords + radius test (:924–928) | Event-shaped (tools.cpp:1121–1146): on context-live, on ≥10 m cruiser movement (`kToolsAlprMoveM2`, :467) with a 2 s floor (`kToolsAlprMinScanMs`, :460), or a 15 s backstop (`kToolsAlprBackstopMs`, :462) | Nearest vehicle per quadrant → plate read, records roll, hit alerts |
| S3 | **TM spike strip** — `TmStripTick`, loop traffic_manager.cpp:1380, `++walked` :1383 | 96 | After null / existence skip; **before** dead test, speed test, coords, and the strip-footprint test. (The *strip* list is pre-filtered to 120 m of the player before enumeration, :1370–1374; the vehicle list is not filtered at all.) | Rides the TM traffic cadence: 175 ms (`kTmScanMs`, traffic_manager.cpp:41) via `TmTrafficTick` (:1475) — but enumerates **only when ≥1 strip stands within 120 m** of the player, and only with the tyre-burst native available | Tyre bursts for vehicles crossing a placed strip |
| S4 | **TM obstacle braking** — `TmTrafficTick`, loop traffic_manager.cpp:1494, `++walked` :1500 | 96 | **After** coords + the 140 m reject (:1497–1499); only null / existence skips precede it | 175 ms (`kTmScanMs`), gated on the Braking toggle + temp-action native | Driving-style / temp-action braking interventions near placed obstacles (≤16 interventions per scan) |
| S5 | **TM DUI checkpoint** — `ChkScanCandidate`, loop traffic_manager.cpp:2502, `++walked` :2505 | 96 | After null / existence skip; **before** `ChkVehicleOk` (the full validity filter, :2457–2485) and before coords + the 16 m candidate-radius compare (`kChkCandRadius`, traffic_manager.cpp:1811) | 500 ms supervision (`kChkTickMs`, traffic_manager.cpp:1807) while the checkpoint operation is open and idle (phase 0), via `ChkSupervise` (:2705, call at :2759); also re-run synchronously by the Detain press fallback (:2533–2539) | The detain candidate: nearest valid car to the inspection point within 16 m |

**Class assignment: S1, S2, S3, S5 are class (a)** — the triage's four sites, confirmed in the current tree. **S4 is class (b)** — the triage's `TmTrafficTick` exception, confirmed: its 96-cap budgets only vehicles already within 140 m. No additional class-(a) site exists (method in §1.3).

One refinement on the triage's wording, verified at all four (a)-sites: the increment sits after the *cheapest* skips only (null handle, the player's own cruiser at S1/S2, nonexistence). Every substantive filter — dead, parked/unoccupied, emergency, validity, distance — is on the far side of the increment. In particular, **parked and unoccupied vehicles consume the S1/S2 budget in full**: they pass existence, increment `walked`, and only then fail the driver-seat test.

### 1.2 What each loop pays per entity (shape summary; numbers in §3)

- **S1 radar:** per walked entity — `IS_ENTITY_DEAD`, `GET_ENTITY_MODEL` (via `ToolsEmergencyVehicle`, tools.cpp:703–707), `GET_PED_IN_VEHICLE_SEAT`; coords + speed only for driven, alive, non-emergency survivors; radius test after coords.
- **S2 ALPR:** per walked entity — `IS_ENTITY_DEAD`, `GET_ENTITY_MODEL`, then `GET_ENTITY_COORDS` for every non-emergency survivor (coords precedes the radius test, so out-of-radius vehicles still cost a coords call); plate/model/record work only for the ≤4 quadrant winners, in a second loop.
- **S3 strip:** per walked entity — `IS_ENTITY_DEAD`, `GET_ENTITY_SPEED`, coords for movers; the footprint test is pure arithmetic against ≤32 pre-filtered strips; tyre natives only on an actual burst.
- **S5 checkpoint:** per walked entity — the whole of `ChkVehicleOk` (≈6–8 natives: dead, seat, driver existence + dead, human, persona lookup, siren-audio, mission-entity, forward vector) *before* coords; coords + distance only for vehicles that pass every validity term.
- **S4 braking (contrast):** existence + coords for *every* enumerated entry until the cap fills or the list ends (its pre-cap cost is uncapped up to the 512 buffer); per walked entity ≈7–8 natives plus corridor arithmetic against ≤128 obstacles; temp actions capped at 16 per scan.

### 1.3 Completeness — how the census was closed, and what is not in it

Method: grep for `GET_ALL_VEHICLES` (4 sites, §0), for `GET_ALL_PEDS` / `GET_ALL_OBJECTS` / pool natives (none), for the `walked` variable (exactly the 5 loops above), and for loops bounded by an enumerated `total` (no others). The remaining entity-discovery mechanisms in the tree are **probe-class — class (c)**, no pool walk and no prefix consumption:

- **Pullover target acquisition** — `StopAcquire` (pullover.cpp:400–431): a fixed 3×3 fan of `GET_CLOSEST_VEHICLE` probes (5/10/15 m × −6/0/+6 m, 6 m radius, flags 71), each candidate facing the exact cone test. Its limitation is probe-disc coverage, not prefix consumption — the triage's exclusion, re-verified in the current tree.
- **Ped contact / walk-up** — `GET_CLOSEST_PED` single probes (ped_menus.cpp:320, :349). The game resolves "closest"; there is no mod-side walk to cap.
- **DoorLock** — press-time raycast fan + closest-object probes (doorlock.cpp). Probe-class.
- **Callout / pursuit / backup / custody targeting** — tracked handles (scene peds, the pursuit suspect, unit tables), not pool walks.

**Boundary item, cited not absorbed:** the EMS patient scan (`EmsScanPatients`, backup_pursuit.cpp:3458) gathers candidates through a proximity query (`GET_PED_NEARBY_PEDS`, backup_pursuit.cpp:3171) into a 24-deep candidate array (:3463) and registers into the patient table. It is not a `GET_ALL_VEHICLES` pool walk and has no `walked` counter; its own limits (the patient-table cap, the candidate envelope) are the **G-14 register item** and are not re-analysed here.

---

## 2. Failure behaviour — what the prefix costs the player

The prefix is drawn from the **whole enumerated pool** — every existing vehicle in the streamed world, in the native's order — not from the local scene. The binding variable at every (a)-site is therefore the *global* existing-vehicle count and the relevant vehicle's position in pool order, not local density alone. A second property compounds it: **the prefix is stable while the pool is stable.** Successive scans re-walk the same order, so a beyond-prefix miss is not a one-cycle glitch that averages out — it persists, sweep after sweep, until vehicles spawn or despawn and reshuffle the order.

**S1 — Radar (128).** A driven, in-radius vehicle beyond the prefix is invisible for that sweep: it cannot become the readout target and cannot be captured (no beep, no card, no blip). The player sees the readout settle on a slower in-prefix car — or on nothing — while a speeder in plain sight goes uncaptured. Because parked cars consume the budget (existence is their only pre-increment test), a street lined with parked vehicles spends the cap before any moving traffic is evaluated.

**S2 — ALPR (128).** A vehicle beyond the prefix is never read. Worse than a pure miss, the quadrant competition is decided *inside* the prefix: the read goes to the nearest in-prefix vehicle in that quadrant, so the player can watch a farther car's plate ticker appear while the nearer — possibly wanted — car beside the cruiser is never read at all. The dedupe stamp then protects the wrong read from correction for its window.

**S3 — Spike strip (96).** A vehicle crossing a strip beyond the prefix is never footprint-tested that cycle: no burst, and no feedback in either direction — the failure is silent by construction (strips have no UI). At crossing speed the vehicle may clear the ±2.4 m footprint between 175 ms cycles in any case (a cadence property, distinct from the cap), but a cap miss removes even the cycles where it *would* have been tested while inside the footprint.

**S5 — Checkpoint (96).** The candidate scan finds nothing: `candVeh` stays 0 although a valid car sits inside the 16 m lane. On the Detain press, the fallback re-runs the same scan against the same prefix (`ChkDetainPress`, traffic_manager.cpp:2533–2539) — it cannot cure a cap miss — and the player is told **"Checkpoint - no vehicle in the lane"** with a vehicle visibly in it. This is the most player-legible failure of the four: a direct contradiction between the screen and the prompt.

**S4 — Braking (class (b), for contrast).** Its cap cannot be starved by far vehicles: only in-140 m vehicles consume it. Its residual exposure is different — the pre-cap coords cost is paid on every enumerated entry (§3) — and its cap binds only when more than 96 vehicles are simultaneously within 140 m, a genuinely dense local scene (a pile-up, a checkpoint queue).

---

## 3. Measurement — the frame-cost side, as far as source allows

### 3.1 What the numbers below are, and are not

Everything in this section is **call-count accounting from source**: natives invoked per scan, worst case, derived by counting call sites on each path. Two things cannot be derived from source and are **not** claimed anywhere in this audit: (1) the cost of one native call on the Switch CPU (dispatch through the runtime's caller ABI plus the game-side handler), and (2) the cost of `GET_ALL_VEHICLES` itself, which scales with the game's pool and is paid in full by every scan regardless of caps. Where a total is given, it is an arithmetic upper bound under stated assumptions — a bound, not a measurement.

### 3.2 Per-scan worst-case native-call accounting (at cap)

Assumptions: the enumerated list is at buffer size; every enumerated entry exists (existence skips are the only free ones); the walked cap fills.

| Site | Existence calls (pre-increment, ≤ total) | Per-walked natives | Walked-phase bound | Scan total (bound) | Cadence | Sustained bound |
|---|---|---|---|---|---|---|
| S1 radar (total ≤256, cap 128) | ≤256 | dead + model + seat = 3 → ≤384; coords + speed for survivors ≤ 2×128 = 256 | ≤640 | **≈900 / sweep** | 250 ms | ≈3,600 calls/s |
| S2 ALPR (total ≤256, cap 128) | ≤256 | dead + model + coords = 3 → ≤384; ≤4 winner reads ≈40 | ≤425 | **≈680 / scan** | event-shaped, ≥2 s apart | ≈340 calls/s |
| S3 strip (total ≤512, cap 96) | ≤512 | dead + speed + coords ≈ 3 → ≤288; tyre natives only on bursts (≤8 per burst) | ≤290 | **≈800 / tick** | 175 ms, only with a strip ≤120 m | ≈4,500 calls/s (arithmetic bound; needs 96+ movers near a strip — see §4) |
| S5 checkpoint (total ≤512, cap 96) | ≤512 | `ChkVehicleOk` ≈6–8 → ≤770; coords for the few valid | ≤780 | **≈1,300 / scan** | 500 ms, checkpoint open + idle | ≈2,600 calls/s |
| S4 braking (total ≤512, cap 96 in-140 m) | existence + **coords for every entry** until cap fills: ≤512×2 ≈1,024 | ≈7–8 → ≤770; corridor arithmetic ≤96 × 128 obstacles ≈12k float iterations (no natives); ≤16 temp actions | ≤790 | **≈1,800 / tick** | 175 ms | highest of the five — and it is the *correct-shape* site |

Plus enumeration itself: tools pays 1 enumeration per radar sweep and 1 per ALPR scan (separate `ToolsEnumerate()` calls, tools.cpp:791, :911); TM pays up to **2 enumerations per 175 ms cycle** (strip :1376 + traffic :1489 are separate calls) plus 1 per checkpoint scan. Enumeration cost is unboundable from source (§3.1) and is **identical under every option in §5** — no fix in this audit's space changes it.

Three honest readings of the table:

1. **The caps are doing real work.** Without them, the walked phase would run to the buffer end (256 / 512 entities) every scan. The defect is *what the budget is spent on* (pool-order prefix, parked cars included), not that a budget exists.
2. **The (b)-class site is the most expensive scan in the set.** `TmTrafficTick`'s shape — coords before the cap — costs more per tick than any (a)-site. That is the in-tree proof of what reordering costs, and simultaneously the in-tree proof that the shape is survivable at 175 ms on this port *in the scenes where it currently runs* — which is evidence, not a guarantee, for denser ones.
3. **The sustained bounds are ceilings, not observations.** Real scenes fail the early tests (a parked car dies at the seat test; most walked vehicles never reach coords at S1/S5), so real per-scan counts sit far below the bounds. Nothing in this audit measures where.

### 3.3 Where the cost lands

All five scans run inside the cooperative main tick on their cadence gates; the per-frame draw paths read cached state and make no entity calls (the tools design states this explicitly, tools.cpp:781–782). A scan's cost therefore lands as a **single-tick elongation** on its cadence tick, not as per-frame load: at 250 ms / 175 ms / 500 ms cadences, the worst case is a periodic hitch on the scan tick in a dense scene, competing with everything else that tick already does (the other subsystems' cadence work can coincide). This is also why the caps exist at all — and why the fix question is a measurement question: the trade is *worst-tick length* against *prefix correctness*, and only one side of that trade is currently measured (neither, on hardware — §3.4).

### 3.4 The measurement proposal — a separate decision, NOT built under this GO

**What already exists.** The tools enumeration carries CR-03 telemetry in the shipped build: `g_toolsLog` records every `ToolsEnumerate()` raw return, the maximum raw total seen (`enumMaxRaw`), and how often the raw total beat the 256 buffer (`enumOver`) (tools.cpp:543–549; fields at tools.h:95–103), dumped to stations.txt. That means the *reachability* half of the tools question — "does the enumerated total ever exceed 128 in real dense play, and by how much" — is **already answerable from his existing session logs**, with no new build. The TM side has no equivalent counter; its totals are locals and leave no trace.

**What an instrumented build would add** (its own candidate, his authorization, never folded into a fix):
- Per-site counters in the `g_toolsLog` idiom: enumerated total, walked consumed, cap-hit events (loop exited on `walked == cap` with entries unexamined), survivor counts per test stage. This separates "cap bound" from "cap bound *and a relevant vehicle was beyond*" only partially — relevance beyond the prefix is unknowable without evaluating it, which is the fix itself; the honest instrumentable facts are totals, cap-hit frequency, and per-stage attrition inside the prefix.
- A duration measure with its resolution problem stated: `GET_GAME_TIMER` is millisecond-granular, too coarse for a single scan. The workable shape is amortized — accumulate native-call counts (exact, from the counters) and wall time over N scans between two timer reads, yielding an average µs-per-scan and µs-per-native-call on real hardware in real scenes.
- Logging discipline: counters only, flushed through the existing throttled stations.txt path (the 1/s log-save throttle bought by the 2026-10-25 lag fix) — the instrumentation must not reintroduce per-scan file writes.
- Scenes to stage: a dense downtown drive (S1/S2), an open checkpoint with a formed queue (S5), a strip deployed at a busy scene (S3), a braking pile-up (S4 baseline). Deliverables: per-site cap-hit frequency, the totals distribution, and the amortized scan cost — the three numbers any §5 decision actually turns on.

**The decision for him:** (M1) static analysis only — this audit plus the existing `enumMaxRaw` log evidence — and decide §5 on bounds; or (M2) authorize the instrumented build as its own attributable candidate, run the staged scenes, and decide §5 on measurements. This audit takes no position; it notes only that the (a)-class defect's *existence* is source-proven, while its *frequency* and the *price of fixing it* are the two numbers still missing.

---

## 4. Reachability — when does each cap actually bind?

A cap binds when the number of **existing** vehicles enumerated before the relevant ones reaches the cap while a relevant vehicle sits later in pool order. (Null / nonexistent buffer entries are skipped free and do not consume `walked`.) The binding variable is the global enumerated total, not the local scene (§2). What the tree itself tells us about plausible totals: the authors sized the buffers at 256 (tools) and 512 (TM) — stated here as the authors' anticipation, i.e. *inference from buffer sizes*, not a measured pool size. The measured answer for the tools buffer exists in his stations.txt telemetry (`enumMaxRaw`, §3.4); no equivalent exists for TM's 512 buffer.

| Site | Binding condition | Assessment |
|---|---|---|
| S1 radar (128) | >128 existing vehicles in the pool, with a driven in-radius vehicle past the 128th | **Plausibly binds in normal dense play.** Downtown traffic + parked cars (which consume budget) is the ordinary case, not an extreme one. Frequency unmeasured — answerable from existing logs (§3.4). |
| S2 ALPR (128) | Same pool condition at a scan moment | **Plausibly binds, less often observed.** Same threshold as S1, but scans are event-shaped (movement / 15 s backstop), so exposure windows are fewer; a miss also needs the wanted car to be the beyond-prefix one in its quadrant. |
| S3 strip (96) | A strip deployed ≤120 m, and >96 existing vehicles before a crossing vehicle in pool order | **Binds only in strip scenes, but those are vehicle-rich by construction** — pursuits and roadblocks accumulate backup units, the pursued car, and ambient traffic. The 96 threshold is the lowest in the set against the largest buffer (512). |
| S5 checkpoint (96) | Checkpoint open + idle, and >96 existing vehicles before any valid in-lane car | **Binds in exactly the scene the feature builds.** A checkpoint funnels a queue into a 16 m radius while the walk that must find it is distance-blind across the whole pool. The smaller the relevant set (one lane, 16 m), the more a prefix miss shows. |
| S4 braking (96, class (b)) | >96 vehicles simultaneously within 140 m | **Binds only in extreme local density** (pile-up, checkpoint queue at capacity). Its cap is the healthy shape; no defect alleged. |

No site is "effectively unreachable": every threshold is a global pool count in the low hundreds or below, against buffers the authors sized at 256/512. Equally, no site's *frequency* is established by this audit — that is §3.4's measurement question, and §3.4's M1 route can bound the tools half from logs he already has.

---

## 5. Options — no winner declared

All options are stated against the four (a)-sites (S1, S2, S3, S5). S4 needs no option; it is the reference shape. **Sparse-scene invariance** is stated per option: a correct fix must not change results when the pool is smaller than the cap (the cap never binds, so any fix that changes sparse results has changed selection semantics, not just the cap defect).

### Option (i) — Reorder: cheap distance test before the increment (the `TmTrafficTick` shape)

- **Shape:** per site, compute coords + the site's distance test before `++walked`, so the cap budgets only in-range vehicles. S1/S2: distance is to the cruiser (already the scan's origin). S5: distance to the inspection point — it *is* the selection metric, the cleanest case. S3 is the imperfect fit: the real test is a per-strip footprint, so the pre-test can only be a proxy (distance to the player, whose 120 m strip pre-filter makes strip-reachable vehicles a subset of ≈player-local ones) — labelled as a proxy, not the footprint test.
- **Touch set:** the four loops; ≈4–6 lines each in tools.cpp (S1, S2) and traffic_manager.cpp (S3, S5). Optionally (i-b) a partial reorder — move the increment below the non-distance cheap tests (dead / emergency / seat) but keep it before coords: shrinks the waste class (parked/dead no longer consume at S1) but leaves far *driven* cars consuming, i.e. it does **not** close the distance defect; stated so the space is complete.
- **Behavioural delta:** in dense scenes, near relevant vehicles are now always evaluated; each site's selection metric among evaluated vehicles is unchanged (fastest-in-zone, nearest-per-quadrant, footprint, nearest-valid). **Sparse-scene invariant: yes.**
- **Frame-cost delta:** coords is now paid for every existing enumerated entry (up to 256 / 512 per scan) instead of only post-test survivors — precisely the S4 cost shape (§3.2, reading 2). The walked phase shrinks to in-range vehicles only. Net per-scan native bound rises toward the S4 row of the §3.2 table at the tools sites; the enumeration cost is unchanged.
- **Risks:** the worst-tick elongation in ultra-dense scenes is the thing the caps were bought against; S4 proves the shape survives at 175 ms in TM's scenes, which is evidence for — not proof of — the 250 ms tools poll in denser ones.

### Option (ii) — Two-pass: nearest-first selection inside the same cap

- **Shape:** pass 1 computes distance for every existing entry and keeps the cap-many nearest (per site: to cruiser / inspection point / player-proxy for strips); pass 2 runs today's full evaluation on exactly those. A scratch index array is needed (static-buffer idiom is already the tree's pattern for these scans).
- **Touch set:** the four loops, structurally larger than (i) — a selection pass plus the existing loop, per site.
- **Behavioural delta:** the evaluated set becomes *provably* the nearest cap-many — the strongest correctness of any option; selection among them unchanged. **Sparse-scene invariant: yes** (when total ≤ cap the set is everyone).
- **Frame-cost delta:** pass 1 pays coords for every existing entry (as (i)) plus a selection/sort over ≤512 distances (pure arithmetic, no natives); pass 2 is today's walked work on the nearest set. Strictly more pre-test work than (i) in exchange for the guarantee.
- **Risks:** the largest code change per site; for S3 the "nearest" is again a player-proxy, so the guarantee is about the proxy, not the strips; two-pass state must not leak between scans (the buffers are shared scratch — TM's two enumerations already reuse `g_tmVehBuf` sequentially).

### Option (iii) — Raise the caps

- **Shape:** raise the four constants (e.g. 128→192/256, 96→128/192). One line per site.
- **Behavioural delta:** none to selection semantics; the defect's binding threshold moves to higher density. It can never be eliminated this way: the walked cap is bounded by the buffer (256 / 512), and setting walked = buffer makes the scan effectively uncapped — the pre-fix state the caps were introduced against. **Sparse-scene invariant: yes, trivially.**
- **Frame-cost delta:** linear in the raise for the walked phase (per-walked counts in §3.2 scale directly: +64 walked at S5 ≈ +450 worst-case natives per scan). **Any specific raise's frame cost is a guess until §3.4's measurement exists — labelled as such.** Enumeration unchanged.
- **Risks:** buys density headroom at a per-scan price paid in *every* scene, dense or not (the walked phase only runs to the cap when the pool supplies that many existing vehicles — in sparse scenes the raise is free, which is the honest counter-point); the defect remains reachable at the new threshold.

### Option (iv) — Amortize: rotate the walk across cycles

- **Shape:** each scan persists a start offset and walks cap-many entries from where the last scan stopped, wrapping over successive cycles until the whole pool is covered over ceil(total/cap) cycles.
- **Touch set:** the four loops each gain a persisted offset + wraparound; no new natives; enumeration unchanged.
- **Behavioural delta:** per-cycle results become *time-varying*: a beyond-prefix vehicle is evaluated on some cycles and not others. Radar targets/captures can flicker between sweeps; ALPR quadrant winners rotate (the dedupe stamp blunts re-reads); a strip crossing becomes probabilistic per pass; the checkpoint candidate can appear and disappear across 500 ms beats (full coverage of a 512 pool at cap 96 takes ≈6 beats ≈ 3 s, arithmetic bound). Selection within any single cycle is unchanged. **Sparse-scene invariant: yes** (one pass covers the pool).
- **Frame-cost delta:** zero added natives per scan; the only option that fixes coverage without raising any cycle's cost.
- **Risks:** nondeterminism is itself a gameplay change — arguably worse than a stable miss for targeting surfaces (a capture that flickers is a different defect than a capture that waits for pool churn); the checkpoint's "no vehicle in the lane" contradiction becomes intermittent instead of persistent, which is harder to diagnose, not easier.

### Option (v) — Accept and document

- **Shape:** no code change; the four sites' dense-scene prefix behaviour is recorded as a known limitation (the timer-wrap deferral is the in-project precedent for an accepted, documented limitation).
- **Behavioural / cost delta:** none.
- **Risks:** the S5 contradiction ("no vehicle in the lane" with a car in it) and the S1/S2 silent misses remain reachable in ordinary dense play (§4), indefinitely.

**Cross-option note:** options (i) and (ii) change *which entities are evaluated* in dense scenes and nothing else; (iii) changes *how many*; (iv) changes *when*; (v) changes nothing. None of the five touches enumeration, buffer sizes, selection metrics, or cadences — any proposal that does is a different decision and is not in this audit's space.

---

## 6. Boundaries — what is NOT G-08

- **The EMS patient scan's own limits** (patient-table cap, candidate envelope, 2D-only range) — a G-14 register item, cited in §1.3 for census completeness, not absorbed or re-analysed.
- **Persona pool capacity** — G-06/07, closed (Gates A–D accepted). Not a scanner in this audit's sense (no game-pool walk).
- **Durable store caps** (LXP7 40 / LXP8 48) — G-09 territory, closed. Unrelated mechanism (record stores, not entity scans).
- **Target-selection semantics beyond the cap defect** — e.g. the pullover probe fan's disc coverage, ALPR's quadrant rule, the radar's zone rule — are established behaviour, out of scope unless the cap itself distorts them (the S2 quadrant case in §2 is the cap's distortion, and is in scope only as such).
- **`TmTrafficTick` (S4)** — no defect alleged; it appears as the reference shape and the cost yardstick only.

---

## 7. Closing statements

- **No source was changed by this audit** — the 48-file `src/` manifest is byte-identical before and after (SHA-256 of the manifest file itself recorded at both ends of the work); the only file written is this report (`docs/G08-SCANNER-AUDIT.md`).
- **Candidate `1332bcbc` remains the accepted accumulated baseline**; nothing in this audit is built, stacked, or gated yet. **FEATURES.md untouched** (still pinned to `71984a4b…`).
- **The triage's G-08 claim is confirmed in the current tree:** four class-(a) sites (radar 128, ALPR 128, strip 96, checkpoint 96), one class-(b) exception (`TmTrafficTick`), no fifth (a)-site, and the pullover fan correctly excluded. The defect's *existence* is source-proven; its *frequency* (§4) and the *price of fixing it* (§3) are the two open numbers.
- **Awaiting his decision, in order:** (1) the measurement route — M1 (static analysis + the existing `enumMaxRaw` log evidence) or M2 (an instrumented measurement build as its own attributable candidate, §3.4); (2) the fix package, if any, from §5 — informed by (1). No G-08 source edit is authorized by this audit.
