# G-08 M1 — Telemetry Evidence Review + Option (i) Reorder Design (2026-10-28)

**EVIDENCE + DESIGN ONLY — zero source edits, zero builds.** Authorized by StarkillerVv 2026-10-28 (M1 route chosen; G-08 implementation and the M2 instrumented build both remain on HOLD). Method: telemetry located and quoted verbatim from the workspace with provenance; the design is grounded in the current tree (accepted candidate `1332bcbc`) with file:line evidence; the 48-file `src/` manifest was hashed before and after this work and is byte-identical. Baseline audit: `docs/G08-SCANNER-AUDIT.md` (§§0–7). FEATURES.md NOT touched.

---

## 1. Telemetry evidence review — the tools enumeration counters

### 1.1 What the counters are (source grounding)

`ToolsEnumerate()` (tools.cpp:534–556) records the native's **raw** return before the defensive clamp: `enumMaxRaw` is the session maximum of that raw return, `enumOver` counts calls whose raw return beat **256** (the enumeration buffer's capacity), `enumCalls` counts invocations (the radar sweep and the ALPR scan each call the function, so one counter serves both consumers). Fields: tools.h:95–103. The stations.txt tools line prints them as `enum calls / maxraw / maxbuf0 / over / canary`.

Two semantics the whole section depends on:

- `enumMaxRaw` is a **total**: the game's reported vehicle-pool count for one enumeration, maxed over the session. The `walked` counter in either Tools loop can never exceed the number of existing, non-cruiser entries actually in the buffer — which is ≤ the raw total. So if a session's `enumMaxRaw` ≤ 128, the 128 walked cap **could not have filled** in that session.
- `enumOver` is about a **different threshold** — overflow of the 256-entry buffer. It is not, and is not used below as, a 128-cap reading in either direction.

### 1.2 What was searched

- `~/workspace/user/files/` — 22 `lspdnx-stations_*.txt` session files (file dates 2026-10-17 → 2026-10-21), plus one further session file under a shorter name (`stations_8_v41c.txt`, 2026-10-25). 9 carry a tools line; **6 carry recorded enumeration data**. A seventh prints the enum fields with every counter zero (`enum calls 0 maxraw 0 maxbuf0 0 over 0 canary 0`) — the 2026-10-25 station-access session, in which `ToolsEnumerate` was never called; it contributes no data and is accounted for here so the census is complete.
- `~/workspace/LSPDNX-on-SHVNX/routeb-diff/run5/lspdnx-stations.txt` and its byte-identical copies under `lspdnx-migtest/` and `lspdnx-migtest-v141/` (MD5-identical; a 2026-10-18 route-B session; **no tools line at all**).
- `~/memory/` daily notes and bank (reflections/experience) — quoted tools lines from the same sessions, cited below as cross-references, not as independent data.
- `docs/` — `AUDIT-FLAW-REGISTER.md` (the W-01 record), `CR3-RADAR-PREAUDIT.md`, `AUDIT-P3-SOAK-SHEET.md`, `CR3-ACCEPTANCE.md` (these quote the counter *format* and pass criteria; the register additionally quotes one session's values).
- `~/workspace/goals/`, `~/workspace/browser_downloads/`, the workspace root — no stations files exist there.

No other stations.txt copies were located. In particular, the only stations file from a session after 2026-10-21 is the zero-counter 2026-10-25 file above — no later session with actual enumeration data exists in the workspace; later sessions' files, if kept, were not uploaded.

### 1.3 Observed values (verbatim)

The six enum-bearing sessions, tools lines quoted exactly as written in the files:

| # | File | Session | Tools line (verbatim) |
|---|------|---------|------------------------|
| 1 | `lspdnx-stations_9_bbh6.txt` | 2026-10-19, CR-03 crash #2 session, Strawberry Ave, instrumentation build `e97408cd` | `tools: alpr reads 11 hits 0 radar overspeeds 0 sweeps 127 enum calls 144 maxraw 58 maxbuf0 256 over 0 canary 0` |
| 2 | `lspdnx-stations_13_64z2.txt` | 2026-10-19, paired stations for crashes #3/#4 | `tools: alpr reads 0 hits 0 radar overspeeds 0 sweeps 77 enum calls 77 maxraw 57 maxbuf0 256 over 0 canary 0` |
| 3 | `lspdnx-stations_11_n3lx.txt` | 2026-10-19, CR-03 crash #5 session | `tools: alpr reads 0 hits 0 radar overspeeds 0 sweeps 80 enum calls 80 maxraw 64 maxbuf0 256 over 0 canary 0` |
| 4 | `lspdnx-stations_10_5izj.txt` | 2026-10-19 evening, CR-03 draws-off test — downtown, the heaviest recorded radar load | `tools: alpr reads 0 hits 0 radar overspeeds 0 sweeps 622 enum calls 622 maxraw 88 maxbuf0 256 over 0 canary 0 draws=OFF (CR-03 test)` |
| 5 | `lspdnx-stations_35_pz2j.txt` | 2026-10-20 | `tools: alpr reads 14 hits 5 radar overspeeds 0 sweeps 152 enum calls 169 maxraw 68 maxbuf0 256 over 0 canary 0` |
| 6 | `lspdnx-stations_23_x337.txt` | 2026-10-21 | `tools: alpr reads 0 hits 0 radar overspeeds 0 sweeps 0 enum calls 1 maxraw 44 maxbuf0 256 over 0 canary 0` |

**Aggregate: 6 sessions, 1,093 `ToolsEnumerate` calls. `maxraw` values {44, 57, 58, 64, 68, 88} — the largest enumerated total ever recorded is 88. `over` = 0 and `canary` = 0 in every session; `maxbuf0` = 256 in every session.**

Independent written cross-references to the same sessions: `AUDIT-FLAW-REGISTER.md:186` and the W-01 register row (session 1: "enum calls 144, maxraw 58, maxbuf0 256, over 0, canary 0" — the W-01 closure evidence); `memory/2026-10-19.md:435` (session 1), `:470` (session 2's set), `:493` (session 3), `:610` and `memory/2026-10-20.md:147` (session 4, graded in the notes as a strong, full mixed session — 5 pullovers, a pursuit, a checkpoint closure — not a sterile drive).

The other session files: one is the zero-counter 2026-10-25 file accounted for in §1.2; two carry pre-instrumentation tools lines with **no enum fields** (`lspdnx-stations_34_0mc1.txt` — the 383-sweep crash #1 session, on the build that predates the instrumentation; `lspdnx-stations_18_g51d.txt` — reads 5, hits 2, sweeps 0), and fourteen carry no tools line (Tools-off or pre-Tools sessions, 2026-10-17/18 era, plus the route-B copies above).

### 1.4 The 128 question — answered at exactly the strength the data supports

- In every recorded session the enumerated total stayed at or below **88** — at most ≈69% of the 128 walked cap. Across 1,093 recorded enumerations, including the heaviest recorded downtown session (622 sweeps), the total **never reached, let alone exceeded, 128**.
- The binding condition for S1/S2 — more existing vehicles in the pool than the 128 budget, with a relevant vehicle behind them — therefore **did not occur in the recorded sessions**. Arithmetically it could not have: walked ≤ existing entries ≤ raw total ≤ 88 throughout.
- `enumOver` = 0 everywhere is a separate fact about the **256-entry buffer** threshold: the raw total never beat the buffer. It is not evidence about the 128 cap and is not used as such. (Had `over` been nonzero it would have implied totals > 256 and hence 128-exceedance as a corollary; it is zero, so the operative number is `maxraw` itself.)
- **The required distinction, stated for the general case so no future reading of this section can overreach:** a pool total above 128 establishes only the *possibility* of prefix starvation — the binding condition. A demonstrated miss additionally requires that a relevant vehicle actually sat beyond the prefix in an affected scan, which neither counter can show: the counters record totals, not positions. Nothing in this review upgrades exceedance (had it been observed) into demonstrated misses — and, symmetrically, the sub-128 observations below are scoped to exactly the sessions recorded, not to play in general.

### 1.5 Coverage — what these sessions can and cannot speak for

**Can speak for:** Tools enumeration totals during radar/ALPR-on sessions, 2026-10-19 → 2026-10-21, predominantly downtown Los Santos driving from the CR-03 investigation period, including one sustained heavy session (622 sweeps) and sessions with live ALPR reads and hits (14 reads / 5 hits in session 5). These were real dense-traffic drives, several of them full mixed sessions.

**Cannot speak for:**

- **Any session after 2026-10-21.** The single later stations file on record (2026-10-25, station access) recorded zero enumeration calls. All six data-bearing sessions predate the G-series entirely; the accepted baseline `1332bcbc` has produced no telemetry in this corpus. (The counters still ship unchanged in the current build, so future sessions would print the same line — none are on record.)
- **The TM sites — S3, S5 (and S4).** No TM equivalent counter exists: TM enumeration totals are locals that leave no trace (audit §3.4). The telemetry says **nothing** about TM pool totals in any session, and the tools numbers must not be extrapolated to TM — the TM buffer is 512, its enumeration moments differ, and its signature scenes (checkpoints, roadblocks, pursuits) deliberately concentrate vehicles in ways downtown driving does not.
- **Scenes denser than the recorded drives.** A formed checkpoint queue, a multi-unit roadblock, a pile-up: none is in the recorded corpus as a Tools session. The observed maximum (88) is a maximum over *these* sessions, not a bound on the game's pool.
- **Positions.** Even inside the recorded sessions the counters carry no pool-order information. (Immaterial here — totals never approached the cap — but it permanently bounds what this telemetry kind can prove: exceedance at most, never a miss.)

### 1.6 Adequacy verdict

- For the narrow question *"did the S1/S2 cap bind in the recorded radar/ALPR sessions?"* — the telemetry is **adequate, and the answer is no**, with margin (max 88 against a cap of 128) and across the heaviest session on record.
- For the decision-grade question *"how often does the S1/S2 cap bind in representative current play?"* — the telemetry is **inadequate**: six sessions from a single week (2026-10-19 → 21), all CR-03-context downtown drives, none from the current build, none from the most recent week, none from checkpoint/strip scenes. It establishes that ordinary downtown driving in those sessions ran at ≤88 pool vehicles; it cannot bound today's frequency.
- For S3/S5 there is no telemetry at all, adequate or otherwise (§1.5).

This inadequacy is returned as a finding, per his instruction, rather than papered over with hypothetical numbers. If a current-play frequency claim — or any TM number — is wanted before the fix package is chosen, that is exactly the M2 instrumented build's job, and M2 remains his separate decision. The Option (i) design in §2 does not depend on the frequency either way: the defect is source-proven (audit §§1–2), the reorder is sparse-scene-invariant (§2), and its worst-case price is bounded (§3). Frequency decides urgency, not correctness.

---

## 2. Option (i) reorder design — S1, S2, S3, S5

### 2.0 The shared shape (the S4 pattern, stated once)

Reference: `TmTrafficTick` (traffic_manager.cpp:1494–1500) — handle sanity + existence → `GET_ENTITY_COORDS` → 2D distance reject (140 m) → `++walked` → all remaining predicates → selection. Option (i) applies exactly this shape to the four class-(a) loops:

- **Keep pre-coords, in today's order:** the no-native handle checks (null handle; at S1/S2 also `v == cruiser`) and `DOES_ENTITY_EXIST`. Three reasons: they are the guard that makes the coords call meaningful; they never consumed walked budget in either design (they `continue` before the increment today as well), so their position is cap-neutral; and keeping them put makes the diff minimal — the reorder moves exactly **one native (coords) and one predicate (the distance test)** across the increment, nothing else.
- **Move before `++walked`:** `GET_ENTITY_COORDS` + the site's own distance predicate — the same arithmetic, the same anchor point, the same radius value as today's post-increment test.
- **Keep after `++walked`, in today's relative order:** every other predicate and the selection step, consuming the already-fetched coords. No coords call is ever duplicated.
- **Unchanged at every site:** the enumeration call and buffer, the walked cap value (128/128/96/96), the cadence gates, the selection metric and its tie behaviour, and all post-loop bookkeeping (capture firing, winner reads, pair hygiene, candidate publication).

**Sparse-scene invariance — the general argument** (per-site notes follow): when the enumerated existing count never reaches the cap, today's loop and the reordered loop evaluate the *same predicate set* for every vehicle and select from the same evaluated set. The reorder only changes the order of two pure predicates (coords fetch, distance) relative to other pure predicates — and the predicates at all four sites are pure: `IS_ENTITY_DEAD`, `GET_ENTITY_MODEL`, `GET_PED_IN_VEHICLE_SEAT`, the footprint arithmetic, and `ChkVehicleOk` write no game or mod state (ChkVehicleOk's single write is its `drvOut` out-param on the success path — handled explicitly at S5). Where the cap *does* bind, the evaluated set changes — that is the fix, and it changes in exactly one direction: vehicles failing the distance predicate stop consuming budget.

### 2.1 S1 — Tools radar (`ToolsRadarSweep`, tools.cpp:791–843; cap 128; 250 ms poll)

Today: null/cruiser → existence → **`++walked`** → dead (:803) → emergency/model (:807) → driver-seat → coords → radius (`rangeM`, 2D vs the cruiser position `cp`) → zone arithmetic → speed → best/capture compares.

Design, in order:

1. `!v || v == cruiser` → skip (unchanged).
2. `!DOES_ENTITY_EXIST(v)` → skip (unchanged).
3. **`vp = GET_ENTITY_COORDS(v, false)`** — moved up from its post-seat position.
4. **`dx/dy` vs `cp`; if `dx²+dy² > rangeM²` → skip** — moved up verbatim; `rangeM` is the store's shared Radius value (default 70, user range 10–100, core.h:571; tools.cpp:790) — no constant changes.
5. `++walked` (the loop still terminates at `walked == 128`).
6. dead → emergency → driver-seat → zone arithmetic (`fwdC`/`latC` from the already-fetched `vp`) → speed → best/capture compares — all verbatim from today.

Preserved: the selection (fastest displayed speed for the readout; fastest over-threshold not-already-captured speeder for the capture), zone gating, the 250 ms poll cadence, the 256 buffer, and the entire post-loop capture block (beep, card, blip, flag — including its own separate coords call on the captured vehicle).

Sparse invariance: trivially true — the predicate set per vehicle is identical and the radius test consumes the same `vp` the zone step uses. One honest cost note (not a result change): today a vehicle failing dead/emergency/seat never pays for coords; under the design it pays coords before those tests. Coords has no side effect and its value feeds only predicates that run in both designs for every vehicle reaching them (§3 prices this).

### 2.2 S2 — Tools ALPR (`ToolsAlprScan`, tools.cpp:911–935; cap 128; event-shaped cadence)

Today: null/cruiser → existence → **`++walked`** → dead → emergency → coords → `d2` radius (`rangeM`) → quadrant compare (nearest per quadrant).

Design, in order:

1. `!v || v == cruiser` → skip; `!DOES_ENTITY_EXIST(v)` → skip (unchanged).
2. **`vp = GET_ENTITY_COORDS(v, false)`; `d2` vs `cp`; if `d2 > rangeM²` → skip** — coords + radius moved up; `d2` computed once, here.
3. `++walked`.
4. dead → emergency → quadrant compare using the `d2` from step 2 — the selection verbatim (nearest per quadrant; the strict `<` keeps the first-seen vehicle on ties, as today).

Preserved: the nearest-per-quadrant metric; the entire second loop over quadrant winners (existence re-check, emergency re-gate, plate read, dedupe stamp, records roll, hit alerts) untouched; the cadence (context-live / ≥10 m cruiser movement / 2 s floor / 15 s backstop) untouched; the 256 buffer.

Sparse invariance: trivially true, same argument as S1. Note that today's S2 already pays coords for every walked non-emergency vehicle before its radius test; the design pays it for every existing vehicle — the delta is confined to dead/emergency vehicles and to entries beyond today's walked prefix (§3).

### 2.3 S5 — TM DUI checkpoint (`ChkScanCandidate`, traffic_manager.cpp:2496–2517; cap 96; 500 ms supervision + Detain-press fallback)

Today: null → existence → **`++walked`** → `ChkVehicleOk` (the expensive validity filter, traffic_manager.cpp:2457–2485) → coords → `d2` vs the running `bestD2` (initialised to `kChkCandRadius²` = 256) → nearest wins.

Design — the order stated explicitly, as required:

1. `!v` → skip; `!DOES_ENTITY_EXIST(v)` → skip (unchanged).
2. **`vp = GET_ENTITY_COORDS(v, false)`; `dx/dy` vs `(g_chk.inspX, g_chk.inspY)`; if `dx²+dy² > kChkCandRadius²` (16² = 256) → skip.** The pre-test uses the **static** candidate radius — the selection's own initial bound — not the running best.
3. `++walked`.
4. `ChkVehicleOk(v, officer, officerVeh, drv)` — verbatim, now paid only for in-radius vehicles.
5. Selection compare against the running `bestD2` using the `d2` from step 2 (`if (d2 >= bestD2) continue;`, then publish `g_chk.candVeh/candDriver`) — semantics verbatim: strictly-nearer displaces, ties keep the earlier vehicle.

Why this order: the radius test is the cheapest relevance gate available (one native + arithmetic) and its distance *is* the selection metric's distance, so pre-testing it cannot exclude any vehicle the selection could ever take (proven below). `ChkVehicleOk` is the most expensive per-entity work in the whole census (≈6–8 natives — vehicle dead, driver seat/existence/dead/human, persona read, siren-audio, mission-entity, forward vector — plus the custody query) and it is pure; deferring it behind both the radius gate and the counter is where the entire saving lives. The other conceivable order (existence → `++walked` → coords+radius → `ChkVehicleOk`) would still spend the cap on out-of-radius vehicles and does not fix the defect — it is not Option (i).

Preserved: the nearest-valid-to-inspection-point metric (same anchor, same constant `kChkCandRadius` = 16.0f, traffic_manager.cpp:1811); the 500 ms supervision cadence (`kChkTickMs`, :1807) and the Detain-press synchronous re-run (`ChkDetainPress`, :2533–2539) — both call the same function, so both inherit the fix; the 512 buffer; candidate publication identical.

Sparse invariance — **true, but this is the one site where the argument needs two explicit steps** (flagged as such rather than folded into the general claim):

- **(a) No out-of-radius vehicle can be selected today.** Today's selection initialises `bestD2` to 256 and only ever shrinks it; a vehicle with `d2 ≥ 256` fails `d2 >= bestD2` at every point of the walk. Gating on `d2 > 256` before the counter therefore excludes only never-selectable vehicles.
- **(b) `ChkVehicleOk` is side-effect-free apart from `drvOut`.** Verified at :2457–2485: every test is a read (existence, dead, seat, driver existence/dead/human, persona lookup, siren-audio, mission-entity, custody membership, forward vector); its one write is `drvOut = drv` on the success path. Skipping it for out-of-radius vehicles changes no state; for in-radius vehicles it runs verbatim and its `drvOut` feeds the same compare as today.

With (a) + (b), sparse results are identical, and dense results change only by admitting in-radius vehicles that pool order previously starved.

### 2.4 S3 — TM spike strip (`TmStripTick`, traffic_manager.cpp:1365–1446; cap 96; rides the 175 ms TM cadence)

Today: strip prefilter (placed strips within 120.0 m 2D of the player position `pp`, ≤32 strips; literal `120.0f` at :1372) → enumerate → null/existence → **`++walked`** → dead → speed ≤ 1.0 → coords → per-strip footprint test (`|rz| ≤ 1.5`; `|lon| ≤ 2.4`; `|lat| ≤ 1.2` in the strip's frame, :1397–1403) → burst + pair table.

Design, in order:

1. Strip prefilter — verbatim (same `120.0f`, same ≤32 cap, same `pp` anchor). If no strip is near, no enumeration happens, exactly as today.
2. `!veh` → skip; `!DOES_ENTITY_EXIST(veh)` → skip (unchanged).
3. **`vp = GET_ENTITY_COORDS(veh, false)`; proxy: `dx/dy` vs `pp`; if `dx²+dy² > R²` → skip**, with **R = 130.0 m** — derived and proven in §2.5.
4. `++walked`.
5. dead → speed ≤ 1.0 → per-strip footprint test using the `vp` from step 3 — verbatim: footprint, burst natives, once-per-pair table, and the hygiene pass all untouched.

Preserved: the footprint test itself is the selection and is unchanged in every term; the cadence (the strip pass rides `TmTrafficTick`'s 175 ms gate and enumerates only when a strip stands — both untouched); the 512 buffer; the strip prefilter radius `120.0f` untouched — the proxy is a *new, second* radius applied to vehicles, not a change to the strip filter.

Sparse invariance: true **given §2.5's proof** — the proxy excludes only vehicles that cannot pass any active strip's footprint test this tick; every vehicle that could pass is retained and footprint-tested verbatim. The proof obligation is discharged in §2.5, not asserted here.

### 2.5 The S3 proxy bound — derivation and proof

**Claim:** with R = 130.0 m, no vehicle excluded by the proxy could have passed the footprint test of any strip in this tick's filtered set.

**Terms, every one cited to the tree:**

- **Strip admission.** A strip `p` enters the tick iff `dx²+dy² ≤ 120.0f²` on `(p.x−pp.x, p.y−pp.y)` (traffic_manager.cpp:1370–1372). So `dist2D(p, pp) ≤ 120.0` for every strip the footprint test can run against this tick.
- **Footprint reach.** With `(rx, ry) = (vp.x−p.x, vp.y−p.y)` rotated into the strip's heading frame, the test passes only if `|lon| ≤ 2.4f` and `|lat| ≤ 1.2f` (and `|rz| ≤ 1.5f`) (:1397–1403). Rotation preserves length, so `lon² + lat² = rx² + ry²` identically; hence any passing vehicle satisfies `dist2D(vp, p) = √(rx²+ry²) ≤ √(2.4² + 1.2²) = √7.20 ≈ 2.683 m`. (The `rz` term only restricts further, so the 2D proxy is a relaxation of the full test — the safe direction.)
- **Triangle inequality** (2D Euclidean): `dist2D(vp, pp) ≤ dist2D(vp, p) + dist2D(p, pp) ≤ 2.683 + 120.0 = ` **122.683 m** for any vehicle passing any active strip's footprint this tick.

**Vehicle half-extent term — addressed explicitly, as required.** The footprint predicate is *centre-based*: it tests the vehicle's coords origin against the strip rectangle, and `TmStripTick` never consults the vehicle's physical extents (no `GET_MODEL_DIMENSIONS`, no bounding test anywhere in the function). A vehicle whose body physically overlaps a strip while its centre sits outside the ±2.4/±1.2 rectangle does **not** burst under today's code — it is outside the behaviour being preserved. The behaviour-preserving bound therefore needs no half-extent term: **H = 0 by the predicate's own definition**, and the strict bound from in-tree constants alone is **122.69 m**.

**Adopted radius: R = 130.0 m** = 120.0 (prefilter) + 2.69 (footprint diagonal, rounded up) + 7.31 m of banked margin. The margin is not needed by the proof; it is adopted so the proxy stays safe even under a *stronger* reading of "could intersect" — physical overlap rather than the code's centre test. Under that reading, a vehicle can touch the footprint only if its centre lies within (footprint diagonal 2.69 + its own half-extent reach) of the strip centre, and the banked 7.31 m covers any vehicle half-extent up to 7.31 m. **Labelled assumption:** no single vehicle entity in GTA V has a half-length above ≈6.5 m (the longest vehicle models are ≈13 m overall — bus/coach/tanker class). That is game-content knowledge, **not** an in-tree constant, and it is used only to size the safety margin, never the proof. (The tree's own dimension consumers — `StopBehindPoint`, pullover.cpp:500–520 — take per-model lengths from `GET_MODEL_DIMENSIONS` with 4.6 m fallbacks for ordinary cars; consistent with the assumption, but not a substitute for it.)

Two consequences of the interval structure, stated so the choice is not mistaken for a guess:

- Any R in **[122.69, ∞)** is correctness-safe for the centre-test behaviour; R only shapes how much of the pool reaches the (unchanged) walked phase. If he prefers to rest on in-tree constants alone, **R = 123.0 m** (the strict bound rounded up) is equally defensible. R = 130.0 m is recommended because the margin costs almost nothing: the pre-test is one coords call per existing vehicle regardless of R (§3).
- **Motion term — considered and dismissed, with reasoning.** The proxy and the footprint test consume the *same* `vp` snapshot inside the *same* `TmStripTick` call, and `pp` is fetched once at that call's head (:1367) — the same `pp` the strip prefilter already uses. The question the proxy answers is purely intra-tick: *at this tick's positions, could this vehicle pass this tick's footprint test?* Vehicle motion between ticks (≤ speed × 175 ms) changes which tick a crossing lands in — that is the cadence exposure the audit (§2) already identified, and it is identical before and after the reorder because cadence, enumeration timing, and the tick's snapshot structure are all unchanged. The reorder introduces no new sampling skew: today's footprint test already compares a per-vehicle `vp` against static placed positions, with `pp` sampled at the same head-of-tick point for the prefilter. No motion allowance is therefore added — adding one would defend against a cross-tick effect the reorder does not create.

**Conclusion:** a fully defensible bound exists from in-tree constants (122.69 m strict; 130.0 m adopted with a labelled-assumption margin), so the conservative fallback is not needed. It is recorded for completeness: if the proxy were rejected, S3 could keep today's order while S1/S2/S5 reorder — S3's defect would remain, bounded by its strip-scene condition (audit §4).

---

## 3. Native-call deltas — bounds, by the audit's accounting method

**Method restated** (audit §3.2): worst-case call-count accounting — enumerated total at buffer cap, every enumerated entry exists (existence skips are the only free ones), the walked cap fills. "After" applies the §2 designs. `GET_ALL_VEHICLES` itself is excluded from both columns: it is identical before/after and its cost is unboundable from source (audit §3.1), as is the cost of any single native call on the Switch CPU. These are arithmetic ceilings, not measurements; real scenes sit far below them (audit §3.2, reading 3).

| Site | Before (bound / scan) | After (bound / scan) | Δ worst case | Cadence | Sustained bound, after (before) |
|---|---|---|---|---|---|
| S1 radar (total ≤256) | ≈900 — existence ≤256 + dead/model/seat ≤384 + coords+speed for survivors ≤256 | ≈1,024 — existence ≤256 + **coords-all ≤256** + dead/model/seat ≤384 + speed ≤128 | **+~128 (+14%)** | 250 ms | ≈4,100/s (≈3,600) |
| S2 ALPR (total ≤256) | ≈680 — existence ≤256 + dead/model/coords ≤384 + winner reads ≈40 | ≈810 — existence ≤256 + **coords-all ≤256** + dead/model ≤256 + winner reads ≈40 | **+~130 (+19%)** | event-shaped, ≥2 s apart | ≈405/s (≈340) |
| S3 strip (total ≤512) | ≈800 — existence ≤512 + dead/speed/coords ≤288 | ≈1,216 — existence ≤512 + **coords-all ≤512** + dead/speed ≤192 | **+~416 (+52%)** | 175 ms, only with a strip ≤120 m | ≈6,950/s arithmetic ceiling (≈4,500) — requires 512 existing vehicles *and* 96 of them within 130 m of the player; a bound, not a scene |
| S5 checkpoint (total ≤512) | ≈1,300 — existence ≤512 + `ChkVehicleOk` phase ≤770 + coords for the few valid | ≈1,800 — existence ≤512 + **coords-all ≤512** + `ChkVehicleOk` ≤770 (in-radius only) | **+~500 (+38%)** | 500 ms, checkpoint open + idle | ≈3,600/s (≈2,600) |

**Reading the deltas honestly:**

- The entire increase at every site is **one term**: coords now paid for every existing enumerated entry (≤256 / ≤512 per scan) instead of only for post-filter survivors. Every other term is unchanged or shrinks — the walked phases now run on relevant vehicles only, and at S5 the `ChkVehicleOk` phase (the priciest per-entity work in the census) stops being paid for out-of-radius vehicles at all, which in any real scene is most of the pool.
- **The in-tree yardstick** (audit §3.2, reading 2): the already-shipped class-(b) braking scan S4 bounds at ≈1,800 natives per tick at the *175 ms* TM cadence and runs on hardware today. The reordered S3 (≈1,216 at 175 ms) sits below it per-tick; the reordered S5 (≈1,800 per scan) matches its per-scan bound at a 500 ms cadence — roughly a third of S4's sustained rate; the reordered tools sites sit well below it at slower cadences. This is evidence the reordered shapes are survivable on this port, **not a guarantee** for scenes denser than S4 currently meets — the same caveat the audit attached to S4 itself.
- **Physical-packing note for S5's ceiling:** 96 vehicles simultaneously inside a 16 m radius disc is beyond plausible packing (the disc is ≈804 m²; 96 vehicles would allow ≈8.4 m² each — less than one car's footprint). S5's realistic walked count is scene-limited (a checkpoint queue), not cap-limited, so its realistic after-cost sits far below the 1,800 bound. Stated as reasoning, not measurement.
- **What did not change in cost:** enumeration calls per scan (identical), buffer sizes, cadences, and all post-selection work (captures, winner plate reads, tyre bursts, temp actions).

**What remains unmeasurable without Switch timing** — the explicit list:

1. **Per-native-call cost** on the Switch CPU, through the SHVNX caller ABI plus the game-side handler. Every number in this section is a count, not a time.
2. **`GET_ALL_VEHICLES`' own cost** as a function of pool size — paid identically before and after the reorder; unboundable from source.
3. **Real per-stage attrition** in real scenes — how many enumerated vehicles on a given street are dead, parked, emergency, or out-of-radius. The entire gap between the bounds above and observed cost lives here.
4. **TM pool totals in any scene** — no TM counter exists (§1.5). S3/S5 frequency, and their typical enumerated totals, are unknown rather than merely imprecise.
5. **Pool-order vs distance correlation** — whether relevant vehicles actually sit beyond the prefix when totals exceed caps. Counters record totals, not positions (§1.4); source cannot see game pool internals. Telemetry can at most show exceedance; only the fix itself — or M2-class instrumentation that evaluates beyond the prefix — could ever show a miss.
6. **Coincidence cost** — scan ticks landing on the same cooperative main-tick as other subsystems' cadence work. A scheduling interaction no static count captures (audit §3.3).

---

## 4. Boundaries and closing statements

- **Boundaries held:** S4 braking is unchanged — it appears only as the reference shape and cost yardstick. The EMS patient scan is untouched and remains the G-14 register item. No capacity, buffer, cadence, selection-metric, or format change appears anywhere in this design. **FEATURES.md NOT touched.**
- **His stated positions, recorded as context and not re-argued:** rotation (audit Option iv) is disfavoured for radar and checkpoints, because it trades persistent misses for unstable targeting; raising caps alone leaves the underlying defect in place. Option (i) is the **leading candidate, not the selected fix** — this document is a design for his decision, and §1.6's adequacy verdict (frequency for current play unestablished; TM wholly unmeasured) stands as one of that decision's inputs alongside it.
- **No source was changed by this work** — the 48-file `src/` manifest is byte-identical before and after; the only file written is this report (`docs/G08-M1-DESIGN.md`).
- **Candidate `1332bcbc` remains the accepted accumulated baseline.** G-08 implementation and the M2 instrumented build both remain on **HOLD** pending his decision.
- **Decisions his, in order:** (1) whether the §1 telemetry — adequate for the recorded sessions, inadequate as a current-play frequency claim, silent on TM — suffices to proceed, or whether M2 is authorized first; (2) the fix package: Option (i) as designed here (including the S3 proxy at R = 130.0 m, or 123.0 m on the strict in-tree bound), another option from the audit's §5, or none.
