# Custody (Arrest Manager depth) — implementation prep (2026-10-18)

Spec source: StarkillerVv (main chat, 2026-10-18 23:45 EDT). Reference:
Arrest Manager 2025 (Albo1125/Sparky, ~6,500 lines) in
`~/workspace/lspdfr-nx/reference/pc-mods/Arrest-Manager-2025-main/`;
full analysis at PORTING_PLAN §11. LSPDFR arrest doctrine stands:
anim-pair + our own cuffed state — `TASK_ARREST_PED` stays banned
(hardware crash, 2026-10-16); LSPDFR itself cuffs by hand the same way.

## The pipeline

Arrest is already built (stop flow). Custody is everything AFTER the cuffs:
**secured → moved → seated/transported → booked**. Verbs, in build order:

### C1 — Handle the prisoner (core)
- **Escort/Grab**: take hold of the arrested ped and walk them where you want.
  NX way (PORTING_PLAN §11f): no per-frame re-attach loop — ped follows at an
  offset while "held"; release the grab and they stand cuffed. Yellow flashing
  blip on a held ped (AM behavior).
- **Follow**: un-held arrested ped walks after you (to the car, to the cells).
- **Place in vehicle**: near a car with rear seats — ped to the door offset,
  `TASK_ENTER_VEHICLE` into rear seat 1 or 2 (warp fallback on timeout).
  Multiple prisoners = fill both rear seats.
- **Release suspect**: exits the vehicle / dismissed on foot; optional
  "leave in their own car" when theirs is at hand.
- **Route to jail**: GPS route blip to the nearest dropoff, set automatically
  when an arrested ped is seated in your vehicle.
- **Tackle**: sprint (≥5.3 m/s) + interact within 2 m of a fleeing ped → both
  ragdoll (SET_PED_CAN_RAGDOLL), arrest follows on the ground. Cheap, ships
  in C1.

### C2 — Book them (jail dropoff)
- **Dropoff points are data we already hold**: stations.xml DropOffPosition
  per station; MRPD dropoff 479.84, -1021.21, 27.59; MRPD cells interior
  (464.44, -1007.45, 25.56) h 355.84.
- **Trigger** (AM): your vehicle stopped (speed < 0.25) with an arrested
  passenger within 4 m of a dropoff → choice: **hand to an officer** (fade
  out 2.5 s, guard `s_m_m_prisguard_01` hand-over, fade in, prisoner gone,
  car repaired + washed — AM's touch) or **take them in yourself** (MRPD:
  walk the prisoner into the cells, "Place {name} in a cell and leave",
  prisoner stays frozen in the cell, you walk out).
- **Booking writes the record**: intake files the arrest into the person's
  CompuLite record (arrest count, charges prompt from the computer's charge
  picker if not already filed at the stop), and the custody list entry clears.
  Arrested state lives on the persona record, not just in RAM.

### C3 — Prisoner transport (the service-vehicle pattern)
- Request transport from the Ped menu: a transport unit (POLICET city /
  SHERIFF2 county — agency from the station/region data; `RespondsAsTransport`
  flag in agency.xml marks eligible agencies) drives in on the SAME pattern
  the tow service already proved on hardware: spawn ~85 m road node, drive
  to coord (15 m/s, stuck-recovery relocate, park at 6 m/s), officer walks
  the suspect to the van, suspect enters (timeouts + warp fallback), drives
  to the nearest jail dropoff (17 m/s), despawns when the player is >120 m.
- Multi-transport loads 2 suspects. Recruit-nearby-cop variant comes with
  the Backup phase, not here.
- Coroner is the same pattern again — parked for the callouts/aftermath
  pass, not custody scope (noted so the pattern is ported ONCE, shared).

## State & rules

- Arrested-ped list: 4 slots (foundation sizing) — each entry: ped, state
  (cuffed / held / seated-in-whose-vehicle / in-transport / booked),
  person-record link, charges-filed flag.
- COP↔suspect relationship = Respect (AM) so AI cops never attack prisoners.
- Player wanted forced 0 while custody is active (already our doctrine).
- Validation feed lines from AM, kept: "Get closer to the ped" · "Remove ped
  from vehicle" · "Ped is already arrested" · "Transport already pending".

## UI placement

Custody verbs live where the prisoner is managed: the **Ped menu** (Grab /
Escort, Follow, Place in Vehicle, Release, Request Transport) and the stop
flow's existing arrest path. Dropoff uses the locker-room pattern: marker +
prompt at the point, no new menu family. No new keybinds.

## Build order

C1 (escort/follow/seat/release/route/tackle) → C2 (dropoff + booking
records) → C3 (transport service). Natives pass before build, per standing
rule: TASK_ENTER_VEHICLE and the drive tasks are proven in our builds; the
escort follow task and door natives get their dev_ng check at build time,
with the §11f fallbacks pre-decided so a miss is a simplification, not a
redesign.
