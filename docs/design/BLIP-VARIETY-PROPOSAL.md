# BLIP VARIETY PROPOSAL — census, sprite evidence, mapping

StarkillerVv (2026-11-14): "Use a better variety of blips for callouts, backup,
pursuit.. theres so much that can be used other than blue circles and that can
be more immersive." Scope extension, same day: "Custody jail to.. rethink
blips in general." — the rethink is GENERAL: every blip family in the mod,
custody/jail included. This document is the proposal he approves before any
build is dispatched. READ-ONLY pass: no source was edited.

Method: Part A is a tree-wide census of every `ADD_BLIP_*` site in
`src/` (11 creation sites, total — the census is exhaustive, not sampled).
Part B's sprite ids are NOT copied from a PC wiki: they are computed from
the build 2699 source tree's own script header — `ENUM BLIP_SPRITE` in
`script/dev_ng/core/common/native/commands_hud.sch:377-1230` is sequential
with explicit anchors (`RADAR_TRACE_INVALID = -1`, `RADAR_TRACE_POLICE_HELI_SPIN = 15`),
and the computation is cross-validated by the one sprite already
hardware-proven in LSPDNX: it lands `RADAR_TRACE_POLICE_STATION` exactly on
**60**, the station sprite his Switch renders today (readback `spriteNow=60`
in his stations.txt). Sprite names are corroborated by the debug-name
switch in `script/dev_ng/core/common/script_blip.sch:125ff`
(`GET_BLIP_SPRITE_DEBUG_STRING`). Colours are the game's standard set,
`commands_hud.sch:1799-1865`.

Evidence tiers used below:
- **T1** — hardware-proven in LSPDNX on his Switch (only sprite 60 today).
- **T2** — used by the game's own SP scripts in this tree (e.g. sprite 60 at
  `singleplayer/include/private/respawn/respawn_location_private.sch:1498`
  and `singleplayer/include/public/blip_control_public.sch:1648`).
- **T3** — present in the 2699 `BLIP_SPRITE` enum + debug-name switch.
  Rendering also needs the texture in the port's HUD dictionary; the
  failure mode is known and visible (a sprite that doesn't stick renders
  as the default pin — the station keeper's history, duty.cpp:992ff), and
  the build note at the end covers first-boot verification per sprite.

Honest absences in the catalogue (836 entries): there is **no dog/K9
sprite**, **no prison/penitentiary sprite**, **no ambulance-specific
sprite** (the hospital cross is the medical mark), and **no plain
handcuffs sprite** — handcuffs exist only as the MP gang variants
(§B). Sprite id **1** is the default trace every entity blip starts with
(ids 0–14 are code-side and unnamed in the script enum) — "the blue
circle" of today is sprite 1 wearing a colour.

---

## PART A — CURRENT CENSUS (every blip in the tree)

| # | Owner / role | Sprite | Colour | Scale | Range | Route | Flash | Lifetime / removal owner |
|---|---|---|---|---|---|---|---|---|
| A1 | Stations ×11 incl. Bolingbroke (duty.cpp:1846 `CreateStationBlip`, keeper `StationBlipsTick`) | **60** | 3 blue | — | short-range TRUE, named, display both | no | no | Permanent. The plugin never removes them; the keeper re-asserts sprite/colour/name against game wipes. |
| A2 | Callout scene anchor (callouts.cpp:2552 `CalloutMakeBlip`) | 1 | 3 blue | — | short-range FALSE (long) | **yes** | no | Life of the scene; buried at scene end (`CalloutEndScene`); yields to the pursuit at the stage-20 latch (`CalloutBlipYieldToPursuit`, callouts.cpp:4464ff) so only the suspect's mark rides the car. |
| A3 | Pursuit suspect, per suspect incl. PUR-02 secondaries (backup_pursuit.cpp:6503 `PursuitLatchSuspect`) | 1 (default) | 1 red | — | default | no | no | Per suspect; removed at his ending (backup_pursuit.cpp:6945, 6991, via `StopRemoveBlip`). Primary and secondary are indistinguishable today. |
| A4 | Backup unit — ALL 11 types (Patrol, State, SWAT, NOOSE SWAT, K9, Bike, Air, NOOSE Air, EMS, Fire, Coroner — backup_tables.h:25) + partner (backup_pursuit.cpp:1455) | 1 (default) | 3 blue | — | default | no | no | On the unit's vehicle from spawn; removed at unit release (backup_pursuit.cpp:1056). A helicopter, a coroner van and a patrol car all wear the same blue circle. |
| A5 | Traffic-stop vehicle (pullover.cpp:707) | 1 (default) | 4 white | 0.45 | default | no | no | Life of the stop; removed at `StopEnd`. |
| A6 | Custom Pullover position marker (pullover.cpp:2300) | 1 (default) | 1 red | — | default | no | no | Coord blip at the marked parking spot; cleared via `StopCpClearMarker` / re-mark. |
| A7 | Custody prisoner — detained/arrested ped (custody.cpp:1170 `CustodyBlipOn`) | 1 (default) | 5 yellow | — | default | no | **yes** | On the ped; stands through escort, seated transport wait and booking (incl. inside the patrol car while seated); off at release/clear (`CustodyBlipOff`, custody.cpp:1177). The booking guard has NO mark. |
| A8 | Prisoner transport unit (custody.cpp:2977 `CustodyTransportBlipOn`) | 1 (default) | 3 blue | — | default | no | no | On the transport vehicle for the job's life; off in `CustodyTransportReleaseUnit`. Identical face to a backup unit (A4). |
| A9 | Custody dropoff route (custody.cpp:5138) | 1 (default) | 5 yellow | — | default | **yes** | no | Coord blip at the active dropoff of `kCustodyDrops[5]` (custody.cpp:160 — Vinewood, MRPD back street, Sandy Shores, Paleto, LSIA); stands only while a custody-with-vehicle route is wanted; a gold DRAW_MARKER pillar joins it within 60 m (custody.cpp:5162). |
| A10 | ALPR flagged captures + pinned alert (tools.cpp:630 `ToolsAddBlip`) | 1 (default) | 1 red | 0.6 | default | no | no | Per-capture ring + one alert blip; removed on eviction/clear (tools.cpp:698, 731, 750, 764). Same face as a pursuit suspect (A3). |
| A11 | DUI checkpoint — 2 homes + live operation (traffic_manager.cpp:1987 `ChkMakeBlip`) | **60** | 5 yellow | — | short-range TRUE, named "DUI Checkpoint" | no | homes: no; **live op: yes** (adopted home flashes, or a temp blip flashes at the inspection point) | Homes kept like stations; the live temp blip is removed at `ChkClose`. The station badge in yellow, for something that is not a station. |

Families with **no blip at all today** (census completeness): the stop's
service vehicles (tow / mechanic / insurance — ped_menus.cpp's service
machine never touches a blip), the booking guard, spike strips (TM props
and the pursuit deployment), the roadblock *point* (its units carry A4),
the officer's duty car, DoorLock (world DRAW_MARKER sphere only —
doorlock.cpp:1176), the vehicle selector / garage, and the megaphone
(none, correctly).

Net picture: three sprites in use tree-wide (1 and 60), four colours
(1, 3, 4, 5), and the same blue circle means: a station, a backup
helicopter, a coroner, a prisoner van, and a call. The iconography to fix
all of it already ships in the game.

---

## PART B — SPRITES THAT EXIST IN BUILD 2699 (evidence)

All ids computed from `ENUM BLIP_SPRITE` (commands_hud.sch:377-1230) as
described above; names per the debug switch (script_blip.sch:125ff).

| Id | Enum name | What the icon is | Tier |
|---|---|---|---|
| 1 | *(default trace)* | The plain dot/circle every blip starts with | in use |
| 32 | RADAR_TRACE_OBJECTIVE | The vanilla objective marker | T3 |
| 38 | RADAR_TRACE_RACEFLAG | Chequered flag | T3 |
| 39 | RADAR_TRACE_FIRE | Flame | T3 |
| 41 | RADAR_TRACE_POLICE | Police car (the wanted system's cop-car icon) | T3 |
| 42 | RADAR_TRACE_POLICE_CHASE | Police car, chase variant | T3 |
| 43 | RADAR_TRACE_POLICE_HELI | Police helicopter | T3 |
| 47 | RADAR_TRACE_SNITCH | Informant/question marker | T3 |
| 49 | RADAR_TRACE_CRIM_ARREST | Criminal — arrest | T3 |
| 52 | RADAR_TRACE_CRIM_HOLDUPS | Criminal — holdup/robbery | T3 |
| 54 | RADAR_TRACE_CRIM_PLAYER | Criminal player | T3 |
| 56 | RADAR_TRACE_COP_PATROL | Officer on foot (patrol) | T3 |
| 57 | RADAR_TRACE_COP_PLAYER | Officer (player-cop) | T3 |
| 58 | RADAR_TRACE_CRIM_WANTED | Wanted star | T3 |
| 59 | RADAR_TRACE_HEIST | Heist marker | T3 |
| 60 | RADAR_TRACE_POLICE_STATION | Police station badge | **T1+T2** |
| 61 | RADAR_TRACE_HOSPITAL | Hospital cross | T3 |
| 64 | RADAR_TRACE_HELICOPTER | Helicopter (generic) | T3 |
| 67 | RADAR_TRACE_SECURITY_VAN | Armoured security van (the Stockade icon) | T3 |
| 68 | RADAR_TRACE_TOW_TRUCK | Tow truck | T3 |
| 70 | RADAR_TRACE_ILLEGAL_PARKING | Illegally parked car | T3 |
| 128 | RADAR_TRACE_GANG_COPS | Cops shield (gang-system cop icon) | T3 |
| 137 | RADAR_TRACE_POLICE_STATION_BLUE | Station badge, blue variant | T3 |
| 139 | RADAR_TRACE_CRIM_SAVED_VEHICLE | Car silhouette (saved-vehicle icon) | T3 |
| 145 | RADAR_TRACE_OBJECTIVE_RED | Objective marker, red | T3 |
| 148 | RADAR_TRACE_MP_FRIEND | Friendly player | T3 |
| 171 | RADAR_TRACE_GANG_COPS_PARTNER | **Partner** cop icon — the catalogue literally has one | T3 |
| 188 | RADAR_TRACE_HANDCUFFS_CLOSED_BIKERS | Handcuffs, closed (Bikers artwork variant; 189 = Vagos) | T3 |
| 235 | RADAR_TRACE_SHIELD_COPS | Cop shield | T3 |
| 274 | RADAR_TRACE_DEAD | Dead marker (MP death icon) | T3 |
| 321 | RADAR_TRACE_FIRETRUCK | Fire truck | T3 |
| 402 | RADAR_TRACE_REPAIR | Wrench (repair/mechanic) | T3 |
| 422 | RADAR_TRACE_PLAYER_HELI | Helicopter, white airframe — the enum's own note: "this one is white, so it colors just fine" (BlipEnums.psc) | T3 |
| 526 | RADAR_TRACE_POLICE_STATION_DROPOFF | **Station badge, dropoff variant** — the game ships a distinct dropoff mark | T3 |
| 570 | RADAR_TRACE_TF_CHECKPOINT | Checkpoint flag | T3 |
| 672 | RADAR_TRACE_COP_CAR | Cop car (later MP icon) | T3 |

Not in the catalogue, stated plainly: **dog/K9** (K9's closest honest
mark is the handler — the officer-on-foot icon, 56), **prison /
penitentiary** (Bolingbroke must borrow the station badge or differ by
colour only), **ambulance** (hospital cross 61 is the medical mark),
**plain handcuffs** (only the gang variants 188/189 exist; the artwork is
handcuffs, the variant naming is a data-side label).

Standard colours (commands_hud.sch:1799-1865): 0 default · 1 red ·
2 green · 3 blue · 4 white · 5 yellow · 38 freemode · 40 stealth grey ·
41 wanted · 49 friendly · 50 purple · 51 orange · 53 bluelight ·
54 bluedark · 55 grey · 56 yellowdark. The mapping below stays inside
this set.

---

## PART C — PROPOSED MAPPING (restyles of existing marks)

Design rules: (1) immersion through the game's own iconography — every
mark below is one a player already reads from the vanilla map;
(2) friendly/official = badge & police-vehicle icons in the blue family,
hostile/suspect = the criminal family in red, custody = the yellow
family (today's prisoner colour, kept), services = their trade icons;
(3) no two high-frequency roles share sprite+colour where a distinct
verified sprite exists; (4) flash is reserved for "act on this now":
the live pursuit primary and the prisoner (as today) — everything else
steady; (5) routes stay exactly where they are today (callout scene,
custody dropoff).

### Stations & custody/jail geography

| Role | Sprite | Colour | Flash | Notes |
|---|---|---|---|---|
| Police stations ×10 (public) | 60 | 3 | no | **KEEP** — proven, correct iconography. |
| Bolingbroke Penitentiary | 60 | 3 → **55 grey** | no | No prison sprite exists; the grey badge reads "prison, not a public station" while staying in the family. *His call — §E2.* |
| Custody dropoff route (A9) | **526** POLICE_STATION_DROPOFF | 5 | no, route stays | The game's own dropoff badge. Stands only while a route is live, in custody yellow — it cannot be confused with the station's permanent blue public blip, which is exactly the distinction the scope extension asked for. |
| Prisoner transport unit (A8) | **67** SECURITY_VAN | 3 | no | The armoured-van icon reads "prisoner transport" at a glance and ends the confusion with backup units (A4) en route. |
| Custody prisoner (A7) | **188** HANDCUFFS_CLOSED | 5 | **yes** (as today) | Handcuffs on the person, flashing yellow as today. Caveat: 188 is the Bikers artwork variant of the closed-handcuffs icon (189 = Vagos; no plain variant exists). Fallback if the artwork reads wrong on hardware: keep today's circle. *His call — §E3.* The seated prisoner in the patrol car keeps this mark (it rides the ped) — the car itself stays unmarked, it is his own. |
| Booking guard / prisoner pair | — | — | — | No restyle: the guard has no mark today and gets none (the officer attends the handover in person; the prisoner keeps his custody mark through booking). |

### Callouts — the scene mark follows the archetype

The descriptor already carries the archetype (`CalloutDesc.arch`,
callouts.h:20; A1–A8 at core.h:786-793), so the scene blip can speak the
call's language. All rows: routed as today, long-range as today, steady.

| Archetype | Sprite | Colour | Reads as |
|---|---|---|---|
| A1 talk & resolve | 32 OBJECTIVE | 3 | A calm objective — go and deal with it |
| A2 armed threat | 58 CRIM_WANTED | 1 | A wanted, dangerous subject |
| A3 scene secure (body / evidence) | 274 DEAD | 4 | A body / secured scene |
| A4 vehicle incident | 145 OBJECTIVE_RED | *(its own red)* | A vehicle incident |
| A5 traffic duty | 570 TF_CHECKPOINT | 5 | A traffic operation |
| A6 warrant / suspicious | 49 CRIM_ARREST | 51 | A person to arrest — not yet hostile-red |
| A7 robbery in progress | 52 CRIM_HOLDUPS | 1 | A robbery |
| A8 false alarm | 32 OBJECTIVE | 4 | A plain check-it-out |

Deliberate overlap, stated: A2's wanted star (58/1, steady, at a fixed
routed anchor) vs the pursuit primary's (58/1, flashing, on a moving
car) — same referent family, and they never stand for the same thing at
the same moment: when a callout pursuit latches, the scene blip is
buried and the suspect's mark takes over. If he prefers zero reuse, the
primary takes 54 instead — §E1.

### Pursuit & stop

| Role | Sprite | Colour | Flash | Notes |
|---|---|---|---|---|
| Pursuit primary suspect (A3) | **58** CRIM_WANTED | 1 | **yes** | The wanted star, flashing — the chase target reads instantly and can no longer be mistaken for an ALPR flag (below). |
| Pursuit secondary suspects (A3) | **54** CRIM_PLAYER | 1 | no | Same hostile family, one rank down: steady, no star. Primary vs secondary is legible at a glance in a PUR-02 multi-suspect chase. |
| Traffic-stop vehicle (A5) | **139** CRIM_SAVED_VEHICLE | 4 | no | A car silhouette for the car you're dealing with; scale 0.45 → 0.8 so the glyph reads. |
| Custom Pullover position marker (A6) | **38** RACEFLAG | 1 | no | A flag for "park here" — the marker is a destination, not a vehicle. |
| ALPR flagged car (A10) | **58** CRIM_WANTED | 1 | no | A wanted/stolen flag is a wanted star. Steady here vs flashing in a live pursuit is the distinction (and the ALPR blip dies with its 10 s card in any case). Alternative if he wants no shared sprite with the pursuit: 145 OBJECTIVE_RED — §E1 covers both. |

### Backup units — by type (A4)

All on the unit's vehicle as today, steady, colour family blue for law
enforcement; the type is in the icon, where the catalogue carries one.

| Unit type | Sprite | Colour | Notes |
|---|---|---|---|
| Patrol | **41** POLICE | 3 | The vanilla cop-car icon. |
| State Patrol | 41 POLICE | **53** bluelight | Colour split only — alternative: distinct sprite 672 COP_CAR, §E4. |
| Bike | 41 POLICE | 3 | Shares Patrol's mark (no police-bike sprite exists); the unit reads on arrival. §E4 covers a colour split if he wants one. |
| SWAT | **128** GANG_COPS | 3 | The shield-cop icon reads tactical. |
| NOOSE SWAT | **235** SHIELD_COPS | 54 bluedark | A second shield, darker — federal tier. |
| K9 | **56** COP_PATROL | 3 | **No dog sprite exists in the catalogue.** The handler's officer-on-foot icon is the honest mark. |
| Air Support | **43** POLICE_HELI | 3 | The police helicopter icon. |
| NOOSE Air | **422** PLAYER_HELI | 54 | White airframe icon, colours cleanly (enum's own note). |
| EMS | **61** HOSPITAL | 4 | The medical cross. Colour alternative green (2) — §E5. |
| Fire | **39** FIRE | 51 | The flame in orange. Alternative: 321 FIRETRUCK — §E5. |
| Coroner | **274** DEAD | 55 | Sombre grey death mark — unmistakable, never confused with a live unit. (Same sprite as the A3 callout scene in white: a moving unit vs a routed scene anchor, different colour — stated, accepted.) |
| Partner | **171** GANG_COPS_PARTNER | 3 | The catalogue's own partner icon. |
| Roadblock unit | *(inherits its unit-type row)* | | The block *point* is a proposed new mark — §D. |

### Traffic Manager

| Role | Sprite | Colour | Flash | Notes |
|---|---|---|---|---|
| DUI checkpoint — homes + live (A11) | **570** TF_CHECKPOINT | 5 | live op flashes (as today) | A checkpoint gets the checkpoint flag; the station badge goes back to stations only. Name "DUI Checkpoint" and short-range behaviour unchanged. (570 is shared with the A5 traffic-duty callout scene — same iconography family, different surface: a placed operation vs a dispatched scene. Stated, accepted.) |

---

## PART D — NEW MARKS PROPOSED (additions, not restyles)

Separate on purpose: adding a mark is a bigger decision than restyling
one. Each is independently takeable.

| # | New mark | Sprite / colour | Why |
|---|---|---|---|
| N1 | **Stop services en route** — the tow truck, mechanic and insurance carrier currently drive in invisible on the map | Tow: **68** TOW_TRUCK / 51 · Mechanic: **402** REPAIR / 51 · Insurance carrier: **68** / 4 | Their trade icons, from request to arrival; the service family stops being a blue-circle lottery. |
| N2 | **Callout fleeing vehicle, pre-latch** (stage 21/22 — the car you're intercepting to start the pursuit) | **54** CRIM_PLAYER / 1, steady | Today only the static scene anchor is marked while the actual car drives away unmarked; this mark retires at the pursuit latch (the suspect mark takes over) or at scene end. |
| N3 | **The officer's duty car, while he is on foot** | **57** COP_PLAYER / 3 | After custody runs and transport pickups, his own car is findable on the map. Only on duty + on foot. The biggest behaviour change in this section — his call explicitly. |
| N4 | **Pursuit spike strip, while deployed** | 1 / 51, scale 0.5 | Confirms placement on the map and keeps the officer off his own strip. |
| N5 | **Roadblock point, while the block stands** | **145** OBJECTIVE_RED / 1 | The units are marked (their type rows); the point they are holding is not. |

Considered and **not** proposed: a mark for the booking guard (officer
attends in person; the prisoner keeps his), DoorLock doors (one map pin
per locked door floods the map — the world sphere is the right surface),
Bolingbroke as a transport dropoff (it is not one of the five), the
vehicle selector / garage (static contexts, no navigation need).

---

## PART E — NEEDS HIS CALL

1. **Pursuit primary / ALPR sharing 58:** primary = 58 flashing, ALPR =
   58 steady (proposed) — or primary takes 54 flashing and 58 belongs
   to ALPR alone, or ALPR takes 145 and never shares. 
2. **Bolingbroke:** badge in grey (55, proposed) vs stays blue like
   every station.
3. **Prisoner mark:** handcuffs 188 (gang-variant artwork, proposed)
   vs today's flashing yellow circle.
4. **Patrol-family granularity:** State = colour split on 41
   (proposed) vs distinct 672; Bike shares Patrol (proposed) vs its
   own colour.
5. **EMS / Fire colours:** EMS white 4 (proposed) vs green 2; Fire
   flame 39 (proposed) vs firetruck 321.
6. **New marks §D:** N1–N5, each in or out (N3 is the one with real
   gameplay feel — a permanent extra mark while on foot).

## Build notes (for when this is approved — not part of this pass)

- Every new sprite must be verified the way sprite 60 was: the station
  keeper's `GET_BLIP_SPRITE` readback pattern (duty.cpp:1823ff) proves
  a sprite actually stuck; a missing texture renders as the default pin,
  a visible failure. First boot after the build should carry one
  readback line per restyled family.
- `SET_BLIP_SPRITE` needs a probe-gated path in the shared blip family
  (today only the station/TM probe sets carry a sprite probe —
  duty.cpp:1796ff, traffic_manager.cpp:1990); the stop/backup/custody
  sets (`g_sn`) have colour/scale probes but no sprite probe.
- Scales: icon sprites start at the default 1.0 except where Part C
  says otherwise (stop vehicle 0.8); the two existing scaled circles
  (stop 0.45, ALPR 0.6) were sized for dots, not glyphs.
- Nothing in this proposal changes a lifetime, a removal owner, a
  route, or the blip-removal script flag armed in the callout build —
  faces only.

## Owner amendments (StarkillerVv, 2026-11-14 — supersede the table where they conflict)

- Helicopter rows: sprite **15** instead of 43.
- Police car rows: sprite **42** instead of 41.
