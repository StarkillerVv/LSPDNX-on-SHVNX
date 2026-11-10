# ELS-Way Siren Audio — Prep (2026-11-08)

## The decision (StarkillerVv, 2026-11-08)

More siren sound for LSPDNX goes **the ELS way**: per-vehicle authored
siren setups + a companion DLC carrying the audio banks + LSPDNX as
the controller, with the game itself playing every tone. Rejected:
the global replacement pack (one sound for everyone) and
SirenMastery-style plugin playback (an NRO has no audio path of its
own; the separate audio-probe thread is a different feature and is
unaffected by this decision).

## What ELS actually does on PC (researched 2026-11-08)

- A per-vehicle config file (VCF) declares the vehicle's lighting
  and siren setup.
- ELS installs **per-vehicle siren banks in the game's audio
  metadata**: for each vehicle, the standard siren modes (Wail,
  Yelp, Priority, Hi-Lo, manual, airhorn) are mapped to wave entries
  in `vehicles.awc`. Different vehicles can therefore carry
  completely different recordings per mode.
- The plugin drives the game's own siren state machine —
  engagement, tone advance, blip, horn — and stages lights and
  sound together. The tones are 100% game-played: positional,
  occluded, Doppler — because they ARE the game's siren.
- LSPDFR's layer is the same philosophy one level down: it owns no
  audio either, it flips the game's two flags (`IsSirenOn`,
  `IsSirenSilent`).

## Translation to LSPDNX on the Switch port

1. **Authored data.** His per-car DLS config gains the siren side:
   which bank the car uses (and per-stage tone choices — see
   forks). His standing principle applies: everything in the file,
   the engine interprets. SirenEditor authoring is a later step,
   not v1 scope.
2. **Companion DLC.** One dlcpack carrying: the AWC with the tone
   waves per bank; the audio-config entries mapping each bank's
   modes to those waves; vehicles.meta audio assignments for the
   fleet models. Ships beside LSPDNX, optional install — the PC
   arrangement (LSPDFR and siren content are separate downloads).
   Source recordings: the Modern Siren Pack library already on
   disk (814 WAVs, organized by unit and tone).
3. **LSPDNX control.** The Phase 4 stages already decide per stage
   whether the siren sounds (`mute=` legs, manual mute). The ELS
   layer adds *which tone*: a stage/situation names a mode, and
   manual tone control joins the key scheme (fork c). The native
   surface for all of this is verified present in the port's SDK
   index: `SET_VEHICLE_SIREN`, `IS_VEHICLE_SIREN_ON`,
   `IS_VEHICLE_SIREN_AUDIO_ON`, `SET_VEHICLE_HAS_MUTED_SIRENS`
   (the game's own mute — LSPDFR's `IsSirenSilent` equivalent),
   `TRIGGER_SIREN_AUDIO`, `BLIP_SIREN`, `USE_SIREN_AS_HORN`,
   `SET_SIREN_WITH_NO_DRIVER`, `OVERRIDE_VEH_HORN` (per-vehicle
   horn override by hash, at runtime).

## Gate questions — answer in order, before any build

- **G1 — Port AWC format.** The port's `RESIDENT.rpf`
  (`romfs/switch/audio/sfx/`, standard RPF7/OPEN) lists the same 16
  AWCs as PC, `vehicles.awc` included, but a full scan finds **zero**
  PC `ADAT` AWC signatures — the wave data was converted for the
  Switch. Extract the port's `vehicles.awc`, identify its actual
  format/codec, and prove we can author one. Everything else waits
  on this.
- **G2 — Audio config override by DLC.** The port's audio config
  lives in `romfs/switch/audio/audio_rel.rpf`. Can a DLC register
  new siren banks / override a vehicle's audio entry on this port,
  the way PC dlcpacks carry their own audio config?
- **G3 — Tone advance.** How does the game advance siren tones on
  this port (the vanilla key cycles them), and can a plugin drive
  the same advance (`TRIGGER_SIREN_AUDIO` semantics, re-engagement)?
  A hardware probe question.
- **G4 — The game's own mute.** If `SET_VEHICLE_HAS_MUTED_SIRENS`
  does what LSPDFR's `IsSirenSilent` does, check LSPDNX's current
  mute path against it. Check only — no redesign ordered.

## Forks for his word

a. **Siren data home:** a siren block inside the existing per-car
   DLS XML (one file per car, his current model) vs a separate
   per-car audio file.
b. **Default banks:** one bank per agency/fleet group (LSPD,
   sheriff, SAHP, ambulance, fire) vs one per vehicle model.
c. **Tone control keys:** his 2026-11-07 ruling reserved **tap
   D-pad Down** "for a future siren feature" — tone cycling is the
   natural tenant for that reserved slot. Confirm or reassign.

## Out of scope

Plugin-played audio of any kind; SirenEditor changes; any change to
the Phase 4 stage/mute behaviour beyond what the tone layer needs.
