# Changelog

All notable changes to LSPDNX, per release.

<!-- Convention (StarkillerVv, 2026-10-29): welcome-screen version
badge changes are never listed as changelog entries. -->

## v0.9.2 — 2026-10-29

The accumulated line since v0.9.1, under the new version designation.

- Welcome-screen version badge now reads `v0.9.2`
  (`kWelcomeVersion`, `src/core.cpp` only — the chrome-blue chip is
  unchanged). Build report: `docs/V092-BADGE-REPORT.md`.
- **Custody — Transport Options 1+2.** Escorted handoff: the
  transport driver walks each prisoner to the vehicle (grab, walk to
  a rear door point, shipped enter/warp/confirm ladder), with a
  progress sampler and a silent per-prisoner fallback to the direct
  load if the escort stalls. Prison bus: at 2 or more prisoners a
  prison bus is dispatched from the nearest bus station (Paleto Bay
  or LSIA) instead of the van — seat count read from the vehicle
  itself at first spawn, per-passenger booking on delivery, whole-job
  cancel. Report: `docs/TRANSPORT-OPTIONS12-REPORT.md`.
- **Tier 3 callouts — all 9 startable.** Traffic Stop Backup,
  Traffic Stop Backup 2, Traffic Stop Backup 3, Traffic Stop Backup
  Required, K9 Backup Required, Prison Transport, Ambulance Escort,
  Injured Cop and Officer Shootout are real callouts now, each
  dispatching its own package of Backup units anchored at the scene.
  Report: `docs/TIER3-CALLOUTS-REPORT.md`.
- **Tier 4 choreography — Build 1.** The scene Director (beat sheets
  as data, run on the scene tick, with per-beat timeouts and an
  interruption contract) plus the first two sheets: **Hostage
  Situation** (grade 2 — true synchronized-scene interlock, with
  grade-1 fallback twins) and **Drug Transaction** (grade 1 — its
  clip census found no synchronized exchange in the game, so the
  twins are the sheet). The other 48 Tier 4 callouts remain locked
  for later batches. Report: `docs/TIER4-CHOREOGRAPHY-REPORT.md`;
  design: `docs/CHOREOGRAPHY-PREP.md`.
- **Dispatch card background.** The callout offer card — and the two
  Code 4 cards, which share its post — now posts with a dark-blue
  background (`HUD_COLOUR_MENU_BLUE_EXTRA_DARK`); icon, title,
  lines, keybind glyphs and lifetime are identical. Report:
  `docs/DISPATCH-CARD-REPORT.md`; semantics:
  `docs/DISPATCH-CARD-SEMANTICS.md`.
- **ID card.** Asking for ID at a stop now also posts LSPDFR's
  STATE ISSUED IDENTIFICATION card on the genuine handover —
  `char_multiplayer` icon, the persona's name as subtitle and blue
  body line, and the gender / born line under it, from the persona
  the records system already carries. Report:
  `docs/ID-CARD-REPORT.md`.

Build: 966,656 B, SHA-256
`b599a078416435b142e9d2d86ec9a02a2d3f9cbd931c274e87bbc83a6352fa2b`,
ModuleId `112afc0ec2562bde93af48f27cf91a4dea907489`.

Status: pre-release. Built and gated (audits 5/5, signature PASS,
post-checks PASS, boot self-test census 172); the source in this
repository reproduces this exact NRO byte-for-byte. Features are
hardware-verified up to the `71984a4b` pin (v0.9); everything
accumulated since — this release included — awaits StarkillerVv's
source reviews and the consolidated Switch pass. Branches that
cannot be deliberately staged stay NOT FORCED: untested, never
counted as passed.

## v0.9.1 — 2026-10-29

Welcome-screen version badge.

- The welcome screen (the mod's home page at launch) now shows the
  version as a chrome-blue badge chip under the "Welcome to LSPDNX"
  hero — band blue (32,98,170) with the light-blue (140,200,255)
  hairline, version centred in white — replacing the old small dim
  "v0.1 Preview" line.
- Version designation: `kWelcomeVersion` is now `v0.9.1`.

Nothing else changes: this build is v0.9 plus the badge
(`src/core.cpp` only). Build report:
`docs/V091-WELCOME-BADGE-REPORT.md`.

Build: 937,984 B, SHA-256
`2a8411bbfb4a2f1231252d9728b8fd8b1c50e7070e6e5e740b25a41def80bcd5`,
ModuleId `594febce36d9e44aac7440d16bba1da4e30d60e9`. Same size as
v0.9 — verify the SHA-256, not the size.

Status: built and source-verified (audits 5/5, post-checks PASS,
self-test census unchanged at 169). The only hardware check is
visual — boot and confirm the blue v0.9.1 badge under the title.
Like v0.9, this release precedes the consolidated hardware pass for
the accumulated changes since `71984a4b`.

## v0.9 — 2026-10-29

First release. The complete mod: station-gated duty (16 agencies, 30
loadouts, 11 stations) with civilian snapshot/restore, Police Locker
and Vehicle Selector, DLS lighting on stock cars, traffic stops and
Stop The Ped interaction, Speed Radar and ALPR, custody and station
booking, the CompuTeLink computer with citations and court, Traffic
Manager and DUI checkpoints, DoorLock, 83 playable callouts plus 14
Tier 2 chase callouts, backup and services, auto-panic, pursuits, and
journaled persistence throughout.

Build: 937,984 B, SHA-256
`9a992f69df794c474da83b3b0cbc8df7b6e704c837e2afc1943ebe759af1effe`,
ModuleId `051439fe02d60db30fda7b1d6aeee2d4e056904a`.

Status at release: built and source-reviewed (deep gameplay audit
G-01 to G-14 closed at source level); the feature set is
hardware-verified on Switch up to `71984a4b` (the build FEATURES.md
is pinned to), and the accumulated changes since that pin await the
consolidated hardware pass.

## v0.8 — 2026-10-25 (released 2026-10-29)

Build `71984a4b` — the build FEATURES.md is pinned to, released
retroactively so the release history is complete before v0.9.

- The complete phase-built feature set (duty/locker, DLS, traffic
  stops, custody, CompuTeLink and court, Traffic Manager, DUI
  checkpoints, DoorLock, callouts, backup, EMS, auto-panic,
  pursuits).
- The `main.cpp` split into 15 units — pure code motion, self-test
  counts identical.
- The duplicated-table fix: one definition per table
  (1,019,904 B → 921,600 B); all ten generators emit the
  single-copy form.

Build: 921,600 B, SHA-256
`71984a4bb6e444b034ef85d4d8c990c89fb38b8e15c6911caa3817134c1aa45c`,
ModuleId `3220d858e638f4b60eac43175640479922ced22b`.
Source: the `release/v0.8` branch snapshot (tag `v0.8`), which
builds byte-identical to the shipped file.

Status: structure-only changes over the hardware-tested line in
FEATURES.md; this binary's own spot-check boot was folded into the
later consolidated hardware pass and is still outstanding.

## v0.7 — 2026-10-25 (released 2026-10-29)

Build `5fafac50` — the last build before the `main.cpp` split,
released retroactively.

- The complete phase-built feature set in a single 45,056-line
  `src/main.cpp`.
- Final change: the DLS stage 0–2 lag fix (station-log throttle,
  siren line on state change only, pin-block cache).

Build: 892,928 B, SHA-256
`5fafac50d8aa00b121711172e9e42185fe33d7c310aa2e6a00110020fc4a7e0d`,
ModuleId `a6d65a8d5ab0d54d8562210879509373ec69d503`.
Source: the `release/v0.7` branch snapshot (tag `v0.7`),
reconstructed from the split campaign's preserved pre-split
source and verified to build byte-identical to the shipped file.

Status: hardware-tested — StarkillerVv's "Lag fixed!" verdict,
2026-10-25.
