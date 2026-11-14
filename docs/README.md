# Documentation index

Every project document lives in one of the five category folders
below — nothing is filed loose in `docs/`. New documents go into
the category that matches what they are, using the naming
conventions at the bottom of this page.

## The essentials

Start with these; the rest is the working record behind them.

- [Weekend acceptance sheet](testing/WEEKEND-ACCEPTANCE-SHEET.md) —
  the consolidated hardware pass for the accumulated builds
- [Phase 4 migration report](reports/PHASE4-MIGRATION-REPORT.md) —
  the SirenEditor config format, the new siren controls and the
  14 embedded defaults, as shipped in v0.9.4 (prep:
  [design/PHASE4-NEW-DLS-MIGRATION-PREP.md](design/PHASE4-NEW-DLS-MIGRATION-PREP.md))
- [SirenEditor bridge report](reports/SIRENEDITOR-BRIDGE-REPORT.md) —
  Save to LSPDNX between the two plugins (protocol v1.1: overwrite
  ask + `.bak` backups); contract:
  [amendment 1](specs/SIRENEDITOR-BRIDGE-AMENDMENT-1.md), and the
  hardware sheet is [SE-F03](testing/SE-F03-78d7569f-CONSOLIDATED.md)
- [Menu gate and prompts report](reports/MENU-GATE-AND-PROMPTS-REPORT.md) —
  menu-open input gating and the D-pad Down prompt suppression
- [Consolidated gameplay audit](audits/AUDIT-CONSOLIDATED.md) —
  the deep audit (G-01 to G-14) in one document
- [Tables](specs/TABLES.md) — the source structure: which file
  owns which generated table
- [Storage layout](specs/STORAGE-LAYOUT.md) — the settings and
  records formats on the SD card
- [Stage 1 Stanier spec](specs/STAGE1-STANIER-SPEC.md) and
  [Livelights stage prep](specs/LIVELIGHTS-STAGE-PREP.md) — the
  declared DLS lighting model
- [SHVNX v1.4.1 migration prep](design/MIGRATION-v141-PREP.md) —
  the prepared, not yet installed, SDK migration

## Categories

- **audits/** — audits and their fix campaigns: the `AUDIT-*`
  series, the gameplay audit's `G01`–`G14` reports and
  investigations, the CR3 preaudits. Written to find problems.
- **testing/** — hardware test material: test and retest sheets,
  the fleet test spec, the acceptance sheets. Written to be run
  on the Switch.
- **specs/** — declared specifications and format references:
  lighting specs, the table map, storage formats, schemas. The
  standing truth other work is checked against.
- **design/** — design documents written *before* a build: every
  `*-PREP` and `*-PLAN`, the migration prep, parked-work records.
- **reports/** — records written *after* a build: phase reports,
  feature reports, fix reports, investigations and source passes,
  and the per-system references (`CALLOUTS.md`, `CUSTODY.md`,
  `BACKUP.md`, …).

## Naming conventions

- `*-PREP.md` — design, before implementation (design/)
- `*-PLAN.md` — an execution plan (design/)
- `*-REPORT.md` — what was built and verified (reports/)
- `AUDIT-*.md`, `G<nn>-*.md` — audit findings and their fixes (audits/)
- `*-SHEET.md`, `RETEST-*.md`, `HARDWARE-TEST*.md` — hardware
  sessions (testing/)
- `*-SPEC.md` — a declared specification (specs/)

Release-branch snapshots carry their own index
(`docs/V07-SNAPSHOT.md` on `release/v0.7`, `docs/V08-SNAPSHOT.md`
on `release/v0.8`).
