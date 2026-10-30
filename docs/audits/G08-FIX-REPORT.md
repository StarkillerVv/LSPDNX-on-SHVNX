# G-08 Fix Report — Option (i): distance-first scan reorder (2026-10-28)

**G-08 is implemented** under StarkillerVv's GO of 2026-10-28
(M1 accepted; M2 held — not required before this fix). The
four class-(a) vehicle scans now reject by distance **ahead
of** the walked budget: `GET_ENTITY_COORDS` and the site's
own distance predicate moved across `++walked`, the fetched
coordinates reused downstream (the native is never called
twice for the same vehicle in a scan). Caps, buffers,
cadences, selection metrics, tie-breaking and all downstream
effects are preserved. S4 braking is **not changed**. The S3
proxy radius is **123.0 m** per his ruling (the strict
in-tree bound), not the design draft's 130 m. The S5
prefilter rejects **`d2 >= 256`** per his sharpened boundary
ruling, amending the M1 draft's `> 256`. Separately
attributable candidate stacked on the accepted baseline
`1332bcbc`.

Candidate: **2928172b**
Stack: … + Gate D (37a4d348) + G-09 (1332bcbc) + G-08 =
**2928172b**. **The accepted cumulative baseline REMAINS
`1332bcbc` until this candidate passes his source review**
(stack discipline). FEATURES.md NOT touched. M2 remains
HOLD.

- NRO: `lspdnx-2928172b.nro`, 929,792 B, SHA-256
  `2928172b1a14e1cbf2bc06bce25558b0af187599d15265e12ba134d0ff2c0667`,
  ModuleId `47f479b9bc14649d46bed2b62fe8152110ad2493`
  (size + hash verified on disk at the delivery path after
  copying).
- Source ZIP: `lspdnx-src-2928172b.zip` (66 entries,
  integrity-tested, no errors), SHA-256
  `15d66501185a7181af9644efe4eaa8df907700d0fb99508e5ce469cf925ebe11`.
  The two changed files extracted from the ZIP hash-match
  the working tree exactly.
- Incremental build: exactly **2 units recompiled**
  (`tools.cpp`, `traffic_manager.cpp`) — the touch set's
  full blast radius; no header changed, so no fan-in. Clean
  `./build.sh` **byte-identical** (direct `cmp`).
  Fingerprint audits 5/5 + signature audit PASS on both
  runs; post-checks PASS on both runs.
- Census: **169, unchanged** (Check 9 / Check1 10 /
  Check2 150, recounted with `.campaign/split/census.py`) —
  §7 justifies the absence of a new check. TASK_ARREST_PED
  (ARR) recount: **0** in source, **0** in binary strings.
  Tests NRO restored (`82d2bda5…`).
- Touched files: exactly the two authorized —
  `src/tools.cpp`, `src/traffic_manager.cpp`. The other 46
  of the 48 src files are byte-identical (§6 manifest).
  No counters, no instrumentation, no notifications added.

---

## 1. What changed, per site

The shared shape (the S4 pattern): the no-native handle
checks (null; at S1/S2 also `v == cruiser`) and
`DOES_ENTITY_EXIST` stay pre-coords in today's order — they
`continue` before the increment in both versions, so their
position is cap-neutral. Exactly one native fetch
(`GET_ENTITY_COORDS`) and one predicate (the site's own
distance test, arithmetic character-identical) move across
`++walked`. Every other predicate keeps its relative order
and operands.

**S1 — Tools radar** (`ToolsRadarSweep`, tools.cpp:798–843;
cap 128; 250 ms poll). Coords + the `rangeM` radius test
(now tools.cpp:805–807) run before `++walked` (:808); dead →
emergency → driver-seat follow in today's order, and the
zone arithmetic consumes the already-fetched `dx`/`dy`
verbatim. Selection (fastest displayed speed; fastest
over-threshold not-already-captured speeder), the 256
buffer, and the entire post-loop capture block — including
its own separate coords call on the captured vehicle
(tools.cpp:864, a different vehicle, post-loop, untouched) —
are unchanged.

**S2 — Tools ALPR** (`ToolsAlprScan`, tools.cpp:916–935;
cap 128; event-shaped cadence). Coords + the `rangeM`
envelope test (now tools.cpp:923–926) run before `++walked`
(:927); `d2` is computed once, there, and reused by the
quadrant compare. Dead → emergency follow in today's order.
The nearest-per-quadrant metric (strict `<`, first-seen wins
ties) and the whole winner second loop (existence re-check,
emergency re-gate, plate read, dedupe, alerts) are
unchanged.

**S3 — TM spike strip** (`TmStripTick`,
traffic_manager.cpp:1380–1446; cap 96; rides the 175 ms TM
cadence, enumerates only when a strip stands). The strip
prefilter is byte-unchanged (120.0f at :1372, ≤32 strips,
`pp` anchor). New: after existence, one coords fetch + a 2D
distance gate vs `pp` at **123.0 m**
(traffic_manager.cpp:1389–1391) before `++walked` (:1392).
Dead → speed ≤ 1.0 → the footprint test follow in today's
order, the footprint test consuming the same `vp`. The
footprint predicate, burst natives, once-per-pair table and
hygiene pass are byte-preserved (§5).

**S5 — TM DUI checkpoint** (`ChkScanCandidate`,
traffic_manager.cpp:2510–2528; cap 96; 500 ms supervision +
the Detain-press synchronous re-run, which calls this same
function and inherits the fix with no code of its own
changed). Coords + the candidate-radius prefilter (now
traffic_manager.cpp:2519–2522) run before `++walked`
(:2523) **and** before `ChkVehicleOk`; the prefilter rejects
`d2 >= kChkCandRadius * kChkCandRadius` — §4 proves the
boundary. `ChkVehicleOk` (:2525) and the selection compare
`if (d2 >= bestD2) continue;` (:2526) are verbatim, now fed
by the pre-computed `d2`. `ChkVehicleOk` itself is
byte-unchanged (it sits outside both diff hunks).
Candidate publication (`g_chk.candVeh/candDriver`) is
identical.

**Not touched:** S4 obstacle braking (`TmTrafficTick`,
traffic_manager.cpp:1502 loop — outside both hunks, verified
by the diff in §2); `EmsScanPatients` (in
`backup_pursuit.cpp`, byte-identical per §6 — the G-14
register item, not absorbed); every cadence gate, buffer
and cap value (128/128/96/96 walked; 256/512 enumeration).

## 2. The exact diff

```diff
--- a/src/tools.cpp
+++ b/src/tools.cpp
@@ -799,6 +799,12 @@
         const Vehicle v = Vehicle(g_toolVehBuf[i]);
         if (!v || v == cruiser) continue;
         if (!ENTITY::DOES_ENTITY_EXIST(v)) continue;
+        // G-08 (i): the range rejection runs ahead of the
+        // walked budget, so out-of-range vehicles no longer
+        // consume it; dx/dy are reused by the zone step below.
+        const Vector3 vp = ENTITY::GET_ENTITY_COORDS(v, false);
+        const float dx = vp.x - cp.x, dy = vp.y - cp.y;
+        if (dx * dx + dy * dy > rangeM * rangeM) continue;
         ++walked;
         if (ENTITY::IS_ENTITY_DEAD(v, true)) continue;
         // Emergency vehicles are never radar subjects: skipped
@@ -808,9 +814,6 @@
         // A radar target is a driven car (a parked car's zero
         // can never win the sweep anyway).
         if (!VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1, false)) continue;
-        const Vector3 vp = ENTITY::GET_ENTITY_COORDS(v, false);
-        const float dx = vp.x - cp.x, dy = vp.y - cp.y;
-        if (dx * dx + dy * dy > rangeM * rangeM) continue;
         const float fwdC = dx * fw.x + dy * fw.y;
         const float latC = dx * rx + dy * ry;
         const int32_t zone = ToolsZoneOf(fwdC, latC);
@@ -914,16 +917,19 @@
         const Vehicle v = Vehicle(g_toolVehBuf[i]);
         if (!v || v == cruiser) continue;
         if (!ENTITY::DOES_ENTITY_EXIST(v)) continue;
+        // G-08 (i): the read-envelope rejection runs ahead of
+        // the walked budget; d2 is reused by the quadrant
+        // compare below.
+        const Vector3 vp = ENTITY::GET_ENTITY_COORDS(v, false);
+        const float dx = vp.x - cp.x, dy = vp.y - cp.y;
+        const float d2 = dx * dx + dy * dy;
+        if (d2 > rangeM * rangeM) continue;
         ++walked;
         if (ENTITY::IS_ENTITY_DEAD(v, true)) continue;
         // Emergency vehicles are never scanned: skipped in the
         // selection walk they do not even hold a quadrant slot
         // against a civilian read behind them.
         if (ToolsEmergencyVehicle(v)) continue;
-        const Vector3 vp = ENTITY::GET_ENTITY_COORDS(v, false);
-        const float dx = vp.x - cp.x, dy = vp.y - cp.y;
-        const float d2 = dx * dx + dy * dy;
-        if (d2 > rangeM * rangeM) continue;
         const float fwdC = dx * fw.x + dy * fw.y;
         const float latC = dx * rx + dy * ry;
         const int32_t q = ToolsQuadrantOf(fwdC, latC);
--- a/src/traffic_manager.cpp
+++ b/src/traffic_manager.cpp
@@ -1380,11 +1380,19 @@
     for (int32_t vi = 1; vi <= total && walked < 96; ++vi) {
         const Vehicle veh = Vehicle(g_tmVehBuf[vi]);
         if (!veh || !ENTITY::DOES_ENTITY_EXIST(veh)) continue;
+        // G-08 (i): a 123 m vehicle-distance gate ahead of the
+        // walked budget. Every strip admitted above stands
+        // within 120 m of pp, and the footprint predicate below
+        // reaches at most sqrt(2.4^2 + 1.2^2) ~ 2.69 m from a
+        // strip's centre, so no vehicle the footprint test
+        // could pass is ever gated out; vp is reused by it.
+        const Vector3 vp = ENTITY::GET_ENTITY_COORDS(veh, false);
+        const float gdx = vp.x - pp.x, gdy = vp.y - pp.y;
+        if (gdx * gdx + gdy * gdy > 123.0f * 123.0f) continue;
         ++walked;
         if (ENTITY::IS_ENTITY_DEAD(veh, true)) continue;
         if (ENTITY::GET_ENTITY_SPEED(veh) <= 1.0f)
             continue; // parked on a strip is not crossing it
-        const Vector3 vp = ENTITY::GET_ENTITY_COORDS(veh, false);
         for (int32_t si = 0; si < stripN; ++si) {
             const TmPlaced& p = g_tm.placed[strips[si]];
             if (!p.obj) continue;
@@ -2502,12 +2510,19 @@
     for (int32_t vi = 1; vi <= total && walked < 96; ++vi) {
         const Vehicle v = Vehicle(g_tmVehBuf[vi]);
         if (!v || !ENTITY::DOES_ENTITY_EXIST(v)) continue;
-        ++walked;
-        Ped drv = 0;
-        if (!ChkVehicleOk(v, officer, officerVeh, drv)) continue;
+        // G-08 (i): the candidate-radius rejection runs ahead
+        // of the walked budget and of ChkVehicleOk. `>=` mirrors
+        // the selection compare against the initial bestD2: a
+        // car at exactly 16 m was never selectable, and now
+        // consumes no budget and no validity call; d2 is reused
+        // by the selection compare below.
         const Vector3 vp = ENTITY::GET_ENTITY_COORDS(v, false);
         const float dx = vp.x - g_chk.inspX, dy = vp.y - g_chk.inspY;
         const float d2 = dx * dx + dy * dy;
+        if (d2 >= kChkCandRadius * kChkCandRadius) continue;
+        ++walked;
+        Ped drv = 0;
+        if (!ChkVehicleOk(v, officer, officerVeh, drv)) continue;
         if (d2 >= bestD2) continue;
         bestD2 = d2;
         g_chk.candVeh = v;
```

Four hunks total (two per file), each confined to one scan
loop's head. Nothing else in either file moved — the
manifest (§6) and the incremental rebuild set (exactly
these two units) both confirm it.

## 3. Code-path proofs — sparse invariance + dense recovery

**Common lemma.** At each site, every predicate the reorder
crosses is a pure read: `GET_ENTITY_COORDS`,
`IS_ENTITY_DEAD`, `GET_ENTITY_MODEL` (inside
`ToolsEmergencyVehicle`), `GET_PED_IN_VEHICLE_SEAT`,
`GET_ENTITY_SPEED`, and at S5 `ChkVehicleOk` — whose only
write is its `drvOut` out-param, a loop-local (§4b). No
predicate writes game or mod state, so the *conjunction* of
pass/fail outcomes for a vehicle is independent of the order
in which these predicates are evaluated; reordering them
cannot change any vehicle's verdicts. The only semantic
lever in the whole change is **which vehicles the walked
cap admits for evaluation**. Each proof below is that lemma
plus the site's specifics.

### S1 — radar

**(a) Sparse invariance.** When the existing-vehicle count
never reaches 128, the loop visits every enumerated entry
in both versions. Per vehicle, both versions evaluate the
same predicate set — existence, coords, radius, dead,
emergency, seat — over the same operands (`dx`/`dy` derived
from the same `vp` snapshot; `rangeM` unchanged). By the
lemma the set reaching the zone/speed compares is
identical, the compares are the same strict `>` over the
same values, so `bestVeh`/`capVeh` and everything the
untouched post-loop block does with them are identical.

**(b) Dense recovery.** Pre-fix, the first 128 existing
entries consumed the budget whatever their range; an
in-range vehicle behind them in buffer order was never
evaluated — and because the pool prefix is stable while the
pool is stable, the miss repeated sweep after sweep. Now an
out-of-range vehicle changes status in exactly one respect:
from *budget-consuming, radius-rejected* to *budget-free,
radius-rejected* — same rejection, no budget. The walk
therefore reaches in-range vehicles beyond the old prefix,
up to 128 **in-range** vehicles. No vehicle's predicate
outcomes change; dead/emergency/seat still gate in-range
vehicles in the same relative order as before.

### S2 — ALPR

**(a) Sparse invariance.** Same lemma. The quadrant compare
consumes the same `d2` (now computed before the increment
instead of after it — same `vp`, same arithmetic), the
strict `<` keeps first-seen on ties in both versions, and
the winner second loop is untouched and receives identical
winners.

**(b) Dense recovery.** Out-of-envelope vehicles no longer
consume budget; in-envelope vehicles beyond the old prefix
now enter the quadrant compare. A quadrant winner can
change only by admitting a nearer in-envelope vehicle that
was previously starved — the intended recovery (pre-fix, a
farther car's plate could be read while the nearer wanted
car behind the prefix was never read, and the dedupe stamp
then protected the wrong read). No previously evaluated
vehicle's `d2` or quadrant changes.

### S3 — spike strip

**(a) Sparse invariance.** Conditional on §5's proof, and
the condition discharges there: the proxy passes every
vehicle that could pass any active strip's footprint test,
and (contrapositive) every vehicle the proxy rejects would
have failed every active strip's footprint test. So for
every vehicle, the footprint outcome is the same whether or
not the proxy ran; dead/speed/footprint run in the same
order for every walked vehicle; and when the cap never
binds, every vehicle is walked in both versions. Burst set,
pair table and hygiene are therefore identical.

**(b) Dense recovery.** A vehicle beyond 123 m from `pp`
previously consumed budget and then necessarily failed all
footprint tests (§5) — pure waste. It now consumes none.
The walk reaches vehicles within 123 m beyond the old
96-walk prefix. The set of vehicles that can newly burst is
exactly {within 123 m of `pp`, passing dead/speed, passing
a footprint test, positioned beyond the old prefix};
nothing else changes, and a gated-out vehicle could never
have burst (§5).

### S5 — checkpoint

**(a) Sparse invariance** — two steps beyond the lemma,
because the prefilter uses the selection's own bound:

- *The prefilter rejects only never-selectable vehicles.*
  `bestD2` initialises to `kChkCandRadius * kChkCandRadius`
  = 256 (traffic_manager.cpp:2508) and the selection compare
  is `if (d2 >= bestD2) continue;` (:2526), with `bestD2`
  only ever shrinking. In the pre-fix code a vehicle with
  `d2 >= 256` therefore fails the compare at every point of
  the walk and can never be published. The new prefilter
  (:2522) rejects exactly `d2 >= kChkCandRadius *
  kChkCandRadius` — the same constant expression — so its
  rejected set is precisely the never-selectable set
  (including the boundary, §4), and every vehicle with
  `d2 < 256` passes the prefilter and faces the identical
  remaining sequence: `ChkVehicleOk`, then the same strict
  compare against the same running `bestD2`, then the same
  publication.
- *Skipping `ChkVehicleOk` for rejected vehicles is
  unobservable* (§4b).

When the cap never binds, every vehicle is walked in both
versions, the evaluated set and the publication are
identical, and the Detain-press fallback — which re-runs
this same function when its standing candidate fails
validation — inherits the identity.

**(b) Dense recovery.** Pre-fix, an out-of-radius vehicle
consumed budget **and** a full `ChkVehicleOk` call (≈6–8
natives, the priciest per-entity work in the scanner
census) before the compare rejected it; in-radius vehicles
behind the 96-walk prefix were never reached, and the
Detain press's fallback rescan walked the same prefix, so
it could not cure the miss — "Checkpoint - no vehicle in
the lane" with a car visibly in it. Now out-of-radius
vehicles consume neither budget nor the validity call, and
in-radius vehicles beyond the old prefix reach
`ChkVehicleOk` and the compare. The published candidate can
change only by admitting a previously starved in-radius
valid vehicle — the intended recovery.

## 4. The S5 boundary case — exactly 16 m (his sharpened ruling)

The M1 design draft (§2.3) specified the prefilter as
`d2 > 256`. His ruling amends it to `>=`, and the shipped
code implements `>=` (traffic_manager.cpp:2522). The case
analysis:

- A candidate at exactly `d2 = 256` (16.0 m from the
  inspection point): pre-fix, it consumed one walked unit
  and one `ChkVehicleOk` call, then failed the selection
  compare (`256 >= bestD2`, with `bestD2` still at its 256
  initial value or already smaller) — **never selectable,
  in every walk state**. Post-fix, the prefilter rejects it
  before the increment: it consumes **no walked budget and
  no `ChkVehicleOk` call**. Selection outcome identical
  (unselectable in both); the only difference is budget
  accounting, which is the fix's purpose.
- A candidate at `d2` just below 256: passes the prefilter
  in both designs' terms, is walked, validated, and faces
  the unchanged strict compare — identical path.
- No candidate exists that the prefilter admits but the
  original selection's initial bound rejects, nor the
  converse: prefilter threshold and initial `bestD2` are the
  same expression, `kChkCandRadius * kChkCandRadius`, with
  `kChkCandRadius = 16.0f` (traffic_manager.cpp:1819)
  untouched.

**(b) The `drvOut` argument** (referenced from §3): reading
`ChkVehicleOk` (traffic_manager.cpp:2464–2491, verified
byte-identical to the pre-edit function)
— every test is a read (existence, dead, seat, driver
existence/dead/human, persona lookup, siren-audio,
mission-entity, custody membership, forward vector); its
writes are exactly `drvOut = 0` at entry and `drvOut = drv`
on the success path. In `ChkScanCandidate`, `drv` is a
loop-local declared per iteration (now :2524) and is read
only after a `true` return, feeding the publication. For a
prefilter-rejected vehicle the call is skipped and `drv` is
never read; there is no cross-iteration or cross-call state
for the skipped write to corrupt.

## 5. The S3 proof — restated against the shipped code

**Claim.** Every vehicle satisfying an active strip's
existing footprint predicate passes the new 123.0 m gate
(traffic_manager.cpp:1391, rejecting only
`gdx² + gdy² > 123.0f²`, i.e. `dist2D(vp, pp) > 123.0`).

**Chain, every term cited to the shipped tree:**

1. **Strip admission ≤ 120.0 m.** A strip enters the tick's
   filtered set iff `dx*dx + dy*dy <= 120.0f * 120.0f` on
   `(p.x − pp.x, p.y − pp.y)` (traffic_manager.cpp:1372,
   byte-unchanged). Hence `dist2D(p, pp) ≤ 120.0` for every
   strip the footprint test can run against this tick.
2. **Footprint reach ≤ √7.20 ≈ 2.683 m.** The footprint
   test (byte-preserved, traffic_manager.cpp:1401–1411)
   passes only if `|rz| ≤ 1.5`, `|lon| ≤ 2.4f`,
   `|lat| ≤ 1.2f`, where `(lon, lat)` is `(rx, ry) =
   (vp.x − p.x, vp.y − p.y)` rotated into the strip's
   heading frame. Rotation preserves length:
   `lon² + lat² = rx² + ry²` identically. A passing vehicle
   therefore satisfies `dist2D(vp, p) = √(rx² + ry²) ≤
   √(2.4² + 1.2²) = √7.20 ≈ 2.683 m`. (The `rz` term only
   restricts further; the 2D gate is a relaxation of the
   full test — the safe direction.)
3. **Triangle inequality** (2D Euclidean):
   `dist2D(vp, pp) ≤ dist2D(vp, p) + dist2D(p, pp) ≤
   2.683 + 120.0 = 122.683 ≤ 123.0`. A footprint-passing
   vehicle is therefore never beyond the gate. ∎

**No vehicle half-extent term is owed.** The footprint
predicate is centre-based: it tests the vehicle's coords
origin against the strip rectangle, and `TmStripTick` never
consults physical extents (no `GET_MODEL_DIMENSIONS` or
bounding test anywhere in the function). A vehicle whose
body overlaps a strip while its centre sits outside the
±2.4/±1.2 rectangle does not burst under the pre-fix code
either — that behaviour is what is being preserved, so the
strict bound 122.69 m rests entirely on in-tree constants,
and 123.0 m is that bound rounded up, per his ruling. The
design draft's 130 m physical-overlap margin was
**rejected by his ruling as unnecessary** and is not used.
The 120.0 m strip-admission radius is unchanged (:1372);
123.0 m is solely a new preliminary vehicle-distance gate.
Motion needs no term: the gate and the footprint test
consume the same `vp` snapshot within the same tick, and
`pp` is the same head-of-tick fetch the prefilter already
uses — the reorder introduces no new sampling skew (M1
§2.5, unchanged by the radius choice).

## 6. Build identity + manifest

- Incremental build (`./build-inc.sh`): fingerprint audit
  5/5, signature audit PASS; recompiled exactly
  `tools.cpp` and `traffic_manager.cpp`; post-checks PASS;
  NRO `2928172b…`, 929,792 B.
- Clean build (`./build.sh`): fingerprint audit 5/5,
  signature audit PASS; post-checks PASS; NRO `2928172b…`,
  929,792 B. **`cmp` of the two NROs: byte-identical.**
  ModuleId `47f479b9bc14649d46bed2b62fe8152110ad2493` on
  both.
- 48-file `src/` manifest taken before the edits and after
  the builds (the builds do not touch `src/`; the manifest
  was re-verified stable after building and zipping). The
  pre-edit manifest file hashes to `8fa12ab3…` — the same
  value the M1 design recorded for the baseline tree. The
  before/after manifest diff is exactly two lines:

  | File | Before (1332bcbc tree) | After (2928172b tree) |
  |---|---|---|
  | `src/tools.cpp` | `6ee850730c46a08b8390a65426bd759ffae7af84113c8837049147e8a8c9a439` | `b606626e780319de4f89f9b41a35a2ac1aa8aae81b772fba5b37b0a452271b5a` |
  | `src/traffic_manager.cpp` | `77d1c8ac75cfcc8b7f66d0c4f82f44c1fe9cec7e1867eb1b3d5859c4943f1b57` | `b25ad03f1f9046a2ec8780a29dc5790857de3c82f8d49a447358375de33933df` |

  The other **46 files are byte-identical**, including
  `backup_pursuit.cpp` (EmsScanPatients untouched) and
  `selftest.cpp`/`selftest.h` (census basis unchanged).
  Post-edit manifest file SHA-256: `903c5059…`.

## 7. Census — why no self-test was added

The reorder moves existing predicates; it introduces no new
pure function, no new classification, and no new decision
that a boot-time check could pin — the outcomes are fully
determined by the shipped predicates whose composition the
§3 proofs cover. Adding a Check2 would have required
fabricating a seam the change does not create, and his
authorization was explicit: if a self-test seemed
independently justified, stop and report instead of adding
it. None was. Recount with `.campaign/split/census.py`:
**Check 9 / Check1 10 / Check2 150 = 169**, composition
identical to the baseline; `selftest.cpp` is byte-identical
(§6), so the `passed=8` boot headline basis is unchanged.
TASK_ARREST_PED recount: 0 in source, 0 in the candidate
binary's strings.

## 8. Honesty statements + hardware acceptance (pending)

- **Switch performance is UNVERIFIED.** The call-count
  increases from M1 §3 (S1 +~14%, S2 +~19%, S3 +~52%,
  S5 +~38% at worst-case bounds — the entire increase being
  one term, coords for every existing enumerated entry) are
  **upper-bound estimates from static accounting, not
  measured CPU costs**. No per-native timing exists; nothing
  in this report is a frame-time claim. The M1 telemetry
  verdict stands as recorded there: the recorded sessions
  never bound the tools caps (max total 88 < 128), which
  establishes nothing about current-play frequency and
  nothing at all about TM scenes.
- **Hardware acceptance for this candidate is PENDING**,
  in his terms: **missed-target recovery AND visible
  hitching**, in dense **checkpoint, strip, radar and ALPR**
  scenes. Neither half is claimed here; both require the
  Switch. Unstageable density is to be recorded untested /
  NOT FORCED, never passed.
- Source-level status only: this candidate joins the
  accepted stack only on his source-review verdict. The
  accepted baseline remains **`1332bcbc`**; FEATURES.md
  stays pinned to `71984a4b`; M2 remains **HOLD**; S4
  unchanged; the EMS patient scan remains the G-14 register
  item, untouched.
