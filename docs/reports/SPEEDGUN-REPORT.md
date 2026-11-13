# VST-14 Speedgun — fix #4 (readout pick A)

Built 2026-11-13 on the parking-ticket candidate, per
`~/workspace/lspdnx-parity-audit/WEEKEND-FIX-PREP-4-SPEEDCHECKER.md`
(readout A — the bottom-centre radar slot — picked by
StarkillerVv in the main chat).

## Candidate

- **SHA-256:** `371f1b5643dc83a38f095aa7a27005c0bcb33263386c47b602563c9ada42f39d`
- **Size:** 1,093,632 B · **ModuleId:** `34991c2ca098c9f3f045314b2c03401bb5eeb374`
- ⚠ **Size collision:** 1,093,632 B is now three-way among
  delivered NROs in `~/workspace` — `a27d32c2` (closed
  takeover-era), `427b7e07` (the base candidate) and this
  `371f1b56`. The SHA-256 is the only identity.
- Source ZIP: `lspdnx-src-371f1b56.zip`, SHA-256
  `a7ed272bef5bdbb4c62f65baac950c065ea656b5ffcc25f8e9c1b0e552e329fc`,
  74 files, extraction-verified byte-identical to the built
  tree (changed files cmp-verified against the tree).

## Base discipline

The untouched tree clean-built first and reproduced the
parking-ticket candidate
`427b7e0705660fd25c9910f5712a88994f53e56ed480ca0002676ffa3d102568`
byte-for-byte before any edit. Manifest diff vs the `427b7e07`
source ZIP: exactly three files — `src/core.h`,
`src/tools.cpp`, `src/tools.h`. PUR-14's origin guard
(`src/backup_pursuit.cpp`), CUS-11's handover
(`src/custody.cpp`), the Mimic re-wire (`src/pullover.cpp` /
`src/pullover.h`) and VST-09 (`src/ped_menus.cpp`,
`src/records.h`, `src/callouts.h`) are untouched.

## What changed

- **Entry:** one new Tools page row, "Speedgun" (row 5, On/
  Off); ALPR moves to row 6 and `kToolsDlsBase` 6 → 7 (the
  DLS rows follow the constant — `menu.cpp`'s one use is
  symbolic). The Tools footer now reads "Radar + ALPR: police
  vehicle · Speedgun: on foot".
- **Mutual exclusion (prep delta 2):** the radar and the gun
  share the sweep state and the readout slot, so only one is
  ever on — switching either row on switches the other off,
  in both directions, and the store saves on any change.
- **Persistence:** the gun's switch is LXP9 word 7, the last
  spare word, in the radius/DLS-marker shape: zero in every
  record written before the field existed decodes as Speedgun
  Off, and nothing else moves. `ToolsPack`/`ToolsUnpack` now
  carry all 8 words; `ToolsStoreSelfTest` round-trips word 7
  and pins the legacy all-zero-tail record to gun-off.
- **Gate (`ToolsGunContext`):** the inverse of the cruiser
  context — on duty, not suspended (the shared
  `ToolsSuspended()`: menu open, live stop, shell, scene,
  callout, pursuit all suspend the gun too), and ON FOOT.
  `OfficerVehicle` is 0 only when the ped is in no vehicle at
  all (its `IS_PED_IN_ANY_VEHICLE` gate — the honest fetch,
  not this port's sticky `GET_VEHICLE_PED_IS_IN`), so
  entering any vehicle suspends the gun and stepping out
  resumes it at the next 250 ms poll.
- **Sweep (`ToolsSpeedgunSweep`):** a cone variant of
  `ToolsRadarSweep` on the same poll. Aim forward from the
  gameplay camera's yaw — the pullover placement's
  ground-frame read (`pullover.cpp`'s StopPlace tick:
  `GET_GAMEPLAY_CAM_ROT(2)`, fx = −sin, fy = cos, via
  DoorLock's `DoorSin`/`DoorCos`); both cam natives probed in
  `ToolsProbeNatives` under the Traffic Manager's / DoorLock's
  hashes (0xcb284f809b594322, 0x9c0ed16b4f524508), and the
  sweep degrades to no-target if either probe is down. Target
  = the NEAREST driven vehicle inside the cone (PC's gun
  shape: it clocks the car the officer points at), range a
  fixed 100 m — PC's figure for the instrument, NOT the
  shared Radius setting (that value stays the cruiser's sweep
  range + ALPR envelope). The 100 m rejection runs ahead of
  the 128 walked budget (the radar's G-08 order); the
  emergency-vehicle exclusion is the radar's own model-class
  test; parked (driverless) cars never clock.
- **Cone test (`ToolsGunInCone`, pure):** 30° half-angle and
  the 100 m range in squares — cos²(30°) = 3/4 exactly, no
  root, no trig — with the zone test's 2 m deadband class
  (a car at the officer's feet is clocked). Covered by the
  boot self-test: `ToolsRadarSelfTest` gained seven cone
  cases (dead ahead mid-range and at the 100 m edge read;
  101 m, behind, and 45° do not; a 2:1 offset at 26.6° reads;
  the deadband reads at any aim).
- **Readout (pick A):** `ToolsDrawRadarReadout` unchanged —
  the same bottom-centre line, red over the shared threshold.
  Its draw gate opens for the gun only while the gun context
  itself stands (`gunLive`, the poll's verdict), so a seated
  officer sees no frozen gun reading in his car. The ALPR
  cards keep their own cruiser-context term and never follow
  the officer on foot.
- **Capture:** the overspeed outcome is factored verbatim out
  of the radar sweep into `ToolsFireCapture` (beep + capture
  card + the vehicle's own 60 s capture-table blip +
  pullover preference + `CalloutNoteOverspeed`) and both
  sweeps call it. For the gun the candidate is its TARGET
  over the shared Threshold (prep delta 4 — the radar's
  separate fastest-speeder walk is a zone instrument's shape;
  the gun clocks one car at a time), skipped while that car
  already stands captured inside its window.
- **Not in this build (scope guard):** VST-15 (average-speed)
  and VST-16 (fixed-point) — no part of either. PC's 15%
  random flag roll (a VST-16 behaviour) is copied nowhere;
  LSPDNX flags stay the one deterministic per-plate truth.
  No handheld prop, gun model or animation (prep delta 5).

## Gates

- Fingerprint audit **5/5** · signature audit **PASS** ·
  post-checks **PASS**
- Clean build == incremental build **byte-identical**
  (`371f1b56…` both ways)
- Host suite **160 passed / 0 failed** — unchanged total, and
  stated plainly: the suite assembles the DLS units only, so
  it does not cover the gun. The cone pure is covered by the
  boot self-test (`ToolsRadarSelfTest`, body extended; its
  call sites in `selftest.cpp` are untouched).
- Census **112, unchanged** — no self-test call sites added
  or removed; the delta is exactly the extended
  `ToolsStoreSelfTest` / `ToolsRadarSelfTest` bodies.

## Proof state

Source-proven only: every native the gun calls was already
probed and used in-tree (cam pair per DoorLock / Traffic
Manager / pullover; the sweep, capture and readout are the
shipped radar code paths). Nothing here is hardware-proven
until the rows below run on his Switch.

## Hardware proof rows (prep 4, verbatim)

- On foot, gun on, car passes in cone < 100 m → readout
  tracks its speed in the chosen units.
- Over-threshold pass → capture card + blip, car pullover-
  targetable.
- Car outside the 30° cone → no target.
- Entering a police car with gun on → gun suspends, radar
  state untouched.
