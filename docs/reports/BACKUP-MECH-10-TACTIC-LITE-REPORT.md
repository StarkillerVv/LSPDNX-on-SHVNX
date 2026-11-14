# BACKUP MECHANICS #10 — Tactic-lite for joined units (Hardcore toggle)

Candidate: **8fed1bf8** — SHA-256
`8fed1bf8aa4406ddbb47e51a2dceb32f31e5fdfdfbcc462f82f686f49efdd358` ·
1,110,016 B · ModuleId `6e5ef3022dae01f6f661bcaa06f7f00a62a84566`

⚠ **Size collision:** 1,110,016 B is now **five-way** among delivered
NROs (`1a8e5708` #6, `6d409d4a` #7, `564b66dd` #8, `5b975ee4` #9 — the
base — and this candidate). The hash is the only identity. Verify the
SHA-256 before copying to SD.

**Base discipline:** the untouched tree clean-built first and
reproduced `5b975ee48e741d245695b3981f5bb230f74592b932fdd4274cf90bb73f47b25f`
byte-for-byte before any edit. Badge stays v0.9.4. Items #1–#9 are
exactly as built — the manifest diff against the `5b975ee4` source ZIP
is exactly one file, `src/backup_pursuit.cpp`. The living note
`BACKUP.md` gained a tactic-lite row beside the auto-join row
(documentation only — `BACKUP.md` is not in the source ZIP, same as
items #1/#2/#4/#6).

## The Hardcore toggle — before and after

The toggle already exists and is not new: the persisted field
`BackupStoreData.hardcore` (LXP11 store, word 1; `backup_pursuit.h:57`),
flipped by the Backup settings row "Hardcore joins"
(`BackupToggleSetting`, value text "On (SWAT only)" / "Off"). Menu
surface, store format and label are all **unchanged** by this item —
no new setting was created.

What it governed **before** this item — exactly one thing: the
auto-join *unit type*. In `BackupPursuitJoinTick`, each due join
requests `kBkLocalPatrol` with the toggle OFF, or alternating
`kBkLocalSWAT` / `kBkNooseSWAT` with it ON. It had no effect on how a
joined unit drives.

What it governs **after**: the same join typing, **plus** the joined
units' chase profile (this item). OFF = stay-back convoy, ON = boxing,
both detailed below. The read is the same store read the join tick
uses (`g_backupStore->data.hardcore != 0`), taken live every
supervision beat (250 ms) inside the pursuit branch, so a mid-pursuit
flip lands on the next beat in both directions.

## The PC rule, quoted in its exact form

Proposal #10: *"Let the existing Hardcore toggle select a chase
profile — stay-back convoy (ideal distance, aggressiveness ~0.1) vs
boxing (~0.5, flag-8 analogue) — from LSPDFR+ PLUS-AI:138-178."*

LSPDFR+'s `EnhancedPursuitAI.cs` (readable source on disk) applies,
per cop in the pursuit, every application pass:

- `SET_DRIVER_ABILITY(ped, 1.0f)` for **every** cop, before the
  tactic branch — PLUS-AI:138 (tactic-independent).
- **Safe** (the stay-back tactic): `SET_TASK_VEHICLE_CHASE_IDEAL_PURSUIT_DISTANCE`
  = the stacked distance (player↔suspect + 10, then +15 per cop —
  the stack item #4 already ships), behaviour flag **32** ("Stay
  back from suspect, no tactical contact. Convoy-like." — source
  comment, PLUS-AI:143), `SET_DRIVER_AGGRESSIVENESS 0.1f` —
  PLUS-AI:153-160.
- **SlightlyAggressive** (the boxing tactic): ideal distance **0**,
  behaviour flag **8** ("Medium-aggressive boxing tactic with a bit
  of PIT" — PLUS-AI:139), aggressiveness **0.5f** — PLUS-AI:162-170.
- (FulloutAggressive — aggressiveness 1.0 + a ground-vehicle chase
  task, PLUS-AI:172-178 — is **not** in the proposal's two-profile
  list and is not implemented.)

The proposal scopes the mechanic to **joined units** — the backup
units that join the player's pursuit. The player's own pursuit
machinery (the shared pursuit state, PIT authorization/counters,
roadblock, spike strip, the suspect's own flee task) is untouched by
this item, in both toggle positions.

## Per-tactic mapping (PC behaviour → tree surface → on/off effect)

| PC element | Tree surface | Hardcore OFF | Hardcore ON |
|---|---|---|---|
| Ideal pursuit distance — Safe: the +15/cop stack | `TASK_VEHICLE_FOLLOW` minimum-distance argument (shipped by #4: 12 / 27 / 42 by live rank) | Stacked distance, exactly as the previous build | — |
| Ideal pursuit distance — SlightlyAggressive: 0 | Same argument | — | **0**, whatever the unit's rank; the follow's engage radius still resolves to 32 m, so fold-in geometry (incl. #9 intercept merges) is unchanged |
| `SET_DRIVER_AGGRESSIVENESS` — Safe 0.1 / SlightlyAggr. 0.5 | `PED::SET_DRIVER_AGGRESSIVENESS` (dev_ng `commands_ped.sch:5214`, hash `0x99bb016876efec17`; game impl `commands_ped.cpp:7869` — a ped-intelligence override the driving tasks consult) | **Never written.** Today's drivers keep their own values; OFF behaviour is the previous build's, call for call | Latched per unit at **0.5**: the driver's pre-profile effective aggressiveness is first read via `GET_DRIVER_AGGRESSIVENESS` and saved on the unit, then 0.5 is written once |
| `SET_DRIVER_ABILITY` 1.0 (every cop, every tactic) | `PED::SET_DRIVER_ABILITY` (dev_ng `commands_ped.sch:5208`, hash `0x7f3313f2f80dd857`; impl `commands_ped.cpp:7860`) | Never written | Written **1.0** once, with the profile latch. Deliberately **not** restored when the profile comes off: on PC it is the tactic-independent preamble, not part of the delta that toggles |
| Behaviour flag 32 (stay-back) / 8 (boxing) via `SET_TASK_VEHICLE_CHASE_BEHAVIOR_FLAG` | **No surface in this tree — not implemented** (evidence below) | — | — |
| Safe's aggressiveness 0.1 as a written value | Not written: writing it would put a driver write on the OFF path, and OFF is frozen at the previous build's behaviour (see above). The convoy profile's *distance* half is the shipped #4 stack | — | — |

**Why the behaviour flags are left out (source-proven, not a
preference):** both `SET_TASK_VEHICLE_CHASE_BEHAVIOR_FLAG` and
`SET_TASK_VEHICLE_CHASE_IDEAL_PURSUIT_DISTANCE` look up the ped's
active task by type and bail if there is none — *"Ensure the vehicle
chase task is valid… `FindTaskActiveByType(TASK_VEHICLE_CHASE)`"*
(build 2699 `commands_task.cpp:4524` and `:4544`). No unit in this
tree ever runs `TASK_VEHICLE_CHASE` (grep over `src/` = 0 call
sites): joined units hunt with `TASK_VEHICLE_DRIVE_TO_COORD` and
contain with `TASK_VEHICLE_FOLLOW`. Writing the flag pair would be
two provable no-ops per unit. The flag's *effect* is approximated by
the surfaces that do bind — flag 32's "stay back, no tactical
contact" is the stacked follow distance itself; flag 8's "boxing
with a bit of PIT" is distance 0 (the follow closes to contact)
plus aggressiveness 0.5. Building a real chase-task engine to host
the literal flags was out of scope for a *lite* item and was not
done.

## The change (one file, `src/backup_pursuit.cpp`)

1. **Probes.** Three hashes added to `BackupNatives` /
   `ProbeBackupNatives`, all verified three ways (dev_ng signature,
   SDK `natives.h` wrapper, game-source `SCR_REGISTER_SECURE`):
   `SET_DRIVER_ABILITY` `0x7f3313f2f80dd857`,
   `SET_DRIVER_AGGRESSIVENESS` `0x99bb016876efec17`,
   `GET_DRIVER_AGGRESSIVENESS` `0xcde4e3726f4bd11d`.
2. **Unit fields.** `BackupUnit` gains `tacticBox` (profile latched)
   and `tacticAggr` (the saved pre-profile aggressiveness), cleared
   with the slot by the same struct resets that clear `intercept`.
3. **Helpers.** `BackupTacticApply` / `BackupTacticRestore` beside
   the supervision section. Apply: no-op if already latched; if any
   of the three natives failed to probe, **nothing is written** (no
   un-restorable override is ever left behind); otherwise it reads
   the driver's current effective aggressiveness
   (`GET_DRIVER_AGGRESSIVENESS` returns the override if one is set,
   else the personality value — `commands_ped.cpp:7891`), saves it,
   writes ability 1.0 + aggressiveness 0.5, and latches. Restore:
   writes the saved aggressiveness back and unlatches.
4. **The pursuit branch** (`BackupSuperviseUnit`, `kBkEnroute`,
   pursuit-flagged + seam live): the toggle is read once per beat;
   ON → `BackupTacticApply(u)`, OFF → `BackupTacticRestore(u)` (a
   no-op unless latched). This runs before the hunt/follow split, so
   an intercept unit (#9) carries the profile through its hunt leg
   too. The follow distance becomes
   `hardcore ? 0 : 12 + 15 * chaseRank` — #4's line, one ternary
   wider; hunt speed 32, follow speed 30 and the engage radius are
   unchanged.
5. **Pursuit end.** The existing transition block (seam went
   inactive under the unit) gains one line next to `u.intercept =
   false`: `BackupTacticRestore(u)` — the profile ends with the
   pursuit, before the unit drives back to its park point.

**Scope held:** ground units only — the air slot is supervised
airborne and never enters this branch (PC's cop set is likewise
ground-vehicle only, PLUS-AI:106-122). On-scene (parked) pursuit
units do not drive and take no profile. One bounded residue, stated
plainly: a unit dismissed or freed *mid-pursuit* while latched keeps
aggressiveness 0.5 for its drive-off — its driver is a fresh ped per
unit, released with the unit and never reused, so the override dies
with that ped; the normal pursuit-end path and the toggle-off path
both restore.

## Gates

- Base clean-built first, reproduced `5b975ee4…` byte-for-byte.
- Fingerprint **5/5** · signature **PASS** · post-checks **PASS**.
- Clean == incremental **byte-identical** (incremental recompiled
  exactly one unit: `backup_pursuit.cpp`).
- Host suite **160 passed / 0 failed** (unchanged — it covers the
  pure DLS decision functions, not the live backup pursuit path;
  proof for this item is the hardware rows below).
- Census **115, unchanged** (Check 9 / Check1 10 / Check2 96, delta
  0 — no self-test call sites added, removed or moved; the toggle's
  store roundtrip test is untouched).
- ZIP manifest vs the `5b975ee4` ZIP: identical 76-entry list;
  contents differ in exactly **one file — `src/backup_pursuit.cpp`**;
  all 76 entries verified byte-identical to the built tree.

## Hardware proof rows (verdicts owed)

1. **Hardcore OFF** — join a pursuit (auto-join or the Pursuit page):
   the joined unit hunts and settles into the stacked follow
   (12 / 27 / 42 m by rank) exactly as on the previous build; no
   behaviour difference anywhere.
2. **Hardcore ON** — the same pursuit: each joined unit closes all
   the way to the suspect's bumper instead of holding its stacked
   distance (follow ideal distance 0 — expect contact nudges /
   PIT-like pressure, the flag-8 flavour), and drives visibly
   harder through traffic on the hunt leg (aggressiveness 0.5).
3. **Mid-pursuit toggle** — with a joined unit holding its stacked
   distance, flip Hardcore ON in the Backup settings: on the next
   beat the unit closes to contact distance, pursuit state
   undisturbed (no re-spawn, no seam reset). Flip it back OFF: the
   unit drops back to its stacked follow distance on the next beat.
4. **Pursuit end** — end a pursuit while a unit is boxed in under
   Hardcore: the unit reverts to a normal unit and drives to its
   park point at the normal profile (no lingering close-contact
   driving).
