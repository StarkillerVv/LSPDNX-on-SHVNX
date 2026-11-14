# BACKUP MECHANICS #9 — Intercept-ahead pursuit joins

Candidate: **5b975ee4** — SHA-256
`5b975ee48e741d245695b3981f5bb230f74592b932fdd4274cf90bb73f47b25f` ·
1,110,016 B · ModuleId `f7d7e16826bcbd1f4556919948956524857d8fc0`

⚠ **Size collision:** 1,110,016 B is now **four-way** among delivered
NROs (`1a8e5708` #6, `6d409d4a` #7, `564b66dd` #8 — the base — and
this candidate). The hash is the only identity. Verify the SHA-256
before copying to SD.

**Base discipline:** the untouched tree clean-built first and
reproduced `564b66dd170d92add11ae6536651dc654027a38ebb0434c8ba7e122592d97a95`
byte-for-byte before any edit. Badge stays v0.9.4. Items #1–#8 are
exactly as built — the manifest diff against the `564b66dd` source
ZIP is exactly one file, `src/backup_pursuit.cpp` (168 diff lines:
the unit field, the lead-point helper, the spawn pick block, the
spawn drive block, the supervision hunt/follow block, the revert
clear). The living note `BACKUP.md`'s pursuit-machinery row was
updated to match (documentation only — `BACKUP.md` is not in the
source ZIP, same as items #1/#2/#4/#6).

## The PC rule, quoted in its exact form

Pursuit responses take a different spawn path in LSPDFR's manager:
`cWevuQUOuWAVSDWzGRBgtKQBBljL` branches on `responseType ==
Pursuit` (LSPDFR-BM:2676). The pursuit spawn function
`IZFCHLWCjpaTcLOkacEgbxMECbZi(suspect, player, allowAnyDirection,
…)` (LSPDFR-BM:4354) fetches the suspect's
`PedTaskID.EvadeCopsInVehicle` task and its road-path node list,
tests whether the road is one-way from the first two nodes, and
rolls — once per spawn computation, two independent literals
verified in the decompiled manager:

- `spawnInFront = Chance(85f)` — **85 %**
- `goAgainstTraffic = Chance(10f)` — **10 %**

The spawn position is walked from the **suspect's own position
along his course** (the pathfinder is invoked with the suspect's
Position/Direction; its occlusion predicate measures node distance
from the player). One branch rebuilds the SpawnPoint with the
heading wrapped **+180°** at the same position — the
against-traffic outcome. If the pursuit spawn yields Zero, the
manager logs "New pursuit spawn failed, falling back to old
system." and uses the ordinary ground path-walk spawn
(LSPDFR-BM:2676). In-chase, a unit classified in front drives to an
intercept point ahead of the suspect: `inFrontSpeed = max(4,
distance / timeToUs)` with `timeToUs = gap / suspectSpeed`, or
`suspectSpeed − 4` in the alternate branch, flags 262710, **10 m**
stop range (LSPDFR-CHASE:7902, :7962, :8073). No fixed lead
distance exists in the PC source — the intercept is time-based:
unit and suspect arrive together.

## What the code did before

A pursuit-flagged unit spawned **exactly like a generic unit**:
road node at its (grown) table distance behind the **player**
anchor, through `BackupFindSpawnNode` — no spawn relative to the
suspect vehicle at all (Pass B, Axis 6). After spawn it drove to
its player-frame park point until supervision's pursuit branch
took over: hunt at 32 m/s to the suspect's current position
(re-tasked ≤ every 2 s), containment follow inside the engage
radius at #4's stacked distance.

## The change (one file, `src/backup_pursuit.cpp`)

**Spawn — the roll, per spawn, at spawn time.** In
`BackupSpawnUnit`'s ground branch, when the unit is
pursuit-flagged and the seam is live (`g_bk.pursuitActive` with a
live `g_bk.pursuitVeh` — the seam's vehicle, the shared primary
in the PUR-02 multi-suspect model; all intercept geometry is
against it, target assignment untouched):

- `front = CalloutRand(0, 100) < 85` and
  `against = CalloutRand(0, 100) < 10` — two independent rolls,
  as PC rolls both flags in the one computation. `CalloutRand` is
  `[lo, hi)`, so both percentages are exact.
- The existing pick `BackupFindSpawnNode` is re-anchored on the
  suspect vehicle: anchor = suspect position, distance = the
  same #6-grown `spawnDist` (now measured from the suspect).
  - **Front (85 %):** the anchor heading passed is the suspect's
    heading **+ 180°**, which points the behind-first bearing
    table ahead of him: bearing 180 resolves straight ahead of
    the suspect, the fan {140, 220, 100, 260, 60, 300} widens
    around his front. The unit is flagged `u.intercept`.
  - **Not in front (15 %):** the plain table against the
    suspect's heading — behind the suspect, still
    suspect-relative (see the flagged reading below).
  - **Against traffic (10 %):** the accepted spawn heading is
    flipped **+180°** (wrapped) at the same position — PC's own
    branch, verbatim in shape. The unit faces back against the
    flow, toward the oncoming suspect.
- **Composition with #5/#6/#8, unchanged machinery:** the pick is
  the same function, so #5's bearing rotation (by the count of
  other active units) and 5 m node-claim records apply identically
  (the accepted point is recorded on the unit whichever anchor
  produced it); #6's grown distance is the pick's distance; #8's
  occlusion guard tests the unit's vehicle model at each
  candidate from the gameplay camera — anchor-independent, and it
  is precisely what rejects an ahead node the player can currently
  see, so the intercept spawn does not pop in in front of the
  suspect in plain sight; if every node is visible the #8
  degradation (first visible node) stands, and the raw-point
  fallback now lands ahead of (or behind) the suspect instead of
  the player. The pick's too-close rejection (dist × 0.45) is
  measured from the suspect in this path — a node can never be
  accepted on top of him.

**Drive — the intercept course.** A new field `bool intercept`
on `BackupUnit` (cleared by the struct resets, and explicitly
when the pursuit ends under the unit). While it holds:

- The **spawn drive** is the intercept course itself, not the
  park drive: `TASK_VEHICLE_DRIVE_TO_COORD` to the lead point at
  the hunt's own 32 m/s, style 786468, radius 8.0 — the
  supervision hunt's exact call shape. (The park point sits in
  the player anchor's frame behind the chase; without this, the
  supervision's 2 s re-task throttle would spend the unit's
  first seconds driving back through the chase.)
- In supervision's pursuit branch, the hunt leg (outside the
  engage radius, on the existing 2 s cadence) targets the
  **lead point** instead of the suspect's current position:
  `BackupPursuitLeadPoint` projects the suspect's position along
  his heading by `suspectSpeed × gap / (32 + suspectSpeed)` —
  the distance he covers while this unit closes the present gap
  head-on. This is the tree's approximation of PC's time-based
  intercept (`timeToUs` construction above): no lead number is
  copied, because PC has none; the closing speed reuses the
  hunt's existing 32 m/s (pursuit speeds unchanged). A
  stationary suspect projects onto his own position.
- **Fold-in (the merge), the tree's existing state shape:** the
  intercept ends and the unit becomes an ordinary joiner when
  (a) it enters the follow's engage radius — the follow is
  issued, `intercept` clears, and the unit holds #4's stacked
  distance (12 / 27 / 42 by rank) exactly like a behind joiner;
  or (b) the suspect reaches or passes the unit — the
  along-course term `(suspect − unit) · suspectForward` stops
  being negative (a suspect U-turn flips it too) — after which
  the plain hunt to the suspect's position owns it. No new
  state, no new supervision beat.

## Flagged readings (ambiguities, chosen readings stated)

1. **The 15 % outcome.** The comparison's one-liner ("85%-front")
   does not say where the not-in-front share spawns. The axis
   sections and the PC source settle it: the computation is
   suspect-relative in both outcomes (the position is walked
   from the suspect; `spawnInFront` biases which end), and the
   **only** fallback to the player-anchored "old system" is a
   Zero result. So the 15 % spawns behind the **suspect** here,
   and the Zero-fallback analogue is: seam dead / suspect
   vehicle gone at spawn time → today's player-anchored pick,
   byte-for-byte. The rejected reading (15 % = old player
   spawn) would make one roll in seven silently use a different
   spawn *system*, which no PC text supports.
2. **Roll scope: per unit, every pursuit spawn.** PC rolls inside
   its per-spawn pursuit function, and on this tree both
   auto-joins (`BackupPursuitJoinTick` → `BackupRequestUnit(...,
   true)`) and Pursuit-page requests ride the same request →
   staged load → `BackupSpawnUnit` path, so both roll
   identically. There is no per-pursuit or per-join-tick roll.
3. **Air is out of scope.** PC's pursuit spawn is a ground path
   computation; air spawning is a separate system on both sides
   (PC AroundBetween; here the fixed 300 m / +120 m spawn and
   #7's suspect-orbiting CIRCLE). The 85 % rule is ground-only;
   air is untouched, as are roadblock units — they are not
   pursuit-flagged by construction (their anchor is the block
   spot), so they never enter this branch.
4. **The one-way test and the evade-path walk are not ported.**
   PC reads the suspect's actual evade task path; this port has
   no equivalent surface, so — the same approximation style as
   #5/#6/#8 — the suspect's live heading stands in for his
   route, and the tree's node pick (with its node-heading
   result) stands in for the path walk. A suspect about to turn
   can therefore be "ahead" of where he actually goes; the
   supervision fold-in (b) absorbs that within one re-task.

## Scope held

Pursuit speeds byte-identical (hunt 32 / follow 30); PIT,
roadblock and spike logic untouched; #4's rank/stack computation
untouched; non-pursuit spawns byte-identical (the roll lives
inside the pursuit-flagged, seam-live branch only); the
stop-context, EMS and partner spawns untouched; pursuit-end
revert unchanged apart from clearing the new flag.

## Gates

Fingerprint **5/5** · signature **PASS** · post-checks **PASS** ·
clean == incremental **byte-identical** (incremental recompiled
exactly one unit) · host suite **160 passed / 0 failed**
(unchanged — it covers the pure DLS decision functions, not the
live backup pursuit path; proof for this item is the hardware
rows) · census **115, unchanged** (Check 9 / Check1 10 /
Check2 96, delta 0 — no self-test call sites added, removed or
moved; the intercept is a live path). **Manifest diff vs the
`564b66dd` ZIP:** identical 76-entry list; contents differ in
exactly **one file — `src/backup_pursuit.cpp`**; all 76 entries
of the new ZIP verified byte-identical to the built tree.

## Hardware proof rows

1. Across several pursuit joins (let auto-joins run, or request
   Pursuit-page units repeatedly), **most** joining units appear
   **ahead of the suspect** and converge head-on-ish into the
   chase instead of spawning behind you — roughly five joins in
   six, over a handful of pursuits.
2. An occasional join still comes from **behind** — the
   non-intercept share — spawning behind the suspect (not behind
   you) and chasing up.
3. Once an intercept resolves — the suspect reaches the unit, or
   the unit closes into follow range — the unit **settles into
   the stacked follow** (12 / 27 / 42 by rank) like any other
   joiner, and stays in the chase.
4. (Composition watch) An ahead spawn never visibly pops in in
   front of the suspect while you are watching that road — the
   #8 guard rejects the visible node for the next bearing; and
   no join ever lands on the suspect's own position.

## Deliverables (verified on disk)

- `lspdnx-5b975ee4.nro` — SHA-256
  `5b975ee48e741d245695b3981f5bb230f74592b932fdd4274cf90bb73f47b25f`,
  1,110,016 B, ModuleId `f7d7e16826bcbd1f4556919948956524857d8fc0`
- `lspdnx-src-5b975ee4.zip` — SHA-256
  `09f3518ba8d8887f2ae9ff24a0119f114b7c9a1ddb49e81bcee9b0a502525892`,
  894,914 B, 76 files, every entry byte-identical to the built
  tree
- This report at `docs/BACKUP-MECH-09-INTERCEPT-REPORT.md` and at
  the tree root.
