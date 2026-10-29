# LSPDNX storage layout — where catalogs, utils and config live

Question (StarkillerVv, 2026-10-16): "Where will be stored the catalog files and
other utils and config files? Romfs/....?"

**Reworked 2026-10-20 (campaign item 16, AUDIT-H H-08).** The previous
version of this doc described a design that was never built (`court-a/b.bin`,
a tier-2 `config.txt`, ELS VCF files, the civ snapshot at 105 words). This
version describes the shipped design only; every tag, filename and word
count below is read off `src/main.cpp` in the current tree.

## Short answer

**Not romfs.** Everything LSPDNX reads or writes at runtime lives in one place:

```
sdmc:/switch/gtav-scripthook/settings/
```

— as flat files the host auto-namespaces to `lspdnx-<name>`. Reference/catalog
data that never changes at runtime is not stored as files at all: it is
compiled into the NRO.

## Why not romfs

- `atmosphere/contents/0100b00b51230000/romfs/` is the game's own layered
  filesystem — for replacing game files (script_rel.rpf installs live there).
  An SHVNX plugin has no romfs of its own and no API to read the game's.
- The SHVNX host (subsdk5) mounts the SD card itself as
  `shvnx:/switch/gtav-scripthook/` (host source: `source/core/storage.cpp` —
  it creates only `plugins/`, `settings/`, `bindings/` under that root).
- The ONLY file API the external plugin ABI 1 exposes is
  `scriptSaveFile` / `scriptReadFile` (`include/main.h`):
  - flat ASCII filenames only, ≤63 chars, **no directory separators, no subfolders**
  - ≤64 KiB per file (`scriptSaveFile` / `scriptReadFile` cap)
  - the plugin passes a plain name (`state-a.bin`); the host places it at
    `switch/gtav-scripthook/settings/lspdnx-state-a.bin` — the
    **Settings API flat-file naming**: plugin-side name in, `lspdnx-` prefix
    and the `settings/` folder from the host, never from the plugin
  - **no directory listing / enumeration API** for external plugins

## The three tiers

### 1. Compiled into the NRO (default for catalogs)

Agencies/stations (`src/data_tables.h`, extracted from the decomp XML),
names (`src/names.h`), the CompuTeLink penal code (255 charges /
118 citations), Stop The Ped questions, the callout descriptor table
(83 skins), the Backup matrix, the TM prop catalog (48), the door
catalog (746) — all extracted mechanically to headers at build time.
Zero SD files, nothing to lose or corrupt, no runtime XML parser.

### 2. settings/ via scriptSaveFile — the journaled stores (LXP1–LXP13)

Persistence is **13 journaled `SavedSettings` records**, one per
subsystem. Each is an A/B pair: the writer alternates files, every
record carries its format tag, schema version, generation counter and
CRC (`include/shv/settings.h` — record on disk = (Words + 5) × 4 B),
and `Save` reads back and verifies before committing the generation,
so a torn write never produces a half state. Tags are the named
constants `kStoreTag*` in `src/main.cpp`, pinned by the boot
self-test (`StoreTagsSelfTest`). "LXP1".."LXP9" are the ASCII tags
`0x4C585031..39`; LXP10..LXP13 continue the last byte in hex
(`0x41..44` = "LXPA".."LXPD").

| Tag | Constant | Files (plugin-side → SD) | Words | Schema | Carries |
|---|---|---|---|---|---|
| LXP1 | `kStoreTagDuty` `0x4C585031` | `state-a.bin` / `state-b.bin` | 8 | 2 | Duty state: onDuty, agency, station, event total, agencyExplicit, selAgency, loadoutIdx, snapshotState — all 8 words owned, no spare |
| LXP2 | `kStoreTagCiv` `0x4C585032` | `civ-a.bin` / `civ-b.bin` | **128** (`kSnapWords`) | 1 | The civilian snapshot (layout below) |
| LXP3 | `kStoreTagDlsPick` `0x4C585033` | `dlspick-a.bin` / `dlspick-b.bin` | 72 | 1 | Per-model DLS config picks (model hash → selection code, ≤32 entries + header) |
| LXP4 | `kStoreTagCp` `0x4C585034` | `cp-a.bin` / `cp-b.bin` | 8 | 1 | Custom Pullover settings (Follow/Mimic/marker family) |
| LXP5 | `kStoreTagOutfit` `0x4C585035` | `outfit-a.bin` / `outfit-b.bin` | 256 | 1 | **Dormant**: the parked EUP outfit catalog's per-agency picks — Load runs, nothing writes, nothing consumes |
| LXP6 | `kStoreTagTm` `0x4C585036` | `tm-a.bin` / `tm-b.bin` | 8 | 1 | Traffic Manager page state: w0 repeat, w1 ground snap, w2 zones, w3 braking, w4 scene slot, w5 catalog index + 1, w6 DUI checkpoint layout + 1, w7 spare |
| LXP7 | `kStoreTagPersons` `0x4C585037` | `persons-a.bin` / `persons-b.bin` | 256 | 1 | CompuTeLink person records (40-cap LRU pool) |
| LXP8 | `kStoreTagDocket` `0x4C585038` | `docket-a.bin` / `docket-b.bin` | 256 | 1 | Records & Court docket (48-cap case pool) |
| LXP9 | `kStoreTagTools` `0x4C585039` | `tools-a.bin` / `tools-b.bin` | 8 | 1 | Tools settings: radar on, ALPR on, mode, threshold, units, shared radius |
| LXP10 | `kStoreTagCallouts` `0x4C585041` | `callouts-a.bin` / `callouts-b.bin` | 8 | 1 | Callouts: frequency, lifetime responded / offered / code-4 counters |
| LXP11 | `kStoreTagBackup` `0x4C585042` | `backup-a.bin` / `backup-b.bin` | 4 | 1 | Backup toggles: auto-dispatch, hardcore, auto-panic set (w[2] bit-packed under the w[3] "AUPN" sentinel) |
| LXP12 | `kStoreTagPursuit` `0x4C585043` | `pursuit-a.bin` / `pursuit-b.bin` | 4 | 1 | Pursuit lifetime counters (global, not per-persona) |
| LXP13 | `kStoreTagLastDuty` `0x4C585044` | `lastduty-a.bin` / `lastduty-b.bin` | 16 | 1 | The Last Duty Outfit look (uniform + the 7 creator slots + touched) |

The civ snapshot (LXP2) serializes into **128 words**: words 0–3
model / health / armour / maxHealth, components and props in the
middle block, weapons at words 57..120 (32 × hash, ammo) — 121
words used of the 128. (The never-built draft in the old doc said
105; the shipped serializer is the 128-word record above.)

Two journal-adjacent facts carried over from the 2026-10-20
addendum this document replaces:

- **H-02** — `CivStore::Invalidate()` honours its Save result: a
  failed invalidate write is retried ONCE immediately, and a
  second failure bumps a session counter printed in stations.txt
  as `civ invalidate failed count=<n>`.
- **LXP1 has no free word** — all 8 are owned (table above), which
  is why `loadoutAgency` is session-only and was not persisted
  with `loadoutIdx` (campaign item 14).

### 2b. The TM scene journals (own format, not SavedSettings)

Traffic Manager scenes persist separately from LXP6: **4 scene
slots × A/B files**, plugin-side names `tm-scene<slot>-a.bin` /
`tm-scene<slot>-b.bin` (slot 1–4). The format is the TM section's
own: a 16-byte header (`TmSceneHead`: magic `0x4C58544D` "LXTM",
sequence, count, payload CRC) followed by `count` × 28-byte
records (`TmSceneRec`: model + x/y/z/pitch/roll/yaw), at most
`kTmMaxPlaced` = 250 records — 16 + 250 × 28 = 7,016 B worst case.
The newest valid file wins per slot (sequence-compared); a save
writes the file that does NOT hold the newest valid record.

### 2c. Raw files (no journal)

- **Boot marker** — `initialized.bin`, a single 4-byte word
  (value 1), written last in `Initialize()` as the witness that
  initialization ran end-to-end. Nothing reads it. Since H-09
  (2026-10-20) its write is **non-fatal**: a failed write is
  silently dropped and the plugin still loads.
- **Text logs, overwritten whole** (there is no append API):
  `selftest.txt` (boot self-test report), `stations.txt` (the
  live subsystem log), `fleettest.txt` (the DLS fleet test's
  report, only while that test runs).

### 3. User-supplied data packs — DLS XML configs (read-only inputs)

DLS is the mod's only lighting system (ELS was dropped entirely
on 2026-10-17 — there are **no VCF files** in the shipped design).
Per-model configs are real, editable XML and live in `settings/`
— the only place the plugin can read:

- `dls-<model>.xml` plugin-side → SD `lspdnx-dls-<model>.xml`,
  one per vehicle model; an SD file wins over the embedded
  choreography for that model.
- Six universal extra slots: `dls-extra.xml`,
  `dls-extra-2.xml`, … `dls-extra-6.xml` (SD names carry the
  `lspdnx-` prefix likewise), force-bound to any model from the
  Tools page and remembered per car in LXP3.
- The 64 KiB `scriptReadFile` cap is a hard fail-safe: an
  oversize config (the 125 KB norwalksheriff case) reads as
  missing and resolution falls back — never truncate-parsed.

## What would change this picture

Asking Bap to export a directory-list/read API beyond settings/ in a future
ABI (e.g. a `switch/gtav-scripthook/lspdnx/` data folder). Not assumed anywhere
above — the layout works on ABI 1 as shipped.

## Install footprint (complete)

| What | Where |
|---|---|
| The mod itself | `switch/gtav-scripthook/plugins/lspdnx.nro` |
| Persistence (13 LXP A/B journals + 8 TM scene files + boot marker + text logs) | `switch/gtav-scripthook/settings/lspdnx-*` |
| DLS configs (user-supplied, optional) | `switch/gtav-scripthook/settings/lspdnx-dls-*.xml` |
| Catalogs (charges, questions, callouts, agencies, names) | compiled into the .nro |
| Game-file installs (unchanged, not LSPDNX data) | `atmosphere/contents/0100b00b51230000/romfs/` |
