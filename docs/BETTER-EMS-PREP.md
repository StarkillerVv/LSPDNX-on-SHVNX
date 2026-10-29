# Better EMS — prep (2026-10-19)

**STATUS: BUILT 2026-10-19** (his direct order 06:47) — the
Better EMS build, 733,184 B, SHA256 5a9b91a3…, ModuleId
05c4aabf… (supersedes the Auto-Panic build 23edafa8). As-built
model in BACKUP.md "Better EMS — the EMS row rebuilt".
Deviations from this prep, all minor: composition evaluated
at the call (patients known then; the scan at deploy still
registers everyone in 50 m); treatment times are 5 s + injury
share of 15 s (8 s for the player) rather than a flat figure;
the scene slow zone's radius is 25 m (the INI gives the speed
only); a 3rd+ loaded patient vanishes at the doors when no
back seat is free (the tow-flow pattern). Awaiting his
hardware run.

Source: Better EMS 4.1b by PNWParksFan (filed in the library;
mined from its INI + EMSUnits.xml). This upgrades the Backup
**Services → EMS** row from "ambulance arrives, patient vanishes"
to a real medical response, on the shared service-vehicle pattern.

## Response composition

Ambulance always. **First responder (firetruck)** joins by rule
(his triggers, simplified): fire or explosion at the scene · the
call is an MVA · patients > 2 · the fire unit is much closer.
If the ambulance is on scene first with enough medics for all
patients, the first responder is cleared en route. A second EMS
call to the same scene escalates (sends what was held back).

## Patients and treatment

- Patients = injured or downed peds within **50 m** of the scene
  point (his PatientRadius), found once at arrival, registered
  like every other scene entity.
- Two medics per ambulance (paramedic models from EMSUnits data):
  exit → go to a patient each → treatment sequence (kneel/treat,
  seconds per patient, worse injuries longer) → outcome:
  **stabilized** → loaded into the ambulance → hospital run ·
  **unsavable** (dead on arrival class) → left for the coroner
  service (and its autopsy report, PR B7).
- **The player is a patient too**: below 90% health, medics treat
  you — health restored, armor back to max (his defaults). This
  is the counterweight to the Deadly Weapons model: DW makes you
  fragile, EMS is how you survive the shift.

## Driving model (his numbers)

Road-class speeds: normal 18 · highway 30 · dirt 12 · **near
scene 8** inside 60 m · a **scene slow zone (6)** around the
scene while units work (TM speed-zone tech) · hospital run 18 ·
return 10. Parking = the tow/transport pattern (offset stop,
never in the player's door). Lights off once clear of the scene;
despawn at 200 m like every service.

## Hospitals + incident report

Hospital table (Mount Zonah, Pillbox Hill, Sandy Shores, Paleto
Bay — nearest wins; coords pinned from map data at build). On
completion, an **incident report** card: patients treated /
transported / deceased — and it writes to Records, so a callout's
aftermath follows its paperwork.

## Calls in

Backup menu Services page (manual) · post-scene suggestion —
after a callout/pursuit ends with casualties, the Dispatch status
row suggests EMS (same doctrine as auto-dispatch: suggested,
never forced).

## Rejected from the pack

Impatient mode and the warp-closer keys (teleports — same class
as FastDispatch) · scanner audio (the audio hold) · blocking the
game's ambient dispatch (we don't fight the engine's own
ambulances; ours is an on-request service).
