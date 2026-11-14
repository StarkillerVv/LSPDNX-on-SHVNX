# Prep 7 — Kneel / Sit / Get Up custody orders — report

Base: `7e59bc7d9cc2f21e48bf5eca99c4db1d5bf365ffc145815a1e086ad603275a03`
(clean-built untouched first and reproduced byte-for-byte before any
edit). Badge stays v0.9.4. Candidate:
`5956ab2c24d88c91a827a56aaa085b4b419cd114263f79c9ed725853bfa66c4e`
(1,105,920 B). Everything below the pose proof is source-level;
the four hardware proof rows at the end are the live verdict, still
owed.

## 1. The pose proof (the hard gate — PASSED)

No dict or clip name below was invented. Each was taken from the
build 2699 game source and then verified present in the port's own
data: the port's `script.rpf` carries the compiled event scripts
with the literals inside, and the port's clip dictionaries (`.ncd`,
the converted YCD form) were membership-tested by joaat hash of
each clip name (lowercase Jenkins one-at-a-time, u32 LE), with
negative controls.

### Kneel — male

- Dict `random@arrests`, hold clip `kneeling_arrest_idle`, get-up
  clip `kneeling_arrest_get_up`.
- Game source `script/dev_ng/singleplayer/scripts/Ambient/
  WorldPoint/re_arrests.sc`: :118 `arrestAnimDict =
  "RANDOM@ARRESTS"`; :1444 the event holds its criminal with
  `TASK_PLAY_ANIM(..., "kneeling_arrest_idle", ..., -1,
  AF_LOOPING|AF_NOT_INTERRUPTABLE)`; :2264–2265 the sequence
  `idle_2_hands_up` → `kneeling_arrest_idle` at duration `-1`,
  `AF_LOOPING`, followed by `SET_PED_KEEP_TASK(pedCriminal,
  TRUE)`; the get-up `kneeling_arrest_get_up` is issued at :1729,
  :2335, :2541.
- Port data: the port's own standalone `re_arrests` script,
  extracted from `script.rpf`, contains the literals `RANDOM@ARRESTS`,
  `kneeling_arrest_idle`, `kneeling_arrest_get_up`,
  `kneeling_arrest_escape`, `idle_2_hands_up`. The port's
  `random@arrests.ncd` hash-verifies all of those clips present;
  `knees_loop_girl` / `base` are absent from it, as they should be.

### Kneel — female

- Dict `random@homelandsecurity`, hold clip `knees_loop_girl`,
  get-up clip `knees_to_stand_girl`.
- Game source `re_Homeland_Security.sc`: :2029
  `idle_to_knees_girl`, :2030 `knees_loop_girl` issued at `-1`
  with `AF_LOOPING|AF_ABORT_ON_PED_MOVEMENT|
  AF_EXIT_AFTER_INTERRUPTED` (the commented variant at
  :2045–2046 uses plain `AF_LOOPING`). The build uses plain
  `AF_LOOPING`: custody subjects must not drop the pose on a
  movement read, and the posture leg re-issues on any theft —
  the same maintain-by-supervision posture the cuffed idle
  already ships with.
- Port data: the port's standalone `re_homeland_security` script
  carries the literals;
  `random@homelandsecurity.ncd` hash-verifies
  `idle_to_knees_girl`, `knees_loop_girl`, `knees_to_stand_girl`
  present, with `kneeling_arrest_idle` absent as the control.
- Corroboration: LSPDFR 0.4.9's own `KneelOnGround` (decompiled)
  loops exactly these two hold clips by gender —
  `random@arrests`/`kneeling_arrest_idle` (male),
  `random@homelandsecurity`/`knees_loop_girl` (female) — framed
  by `busted`/`idle_2_hands_up_2h` in and `busted`/
  `hands_up_2_idle` out. The build uses the game's direct
  pattern instead of LSPDFR's framing, because a custody
  subject is already hands-up or cuffed-idle when ordered down.
  (The `busted` family is also on-port: `busted.ncd` ∋
  `idle_2_hands_up_2h`, `hands_up_2_idle`, `idle_a`, `idle_b`.)

### Sit

- Dict `amb@world_human_picnic@male@base` /
  `amb@world_human_picnic@female@base`, clip `base` — the
  WORLD_HUMAN_PICNIC scenario's cross-legged ground-sit loop.
  Get-up: dict `amb@world_human_picnic@male@exit` /
  `@female@exit`, clip `exit`.
- Port data, all hash-verified: male@base ∋ `base`; male@enter ∋
  `enter`; male@exit ∋ `exit`; male@idle_a ∋ `idle_a`/`idle_b`/
  `idle_c`; female@base ∋ `base`.
- Rejected candidate: `rcmlastone1`/`sas_idle_sit`
  (TheLastOne.sc:368, :3278) — a wounded character-specific
  slump used with `AF_ENDS_IN_DEAD_POSE`; not a compliant sit.

### Why the cuffed kneel HOLDS

1. Same mechanism class as LSPDNX's hardware-proven cuffed
   presentation: a looping `TASK_PLAY_ANIM` (the cuffed idle in
   custody.cpp) on a ped carrying the `SET_ENABLE_HANDCUFFS`
   flag. The flag's documented readers — cuffed get-up poses
   (TaskGetUp), vault abort (TaskVault), seat-entry refusal
   (ModelSeatInfo) — do not arbitrate scripted animations, so
   nothing in the flag fights a scripted looping pose.
2. The game's own arrest event holds this exact kneel
   indefinitely under script control with keep-task set;
   custody claims already set `SET_PED_KEEP_TASK` +
   `SET_BLOCKING_OF_NON_TEMPORARY_EVENTS` on every entry.
3. LSPDFR ships a cuffed kneel on the same two clips on the
   same game.
4. The build does not merely trust this: the posture leg
   first-use-verifies the hold with `IS_ENTITY_PLAYING_ANIM`
   and falls back honestly (logged `posture-miss`, posted
   "Posture unavailable", standing presentation restored) if
   the pose never plays — the tree's cuffed-nopose pattern.

### Issuance shapes (all tree-proven, all cited)

- `TASK_PLAY_ANIM` — dev_ng `commands_task.sch:1577`, hash
  `0x49d97b076e3590ac`; `ANIMATION_FLAGS` at :822
  (`AF_LOOPING = 1`). The hold is issued in exactly the tree's
  cuffed-idle shape: `TASK_PLAY_ANIM(ped, dict, clip, 8.0f,
  -8.0f, -1, 1 /* AF_LOOPING */, 0.0f, false, 0, false)`; the
  get-up clips with flags `0`. `IS_ENTITY_PLAYING_ANIM`'s 4th
  argument is `3` (`ANIM_DEFAULT`), the tree idiom. Dict
  streaming is the tree's pattern (`REQUEST_ANIM_DICT` /
  `HAS_ANIM_DICT_LOADED` via the existing `g_cun` probes). No
  new natives were probed or used.

## 2. The build

Files changed (only these): `src/custody.h`, `src/custody.cpp`,
`src/selftest.cpp`.

- **Entry fields** (`CustodyEntry`): `posture` (kPostureStanding
  0 / kPostureKneel 1 / kPostureSit 2), `postureStage` (0
  issuing, 1 verified holding, 2 rising — get-up clip issued,
  3 rising — get-up dict streaming), `postureAt` (current
  stage deadline). Zeroed in `CustodyClaim` and
  `CustodyClearEntry`; whole-entry copies carry them.
- **Gate** (pure, self-tested): `CustodyPostureGate` — no entry
  → "Not in custody - detain or arrest first"; Seated/Entering
  → "Remove ped from vehicle"; Transport → "Transport already
  pending"; Tackled/Releasing/Exiting/Held/Follow → "Ped
  unavailable"; Detained/Arrested pass. Then the shared verb
  context ("Get closer to the ped").
- **Rows** (Custody page, appended — nothing renumbered; Cuff /
  Uncuff stays page 14 row 3, Place / Take Out row 6): row 9
  **Kneel Down** (value "Kneeling"/"Kneel"), row 10 **Sit Down**
  ("Sitting"/"Sit"), row 11 **Get Up** ("Stand"/"-"). The
  conditional Cancel Transport row moves 9 → 12 on both the
  render and activate sides. The Subject row gains the posture
  suffix ("- Kneeling" / "- Sitting" / "- Getting up"). Three
  separate rows were built (the prep's first-named option).
- **The posture leg** owns a postured standing entry's
  presentation: in `CustodySupervise`, the Detained and
  Arrested cases route to it first and break — otherwise the
  S1 watchdog would re-issue hands-up over the pose and the
  arrest leg its cuffed idle, fighting forever. The leg
  maintains the cuffed package as prop + flag
  (`CustodyPresent(e, false)` — the pose slot belongs to the
  posture), streams the dict in under a 3 s deadline, issues
  the hold, verifies it playing within 1.5 s, re-issues on
  task theft for as long as the posture stands, and on a miss
  logs `posture-miss`, posts "Posture unavailable" and returns
  him to standing. Kneel ↔ Sit switch directly (the new
  issuance replaces the old pose); re-ordering the current
  posture answers "Ped is already kneeling/sitting".
- **Get Up** plays the posture's own get-up clip (flags 0) and
  settles through `CustodyToStanding` — the standing base is
  re-presented exactly, the cuffed package per the entry's
  cuff decision. If the get-up dict never streams (3 s) or the
  clip probe is missing, he settles plainly through the same
  `CustodyToStanding`. Get Up on a standing ped: "Ped is not
  kneeling or sitting". Any order mid-rise: "Ped unavailable".
- **Clear-first (the supersede rule)**: Grab, Follow, Place
  and Release each call `CustodyPostureClear` after their own
  gates pass, before their task issuance — the field zeroes
  and his tasks are wiped; a wipe is not an issuance, and the
  pose was issued frames earlier, so the one-issuance-per-
  frame rule never stacks. Two further commit seams clear the
  same way, flagged here plainly: the transport commit and
  the cells-booking start. That is clear-only — no posture
  behaviour was added to the transport or booking flows (the
  prep's out-of-scope stands); without it, a postured arrested
  entry could commit with the field still set and resurrect
  the pose if the job later restored him to standing.
- **`CustodyToStanding` zeroes the posture fields** — every
  return to the standing base lands posture-cleared.
- **Prep 5 (Take Out) interplay, as ordered**: a seated entry
  has no posture (the gate names the vehicle refusal, and
  Place cleared posture before he entered), and the Take Out
  settle (`kCustExiting` → `CustodyToStanding`) therefore
  lands posture-cleared by construction.
- **Arrest while postured**: `CustodyApplyArrest` skips its
  3 s hands-up beat when the entry is postured (the pose is
  his hold; a beat would flash hands-up over it for a beat
  before the leg re-issued). Everything else in the arrest
  tail is unchanged.
- **Flagged reading — cuffing a postured ped**: the Cuff verb
  on a kneeling/sitting entry lands the cuff decision at
  once; the package's prop + flag are maintained by the
  posture leg, but the cuffing pair animation does not play
  while postured (it is a standing choreography and the
  arrest leg stands down). On Get Up, `CustodyToStanding`
  presents the full standing package. The cuff itself is
  never refused or deferred.
- **Self-test**: `CustodyPostureSelfTest()` — the gate matrix
  over every custody state, the anim table's shape (both
  postures × both genders resolve, gendered rows differ, hold
  ≠ get-up clip, kneel dict ≠ sit dict, standing resolves to
  nothing), and a zeroed entry standing; registered in
  selftest.cpp beside the other custody batteries.

## 3. Gates

- Base reproduced: clean build of the untouched tree =
  `7e59bc7d…` byte-for-byte before editing.
- Fingerprint audit 5/5; signature audit PASS.
- Clean build == incremental build byte-identical:
  `5956ab2c24d88c91a827a56aaa085b4b419cd114263f79c9ed725853bfa66c4e`.
- Post-checks PASS.
- Host suite: 160 passed / 0 failed — unchanged, reported
  plainly: the suite covers the pure DLS decision functions;
  custody is not in it. The posture gate/table are covered by
  the new boot self-test instead; the live pose paths are
  hardware-proof only (rows below).
- Census: 114 → 115 (Check 9, Check1 10, Check2 95 → 96). The
  delta is exactly the one new `Check2(CustodyPostureSelfTest())`
  registration.

## 4. Deliverables

- NRO: `~/workspace/lspdnx-5956ab2c.nro` — SHA-256
  `5956ab2c24d88c91a827a56aaa085b4b419cd114263f79c9ed725853bfa66c4e`,
  1,105,920 B.
- Source ZIP: `~/workspace/lspdnx-src-5956ab2c.zip` — 76
  entries, byte-identical to the built tree (verified per
  file). Manifest diff vs the `7e59bc7d` ZIP: no files added,
  no files removed; changed: `src/custody.cpp`, `src/custody.h`,
  `src/selftest.cpp`. Nothing else.
- Size warning: 1,105,920 B is a new size (the base was
  1,101,824 B) and no other hash-named NRO in `~/workspace`
  shares it — but size is never identity; verify the SHA-256
  above before copying to SD.

## 5. Proof rows (hardware)

1. Arrested + cuffed ped → Kneel Down → he kneels and stays cuffed;
   Get Up → standing, still cuffed, custody entry intact.
2. Kneeling ped → Grab/Escort → posture clears, escort walks
   normally (no stuck pose, no slide).
3. Detained, uncuffed ped → Sit Down → Get Up → clean round trip.
4. Kneel a ped, then Place in Vehicle → posture clears, he seats
   normally.

Scope exclusions held: no gunpoint-stop kneel (ped-stop S2), no
posture behaviour inside the transport/booking flows (clear-only
at their commit seams, §2 above).
