# CR-03 radar pre-audit — radar/ALPR tick paths (READ-ONLY, 2026-10-19)

Prepared after crash #3 was reported (17:32, speed radar ON, "on
stage 3") and BEFORE its log/session files arrived. **No verdict on
crash #3 is reached or implied here** — this is the suspect map so the
offsets convict fast when the log lands. Read-only pass over
`src/main.cpp` on the tree as of the CompuLink build's flight (no
source edited, no build run).

Method: full read of the Tools section (main.cpp:22843–23790), the
flagged-car consumer in the pullover tick (:15250–15320), StopCandidate
(:12146), the records-layer plate functions (:19455–19500), and the
CR-01 guard sites. Line numbers are the current tree's.

---

## 1. Handle inventory — every radar/ALPR-held vehicle handle

| Handle (state) | Lifetime | Natives called on it | Gate before consumption |
|---|---|---|---|
| `cruiser` (per-tick local) | one tick | GET_ENTITY_SPEED (zones + sweep), GET_ENTITY_COORDS, GET_ENTITY_FORWARD_VECTOR | ToolsContext (:23316): OfficerVehicle gate-then-fetch + GET_ENTITY_MODEL + DlsFleetFor(null-safe, :5557). Player's own vehicle. **Sound.** |
| sweep candidates (buf entries) | one sweep (250 ms) | DOES_ENTITY_EXIST → IS_ENTITY_DEAD → GET_PED_IN_VEHICLE_SEAT → GET_ENTITY_COORDS → GET_ENTITY_SPEED | EXISTS is the first call per handle, same iteration (:23416–23450). No deletion native runs inside the walk. **Sound.** |
| `g_tools.targetVeh` | between sweeps | none — draw reads it as bool + `targetZone`; next sweep value-compares only | Rebuilt from scratch every sweep. **Sound.** |
| `g_tools.lockVeh` | across sweeps | none outside the sweep; maintenance inside the sweep: EXISTS release gate (:23455–23470) | Draw uses bool + `lockPeak` int only. **Sound.** |
| `g_tools.flagVeh` + `flagBlip` | ≤ 60 s | ToolsTick housekeeping: DOES_ENTITY_EXIST every frame (:23740); draw: GET_ENTITY_MODEL (FLAGGED hint, :23681); accessor: EXISTS (:23367) | See suspect S-2. |
| `g_tools.alertVeh` + `alertBlip` | ≤ 60 s | housekeeping DOES_ENTITY_EXIST only (:23748) | Draw never touches the handle — it renders the copied `alertPlate` string. **Sound.** |
| ALPR `quadVeh[4]` (stack) | one scan (2 s) | walk: EXISTS/DEAD/COORDS; read loop: VehPlateOf + GET_ENTITY_MODEL (:23560–23570) | See suspect S-3. |

## 2. Ranked suspects

### S-1 — Per-frame script draw submission exists ONLY when radar/ALPR are ON (exposure axis, not a code defect)

`ToolsTick` (:23735) runs every frame from Run() (:33786). With radar
ON it calls `ToolsDrawRadar` every frame (panel rect/sprite + ~10
text/rect primitives, :23626); with ALPR ON, `ToolsDrawAlpr` every
frame (alert card + up to 6 ticker cards, :23690). With both OFF,
ToolsTick does housekeeping + the context probe and draws nothing.
CR-03's convicted fault lives in the game's render-list recording
(`rage::sga::CommandBufferNVN`) — script GRAPHICS draws are the one
activity in the whole mod that feeds the render pipeline every frame
and is fully exclusive to the ON state. The menus draw with the same
primitives, but not continuously while driving.

- **Would convict**: nothing in offsets can — a render-thread trace
  never names the script draws that fed the list. Conviction is by
  elimination across sessions: repeated ON-state firings against
  repeated clean OFF drives, then a discriminating test build (draws
  suppressed, sweep/scan logic live) separating "draw submission"
  from "sweep/scan logic".
- **Would clear**: crash #3's log (or a future one) firing with radar
  + ALPR off, or an ON session whose stations.txt shows the systems
  suspended (menu/stop up) at crash time.
- **Fix shape if convicted**: none known a priori — the draws are
  standard natives every UI in the mod uses. A mitigation experiment
  (not a fix) would be draw-rate/panel reduction; do not ship it as a
  fix without the discriminating build first.

### S-2 — FLAGGED hint calls GET_ENTITY_MODEL on the 60 s retained `flagVeh` in the draw path

`ToolsDrawRadar` (:23681–23689): if `flagVeh` is set and no stop is
active, it calls `GET_ENTITY_MODEL(g_tools.flagVeh)` and composes the
hint with the (guarded) model name — every frame, for up to 60 s,
while the flagged car streams/despawns on the game's own schedule.

Gate assessment (why this is S-2 and not higher): the same
`ToolsTick` call runs housekeeping FIRST (:23740) — expiry OR
non-existence clears the flag before context and draw — and nothing
between housekeeping and the draw deletes entities. The accessor the
pullover uses (`ToolsFlaggedVehicle`, :23367) independently
re-gates on timer + StopActive + EXISTS, and its result still has to
pass StopCandidate (:12146: EXISTS + live driver + cone/range) plus
the latch-tick revalidation (:15306) before any task native touches
it. The residual exposure is narrow: the game streaming the flagged
car out in the gap between the housekeeping check and the draw
within the same frame, leaving a native called on a just-died
handle. (CR-01/CR-02 were our own string derefs, not native faults
on dead handles — no in-tree evidence that a native on a dead
handle faults on this port.)

- **Would convict**: crash #3's log showing the MAIN thread (not
  RenderThread) faulting with an lspdnx frame at the hint's model
  call / in `ToolsDrawRadar`, or any lspdnx frame at all (both CR-03
  logs had none). Stations.txt showing `overspeeds ≥ 1` this
  session puts a live flag in play; `overspeeds = 0` clears S-2 for
  this crash outright (no flag ever existed).
- **Would clear**: RenderThread-only trace identical to CR-03's
  signature (+0x22e9be4 / 0x11D), or overspeeds = 0 in his files.
- **Minimal fix if convicted**: delete the draw-path native — cache
  the model in `ToolsState` when the flag is set (the sweep already
  fetched it for the note, :23482) and have the hint read the cached
  value. One field, one assignment, one read change.

### S-3 — ALPR two-phase read: plate/model read in a second loop after the selection walk

`ToolsAlprScan` (:23534) selects per-quadrant winners into stack
locals during the enumeration walk (each gated EXISTS → DEAD →
COORDS in its own iteration), then reads plates in a SECOND loop
(:23560): `VehPlateOf(v)` (GET_VEHICLE_NUMBER_PLATE_TEXT via the
records layer) + `GET_ENTITY_MODEL(v)`. Between a winner's gate and
its read, earlier quadrants' processing runs (record-cache writes,
`RecEnsure`/save on owner-flag rolls, Notify, beeps) — none of it
deletes entities, and the tick is cooperative, so the window is
theoretical; it is nonetheless the widest gate-to-use gap in the
Tools paths (the radar sweep reads each car inside its gated
iteration instead).

- **Would convict**: a Main-thread lspdnx frame in `ToolsAlprScan` /
  `VehPlateOf` in the incoming log; ALPR reads > 0 in stations.txt
  with the crash inside the scan cadence.
- **Would clear**: RenderThread-only CR-03 signature again (the
  scan runs on the main thread; it cannot produce that trace).
- **Minimal fix if convicted**: re-check `DOES_ENTITY_EXIST(v)` at
  the top of each quadrant's read iteration (one line).

### S-4 — Sweep native chain on enumerated handles (listed for completeness; pattern is the tree standard)

Per candidate, same iteration: EXISTS → IS_ENTITY_DEAD →
GET_PED_IN_VEHICLE_SEAT → GET_ENTITY_COORDS → GET_ENTITY_SPEED
(:23424–23448). Identical shape to the three TM walks (which were
idle in the crash drives — they need a live scene/checkpoint;
stations.txt showed placed 0). No retention, no cross-tick use.

- **Would convict**: Main-thread lspdnx frame inside
  `ToolsRadarSweep`. **Would clear**: the CR-03 RenderThread
  signature. **Fix shape**: n/a unless convicted.

### S-5 — Enumeration volume differential ON vs OFF (exposure ledger; W-01 itself is CLOSED)

Radar ON enumerates every 250 ms; ALPR every 2 s; both OFF = zero
Tools enumeration during plain driving. ABI safety is settled
(W-01 closed: size-prefix honored, canary 0, over 0 across 144
calls in crash #2's session) — volume is not a memory-safety
suspect. It is recorded here only because it is the largest
ON-exclusive native-call differential on world entities, and his
sessions' `enum …` counters in stations.txt remain the tripwire if
a future log ever shows over/canary nonzero.

## 3. Checked and SOUND (explicit)

- **CR-01 guards, current tree**: all four sites guarded —
  overspeed note (:23483–23484, `mn ? mn : "unlisted"`), FLAGGED
  hint (:23684), computer vehicle list row and vehicle card
  (:19933, :19951). `grep '\.Add(VehicleModelName('` = 0.
- **Overspeed note path** (:23475–23507): model fetched from the
  same sweep's gated `bestVeh`; `GET_VEHICLE_COLOURS` probe-gated
  (`g_tn.vehColours`); `ToolsColourName` result null-checked before
  composition; lock fires once per acquisition
  (`lockVeh != bestVeh`).
- **Plate reads**: the game's returned plate pointer is never
  stored or dereferenced past the copy — `VehPlateOf` (:19455)
  null-checks it and copies ≤ cap−1 chars into the caller's buffer,
  NUL-terminated. All Tools plate flow goes through it.
- **Plate cache writes**: `VehRecSlotFor` (:19478) is bounded
  (24 slots; never returns −1 — recycles slot 0 when full, which
  makes the ALPR `slot < 0` continue dead-but-harmless). Records
  are keyed by the plate STRING copied from the gated read — a
  recycled handle wearing a different plate keys a different
  record; a duplicate plate inherits its record by design (one
  truth, RADAR-ALPR.md).
- **Ticker/alert buffers**: plate copies capped at 15 chars +
  explicit `'\0'` (:23510, :23591); draw masks `quad & 3` before
  indexing `qName[4]`; `readCount` ≤ 6 with ring indices in range.
- **Flag/alert lifecycle**: housekeeping runs every frame even
  while suspended (expiry + existence), removal goes through the
  shared `StopRemoveBlip` graveyard path; the session's earlier
  "blip stuck after remove" line is that mechanism working
  (bounded, journaled — L-02), not a leak into the renderer.
- **Draw store pointer**: `ToolsDrawRadar` dereferences
  `g_toolsStore` without a local null check, but `ToolsTick`
  returns on `!g_toolsStore` before the draw in the same call —
  same-tick gate, sound.
- **Suspend behaviour**: while a stop/menu/computer/scene is up,
  sweep/scan/draw all stop (ToolsSuspended) but housekeeping
  continues — retained handles can never outlive their expiry by
  being suspended.

## 4. Fast-conviction checklist for the incoming log

1. Crashed thread + PC/LR: RenderThread + game +0x22e9be4 /
   +0x2316e74 + exception 0x11D = CR-03 signature verbatim →
   S-2/S-3/S-4 all clear for this crash; only the S-1/S-5 exposure
   ledger remains. ANY lspdnx frame on ANY thread reopens the
   matching suspect above.
2. stations.txt tools line: `overspeeds` (0 → S-2 cleared),
   `alpr reads/hits` (hit pins an alert blip ≤ 60 s before the
   crash), `enum … over/canary` (nonzero → S-5 reopens despite
   W-01's closure).
3. Session shape: was a stop/targeting live near the crash (his
   "on stage 3" note — the pullover fan + flagged link only run in
   that context; the fan's own probes are Phase-3 code, outside
   this audit's scope, but the log should record whether the crash
   sits inside a targeting window or plain driving).
