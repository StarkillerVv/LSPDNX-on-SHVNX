# Phase 1 — DoorLock pairing v2 (proximity + orientation, any model)

StarkillerVv, hardware: *"Double doors lock doesn't work.. still
single.. (original lspdnx way didn't work neither)"*. Confirmed —
and the technique itself is the suspect, not just this port of it.
The original never paired on this port either. Pairing v1
(PHASE1-DOORPAIR.md) is **replaced**; this doc is the current rule.

## Why v1 (and the original) couldn't work

Both implementations shared two assumptions:

1. **The partner is the SAME model as the targeted leaf**
   (`DL_PROBE_PAIR` tested `model == primary.model`, and so did
   v1). On this port the two leaves of a double door are often
   distinct left/right model variants, so the test rejects the
   real partner standing right there.
2. **The partner is found by sideways LOS probes** — casts offset
   ±0.9 m along the aim's right vector from the player. Where the
   probes land depends on the player's exact position and aim; a
   cast that clips the primary leaf, a frame, or nothing at all
   reports "no partner", and the result is authoritative.

Either failure alone silently degrades to single-door toggling,
which is exactly the hardware symptom, twice over.

## The v2 rule (`src/main.cpp`, DoorLock section)

While a door is targeted (either targeting path — camera raycast
or proximity fallback), an **amortized catalog scan** runs against
the targeted leaf, in slices of 48 models per tick like the
existing fallback sweep (a full scan lands in ~16 ticks):

- For every one of the 746 catalog models:
  `GET_CLOSEST_OBJECT_OF_TYPE` centered on the **targeted leaf's
  position**, radius **3.0 m** (`kDoorPairScanRange`).
- Plus, once per scan, two queries for the targeted leaf's **own
  model** centered ±1.2 m (`kDoorPairSideOffset`) along the leaf's
  own right vector. Centered on the leaf, its own model's nearest
  object is always the leaf itself; the offset centers let a
  second leaf of the same model be nearest instead — the classic
  same-model double door is not lost by dropping the same-model
  rule.

A returned object qualifies as the partner when **all** hold:

- it is not the targeted leaf (handle test, plus the existing
  0.6 m distinct-position test),
- horizontal distance to the targeted leaf ≤ **2.4 m**
  (`kDoorPairMaxHoriz`),
- same floor as the targeted leaf: |Δz| ≤ 1.6 m
  (`kDoorSameFloorZ`, measured against the leaf — the primary
  already passed the player-floor gate at acquisition),
- heading relation via `GET_ENTITY_HEADING` (SDK hash
  `0x82fe2343f8bdff0b`, verified in `include/natives.h` and
  runtime-probed like every DoorLock native): the absolute
  heading difference to the targeted leaf is within **40°**
  (`kDoorPairHeadTol`) of **0°** (same-facing pair) or of **180°**
  (mirrored pair). The leaf's heading is read once per scan.

**Any catalog model** can qualify — distinct left/right leaf
models pair. The nearest qualifying candidate wins; at most one
partner. If `GET_ENTITY_HEADING` is ever unregistered, the
heading gate is skipped (pairing degrades to proximity + floor)
rather than pairing being lost.

The completed scan is cached against the targeted leaf's
identity and re-scans on the existing 150 ms refresh throttle.
Because the rule is pure geometry, it re-derives the pair from
**either** leaf — target the partner and the first leaf qualifies
by the same tests — which is what links the pair in practice:

- **Toggle:** Right D-pad applies the new state to both leaves in
  the same tick, through both proven patterns per leaf
  (`SET_STATE_OF_CLOSEST_DOOR_OF_TYPE` +
  `SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE`, each with that leaf's
  own model + coords), and records both in the session table with
  the same state. Feed message is the plural form ("Doors locked"
  / "Doors unlocked") — unchanged.
- **Discovery:** a partner first found untracked adopts the
  targeted leaf's recorded state (applied + recorded together) —
  as before, so a pair is never half-anything from discovery on.
- **Enforcement:** unchanged; it simply maintains both records
  within its 80 m radius, as it does any tracked door.

Everything else about DoorLock is untouched: 1.0 m interact range
on both targeting paths, the same-floor acquisition gate,
default-unlocked policy, no standing prompt, on-foot only,
inactive while the menu is open. One plumbing note: the pair scan
now needs only the closest-object native, so pairing also works
in the degraded mode where the aim-probe/camera natives are
unregistered (v1 required them).

## The log — stations.txt, "DoorLock toggles" section

Every toggle appends one line to a 6-line ring printed into
stations.txt (coords are ×10, models are joaat hex as in
door_models.h). One hardware run discriminates the outcomes:

- **Paired:**
  `toggle 0x… @(4466,-9801,308) -> locked partner 0x… @(4475,-9803,308) dh=178`
  — partner model/coords and the heading difference it qualified
  under (0-ish = same-facing, 180-ish = mirrored; `dh=na` = the
  heading native was unavailable and the gate was skipped).
- **Not paired, scan saw something:**
  `toggle 0x… @(...) -> locked partner none; nearest 0x… at 1.3 m`
  — the nearest other catalog door within the 3 m scan, whatever
  disqualified it (distance / floor / heading) can be read off
  against the gates above.
- **Not paired, scan saw nothing:**
  `... partner none; no catalog door within 3 m` — the leaves are
  farther apart than the scan radius, or the partner's model is
  not in the catalog.
- **Scan not ready:**
  `... partner ? (scan incomplete)` — the toggle landed before the
  first scan for that leaf finished (~16 ticks of aiming); aim a
  beat longer and toggle again.

## Build

- `build/lspdnx.nro` — **131,072 B**, SHA256
  `f903a42dd2b9713a77e9962ab997412a3fda907c9838ef05d1115214a2796869`,
  ModuleId `e323fd99bbef7e40ca6dfd97068dbe51ab7b5e31`
  (auto-stamped by build.sh; verified non-zero on disk, and the
  stamp matches the file's SHA1), SDK post-checks **PASS**.
- Cumulative single NRO: everything from the Phase 2 build plus
  this pairing rework. Not hardware-tested — StarkillerVv's side,
  per the usual loop.

## Hardware retest

1. **MRPD lobby double doors.** Walk into Mission Row, aim at ONE
   leaf for a beat (let the scan land), press Right D-pad once →
   the feed says **"Doors locked"** (plural). Walk at BOTH leaves:
   neither may open.
2. **From the other leaf.** Aim at the OTHER leaf, press Right
   D-pad → both leaves unlock together ("Doors unlocked"). This
   is the linked-pair check: the pair must re-derive from either
   side.
3. **A sheriff front pair** (Sandy or Paleto): same test — those
   doors are the distinct-model case v1 could never see.
4. **Single-door control.** A cell gate or any single door still
   toggles alone ("Door locked", singular) and must not drag a
   nearby same-model door with it.
5. **Send back `stations.txt`.** The "DoorLock toggles" section is
   the verdict: partner lines with `dh=` values prove the geometry
   engaged; a "partner none" line names the nearest door the scan
   saw and its distance, which is the next datum if a pair still
   doesn't engage.

Tuning (StarkillerVv, 2026-10-17): door interact range raised 1.0 m -> 1.5 m (kDoorInteractRange, both targeting paths); pair heading tolerance widened 40 deg -> 45 deg (kDoorPairHeadTol, of 0 or of 180). Pair distance (<=2.4 m), scan radius (3.0 m) and same-floor gate (1.6 m) unchanged.

---

# Pairing v3 — the heading gate is dead (supersedes the v2 rule above)

V2 ran on hardware and still toggled single. This time it came
back with evidence — StarkillerVv's `stations.txt`, "DoorLock
toggles" section, decoded (coords ÷10; models per the ELS/guide
naming, `0x5ccfddb8` = V_ILEV_PH_GENDOOR004,
`0x0b11ba3d` = V_ILEV_PH_GENDOOR005):

| # | Toggle | Verdict | Nearest other | Reading |
|---|--------|---------|---------------|---------|
| 1 | `0x5ccfddb8` @(450.1, -985.7, 30.8) → locked | partner none | `0x0b11ba3d` at **1.6 m** | **The smoking gun.** A GENDOOR005 leaf 1.6 m from the targeted GENDOOR004, same z — textbook double-door spacing. Distance gate passes (≤2.4 m), floor gate passes (Δz = 0). The **only** v2 filter left that can reject it is the heading gate. |
| 2 | same door → unlocked | partner none | `0x0b11ba3d` at 1.6 m | Same rejection, both directions. |
| 3 | `0x875ff540` @(452.6, -987.4, 30.8) → locked | partner none | `0x5ccfddb8` at 3.0 m | A different door whose nearest neighbor sits exactly at the scan edge — beyond the 2.4 m pair cap, so correctly single. (Also proof the scan itself works: it sees its neighbors fine.) |
| 4 | same door → unlocked | partner none | `0x5ccfddb8` at 3.0 m | As above. |
| 5 | `0x0b11ba3d` @(446.0, -989.4, 30.8) → locked | partner none | no catalog door within 3 m | A lone GENDOOR005 elsewhere in MRPD; nothing to pair with. Correct as single. |
| 6 | `0x13196bfd` @(434.7, -983.2, 30.8) → locked | partner ? (scan incomplete) | — | The amortized scan hadn't finished when he pressed. The v2 contract's known wart, hit in the wild. |

Two failures, both in the rule rather than the machinery: the
scan demonstrably *finds* the partner leaf (rows 1–2 report it as
nearest at 1.6 m) and then a filter throws it away; and a fast
press outruns the background scan (row 6).

## Why the heading gate had to go

V2 assumed `GET_ENTITY_HEADING` on the two leaves of a double
door returns the modeled relation — equal (same-facing) or 180°
(mirrored). On this port, for these statically-placed interior
door objects, it does not return that: whatever it reports
(unbaked placement rotation, a door-system value, zero) sits
outside the 45° tolerance around both 0° and 180°, and the true
partner is discarded. A gate whose sensor lies is worse than no
gate — v3 removes it entirely. (`GET_ENTITY_HEADING` was audited
before v2 shipped: SDK hash `0x82fe2343f8bdff0b`, verified in
`include/natives.h` and runtime-probed, and the call demonstrably
executes — the values it returns for these objects are simply
not the leaves' modeled orientations.)

What protects singles now is spacing alone, and his own log
supports it: the genuine pair sits at **1.6 m**, while the
adjacent-but-separate door in row 3 has its nearest neighbor at
**3.0 m**. The 2.4 m cap falls between the two cases with room
on both sides.

## The v3 rule (`src/main.cpp`, DoorLock section)

- **Qualification is geometry only.** A candidate of any catalog
  model pairs when it is not the targeted leaf, stands within
  **2.4 m horizontal** of it, and shares its floor
  (**|Δz| ≤ 1.6 m** vs the leaf). Nothing else. Nearest wins,
  one partner max. The scan itself (amortized catalog walk,
  3.0 m radius, own-model side queries) is unchanged, as is
  everything downstream: both leaves applied + recorded in the
  same tick, pair re-derived from either leaf, discovery adopts
  the targeted leaf's state, enforcement untouched.
- **Headings are log evidence, never a gate.** The primary's
  heading is still read once per scan, a candidate's when it
  becomes the nearest-other or the partner — but only so the
  toggle log can print them. `kDoorPairHeadTol` is deleted.
- **No more "scan incomplete".** If a toggle lands while
  `pairKnown` is false for the targeted leaf — fresh target,
  fast press — `DoorPairSyncSweep` runs the entire pass (side
  queries + all 746 catalog queries) synchronously in the toggle
  tick and finishes it through the same `PairScanFinish` the
  amortized scan uses, discovery sync included. Every toggle
  now acts on a completed verdict. (Refactor note: scan start /
  side queries / finish were factored out of `DoorPairTick` into
  `PairCacheReset` / `PairScanResetAccum` / `PairScanSides` /
  `PairScanFinish`, shared by the amortized scan and the sweep.)
- **The log prints the full picture.** New line shape:
  - Paired:
    `toggle 0x… @(…) -> locked partner 0x… @(…) dist 1.6 dz +0.0 h 123/301 dh 178`
    — partner model/coords, horizontal distance, Δz vs the
    primary, both headings (primary/partner) and their
    difference, in degrees (`na` where a heading was
    unavailable).
  - Unpaired:
    `… partner none; nearest 0x… at 1.6 m dz +0.0 h 123/301 dh 178`
    — the same fields for the nearest candidate the scan saw,
    so whatever a future rejection is, the line names it.
  - `partner none; no catalog door within 3 m` — unchanged.
  - `partner none; pair scan unavailable` — replaces the old
    "scan incomplete" wording for the one case where no verdict
    can exist: the closest-object native itself unregistered
    (pairing is off, not pending).

One implementation wart worth recording: `__builtin_sqrtf`
passed as a call argument lowers to a libm `sqrtf` call in this
link (no libm exists — the same trap as the freestanding trig),
so the log's distances come from a small Newton-iteration
`DoorSqrt`. One-decimal output needs nothing better.

Everything else about DoorLock is as it was: 1.5 m interact
range on both targeting paths, same-floor acquisition gate,
default-unlocked policy, plural/singular feed messages, session
table with linked records either way.

## Build (v3)

- `build/lspdnx.nro` — **135,168 B**, SHA256
  `387358c4a2fcdd920a7f4be3d32d8452253d1095f1f79221b2e989e59006d72a`,
  ModuleId `72d4391cb517b1702c3c75811053b2fb8f8e600b`
  (auto-stamped by build.sh; SDK post-checks **PASS**).
- Cumulative single NRO: everything from the previous builds
  plus this pairing rework. Not hardware-tested yet.

## Pairing v4 — same-model discovery + durable link (2026-10-20)

His report, 2026-10-20 21:23: "Double doors still not synchronized
one to the other.. separate lock.."

**Conviction — (a) partner never found, for same-model doubles;
plus a durability defect for all pairs.** Traced end-to-end in
source and against his v2-era stations.txt:

- A double door is two catalog entries / two game objects, one
  per leaf; state is addressed per leaf (model + coords) through
  `SET_STATE_OF_CLOSEST_DOOR_OF_TYPE` +
  `SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE` (dev_ng-verified).
- Different-model pairs (MRPD's GENDOOR004/005) ARE seen by the
  centered catalog walk — his own log proves the 005 stood 1.6 m
  from the toggled 004 — and v3's qualification passes that
  geometry. But the classic double door is two leaves of the
  SAME model, and for those the centered walk is blind by
  construction: the closest object of the leaf's own model to
  the leaf is itself. v3's only same-model discovery was the
  two side probes steered by `GET_ENTITY_FORWARD_VECTOR` of
  the targeted leaf — the same sensor family the v2
  post-mortem already convicted for these objects (headings of
  statically-placed interior doors are not their modeled
  orientations on this port). Off-axis probes return the
  targeted leaf itself; the partner is never seen; the toggle
  acts on one leaf. Two independent locks.
- And even when a scan found a partner, the link lived only in
  the volatile pair cache; the two session records carried no
  link, so pair unity depended on re-derivation at every press.

**The rule as shipped (v4).** Qualification is UNCHANGED —
nearest qualifying catalog door, ≤ 2.4 m horizontal, same floor
(|dz| ≤ 1.6 m), geometry only. What changed:

1. **Discovery**: the two steered side probes are replaced by
   an orientation-free RING — eight own-model queries on
   compass offsets of 1.4 m around the targeted leaf, derived
   from its coords only. A partner at pair distance d beats
   the leaf itself at the ring center nearest it, at any
   bearing, iff d < 1.848·R; R = 1.4 m covers the whole 2.4 m
   qualification band with margin.
2. **Durable link**: when a scan completes, and at every paired
   toggle, the two session records get a RECIPROCAL LINK
   (each names the other's key). The toggle resolves the
   recorded link first (the partner record must still exist),
   the scan verdict second; the new state is applied to BOTH
   leaves in the game and recorded on both in the same tick,
   from either leaf. First acquisition of either leaf still
   resolves the pair's shared state — the discovery adoption
   applies + records the default-unlock (or the leaf's current
   state) on the partner the moment the pair is known.
   `DoorLockClaimed` / `ApplyMrpdDoors` see the same table —
   two records, one shared state, equal by construction.
   Session-table accounting unchanged (cap 64; a pair costs
   its two records, as before).
3. **Log**: one toggle line per press naming BOTH leaves, with
   `src link` or `src scan` marking which resolution wrote
   them, plus dist/dz from the two record keys.

**Why it can't mispair.** The qualification band didn't move:
the spacing evidence separates the populations — a real pair
stands 1.6 m apart (his log), the nearest SEPARATE door to a
leaf stands 3.0 m away (his log, the negative control at
(452.6, -987.4)), and the lone GENDOOR005 at (446.0, -989.4)
has no catalog door within 3 m. The 2.4 m cap sits between the
two populations with margin on both sides; the ring only adds
same-model candidates at distances the centered walk already
considered for other models — the mispair surface is identical
in kind to v3's, extended to the model class v3 couldn't see.

**Build**: `5c103d32…` (983,040 B, ModuleId `c84b0bb6…`) on
baseline `bff94ea6…` — fingerprint 5/5, signature PASS,
post-checks PASS, byte-identical double build, zero warnings,
TASK_ARREST_PED census 0, brand strings clean, catalog
untouched (746 pin holds).

## Hardware retest (v4)

1. **MRPD lobby double doors** (the GENDOOR004/005 pair at
   ≈ (450.1, -985.7, 30.8)): toggle leaf A → feed says "Doors
   locked"; PUSH leaf B — it stays locked. Toggle leaf B →
   both unlock together.
2. **A same-model double** (his pick on site — e.g. a prison
   gate pair or any interior double whose leaves share one
   model): same test — both leaves move together from either
   side. This is the case v3 could never pair.
3. **Fresh double, first-ever approach**: walk up to a double
   DoorLock has never touched → BOTH leaves get the
   default-unlock application (neither leaf is left in a
   game-side locked state).
4. **Single-door control**: the lone GENDOOR005 at
   ≈ (446.0, -989.4, 30.8) still toggles alone ("Door locked",
   singular).
5. **Send back `stations.txt`**: one toggle line per press,
   naming both leaves — `toggle 0x5ccfddb8 … -> locked partner
   0x0b11ba3d … src link dist 1.6 dz +0.0 …` (first paired
   toggle of a session may read `src scan`; later ones ride
   the recorded link).

## Pairing v5 — raycast fan at the press + locked-door sphere (2026-10-21)

**Status**: StarkillerVv reports v4's leaves STILL lock separately
(2026-10-21) — v4 is NOT hardware-confirmed and its machinery is
REMOVED by this build. Governing prep: `docs/DOOR-V5-PREP.md`.

**Why the sweep had to go**: four versions (v1-v4) iterated on
geometry around the same sensor — `GET_CLOSEST_OBJECT_OF_TYPE`
over the 746-model catalog. That sensor was never proven for door
objects on this port, and its negative verdict is SILENT: the
feed prints the singular "Door locked", indistinguishable from a
true single door. No placed-door dataset exists to bake pairs
from, so pairing stays a runtime act — but on the proven sensor.

**The v5 rule** (`src/main.cpp`, DoorLock section): at the toggle
press, a raycast fan runs on the shape-test LOS probe (the sensor
targeting already proves here). The targeted leaf's bounding-box
centre — `GET_MODEL_DIMENSIONS` centre offset transformed by
`GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS`, all Vector3 via
`MakeVec` — is the fan origin. Two object-flagged probes
(`SCRIPT_INCLUDE_OBJECT`, the targeting probe's flags/options)
run along the leaf's own plane, +/- its right vector from
`GET_ENTITY_HEADING`, 2.8 m at centre height, the leaf itself
excluded. A hit on an object whose model is in the door catalog
(`DoorModelKnown`) is the partner: live entity, fresh coords
from `GET_ENTITY_COORDS`, keyed model + coords rounded to 0.1 as
session records are. The new state is applied to BOTH leaves via
`ApplyDoorBoth` and recorded on both in the same tick; the feed
reads plural. No hit on either side = single-door toggle,
unchanged. Both sides hitting = the nearer hit wins. The pair is
re-derived at EVERY press — no stored pair state anywhere.

**Removed**: `DoorPairTick` (amortized sweep), `DoorPairSyncSweep`,
the pair cache (`PairCacheFor` verdicts as a pairing input),
`LinkDoorPair` + the `hasPair`/pair-key record fields and every
consumer (toggle resolution, `RecordDoor` back-link cleanup),
`PairScanFinish` adoption + `PairScanRing`, the whole scan
accumulator state, and the v4 constants. The `DoorLockState`
record shrank by the link fields (bool + hash + 3 floats per
entry); the state struct lost ~30 pair/scan fields. First-
acquisition adoption died with them: a fresh pair's leaves share
state from the first toggle that fans; the per-leaf default-
unlock at first acquisition is unchanged.

**The log**: the toggle line keeps its fields (primary, state,
partner + dist + dz when written) and gains the fan verdict per
side — `fan L hit 0x0b11ba3d @(4501,-9857,308) R miss`, with
`blocked <model>` for a non-catalog object hit, `nr` for a probe
that never resolved, and `fan unavailable` when the fan could
not run at all (sensor unregistered / stale leaf handle). A
pairing failure now names itself in one line.

**Locked-door sphere** (his spec): a tracked record with
`locked=true` draws one small semi-transparent WHITE sphere —
`DRAW_MARKER` type 28 (`MARKER_SPHERE`, dev_ng
commands_graphics.sch MARKER_TYPE enum), scale 0.15, colour
255/255/255 alpha 128, no bobbing — at the door's bounding-box
centre, ONLY while the player is within `kDoorInteractRange`
(1.5 m, the same 3D check targeting makes — the distance at
which the door can be unlocked; no separate sphere radius).
The record's object is resolved at its key coords each tick and
the rounded key must match before anything draws; unlocked or
out of range draws nothing. Worst-case per-frame spheres: 2
(the two leaves of one locked pair with the player standing
between them); in practice 1.

**Kept untouched**: targeting (aim raycast + fallback),
first-acquisition default-unlock, the enforcement loop,
`DoorLockClaimed`, the native apply path (`ApplyDoorBoth` per
leaf), feed texts, MRPD/station applications.

**Build**: `b3223625…` (811,008 B, ModuleId `9e85bb7c…`) on
baseline `d6a62ad1…` — fingerprint 5/5, signature PASS,
post-checks PASS, byte-identical double build, zero warnings,
TASK_ARREST_PED census 0, strings compulite/compulink 0 /
computelink 8, brace-init census 0 in the new code. Self-test:
NO delta — the counted set is untouched (headline passed=8,
counted 76) and the doorlock pin is the catalog invariant
(`PHASE1 doorlock catalog=746 sorted unique`), unchanged.

## Hardware retest (v5)

1. **MRPD lobby pair** — gendoor004 `0x5ccfddb8` / gendoor005
   `0x0b11ba3d` at ~(450.1, -985.7, 30.8): toggle leaf A -> BOTH
   leaves lock, feed "Doors locked" (plural); toggle leaf B ->
   both unlock together.
2. **Sphere**: with the pair locked, stand within unlock
   distance -> a small white sphere floats at each locked
   door's centre. Step beyond 1.5 m -> gone. Unlock -> gone.
3. **Single-door control**: the lone gendoor005 at
   ~(446.0, -989.4, 30.8) toggles alone, feed "Door locked"
   (singular).
4. **Send back `stations.txt` from the SAME boot** (the toggle
   ring is in-memory): each press shows one line with the fan
   verdicts per side, e.g. `toggle 0x5ccfddb8 @(4501,-9857,308)
   -> locked partner 0x0b11ba3d @(4501,-9857,308) dist 1.6 dz
   +0.0 fan L hit 0x0b11ba3d @(4501,-9857,308) R miss`.

## Hardware retest (v3)

1. **The same MRPD pair from his log** — the GENDOOR004/005
   double door at ≈ (450.1, -985.7, 30.8), Mission Row lobby
   area. Aim at ONE leaf, press Right D-pad → the feed must say
   **"Doors locked"** (plural). Try BOTH leaves: neither opens.
2. **Fast press.** Walk up to the same pair and toggle
   immediately, without aiming first — the synchronous sweep
   covers it; the feed must still be plural, and stations.txt
   must show no "scan incomplete" (the phrase no longer exists
   in toggle verdicts).
3. **From the other leaf.** Aim at the OTHER leaf, toggle →
   both unlock together.
4. **Single-door control.** The lone GENDOOR005 at
   ≈ (446.0, -989.4, 30.8) from his log must still toggle alone
   ("Door locked", singular) — at >3 m from any neighbor it is
   the spacing rule's negative control.
5. **Send back `stations.txt`.** The expected line for step 1
   reads `partner 0x0b11ba3d … dist 1.6 dz +0.0 h <a>/<b> dh <d>`
   — and whatever `dh` prints is the post-mortem on the v2 gate:
   the actual heading difference that 45°-of-0/180 rejected.
