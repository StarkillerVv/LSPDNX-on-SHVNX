# Callout Manager spawn investigation + red-square car blip

Read-only investigation, 2026-11-15. Basis: frozen source of the current tip
(`~/workspace/lspdnx-src-1f207b29.zip`, extracted under `/tmp/frozen-1f207b29`;
the live tree was not touched — the A/B box lift build is editing it).
Evidence: `~/workspace/user/files/stations_14_ttws.txt` (75 lines),
`selftest_11_ukh5.txt` (passed=8, failed=0), and the store bins
(callouts-a/b, civ-a/b, face-a, initialized, lastduty-a, persons-a/b,
pursuit-a/b, state-a/b, tools-a/b). No build, no NRO.

## Report 1 — "only the last callout actually spawned well"

### What the log actually shows

The Pullover events section holds **exactly 32 lines — the ring is full**.
`kStopLogEntries = 32` (`src/duty.cpp:1164`); every `StopLogCp` line
(callout accepted/built/arrive/spot, pursuit tactics, backup
dismiss/free, duty-car lock) writes into the same 32-entry ring, and each
new line evicts the oldest. `SaveStationLog` (`src/duty.cpp:1364`)
replays the ring oldest → newest, so the file's 32 lines are the LAST 32
events of the session, nothing more.

The one callout line in the file is:

```
callout code4 'Aggressive Driver Reported' outcome 0
```

at position 29 of 32. The pursuit/backup chatter around it (tactic
cycling fullout/safe/slightly, two targets `0xeb70965f` / `0xc1ae4d16`,
backup requests/dismissals/frees, duty-car lock cycling) is the
Aggressive Driver chase running, then resolving.

### What "code4" and the outcomes mean

Outcomes (`CalloutEndScene`, `src/callouts.cpp:1169`): 0 resolved,
1 arrested, 2 fled/escaped, 3 ended by the officer, 4 abandoned,
5 timeout, 6 officer down, 7 false alarm, 8 silent (off duty /
superseded — no card, no stats). Resolved-class outcomes (0/1/2/7)
write the responded stat + the Code 4 card.

So `callout code4 'Aggressive Driver Reported' outcome 0` is the scene
**ending resolved** — it is the END of the callout, not its start. The
`outcome 1` in the earlier session's `callout accepted '…' outcome 1`
is the literal value passed by `CalloutLog("accepted", d, 1)`
(`src/callouts.cpp:4263`); it is not a scene outcome.

### The manager force-start path

`CalloutForceStart` (`src/callouts.cpp:4314`) is:

```cpp
CalloutStageOffer(idx, zoneDisp, now);
CalloutAccept(now);
```

The offer STAGE (the shared card-lifetime window, the A/B reads) is the
only thing skipped. Location picking (`CalloutFindSpot` inside
`CalloutAccept`), the scene registry, the stats, the journal and the
Backup seam are the shipped accept path, byte for byte. A spot failure
lands exactly where an accepted offer's does (the "unable to route"
Notify + the 60 s cooldown, state back to idle).

**The built/arrive instrumentation DOES cover manager starts.**
`CalloutAccept` sets `s.buildAcceptPending = true` and calls
`CalloutDriveBuild()` (`src/callouts.cpp:4158-4160`); the `callout built`
line logs at plan exhaustion for every scene build
(`src/callouts.cpp:2220`), and `callout arrive` fires from the tick
whenever the officer closes within 25 m (`src/callouts.cpp:7628`),
regardless of how the scene started. The instrumentation is not the
gap — the ring is.

### The convicted finding: ring eviction, not a spawn defect

The absence of `callout accepted` / `callout built` / `callout arrive` /
`callout spot edge` lines in this log **proves nothing**. The accept,
build and spot lines for Aggressive Driver necessarily predate its
resolution by the whole scene duration, during which ~20 pursuit/backup
lines filled the 32-entry ring and evicted them. The `code4` line
survived only because it is near the end (29th of 32). No spawn defect
is convicted from this evidence, and none is acquitted either.

The store bins confirm the count, not the cause. The callouts store
(LXP10, 4 words: `[frequency, responded, offered, code4s]`):

- `callouts-b` (gen 36, earlier): `[2, 6, 19, 6]`
- `callouts-a` (gen 37, later): `[2, 7, 19, 7]`

Exactly **one** callout resolved in the snapshot window
(responded 6→7, code4s 6→7) and **zero** were staged (offered 19→19 —
`CalloutStageOffer` increments `offered` for forced starts too,
`src/callouts.cpp:1072`). The Aggressive Driver staging predates the
window. The store carries no `accepted` counter, so it cannot say how
many manager starts happened before the window.

### Why the earlier starts could have "not spawned" — unconvicted

The manager's own gates (`CalloutMgrActivateEntry`,
`src/callouts.cpp:5805`) refuse a new start while a scene is live
("a callout is already in progress") or a pursuit is active
("pursuit in progress - no call can start", C-F4). Both refusals are
Notify-only — **no log line**. So the earlier starts could have been:

- (a) **refused by the gate** while the previous callout/pursuit was
  still live — tapped, denied on the feed, perceived as "didn't spawn";
- (b) **failed silently at spot resolution** — `CalloutFindSpot`
  failing logs NOTHING, just the "unable to route" Notify + idle +
  60 s cooldown (`src/callouts.cpp:4080-4090`);
- (c) **ended silently** — off-duty teardown ends a live scene with
  outcome 8, which logs nothing (`src/callouts.cpp:8052`; the
  `else if (outcome != 8)` branch in `CalloutEndScene` skips the log);
- (d) **spawned and ended normally**, their lines evicted by the ring
  exactly like Aggressive Driver's accept/build lines were.

The evidence cannot distinguish (a)–(d). What would convict it:
the `callout built` / `callout arrive` lines **per start** — which
requires the ring not to evict them (a bigger ring, a separate
callout log file, or stations.txt pulled immediately after each
start, before the pursuit/backup chatter floods the ring) — plus log
lines for manager refusals and spot failures, which **do not exist
today** (that absence is itself a finding).

### Was he booting this tip? UNDETERMINED (leaning no)

Nothing in stations/selftest distinguishes 3836b0d3 from 1f207b29
from earlier builds (passed=8, the stale `menu rows=4 FAIL` pin, the
same DLS lines). The absent `callout built` / `tick watchdog:
registered` lines are consistent with either build (evicted on the
tip, nonexistent before 3836b0d3). The one lean: no `heartbeat.txt` /
`watchdog.txt` / `stall.txt` were uploaded, though the 1f207b29
delivery explicitly asked for them — if he had booted 1f207b29 those
files exist on the card (heartbeat every second, watchdog every
60 s). That is weak evidence (he may simply not have grabbed them),
not proof.

## Report 2 — "the big red square blip you are using for cars"

### Vehicle-blip census (frozen tree)

| Blip | Site | Sprite | Colour | Notes |
|---|---|---|---|---|
| Pursuit suspect, primary | `backup_pursuit.cpp:8082` (`PursuitSuspectBlipFace`) | **58** wanted star | 1 red | flashing |
| Pursuit suspect, secondary | same | **54** criminal player | 1 red | steady |
| Callout fleeing vehicle, pre-latch | `callouts.cpp:6708` (`CalloutFleeBlipKeep`) | **54** criminal player | 1 red | steady; retires at the pursuit latch |
| ALPR flagged car | `tools.cpp:713` (`ToolsAddBlip`) | **58** wanted star | 1 red | steady, scale 1.0 |
| Roadblock point | `backup_pursuit.cpp:9711` | **145** objective red | 1 red | coord, not a car |
| Marker (StopPlaceAxis) | `pullover.cpp:3231` | **38** race flag | 1 red | coord, destination |
| Backup units | `backup_pursuit.cpp:1890` (`BackupUnitBlipFace`) | per type: patrol/bike 42, state patrol 42, SWAT 128, NOOSE SWAT 235, K9 56, air 15, NOOSE air 422, ambulance 61, firetruck 39, coroner 274 | 3 blue / 53 / 54 / 4 white / 51 orange / 55 | on unit vehicles |
| Duty car | `menu.cpp:961` | **56** cop patrol (his pick) | 3 blue | |
| Tow / insurance | `ped_menus.cpp:3285` | **68** tow truck | 51 orange / 4 white | |
| Stopped car (pullover) | `pullover.cpp:796` | **139** car silhouette | white | |
| Custody prisoner | `custody.cpp:1221` | **188** handcuffs | 5 yellow | flashing, on the ped |
| Custody transport | `custody.cpp:3251` | **67** security van | 3 blue | on the transport vehicle |
| Checkpoint | `traffic_manager.cpp:1991` | **570** | 5 yellow | coord |
| Station blips | `duty.cpp:1986` | **60** | per station | coord |
| Callout scene anchor | `callouts.cpp:3525` (`CalloutArchBlip`) | per archetype | per archetype | coord |

Icon sprites render at the default scale 1.0
(`docs/BLIP-VARIETY-PROPOSAL.md` §E) — full-size glyphs, i.e. big.

### Identification: sprite 54 (RADAR_TRACE_CRIM_PLAYER), colour 1 red

The red blip on cars in his session is **sprite 54**, steady, red,
at full scale — on the fleeing callout car pre-latch
(`CalloutFleeBlipKeep`, `src/callouts.cpp:6708-6712`) and on pursuit
secondary suspects (`PursuitSuspectBlipFace`,
`src/backup_pursuit.cpp:8082`). Both were live in this session:
Aggressive Driver is a chase callout (flee mark on the car until the
pursuit latches), and the log shows **two** pursuit targets
(`0xeb70965f` primary, `0xc1ae4d16` secondary, later lost) — so a 54
was standing on the second suspect's car.

Elimination: 58 is the proven wanted **star** (primary + ALPR) — he
did not complain about a star; 145 is a coord (roadblock point), not a
car; 38 is a coord (marker flag); the blue/white/orange unit, duty,
tow, stop and transport blips are not red.

Caveat, stated plainly: the code names the sprite number, not its
pixels — no sprite artwork lives in the tree, so whether 54 renders
as a square on this port cannot be verified from source. What the
source does settle: 54 is the only red car blip whose face is
**unproven** on this port (T3 in the variety proposal — enum-only,
never used by the game's SP scripts, never hardware-proven), and the
only red car blip that is not the proven star. By elimination, the
square he saw is 54.

### Replacement options (NOT picked — for his choice)

All three keep colour 1 red and the steady (non-flashing) read, so the
primary's flashing 58 star stays the only flashing mark. The choice
applies to both 54 sites (flee mark + pursuit secondary) unless he
wants them split.

1. **Sprite 1 — the dot, red, steady.** The proven dot: the default
   trace every entity blip starts with, hardware-proven on this port.
   Smallest, neutral, never confuses. Loses the criminal face
   entirely — the car reads as "a red mark", nothing more.
2. **Sprite 58 — the wanted star, red, steady.** Hardware-proven,
   renders as a star. Keeps the wanted meaning for every suspect;
   the primary's flash is the only distinction between primary and
   secondary (the variety proposal's own §E1 notes this overlap
   deliberately). Shares the ALPR flag's face too (steady there as
   well).
3. **Sprite 139 — the car silhouette, red, steady.** The literal car
   icon, already the stopped-car face (in white). Reads instantly as
   "a car". Caveat: 139 is NOT in the proven list (1, 15, 42, 56,
   58) — its rendering as a red car glyph on this port is unproven,
   so this one would need a hardware look before it counts as fixed.

Not proposed: 42 / 56 (police-car icons — they read as a cop car,
wrong for a suspect's car) and 15 (helicopter — wrong vehicle class).
