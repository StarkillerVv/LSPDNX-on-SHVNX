# AUDIT H — Stores + Persistence (READ-ONLY)

**Tree pin:** `~/workspace/lspdnx-rewrite`; `build/lspdnx.nro` SHA256
`78bc6999542f73e1925cda8b9589a7669f5367209497fd82057fe1db477e1aa2` (re-verified
at audit close); `src/main.cpp` 39,226 lines (re-verified). Audit date
2026-10-20. No source was edited, nothing was built; this doc is the only
write.

**Method:** every store's struct, Pack/Unpack (or Serialize/Parse), Load/Save
call sites and adopt points were read in `src/main.cpp`; the journal engine
was read in the SDK header `~/workspace/ScriptHookV-NX/include/shv/settings.h`;
the host file path was read in
`~/workspace/ScriptHookV-NX/source/plugins/plugin_loader.cpp` and
`~/workspace/ScriptHookV-NX/source/core/storage.cpp`.

## Infrastructure verdict (applies to every journaled store)

- **Flat settings namespace — confirmed.** The host maps a plugin file name
  to `settings/<plugin-id>-<name>` on the SD card
  (`plugin_loader.cpp` `data_path`/`write_data`/`read_data`); there are no
  per-store subdirectories. On-disk files are therefore
  `lspdnx-duty-a.bin`-style names even though the code passes bare
  `"duty-a.bin"`.
- **64 KiB cap semantics — fail-safe, never truncating.** Host
  `Storage::Write` rejects any write > 65,536 B; `Storage::Read` fails the
  whole read (error `0x10001`, 0 bytes returned) when the file is larger
  than the caller's buffer. No code path in the tree ever sees a truncated
  buffer. (The 8,192 B path in `source/bridge/persistence.cpp` is a legacy
  host-script mechanism, **not** the plugin data path; it is not used by
  LSPDNX.)
- **Journal engine (`SavedSettings<Words>`, SDK `settings.h`).** Record =
  `{tag, schema, generation, count, words[Words], crc32}` = (Words+5)×4 B.
  A slot is valid only if the read returns exactly `sizeof(record)`, tag,
  schema and count all match, and the CRC32 over the record (up to the crc
  field) matches. Load picks the newer slot by wrap-aware generation
  comparison. Save probes state if never loaded, writes the *opposite*
  slot with generation+1, then **reads back and verifies generation and
  every word** before committing its own bookkeeping. Consequences:
  - Bad tag / wrong length / short read / bad CRC → that slot is ignored;
    the other slot is used; both bad → Load returns false and the caller's
    defaults stand. No partial state is ever adopted from a corrupt record.
  - A torn write (crash mid-save) fails CRC or read-back on next boot and
    the previous generation wins — the ping-pong cannot resurrect a record
    older than the last *committed* one.
  - Generation and all words are inside the CRC. (Contrast the TM scene
    journals, §10, whose sequence number is not.)
- **Size vs cap:** the largest journaled record is a 256-word store =
  1,044 B on disk. Nothing in this area approaches 64 KiB (see per-store
  sizes).

## Tag census (collision check across stores)

| Tag | Store | Files |
|---|---|---|
| `0x4C585031` "LXP1" | Duty | duty-a/b.bin |
| `0x4C585032` "LXP2" | Civilian snapshot | civ-a/b.bin |
| `0x4C585033` "LXP3" | DlsPick | dlspick-a/b.bin |
| `0x4C585034` "LXP4" | CpStore | cp-a/b.bin |
| `0x4C585035` "LXP5" | Outfit (dormant) | outfit-a/b.bin |
| `0x4C585036` "LXP6" | Traffic Manager | tm-a/b.bin |
| `0x4C585037` "LXP7" | Persons | persons-a/b.bin |
| `0x4C585038` "LXP8" | Docket | docket-a/b.bin |
| `0x4C585039` "LXP9" | Tools | tools-a/b.bin |
| `0x4C585041` "LXPA" | Callouts | callouts-a/b.bin |
| `0x4C585042` "LXPB" | Backup | backup-a/b.bin |
| `0x4C585043` "LXPC" | Pursuit stats | pursuit-a/b.bin |
| `0x4C585044` "LXPD" | Last Duty outfit | lastduty-a/b.bin |
| `0x4C58544D` "LXTM" | TM scene journals (custom format) | tm-scene\<n\>-a/b.bin |

**All 14 tags are distinct. No tag collisions.** Within stores, no word is
written by two systems anywhere in this area (per-store ownership maps
below). One non-collision worth recording: the numeric value `0x4C585043`
(LXPC) is reused as a RAM-only canary constant for `g_toolVehBuf`
(main.cpp:27950). Different namespace (never written to a file), no
interaction with the Pursuit store.

---

## 1. Boot marker — `initialized.bin`

- **Format:** raw 4-byte uint32 `1`, written once by `Initialize()`
  (main.cpp:1139) after the API binds and all **14** custom natives
  register (the registration table was counted: API_VERSION, IS_ON_DUTY,
  SET_DUTY, GET_AGENCY, GET_STATION, PERSONA_ENSURE, PERSONA_GET,
  PERSONA_SET, EVENT_COUNT, EVENT_GET, SET_AGENCY, GET_LOADOUT,
  GET_SNAPSHOT_STATE, PERSONA_SET_PULLABLE — matches `src/api.h` v0+v1+v2).
- **Ownership:** word 0 = the marker value; write-only. Nothing in the
  plugin ever reads the file; it has no tag or version field.
- **Symmetry:** N/A (no load path exists, by design — it is an external
  "the plugin initialized" witness).
- **Corruption:** N/A in-plugin. Note the coupling: `Initialize()` returns
  the `scriptSaveFile` result, so a failed marker write fails plugin load
  entirely (finding H-09).

## 2. LXP1 DutyStore — `duty-a/b.bin`, `SavedSettings<8>`, schema 2

Struct main.cpp:488. Record 52 B on disk.

| Word | Owner / field | Load validation |
|---|---|---|
| 0 | onDuty | booleanized |
| 1 | agency | <16 else 0 |
| 2 | station | <11 else 4 |
| 3 | evTotal (event journal total) | as-is |
| 4 | agencyExplicit | booleanized |
| 5 | selAgency | <16 else 0; overrides w1 when w4 set |
| 6 | loadoutIdx | validated against agency loadout count, else 0 |
| 7 | snapshotState | ≤2 else 0 |

- **Symmetry:** all 8 words pack and unpack to the same `g_core` fields;
  Save clears `g_core.dirty` only on success. Schema-1 (4-word) records
  fail the engine's count check and are ignored once — clean one-way
  migration, no partial adoption.
- **Save timing:** debounced — the main loop saves only when `g_core.dirty`
  and >1,000 ms have elapsed. **Crash-loss window ≈1 s** for duty/event
  state mutated just before a crash (documented behaviour of the design;
  the civilian snapshot itself is *not* on this path — it is saved
  synchronously before duty-on completes, §3).
- **Corruption verdict:** engine-standard: bad slot ignored, defaults
  (off duty, agency 0) stand. Boot then forces a persisted onDuty to off
  and marks the snapshot state for recovery — no stuck-on-duty state.

## 3. LXP2 CivStore — `civ-a/b.bin`, `SavedSettings<128>`, schema 1

Struct main.cpp:521. Record 532 B.

| Words | Owner / field |
|---|---|
| 0 | model |
| 1 | health |
| 2 | armour |
| 3 | maxHealth |
| 4–39 | components, 12 × (drawable, texture, palette) |
| 40–55 | props, 8 × (index, texture) |
| 56 | weaponCount |
| 57–120 | weapons, 32 × (hash, ammo) |
| 121–127 | **zero, never written or read** (padding) |

- **Symmetry:** Serialize zeroes the whole record first, then fills;
  Parse clamps weaponCount to 0..32; snapshot is valid iff model ≠ 0.
  Capture and restore read/write the same field set (CaptureSnapshot /
  FinishRestore).
- **Save timing:** synchronous at the two moments that matter — in
  BeginDutyOn *before* the loadout is applied (a failed save aborts
  duty-on), and on the locker path (main.cpp:10603). `Invalidate()`
  (main.cpp:534) saves an all-zero record to consume the snapshot after a
  restore (FinishRestore main.cpp:1468; LockerFinishRestore
  main.cpp:10722).
- **Resurrection verdict:** the ping-pong cannot resurrect a stale
  snapshot in the normal path — a successful Invalidate commits a newer
  generation of zeros, and Load prefers it; the duty store's
  snapshotState cross-check (state 1 with no valid civ record is reset to
  0 at boot) covers the record-missing case. The one hole is a *failed*
  Invalidate write (finding H-02).

## 4. LXP3 DlsPick — `dlspick-a/b.bin`, `SavedSettings<72>`, schema 1

Struct main.cpp:552. Record 308 B. Per-model DLS config pick
(0 = never cycled, 1 = Embedded, 2 = model's own SD XML, 3..8 = Extra 1..6).

| Words | Owner / field |
|---|---|
| 0 | entry count (clamped 0..32 on load) |
| 1+2i / 2+2i | entry i: model hash / selection code (load requires model ≠ 0, sel 1..8) |
| 65–71 | zero, unused |

- **Symmetry:** Set/Get and the journal agree; invalid entries are dropped
  individually on load (one bad entry does not poison the other 31).
- **Save timing:** immediate on change in `Set()`. At 32 entries a *new*
  model's pick silently does not persist (code comment states this;
  existing entries still update). Documented limitation, not a defect.
- **Corruption verdict:** engine-standard; worst case all picks lost →
  default DLS resolution, which is the pre-pick behaviour.

## 5. LXP4 CpStore — `cp-a/b.bin`, `SavedSettings<8>`, schema 1

Struct main.cpp:622. Record 52 B. Pullover behaviour knobs, defaults
1/1/0/0 (the original SanScript values).

| Word | Owner / field | Load validation |
|---|---|---|
| 0 | followDistIdx | ≤2 else keep default |
| 1 | followStyle | ≤2 else keep default |
| 2 | **mimicSide** | ≤1 else keep default |
| 3 | reposition | ≤1 else keep default |
| 4–7 | zero, reserved; written as 0, never read | — |

- **Mimic Side verdict (as tasked):** w2 is still owned by CpStore and
  reserved — it is packed, unpacked, and saved like the others, and is
  **not reused** for any other field. But the knob is functionally
  retired: `CpMimicLeft()` is consumed only by the boot self-test log
  (main.cpp:12964) and the menu display/toggle (main.cpp:18421/18457).
  The mimic machinery itself works from a live-captured formation offset
  (main.cpp:14963–14987) and never reads the setting. Toggling it
  persists a value nothing in gameplay consumes.
- **Symmetry / save timing:** per-field validation keeps defaults per
  knob rather than dropping the record; setters save immediately, only on
  actual change.
- **Corruption verdict:** engine-standard; defaults are the shipped
  behaviour, so total loss is invisible.

## 6. LXP5 Outfit — `outfit-a/b.bin`, `SavedSettings<256>`, schema 1 — DORMANT

Struct main.cpp:703. Record 1,044 B. Layout frozen: 16 words × 16 agencies —
per agency r0 = entry+1 (0 = no pick), r1–r12 = packed toggle records
`(slotEnc<<16)|(drawable<<8)|texture`, `0xFFFFFFFF` = empty,
slotEnc = kind×32+slot; **r13–r15 are never written (stay zero) and never
read** — 48 spare words inside the owned layout.

- **Dormancy verdict — confirmed.** `Load()` *is* called at boot
  (main.cpp:39001) and the boot self-test reads `picks[a].entry`
  (main.cpp:12325), but a full-tree grep finds **zero callers of
  `Save()`, `SetEntry()` or `SetToggle()`, and no gameplay reader** of the
  picks. The store is load-only ballast kept so a future return of the
  parked catalog (`src/parked/outfits_parked.h`, 144 entries = the load
  validation bound) reads old files unchanged. Load validation: entry
  −1..143; toggle records with the top byte set are dropped.
- **Corruption verdict:** engine-standard; a corrupt record costs nothing
  because nothing consumes the data.

## 7. LXP13 LastDuty — `lastduty-a/b.bin`, `SavedSettings<16>`, schema 1

Tag `0x4C585044` ("LXPD"). Struct main.cpp:920. Record 84 B.

| Word | Owner / field | Load validation |
|---|---|---|
| 0 | present | ≤1 |
| 1 | uniform+1 | ≤ kUniformCount |
| 2–8 | seven CharLook sliders +1 each | each ≤512 |
| 9 | touched | ≤1 |
| 10–15 | zero spare | — |

- **Symmetry:** captured by `LastDutyCapture()` from `g_charLook` inside
  FinishDutyOn (main.cpp:1434) — i.e. the look actually worn, after it is
  applied; read back at the locker for display (main.cpp:10317) and apply
  (main.cpp:10413). Pack/unpack are exact mirrors with the +1 bias keeping
  −1 ("None") representable.
- **Validation:** any field violation drops the **whole** record (no
  half-trusted look) — the strictest unpacker in the tree, appropriate
  for data that dresses the player.
- **Corruption verdict:** engine-standard plus whole-record rejection;
  worst case the locker row reports no last-duty outfit.

## 8. LXP6 TmStore — `tm-a/b.bin`, `SavedSettings<8>`, schema 1

Struct main.cpp:19116. Record 52 B.

| Word | Owner / field |
|---|---|
| 0 | repeat toggle |
| 1 | groundSnap toggle |
| 2 | zonesOn toggle |
| 3 | brakingOn toggle (any nonzero = true, all four) |
| 4 | sceneSlot (<4) |
| 5 | selCat+1 (validated) |
| 6 | **chkLayout+1** — the DUI checkpoint layout index, validated against kDuiTemplateCount |
| 7 | zero spare |

- **Notes:** there is **no radius word** in this store — the radius-era
  fields did not survive into the journal; prop/zone radii are derived
  from the catalog at runtime (TmObstacleRadius / TmZoneRadius). The
  store's header comment still lists only w0–w5 and the field comment
  (main.cpp:19049) calls w6 a "spare word" — the comment is stale, the
  code is consistent (finding H-10, cosmetic).
- **Load order:** deferred — Load runs in TmInit (which also sets the
  four toggle defaults *before* loading), before any TM consumer ticks.
- **Save timing:** `TmStoreSave()` fires on every knob change.
- **Corruption verdict:** engine-standard; defaults (all toggles on) are
  the shipped behaviour.

## 9. TM scene journals ×4 — `tm-scene<slot+1>-a.bin` / `-b.bin` (custom format)

**Not** SavedSettings. Header 16 B: magic `0x4C58544D` "LXTM", sequence,
count, CRC32 over the payload only. Records 28 B each:
**model HASH (u32)**, x/y/z/pitch/roll/yaw (f32). Max 250 props →
7,016 B per file, far under the cap.

- **Catalog-append survival — verified.** Only the model hash is stored;
  load resolves the catalog index by hash lookup, so appending entries to
  the prop catalog never invalidates an old scene (an index-based format
  would have shifted). A hash no longer in the catalog is skipped, not
  fatal.
- **Parse validation:** short file, bad magic, count >250, or payload CRC
  mismatch → that slot file is rejected whole; the other journal file is
  tried. No partial scene is adopted.
- **Save timing:** the placed set is session-only until the user
  explicitly saves a scene (by design). Save updates RAM slot state only
  on `scriptSaveFile` success (main.cpp:19716).
- **Weaknesses vs the SavedSettings engine:** the sequence number sits in
  the header **outside** the CRC, and `TmPickNewest` (main.cpp:19293)
  compares with a plain `bSeq > aSeq` — not wrap-aware. Save has **no
  read-back verify** (findings H-04, H-05).

## 10. LXP7 Persons — `persons-a/b.bin`, `SavedSettings<256>`, schema 1

Struct main.cpp:22154; layout comment main.cpp:22066. Record 1,044 B.
40 durable person records.

| Words | Owner / field |
|---|---|
| 0 | record count |
| 1+6i … 6+6i | record i (i<40 → w1–240) |
| 241–255 | zero spare |

Per record: s0 seed (0 = skip on unpack), s1 packed bytes — gender (b0),
wanted (b1), arrests (b2), b3 spare; s2 license (≤5 else 3); s3 suspMonths
(unchecked int32); s4 timesStopped (unchecked int32); s5 touch (LRU clock).

- **Ownership:** single owner (Records & Court). Arrests are packed with
  `&0xFF` and the only increment site caps at 255 (main.cpp:24883) — the
  byte cannot wrap in practice. Save compacts used records; records are
  seed-keyed, so compaction reordering is harmless.
- **Save timing:** on overlay creation, RecMirrorStops, citation/charge
  filings, court license outcomes, custody booking, ALPR owner creation,
  pursuit wanted write. One gap: hit-path `touch` bumps (LRU clock,
  main.cpp:22232/22254/22297 region) are not always followed by a save
  (finding H-03).
- **Corruption verdict:** engine-standard; per-record seed-0 skip means a
  zeroed record degrades to "person unknown", never a phantom record.

## 11. LXP8 Docket — `docket-a/b.bin`, `SavedSettings<256>`, schema 1

Struct main.cpp:22176. Record 1,044 B. 48 cases.

| Words | Owner / field |
|---|---|
| 0 | case count |
| 1+5i … 5+5i | case i (i<48 → w1–240) |
| 241–255 | zero spare |

Per case: s0 seed; s1 `kind<<16 | idx` (unpack validates kind 0/1 and idx
against the citation/charge table counts, skipping invalid cases); s2
fine (unchecked); s3 state (≤5 else reset to 0 = pending); s4
`jail<<16 | susp` (pack does not mask to 16 bits, but producers are
bounded: jail is months or `0xFFFF` life, susp comes from table ranges —
no overflow path exists in-tree).

- **Eviction:** oldest *decided* case; pending cases are never evicted; a
  docket full of pending cases makes filing return −1 (surfaced to the
  player as "Docket full").
- **Symmetry / corruption:** pack/unpack mirror; engine-standard
  corruption behaviour; invalid individual cases are skipped at unpack
  rather than poisoning the docket.

## 12. LXP9 Tools — `tools-a/b.bin`, `SavedSettings<8>`, schema 1

Struct main.cpp:27421. Record 52 B. Radar/ALPR settings.

| Word | Owner / field | Load handling |
|---|---|---|
| 0 | radarOn | booleanized |
| 1 | alprOn | booleanized |
| 2 | radarMode | 0–3 else 0 |
| 3 | threshold | sanitize: clamp 5–200, snap to 5 |
| 4 | units (MPH/km-h) | booleanized |
| 5 | **Radius** | legacy migration, below |
| 6–7 | zero spare (Pack zeroes, Unpack ignores) | — |

- **Radius migration — verified.** `ToolsSanitizeRadius`: ≤0 → 70 (the
  legacy 0 default becomes the shipped 70), clamp 10–100, snap to 5. The
  boot self-test covers the migration and both sanitizers. Defaults for a
  fresh install: radar on, ALPR on, Auto mode, threshold 70, MPH, radius
  70.
- **Save timing:** on change from the Tools menu; `ToolsMenuAdjustRow`
  also saves on clamped no-op presses (finding H-07, cosmetic).
- **Corruption verdict:** engine-standard; sanitizers make even a
  hand-edited-but-CRC-valid record safe.

## 13. LXP10 Callouts — `callouts-a/b.bin`, `SavedSettings<8>`, schema 1

Tag `0x4C585041` ("LXPA"). Struct main.cpp:28923. Record 52 B.

| Word | Owner / field |
|---|---|
| 0 | frequency (0–2) |
| 1 | responded counter |
| 2 | offered counter |
| 3 | code4s counter |
| 4–7 | zero (Pack zeroes explicitly, main.cpp:28907) |

- **Validation:** Unpack rejects the **whole record** if frequency is out
  of range or any counter is negative.
- **Load/adopt:** Load() fills `loaded`/`hasLoaded`; adoption happens once
  on the first CalloutsTick (main.cpp:31718–31727) into `g_co.data`, with
  frequency defaulting to 1 (Normal) when no record exists. The
  available-for-calls flag is session-only and never persisted (by
  design).
- **Save timing:** `CalloutStoreSave` (main.cpp:29131) on offer, on Code-4
  end, and on frequency adjust.
- **Defect:** `hasLoaded` is declared without an initializer
  (main.cpp:28944) — finding H-01, the most serious item in this audit.

## 14. LXP11 Backup — `backup-a/b.bin`, `SavedSettings<4>`, schema 1

Tag `0x4C585042` ("LXPB"). Struct main.cpp:32178 region. Record 36 B.

| Word | Owner / field |
|---|---|
| 0 | autoDispatch (0/1, range-validated) |
| 1 | hardcore (0/1, range-validated) |
| 2 | **bit pack:** bit0 autoPanic, bit1 pkgPatrol, bit2 pkgSwat, bit3 pkgNoose; bits 4–31 must be zero |
| 3 | sentinel `0x4155504E` "AUPN" |

- **Bit-pack verdict — no overlaps.** Four fields own four distinct bits;
  unpack fails the whole record if any bit outside the low nibble is set
  while the sentinel is present. Pre-auto-panic records (w3 == 0) unpack
  the panic fields from the struct defaults (autoPanic=1, pkgPatrol=1,
  pkgSwat=0, pkgNoose=0) — a clean one-way migration, covered by the boot
  self-tests along with the roundtrip.
- **Adopt/save:** adopted once in BackupTick (main.cpp:35919); saves are
  immediate on toggle. `hasLoaded` here is correctly initialized
  (`= false`, main.cpp:32198) — the pattern LXP10 misses.

## 15. LXP12 Pursuit — `pursuit-a/b.bin`, `SavedSettings<4>`, schema 1

Tag `0x4C585043` ("LXPC"). Struct main.cpp:36783. Record 36 B.

| Word | Owner / field |
|---|---|
| 0 | pursuits |
| 1 | won |
| 2 | lost |
| 3 | pits |

All four words owned, no spare. Unpack requires n≥4 and all counters ≥0.

- **Adopt/save:** `PursuitStatsAdopt()` runs at PursuitStart
  (main.cpp:37106) and at the head of every PursuitTick (main.cpp:38331);
  saves fire at start (pursuits++), at PursuitFinish, and at PIT effect.
  Finish increments `store.data` directly — safe only because Start (and
  every tick) adopted first; the invariant holds at every call site
  checked.
- **Corruption verdict:** engine-standard; worst case the lifetime stats
  reset to zero.

## 16. DLS SD config read path — `dls-<model>.xml`, `dls-extra*.xml`

- **Names:** plugin-side `dls-<modelkey>.xml` (→ SD
  `lspdnx-dls-<model>.xml`) and `dls-extra.xml`, `dls-extra-2.xml` …
  `dls-extra-6.xml` (pick codes 3..8 → Extra 1..6). Resolution order and
  the LXP3 pick decide which file is tried; failure falls through to the
  next source / embedded default.
- **Cap handling — fail-safe, verified.** Reads request 65,535 B into the
  64 KiB work buffer `g_xmlWork` (main.cpp:6124). Per the host semantics
  (§Infrastructure), a file larger than the buffer **fails the read
  entirely** — it is never truncate-parsed. `dls-import/norwalksheriff.xml`
  is 125,276 B on disk and fails safe exactly this way. The parser
  (`ParseDlsText`) is length-bounded throughout on the buffers it does
  get.
- **Minor:** the slot probe treats an oversize file like a missing one
  (the "broken config" bit is not set), so the menu cannot distinguish
  "no SD config" from "SD config too large" (finding H-06).

## 17. Non-journaled state — verified session-only

- **Plate cache (`g_vehRecs`, 24 slots):** `VehRec` array, main.cpp:22589;
  cap `kVehRecCap = 24` (main.cpp:22607). **Session RAM only** — no save
  or load call exists for it; the struct comment states "Session cache
  only". Records are derived deterministically from the plate hash, so a
  reboot re-derives identical ins/reg/stolen values. When full,
  `VehRecSlotFor` (main.cpp:22643) recycles slot 0 (not LRU — the first
  slot; a known, bounded quirk of a 24-slot session cache).
- **VehSearchMem (8 cars):** main.cpp:16715–16723. **Session-only, NOT
  journaled — as designed.** Keyed by plate, recycled oldest-first by
  `usedAt`; the header comment (main.cpp:16708) states the design intent
  explicitly ("remembered for the session exactly as the plate cache").
  No `scriptSaveFile`/`scriptReadFile` reference exists in the section.
- **Garage:** `GarageState g_garage` (main.cpp:8877) holds only live
  entity handles (preview, taken vehicle). Take spawns, Store deletes;
  **no garage persistence exists** — nothing about the player's vehicle
  is journaled, and no store was found that the task's "if any" did not
  already cover.
- **Scene roster:** the selector roster (`kSceneRoster`) is a compile-time
  table; no roster state is persisted. TM scene *contents* are the only
  roster-like persistence (§9).

## 18. Raw text files (non-journaled, full-overwrite)

All writes are whole-file replacements (the API has no append); all are
far under the cap.

| File | Writer | Size |
|---|---|---|
| `stations.txt` | station/diagnostic log, main.cpp:4372 | ≤4,096 B buffer (main.cpp:4146) |
| `selftest.txt` | boot self-test report, main.cpp:13010 | ≤2,048 B ReportBuf, with an explicit TRUNCATED marker path |
| `fleettest.txt` | DLS fleet test report, main.cpp:9365 | report buffer |

These are diagnostics, not state: loss or corruption costs a log, never
gameplay state. The boot marker (§1) is the fourth raw write.

## 19. Layout-doc drift — STORAGE-LAYOUT.md / STORAGE-BUDGET.md

`docs/STORAGE-LAYOUT.md` (dated 2026-10-16) **does not describe the built
tree**:

- It documents persistence as a duty snapshot plus `court-a/b.bin` and
  `selftest.txt`. There are no court files; court state is LXP7 Persons +
  LXP8 Docket.
- Its tier-2 `config.txt` example and tier-3 ELS VCF XML plan
  (`vcfindex.txt`, per-vehicle VCFs) were never built — ELS was dropped
  entirely; DLS reads fixed names `dls-<model>.xml` / `dls-extra*.xml`
  (§16).
- The 13 journal stores, the 4 TM scene journals, the boot marker,
  `stations.txt` and `fleettest.txt` are absent from the doc.
- `docs/STORAGE-BUDGET.md` is likewise stale: duty as `SavedSettings<4>`
  schema 1 (built: 8 words, schema 2), civ spec'd at 105 words (built:
  128), and chunked offender/citation file designs that were never built.

The flat-settings root the doc names
(`sdmc:/switch/gtav-scripthook/settings/`) is still correct.

---

## Findings

### H-01 — Logic — CalloutStore `hasLoaded` is uninitialized (the one real defect in this area)
- **Evidence:** main.cpp:28944 `bool hasLoaded;` — no initializer, and
  `Load()` (main.cpp:28927) sets it only on success. The sibling stores
  initialize it: Backup main.cpp:32198 `bool hasLoaded = false;`, Pursuit
  main.cpp:36804 `bool hasLoaded = false;`. CalloutStore is a **stack
  local in Run()**, so the byte is indeterminate stack content, not BSS
  zero. `loaded` (a `CalloutStoreData` whose fields likewise have no
  initializers, main.cpp:28894) is equally indeterminate.
- **Read site:** main.cpp:31722, first CalloutsTick:
  `if (g_calloutStore && g_calloutStore->hasLoaded) g_co.data = g_calloutStore->loaded;`
  — the adopt path applies **no validation** to `loaded` (the Unpack
  validation only runs inside Load()).
- **Scenario:** a boot with no valid callouts record (first run, or both
  journal slots corrupt) where the stack byte happens to be nonzero →
  the subsystem adopts a garbage frequency and garbage
  responded/offered/code4s counters, bypassing the range checks that
  protect every other path. In practice fresh plugin stacks are usually
  zeroed, which is why this has not bitten on hardware — but it is an
  uninitialized read and the fix is one `= false`.
- **Grade: Logic** (potential garbage-state adoption; no crash path —
  downstream uses are comparisons and counters).

### H-02 — Logic (minor) — a failed Civ Invalidate can resurrect a consumed snapshot once
- **Evidence:** `CivStore::Invalidate()` main.cpp:534–537 discards the
  result: `(void)store.Save(w);`. Callers: FinishRestore main.cpp:1468,
  LockerFinishRestore main.cpp:10722.
- **Scenario:** duty-off restore completes; the Invalidate write fails
  (SD error / card pulled). The pre-restore valid snapshot survives in
  the other journal slot at the older generation. Next boot loads it as
  an interrupted-shift snapshot and re-restores the same civilian —
  reverting any appearance change made after that duty-off, and
  replaying the recovery flow once. Bounded (same snapshot, one extra
  restore), but the consume step is the one civ write whose failure is
  neither checked nor retried.

### H-03 — Logic (minor) — Persons LRU `touch` bumps are not always flushed
- **Evidence:** touch-clock bumps at main.cpp:22232, 22254, 22297 and the
  overlay/hit paths; several bump `touch` without a following Persons
  save, while other mutations (filings, bookings, outcomes) do save.
- **Scenario:** a session of lookups that ends in a crash before the next
  saving mutation → the journaled LRU order is one session stale; the
  next eviction can drop a recently-used record ahead of an older one.
  No corruption, no wrong data — only eviction order.

### H-04 — Logic (minor, crafted corruption only) — TM scene sequence is not CRC-covered and the pick is not wrap-aware
- **Evidence:** scene header CRC covers the payload only (§9);
  `TmPickNewest` main.cpp:19293 uses plain `bSeq > aSeq`.
- **Scenario:** a bit-flip in the older file's seq field (outside the
  CRC) can make the stale scene win the pick; a seq counter wrapping
  2^32 would strand the newer file the same way. The SavedSettings
  stores are immune on both counts (generation is inside the CRC and
  compared wrap-aware). Random corruption overwhelmingly still fails
  the payload CRC or magic — this needs the flip to land in 4 specific
  bytes.

### H-05 — Cosmetic — TM scene save message reports the wrong count; no read-back verify
- **Evidence:** `TmSceneSave` main.cpp:19662 — the confirmation Notify
  prints `g_tm.placedCount` instead of the compacted saved count `w`,
  and unlike `SavedSettings::Save` there is no read-back verification.
  A failed/short write is only discovered at next load (where CRC
  rejection keeps it safe).

### H-06 — Logic (minor, fail-safe direction) — DLS probe cannot distinguish oversize from missing
- **Evidence:** §16 — `DlsProbeSlots` sees only read success/failure; an
  oversize SD config (the norwalksheriff case) presents identically to
  an absent one and the "broken config" indication is not set.
  Behaviour is safe (fallback resolution, never truncate-parse); only
  the diagnostic is wrong.

### H-07 — Cosmetic — Tools menu saves on no-op adjustments
- **Evidence:** `ToolsMenuAdjustRow` calls `Save()` unconditionally,
  including radius presses that the sanitizer clamps to the already-
  current value. Extra SD writes only; the journal's read-back verify
  makes them harmless.

### H-08 — Cosmetic (documentation) — STORAGE-LAYOUT.md / STORAGE-BUDGET.md describe a persistence design that was never built
- **Evidence:** §19. Anyone provisioning an SD card from these docs
  would expect `court-a/b.bin`, `config.txt` and ELS VCF files that the
  build never reads or writes, and would not expect the 13 journal
  stores that actually carry state.

### H-09 — Logic (minor) — the 4-byte boot marker is load-fatal
- **Evidence:** main.cpp:1139 `return scriptSaveFile("initialized.bin", …)`
  is `Initialize()`'s return value; a failed write makes the host reject
  the whole plugin.
- **Scenario:** an SD write hiccup at load (full card, transient error)
  takes down the entire mod over a diagnostic witness file that nothing
  reads. The marker's evidentiary value is real (it proves Initialize
  ran end-to-end), but it is the only store in the tree whose failure is
  fatal rather than degrading.

### H-10 — Cosmetic — stale comments around TM w6
- **Evidence:** the TmStore header comment lists w0–w5 only; the field
  comment at main.cpp:19049 still calls w6 a "spare word" although it
  carries the DUI checkpoint layout (validated, saved, loaded). Code is
  consistent; only the comments lag.

## Non-findings (checked, by design)

- **Duty debounce crash window (~1 s, §2):** documented design; the
  high-value write (civ snapshot) is synchronous, not debounced.
- **DlsPick 32-entry cap (§4):** silent non-persist of a 33rd model's
  pick is stated in the code comment; resolution falls back to default.
- **CpStore w2 Mimic Side (§5):** retired as a *consumer*, still owned
  and reserved in the layout — not reused, exactly as required.
- **Outfit LXP5 (§6):** dormant as designed — Load runs, nothing writes,
  nothing consumes.
- **Plate cache slot-0 recycle (§17):** bounded session-cache quirk;
  records re-derive deterministically from the plate.

## Per-store verdict summary

| Store | Symmetry | Corruption | Verdict |
|---|---|---|---|
| Boot marker | n/a (write-only) | n/a | OK; load-fatal coupling (H-09) |
| LXP1 Duty | symmetric, 8/8 words | defaults stand | OK; ~1 s debounce window, documented |
| LXP2 Civ | symmetric | slot-fallback | OK except H-02 (failed Invalidate) |
| LXP3 DlsPick | symmetric | per-entry drop | OK; 32-cap documented |
| LXP4 Cp | symmetric | per-field defaults | OK; w2 retired-but-reserved |
| LXP5 Outfit | n/a (dormant) | n/a | OK — truly dormant, layout frozen |
| LXP13 LastDuty | symmetric | whole-record reject | OK — strictest in tree |
| LXP6 TM | symmetric | defaults stand | OK; stale comments (H-10) |
| TM scenes ×4 | symmetric | whole-file reject | OK except H-04/H-05 (seq/verify) |
| LXP7 Persons | symmetric | per-record skip | OK except H-03 (touch flush) |
| LXP8 Docket | symmetric | per-case skip | OK |
| LXP9 Tools | symmetric | sanitized | OK; H-07 cosmetic |
| LXP10 Callouts | symmetric | whole-record reject | **H-01: uninitialized `hasLoaded`** |
| LXP11 Backup | symmetric, bit-pack clean | whole-record reject | OK |
| LXP12 Pursuit | symmetric | counters reset | OK |
| DLS SD read | n/a | fail-safe, no truncation | OK; H-06 diagnostic only |
| Plate cache / VehSearchMem / garage | session-only as designed | n/a | OK — none journaled |

**Word collisions: none** — no tag is shared, and no word in any store is
written by two systems. Written-but-never-read words are all declared
spares/padding (Civ 121–127, DlsPick 65–71, Cp 4–7, Outfit r13–15 ×16,
TM 7, Persons/Docket 241–255, Tools 6–7, Callouts 4–7, LastDuty 10–15),
plus the entirety of dormant LXP5.
