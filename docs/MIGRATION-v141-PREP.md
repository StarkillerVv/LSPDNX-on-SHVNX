# Migration prep — ScriptHookV-NX v1.2 → v1.4.1 (prepared 2026-10-24)

Status: PREPARED, not installed. Nothing on the SD or in the real SDK clone
has been changed yet. StarkillerVv's go starts it.

## What was verified in preparation

- SDK repo pulled to v1.4.1 HEAD `31ec6ad` (2026-10-23) in a scratch copy
  (`~/workspace/shvnx-141/clone-new`). The real clone
  (`~/workspace/ScriptHookV-NX`, still at the 2026-10-16 commit) is untouched;
  it gets updated as part of the migration itself.
- Game bindings profile (`targets/6e3e9b3a…/bindings.hpp`) is byte-identical
  old vs new — the DLS fingerprint audit target did not move.
- natives.h: 8,540 inline natives in old clone, new clone and the v1.4.1 zip.
  Only changes: the settings-path comment (now `settings/<plugin-id>/<file>`)
  and a new `#include "extensions.h"` (the optional extension ABI).
- Baseline reproduce: LSPDNX built in a scratch tree against the OLD SDK
  reproduces the shipped build exactly — 831,488 B, SHA256 `ddcc9c8c…`,
  post-checks PASS. The build environment is faithful.
- Migration candidate: same source, built against the v1.4.1 SDK —
  835,584 B, SHA256 `ec06c88c3364864961a3d7ba5f09370bd0f4ece528c1ce60c9255547027e2681`,
  ModuleId `9dea8844…`, fingerprint audit 5/5, signature audit PASS,
  post-checks PASS. Text and rodata segment sizes are identical to the
  current build; the +4 KiB is one page in the data segment from the new
  SDK headers. **No LSPDNX source changes in this migration.**
- Runtime package contents: `atmosphere/` contains exactly two files —
  `exefs/subsdk5` (the v1.3 binary, SHA256 `850f35c1…`) and `exefs/main.npdm`.
  No `switch/` payload, so copying it cannot overwrite plugins, bindings,
  runtime.ini or settings.

## The one real unknown

Settings layout. The v1.3+ runtime moves each plugin's files from
`settings/<plugin-id>-<file>` to `settings/<plugin-id>/<file>`, migrating
automatically on access. LSPDNX (plugin id `lspdnx`) reads/writes 11
settings files, including the hand-placed DLS XMLs (`lspdnx-dls-*.xml`,
`lspdnx-Livelights-*.xml` at the settings root today). They are exactly the
"previous prefixed filenames" the migration targets, but the behaviour on
this specific file set is unproven until the first boot — hence backup
first, and the Config-cycle check early in the verification below.

## SD steps (in order)

1. Close GTA. Back up from the SD:
   - `atmosphere/contents/0100b00b51230000/exefs/subsdk5`
   - `atmosphere/contents/0100b00b51230000/exefs/main.npdm`
   - the whole `switch/gtav-scripthook/settings/` folder
2. From the v1.4.1 runtime zip, run **Install-SD-Access.cmd** first. It
   patches the EXISTING main.npdm in place (adds only the SdCard permission
   to both masks, backs up the original, preserves everything else; if SD
   access is already enabled it leaves the file intact).
   Do NOT copy the package's stock main.npdm over yours — that npdm is
   shared with the MEGATARD menu and Self Radio and may carry custom
   changes.
3. Copy only `subsdk5` from the package into
   `atmosphere/contents/0100b00b51230000/exefs/`. Verify the SD copy hashes
   to `850f35c15ac093267e9258ce9f0c555e6dd3e693218426a56c62348886f51880`.
4. Replace the LSPDNX plugin NRO with the migration build `ec06c88c…`.
   Every other plugin stays as-is (ABI 1 — Livelights, Steadybar and the
   rest load unchanged; they are rebuilt against the new SDK only if/when
   directed).
5. Keep everything else: plugins, `.snb` bindings, runtime.ini if present,
   settings exactly as they are.

## First-boot verification (in order)

1. Boot GTA → Story Mode. LSPDNX self-test must read **passed=8**
   (selftest.txt — note the new location below).
2. Settings migration: `switch/gtav-scripthook/settings/` should now
   contain an `lspdnx/` folder holding the migrated files. From this boot
   on, pull stations.txt / selftest.txt from `settings/lspdnx/`.
3. Persistence spot-check: go on duty — the locker must offer your saved
   Last Duty as before (duty snapshot + char/face stores intact).
4. DLS Config cycle on police3: Embedded → SD → Extra 1–4 →
   Livelights 1–2 → Embedded. This proves the migrated XMLs still read
   from the new folder.
5. After that, the pending consolidated retest sheet applies to this
   build unchanged (identical code — doors / offer card / ped menu parts
   carry over as-is).

## Rollback

Restore the three backups (subsdk5, main.npdm, settings folder) and the
current `ddcc9c8c…` NRO. Restoring the settings backup matters: once the
new runtime has migrated files into `settings/lspdnx/`, the old runtime
only sees the flat names.

## Not in this migration

- No adoption of the v1.3 extension ABI (enumeration, PNG textures, HUD
  callbacks) — optional, separate decision.
- No LSPDNX source changes; FEATURES.md stays pinned to `ddcc9c8c…` until
  this build is installed and verified.
