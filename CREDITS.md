# Credits

LSPDNX is written and maintained by **StarkillerVv**.

It stands on the work of the creators below. LSPDNX is written from
scratch for the Nintendo Switch port of GTA V: the systems named
here were studied, decompiled for research, or used as design/content
references, and rebuilt inside a single ScriptHookV-NX plugin. Credit here
is attribution and thanks — it does not change any original author's
licence terms, which remain theirs.

## The platform — special thanks

**Geekmaxxer** ("Bap", MEGATARD) — without him none of this exists on
Switch:

- **ScriptHookV-NX** — the host framework, SDK, subsdk5 runtime and plugin
  ABI that LSPDNX is built on and runs inside.
  https://github.com/Geekmaxxer/ScriptHookV-NX
  Licensed under the ScriptHookV-NX Attribution License 1.0 (use, edit,
  redistribute and sell with visible attribution and a link to the
  original) — this credit, and the attribution in `README.md`, are given
  under that licence.
- **GTA5NX-MG-Menu SDK** (`Geekmaxxer/GTA5NX-MG-Menu`, GPL-2.0) — the
  source of the Switch native-header knowledge this project started with.

## Systems and their original creators

- **LSPDFR 0.4.9** — the LSPDFR team. LSPDNX's core architecture (duty,
  personas, traffic stops, pursuits, backup matrix, stations and loadout
  data) is modelled on the LSPDFR 0.4.9 decompilation.
- **BejoIjo** — Stop The Ped (ped interaction), Ultimate Backup (backup
  system), CompuLite (the in-car computer, recreated in LSPDNX as
  CompuTeLink), ALPRLite (plate scanning and flag weights), SpeedRadarLite
  (the Speed Radar spec), SimpleCallouts and AttemptedCrimeCallouts /
  ACCallouts (callout scenarios).
- **Albo1125 / Sparky** — Arrest Manager (custody and prisoner transport),
  Traffic Policer (ambient traffic offences, DUI checkpoints) and
  LSPDFR+ (court system, ticket flow, pursuit AI).
- **TheMaybeast & PNWParksFan** — DLS (Dynamic Lighting System) v2.0.0.2,
  LSPDNX's lighting system for stock cars.
- **PNWParksFan** — LiveLights (the siren-settings editor that became the
  Livelights authoring tool) and Better EMS (the EMS system).
- **Lt.Caine (Luxart)** — ELS (Emergency Lighting System) V1.05, LSPDNX's
  original lighting model; replaced by DLS in the shipped design, credited
  as the early reference.
- **BB** — ChillTrafficManager (the Traffic Manager scene builder) and
  ChillLSCallouts (callout pack).
- **NightYield** — TrafficBlock (per-prop speed zones in Traffic Manager).
- **Chzy** — ResponseBackup (the callout auto-dispatch model in Backup).
- **SuperPyroManiac** — Deadly Weapons (the automatic panic-backup system;
  its damage model is credited as a research reference).
- **Lucianboi** — CompuLite Charge and Citation Update (the penal-code
  charge and citation content used by Records & Court / CompuTeLink).
- **ArneM16** — DoorGateLock (design reference for DoorLock).
- **Alex_Ashfold** — EUP Law & Order and EUP Serve & Rescue (uniform
  content; the EUP locker work is parked, the credit stands).
- **Assorted Callouts** — callout scenario pack mined for LSPDNX's
  shipped Callouts.

## DLS config authors

Configs sourced, tested against the LSPDNX DLS parser, and shipped as
embedded Extras or defaults:

- **neversober81** — the nlspd DLS pack (LSPDNX Extra 1–3).
- **Oliver Raw** — Vanilla DLS Config (the stock police3 Interceptor
  config).
- **kyle** — basicxml (minimal config; also the parser torture test that
  exposed and helped fix two real parser defects).

## Audio

- **bakerxgooty** — the Whelen CenCom Sapphire siren tones
  (studio-recorded through a Federal Signal AS124 speaker), the
  tone set carried in the Sapphire pack (`patchday6ng`) that ships
  with the release: [Whelen Cencom Sapphire | FiveM Ready | Studio
  Recorded](https://www.lcpdfr.com/downloads/gta5mods/audio/22875-whelen-cencom-sapphire-fivem-ready-studio-recorded/)
  on LCPDFR.com.

## Art

- **Zacksly** — the "Switch Button Icons and Controls" pack
  (CC BY 3.0), the source of the button glyph art LSPDNX draws in
  its menus and on its welcome screen (White set, renamed flat into
  `assets/lspdnx/`).

## Tools and toolchain

- **dexyfex** — CodeWalker, whose RPF format work underpins the project's
  RPF and pack tooling.
- **5kY1iN3** — CarPack_Merge, used for the car-pack merges.
- **devkitPro** — the devkitA64 toolchain `build.sh` compiles with.
- **max** — Core3, the exlaunch module in the port's exefs, the working
  reference for module builds on this port.

## Studied references

- **sjaak327** — Simple Trainer for GTA V (decompiled as a trainer
  reference).
- **MAFINS** — MenyooSP / Menyoo (studied as a possible trainer base).

If you are a creator whose work LSPDNX uses and you are missing here,
that is an oversight, not a decision — open an issue and you will be added.
