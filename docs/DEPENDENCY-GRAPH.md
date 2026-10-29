# LSPDNX — Dependency graph: measurement + change proposals

Dependency-graph phase, step 1 (measure + propose only), 2026-10-26.
**Nothing in this document had been implemented at measurement
time.** Every proposal is a gate input: StarkillerVv approves
changes individually before any edit. (Status since: **P1–P8
were approved, applied under the full gate sequence on
2026-10-26, and accepted** — see the OBSERVED blocks in
the P1–P8 entries and `.campaign/depgraph/RESULTS.md`.
After P4, the campaign was extended by the user's
2026-10-26 authorization to five individually gated
experiments, P5→P9, run in that order, each rebased on the
latest accepted state and each starting only after the
preceding gate is accepted. P9's patch was prepared as a
line-by-line inventory
(`.campaign/depgraph/P9-PATCH-INVENTORY.md`), whose two
flagged remedies (A1 + B1) the user approved before
authorizing execution: **P9 was executed under the full
gate sequence on 2026-10-26 — all gates PASS, pending the
user's acceptance.** With P9 the campaign's nine gates are
complete pending that acceptance.)

**Final status (closeout, 2026-10-26): P9 was ACCEPTED by
StarkillerVv on the reported evidence. The dependency-graph
campaign is COMPLETE — all nine gates P1–P9 executed,
accepted, and applied; the final tree (Phase 2 freeze + the
17-file union of accepted deltas) reproduces the frozen
baseline NRO byte-identically, verified again at closeout.
The cumulative record — per-gate measured results,
predictions vs observations, the register of disclosed
corrections, methodological findings, and the accepted
residual floor (core.h's full-graph touch cost and the five
load-bearing headers whose fan-in did not move) — is
`.campaign/depgraph/CLOSEOUT.md`. The header paragraphs
above are preserved as written during the campaign,
including their interim statuses; this paragraph supersedes
them as the document's current status.**

Baseline throughout: final stamped NRO 921,600 B, SHA-256
`71984a4bb6e444b034ef85d4d8c990c89fb38b8e15c6911caa3817134c1aa45c`.
Tree state at measurement: `src/` 48/48 against the Phase 2 freeze
manifest; `build-inc.sh` no-op run reports 0 compiles, provenance
verified (stamped) — the `.d` set below is the sealed cache's own.

## Method (what every number below rests on)

- **Fan-in / dep sets:** the compiler-generated dependency files in
  `build-inc/obj/` (GCC `-MD -MP`, the integrated driver's cache).
  Only the real `.o` rules were parsed; the `-MP` phony targets were
  excluded (they otherwise double-count).
- **Rebuild cost of touching a header** = sum of the measured compile
  times of its dependent TUs. Per-TU times are reused from
  `docs/BUILD-AUDIT.md` (measured 2026-10-25 on this same frozen tree
  and toolchain; not re-measured here). Link + elf2nro + stamp ≈ 0.2 s
  is excluded from the sums. Cross-validation against executed wall
  clocks: custody.h touch measured **58.8 s** wall in Phase 3 vs
  58.12 s summed here; compulite_tables.h **32.4 s** wall vs 31.81 s
  summed. The sums are compile-only and run ~0.5 s under wall.
- **"Actually uses"** = word-boundary references, in the TU's `.cpp`
  (comments stripped), to identifiers declared by that header
  (types, prototypes, externs, constexpr scalars, enumerators —
  extracted mechanically per header). Symbol attribution is
  unambiguous: **zero** identifiers are declared by more than one of
  the analysed headers. Cross-checked against object-level evidence:
  `nm -u` undefined symbols of each `build-inc/obj/*.o`, demangled
  and matched to the same identifier sets. Where the two disagree,
  both readings are stated.
- **core.h self-usage** = the same grep over core.h's own text
  (include lines excluded), with line numbers, classified by whether
  the reference sits inside one of the 13 position-pinned store
  structs (FaceStore 288–348, CpStore 350–397, OutfitStore 401–411,
  LastDutyStore 495–525, ToolsStore 572–600, PersonsStore 608–629,
  DocketStore 631–649, TmStore 685–713, CalloutStore 723–745,
  BackupStore 898–920, PursuitStore 923–945, DlsPickStore 951–958,
  CivStore 1013–1041).
- **In-class body census** per header: targeted grep for both
  multi-line (`) {` at line end) and single-line (`) { … }`) function
  bodies — the content class the Phase 2 gate proved position-
  sensitive (vague-linkage emission order, step-3a STOP).

Reference per-TU compile times (BUILD-AUDIT): backup_pursuit 7.41,
selftest 5.75, duty 5.52, callouts 5.05, dls_mem 4.67,
traffic_manager 4.42, custody 4.30, ped_menus 3.99,
records_computelink 3.79, pullover 3.12, core 2.70, tools 2.30,
dls 1.83, doorlock 1.66, menu 1.61 (project total 58.12 s);
plugin_api 0.25, plugin_start.s 0.01, svc.s 0.01.

---

## 1. The graph

### 1.1 Fan-in — project headers (dependent TUs and touch cost)

Every project TU includes `core.h`; core.h includes 17 project
headers (lines 11–720, §1.2). Anything core.h carries therefore has
fan-in 15 by construction, whatever its real use is.

| Header | Reached via | TUs | Touch cost |
|---|---|---:|---:|
| core.h | direct, all 15 TUs | 15 | 58.12 s |
| api.h (project shim over SDK) | core.h:11 (+ core/selftest direct) | 15 | 58.12 s |
| uniform_tables.h | core.h:12 (+ core/selftest/duty direct) | 15 | 58.12 s |
| tm_tables.h | core.h:13 (+ core/selftest/tools direct; TM/duty via core.h) | 15 | 58.12 s |
| dui_tables.h | core.h:14 (+ core/selftest/TM/duty direct) | 15 | 58.12 s |
| core_types.h | core.h:39 (+ core_state.h) | 15 | 58.12 s |
| records.h | core.h:46 | 15 | 58.12 s |
| core_state.h | core.h:113 | 15 | 58.12 s |
| doorlock.h | core.h:118 | 15 | 58.12 s |
| duty.h | core.h:197 | 15 | 58.12 s |
| selftest.h | core.h:249 | 15 | 58.12 s |
| dls.h | core.h:539 (+ dls_mem.h) | 15 | 58.12 s |
| traffic_manager.h | core.h:559 | 15 | 58.12 s |
| menu.h | core.h:562 | 15 | 58.12 s |
| pullover.h | core.h:564 | 15 | 58.12 s |
| tools.h | core.h:571 | 15 | 58.12 s |
| backup_pursuit.h | core.h:681 | 15 | 58.12 s |
| custody.h | core.h:718 | 15 | 58.12 s |
| callouts.h | core.h:720 | 15 | 58.12 s |
| names.h | **direct, all 15 TUs** (not via core.h) | 15 | 58.12 s |
| compulite_tables.h | direct ×7 (core, selftest, records, callouts, backup, pullover, ped_menus) | 7 | 31.81 s |
| data_tables.h | direct ×6 | 6 | 31.10 s |
| loadout_tables.h | direct ×5 | 5 | 26.05 s |
| dls_mem.h | direct ×5 (core, dls, dls_mem, duty, selftest) | 5 | 20.47 s |
| dutyflow_tables.h | direct ×4 | 4 | 18.64 s |
| backup_tables.h | direct ×3 | 3 | 15.86 s |
| dw_tables.h | direct ×3 | 3 | 15.86 s |
| callout_tables.h | direct ×3 | 3 | 13.50 s |
| door_models.h | direct ×3 | 3 | 10.11 s |

SDK side, for context: `script.h` and everything under it
(`natives.h`, `nativeCaller.h`, the libstdc++ headers) also sit at
fan-in 15 via core.h:9 and core_types.h. They are not project
headers and carry no proposals here.

### 1.2 Fan-out

- **core.h (1,238 lines) includes 20 headers:** `script.h` (SDK),
  `shv/settings.h` (SDK), `api.h`, `uniform_tables.h`, `tm_tables.h`,
  `dui_tables.h` (lines 9–14), then interleaved with its own
  declarations: `core_types.h` (39), `records.h` (46),
  `core_state.h` (113), `doorlock.h` (118), `duty.h` (197),
  `selftest.h` (249), `dls.h` (539), `traffic_manager.h` (559),
  `menu.h` (562), `pullover.h` (564), `tools.h` (571),
  `backup_pursuit.h` (681), `custody.h` (718), `callouts.h` (720).
- **The domain headers are leaves.** None of records / doorlock /
  duty / selftest / dls / traffic_manager / menu / pullover / tools /
  backup_pursuit / custody / callouts includes anything. The only
  non-leaf project headers are `core_types.h` (`<cstdint>`,
  `script.h`), `core_state.h` (`core_types.h`) and `dls_mem.h`
  (`dls.h`).
- **Declaration-level cross-references between headers** (header A's
  own text mentions header B's symbols): every domain header's
  declarations mention `core_types.h` symbols (PersonaRec / StrBuf —
  1–6 mentions each); `traffic_manager.h` mentions `tm_tables.h`
  once; `menu.h` mentions `dls.h` once (SceneState's field
  initializers use `kDlsStageDefault` — the dependency Phase 2
  step 6g caught); `dls_mem.h` mentions `dls.h` 4× (and includes it).
  Consequence for any direct-include change: the include must land
  **after** `core.h` in the TU (core.h supplies core_types first),
  which is the placement every proposal below specifies.

### 1.3 The transitive picture / parse volume

Every project TU parses **40–49 dependency files, 1.87–2.15 MB**,
of which 21–30 files are project headers. The single largest input
is the SDK's `natives.h` — **1,366,275 B, roughly two-thirds of
every TU's parse volume** — reached via `script.h`. The project
side of that volume is core.h (48,840 B) plus the 17 headers it
carries plus the TU's own direct table headers (compulite_tables.h
35,709 B in its 7 consumers, callout_tables.h 31,910 B in 3, etc.).
This phase's proposals do not attack parse volume (the headers are
small next to natives.h); they attack **rebuild-set size on header
touches**, which is where the measured 58.8 s custody wall came
from.

---

## 2. The core.h problem, precisely

**Mechanism.** Phase 2 distributed core.h's declarations into
domain headers but left `#include` of each one inside core.h, at
the position its declaration block used to occupy. Every project TU
includes core.h. Therefore every TU's `.d` lists every domain
header, and the incremental driver — correctly, given the graph —
rebuilds all 15 TUs (58.12 s of compile) when **any** domain header
changes. The dependency is real in the graph and mostly false in
the code: the table below is the gap, per header, between
"depends via core.h" (15 for all) and "actually references the
header's declarations" (grep + nm, method above).

| Header | Depends | Actually uses | Non-using TUs | core.h self-refs (in pinned stores) |
|---|---:|---:|---|---:|
| core_types.h | 15 | 14 | doorlock | 28 (0 — core.h's own later text: PersonaRec/StrBuf) |
| core_state.h | 15 | 14 | dls | 4 (4 — FaceStore/CivStore bodies use its externs) |
| records.h | 15 | 12 | doorlock, dls, menu | 26 (26) |
| doorlock.h | 15 | **8** | tools, records, custody, dls, dls_mem, ped_menus, menu | **0** |
| duty.h | 15 | **9** | tools, records, traffic_manager, custody, callouts, dls | 6 (name matches at the store *definitions* — see P2) |
| selftest.h | 15 | **4** | 11 TUs (all but selftest, core, callouts, backup_pursuit) | **0** |
| dls.h | 15 | 9 | doorlock, records, traffic_manager, custody, callouts, backup_pursuit | 9 (3 in DlsPickStore + 6 in core.h's own DLS prototypes, L1048–1129) |
| traffic_manager.h | 15 | 9 | doorlock, custody, dls, dls_mem, pullover, ped_menus | 18 (18 — TmStore) |
| menu.h | 15 | 14 | dls | **0** |
| pullover.h | 15 | 13 | dls, dls_mem | **0** |
| tools.h | 15 | 9 | doorlock, traffic_manager, custody, dls, dls_mem, pullover | 5 (5 — ToolsStore) |
| backup_pursuit.h | 15 | 10 | doorlock, records, custody, dls, dls_mem | 16 (16 — Backup/Pursuit stores) |
| custody.h | 15 | **10** | tools, records, dls, dls_mem, duty | **0** |
| callouts.h | 15 | 12 | records, dls, dls_mem | 9 (8 in CalloutStore + `kCalloutDescs` data definition, L790) |
| uniform_tables.h | 15 | 3 | 12 TUs | 5 (5 — LastDutyStore array bounds) |
| tm_tables.h | 15 | 5 | 10 TUs | 1 (1 — TmStore array bound) |
| dui_tables.h | 15 | 2 | 13 TUs | 1 (1 — TmStore array bound) |

Reading notes:

- Reference counts behind "actually uses" (heaviest per header):
  custody.h — custody.cpp 773, backup_pursuit 44, callouts 29;
  traffic_manager.h — traffic_manager.cpp 795; pullover.h —
  ped_menus 507, pullover.cpp 373, backup_pursuit 106, custody 97
  (custody genuinely interoperates with stop state: `g_sn` 45 refs,
  `g_stop` 7); menu.h — duty 187 (`g_scene` 141: the garage/selector
  scenes), menu.cpp 175, ped_menus 86; dls.h — dls_mem 147,
  selftest 139. The nm cross-check agrees with the grep sets on
  every header (e.g. custody functions are undefined in exactly the
  grep-positive TUs' objects; duty.o has **no** undefined custody
  symbols, matching its grep-zero).
- **The five zero-self-ref domain headers** — doorlock, selftest,
  menu, pullover, custody (core.h references none of their symbols
  anywhere) — are pure passengers in core.h. duty.h is a sixth,
  with the one nuance detailed in P2. These are the only headers
  whose core.h include can be removed by include-graph edits alone.
- Everything else core.h carries is load-bearing **for core.h
  itself**: the pinned store structs' in-class bodies call the
  records / traffic-manager / tools / backup-pursuit pack functions
  and use their types and constants; CalloutStore plus core.h's own
  `kCalloutDescs` table definition pin callouts.h; LastDutyStore and
  TmStore array bounds pin the three table headers (the same
  conclusion Phase 2 step 9 reached by failed removal — here
  re-verified line-by-line).
- Two vestigial **direct** includes, independent of core.h:
  `names.h` is included by all 15 TUs but referenced only by
  records_computelink (3 refs) and pullover (3) — the name
  generation lives there; the other 13 includes are dead.
  `dls_mem.h` is included by dls.cpp, which references none of its
  declarations (grep-zero after comment stripping; `12-dls.cpp.o`
  contains no DlsMem symbols, defined or undefined) — the Phase 2
  step-8 consumer list is 5 on paper, 4 in fact.

---

## 3. Ranked change proposals

Risk classes: **A** = include-graph only (no declaration moves; the
header's content is order-inert — no function bodies — so its
stream position cannot reorder emitted code; hash gate still
mandatory per campaign rules). **A′** = include-graph only, but the
header contains in-class bodies, so position sensitivity cannot be
excluded by inspection — the hash gate is a genuine test.
**B** = moves declarations (Phase 2 discipline: hash gate, one
step, STOP on difference). "After" costs assume today's using
sets; a TU that later starts using a header joins its rebuild set,
and the compiler enforces the include (a missing include is a
build error, never silent staleness).

### P1 — doorlock.h out of core.h  ·  class A  ·  save ≈ 22.5 s per doorlock.h touch

- **Problem:** doorlock.h (23 lines of declarations) rebuilds all
  15 TUs (58.12 s) though 7 TUs never reference it and core.h itself
  references none of it.
- **Change:** delete `#include "doorlock.h"` from core.h (line
  118); add `#include "doorlock.h"` after the core.h include in
  the 8 using TUs: doorlock.cpp (owner), core, traffic_manager,
  callouts, backup_pursuit, duty, pullover, selftest.
- **Benefit (predicted):** touch cost 58.12 s → **35.63 s**
  (8 TUs). Also the pattern-proof for P2–P5: smallest header,
  zero bodies, zero core.h self-refs.
- **Rollback:** restore the core.h line, remove the 8 added lines
  (one revert).
- **OBSERVED (gate run 2026-10-26, `.campaign/depgraph/
  RESULTS.md`): APPLIED — all gates PASS.** Touch of doorlock.h
  rebuilds exactly the predicted 8 TUs (wrapper-verified);
  observed compile sums, same session: original graph 59.00 s
  (15 TUs) → P1 graph 38.08 s (8 TUs) = **observed saving
  20.92 s** (run spans 60.54 s → 39.25 s, saving 21.29 s) vs
  22.49 s predicted. Clean reference build and incremental
  build both reproduce the baseline NRO hash exactly; rollback
  was executed and restored the 15-TU behaviour (and the
  pre-P1 sealed ELF hash) before P1 was re-applied
  byte-identically as the final state.

### P2 — duty.h out of core.h  ·  class A  ·  save ≈ 21.7 s per duty.h touch

- **Problem:** same shape: 6 TUs never reference duty.h; core.h's
  6 apparent references are the *definitions* of FaceStore /
  OutfitStore / LastDutyStore matching duty.h's forward
  declarations — a definition does not consume a forward
  declaration, and the store-pointer externs duty.h declares
  (`g_faceStore` etc.) are referenced by `.cpp` files, not by
  core.h's text (verified line-by-line, §2).
- **Change:** delete core.h line 197; add the include after core.h
  in the 9 using TUs: duty.cpp (owner), core, selftest, menu,
  dls_mem, ped_menus, doorlock, backup_pursuit, pullover.
- **Benefit (predicted):** 58.12 s → **36.43 s** (9 TUs).
- **Rollback:** one revert, as P1.
- **OBSERVED (gate run 2026-10-26, `.campaign/depgraph/
  RESULTS.md` P2 section): APPLIED — all gates PASS.** Touch
  of duty.h rebuilds exactly the predicted 9 TUs
  (wrapper-verified); the post-P2 set's observed compile sum
  is 36.09 s vs 36.43 s predicted. Observed-vs-observed,
  same session: P1 graph 63.45 s (15 TUs) → P2 graph 36.09 s
  (9 TUs) = **observed saving 27.36 s** (the 15-TU set ran
  slower this session than the 58.12 s audit basis — per-TU
  drift; the priced set matched its prediction). Clean
  reference build and incremental build both reproduce the
  baseline NRO hash exactly; rollback to the P1 state was
  executed and proven (manifest delta back to exactly P1's
  9 files, applied-diff hash 366ad287…, duty.h touch back
  to 15, doorlock.h touch still 8) before P2 was re-applied
  byte-identically (regenerated diff hash-identical to the
  Gate 1 diff, 74d1303a…) as the final state.

### P3 — custody.h out of core.h  ·  class A  ·  save ≈ 18.1 s per custody.h touch

- **Problem:** the Phase 3 headline case — custody.h edits cost a
  measured 58.8 s wall — though 5 TUs (tools, records, dls,
  dls_mem, duty) never reference a custody declaration and core.h
  references none.
- **Change:** delete core.h line 718; add the include after core.h
  in the 10 using TUs: custody.cpp (owner), backup_pursuit,
  callouts, core, ped_menus, menu, selftest, pullover,
  traffic_manager, doorlock.
- **Benefit (predicted):** 58.12 s → **40.01 s** (10 TUs). The
  saving is capped by genuine use: custody state is referenced
  across the interaction layer, so this header's floor is
  high — stated plainly so the number isn't oversold.
- **Rollback:** one revert, as P1.
- **OBSERVED (gate run 2026-10-26, `.campaign/depgraph/
  RESULTS.md` P3 section): APPLIED — all gates PASS.** Touch
  of custody.h rebuilds exactly the predicted 10 TUs
  (wrapper-verified); the post-P3 set's observed compile sum
  is 40.18 s vs 40.01 s predicted. Observed-vs-observed,
  same session: P1+P2 graph 58.25 s (15 TUs) → P3 graph
  40.18 s (10 TUs) = **observed saving 18.07 s** (predicted
  saving 18.11 s). Clean reference build and incremental
  build both reproduce the baseline NRO hash exactly;
  rollback to the P1+P2 state was executed and proven
  (manifest delta back to exactly the 12-file union,
  doorlock.h touch back to 8, duty.h touch back to 9,
  custody.h touch back to 15) before P3 was re-applied
  byte-identically (regenerated diff hash-identical to the
  Gate 1 diff, 410d0a53…) as the final state.

### P4 — selftest.h out of core.h  ·  class A′  ·  save ≈ 37.2 s per selftest.h touch

- **Problem:** the largest gap in the graph — only 4 of 15 TUs
  reference selftest.h (selftest itself, core, callouts,
  backup_pursuit — the last three write into `g_testReport` /
  call `WriteSelfTestFile`), yet every TU rebuilds on a touch.
- **Change:** delete core.h line 249; add the include after core.h
  in selftest.cpp (owner), core, callouts, backup_pursuit.
- **Benefit:** 58.12 s → **20.91 s** (4 TUs) — the biggest single
  saving available in this phase.
- **Risk flag:** `SelfTest` carries three in-class bodies
  (`Check` / `Check1` / `Check2`, selftest.h:131–133). Only
  selftest.cpp calls them (inside `Step()`), but their emitted
  position relative to other vague-linkage bodies in the using
  TUs cannot be cleared by inspection. Run this as its own gated
  step, after P1 has proven the pattern; a hash difference stops
  it without prejudice to P1–P3.
- **Rollback:** one revert, as P1.
- **OBSERVED (gate run 2026-10-26, `.campaign/depgraph/
  RESULTS.md` P4 section): APPLIED — all gates PASS, as the
  campaign's FINAL FULL GATE.** Touch of selftest.h rebuilds
  exactly the predicted 4 TUs (wrapper-verified); the post-P4
  set's observed compile sum is 22.58 s vs 20.91 s predicted.
  Observed-vs-observed, same session: P1+P2+P3 graph 59.05 s
  (15 TUs) → P4 graph 22.58 s (4 TUs) = **observed saving
  36.47 s** (predicted saving 37.21 s). **The class-A′ risk
  did NOT materialise:** neither failure class occurred — no
  source-graph failure (no 5th consumer; set exact) and no
  binary-identity failure (the stamped NRO reproduced the
  baseline hash in four independent builds: incremental
  post-edit, wrapper touch rebuild, clean reference build,
  final re-apply build). The bodied-methods hypothesis is
  falsified for this header. Rollback to the P1+P2+P3 state
  was executed and proven (manifest delta back to exactly
  the 13-file union; touches recovered: selftest.h 15,
  doorlock.h 8, duty.h 9, custody.h 10) before P4 was
  re-applied byte-identically (regenerated diff
  hash-identical to the Gate 1 diff, a4764dc5…) as the
  final state. P4's five edited files were all already in
  the union, so the final manifest delta remains the
  13-file union.

### P5 — pullover.h out of core.h  ·  class A  ·  save ≈ 6.5 s per pullover.h touch

- **Problem:** 2 non-using TUs (dls, dls_mem) rebuild on every
  pullover.h edit; core.h self-refs 0; header has no bodies.
- **Change:** delete core.h line 564; add the include after core.h
  in the 13 using TUs (pullover.cpp owner + core, doorlock, tools,
  records, traffic_manager, custody, callouts, backup_pursuit,
  duty, ped_menus, menu, selftest).
- **Benefit:** 58.12 s → **51.62 s**. Small — stop state is
  genuinely near-universal — but the change is the same mechanical
  shape as P1–P3.
- **Rollback:** one revert, as P1.
- **OBSERVED (gate run 2026-10-26, all six gates PASS —
  see `.campaign/depgraph/RESULTS.md`, P5 section; raw
  logs `logs-p5/`):** applied exactly as proposed above
  (the "line 564" is freeze numbering; the line sat at
  561 in the P1–P4 state). Touch set exact: the 13
  predicted TUs, no 14th consumer; NRO byte-identical to
  the 71984a4b… baseline in every build. Rollback to the
  P1+P2+P3+P4 state executed and proven (manifest delta
  back to the 13-file union; touches recovered:
  pullover.h 15, doorlock.h 8, duty.h 9, custody.h 10,
  selftest.h 4) before P5 was re-applied byte-identically
  (regenerated diff hash-identical to the Gate 1 diff,
  c333adc2…) as the final state. Observed saving,
  same-session observed-vs-observed: **5.57 s** compile
  sum (57.97 → 52.40 s; span 58.60 → 53.54 s) vs the
  6.50 s predicted above — the prediction priced the
  standing set within 0.15 s and the target set within
  0.78 s. P5's edited files added two members to the
  manifest delta: the standing union is now 15 files
  (the P1–P4 13 plus tools.cpp and
  records_computelink.cpp). Validation effort: ≈ 14 min
  wall, 11 full-or-partial builds.

### P6 — menu.h out of core.h  ·  class A  ·  save ≈ 1.8 s per menu.h touch

- **Problem:** only dls.cpp doesn't use menu.h (the menu/scene
  framework is genuinely cross-cutting: 14 TUs, duty.cpp alone has
  187 references). Listed for completeness and graph honesty, not
  for time.
- **Change:** delete core.h line 562; add the include after core.h
  in the 14 using TUs. **Precondition:** menu.h's declarations
  reference `kDlsStageDefault` from dls.h — satisfied as long as
  the include lands after core.h (which still carries dls.h) —
  the placement every proposal here already specifies.
- **Benefit:** 58.12 s → **56.29 s**. Optional; skip without loss.
- **Rollback:** one revert, as P1.
- **OBSERVED (gate run 2026-10-26, `.campaign/depgraph/
  RESULTS.md` P6 section; raw logs `logs-p6/`): APPLIED —
  all gates PASS.** Touch of menu.h rebuilds exactly the
  predicted 14 TUs (wrapper-verified; dls.cpp, the sole
  non-consumer, stayed silent — no 15th consumer); the
  stated precondition held (core.h still carries dls.h;
  the added includes land after core.h in every
  consumer). Observed-vs-observed, same session: standing
  graph 59.70 s (15 TUs) → P6 graph 56.47 s (14 TUs) =
  **observed saving 3.23 s** vs 1.83 s predicted — the
  prediction priced the target set within 0.18 s
  (56.47 vs 56.29); the excess saving is standing-set
  drift (59.70 vs the 58.12 audit basis), not graph
  effect: the graph effect is exactly one TU. Clean
  reference build and incremental build both reproduce
  the baseline NRO hash exactly; rollback to the
  P1+P2+P3+P4+P5 state was executed and proven (manifest
  delta back to exactly the 15-file union; touches
  recovered: doorlock.h 8, duty.h 9, custody.h 10,
  selftest.h 4, pullover.h 13, menu.h 15) before P6 was
  re-applied byte-identically (regenerated diff
  hash-identical to the Gate 1 diff, d3b58ce1…) as the
  final state. P6's 15 edited files were all already
  members of the union, so the final manifest delta
  remains the 15-file union. Run as an experiment by
  the user's explicit choice; the 1.83 s predicted
  saving never covered the ≈ 16 min validation effort
  (14 builds) — recorded, not hidden.

### P7 — names.h: drop 13 vestigial direct includes  ·  hygiene  ·  save ≈ 51.2 s per names.h touch

- **Problem:** all 15 TUs include names.h directly; 13 never
  reference its three tables (`kFirstMale` / `kFirstFemale` /
  `kLastNames` — referenced only in records_computelink.cpp and
  pullover.cpp, 3 refs each; object evidence agrees — the arrays
  are `inline` data, so a referencing TU would show the reference
  textually, and 13 show none).
- **Change:** remove `#include "names.h"` from the 13
  non-referencing TUs (all but records_computelink and pullover).
  No core.h involvement.
- **Benefit:** names.h touch cost 58.12 s → **6.91 s** (2 TUs).
  names.h is a data table that changes rarely, so the practical
  value is graph honesty — the `.d` sets stop claiming 13 false
  dependencies — more than the seconds.
- **Risk:** minimal; a TU that later needs a name table fails to
  compile until the include returns (loud, not silent).
- **Rollback:** re-add the include lines (one revert).
- **OBSERVED (gate run 2026-10-26, `.campaign/depgraph/
  RESULTS.md` P7 section; raw logs `logs-p7/`): APPLIED —
  all gates PASS.** Touch of names.h rebuilds exactly the
  predicted 2 TUs (pullover, records_computelink,
  wrapper-verified; no transitive receipt anywhere — no
  header includes names.h); all 13 edited TUs compiled
  without the include — no missed genuine user. Observed
  compile sums, same session: standing graph 59.84 s
  (15 TUs) → P7 graph 7.05 s (2 TUs) = **observed saving
  52.79 s** (run spans 60.10 s → 7.13 s, saving 52.97 s)
  vs 51.21 s predicted — the prediction priced the target
  set within 0.14 s (7.05 vs 6.91); the excess is
  standing-set drift. The frequency caveat above stands:
  this is a per-touch figure for a rarely edited table;
  the value is graph honesty. Clean reference build and
  incremental build both reproduce the baseline NRO hash
  exactly; rollback to the P1+P2+P3+P4+P5+P6 state was
  executed and proven (manifest delta back to exactly
  the 15-file union; touches recovered: doorlock.h 8,
  duty.h 9, custody.h 10, selftest.h 4, pullover.h 13,
  menu.h 14, names.h 15) before P7 was re-applied
  byte-identically as the final state (per-file `cmp`
  13/13 against the Gate 1 copies and a
  timestamp-normalised diff identity — this run recorded
  its patch with `diff -u` instead of the campaign's
  `diff -r` transcript form, a format deviation disclosed
  in RESULTS.md). P7 added one member to the manifest
  delta: the standing union is now 16 files (the P1–P6
  15 plus dls.cpp). Validation effort: ≈ 15 min wall,
  10 full-or-partial builds.

### P8 — dls_mem.h: drop dls.cpp's vestigial include  ·  hygiene  ·  save ≈ 1.8 s per dls_mem.h touch

- **Problem:** Phase 2 step 8 wired dls_mem.h into 5 consumers;
  measurement says 4 (core, dls_mem, duty, selftest). dls.cpp
  includes it and uses none of it (grep-zero post-comment-strip;
  `12-dls.cpp.o` holds no DlsMem symbols at all). The backend
  encapsulation Phase 2 wanted is *stronger* without the dead
  include.
- **Change:** remove `#include "dls_mem.h"` from dls.cpp (line 6).
- **Benefit:** dls_mem.h touch cost 20.47 s → **18.64 s** (4 TUs),
  and the consumer list becomes true.
- **Rollback:** re-add the one line.
- **OBSERVED (gate run 2026-10-26, `.campaign/depgraph/
  RESULTS.md` P8 section; raw logs `logs-p8/`): APPLIED —
  all gates PASS.** dls.cpp compiled cleanly without the
  include (no DlsMem error — the dead-include claim's real
  test; Gate 0 cross-checks agreed: every DlsMem token in
  dls.cpp is a comment mention, and `12-dls.cpp.o` has no
  undefined DlsMem symbols). Touch of dls_mem.h rebuilds
  exactly the predicted 4 TUs (core, dls_mem, duty,
  selftest, wrapper-verified); dls.cpp silent. Observed
  compile sums, same session: standing graph 21.54 s
  (5 TUs) → P8 graph 18.55 s (4 TUs) = **observed saving
  2.99 s** (run spans 21.62 s → 18.58 s, saving 3.04 s)
  vs 1.83 s predicted — the graph effect is exactly one
  TU: dls.cpp measured 1.80 s in the rollback touch,
  essentially the 1.83 s the audit assigned it, and the
  prediction priced the target set within 0.09 s (18.55
  vs 18.64); the excess observed saving is standing-set
  drift (21.54 vs 20.47 audit), not a larger effect.
  dls_mem.h is a private backend header edited
  infrequently; the gate's proof is the dependency truth
  plus binary identity, not the seconds. Clean reference
  build and incremental build both reproduce the baseline
  NRO hash exactly; rollback to the P1+P2+P3+P4+P5+P6+P7
  state was executed and proven (manifest delta back to
  exactly the 16-file union; touches recovered:
  doorlock.h 8, duty.h 9, custody.h 10, selftest.h 4,
  pullover.h 13, menu.h 14, names.h 2, dls_mem.h 5)
  before P8 was re-applied byte-identically as the final
  state (per-file `cmp` against the Gate 1 copy and a
  regenerated canonical `diff -r` transcript
  hash-identical to the Gate 1 diff, 85130c54…). P8
  added no member to the manifest delta: the standing
  union remains 16 files. Validation effort: ≈ 13 min
  wall, 13 full-or-partial builds.

### P9 — dls.h out of core.h  ·  class B (declaration moves)  ·  save ≈ 26.6 s per dls.h touch

- **Problem:** 6 TUs never reference dls.h, but core.h itself
  blocks removal twice: its own DLS prototypes (L1048–1129:
  `BuildEmbeddedDls`, `DlsSirenStep`, `ParseDlsText`, `DlsFleetFor`,
  `DlsProbeSlots` — using DlsCfg / DlsSirenPlan / DlsFleetModel /
  DlsSlotMap) and DlsPickStore's body using `kStoreTagDlsPick`
  (L954).
- **Change (two small moves, both order-inert content):** (a) move
  the L1048–1129 prototypes from core.h into dls.h (plain
  prototypes, Phase 2 step-7 shape); (b) move the single
  `kStoreTagDlsPick` constexpr from dls.h into core.h ahead of
  DlsPickStore (a scalar constant; emits nothing). Then delete
  core.h line 539 and add direct includes after core.h in the 9
  using TUs (dls, dls_mem, duty, selftest, menu, core, ped_menus,
  tools, pullover).
- **Benefit:** 58.12 s → **31.49 s** (9 TUs).
- **Risk flag:** class B — declarations move, and dls.h itself
  contains a bodied type (`DlsMode::AddItem`, in-class), whose
  stream position changes in every using TU. Hash gate is the
  decision, exactly as in Phase 2; if it differs, this proposal
  stops and the class-A set is unaffected. Ranked below P1–P6
  despite the second-largest saving, on risk.
- **Rollback:** one revert restoring both moves and the include.
- **OBSERVED (gate run 2026-10-26, `.campaign/depgraph/
  RESULTS.md` P9 section; raw logs `logs-p9/`): APPLIED —
  all gates PASS (pending the user's acceptance).** The
  patch executed is the approved inventory's frozen script
  **with remedies A1 + B1 adopted** — the proposal as
  originally specified did not compile (Flag A: menu.h's
  `kDlsStageDefault` NSDMI loses its constant when core.h
  stops carrying dls.h; Flag B: records_computelink.cpp's
  live `DlsFleetFor` call — see
  `.campaign/depgraph/P9-PATCH-INVENTORY.md`): the five
  prototypes moved core.h → dls.h; `kStoreTagDlsPick`
  **and** `kDlsStageDefault` moved dls.h → core.h (§2a +
  A1 applied and rolled back as one indivisible unit);
  `#include "dls.h"` deleted from core.h and added
  immediately after core.h in the **10** consumers.
  Candidate-side constant verification (Gate 1.5): both
  moved declarations byte-verbatim in their new home,
  namespace-scope constexpr class unchanged, each defined
  exactly once tree-wide. Touch of dls.h rebuilds exactly
  the predicted 10 TUs (wrapper-verified); the other 5
  project TUs silent. Observed compile sums, same
  session: standing graph 58.69 s (15 TUs) → P9 graph
  36.90 s (10 TUs) = **observed saving 21.79 s** (run
  spans 58.87 s → 37.01 s, saving 21.86 s) vs the
  **recomputed prediction** of 22.84 s (touch 35.28 s,
  audit basis, fan-in 10 with B1 — a recomputed figure,
  not the original 26.63 s / 31.49 s, which assumed
  fan-in 9): the recomputed prediction priced the target
  set within 1.62 s, and the observed saving lands
  1.05 s under it on per-TU drift of both sets — the set
  and the hash are exact. Clean reference build and
  incremental build both reproduce the baseline NRO hash
  exactly; rollback to the P1+…+P8 state was executed
  and proven (manifest delta back to exactly the 16-file
  union; all nine touch behaviours recovered:
  doorlock.h 8, duty.h 9, custody.h 10, selftest.h 4,
  pullover.h 13, menu.h 14, names.h 2, dls_mem.h 4,
  dls.h 15) before P9 was re-applied byte-identically as
  the final state (regenerated canonical `diff -r`
  transcript hash-identical to the Gate 1 diff,
  0e79a65c…). P9 added `dls.h` to the manifest delta:
  the standing union is now **17 files**. Validation
  effort: ≈ 16 min wall, 17 full-or-partial builds.

### Combined effect, if P1–P6 land

| Touch | Today | After P1–P6 |
|---|---:|---:|
| selftest.h | 58.12 s | 20.91 s |
| doorlock.h | 58.12 s | 35.63 s |
| duty.h | 58.12 s | 36.43 s |
| custody.h | 58.12 s (58.8 wall) | 40.01 s |
| pullover.h | 58.12 s | 51.62 s |
| menu.h | 58.12 s | 56.29 s |
| names.h (with P7) | 58.12 s | 6.91 s |
| dls_mem.h (with P8) | 20.47 s | 18.64 s |
| dls.h (with P9, class B) | 58.12 s | 31.49 s |

**The floor, stated honestly:** touching core.h itself — or
core_types, core_state, records, tools, traffic_manager,
backup_pursuit, callouts, uniform/tm/dui tables — still costs the
full 58.12 s after every proposal above. That floor is set by what
core.h must carry for its own pinned stores, and only the
store-bodies project (below) lowers it.

---

## 4. DO-NOT-TOUCH list (this phase)

- **records.h, traffic_manager.h, tools.h, backup_pursuit.h in
  core.h** — the pinned stores' in-class bodies consume their
  declarations from inside core.h (26 / 18 / 5 / 16 self-refs, all
  inside store bodies: pack/unpack calls, field types, store-tag
  constants). Removing any of these includes breaks core.h itself.
  They move only with the stores — the separate store-bodies
  project (roadmap Phase 5), out of scope here.
- **callouts.h in core.h** — CalloutStore's body (8 self-refs)
  plus core.h's own `inline constexpr CalloutDesc kCalloutDescs[]`
  **data definition** at L790. Moving a data definition is not
  include-graph work.
- **uniform_tables.h / tm_tables.h / dui_tables.h in core.h** —
  LastDutyStore and TmStore use their constants as array bounds
  (L499, L506, L698, L700). Phase 2 step 9 already proved removal
  impossible under the freeze by executed probe; re-verified here
  line-by-line.
- **core_types.h / core_state.h in core.h** — the designated
  Phase 2 foundation. Every domain header's declarations reference
  core_types symbols, core.h's own text references PersonaRec /
  StrBuf 28×, and FaceStore / CivStore bodies reference core_state
  externs. Not a fan-in fix — a foundation redesign.
- **The 13 pinned store structs and their neighbouring
  constants** — position-pinned by the Phase 2 byte-identical
  evidence (step-3a STOP). No proposal here touches, moves, or
  reorders them.
- **api.h, script.h, natives.h** — SDK surface. natives.h's
  1.37 MB parse tax on every TU is real but is toolchain/SDK
  territory, not project include-graph work, and changing how the
  SDK is consumed would reopen Phase 3 questions that are closed.

## 5. Measurement honesty

- All fan-in sets and touch costs are **measured** (`.d` parse +
  BUILD-AUDIT timings), cross-validated against two executed wall
  clocks (Phase 3 custody 58.8 s, compulite 32.4 s). Per-TU times
  were **not** re-measured in this step; they are one day old, from
  the identical tree and toolchain, and the two wall-clock checks
  bracket them.
- "Actually uses" counts are **measured** by grep over
  comment-stripped sources with mechanically extracted declaration
  sets (zero cross-header symbol collisions), and independently
  **confirmed** by `nm -u` on the sealed objects. The one place
  grep alone would mislead — dls.cpp's dls_mem.h references, which
  are all in comments — is exactly the place the object check was
  decisive, and it is reported as such.
- "After" costs in §3 are **arithmetic on measured inputs** (sums
  over today's using sets), not estimates of a different kind —
  but they are predictions about a changed graph, and each
  proposal's gate (rebuild set observed + final hash) is what
  would prove them, per the campaign's standing rule that a gate
  is evidence and a prediction is a claim.
- Nothing was modified in this step: the only file written is
  this document. `src/` verified 48/48 against the Phase 2 freeze
  manifest before and after; the build cache was left sealed at
  baseline (no-op run, provenance stamped, NRO hash
  `71984a4b…1aa45c`).
