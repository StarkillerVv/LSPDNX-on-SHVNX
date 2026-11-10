# LSPDNX

**An LSPDFR-style police roleplay mod for GTA V on Nintendo Switch.**

LSPDNX turns the Switch port of GTA V (title `0100b00b51230000`, build
2699) into a full patrol simulator: go on duty at a station, take a
loadout and a patrol car, run traffic stops, work callouts, book
prisoners, file citations that go to court, and call backup — all from
the controller, all in one plugin.

- **Platform:** Nintendo Switch · GTA V (GTA5NX port)
- **Host:** [ScriptHookV-NX](https://github.com/Geekmaxxer/ScriptHookV-NX)
  by Geekmaxxer — LSPDNX is a single freestanding C++17 AArch64 plugin
  (one `.nro` on the subsdk5 host) — no .NET/ASI components; the
  release package adds its companion SirenEditor plugin, the siren
  audio loader (subsdk6) and its tone-pack DLC
- **Status:** in active development — built and source-reviewed, with
  the latest accumulated build **not yet hardware-tested**; see
  [Project status](#project-status)
- **Repository:** private, single author — see [Credits](#credits) and
  the [AI disclaimer](#ai-disclaimer) at the bottom of this page

## About

LSPDNX is built from scratch in C++, modelled on the architecture of
**LSPDFR 0.4.9** and the best PC LSPDFR plugins (see
[CREDITS.md](CREDITS.md)). Nothing from the PC mods runs here — their
systems were studied and built natively against the Switch build's own
native table and ScriptHookV-NX's plugin ABI, inside one cooperative
tick in one resident NRO.

## Project status

**Built.** The plugin is complete through every development phase
below, including the hardening campaign. The source in this repository
builds to the current build, **v0.9.4** — candidate `666acac1`
(NRO 1,089,536 B, ModuleId `eaa9eab1`): it compiles clean and passes
the build's fingerprint (5/5) and signature audits and post-build
checks. On top of the v0.9.3 content it accumulates the Phase 4
lighting migration — the SirenEditor config format with declared
1-based stages, the tap/hold D-pad Left control scheme and 14
embedded per-car defaults — the Megaphone menu page, real button
glyphs on drawn surfaces, the siren engage/disengage and Breathe
hold fixes, the final siren sound model (the game's own tones; the
mod's tone layer was built, tested in source and removed again),
and the menu-gate and prompt-suppression fixes. This release also
bundles **SirenEditor** (see the release assets), the companion
siren-behaviour editor plugin.

**Hardware-tested.** Everything documented in
[FEATURES.md](FEATURES.md) up to its pinned build, `71984a4b`
(2026-10-25), is verified working on a real Switch — that pin is
deliberately kept at the last hardware-documented build, so a feature
marked ✅ there means it ran, not that it compiled.

**A note on the hardware-tested line.** Even at the pinned build
`71984a4b`, not every feature has been individually run on a Switch
on that exact build — the feature set was verified across the
hardware-tested builds leading up to it, and this build's own
spot-check is part of the pending consolidated pass below. So not
everything may work exactly as intended, including at the pin.

**Not tested yet.** Everything accumulated since `71984a4b` — the
self-test state fix, the persisted-data hardening, the G-series
audit fixes and the custody-booking fix (frozen as candidate
`9a992f69`), and all of the v0.9.2, v0.9.3 and v0.9.4 content
above — has **not** completed its run on hardware. Individual
pieces have been booted and reported on since (the Phase 4 line
boots and plays; gameplay fixes are still being worked through),
but cumulative hardware acceptance is HOLD and awaits the
consolidated Switch pass (the `9a992f69` checklist is in
`docs/testing/WEEKEND-ACCEPTANCE-SHEET.md`). Rare branches that cannot be
deliberately staged are recorded as NOT FORCED — untested, never
counted as passed.

## Features

- **Core & duty** — station-gated shifts at 11 stations for 16 agencies
  and 30 loadouts; your civilian character (model, outfit, face,
  weapons, vitals) is snapshotted before the shift and restored exactly
  when you go off duty, including recovery after an interrupted shift
- **Police Locker & Vehicle Selector** — get dressed and pick a patrol
  car at the station duty point
- **DLS lighting** — a real Dynamic Lighting System engine on stock
  cars, reading the SirenEditor config format: stages declared per
  car and truly 1-based, cars starting OFF, tap D-pad Left for siren
  on + stage cycle, hold for off; per-stage pullover, tri-state mute,
  brightness 0–1000, steady sets and the Breathe hold — with 14
  embedded per-car defaults and SD-card overrides, authored in the
  bundled SirenEditor
- **Traffic stops** — pullover by horn/siren on stages that allow it, the Traffic
  Stop menu at the driver's window (D-pad Right), the Pullover menu
  (LB + D-pad Left), Stop The Ped interactions with any approached ped,
  and a Vehicle menu for any approached car
- **Custody** — detain, grab/escort, seat, transport by van or yourself,
  and book prisoners at the station into their persistent record
- **Records & Court — CompuTeLink** — the in-car computer: ped and
  vehicle records, citations and charges from the full penal-code list,
  arrest reports, and a court docket that hears your cases over time;
  every record persists across sessions
- **Tools** — Speed Radar (per-vehicle capture, BejoIjo's SpeedRadarLite
  spec) and ALPR plate scanning with flag weights, sharing one radius
- **Traffic Manager** — scene building, road closures, per-prop speed
  zones, and DUI checkpoints with their own detain/release flow
- **DoorLock** — the single door-state authority: doors unlocked by
  default, your toggles win and persist
- **Dispatch & Callouts** — dispatch offers on the game's own feed card
  with real A/B button glyphs, 83 playable callouts across 8 archetypes
  plus 14 Tier 2 chase callouts, and a 142-row Callout Manager to
  force-start any playable call
- **Backup** — patrol, K9, SWAT, state, air support and a persistent
  partner, drawn from the 8 unit types × 6 regions matrix; EMS, fire
  and coroner services; automatic panic dispatch when you're shot
- **Pursuit** — fleeing-driver pursuits with phases, judged PITs and
  per-person evading charges filed to the record
- **Megaphone** — the last page of the main menu: eight spoken lines
  (pull over, warnings, clear the area, announce arrival) played
  through the game's own speech with megaphone treatment, on duty
- **Persistence everywhere** — personas, records, docket, duty state,
  settings and scenes are journaled A/B stores on the SD card, so a
  torn write never produces a half state

The full, line-by-line feature list with hardware status per item is in
[FEATURES.md](FEATURES.md).

## Controls

| Input | Action |
| --- | --- |
| <img src="docs/images/buttons/dpad_right.png" width="30" alt="D-pad Right"> at a station duty point | Open the Police Locker / go on or off duty |
| <img src="docs/images/buttons/l.png" width="30" alt="L"> + <img src="docs/images/buttons/dpad_up.png" width="30" alt="D-pad Up"> | Main menu (Scene · Tools · Dispatch) |
| <img src="docs/images/buttons/dpad_right.png" width="30" alt="D-pad Right"> at the driver's window | Traffic Stop menu |
| <img src="docs/images/buttons/l.png" width="30" alt="L"> + <img src="docs/images/buttons/dpad_left.png" width="30" alt="D-pad Left"> (during a stop) | Pullover menu |
| <img src="docs/images/buttons/dpad_right.png" width="30" alt="D-pad Right"> + <img src="docs/images/buttons/a.png" width="30" alt="A"> (by a vehicle) | Vehicle menu — tow, insurance, compartments, search |
| <img src="docs/images/buttons/dpad_right.png" width="30" alt="D-pad Right"> (while sprinting at a fleeing ped) | Tackle |
| <img src="docs/images/buttons/l.png" width="30" alt="L"> + <img src="docs/images/buttons/dpad_right.png" width="30" alt="D-pad Right"> | Backup menu |
| <img src="docs/images/buttons/a.png" width="30" alt="A"> / <img src="docs/images/buttons/b.png" width="30" alt="B"> on a dispatch card | Accept / refuse a callout |
| <img src="docs/images/buttons/dpad_up.png" width="30" alt="D-pad Up"> (on duty) | CompuTeLink computer |
| Tap <img src="docs/images/buttons/dpad_left.png" width="30" alt="D-pad Left"> (in a patrol car) | Siren on / cycle stage |
| Hold <img src="docs/images/buttons/dpad_left.png" width="30" alt="D-pad Left"> | Siren off |
| Hold <img src="docs/images/buttons/dpad_down.png" width="30" alt="D-pad Down"> | Mute toggle |
| Tap <img src="docs/images/buttons/dpad_down.png" width="30" alt="D-pad Down"> | Cycle tone (Wail → Yelp → Priority → Wail) |
| Tap <img src="docs/images/buttons/dpad_down.png" width="30" alt="D-pad Down"> (while muted) | Sound back on, at Wail |

<sub>Button art: Zacksly's Switch Button Icons (CC BY 3.0) — see
[CREDITS.md](CREDITS.md). The same glyphs ship in the release
package and are what the mod itself draws in game.</sub>

Every other menu is context-anchored — Stop The Ped, Vehicle, Custody,
Callout — and closes when its context ends. While any LSPDNX menu is
open, the game never sees the bumpers, D-pad, A or B.

## Development phases

- **Phase 0 — Foundation** ✅ hardware-proven 2026-10-17. One plugin,
  an internal subsystem bus (custom natives + a polled event journal),
  agency/station data (16 agencies, 11 stations), the persona store,
  journaled persistence and a boot self-test.
- **Phase 1 — Core & Duty** ✅ hardware-verified. Station-gated duty,
  the civilian snapshot/restore, loadouts and the duty menu.
- **Phase 2 — Lighting** ✅ fleet-tested 16/16. Started as an ELS
  design, replaced by the real DLS memory-route engine on stock cars
  (ELS was dropped entirely on 2026-10-17).
- **Phase 3 — Traffic & Interaction** ✅ built on the Phase 1/2 stack.
  Pullovers, traffic-stop and Stop The Ped interaction, Speed Radar
  and ALPR.
- **Phase 4 — Custody, Records & Court** ✅. Arrest/escort/transport/
  booking, and CompuTeLink with citations, charges and the court loop.
- **Phase 5 — Callouts** ✅. The dispatch-offer lifecycle and the
  merged callout pool (Simple/AC/Assorted/ChillLS and more), tiered
  from everyday calls to chase callouts.
- **Phase 6 — Backup & Pursuit** ✅. The region/agency backup matrix,
  partner, services, auto-panic, and the pursuit system.
- **Phase 7 — World systems** ✅. Traffic Manager scenes and DUI
  checkpoints, DoorLock, Better EMS, welcome screen and menu chrome.
- **Phase 8 — Hardening (current)** 🔧. The `main.cpp` split into 15
  units, the dependency-graph campaign (every gate byte-identical to
  the shipped baseline), and the deep gameplay audit (G-01 → G-14)
  closed at source level. Output: the frozen candidate `9a992f69`,
  awaiting the consolidated Switch pass that promotes it.

## Repository layout

```
src/       the plugin source (core, duty, dls, dls_mem, pullover,
           ped_menus, custody, records_computelink, callouts,
           backup_pursuit, traffic_manager, doorlock, tools,
           selftest, menu) plus the table headers the tools generate
tools/     the ten Python generators that produce src/*_tables.h
docs/      design preps, audits, fix reports and test sheets
build.sh   full build · build-inc.sh / build-inc.py  incremental build
FEATURES.md  the feature list, pinned per verified build
CREDITS.md   every creator this project builds on
```

## Building

Requirements:

- devkitPro **devkitA64** (the 2024-08-27 toolchain the builds are
  verified with)
- A clone of **ScriptHookV-NX** (SDK v1.4.1; plugin ABI 1)
- The GTA5NX game ELF, for `build.sh`'s fingerprint audits, which check
  the DLS memory tables against both Bap's SDK profile and the game
  binary before anything compiles

```sh
./build.sh        # -> build/lspdnx.nro, SDK post-checks included
```

`build.sh` stamps the NRO's ModuleId from the file hash — a zero
ModuleId makes every plugin after the first fail to load on this host.
Paths are taken from the `DEVKITPRO` and `SHVNX` environment variables.

## Installation

The easy way is the release's **full package**
(`LSPDNX-v0.9.4-full.zip` on the v0.9.4 release page): extract it and
merge the `atmosphere/` and `switch/` folders onto the root of the
SD card. It contains everything below, laid out in place.

1. Install ScriptHookV-NX on the Switch first (its own instructions)
   — LSPDNX and SirenEditor are plugins for it.
2. The plugins go in `switch/gtav-scripthook/plugins/`:
   `lspdnx.nro`, and `sireneditor.nro` for the siren editor.
3. The button glyphs go in `switch/gtav-scripthook/assets/lspdnx/`
   (14 PNGs). Without them the menus still work; the glyph slots
   just stay empty.
4. The siren sounds are a matched pair — install both:
   `atmosphere/contents/0100b00b51230000/exefs/subsdk6` (the audio
   loader module) and
   `atmosphere/contents/0100b00b51230000/romfs/update/switch/dlcpacks/patchday6ng/dlc.rpf`
   (the Sapphire tone pack). ⚠ The module takes the **subsdk6
   slot** and replaces whatever sits there; removing it later does
   not restore the old module, so keep a copy of yours if you use
   that slot.
5. Launch GTA V. LSPDNX keeps its settings and records in
   `switch/gtav-scripthook/settings/`, namespaced per plugin;
   optional per-car DLS configs (`dls-<model>.xml`) go in the
   SirenEditor/LSPDNX settings folder and override the embedded
   defaults.

## Documentation

- [FEATURES.md](FEATURES.md) — what the current build does, item by item
- [CHANGELOG.md](CHANGELOG.md) — what changed in each release
- [CREDITS.md](CREDITS.md) — attribution for every creator and tool
- [docs/README.md](docs/README.md) — the documentation index:
  every document is filed in one of five category folders
  (`audits/`, `testing/`, `specs/`, `design/`, `reports/`), with
  the essentials listed first

## Not in this build yet

- Tier 4 choreography beyond Build 1 — the Director and its first
  two beat sheets are in; the remaining sheets are still to come
- The Deadly Weapons damage model (research-gated; its Auto-Panic half
  is in) and dispatch scanner audio — the polish tail
- The EUP locker / freemode duty character and the police DLC packs —
  parked, code and catalogues preserved

## Contributing

This is a private, single-author project and is not accepting
contributions. Bug reports from testers with a Switch, the port and
ScriptHookV-NX installed are welcome through the author.

## Licence

LSPDNX is released under the **LSPDNX Attribution License 1.0** —
see [LICENSE](LICENSE). In short: you may use, copy, modify,
publish, distribute, sublicense and sell copies, including modified
and compiled versions; anyone distributing it publicly must visibly
credit LSPDNX and its original source, keep the licence attached,
and must not imply the author's endorsement. Third-party works
LSPDNX builds on keep their own licences; see
[CREDITS.md](CREDITS.md), in particular ScriptHookV-NX (Attribution
License 1.0) and the MG-Menu SDK (GPL-2.0).

## Credits

**Built on ScriptHookV-NX by Geekmaxxer** ("Bap", MEGATARD) — the host
framework, SDK and runtime this mod runs on. LSPDNX would not exist on
Switch without his work.

> Based on ScriptHookV-NX by MEGATARD (@Geekmaxver).
> Original source: https://github.com/Geekmaxxer/ScriptHookV-NX

(ScriptHookV-NX Attribution License 1.0.)

Full credits for every creator whose plugins, configs and tools LSPDNX
builds on — BejoIjo, Albo1125/Sparky, TheMaybeast, PNWParksFan and many
more — are in [CREDITS.md](CREDITS.md).

## AI disclaimer

This project was made with **Muse on Android**. No line of code in
this repository has been written by hand — every line was written by
AI (Muse), directed, reviewed and hardware-tested by StarkillerVv.
