# SirenEditor → LSPDNX bridge — build brief (StarkillerVv, 2026-11-13)

Implements his 2026-10-30 settled design: SirenEditor gains a real
"Save to LSPDNX" via custom natives registered by LSPDNX. This
replaces the manual route (export in `settings/SirenEditor/`, then
copy + rename to `settings/lspdnx/dls-<model>.xml` by hand — the
silent-no-load trap). Two builds, strict order: **LSPDNX (provider)
first, SirenEditor (client) second.**

## Protocol v1 — FINAL (do not improvise variants; surface blockers)

Custom-native hashes are FNV-1a-64 of the name, full-entropy
literals, identical in both NROs, pre-checked clear of all 8,611
dev_ng by-hash literals:

- `LSPDNX_BRIDGE_PING` = `0xed6caf865927315f`
  No args → INT bridge version (**1**). No answer / 0 = LSPDNX not
  loaded (or a pre-bridge build).
- `LSPDNX_BRIDGE_SAVE_CONFIG` = `0x85c7615c41847b29`
  Args: `(INT setting, STRING configText)` → INT result:
  - `> 0` — number of files written (all writes succeeded)
  - `0` — refused: unknown setting or empty text
  - `-1` — refused: text too large (hard cap: refuse above 60 KiB;
    the SDK file API caps at 64 KiB)
  - `-2` — a write failed mid-expansion (LSPDNX logs which model)

## LSPDNX side (provider) — build FIRST, stacked on `cb95a0cd`

- Register both natives through the SHVNX plugin API; handlers are
  thin and run in script context (no module-owned threads, no
  WAIT, no slow I/O beyond the sanctioned `scriptSaveFile` calls).
- SAVE_CONFIG validates the setting against an embedded
  setting→models table generated from
  `~/workspace/siren-lamp-map/vehicle_to_setting.csv`, then writes
  the text once per bound model as `dls-<model>.xml` in LSPDNX's
  own settings namespace (fixed names, overwrite on save). Saving
  expands BY SETTING (13 → police + sheriff; 1 → five files).
- Save keys off the config's declared setting (the argument), never
  off any car or preview state.
- Boot self-test: hash literals + expansion-table sanity (setting
  13 expands to exactly police + sheriff).
- Deliverable: hash-named candidate NRO (badge stays v0.9.4) +
  `~/workspace/LSPDNX-on-SHVNX/docs/SIRENEDITOR-BRIDGE-REPORT.md`
  naming the candidate hash — that report existing on disk is the
  SirenEditor build's start gate.

## SirenEditor side (client) — build SECOND, on the `7045a5bc` base

- Gate: do not start the client build until
  `~/workspace/LSPDNX-on-SHVNX/docs/SIRENEDITOR-BRIDGE-REPORT.md`
  exists. Prep/reading before that is fine.
- Config page gains the **Save to LSPDNX** action (plain words;
  row help line like every other row; no silent presses).
- Flow: PING first. No answer → tell him plainly "LSPDNX not
  loaded — nothing saved" and write nothing anywhere. Answer →
  send the CURRENT config (the one loaded / being edited) with its
  declared setting; report the result in plain words ("Saved to
  LSPDNX — 2 files written" / the refusal reason on 0 / −1 / −2).
- The editor's own Save / Save-as-new behaviour is untouched; this
  is an additional action, not a replacement.

## Shared fixture (both suites)

The setting-13 (Stanier) config sent through the bridge produces
`dls-police.xml` + `dls-sheriff.xml` whose bytes equal SirenEditor's
own export text for that config, and LSPDNX parses the written file
as a valid override. Each side tests what its host suite can
honestly reach and labels the rest untested — no surface may claim
a hardware pass.

## Out of scope

No repo pushes from the build chats (the repo chat handles
releases). No change to LSPDNX's override resolution, the config
format, or SirenEditor's export format. No new settings or pages.
