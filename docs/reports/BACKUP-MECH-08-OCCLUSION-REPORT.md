# Backup Mechanics #8 — Spawn Occlusion Guard

Base: `6d409d4a5f15828e4877cc21121ed9ad48a81a6ac2f3a12e06123a33f3008b49`
(clean-built from the untouched tree and reproduced byte-for-byte
before any edit). Badge stays v0.9.4. Items #1–#7 are exactly as
built — the packaged diff against the base is one file,
`src/backup_pursuit.cpp`.

Candidate: `564b66dd170d92add11ae6536651dc654027a38ebb0434c8ba7e122592d97a95`
· 1,110,016 B · ModuleId `badbb054e612eeaf538cf636a70466316b1c63a2`

⚠ **Size collision:** 1,110,016 B is now **three-way** among
delivered NROs — `1a8e5708` (item #6), `6d409d4a` (item #7, the
base) and this candidate share the size. The hash is the only
identity; verify the SHA-256 before copying to SD.

---

## Step 1 — the feasibility gate (run BEFORE any code): PASS

Question: does the port have a workable line-of-sight / view
check for "would the player see this spawn point", callable at
spawn-pick time?

### Candidates examined

**1. `WOULD_ENTITY_BE_OCCLUDED` — the pick. Workable,
synchronous, purpose-built.**

- dev_ng: `commands_entity.sch:503` —
  `NATIVE FUNC BOOL WOULD_ENTITY_BE_OCCLUDED(MODEL_NAMES ModelHashKey, VECTOR Coords, BOOL bAssertIfModelIsntLoaded = TRUE) = "0x91194f9ab8ba4e66"`.
- SDK: `ENTITY::WOULD_ENTITY_BE_OCCLUDED(Hash, Vector3, bool)`
  in ScriptHookV-NX `include/natives.h:3308`, invoking the
  identical hash `0x91194f9ab8ba4e66` (`Hash` = `uint32_t`).
- Game binary (build 2699 source, the ground truth):
  `SCR_REGISTER_SECURE(WOULD_ENTITY_BE_OCCLUDED, 0x91194f9ab8ba4e66, CommandWouldEntityBeOccluded)`
  at `commands_entity.cpp:6411` — the native is live in the
  shipped table, not a header ghost.
- Semantics, from the implementation
  (`commands_entity.cpp:2461-2488`): it takes the model's
  bounding box, centres it at the candidate coords, and returns
  `!COcclusion::IsBoxVisible(newAabb)`. `IsBoxVisible`
  (`renderer/occlusion.h:104`) first fails the box out if its
  screen-space bound misses the primary camera transform
  (off-screen), then requires a positive Hi-Z test against the
  rendered depth buffer (hidden behind terrain/buildings =
  not visible). So the native returns TRUE exactly when a
  vehicle of that model at that point would **not** be visible
  from the current gameplay camera — off-screen or behind
  world geometry. That is precisely "the player cannot
  currently see this spawn point".
- Shipped usage: the game's own script corpus calls it
  (freemode `FM_Hideout_Controler.sc`,
  `net_private_yacht_private.sch`, `pb_prostitute_helpers.sch`,
  `re_getaway_driver.sc`, heist setup scripts, and more) — it
  is a working script-facing native on this build, not a
  debug leftover.
- Cost / shape: a single synchronous BOOL call — one AABB
  frustum + Hi-Z test against buffers the renderer already
  maintains. No handle, no per-frame polling, no state. At
  most 7 calls per spawn pick (one per bearing). It runs
  inline in `BackupFindSpawnNode`; the spawn pipeline's shape
  is unchanged and **no async pattern is needed**.
- Failure semantics (from the same implementation): an
  invalid model returns false; a valid model that is not
  loaded returns false (with `bAssertIfModelIsntLoaded` only
  raising a debug assert — this build passes `false`). False
  means "not occluded", i.e. a candidate is treated as
  visible. At the pick this cannot misfire for registry
  units: `BackupSpawnUnit` runs only after the staged-load
  gate has polled the vehicle model loaded, so the box test
  is real. And as with every backup native, availability is
  probed at runtime (`nativeIsAvailable`); if the host did
  not resolve the hash, the guard is simply off (below).

**2. Shape-test LOS probe (`START_SHAPE_TEST_LOS_PROBE` +
`GET_SHAPE_TEST_RESULT`) — workable but strictly worse.**
dev_ng `commands_shapetest.sch`: async by design — the result
must be polled on later frames (`SHAPETEST_STATUS_RESULTS_NOTREADY`),
and a request not polled every frame is destroyed. A camera→
point probe over ≤7 candidates would need a multi-frame state
machine inside (or beside) the synchronous pick, for a test
the occlusion native already answers in one call. Rejected
in favour of candidate 1; kept on record as the fallback if
candidate 1 ever failed on hardware.

**3. `HAS_ENTITY_CLEAR_LOS_TO_ENTITY` — not usable at pick
time.** dev_ng `commands_entity.sch:122`, SDK wrapper present.
It tests entity→entity; the spawn vehicle does not exist yet
when the node is picked. (Creating the vehicle first and
deleting it on a failed test would itself be the pop-in.)

**4. `IS_ENTITY_OCCLUDED` / `IS_ENTITY_ON_SCREEN` — not
usable at pick time.** Both take an existing entity
(`commands_entity.sch:497` / `:447`). Same objection as 3.

### Gate verdict

**PASS.** `WOULD_ENTITY_BE_OCCLUDED` is verified the way this
project verifies natives — dev_ng signature, SDK wrapper at
the identical hash, `SCR_REGISTER_SECURE` in the build-2699
command table, the implementation read in the game source,
and shipped-script usage — and it is synchronous at pick
time. Note on the PC side: LSPDFR's occluded-node predicate
(LSPDFR-BM:4614) exists and filters its path search, but its
probe internals are UNVERIFIABLE (obfuscated wrapper,
`mechanics-pc.md` Axis 1). What is matched here is the
*mechanic* — a spawn node the player can currently see is
rejected — with the port's own verified test, not a claim
about PC's internals.

---

## Step 2 — the build

One file, `src/backup_pursuit.cpp`:

- **Probe** (the tree's established pattern): `BackupNatives`
  gains `bool occluded` (`backup_pursuit.cpp:147`), probed once
  in `ProbeBackupNatives` at `:172` —
  `g_bkn.occluded = has(0x91194f9ab8ba4e66ULL)`. If the probe
  fails, the guard is off and the pick is byte-for-byte the
  pre-#8 pick.
- **Guard** (`BackupFindSpawnNode`, comment block at `:672`,
  test at `:741-742`): for a registry unit (`selfSlot >= 0`,
  the same scope as #5's rotation/exclusivity), after the
  existing too-close (dist × 0.45) and #5 node-claim checks
  pass, the candidate is tested with the unit's own
  `vehModel`:
  `!ENTITY::WOULD_ENTITY_BE_OCCLUDED(occModel, node, false)`
  → the vehicle would be **visible** at this node → reject
  and try the next bearing in the (possibly #5-rotated)
  order, at the (#6-grown) distance. The first rejected node
  is remembered.
- **Fallback when every candidate is visible:** after the
  bearing loop, the first visible node in rotated order is
  accepted (with the #5 spawn-point record written as usual).
  Reasoning, stated plainly: occlusion is a preference, not
  a hard requirement — a real road node in view is a better
  spawn than the off-road raw point in view, and LSPDFR's
  queue-and-retry-forever failure model stays rejected per
  the comparison's Axis 1 ruling (the guaranteed spawn
  stands). The pre-existing raw-point fallback (rotated
  order, #5 claim test, ground-Z probe) is **unchanged** and
  is now reached only when no node candidate was valid at
  all — exactly the cases it served before #8.
- **Scope held:** the partner's on-foot spawn (`selfSlot -1`)
  is untouched, like #5 — his spawn is beside the officer by
  design. Air spawns never pass through the node pick.
  Bearing order/rotation (#5), the 5 m claim test (#5), the
  distance and its growth (#6), arrival ramp (#2), speeds
  (#1), park points, drive-in, dismissal — all byte-identical
  to base. The accepted-node bookkeeping was folded into one
  local lambda so the normal accept and the all-visible
  accept can never diverge.
- `BACKUP.md`'s pipeline paragraph updated to match
  (documentation only, not in the source ZIP — same as
  items #1/#2/#4/#6).

## Gates

- Base reproduced byte-for-byte before editing
  (`6d409d4a…`, clean build of the untouched tree).
- Fingerprint **5/5** · signature **PASS** · post-checks
  **PASS**.
- Clean == incremental **byte-identical** (incremental
  recompiled exactly one unit: `backup_pursuit.cpp`).
- Host suite **160 passed / 0 failed** (unchanged — it covers
  the pure DLS decision functions; the occlusion guard is a
  live spawn path, its proof is the hardware rows below).
- Census **115, unchanged** (Check 9 / Check1 10 / Check2 96,
  delta 0 — no self-test call sites added, removed, or moved).
- ZIP manifest vs the `6d409d4a` ZIP: identical 76-entry list;
  contents differ in exactly **one file —
  `src/backup_pursuit.cpp`**; all 76 entries of the new ZIP
  verified byte-identical to the built tree.

## Deliverables

- NRO: `lspdnx-564b66dd.nro` — SHA-256
  `564b66dd170d92add11ae6536651dc654027a38ebb0434c8ba7e122592d97a95`,
  1,110,016 B, ModuleId `badbb054e612eeaf538cf636a70466316b1c63a2`.
- Source ZIP: `lspdnx-src-564b66dd.zip` — SHA-256
  `1ac60e58a05954c8f1a0853fee5f09f575df26c8e7dc3cba38493405cb986716`,
  76 files.

## Hardware proof rows (verdicts owed — source-implemented is
not hardware-proven)

1. On an open road, face the street your backup usually spawns
   on and request a unit: it does **not** pop in in view — it
   comes from the next unseen bearing (behind you / around a
   corner) or is first seen already driving in.
2. The same request facing away from that street: spawns
   normally and drives in as before.
3. Repeated requests — including several in a row and in open
   terrain where every bearing is visible — never fail to
   produce a unit because of the guard (the all-visible
   degradation and the guaranteed spawn hold).
