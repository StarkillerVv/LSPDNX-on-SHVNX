# EXTENDED-SCAN FIXES, BUILD 3 OF 7 — Pursuit truth + PC-auto tactics (X-7 + DECISION 5)

Candidate: **1b14f680** — SHA-256
`1b14f680943146790b06dca69910db323f88892dc038602ff68fdc4865f9ae8e` ·
1,138,688 B · ModuleId `422cab70760cd77c6a8cad0cbb66b0bd04f070f9` ·
badge v0.9.4.

⚠ **Size collision:** 1,138,688 B is shared with the base `b0ff2f51`
itself (and with `da6f39cf`). The hash is the only identity — verify
the SHA-256 before copying to SD.

**Base discipline:** the untouched tree clean-built first and
reproduced `b0ff2f51a282241ff6ec43f59275653a944bbae7a2abc9b407528e9953c602ac`
byte-for-byte before any edit.

**DECISION 5 SUPERSESSION, recorded first as ordered:** this build
retires StarkillerVv's own 2026-11-13 tactic-lite design (BACKUP
MECHANICS #10: the manual Hardcore toggle picked the chase profile,
2 states) in favour of LSPDFR+'s automatic three-state tactic — his
2026-11-14 pick of PC auto over "both". The toggle itself, its store
field and its menu row all survive with their OTHER job (below).

**Scope:** exactly one file in the source delta —
`src/backup_pursuit.cpp`. The living note `BACKUP.md` gained the
rewritten tactic row (documentation; not a source-ZIP member, as in
prior builds). Nothing outside X-7 and Decision 5 moved.

## X-7a — the evading charge follows the suspect's own latch

`PursuitSuspect` gains an `origin` field, written by
`PursuitLatchSuspect` from the `origin` argument of the
`PursuitStart` call performing that latch — the actual latch path
that caught THIS suspect (the stop funnel's `kPuOriginStop`, or a
callout chase's `kPuOriginCallout`). `PursuitFileEvadingFor` no
longer reads `g_pu.origin`; it files
`PursuitEvadingChargeName(s.origin)` — a pure helper holding the
shipped name table (stop → "Fleeing Traffic Stop", anything else →
"Evading Arrest"), so the filing and the boot battery read one
table.

`g_pu.origin` keeps its other jobs, byte-untouched: the D5 join
gate (a latch joins only its own family) and PUR-14's
`PursuitEndFromCallout`. Stated plainly: under the D5 gate as
shipped, a joiner's latch origin currently always equals the
incident origin, so the values coincide on today's reachable
paths — the fix makes the suspect the source of his own charge,
so the filing can never again be decided by the first latch's
history; the per-suspect field is the correct home, and the
self-test pins the mapping per origin.

## X-7b — durable pursuit stats count per suspect

Every ending in the tree funnels through
`PursuitFileSuspectEnding` exactly once per suspect
(`PursuitResolveSuspect`, and `PursuitFinish` for the global
closers). The durable increments moved there, beside the session
counts that were already per-suspect:

- `kPuEndArrested` → `data.won += 1` (+ save)
- `kPuEndLost` / `kPuEndGivenUp` → `data.lost += 1` (+ save)
- `kPuEndWrecked` → neither (the LXP12 format has no wrecked
  counter; a wrecked final wrote nothing before, either)

The mapping is the pure helper `PursuitStatsOutcomeFor(ending)`,
shared with the boot battery. `PursuitClosePursuit` no longer
writes won/lost at all — its switch keeps the pursuit-over feed
lines, and the D4 final-suspect rule still governs exactly what
it governed besides the stats: the feed line, the EV_PURSUIT
event and the `g_puOutcome` mailbox carry the final suspect's
ending. **Write sites changed, exhaustively:** two increments
deleted in `PursuitClosePursuit`; one outcome block added in
`PursuitFileSuspectEnding`. `data.pursuits` (counted at start)
and `data.pits` are untouched; the LXP12 pack/unpack format is
byte-stable. Observable consequence: a 2-arrests + 1-escape
pursuit now stores won 2 / lost 1 (was: one verdict from whoever
ended last); a multi-suspect give-up counts one loss per suspect
given up on (was: one loss total).

## DECISION 5 — tactics go PC auto (three states, player geometry)

The PC model, derived from the readable source
(`LSPDFR+/EnhancedPursuitAI.cs`, 2025 update copy), in its
P5-corrected form: `CurrentPursuitTactic` (:26) is ONE global
static with three states — Safe / SlightlyAggressive /
FulloutAggressive — auto-selected in the AutomaticAI branch
(:80-95) from the player's geometry to the first pursuit ped:

- both sides in vehicles, and the player closer to the point
  4 m **in front of** the suspect than to the point 4 m behind
  him, **and** within 40 m → **SlightlyAggressive**
- else the player more than **130 m** from the suspect →
  **FulloutAggressive**
- otherwise → **Safe**
- either side on foot → **FulloutAggressive**

Application is per cop (:138-183): `SET_DRIVER_ABILITY` 1.0
under every tactic; aggressiveness **0.1 / 0.5 / 1.0**; ideal
chase distance stacked under Safe, **0** under Slightly;
Fullout instead clears the cop's tasks and issues a
ground-vehicle chase task.

**Implementation in this tree:**

- `PursuitTacticSelect(bothInVehicles, playerAhead, dist)` —
  the selection factored pure, PC's branch order verbatim;
  `PursuitTacticAggressiveness(tactic)` — the 0.1/0.5/1.0
  table. Both are pinned by the boot battery (below).
- `BackupTacticTick(playerPed)` runs once per 250 ms beat in
  `BackupTick`, ahead of the unit loop, whenever the Backup
  pursuit seam is live. It reads the player's geometry against
  the seam's suspect (this tree's one pursuit pair — U-P2-6's
  seam; PC orders all pursuit peds by distance and reads the
  nearest — the seam's D3 primary is the tree's equivalent
  read). The front/back points ride the suspect vehicle's
  frame; PC reads them off the suspect ped, whose frame while
  seated is his car's. Distances are 3D, as PC's are. A beat
  that cannot read its inputs (native probe pending, pair
  dissolving) leaves the standing tactic untouched. The result
  lives in the single global `g_bkTactic`; a change posts one
  quiet stations line — `pursuit tactic safe|slightly|fullout`
  — so stations.txt can grade the selection. The seam's
  deactivation (`BackupSetPursuit(false, …)`) rests the tactic
  at Safe, as PC's static starts.
- `BackupTacticApply(u, tactic)` keeps #10's per-unit latch:
  the driver's pre-profile aggressiveness is saved on first
  latch, ability 1.0 is written once with the latch, and the
  aggressiveness follows the live tactic (rewritten only when
  the tactic changes under the unit). `BackupTacticRestore`
  (pursuit ending under the unit) writes the saved value back,
  as before. If any of the three driver natives fails to
  probe, nothing is written — the shipped no-unrestorable-
  override rule stands.
- The follow distance in `BackupSuperviseUnit`'s pursuit
  branch: Safe → the #4 stack `12 + 15 × chaseRank`
  (verified-equal shape, unchanged); Slightly/Fullout → 0.
  Engage radius, hunt/follow speeds unchanged.
- **Surfaces with no equivalent, stated plainly:** PC's chase
  behaviour flags (32 stay-back / 8 boxing) and Fullout's
  chase task bind to `TASK_VEHICLE_CHASE`, which no unit in
  this tree ever runs — the game's `SET_TASK_VEHICLE_CHASE_*`
  commands find that task by type and bail without it (build
  2699 `commands_task.cpp:4524`, `:4544`; proven in the #10
  pass). They are not written. Fullout's distinction on the
  surfaces that DO bind is aggressiveness 1.0 at follow
  distance 0 — the hardest driving this tree's follow surface
  can express.

**The Hardcore toggle after Decision 5:** its chase-profile job
is gone — no supervision code reads it. Its other effects all
stay: the auto-join unit type in `BackupPursuitJoinTick` (ON =
alternating Local SWAT / NOOSE SWAT joins, OFF = Local Patrol)
and the Pursuit page's manual request row (ON requests SWAT).
The menu row — Backup page, "Hardcore joins", value
"On (SWAT only)" / "Off", with the toggle's feed lines naming
joins only — told the truth about the join job before this
build and tells it still; nothing about the row needed to
change, and no row was removed. No silent press is introduced:
the row flips the join typing exactly as its label says.

One build note: an in-class `= -1` initializer on the new
`BackupUnit::tacticApplied` field tripped the post-build
ctor/dtor gate (DT_INIT_ARRAY — this class had no initializers,
and `g_bk` must stay constant-initialized). The field is bare;
it is read only while the unit's profile is latched, and the
latch branch writes it before any read.

## Self-test (pins added inside existing battery bodies — no new call sites)

- `PursuitLatchSelfTest`: `PursuitEvadingChargeName` pinned by
  charge index — stop origin → the "Fleeing Traffic Stop"
  index, callout origin and origin 0 → the "Evading Arrest"
  index.
- `PursuitPhaseSelfTest`: `PursuitStatsOutcomeFor` for every
  ending (Arrested→won, Lost→lost, GivenUp→lost, Wrecked→none,
  0→none); `PursuitTacticSelect`'s truth table incl. the exact
  boundaries (39.5 Slightly / 40.0 Safe; 130.0 Safe / 130.5
  Fullout; on-foot always Fullout; ahead at 131 m still
  Fullout — PC checks Slightly's <40 m first); the
  aggressiveness table 0.1/0.5/1.0.
- Census **116, delta 0** (Check 9 / Check1 10 / Check2 97) —
  pins live inside the two existing batteries, the G-D2/G-D4
  pattern. Boot headline stays passed=8.

## Gates

- Base reproduced byte-for-byte before editing (above).
- Fingerprint **5/5** · signature **PASS** · post-checks **PASS**.
- Clean == incremental **byte-identical** (incremental recompiled
  exactly one unit: `backup_pursuit.cpp`; a later comment-only
  touch re-verified byte-identical).
- Host suite **162 passed / 0 failed** — plainly: the suite
  covers the pure DLS decision functions only, not the pursuit
  path; this build's proof is the boot battery pins above plus
  the hardware rows below.
- ZIP manifest vs the `b0ff2f51` ZIP: identical 76-entry list;
  contents differ in exactly **one file —
  `src/backup_pursuit.cpp`**; all 76 entries verified
  byte-identical to the built tree. Source ZIP SHA-256:
  `fa64944b2938847be298639bc7caf52211e31ce1a51168c1ef4611111ff15a87`.

## Hardware rows (verdicts owed)

(a) **Per-suspect charge** — run a multi-suspect pursuit where a
joiner was never the stopped driver (e.g. a second stop fleeing
into a live stop-born pursuit, or callout joiners): each arrested
suspect's evading charge follows his own latch — the stopped
driver files "Fleeing Traffic Stop"; arrest feed/docket names
are the grade.
(b) **Per-suspect stats** — a pursuit ending 2 arrests + 1
escape: the durable stats (computer / lifetime counters) show
won +2 and lost +1 from that one pursuit, not a single verdict.
(c) **Auto tactics** — start a pursuit and change the geometry:
fall >130 m behind and stations.txt logs
`pursuit tactic fullout` (joined units close hard,
aggressiveness 1.0); draw up ahead of the suspect inside 40 m
and it logs `pursuit tactic slightly` (units close to contact,
0.5); sit in the ordinary chase band and it logs
`pursuit tactic safe` (units hold the 12/27/42 m stacked
follow, 0.1). Backup units should visibly shift behaviour with
each line — no menu touch involved. Also confirm the Hardcore
joins toggle still only changes WHAT joins (SWAT vs Patrol),
never how it drives.
