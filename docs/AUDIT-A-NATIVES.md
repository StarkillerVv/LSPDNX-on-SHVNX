# AUDIT — Area A: Natives + Types (2026-10-20)

Read-only audit. No source was edited, nothing was built, nothing was
fixed. Every claim below cites a file/line, a census count, or a check
that was actually run; the method is described precisely enough to
re-run.

## Pin

- Tree: `~/workspace/lspdnx-rewrite`
- `build/lspdnx.nro`: 798,720 B, SHA256
  `78bc6999542f73e1925cda8b9589a7669f5367209497fd82057fe1db477e1aa2`
  (verified on disk this pass — matches the brief).
- `src/main.cpp`: 39,226 lines. `src/` total (main.cpp + 13 compiled
  headers): 42,065 lines (verified by `wc -l`).
- `src/parked/outfits_parked.h` is **not compiled**: it is referenced
  only in comments (main.cpp:676, 699; dutyflow_tables.h:8;
  uniform_tables.h:13), appears in no `#include` and not in
  `build.sh`. It contains 0 native calls. Noted, excluded from the
  call-site census per the brief.

References used:

- dev_ng: `~/workspace/user/files/dev_ng_natives.zip`, extracted to
  `/tmp/devng/dev_ng/...` — 8,587 `NATIVE` declarations parsed from
  the `commands_*.sch` files.
- SDK: `~/workspace/ScriptHookV-NX/include/natives.h` — 8,539
  wrappers parsed; `include/types.h` for the Vector3 layout.
- Host native index (registration ground truth):
  `~/workspace/ScriptHookV-NX/sdk/native-index.json` — 8,540 entries
  (hash + `registered` flag + signature); 6,419 registered / 2,121
  not.
- Prior audit: `docs/AUDIT-P1-STATIC.md` (234 distinct / 1,510 sites
  on the old 27,805-line tree, 2 probe-gated exceptions).

## 1. Full native census — verdict: PASS, with the same 2 exceptions

Method: every `NS::NAME(` token in `src/main.cpp`, comment-stripped
with a string-aware state machine so comment mentions don't count
as call sites.

- **257 distinct game natives, 1,990 code call sites** (1,993 raw
  tokens; the 3 comment-only tokens are `DLC::ON_ENTER_MP` ×2 and
  `WEAPON::HAS_PED_BEEN_DAMAGED_BY_WEAPON` ×1). Growth vs the prior
  audit's 234 / 1,510 is consistent with the tree growing from
  27,805 to 39,226 lines.
- Compiled headers (`api.h` + the 12 generated table headers):
  **0 native calls** — pure data tables, as designed.
- Three-way cross-check per distinct native (SDK wrapper present,
  index hash identical, dev_ng hash identical, index
  `registered: true`): **255 of 257 clean. 0 hash mismatches,
  0 unknown natives, 0 natives missing from dev_ng.**
- The 2 exceptions are exactly the prior audit's pair, and both
  still hold their gate:

  | Native | Hash | Index | Gate |
  |---|---|---|---|
  | `HUD::IS_TEXT_FONT_LOADED` | 0x6828b4b08d3d122d | `registered: false` | main.cpp:2601–2604 — called only after `nativeIsAvailable` returns true for both font hashes (constants at 2595–2596) |
  | `HUD::LOAD_TEXT_FONT` | 0xd5d9531c1640e0bd | `registered: false` | same block, main.cpp:2604 |

- Probe discipline: `nativeIsAvailable` appears 223 times
  (raw count, main.cpp); subsystem native sets are probed once
  into structs (`g_sn`, `g_p2n`, `g_cun`, `g_tmn`, `g_con`,
  `g_vnn`, station-blip / wanted / door / interior sets) and
  features arm only when their set resolves.
- **Blind calls to unregistered natives: none.** The only
  unregistered natives reachable in the whole census are the two
  font natives above plus `GET_LABEL_TEXT` (§4), and all three
  are probe-gated. Every other called native is
  `registered: true`, so unguarded wrapper calls cannot hit an
  unregistered slot.

Signature shape (second pass): SDK wrapper parameter lists were
compared against dev_ng declarations for all 257 natives by width
class (INT / BOOL / F32 / PTR / VEC). **0 argc mismatches,
0 hard divergences.** The 18 apparent width diffs are one benign
class: dev_ng writes out-parameters as plain SanScript values
where the SDK correctly types them as pointers — `ENTITY::DELETE_PED`
/ `DELETE_VEHICLE` / `SET_PED_AS_NO_LONGER_NEEDED` /
`SET_VEHICLE_AS_NO_LONGER_NEEDED` / `HUD::REMOVE_BLIP` (handle-out),
`MISC::GET_MODEL_DIMENSIONS` and
`PATH::GET_CLOSEST_VEHICLE_NODE_WITH_HEADING` (Vector3 / float
outs), `PED::GET_CLOSEST_PED` / `GET_PED_NEARBY_PEDS` /
`VEHICLE::GET_ALL_VEHICLES` (handle outs),
`VEHICLE::GET_VEHICLE_COLOURS` / `GET_VEHICLE_LIGHTS_STATE`
(int outs). One apparent argc diff was a parser artifact:
dev_ng `commands_entity.sch:651` is a comment fragment; the real
`DETACH_ENTITY` declaration at :652 takes 3 params
(entity, ApplyVelocity, bNoCollisionUntilClear), matching the SDK,
the index, and the 3 call sites (main.cpp:24414, 24451, 24534).
BOOL↔INT same-width pairs were excluded by design (register-
identical; the SDK's typed wrappers govern what compiles).

## 2. Literal param types — verdict: PASS, 2 findings (A-03, A-04)

Method: all 1,990 call sites extracted with a balanced-paren,
string-aware parser; every literal argument classified
(bool / int / float / string) and compared against the SDK
wrapper's parameter type at that position (dev_ng as the semantic
reference). Risky families were additionally read by hand.

Census-wide literal results:

- int literal → BOOL param: **0**
- bool literal → FLOAT param: **0**
- int literal → FLOAT param: **0** (every float argument in the
  tree is written as a float literal or a float expression)
- bool literal → INT param: **1** → finding A-03
- float literal → INT param: **1** → finding A-04

Risky-family hand checks, all correct-by-value against dev_ng:

- `ENTITY::IS_ENTITY_PLAYING_ANIM` — 4th arg is the literal `3`
  with a `// ANIM_DEFAULT` comment at all 3 sites (main.cpp:26689,
  26743, 26877). dev_ng `commands_entity.sch`: `ANIM_TYPE type =
  ANIM_DEFAULT`, and ANIM_DEFAULT = 3. Correct.
- `TASK::TASK_PLAY_ANIM` — all 4 sites (24505, 26719, 26727,
  34366) pass (8.0f, −8.0f, −1, flag, 0.0f, false, 0, false),
  matching dev_ng's parameter order and types
  (commands_task.sch:1577); the flag is 1 for the looping cuffed
  idle and 0 elsewhere.
- `TASK::TASK_COMBAT_PED(p, officer, 0, 16)` (29633): 0 =
  COMBAT_PED_NONE and 16 =
  TASK_THREAT_RESPONSE_CAN_FIGHT_ARMED_PEDS_WHEN_NOT_ARMED —
  both are dev_ng's own defaults (commands_task.sch:131–133, 2463).
- `HUD::SET_TEXT_FONT` (2550, 2563 literal 0; 2577, 11388 a
  variable): SDK types the param `int32_t`; dev_ng's TEXT_FONTS
  enum is register-width INT. Fine in C++.
- `PAD::DISABLE_CONTROL_ACTION` (46 sites): group literals are
  only 0 and 2, third arg is the bool literal `true` throughout
  the sampled census (e.g. 2036–2039).
- `PED::CREATE_PED` ped-type args (25616 via variable, 29565 via
  `kCustodyPedType`, 33227 literal 28 for the K9 dog, 33917
  literal 6): INT family, correct.
- `VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS`: no int→bool literals
  (covered by the census-wide 0 above).

## 3. Vector3 composition — verdict: PASS, zero brace-init

SDK `types.h`: `Vector3` is padded — `x, _padX, y, _padY, z, _padZ`,
24 bytes, offsets 0/8/16 — so a positional aggregate across the
pads delivers the convicted (a, c, 0) defect. The tree rule is
the `MakeVec` helper (main.cpp:3497–3503: value-init, then field
assignment).

Census of every Vector3 construction in main.cpp:

- `MakeVec(`: **150 call sites** (+ the definition). Every
  native-bound coordinate triple sampled is composed this way
  (blips 4507, doors 3684/3687, CREATE_VEHICLE 9121/9224, shape
  probes, tow offsets 17099/29716, …).
- `Vector3{...}` brace-init: **1 occurrence** — main.cpp:29419,
  `Vector3{}`, a zero-init used as the no-officer fallback of a
  ternary; it never reaches a native with meaningful components.
- `Vector3 name = {...}`: **0**. `Vector3(a, b, c)` ctor calls:
  **0**. Brace aggregates inside call argument lists: **0**.
- Struct-field assignment composition (`.x =` / `.y =` / `.z =`):
  26 lines — the sanctioned pattern (MakeVec itself,
  `CalloutOffset` at 29551–29560, TM/DLS helpers).
- The only other Vector3 sources are native returns
  (`GET_ENTITY_COORDS` ×209, `GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS`
  ×11, …), which the game fills — not composition sites.

**No brace-init reaches a native call. No Crash-grade finding in
this check.**

## 4. By-hash declarations — verdict: PASS, 2 findings (A-01, A-02)

Census: 195 distinct `0x…ULL` literals in main.cpp. Every one was
resolved against the index, the SDK, and dev_ng. All are accounted
for: probe hashes for the §1 probe structs, the 14 `LxApi::`
custom-native constants (§7, defined in api.h), model/JOAAT
hashes, and relationship-group hashes. 92 probe literals carry a
trailing `// NATIVE_NAME` comment; each comment name was compared
mechanically against the index name for that hash — **no
wrong-native pairings** outside the two findings below.

The justified by-hash uses:

- `DLC::ON_ENTER_MP` — the call itself uses the dev_ng
  declaration: `DLC::ON_ENTER_MP()` at main.cpp:3377, gated by
  `nativeIsAvailable(kOnEnterMpHash)` where
  `kOnEnterMpHash = 0xfa1496e29f396739` (3359) is exactly dev_ng's
  declared hash. The house rule (use the declaration when dev_ng
  declares one) holds; the hash literal serves only the probe.
  Same pattern for every `kHash*` constant (blip, wanted-level,
  IPL/interior, door sets): the wrapper is what gets called, the
  hash only arms the gate.
- `GET_LABEL_TEXT` (0x7b5280eba9840c72, main.cpp:5740–5741) —
  absent from the SDK, the index, and dev_ng for build 2699 (the
  block header at 5685–5702 documents why). Its only invoke
  (main.cpp:5818) sits inside `if (raw && g_vnn.labelText)`, and
  `g_vnn.labelText` is the probe result (5753). On this build the
  probe is expected false and the invoke never runs. Justified.
- The two font hashes (§1): probe-gated, hashes exact.

The two unjustified ones are findings A-01 and A-02: probe hashes
that match **no** native in any of the three references, so their
gates can never open.

## 5. TASK_ARREST_PED census — verdict: PASS, 0

- `TASK_ARREST_PED` in `src/main.cpp` + all compiled headers:
  **0 occurrences** (the string appears nowhere in `src/`).
- Arrest-task family sweep (`IS_PED_CUFFED`,
  `IS_PED_BEING_ARRESTED`, `GET_PED_ARRESTER`, `IS_PED_ARRESTING`,
  `IS_PED_BEING_UNCUFFED`, `GET_PED_CUSTODIAN`, …): **0
  occurrences**. `IS_PED_CUFFED` is not called anywhere.
- What the tree uses instead is the sanctioned hands-up
  architecture: `PED::SET_ENABLE_HANDCUFFS` ×6 (24467, 24541,
  25072, …) as the cuff visual plus `TASK::TASK_HANDS_UP` ×13 and
  the mod's own custody state — consistent with the hardware
  history (the real-cuff build crashed on 2026-10-16 and was
  shelved). `SET_ENABLE_HANDCUFFS` itself is registered and
  hash-clean in the §1 census.
- Binary note: a raw little-endian scan of `build/lspdnx.nro` for
  the TASK_ARREST_PED (0x463d4f9c4826a59b) and IS_PED_CUFFED
  (0xea266e5f12328e62) hash qwords returns 0, but AArch64 code
  does not store 64-bit native hashes as contiguous qwords
  (they are built from immediates), so the binary scan is
  corroborating only — the source census above is the verdict.

## 6. Rename-string census — verdict: PASS

The system is branded **CompuTeLink**; display strings must
contain zero `compulite` / `compulink` in any case. Census over
all of `src/` (case-insensitive):

- `compulink`: **0 hits** anywhere — source, comments,
  identifiers, binary.
- `compulite`: **36 hits, 0 in display strings.** Classification:
  - Provenance comments naming the original mod / source pack:
    api.h:84; compulite_tables.h:1–2 (generator header crediting
    Lucianboi's "CompuLite Charge and Citation Update" pack);
    main.cpp:22013, 30365, and the `COMPULITE.md` doc references
    (4094, 16179, 16561, 23096, 23369, 23989, 23998).
  - Section comments using the old name for the subsystem:
    main.cpp:200, 238, 1815, 3257, 5681, 11781, 12387, 20705,
    22751, 24059, 27350, 27823, 27912, 28402, 29756, 38702.
  - Internal identifiers / filenames (exempt per the brief):
    `#include "compulite_tables.h"` (main.cpp:26), the function
    name `CompuLiteTick` (def 23951, call 39149), the field
    comment "compulite table index" (22052), api.h:86/89
    "(compulite tables)" comments.
- Display strings verified clean by direct string-literal scan:
  the shell title (23339), "CompuTeLink - police vehicles only"
  (24023), "Citation filed in CompuTeLink." (30702), and the
  tablet title (38591) all carry the current brand.
  `CompuTeLink` appears 12 times in main.cpp.
- Binary corroboration: `build/lspdnx.nro` contains 0 occurrences
  of `compulite` / `CompuLite` / `COMPULITE` / `compulink` /
  `CompuLink` in any case checked, and 3 of `CompuTeLink`.

## 7. Custom-native registrations (LSPDNX01…) — verdict: PASS

- 14 custom natives, hashes frozen in `src/api.h` as full-entropy
  ASCII tags (`LSPDNX01`…`LSPDNX14`, 0x4C5350444E5830xx). The
  registration table (main.cpp:1126–1138) registers all 14 via
  `registerCustomNative`; the plugin's own invokes all go through
  the `LxApi::` constants — no raw hash literals at invoke sites.
- Handler thinness, verified by reading every handler
  (main.cpp:1013–1125): `H_ApiVersion`, `H_IsOnDuty`,
  `H_GetAgency`, `H_GetStation`, `H_GetLoadout`,
  `H_GetSnapshotState`, `H_EventCount`, `H_EventGet` are pure
  state reads. `H_SetDuty` and `H_SetAgency` write only the
  `pendingDuty` / `pendingAgency` queue fields (bounds-checked,
  applied later by the core tick). `H_PersonaGet` / `H_PersonaSet`
  / `H_PersonaSetPullable` read/write persona record fields and
  set `g_core.dirty`. `H_PersonaEnsure` calls
  `PersonaEnsureSlot` (main.cpp:409–422), which is a pure
  16-slot table allocation — generation is explicitly deferred
  to the core tick.
- **No handler contains a WAIT, a file/IO call, or a game-native
  call.** The only I/O in `Initialize` is the one-time
  `scriptSaveFile("initialized.bin", …)` marker write at
  registration time (main.cpp:1139), which is init, not a
  handler. The api.h header comment states the same contract.

## Findings

### A-01 — Logic — dead probe: truncated GET_ENTITY_VELOCITY hash

- Evidence: main.cpp:18980, in `ProbeTmNatives`:
  `g_tmn.velocity = nativeIsAvailable(0xc35fbd95659582cULL);`
  The literal is 15 hex digits — the value 0x0c35fbd95659582c.
  dev_ng `commands_entity.sch:305` declares
  `GET_ENTITY_VELOCITY = "0xc35fbd95659582c4"` (final digit 4);
  the SDK wrapper and the index agree on 0xc35fbd95659582c4,
  `registered: true`. The probed value exists in none of the
  three references, so the probe returns false on every build,
  forever.
- Scenario: Traffic Manager's obstacle scan. The "not reversing
  away" filter at main.cpp:20473–20476 —
  `if (g_tmn.velocity) { v = ENTITY::GET_ENTITY_VELOCITY(veh);
  if (forward component < −1.0f) continue; }` — never executes.
  A vehicle reversing toward/away from a TM obstacle is treated
  the same as one approaching it, so the brake/slow reaction can
  trigger for a vehicle that is actually backing away. Fail-safe
  direction (no crash, no blind call — the wrapper call is
  inside the gate), but the filter is silently dead.

### A-02 — Logic — dead probe: orphan hash gating the HATE group pin

- Evidence: main.cpp:29227, in `ProbeCalloutNatives`:
  `g_con.combatHated = has(0x60570658b60feb9aULL);` The struct
  comment (29210) says the flag stands for
  SET_PED_RELATIONSHIP_GROUP_HASH. That native's real hash is
  0xff4beb6cff55a013 (dev_ng `commands_ped.sch:4912`; index and
  SDK agree, `registered: true`). 0x60570658b60feb9a exists in
  none of the three references, so the probe is always false.
- Scenario: any callout that turns a ped hostile via
  `CalloutCombatPed` (main.cpp:29629–29634). The HATE
  relationship-group pin —
  `PED::SET_PED_RELATIONSHIP_GROUP_HASH(p, 0x2246d2a3)` — never
  runs; only `TASK::TASK_COMBAT_PED` (separately and correctly
  gated) executes. Combat peds fight without the group pin the
  code intends to make the combat stick, so a callout suspect
  can lose interest / be treated as non-hostile by other systems
  sooner than designed. Fail-safe direction, silently degraded.

### A-03 — Logic — tow-truck bone index passed as `false` (bone 0, not the hook)

- Evidence: main.cpp:29716–29717, in `CalloutTowTick`:
  `VEHICLE::ATTACH_VEHICLE_TO_TOW_TRUCK(s.svcVeh, target, false,
  MakeVec(0.0f, 0.0f, 0.0f));` The third parameter is
  `INT VehicleBoneIndex` (dev_ng commands_vehicle.sch; SDK
  `int32_t`). `false` converts to bone index 0. The tree's other
  tow path passes the intended value with its rationale
  documented — main.cpp:17099–17101: "MG's shipped arguments,
  verbatim: bone −1 (the hook), offset (0.0, −1.5, 0.0)".
- Scenario: the callout scene tow (a callout vehicle removed by
  the dispatched tow truck). The car is attached at bone 0 with a
  zero offset instead of the hook bone −1 with the −1.5 m
  offset, so the towed vehicle can hang at the wrong point on
  the truck (or attach visibly offset) in the callout path only;
  the stop-services tow is correct. This is the census's single
  bool-literal→INT-parameter site (§2).

### A-04 — Cosmetic — float literal for the INT FollowDistance parameter

- Evidence: main.cpp:33518–33520, in `BackupSuperviseUnit`:
  `TASK::TASK_VEHICLE_FOLLOW(u.driver, u.veh, g_bk.pursuitVeh,
  30.0f, 786468, 12.0f);` The last parameter is
  `INT FollowDistance` (dev_ng commands_task.sch; SDK
  `int32_t`). `12.0f` truncates to exactly 12, so the runtime
  value is the intended one; the literal is simply the wrong
  type family for the parameter. No behavioural consequence.

## Verdict summary

| Check | Verdict |
|---|---|
| 1. Census / registration / signatures | PASS — 257 distinct / 1,990 sites; 255 clean; the prior audit's 2 probe-gated exceptions re-verified; 0 blind unregistered calls; 0 signature divergences |
| 2. Literal param types | PASS with A-03 (Logic), A-04 (Cosmetic) — 0 int→bool, 0 int→float, 0 bool→float across the census |
| 3. Vector3 composition | PASS — 150 MakeVec sites, 0 brace-init reaching a native |
| 4. By-hash use | PASS with A-01, A-02 (Logic) — ON_ENTER_MP and GET_LABEL_TEXT justified and gated; 2 probe hashes match no native |
| 5. TASK_ARREST_PED census | PASS — 0 in source; no arrest-task family natives; IS_PED_CUFFED unused |
| 6. Rename strings | PASS — 0 display-string hits; `compulink` 0 anywhere; 36 `compulite` hits all comments/identifiers/provenance |
| 7. Custom-native handlers | PASS — 14/14 thin: state or queue writes only, no WAIT / I/O / game natives |

No Crash-grade and no Leak-grade findings in Area A. The three
Logic findings share one shape — a gate or argument that is
silently wrong in the fail-safe direction — so none of them can
crash or call an unregistered native; each instead disables or
degrades one intended behaviour (TM reversing filter, callout
combat HATE pin, callout tow attach point).
