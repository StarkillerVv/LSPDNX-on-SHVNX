# Radar + ALPR — implementation prep (2026-10-18)

Spec source: StarkillerVv (main chat, 2026-10-18 23:30 EDT). Reference:
SpeedRadarLite 1.5.4.3 + ALPRLite 1.5.4.3 (BejoIjo), in
`~/workspace/lspdfr-nx/reference/pc-mods/`; porting notes PORTING_PLAN §§4–5.
Same UI doctrine as the CompuLite spec: best look with NO imported assets —
stock textures + native draws + design discipline, one design system.

## Menu placement (his words, literal)

New main-menu page: **Tools**. Row order:
1. **Speed Radar** (toggle)
2. **ALPR** (toggle)
3. **DLS** — the existing DLS page/section MOVES under Tools, after the two toggles.

Toggle states persist in the plugin settings (SavedSettings), restored at boot.

## Speed Radar (SpeedRadarLite port)

- **Modes**: Auto / Front / Left / Rear, cycled from the Tools page (and shown on
  the panel). Auto logic = the PC original: cruiser STOPPED → front + rear active
  (speed trap); cruiser MOVING → front + left active (left catches oncoming).
- **Threshold**: adjustable (default 70), step ±5, MPH/KPH per settings.
- **Panel** (persistent, PC v1.4 perf lesson — build once, update text, never
  rebuild per frame): bottom-of-screen radar unit. Big target-speed readout,
  threshold readout, mode label, fastest/locked speed. Styling per the house
  system: dark stock-texture panel, layered-rect shading, red readout when the
  target is over threshold, "LOCK" state marker. No imported assets.
- **Overspeed event**: long beep (PLAY_SOUND_FRONTEND) + notification (model +
  color) + blip on the vehicle 60 s (setting) + a prompt that links straight
  into the traffic-stop flow (Phase 3) — radar is a stop generator, not a toy.
- **Auto-suspend** during traffic stops, pursuits, and callouts (PC behavior).
- **Math/natives**: GET_ENTITY_SPEED × 2.23694 = MPH; coverage zones = angle
  math vs player heading; candidates = closest-vehicle sweeps per zone on a
  timer (not per-frame). Active only on duty, in a police vehicle.

## ALPR (ALPRLite port)

- **Cameras**: 4 detection quadrants vs cruiser heading — Front-Left,
  Front-Right, Rear-Left, Rear-Right (PC original). Scan timer ~2 s; per-camera
  enable lands as settings rows later; v1 ships all four.
- **Reads**: nearest vehicle's plate per quadrant per cycle. Weak beep per read,
  long beep on a hit. Plate from GET_VEHICLE_NUMBER_PLATE_TEXT (verify in
  dev_ng before build, per standing rule).
- **Flag model** (PC probabilities, PORTING_PLAN §4): registration none/expired,
  insurance none/expired, stolen, owner warrant, owner license
  none/expired/suspended — rolled per vehicle, then REMEMBERED for that plate
  (our persistence design already budgets flagged plates + known offenders —
  ALPR reads consult/write that store instead of re-rolling every pass).
- **Hit**: blip the vehicle 60 s (setting) + feed card "ALPR HIT: {plate} —
  {flag}" + a record entry the computer/tablet can pull up (Records link).
- **Auto-suspend** during traffic stops, pursuits, callouts (PC behavior).
- **UI**: a compact read ticker — the last few plate reads as small plate-style
  cards (light plate frame from rects, dark plate text, status chip: green
  clear / amber expired / red hit) stacked at the screen edge; a hit pins a red
  alert card until it expires or is acted on. Same fonts/palette as the
  computer UI; no imported assets. Active only on duty, in a police vehicle.

## Shared

- Both are Tools-page citizens: toggle + their few settings rows live there.
- Both feed the same downstream systems: speeder/flag blips, persona plate
  store, and the stop flow. No new persistence files — extend the existing
  settings/state records.
- Performance contract: timer-based scans with a candidate cap; zero per-frame
  allocations; panels are persistent draw structures updated in place.
- Build order when greenlit: radar first (pure math + panel), then ALPR
  (plate store + ticker), mirroring PORTING_PLAN §§4g/4h sequencing.
