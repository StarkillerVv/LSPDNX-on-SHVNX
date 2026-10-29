# Changelog

All notable changes to LSPDNX, per release.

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
