# BLIP VARIETY — build report (2026-11-14)

StarkillerVv's order: "Use a better variety of blips for callouts,
backup, pursuit.. theres so much that can be used other than blue
circles and that can be more immersive." + "Custody jail to..
rethink blips in general" + his two sprite amendments + "Then
apply". Governing doc: `docs/BLIP-VARIETY-PROPOSAL.md` (census,
sprite evidence, mapping, leans). This build implements the
proposal whole: every Part C restyle, and the Part D new marks
except the proposal's own considered-and-rejected list.

## Candidate

- **NRO SHA-256 `f6254e79573fdbfadb05c5cb5c565b592d8d13ff2c55782a222c51fb190bcd07`**
  — 1,130,496 B, ModuleId `8b703acda292e553a5a2e8c20dbd4484f5ead239`,
  badge v0.9.4. File: `~/workspace/lspdnx-f6254e79.nro`.
- Source ZIP `~/workspace/lspdnx-src-f6254e79.zip`, SHA-256
  `96f6074a9d6f6e67377fafccb9b18c9f23a35ecc808c881247cf39a14be72a3c`.
- Base: production tip `87682c21ed1b860d1389a98203aea7251a2f0e341da0a68b5d6f767aae983346`
  — the untouched tree was clean-built first and reproduced it
  **byte-for-byte** before any edit. (The 68a91241 selector
  diagnostic is NOT in this line; probe code stays out.)
- ⚠ **Size**: 1,130,496 B is a new size among delivered
  candidates — no collision — but verify by hash before the SD
  copy, as ever.

## Gates

- Fingerprint audit **5/5** · signature audit **PASS** ·
  post-checks **PASS** (both builds).
- Clean build == incremental build **byte-identical**
  (`f6254e79…` from both paths).
- Host suite **162 passed, 0 failed** — unchanged; the suite
  covers the pure DLS decision functions and no DLS code was
  touched.
- Self-test census **115** — unchanged. No boot-battery rows
  were added: sprite faces are native-call behaviour with no
  pure-function seam for the battery to pin; the proof surface
  is the first-boot readback log (below) + his map check.
- Source ZIP: manifest **identical** to the base ZIP (76
  entries); extraction diff vs the base = **exactly the 14
  edited files** (pullover.h/.cpp, callouts.h/.cpp, custody.cpp,
  backup_pursuit.h/.cpp, tools.cpp, duty.cpp/.h,
  traffic_manager.cpp, ped_menus.cpp, menu.cpp, core.cpp —
  core.cpp's diff is the one-line DutyCarBlipTick call).

## How it is built

- Every restyle happens at the EXISTING creation site from the
  proposal's Part A census. Lifetimes, ownership and removal
  paths are byte-stable: all REMOVE_BLIP flow stays through
  the existing funnels (StopRemoveBlip + the handler-scoped
  arming from the callout build), and a blip that had a route
  keeps it (callout scene, custody dropoff).
- One shared setter: `BlipSetSprite` (pullover.cpp, declared
  in pullover.h) rides two new g_sn probes — SET_BLIP_SPRITE
  `0x1a5b5ba56167d412`, GET_BLIP_SPRITE `0xf33cd92713fc4e3a`,
  both the hashes duty.cpp's station keeper already probes
  and the SDK header carries. A probe miss leaves the default
  trace — the barer-blip degradation every blip setter in the
  tree already accepts.
- **First-boot verification** (the proposal's build note): the
  first time each sprite id is applied in a session, the
  setter reads it back with GET_BLIP_SPRITE and logs ONE line
  per id — `blip sprite <id> ok`, or `blip sprite <id>
  MISMATCH read=<n>` — the way sprite 60 was proven. The
  checkpoint, whose set rides the station probe set, calls the
  readback half (`BlipVerifySprite`) explicitly. The stations
  keep their own standing readback diag (unchanged).
- Every new blip handle is registered in the graveyard's
  live set (`BlipHandleIsLiveOther`): scene fleeBlip, partner,
  strip, roadblock, service, duty car — a recycled handle can
  no more be condemned under one of the new marks than under
  the old ones.
- Pursuit rank is event-seamed, never per-frame: the face is
  set at the latch (the fresh start names slot 0 primary
  before latching; a PUR-02 join is never primary) and
  re-set for the new primary at the D3 handover in
  PursuitResolveSuspect.

## The table AS BUILT

★ = StarkillerVv's amendment. Everything else is the
proposal's Part C with its own §E leans (listed separately
below — each one is vetoable on its own).

### Stations & custody/jail

| Role | Sprite | Colour | Flash / route | Notes |
|---|---|---|---|---|
| Police stations ×10 | 60 | 3 | — | KEEP, untouched |
| Bolingbroke Penitentiary | 60 | **55 grey** | — | keeper + creation both take the per-station colour |
| Custody dropoff route | **526** POLICE_STATION_DROPOFF | 5 | route stays | at creation in the route-blip block |
| Prisoner transport unit | **67** SECURITY_VAN | 3 | — | |
| Custody prisoner | **188** HANDCUFFS_CLOSED | 5 | **flash (as today)** | the catalogue's closed-handcuffs icon (Bikers variant — no plain one exists) |
| Booking guard | — | — | — | no mark, as proposed |

### Callout scene — by archetype (routed, long-range, steady, as today)

| Archetype | Sprite | Colour |
|---|---|---|
| A1 talk & resolve | 32 OBJECTIVE | 3 |
| A2 armed threat | 58 CRIM_WANTED | 1 |
| A3 scene secure (body/evidence) | 274 DEAD | 4 |
| A4 vehicle incident | 145 OBJECTIVE_RED | 1 |
| A5 traffic duty | 570 TF_CHECKPOINT | 5 |
| A6 warrant / suspicious | 49 CRIM_ARREST | 51 |
| A7 robbery in progress | 52 CRIM_HOLDUPS | 1 |
| A8 false alarm | 32 OBJECTIVE | 4 |

An unresolved archetype keeps the shipped face (dot, blue).
(A4's colour: the proposal said "its own red"; built as
colour 1, matching the same sprite's N5 row.)

### Pursuit & stop

| Role | Sprite | Colour | Flash | Notes |
|---|---|---|---|---|
| Pursuit primary | **58** CRIM_WANTED | 1 | **yes** | follows the D3 primary at handovers |
| Pursuit secondary | **54** CRIM_PLAYER | 1 | no | |
| Traffic-stop vehicle | **139** CRIM_SAVED_VEHICLE | 4 | no | scale 0.45 → **0.8** (glyph scale) |
| Custom Pullover marker | **38** RACEFLAG | 1 | no | |
| ALPR flagged car (captures + pinned alert) | **58** CRIM_WANTED | 1 | no | scale 0.6 → **1.0**; the single funnel ToolsAddBlip carries both |

### Backup units (on the unit's vehicle, steady, as today)

| Unit | Sprite | Colour |
|---|---|---|
| Patrol | ★ **42** POLICE_CHASE | 3 |
| State Patrol | ★ **42** POLICE_CHASE | **53** bluelight |
| Bike | ★ **42** POLICE_CHASE | 3 (shares Patrol) |
| SWAT | **128** GANG_COPS | 3 |
| NOOSE SWAT | **235** SHIELD_COPS | 54 bluedark |
| K9 | **56** COP_PATROL | 3 (no dog sprite exists — the handler's icon) |
| Air Support | ★ **15** POLICE_HELI_SPIN | 3 |
| NOOSE Air | **422** PLAYER_HELI | 54 |
| EMS | **61** HOSPITAL | 4 |
| Fire | **39** FIRE | 51 |
| Coroner | **274** DEAD | 55 |
| Partner | **171** GANG_COPS_PARTNER | 3 — see Part D note |

### Traffic Manager

| Role | Sprite | Colour | Flash |
|---|---|---|---|
| DUI checkpoint (homes + live) | **570** TF_CHECKPOINT | 5 | live op flashes (as today) |

The one constant change covers creation, the home keeper's
re-assert, and the live blip — the station badge now belongs
to stations only.

## Part D — new marks: included / excluded

**Included (all five):**
- **N1 services en route** — tow **68/51**, insurance carrier
  **68/4** (TOW_TRUCK in orange vs white), on the responder
  from spawn to the handover; StopServiceReset is the
  failsafe removal on every exit.
  - **Mechanic row NOT applied — stated plainly:** the
    proposal's 402 REPAIR row has no wearer. The shipped
    service machine has exactly two kinds (tow = 1,
    insurance = 2, backup_pursuit.h); there is no mechanic
    responder anywhere in the tree to put the wrench on.
    If a mechanic service is ever built, the row is ready.
  - Timing note: the mark is created at the spawn (the end
    of the load stage) — the responder does not exist before
    that; "from request" is from dispatch in map terms.
- **N2 callout fleeing car, pre-latch** — **54/1** steady on
  `scene.vehs[0]` while the scene stands at stage 21/22, kept
  by a supervision on the chase cadence; retires at the
  pursuit latch (inside CalloutBlipYieldToPursuit, beside the
  scene blip's own yield) or with the scene (CalloutEndScene,
  before the struct reset).
- **N3 duty car while on foot** — **57** COP_PLAYER / 3 on
  the lock tick's tracked duty vehicle, standing only while
  on duty + on foot (OfficerVehicle == 0); retires in any
  vehicle, off duty, or on a swap (re-marked on the new car).
  Managed by DutyCarBlipTick on the lock tick's own cadence
  in core.cpp.
- **N4 pursuit spike strip** — dot **1/51**, scale 0.5, at the
  strip's placed position from deployment; retires in
  PursuitStripCleanup.
- **N5 roadblock point** — **145/1** at the block frame from
  depStage 2; retires at the head of PursuitDeployCleanup,
  which every deployment exit funnels through.

**Partner (171/3)** — a classification note, honestly: the
proposal's census grouped the partner under the A4 family,
but the shipped partner had NO blip (he is not a registry
unit — he rides the officer's car or walks). His mark is
therefore new in effect, though tabled in Part C: created on
his ped at activation (partner stage 2), retired by a
supervision at the partner tick's head on any stand-down,
and directly in BackupTeardownAll.

**Excluded — the proposal's considered-and-rejected list,
kept rejected:** booking-guard mark, DoorLock door marks,
Bolingbroke as a transport dropoff, vehicle selector /
garage marks.

## §E leans taken (each vetoable on its own)

1. **58 sharing** — pursuit primary = 58 flashing, ALPR = 58
   steady (the proposal's lean). The A2 callout scene also
   wears 58/1 steady at its routed anchor; the proposal
   states the overlap deliberately (they never stand for the
   same thing at the same moment — the scene blip is buried
   at the latch).
2. **Bolingbroke** — badge in grey 55.
3. **Prisoner** — handcuffs 188 (gang-variant artwork; the
   fallback, if it reads wrong on hardware, is today's
   flashing yellow circle — one constant).
4. **Patrol family** — State = colour split on the police-car
   sprite (42/53); Bike shares Patrol's mark outright.
5. **EMS / Fire** — EMS white 4; Fire = flame 39 in orange 51
   (not the firetruck sprite).
6. **New marks** — N1–N5 all in (see above for the mechanic
   row's exception).

**Owner amendments applied:** helicopter rows wear **15**
(the Air Support row — the proposal's 43); police-car rows
wear **42** (Patrol / State / Bike — the proposal's 41).
NOOSE Air keeps 422: the amendment names the 43→15 swap, and
422 is a different sprite (the white-airframe heli), not the
43 row. Vetoable if he meant every heli row.

## Hardware rows (one boot)

Boot the candidate, go on duty, and open the map during:

- **(a) a callout** — the scene mark matches the call's kind
  (a robbery wears the holdup icon, a body scene the dead
  marker, traffic duty the checkpoint flag), routed as before.
- **(b) a pursuit** — the primary suspect wears the FLASHING
  wanted star; call in a second suspect / let one resolve —
  a secondary stands steady with the criminal face, and the
  star moves to the new primary at the handover. Deploy
  spikes: an orange dot marks your strip. Call a roadblock:
  the red objective marks the block point.
- **(c) backup rolling** — each unit wears its type: patrol
  cars 42, SWAT shields, the heli 15, EMS the cross, the
  coroner grey. Your partner wears the partner icon.
- **(d) a transport** — the van wears the security-van icon;
  drive a prisoner to the dropoff: the routed mark is the
  dropoff badge in yellow, next to the station's permanent
  blue one. The prisoner himself wears flashing handcuffs.
- **(e) the rest** — stop a car (car silhouette, white); mark
  a Custom Pullover spot (chequered flag); call a tow (tow
  icon in orange drives in); run ALPR (steady wanted stars);
  pass a DUI checkpoint (checkpoint flag, not the badge);
  park at Bolingbroke (grey badge); leave your duty car and
  walk away (officer icon on it), get back in (mark gone).
- **Bring stations.txt**: the `blip sprite <id> ok` lines are
  the catalogue proof — one per new id (32, 38, 39, 42, 49,
  52, 54, 56, 57, 58, 61, 67, 68, 128, 139, 145, 171, 188,
  235, 274, 422, 526, 570). Any `MISMATCH` line names the id
  whose texture the port lacks; that row falls back to the
  default pin on screen and gets re-picked from the
  catalogue's neighbours.
