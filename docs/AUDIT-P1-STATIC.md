# AUDIT — Phase 1: Static (2026-10-19)

Read-only audit of the Pursuit build: **675,840 B, SHA256
`2aecb13a…`, ModuleId `b660f126…`** (verified on disk before any
work). Source: `src/main.cpp` (27,805 lines) + generated headers.
No code was edited and the shipped NRO was not rebuilt. Every
claim below cites a file/line, a census count, or a check that
was actually run; the scripts live in the audit session and are
described precisely enough to re-run.

Companion docs: AUDIT-P2-DYNAMIC.md (state machines,
interactions, inputs, failure injection) and
AUDIT-FLAW-REGISTER.md (every finding, triaged).

## 1. Native census

Method: every `NS::NAME(` token in `src/main.cpp` + `src/api.h`
extracted mechanically (1,510 call sites, **234 distinct game
natives**), each cross-checked three ways — the SDK wrapper in
`ScriptHookV-NX/include/natives.h` (8,539 wrappers parsed), the
host's `sdk/native-index.json` (8,540 entries: hash +
`registered` flag + signature), and dev_ng's declarations
(8,574 natives parsed from the 67 `commands_*.sch` files).

- **232 of 234 are clean across all three sources**: wrapper
  present, index `registered: true`, and the hash identical in
  natives.h, the index, and dev_ng.
- **0 hash mismatches** (an apparent 10 in the first pass were
  leading-zero formatting in the index JSON; integer comparison
  closes them all).
- **0 unknown natives** (nothing called that lacks a wrapper).
- **0 natives missing from dev_ng.**

The two exceptions, both handled by design:

| Native | Status | Evidence |
|---|---|---|
| `HUD::IS_TEXT_FONT_LOADED` (0x6828b4b08d3d122d) | index `registered: false` | Called only at main.cpp:2031, inside `EnsureMenuTitleFont`, **after** `nativeIsAvailable(hash)` returns true for both font natives (main.cpp:2028–2033). If the host doesn't register them, the calls never execute; the menu sets font 4 regardless (the block comment at 2015–2022 states this contract). |
| `HUD::LOAD_TEXT_FONT` (0xd5d9531c1640e0bd) | index `registered: false` | main.cpp:2032, same gate. |

Signature-shape comparison (second pass): for all 234, the
SDK wrapper's parameter list was compared against dev_ng's
declaration by width class (INT / BOOL / F32 / PTR / VEC3).
**0 hard divergences, 0 argc mismatches** (an argc or type
error would also fail compilation — the tree builds). The
apparent hits decompose into two benign classes, verified by
reading the printed pairs: dev_ng `MODEL_NAMES` parameters
(13 natives — REQUEST_MODEL, CREATE_VEHICLE, CREATE_PED, …)
are the 32-bit model hash the SDK types as `Hash`; and
dev_ng `FLOAT` parameters carrying enum defaults (23 — task
blend ratios, anim deltas, …) are F32 on both sides. 70
same-width BOOL↔INT pairs remain (register-identical; the
SDK's typed wrappers govern what the compiler accepts).

Probe discipline: `nativeIsAvailable` appears 183 times in
main.cpp — subsystem native sets are probed into structs
(g_sn, g_p2n, g_cun, DutyNat, …) and features arm only when
their set resolves; this is the mechanism that makes the two
unregistered font natives harmless and that fails features
dark instead of crashing (see P2 §5).

Own API surface: 14 custom natives registered in one table
(main.cpp:782–796, `registerCustomNative` loop), invoked by
the plugin itself at 21 sites (self-test + duty toggles) —
all `LxApi::*` constants, no raw hashes.

## 2. Budgets

From `build/plugin.elf` (aarch64-none-elf-size -A):

| Section | Bytes |
|---|---|
| .text | 450,304 |
| .rodata | 92,016 |
| .data | 77,408 |
| .bss | 462,848 |
| NRO file | 675,840 |

Host caps (ScriptHookV-NX v1.1): 2 MiB per plugin image/BSS.
Loaded image ≈ 675,840 B; **image + BSS ≈ 1,138,688 B of
2,097,152 B — headroom ≈ 958 KiB (46%)**. No subsystem is
within reach of the cap.

BSS inventory (nm --size-sort, top contributors): the DLS
memory scanner owns the top three — `g_dmRegions` 262,144 B
(the region table for the 2.8 GB scan), `g_dmChunk` 65,536 B,
`g_xmlWork` 65,536 B (config parse work buffer). Everything
else is ≤ 8 KiB per object (`g_dlsCache` 5,728; the two TM
scene buffers 7,008 each; `g_tmRecs` 7,000; `g_recCases`
1,536). All fixed arrays are gameplay-sized pools with named
caps (16 personas, 40 person records, 48 cases, 250 TM props,
64 doors, 32-event journal, 8-slot blip graveyard); no heap
allocation exists in the plugin's own code. Descriptor/table
data is `static const` (image, not BSS) throughout — verified
for the generated headers and the descriptor tables.

## 3. Static-table integrity

Counts re-derived from the shipped headers/source this pass
and compared against what the boot self-test asserts:

| Table | Audit count | Self-test / doc claim | Verdict |
|---|---|---|---|
| Agencies (data_tables.h) | 16 | 16 (PHASE1 line) | ✓ |
| Stations | 11 | 11 | ✓ |
| Loadouts | 30 (PHASE1 line prints it) | 30 | ✓ |
| Door models (door_models.h) | `kDoorModelCount = 746` | 746 | ✓ (but see register G-03: no boot line asserts it) |
| DLS fleet (kDlsFleet, main.cpp:4872) | 16 models, settings {1,2,4,5,6,7,8,12,13} (9), 20 colors each | fleet test 16/16 ×2; run-6.1 9 blocks | ✓ |
| DLS corpus (dls-import/) | 31 XML files on disk; the parser corpus is 22 configs / 68 (file,model) bindings (DLS-IMPORT-TEST.md); norwalksheriff.xml + dlcvehicles.xml + stock-hunt copies are outside it | 22 / 68 bit-exact | ✓ |
| CompuLite charges | `kClChargeCount = 255`, groups 22 | 255 / 22 | ✓ |
| CompuLite citations | 118, groups 9 | 118 / 9 | ✓ |
| Item pools | PatDown 63 (35 drawable), Vehicle 98 (67 drawable) | 63 / 98, draws 35 / 67 | ✓ |
| §19 offence→citation map | 15 offences, all mapped to fined citations (self-test `clMapOk`) | 15 | ✓ |
| TM catalog (tm_tables.h) | `kTmCatalogCount = 47`, families 3/9/9/15/5/6 | 47 | ✓ |
| Duty points | 11 (kStations order), garage cams 6 | 11 / 6 (PHASE4 line) | ✓ |
| Vehicle selection | 21 vehicles total, NYSP snow pair last | 21 (PHASE4 line) | ✓ |
| Outfit families / entries | 65 / 144 | 65 / 144 (PHASE4 line) | ✓ |
| Callout zones (callout_tables.h) | 94 (43 city / 48 county / 3 none) | 94 | ✓ |
| MVA spot tables | 315 + 150 spots | ≥100 / ≥50 asserted | ✓ |
| Callout descriptors (main.cpp:21169) | **83 rows: tier 1 = 60, tier 2 (T1.5) = 9, tier 3 (T2) = 14; archetypes {A1 22, A2 9, A3 4, A4 12, A5 6, A6 24, A7 4, A8 2}** | `CalloutsTableSelfTest` (main.cpp:23851) asserts exactly t1=60, t15=9, t2=14 and the same arch vector | ✓ counts — but the struct/table comments are stale (register C-01) |
| Backup matrix (backup_tables.h) | 11 types × 6 regions = 66 cells, capability flags {7,7,3,3,7,7,1,1,0,0,0}, 66 division defs with spawn distances / veh weights / pax | 11×6 + flags (B3/B4) | ✓ |
| Backup zones (PHASE10) | matrix + flags + zone integrity asserted at boot | — | ✓ |

## 4. Persistence audit

Surfaces: **12 journaled SavedSettings stores (LXP1–LXP12) +
4 TM scene journals + the `initialized.bin` marker**. All 12
stores ride the SDK's `SavedSettings<Words>` (include/shv/
settings.h, read in full this pass):

- Record = {tag, schema, generation, count, words[], crc32}.
  `Read()` validates **exact size + tag + schema + count +
  CRC32**; any failure makes that slot simply invalid.
- `Load()` picks the newer valid generation of the A/B pair;
  **both invalid → returns false and caller defaults stand** —
  corruption can only ever produce defaults, never garbage.
- `Save()` writes the other slot, then **reads it back and
  verifies generation + every word** before committing.
- Schema is the version field: a version mismatch rejects the
  record wholesale (defaults). Cross-build behaviour is
  therefore: old file → clean defaults, no crash, no
  half-valid state. (LXP1 duty state is schema 2; a schema-1
  file from the Phase 1 era loads as defaults = off duty,
  which the boot rule handles as a normal cold start.)

| Tag | Store | Words | Load-path validation (this pass) |
|---|---|---|---|
| LXP1 | duty state (v2) | 8 | pack/unpack in the core; boot rule forces OFF + recovery (§P2) |
| LXP2 | civ snapshot | 128 | snapshot validity word gates the whole restore |
| LXP3 | DLS picks | 72 | per-model slots re-parsed lazily; bad pick degrades to Embedded |
| LXP4 | Custom Pullover knobs | 8 | indices clamped at unpack |
| LXP5 | outfit picks | 256 | picks re-validated against live ped counts at apply; misfit degrades to Default |
| LXP6 | TM settings | 8 | booleans/indices coerced at unpack |
| LXP7 | person records | 256 | unpack skips seed-0, clamps license ≤ 5 (read this pass) |
| LXP8 | court docket | 256 | unpack range-checks kind/idx against the live tables (read this pass) |
| LXP9 | Tools settings | 8 | **ToolsUnpack sanitizes every field** (booleans coerced, mode clamped 0–3, threshold via ToolsSanitizeThresh, main.cpp ≈20224) |
| LXP10 | callouts | 8 | loaded through CalloutsTick's first-tick adopt; defaults = frequency Normal, counters 0 |
| LXP11 | backup settings | 4 | bitfield pack; partner/auto-dispatch flags |
| LXP12 | pursuit stats | 4 | counters only; no state machine reads it |
| — | TM scenes ×4 slots | raw journal | **own format**: header {magic "LXTM", seq, count, crc32} + 28 B records; `TmSceneParse` (main.cpp ≈14966) checks magic, count ≤ 250, exact length, CRC32; journal picks the newest valid file; corrupt → slot reads empty |

**No store's load path can produce a half-valid state**: each
unpack either validates per-field (clamp/skip/coerce) or the
record is rejected by the journal layer before unpack runs.
Eviction rules (persons LRU-with-no-pending, docket
oldest-decided, pending never evicted) were re-read in the
CompuLite section and match COMPULITE.md.

One structural note for Phase 4: there is **no migration
path** — a schema bump discards the old record by design.
For gameplay settings that is safe; if a future store ever
holds something the player would grieve (court history is
the closest), the bump needs an explicit decision, not an
accident.

## 5. Self-test coverage map

The boot self-test prints **48 PHASE lines** (extracted
mechanically) and counts every check into passed/failed:

| Lines | Subsystem | Lines | Subsystem |
|---|---|---|---|
| PHASE0 ×8 | API v0/v1 + persona store | PHASE6 ×4 | CompuLite tables, items, records roundtrip, §19 map |
| PHASE1 ×6 | tables, duty boot, snapshot, menu, ON_ENTER_MP | PHASE7 ×3 | Tools store, ALPR consult, radar zones |
| PHASE2 ×8 | DLS parser/corpus/cycle, garage stations, dlsmem live rows | PHASE8 ×3 | Custody dropoffs, arrests roundtrip, transport models |
| PHASE3 ×2 | CP store, persona pullable | PHASE9 ×3 | Callout descriptors, store, machine dry-run |
| PHASE4 ×3 | duty points/cams, vehicles+snow, outfits | PHASE10 ×3 | Backup matrix, registry dry-run, region pick |
| PHASE5 ×2 | TM catalog (47 + valid), scene roundtrip | PHASE11 ×3 | Pursuit latch, phase profile, T2 counts |

**Print integrity (the PHASE9 wart class)**: all 75
`TestReport` fields were swept mechanically — fields the
writer reads (`WriteSelfTestFile`, main.cpp:10331, alias `t`)
vs fields assigned anywhere (`g_testReport.X =`). **Read-
but-never-assigned = ∅** on the current tree, including the
PHASE10/11 fields added since the fix. One write-only field:
`coT2` is captured but printed via PHASE11's `puT2` instead
(register C-02, harmless).

**Coverage gaps** (the prep's rule: a subsystem with no
counted, printed lines is a flaw — register G-03):

- **DoorLock** — no PHASE line asserts the 746-model catalog
  or its sortedness, yet DoorLock binary-searches it
  (main.cpp:3946). A generator slip would degrade door
  targeting silently.
- **Headlight handler** — its three natives are probed at
  runtime and the handler arms conditionally; no boot line
  reports the arming state.
- **Stop services (tow/insurance)** — the service machine has
  no counted line of its own (it rides the pullover section;
  PHASE3's two lines cover the CP store + pullable only).
  Pullover coverage overall is the thinnest of any major
  subsystem: 2 lines for the whole Phase 3 stack.

## 6. Dead code / TODO census

- **TODO / FIXME / XXX / HACK: 0** in the whole tree
  (src/, tools/, build.sh).
- **Function census**: 742 top-level definitions in
  main.cpp; a reference count leaves 16 never-called names,
  **all explained**: the 14 `H_*` API handlers + `Initialize`
  are referenced by pointer in the registration table
  (main.cpp:782–796), and `Run` is the host's ScriptMain
  entry. Zero genuinely dead functions. (Spot-verified:
  EnsureMenuTitleFont called at 2396, MenuCharEm at
  2129/2467, NotifyDoor at 4688.)
- **Retired menu pages 1, 2, 7** are excluded from the cycle
  by `MenuPageInMenu` (page 1 = DLS, moved under Tools
  page 13; 2 = garage page, replaced by the scene; 7 =
  Driver subpage, replaced by Traffic Stop page 11). Their
  draw/dispatch arms remain as defensive defaults —
  unreachable, deliberate, and commented as retired at the
  gate. Census item only (register C-03).
- **Stale comments (register C-01)**: the `CalloutDesc`
  struct comment (main.cpp:21153) documents tier as
  "1 = Tier 1 launch, 2 = Tier 1.5" and the table banner
  (21162–21165) says "Tiers 2/3/4 are NOT here" — since the
  Pursuit build, tier value 3 in the same array IS Tier 2
  (14 rows; the self-test at 23851 names it). Code and test
  agree; only the comments lag.
- Retired mechanisms with live remnants: **none found**.
  The Route A DLS code, the ELS engine, and the SanScript
  era are absent from the tree (earlier sections' comments
  document their removal at the time).

## 7. Phase 1 verdict

Static health is high: the native surface is fully
registered and hash-consistent; signatures agree; budgets
sit at ~54% of cap; every generated table's counts match
its self-test's assertions; persistence cannot load garbage
by construction. The findings are one latent input defect
(carried, §21.5), one interaction defect found by Phase 2,
three self-test coverage gaps, and cosmetic drift — see the
register. Nothing in Phase 1 blocks the Phase 3 soak.
