# LSPDNX storage budget — every saving-system use, sized against the real caps

Companion to STORAGE-LAYOUT.md (where files live). This answers the
2026-10-16 question "list the uses I'll make of the new saving system" with
each use checked against the two hard limits of the SHVNX file API.

**Reworked 2026-10-20 (campaign item 16, AUDIT-H H-08).** The previous
version sized a design that was never built (chunked offender/citation/
vehicle logs, a `config.txt` tier-2 record, ELS VCFs, the civ snapshot at
105 words, court as an 80-word sketch). This version budgets the shipped
stores only; every number is read off `src/main.cpp` / the SDK header in
the current tree.

## The two caps (verified in the SDK source)

- `SavedSettings<Words>` — journaled A/B record, CRC + generation counter,
  **1–256 uint32 words max per record** (`include/shv/settings.h`,
  static_assert). Record on disk = (Words + 5) × 4 B.
- `scriptSaveFile` / `scriptReadFile` — raw namespaced files,
  **≤64 KiB each**, flat names ≤63 chars, no folders, no listing, no append
  (STORAGE-LAYOUT.md). Anything log-like is a ring/whole-file rework,
  because there is no append.

## The uses, sized (all SHIPPED)

| # | Use | Mechanism | Size math | Verdict |
|---|-----|-----------|-----------|---------|
| 1 | Duty state (LXP1) | `SavedSettings<8>`, schema 2, `state-a/b.bin` | (8+5)×4 = 52 B per file, ×2 files | All 8 words owned — no spare word exists in this record |
| 2 | Civilian snapshot (LXP2) | `SavedSettings<128>` (`kSnapWords`), `civ-a/b.bin` | (128+5)×4 = 532 B per file; 121 of 128 words used (weapons at 57..120: 32 × hash/ammo) | Fits one record; the 256-word cap does not bite |
| 3 | DLS per-model picks (LXP3) | `SavedSettings<72>`, `dlspick-a/b.bin` | (72+5)×4 = 308 B per file; ≤32 model entries | Fits; a 33rd model's pick silently does not persist (documented in source) |
| 4 | Custom Pullover settings (LXP4) | `SavedSettings<8>`, `cp-a/b.bin` | 52 B per file | Fits |
| 5 | Parked outfit picks (LXP5) | `SavedSettings<256>`, `outfit-a/b.bin` | (256+5)×4 = 1,044 B per file | At the record cap by design; **dormant** — Load only, no writes, no consumer |
| 6 | TM page state (LXP6) | `SavedSettings<8>`, `tm-a/b.bin` | 52 B per file; w0–w6 owned, w7 spare | Fits |
| 7 | Person records (LXP7) | `SavedSettings<256>`, `persons-a/b.bin` | 1,044 B per file; 40-record LRU pool packed into the record | At the cap; pool size is set by the record, not the other way round |
| 8 | Court docket (LXP8) | `SavedSettings<256>`, `docket-a.bin` / `docket-b.bin` (plugin-side names; SD: `lspdnx-docket-a/b.bin`) | 1,044 B per file; 48-case pool | At the cap; this record **is** the shipped court store — there is no `court-a/b.bin` |
| 9 | Tools settings (LXP9) | `SavedSettings<8>`, `tools-a/b.bin` | 52 B per file; 6 fields (radar on, ALPR on, mode, threshold, units, radius) | Fits; subsystem toggles live in their own subsystem's record — there is no global `config.txt` |
| 10 | Callout counters (LXP10) | `SavedSettings<8>`, `callouts-a/b.bin` | 52 B per file; 4 words used | Fits |
| 11 | Backup toggles (LXP11) | `SavedSettings<4>`, `backup-a/b.bin` | (4+5)×4 = 36 B per file | Fits |
| 12 | Pursuit counters (LXP12) | `SavedSettings<4>`, `pursuit-a/b.bin` | 36 B per file | Fits; counters are global by design (per-persona counters are a documented deviation, register G-04) |
| 13 | Last Duty Outfit (LXP13) | `SavedSettings<16>`, `lastduty-a/b.bin` | (16+5)×4 = 84 B per file | Fits |
| 14 | TM scenes | Own format ("LXTM"), 4 slots × A/B: `tm-scene1..4-a/b.bin` | 16 B header + count × 28 B records, count ≤250 → ≤7,016 B per file | Well under the 64 KiB raw cap; not a SavedSettings record |
| 15 | Boot marker | Raw `scriptSaveFile`, `initialized.bin` | 4 B | Witness only; nothing reads it; a failed write is non-fatal (H-09) |
| 16 | Text logs | Raw `scriptSaveFile`, overwritten whole: `selftest.txt`, `stations.txt`, `fleettest.txt` | Each a few KB at most | Under the cap by construction; stations.txt is rebuilt from state on every event, never appended |
| 17 | DLS configs (user-supplied) | Raw `scriptReadFile`: `dls-<model>.xml`, `dls-extra*.xml` (≤6) | Stock-class configs ≈5 KiB; hard cap 64 KiB | Oversize reads as missing and falls back (the 125 KB norwalksheriff case) — never truncate-parsed. **Not a SavedSettings use; ELS VCFs do not exist in the shipped design** |

Total SD footprint of the shipped persistence: 13 journal pairs
(36 B – 1,044 B per file) + 8 TM scene files (≤7,016 B each) + the
4-byte marker + three small text logs ≈ **well under 100 KiB all
in**. Storage is not a constraint anywhere in the shipped design;
the 256-word record cap is the only one that shapes anything, and
it sets the sizes of the two big pools (persons 40, docket 48) and
the dormant outfit record.

## Persona persistence — how the shipped design resolves the old question

The old version of this doc carried an open contradiction (foundation
spec promising persisted personas vs session-only live pool). The
shipped resolution: the **live persona pool stays session-only and
in RAM** (ped handles do not survive a restart, and identity
regenerates deterministically from the seed), while the **mutable
history** — the record a citation, warrant or arrest changes —
persists in the CompuTeLink stores: person records in LXP7
(40-cap LRU) and court cases in LXP8 (48-cap). There are no chunked
offender/citation/vehicle log files; ALPR's flagged-plate state is
likewise derived from the LXP7/LXP8 records plus the session plate
cache, not from a persisted vehicles file.
