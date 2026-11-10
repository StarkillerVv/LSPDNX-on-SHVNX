# PHASE 4 — NEW DLS MIGRATION — REPORT

**Candidate:** `e9838608ca9a40c96062427ada6acf8d3b8ef197c10a09a6ccc4297e9dfeddf8`
**Size:** 1,114,112 B — a NEW size. No collision with the 991,232 B family
(369e7af9 / 091c777a / df1874da / 443095a7) or any earlier size family.
**ModuleId:** `0caa406abf3fca7f3dc8bf5d6ef5af8d31365867`
**Base:** tree tip 443095a7 (v0.9.3 + DLS switch 091c777a + ID icon
df1874da + agency 443095a7). The tree was verified byte-identical to
`lspdnx-src-443095a7.zip` before the first edit. No frozen candidate
file was touched.
**Deliverables:** `~/workspace/lspdnx-e9838608.nro` (hash verified on
disk), `~/workspace/lspdnx-src-e9838608.zip` (integrity-checked,
contents == tree), this report at `docs/PHASE4-MIGRATION-REPORT.md`
and `~/workspace/PHASE4-MIGRATION-REPORT.md`.
**Status:** delivered for source review. Joins no stack. Hardware
execution NOT TESTED — the boot self-test headline must read
passed=8, failed=0 on his Switch (census below).

---

## What changed, in simple words (the hardware test)

- **The siren keys changed.** Tap D-pad Left = siren ON and move to
  the next stage. From off, a tap always starts at Stage 1. At the
  last stage, a tap wraps back to Stage 1. HOLD D-pad Left = siren
  OFF. HOLD D-pad Down = mute on/off. Tapping D-pad Down does
  nothing yet (reserved).
- **Cars start with the siren OFF** — at boot, when you get in a car,
  and when you go on duty. Off means the car's stock siren setting is
  put back once and DLS then writes nothing.
- **The 14 default cars carry the new configs** (police, sheriff,
  police2, police3, police4, fbi, fbi2, sheriff2, pranger, riot,
  policeold1, policeold2, policet, policeb). Stage 1 is the amber
  stage: lights only, sound muted, traffic does not move for you.
  Stage 2 is the bright steady/flash stage. Stage 3 is the car's own
  stock pattern.
- **Traffic stops can only start on Stage 3** in these defaults —
  the config says so per stage now, not a hard rule in the code.
- **Brightness above 1.00 is real now** — the defaults run 1.10, and
  the light glow (corona) grows with it, not just the colour.
- **Stage 1 holds its pattern steady** (Breathe off in the config) —
  the lamps should not pulse/breathe on Stage 1.
- **Ambulance and fire truck have no DLS config** — plain stock
  sirens, the DLS keys do nothing on them.
- **You can override one car yourself:** put a file named
  `dls-<model>.xml` (for example `dls-police.xml`) in the LSPDNX
  settings folder on the SD card and that car uses your file instead
  of the built-in default.
- **The DLS On/Off menu setting is still there** (Tools page, DLS
  section, last row) and works as before; with it Off, holding Left
  still mutes, as in the last build.
- The DLS menu section lost its **Config** row — there is nothing to
  cycle anymore (one default per car + your override file).

Boot check: self-test must print **passed=8, failed=0**. Then, per
car of the 14 if time allows: tap Left three times (Stage 1 amber
muted → Stage 2 → Stage 3 stock), one more tap wraps to Stage 1,
hold Left turns it off, get out and back in — the car starts off
again. Start a traffic stop on Stage 3 (works) and on Stage 1
(refused).

---

## Scope, item by item

1. **Declared-stage interpreter** (dls.h, dls.cpp, dls_mem.cpp).
   `DlsCfg` now holds 9 stage slots and an 8-long cycle, plus
   `hasDecl`, `declCount`, `stockStageNum`, `entryStage`,
   `stageDeclared[]`. Presence of `<Stages>` is the format switch,
   exactly per the SirenEditor format spec: the declaration's count
   is its `<Stage>` child count; the accepted forms are {1..n} and
   the pre-removal {0..n−1} (Stage 0 dropped whole, named via
   `dormantModes`); anything else reads as ABSENT and the file falls
   back to legacy semantics whole — with the spec's one hard
   exception: two `default="1"` children reject the file. Storage
   holds the full format range 1..8, so no in-range declaration can
   truncate. Stock exists only where declared `stock="1"` (legacy:
   the reserved Stage 3, unchanged), and applying it is the snapshot
   restore path (`DlsMemSync`'s default branch, now keyed on
   `cfg->stockStageNum`). `DlsStageStep` walks the config's own
   cycle with wrap; for legacy configs the cycle is {0,1,2,3} and
   the walk is the old one, value for value. Legacy files take the
   pre-existing parse path untouched — landing, Stage-3-ignore rule,
   presence rule, canonicalization, compose: bit-for-bit.
2. **Explicit OFF state.** `DlsAttach` lands a declared config at
   `kDlsStageOff` via the new pure `DlsInitialStage(cfg)` (legacy
   configs still land at Stage 3); `DlsMemSync` with no stage desire
   restores exactly once and then holds nothing — OFF by
   construction. `DlsTick` watches the on-duty rising edge and drops
   a bound declared config to OFF at duty start.
3. **New controls** (dls_mem.cpp DlsTick). The press-classification
   machinery is the shipped one (600 ms measured-duration threshold,
   one press = one action exactly once, release-after-hold never
   fires the tap, drop-classification with the same exceptions),
   cloned for a second D-pad Down classifier with its own state.
   D-pad Left: tap = on + advance (the generalized step makes
   OFF→Stage 1 and last→Stage 1 wrap), hold = siren OFF
   (`DlsDleftHoldOff`, feed "DLS: Off"). D-pad Down: hold = the mute
   toggle (the shipped toggle body, unchanged); tap = nothing
   (reserved). With the DLS menu setting Off, D-pad Left hold keeps
   the 091c777a mute toggle and Down does nothing — the Off-mode
   stop rules (initiate only while sounding, end when lights go
   off) are untouched and still key off `DlsSirenGateState`.
4. **Pullover** (ped_menus.cpp initiation context). The hardcoded
   `stage == 3` term is replaced by
   `DlsStagePulloverAllowed(cfg, stage)`: explicit `pullover=` wins;
   absent = allowed only on the config's stock stage; OFF never
   allows. For every legacy config this is exactly `stage == 3`.
   pullover.cpp is unchanged — it reads the gate helpers, whose
   semantics are preserved.
5. **mute=/yield= legs** (dls.cpp `DlsSirenDemand`, dls_mem.cpp
   `DlsSirenStep`/`DlsSirenTick`). The old single Off-stage latch is
   split into the two per-stage legs. Demand resolution mirrors the
   editor: the `siren="off"` bundle is the legs' default source
   (mute 1, yield 0), an explicit leg overrides its own leg only,
   and — his settled precedence — a **stock stage's mute demand is
   Auto** whatever the file says, while its yield and pullover stay
   live. Auto = the manual latent applies; stage entry never resets
   it; the hold-Down toggle always updates it. The mechanism is the
   proven one: the siren stays engaged, the mute pin writes
   SET_VEHICLE_HAS_MUTED_SIRENS, the yield pin writes the
   ACT_AS_IF presentation; SET_VEHICLE_SIREN is never written from
   stage logic. Each leg fails dark on its own missing native, each
   logged once. `DlsSirenEffectiveOn` now masks on the yield-off
   pin; a new `DlsSirenEffectiveAudioOn` masks on the mute pin.
   State-line text and signature formats are unchanged.
6. **Brightness** (dls.cpp parser, dls_mem.cpp compose). The parser
   accepts 0..1000 in both formats with the editor's saturating
   accumulator; 0 is an authored value, distinct from absent. The
   declared-format compose scales each record's corona (+0x28) word
   from the verify-proven STOCK SNAPSHOT float by the same
   multiplier above 1.00 (`DlsScaleCoronaWord` — float32 multiply of
   the snapshot bits, never live memory, so re-applies cannot
   compound); at or below 1.00 the corona word is the stock word.
   The self-test fixture that used `brightness="500"` as its
   out-of-range example now uses `brightness="1001"` — disclosed
   here, expectation unchanged (reads as absent).
7. **Steady** (dls_mem.cpp V2 compose). Declared configs compose
   through the new seven-word path (`DlsComposeLightWordsV2` /
   `DlsComposeStageImageV2`): flash, phase, start, speed, tail,
   corona, colour per record. A steady member gets start = the §4
   compensated peak, speed = 0, tail = stock with the syncToBpm
   byte cleared. The peak uses the lamp's EFFECTIVE delta — the
   authored `phase=` when the item carries one, else the stock
   +0x14 — which is the editor's 2026-11-07 direction×steady fix;
   the staged defaults author phase="3.14" on steady lamps, so this
   is load-bearing and is asserted in the boot suite. `steadyf`
   remains legacy-accepted in both paths; in the LEGACY compose it
   is still written flat at the parsed value (default 2.0) exactly
   as before — see the disclosure below for the declared path.
8. **breathe=** (dls_mem.cpp, new DlsForce* section). The editor's
   forcer is ported: the siren-data pointer at veh+0x1230, block
   base = payload − 0x10, query-first A2-F01 validation before any
   read (span proven readable, then writable by query, then the
   header gate h04 == 0x190, h0C == 0x08000001, h00 == block low
   word). While a Breathe-off stage is applied, non-member lamps
   are stamped per frame from the composed pattern at the live
   beat (pattern bit set → fresh stamp, clear → fresh − 100 s, the
   game's own newest stamp as "fresh"); steady members are never
   driven. The editor's ownership discipline is ported whole,
   including the on-foot hold: when the driving context is lost
   with the want active, the validated block keeps being stamped
   from on foot, every frame re-proving entity, pointer and block,
   ending on named reasons. Disengagement restores by stopping —
   the stamps age out under stock data; nothing is written back.
   The pure decisions (`DlsForceDecide`, `DlsForceLocStep`,
   `DlsForceCacheHit`, `DlsForceHeaderPlausible`) mirror the
   editor's and are boot-suite asserted.
9. **Tiers die** (dls.cpp, dls_mem.cpp menu). `DlsResolve` is now:
   `dls-<model>.xml` from LSPDNX's settings folder (same folder and
   strict-binding discipline as the old SD tier) → the embedded
   default → none. Deleted: `DlsProbeSlots`, the slot maps,
   `DlsCycleConfig`, the Extra/Livelights filename builders. The
   embedded defaults are the 14 staged files **verbatim** in the
   new `src/dls_defaults.h` (each literal diff-verified
   byte-identical against its staged file). `BuildEmbeddedDls`
   parses the staged text instead of synthesizing a choreography.
   ambulance and firetruk have no embedded text: the builder leaves
   the config invalid, those cars run plain stock. The DLS menu
   section is now Stage / Vehicle / Fleet Test / DLS (the Config
   row is gone); `ToolsMenuRowCount()` is 10 (the Check1 constant
   updated 11 → 10, disclosed — the mirror of 091c777a's 10 → 11).
10. **DLS On/Off menu setting kept** — same row position family
    (now the section's row 3), same LXP9 word-6 persistence, same
    flip semantics and one-time Off teardown (`DlsOffEnterInstance`
    now releases both leg pins + pin + forcer), alongside the new
    per-car OFF state.

**Untouched fences, verified:** TASK_ARREST_PED census 0. The
white-lamp rule is intact in both compose paths — LSPDNX's rule is
data-driven (a lamp whose verify-proven stock colour is white is
never written), and the declared path adds the editor's carve-out:
a white lamp MAY receive its colour word when the stage authors a
colour for it, nothing else. BPM absent = stock untouched (no `bpm=`
in any default; the rate precedence is unchanged). Head/tail items
remain authored-as-items (absent = Auto, as today). No other
subsystem changed: the only non-DLS touches are the pullover
initiation term (ped_menus.cpp, item 4), the Tools-page slider
census (menu.cpp), one comment (core.cpp), and the self-test.

## The fixture corpus cross-check

The 14 staged files were read **three independent ways** before a
single LSPDNX expectation was baked:

1. **The SirenEditor suite's own parser**, host-compiled from the
   editor tree (`sireneditor/src/dls.cpp` against its host shim) and
   run over all 14 files — the editor's reading is the ground truth
   the contract names.
2. **An independent Python grammar model** written from the format
   spec, run over the same files.
3. **This tree's parser**, asserted at boot by the new self-test
   corpus block against the agreed readings.

Editor vs model: **zero field disagreements** across all 14 files —
declaration (count 3, stock 3, entry 3 for every file), Stage 1 legs
(mute 1, yield 0, pullover 0, breathe off, brightness 110, 24 items),
Stage 2 (steady master on, brightness 110, pullover 0, 24 items),
Stage 3 (canonical stock + pullover 1), every per-file steady set,
and every Stage 1 phase/colour map. One storage convention differs
and is accounted: the editor stores sequences bit-reversed at parse;
LSPDNX stores them unreversed and reverses at compose — verified
item-by-item (editor word == bit-reverse of the model word, 0
diffs).

The boot suite's corpus block (2 call sites looping all 14 files)
asserts the shape/leg reading per file plus the baked per-file
steady sets and Stage 1 phase/colour counts:

| file | S1 steady set | S2 steady set | S1 phases | S1 colours |
|---|---|---|---|---|
| police | 0x00000021 | 0x000864E1 | 6 | 16 |
| sheriff | 0x00000021 | 0x00086421 | 6 | 16 |
| police2 | 0x00000021 | 0x000024E1 | 6 | 16 |
| police3 | 0x00000009 | 0x00003999 | 4 | 16 |
| police4 | 0x00030000 | 0x00032800 | 8 | 16 |
| fbi | 0x00030021 | 0x00032821 | 8 | 16 |
| fbi2 | 0x00030021 | 0x00032821 | 8 | 16 |
| sheriff2 | 0x00000021 | 0x00002421 | 6 | 16 |
| pranger | 0x00000021 | 0x00002721 | 6 | 16 |
| riot | 0x00000021 | 0x00002421 | 6 | 16 |
| policeold1 | 0x00000041 | 0x00000041 | 6 | 16 |
| policeold2 | 0x00000003 | 0x00000003 | 6 | 16 |
| policet | 0x00000041 | 0x00000041 | 7 | 16 |
| policeb | 0x0000000C | 0x00000C0C | 0 | 10 |

Legs agreed and asserted: **parse** (all three readers) · **walk**
({1,2,3} + wrap + OFF entry, boot suite) · **entry** (declared
attach = OFF; legacy attach = Stage 3, boot suite) · **stock**
(Stage 3 canonical, itemCount 0, in every file, boot suite) ·
**compose** (peak/corona/authored-colour constants computed from
the editor's recipe and asserted against `DlsComposeLightWordsV2`,
boot suite) · **behaviour legs** (demand + step truth tables, boot
suite). The runtime legs (keys in hand, the forcer against the real
game buffer) are NOT TESTED until his hardware run — the forcer's
pure decisions are asserted, its memory behaviour is the editor's
proven discipline ported, not re-proven.

Legacy conformance: the two Livelights-era finals keep their full
pre-existing fixture blocks unchanged and passing at compile/census
level (their compose path is the untouched legacy one); the finals'
Stage 3 slot still compares field-for-field against a legacy
canonical stock mode.

## Census

Baseline 181 → **204** (Check 9 / Check1 10 / Check2 162 → 185).
Delta +23 Check2, every one accounted:

- **+7** — the `DlsSirenDemand` truth table (bundle default source,
  per-leg override, stock-stage mute-Auto, null mode).
- **+18** — the Phase 4 corpus block: 2 loop sites asserting all 14
  files; 1 no-embedded-default (ambulance/firetruk); 1 pullover
  truth table; 5 declaration edges (gapped → legacy fallback, two
  defaults → reject, zero-form drop, five-stage walk/wrap +
  explicit stock pullover="0", absent-on-stock pullover); 4 V2
  compose (breathe-off peak class, authored-delta member peak,
  reversed-direction stock-delta peak, authored-colour presence);
  5 forcer pures (Decide ×3 sites, LocStep, CacheHit +
  HeaderPlausible).
- **−2** — the pre-Phase-4 Stanier checks that asserted the
  SYNTHESIZED embedded Stage 0 look (all-ones ×20 + siren/bpm/tails
  scalars and the Stage-2==Stage-3 authored-stock compare). They
  died with the synthesized config they described; the authored
  defaults' readings are asserted in full by the corpus block.
- **Rewritten at constant count:** the siren step table (11 → 11:
  the bundle's rows become per-leg rows — Auto, bundle, independent
  lift, per-leg fail-dark, dual restore — plus the retained
  effective-state check); the two embedded-police checks (3 → 3:
  Stage 1 now asserts the parsed default's first item + declaration
  shape; Stage 3 asserts canonical stock + pullover 1); the walk
  block (fixed {0,1,2,3} walk → declared {1,2,3} walk + wrap + OFF
  attach, 6 → 4 sites netted into the −2 above); the Check1 menu
  constant `ToolsMenuRowCount() == 11` → `== 10` (same site,
  disclosed in item 9).
- **Fixture move (no count change):** fixture 7's out-of-range
  brightness example 500 → 1001 (item 6).

## Gates

- Incremental (`./build-inc.sh`) and clean (`./build.sh`) builds
  **byte-identical** (`cmp` direct): both
  `e9838608ca9a40c96062427ada6acf8d3b8ef197c10a09a6ccc4297e9dfeddf8`.
- Fingerprint audit **5/5**; signature audit **PASS**; post-checks
  **PASS** — on both runs.
- src manifest 48 → **49 files**; the only addition is
  `src/dls_defaults.h`. Changed files (8): `src/dls.cpp`,
  `src/dls.h`, `src/dls_defaults.h` (new), `src/dls_mem.cpp`,
  `src/menu.cpp`, `src/ped_menus.cpp`, `src/selftest.cpp`,
  `src/core.cpp` (comment only). Build scripts untouched.
- TASK_ARREST_PED census **0**. Tests NRO `82d2bda5…` preserved.

## Disclosures — what did not fit the prep, stated plainly

1. **The pin/boost retirement (§5.3 of the format spec) was NOT
   actioned.** The GO's scope list and fences do not order it; the
   prep's "what stays" keeps the compose/apply engine; and §5.3's
   own timing caveat conditions the pin runtime's removal on the
   latch's hardware verdict, which is still open (the editor side
   holds at SE-F03). `pin=`/`pintimes=`/`boost=` therefore parse
   exactly as before in both formats and the pin runtime keeps its
   existing gates (it engages on stages 0–2 as today, so on a
   declared Stage 1/2 an SD override carrying `pin=` would engage
   as before; no default or editor-emitted file carries one). If he
   wants the retirement, it is a small separate build.
2. **steadyf in the declared path.** The GO text says LSPDNX
   "writes it flat at the default 2.0 as today"; the acceptance
   contract says LSPDNX must agree with the editor's compose of the
   same files. In the editor, `steadyf` lands on no record (the §4
   recipe computes the steady start; there is no flat write), so
   the two clauses conflict for declared files and the contract
   wins: the declared compose follows the recipe and `steadyf` has
   no landing there (it remains parsed, stored, never emitted).
   Legacy files keep the flat write bit-for-bit. Every real config
   carries the default `steadyf="2"` anyway.
3. **Two compose paths.** Legacy configs compose through the exact
   pre-Phase-4 code; declared configs through the new §4 recipe
   path. Unifying them would have forced rewriting the legacy
   finals' fixture expectations — the opposite of the bit-for-bit
   fence. The recipe lands where the GO orders it: the declared
   corpus.
4. **Presence-rule split.** The spec's unified presence rule
   (§5.4.1) governs declared files. The legacy path keeps LSPDNX's
   existing rule (which additionally counts `boost=`/pin terms):
   a pre-existing fixture asserts a pin-only mode counts present in
   a legacy file, and unifying would break the legacy fence.
5. **Fleet test, no-config models.** A model with no embedded
   default by design (ambulance, firetruk) now scores NOCFG ×3 and
   PASS in the fleet test instead of FAIL — forced by settled
   answer 5 (they are supposed to have no config). Any other model
   failing to resolve still FAILs.
6. **Forcer on a stock stage.** The forcer never engages while the
   stock stage is applied (there is no authored image to hold, and
   LSPDNX canonicalizes the stock slot's items away, so the
   editor's GAP-7 stock-item preservation has no analogue here).
   The bounded divergence: a file authoring `breathe="0"` on its
   stock stage would be honoured by the editor and not by this
   build. No such file exists in the corpus or the editor's
   fixtures, and the editor never emits one.
7. **DlsSirenDemand stock rule.** Settled answer 6 + GO item 5
   ("a Stock stage is Auto") override spec §6.2 for the mute leg
   specifically; §6.2 still governs yield and pullover on the stock
   stage. The defaults' stock stage authors no legs, so both
   readings agree on the corpus.
