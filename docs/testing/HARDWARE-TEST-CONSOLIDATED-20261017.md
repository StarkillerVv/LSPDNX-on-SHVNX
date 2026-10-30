# LSPDNX consolidated hardware test — 2026-10-17 build

One session + one reboot covers everything built since the Phase 1
hardware pass. This supersedes the per-feature retest lists in
PHASE1-*.md and the stale steps in HARDWARE-TEST.md (see the warning
in §2 — that file's reboot expectations predate the boot-duty fix).

## Build under test — verified on disk 2026-10-17 ~13:58 UTC

- `build/lspdnx.nro` — 73,728 B
- SHA256 `5a173638e9367a4d7d20f75160c625e10a00affd5edea4b2fbd47fdb6ab027c5`
- ModuleId `0b0923f2d3b8fc3acd6c991b28b27a881bb72b2b` (non-zero)
- Includes, in one file: Phase 1 duty core, phone fix, menu capture
  v2 (full control disable while open), boot-duty fix, ON_ENTER_MP +
  MRPD heist IPL, Sandy/Paleto station pass, DoorLock + default-
  unlocked policy, station blips, MRPD wanted-free zone, and the
  DoorLock same-floor gate (PHASE1-DOORFLOOR.md).
- If the file on the SD doesn't hash to the above, it's not this build.

Install: close GTA, replace `lspdnx.nro` in
`switch/gtav-scripthook/plugins/`, launch Story Mode with the
mount-fixed host as usual.

## 1. Boot (do first, once)

- Expect ONE ~10 s MP transition (freeze, loading circle, "entering
  online" notice) shortly after loading in — ON_ENTER_MP firing once.
  A second transition later in the session = FAIL.
- Expect the boot self-test result. Afterwards, two files matter —
  send both back with the report:
  `switch/gtav-scripthook/settings/lspdnx-selftest.txt` (this also
  closes the still-open Phase 0 formal close-out) and
  `switch/gtav-scripthook/settings/stations.txt`.

## 2. Menu capture + boot-duty (⚠ corrected expectations)

- LB + D-pad Up opens the menu, no phone. While it is open, hammer
  D-pad in all directions plus A and B: phone must never appear,
  nothing in the game may react. Close it: plain D-pad Up must give
  the phone back.
- ⚠ Reboot rule CHANGED since HARDWARE-TEST.md steps 6–7: go on duty
  at a station, quit the game mid-shift, relaunch. Expected NOW:
  duty lands OFF, civilian restored exactly, menu offers "Go On
  Duty". The old file says "still on duty" — that is the stale
  expectation, do not grade against it.

## 3. Map blips

Open the map before visiting anywhere: all 11 stations present,
police sprite (60), blue, named, visible from across the map, no
duplicates after travelling.

## 4. MRPD / Downtown (one visit, four checks)

a) **Whole-building access** — the gate StarkillerVv set before
   Phase 2 / ELS: walk locker room, cells corridor, offices/briefing,
   garage + rear doors, rooftop access. Note any door that still
   refuses — model + position is enough to add it to the unlock list
   (bob74 has no MRPD door data; checked, PHASE1-STATIONS.md).
b) **DoorLock** — lobby door and a cell gate: aim → prompt reads
   "Right D-pad: Lock door" on first aim (default-unlocked applies);
   toggle locks (door won't open), toggle again unlocks; a locked
   cell stays locked after walking away and returning. Negatives:
   no prompt with the menu open, in a vehicle, or aiming at a
   wall/ped/car.
c) **Same-floor gate (newest change)** — from the lobby floor, aim
   down at a cell door on the floor below: NO prompt, Right D-pad
   does nothing. Same from proximity alone (stand above/below a
   catalog door without aiming). Go to the cells floor: the same
   door prompts and toggles normally. Lock a cell downstairs, go
   upstairs: it must stay locked (enforcement is not floor-gated).
d) **Wanted-free zone** — off duty, bring 2–3 stars in: they clear
   on entry and the HUD stays empty. Fire a weapon inside (lobby,
   upstairs, garage): no wanted, police don't engage. Walk out past
   ~65 m and commit a crime: 100% vanilla again. Then: go on duty
   inside, walk out — on-duty suppression intact outside; go OFF
   duty while standing inside — within ~1 s the zone re-owns the
   state (fire a weapon: still no wanted).

## 5. Sandy Shores Sheriff (~300 m approach triggers it)

Interior loads and is walkable (cap removed, interior pinned/active).
The office door is DoorLock's job now — no hardcoded unlock: aim →
default-unlocked prompt → lock/unlock works and is remembered.
stations.txt should record which IPL name form activated
(`lr_cs4_10_interior_v_sheriff_milo` / trailing-underscore / `v_sheriff`).

## 6. Paleto Bay Sheriff (same)

Same checks as §5. stations.txt records the form that took
(`hei_cs1_16_interior_v_sheriff2_milo` / underscore / `v_sheriff2`).

## Report back

One PASS/FAIL line per numbered section (4a–4d separately), plus
`lspdnx-selftest.txt` and `stations.txt`. On any FAIL: which step,
what the screen showed, and a screenshot if it's visual. That single
report closes: Phase 0 self-test on paper, Phase 1 retest loop,
whole-MRPD gate before ELS, and the DoorLock floor gate.
