# Bridge amendment 1 — overwrite ask + backup (his order, 2026-11-13)

StarkillerVv, verbatim intent: when a bridge save finds a file
already there, ASK whether to overwrite, and keep a backup of the
old file. Protocol v1's SAVE_CONFIG currently overwrites silently
(`BridgeSaveConfig`, src/core.cpp in the LSPDNX-on-SHVNX tree). This
amendment changes that, in both builds, provider first (his bridge
sequence).

## Contract (v1.1)

- SAVE_CONFIG gains a third argument, `force` (0/1). Two-argument
  callers behave as force=0.
- **Existence check first.** The provider checks every target file
  of the setting (via scriptReadFile). If ANY exists and force=0:
  write NOTHING, return **−3** (new code: confirmation needed).
- **The ask lives in the editor** (it owns the user and the menu;
  LSPDNX's handler never prompts). On −3 the editor asks in plain
  words — "LSPDNX already has a config for this setting — press
  again to overwrite" or its idiom's equivalent clear ask — and
  only an explicit second action re-sends with force=1. No
  overwrite without that confirmation, ever.
- **Backup before replace.** On a confirmed overwrite, for each
  existing target file the provider first reads the old content
  and writes it to `dls-<model>.xml.bak` in the same folder, THEN
  writes the new file. One rolling backup per model (a later
  overwrite replaces the .bak). If a backup write fails, that
  file is NOT overwritten and the call reports −2 — never destroy
  the only copy on a failed backup.
- Files that don't exist yet are written normally (no backup, no
  ask for that file — the ask triggers if any file of the setting
  exists).
- Return contract now: count / 0 refused / −1 oversize / −2 write
  failure / **−3 exists, confirmation needed**. Client strings:
  −3 is consumed by the ask flow (not shown as an error); the
  confirmed success message notes the overwrite happened.
- `.bak` files must be inert: LSPDNX's resolver loads only exact
  `dls-<model>.xml` names — the provider build confirms this in
  its report.
- Provider boot battery still never writes; existence probes are
  read-only.

## Sequencing

1. LSPDNX provider build on `11665626` — dispatch to the LSPDNX
   build chat; its report (updated bridge report) is the gate.
2. SirenEditor client build on `8caf4f89` — gated on that report,
   same as the original bridge sequence.

Proof (hardware, rides SE-F03 leg K): with `dls-police.xml`
already in settings/lspdnx/, Save to LSPDNX asks first and writes
nothing; confirm → new file written AND `dls-police.xml.bak`
holds the previous content; decline → folder untouched.
