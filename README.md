# LSPDNX

> [!WARNING]
> **Playable, but unfinished.** LSPDNX works and can be played today,
> but it is **not a finished mod**: expect bugs, rough edges and
> occasional crashes. Development has slowed down, so it is released
> publicly as-is — for the community to play, report issues on and
> build upon. Keep a backup of your save and play at your own risk.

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
  release package adds the siren audio loader (subsdk6) and its
  tone-pack DLC. SirenEditor, the companion siren editor, is a
  separate download on the release page
- **Status:** playable but unfinished; development slowed — see the
  [latest release](https://github.com/StarkillerVv/LSPDNX-on-SHVNX/releases/latest)
  for the current build
- **Repository:** public, single author — see [Credits](#credits) and
  the [AI disclaimer](#ai-disclaimer) at the bottom of this page

## About

LSPDNX is built from scratch in C++, modelled on the architecture of
**LSPDFR 0.4.9** and the best PC LSPDFR plugins (see
[CREDITS.md](CREDITS.md)). Nothing from the PC mods runs here — their
systems were studied and built natively against the Switch build's own
native table and ScriptHookV-NX's plugin ABI, inside one cooperative
tick in one resident NRO.

## Known bugs

The honest list for the current build — see the banner at the top:

- **Occasional crash when arriving at a callout.** The fault sits in
  the game's own render thread (register CR-03), not in LSPDNX code;
  it is narrowed to what draws while a callout is active and is
  still under investigation.
- **Much of the current build is source-reviewed, not yet
  hardware-verified.** The post-v0.8 feature stack has not had its
  full on-Switch acceptance pass, so individual features may
  misbehave in ways desk review cannot see. Reports with details
  help most.
- **Long sessions can run out of map blips.** Blip handles the game
  retires are not recycled within a session (register L-02), so
  after many hours of play new markers may stop appearing until
  you restart the game.
- **A rare wrong-person case is unresolved.** When the game recycles
  a ped handle mid-interaction, an action can in principle land on
  the wrong person (register CC-F9, held). It has never been
  deliberately reproduced; treat unexpected interaction targets
  with suspicion.
- **AI police cars mirror your light pattern.** Backup and other AI
  cars that share your siren setting show the same DLS pattern you
  run (register G-07) — a property of the engine route, not a
  setting you can change per car.
- **SirenEditor's Save to LSPDNX is untested on hardware.** The
  bridge is built on both sides, but its first live save with both
  plugins loaded on a Switch has not been run yet — keep the manual
  file-copy route as your fallback.
- **Records do not carry over to v0.9.6.** The records store was
  rebuilt (it now holds up to 360 people); the first boot of the
  new build starts it clean. Personas, citations and court cases
  from older builds are not migrated.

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
  on + stage cycle, hold for off; tri-state mute,
  brightness 0–1000, steady sets and the Breathe hold — with 14
  embedded per-car defaults and SD-card overrides, authored in the
  bundled SirenEditor
- **Traffic stops** — pullover by horn/siren, only while your siren
  is sounding (engaged and not muted — a muted siren never starts
  a stop), the Traffic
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
  spec) and ALPR plate scanning with flag weights, sharing one radius;
  both start off on a fresh boot — enable them on the Tools page
- **Traffic Manager** — scene building, road closures, per-prop speed
  zones, and DUI checkpoints with their own detain/release flow
- **DoorLock** — the single door-state authority: doors unlocked by
  default, your toggles win and persist
- **Dispatch & Callouts** — dispatch offers on the game's own feed card
  with real A/B button glyphs, 94 playable callouts across 8 archetypes
  (including all 14 Tier 2 chase callouts), 48 more listed locked, and
  a 142-row Callout Manager to force-start any playable call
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

### Menus

| Input | Action |
| --- | --- |
| <img src="docs/images/buttons/l.png" width="30" alt="L"> + <img src="docs/images/buttons/dpad_up.png" width="30" alt="D-pad Up"> | Main menu (Scene · Tools · Dispatch) |
| <img src="docs/images/buttons/l.png" width="30" alt="L"> + <img src="docs/images/buttons/dpad_right.png" width="30" alt="D-pad Right"> | Backup menu |
| <img src="docs/images/buttons/l.png" width="30" alt="L"> + <img src="docs/images/buttons/dpad_left.png" width="30" alt="D-pad Left"> (during a stop) | Pullover menu |
| <img src="docs/images/buttons/dpad_up.png" width="30" alt="D-pad Up"> (on duty) | CompuTeLink computer |

### At a person or a vehicle

| Input | Action |
| --- | --- |
| <img src="docs/images/buttons/dpad_right.png" width="30" alt="D-pad Right"> at a station duty point | Open the Police Locker / go on or off duty |
| <img src="docs/images/buttons/dpad_right.png" width="30" alt="D-pad Right"> at a ped | Ped menu — Stop The Ped (speak, detain, frisk, custody…) |
| <img src="docs/images/buttons/dpad_right.png" width="30" alt="D-pad Right"> at the driver's window | Traffic Stop menu |
| <img src="docs/images/buttons/dpad_right.png" width="30" alt="D-pad Right"> + <img src="docs/images/buttons/a.png" width="30" alt="A"> (by a vehicle) | Vehicle menu — tow, insurance, compartments, search |
| <img src="docs/images/buttons/dpad_right.png" width="30" alt="D-pad Right"> (while sprinting at a fleeing ped) | Tackle |

### Callouts

| Input | Action |
| --- | --- |
| <img src="docs/images/buttons/a.png" width="30" alt="A"> / <img src="docs/images/buttons/b.png" width="30" alt="B"> on a dispatch card | Accept / refuse a callout |

### Siren and tones (in a patrol car)

| Input | Action |
| --- | --- |
| Tap <img src="docs/images/buttons/dpad_left.png" width="30" alt="D-pad Left"> | Siren on / cycle stage |
| Hold <img src="docs/images/buttons/dpad_left.png" width="30" alt="D-pad Left"> | Siren off |
| Hold <img src="docs/images/buttons/dpad_down.png" width="30" alt="D-pad Down"> | Mute toggle |
| Tap <img src="docs/images/buttons/dpad_down.png" width="30" alt="D-pad Down"> | Cycle tone (Wail → Wail 2 → Yelp → Yelp 2 → Priority) |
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
- **Phase 8 — Hardening** ✅. The `main.cpp` split into 15
  units, the dependency-graph campaign (every gate byte-identical to
  the shipped baseline), and the deep gameplay audit (G-01 → G-14),
  closed at source level on 2026-10-30. Its output, the frozen
  candidate `9a992f69`, is preserved as the last G-audited snapshot;
  it was never promoted as-is — the line continued through v0.9.3
  to the v0.9.4 release. Current work is the PC-parity fix queue:
  the pursuit, custody and traffic gaps ranked against LSPDFR 0.4.9
  and its addon set — shipped as **v0.9.5** with the callout-behaviour
  fixes 1–14, and as **v0.9.6** with the post-audit fix chains
  (pursuits, stops, custody), the whole-mod blip rework, the FIB
  siren-index fix, the white-lamp colour rule, the tone-mute fix and
  the Tools page rework.

## Repository structure

| Directory | Responsibility |
| --- | --- |
| `src/` | The plugin source — one translation unit per system (core, duty, DLS lighting, pullover, ped menus, custody, records & CompuTeLink, callouts, backup & pursuit, traffic manager, DoorLock, megaphone, button glyphs, menu, boot self-test) plus the generated table headers |
| `src/parked/` | Parked systems, preserved but not built (the EUP locker) |
| `tools/` | The ten Python generators that produce the `src/*_tables.h` data tables, and the host test suite |
| `docs/` | The working record, filed by kind: `audits/`, `reports/`, `design/`, `testing/`, `specs/` — indexed in [docs/README.md](docs/README.md) |
| `docs/images/` | README art (the button glyph chips) |
| `docs/final-configs/` | The shipped DLS configuration XMLs |

Root files: `build.sh` (full build) and `build-inc.sh` /
`build-inc.py` (incremental build); `FEATURES.md` (the feature
list, pinned per verified build); `CHANGELOG.md`; `CREDITS.md`
(every creator this project builds on); `LICENSE`.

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

> ⚠️ **Do not use LSPDNX while playing through story mode.** It is
> built for free-roam patrol play on a completed (or disposable)
> save: going on duty takes over your character, vehicle and
> wanted state, and its systems assume a sandbox session. Finish
> the story first — or keep a separate save for LSPDNX — before
> installing.

The easy way is the release's **full package**
(`LSPDNX-v0.9.6-full.zip` on the v0.9.6 release page): extract it and
merge the `atmosphere/` and `switch/` folders onto the root of the
SD card. It contains the LSPDNX plugin, the glyphs and the siren
pack below, laid out in place. (SirenEditor is not in the package —
grab `sireneditor.nro` from the same release page if you want it.)

**Performance:** you'll get better performance with the minimum
required DLC list in `update/switch/dlcpacks` — `mpbiker` ·
`mpheist` · `mpchristmas2` · `mppatchesng` · `patchday1ng` ·
`patchday2bng` · `patchday2ng` · `patchday3ng` — plus `patchday6ng`,
which LSPDNX's siren pack needs. Every extra pack beyond that list
costs streaming and memory headroom on the Switch. You don't have
to delete the others: rename a pack's folder with `.off` added —
`patchday4ng.off`, say — and the game won't load it; take the
suffix back off to bring it back.

1. Install ScriptHookV-NX on the Switch first (its own instructions)
   — LSPDNX and SirenEditor are plugins for it.
2. The plugins go in `switch/gtav-scripthook/plugins/`:
   `lspdnx.nro` (in the package), and `sireneditor.nro` (its own
   asset on the release page) for the siren editor.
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
   optional per-car DLS configs go in LSPDNX's own settings folder,
   `switch/gtav-scripthook/settings/lspdnx/`, named exactly
   `dls-<model>.xml` (e.g. `dls-police.xml`) — they override the
   embedded defaults. With both plugins loaded, SirenEditor can
   also save straight into LSPDNX from its Config page (**Save to
   LSPDNX**) — it writes the `dls-<model>.xml` files for the
   config's setting itself, asks before overwriting an existing
   one, and keeps the replaced file as `dls-<model>.xml.bak`.
   The manual route stays as the fallback: SirenEditor's exports
   live in its own folder, `settings/SirenEditor/`; copy the file
   over and rename it to that form.

## Uninstall

Delete what the package added — nothing else on the card is
touched:

1. `switch/gtav-scripthook/plugins/lspdnx.nro` and
   `switch/gtav-scripthook/plugins/sireneditor.nro`
2. `switch/gtav-scripthook/assets/lspdnx/` (the button glyphs)
3. `atmosphere/contents/0100b00b51230000/exefs/subsdk6` — the siren
   audio module. ⚠ If you had your own module in the subsdk6 slot
   before installing, put *that* file back now; deleting this one
   leaves the slot empty, it does not restore yours.
4. `atmosphere/contents/0100b00b51230000/romfs/update/switch/dlcpacks/patchday6ng/`
   (the Sapphire tone pack)

Your records are **not** removed with the plugins: LSPDNX's
settings, personas and court records live in
`switch/gtav-scripthook/settings/lspdnx/` — including any
`dls-<model>.xml.bak` backups the SirenEditor bridge kept there.
Delete that folder too
for a completely clean removal, or keep it — a later reinstall
picks everything back up. Your game save is never touched either
way.

SirenEditor keeps its own settings and log in
`switch/gtav-scripthook/settings/SirenEditor/` — delete that folder
too if you want the editor's saved configs gone. The siren loader
also keeps a log folder, `siren-subsdk6/`, at the card root —
delete it as well for a completely clean removal.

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

This is a single-author project, public since 2026-12-02. Bug
reports from players with a Switch, the port and ScriptHookV-NX
installed are welcome as GitHub issues.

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
