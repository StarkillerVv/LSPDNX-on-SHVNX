# DLS import torture test — real-world DLS v2 configs vs the LSPDNX parser

Files under test (`dls-import/`, all CRLF, no BOM): neversober81's
`nlspdmpower.xml` (23,319 B), `nlspdscouts.xml` (20,447 B),
`nlspdumk.xml` (20,441 B), kyle's minimal `basicxml.xml` (2,186 B), and
DLS's own `TEMPLATE/default.xml` (7,453 B) as the regression control.

**Method.** The parser/builder span of the shipped `src/main.cpp`
(data model → `ParseDlsText`) was extracted verbatim and compiled on
the host with a dump driver — the same approach as the DLS build's
verification. Ground truth came from an independent Python/ElementTree
pass. Every stage item below was compared (kind, id, 32-bit sequence
word, storage order) and matched **bit-exactly**; dormant-mode counts
matched exactly. All sizes sit far under the 64 KiB SD read buffer.

**Headline.** All four real files parse without error, bind exactly
the models they declare, and every non-stage mode is tolerated and
counted dormant. Two genuine defects were found — both in semantics,
not parsing — and both are fixed in this build (see "Fixes").

## 1. Binding (`vehicles=` handling)

| file | declares | binds | notes |
|---|---|---|---|
| nlspdmpower.xml | `nlspdbufsx,nlspdsct20` | both | rejects other models (verified as `police`: parse fails) |
| nlspdscouts.xml | `nlspdsct20u,nlspdsct20s` | both | does **not** bind the base `nlspdsct20` (verified) — the pack covers the base Scout via mpower's file |
| nlspdumk.xml | `nlspdbufsxs,nlspdbufsxu,nlspdstormu,nlspdaleutianu` | all four | |
| basicxml.xml | `put ur vehicle names here` | that literal string only | a comma-free placeholder token; as `police` it is correctly rejected — the author must fill in real names |
| TEMPLATE/default.xml | `police` | `police` | rejected as `sheriff` (regression control) |

Comma lists are tokenized space-tolerantly (`DlsModelListed`); the
longest list is 42 chars against a 160-char attribute buffer.

## 2. Stage contents (parser storage order; word = 32-step sequence)

Ids listed per word share one `<Item>` sequence. "Skipped" ids are
numeric ids > 20 — see §4.

**nlspdmpower.xml** — 27 modes defined, **dormant = 24**
- Stage 1 (20 items): `1,2,3,4,5,10,11,12,13,14,15,16` → `0x00000000`; `8,9,17,19` → `0x05050505`; `6,7,18,20` → `0x50505050`. Skipped: 21,22,29,30,31,32 (all `0x00000000`).
- Stage 2 (20 items): `11,12` → `0x00000000`; `1,2,8,9,10,14,15,17,19` → `0x05050505`; `3,4,5,6,7,13,16,18,20` → `0x50505050`. Skipped: 21,22,31,32 (`0x00000000`), **29 (`0x05050505`), 30 (`0x50505050`) — live patterns, lost (see §4)**.
- Stage 3: **`apply_default_siren_settings="true"`, zero items, no `<Sequences>` element at all** — a handover-only mode; the parser marks it present on the flag alone. ✅

**nlspdscouts.xml** — 26 modes defined, **dormant = 23**
- Stage 1 (20 items): `1–14` → `0x00000000`; `15,16,19` → `0x05050505`; `17,18,20` → `0x50505050`. Skipped: 21,22,23,24,29,30,31,32 (all zero).
- Stage 2 (20 items): `1,4,10,11,13,15,16,19` → `0x05050505`; `2,3,9,12,14,17,18,20` → `0x50505050`; `5,6,7,8` → `0x00000000`. Skipped: **29 (`0x05050505`), 30 (`0x50505050`)**, rest zero.
- Stage 3: `apply_default_siren_settings="true"`, zero items, no `<Sequences>`. ✅

**nlspdumk.xml** — 26 modes defined, **dormant = 23**
- Stage 1 (20 items): identical layout to scouts Stage 1; skipped ids all zero-word.
- Stage 2 (20 items): identical layout to scouts Stage 2; all skipped ids zero-word here.
- Stage 3: `apply_default_siren_settings="true"`, zero items, no `<Sequences>`. ✅

**basicxml.xml** — 1 mode defined, **dormant = 0**
- Stage 1: `apply_default_siren_settings="true"`, zero items, only a `<Yield>` child. Parses **valid** (flag alone marks the mode present). Behavior before/after the fix: §6.

**TEMPLATE/default.xml** (control) — 15 modes, **dormant = 12**
- Stage 1: ids 11,12,13,14 → `0x55555555/0xaaaaaaaa/0xaaaaaaaa/0x55555555`. Stage 2: 8 items (ids 2,5,9,10 + 11–14). Stage 3: flag + 4 special items (left/right head & tail lights, wig-wag words `0x33333333/0xcccccccc`). Unchanged by the fix, bit-exact before and after.

**Dormant lists (all tolerated, counted in `dormantModes`, items not
retained — by design, v1 drives stages only):**
- mpower (24): Phaser, Horn, Park 1, Park 2/3, Park 1 night, Park 2/3 night, Cruise 1, Cruise 2, TA Left, TA Diverge, TA Right, TA Warn, Takedown, Left Alley, Right Alley, Left Door Kill, Right Door Kill, Left Indicator, Left Indicator 2, Right Indicator, Right Indicator 2, Hazards, Hazards 2, Braking.
- scouts / umk (23 each): Phaser, Horn, Park 1, Park 3, Park 1 night, Park 3 night, Cruise 1, Cruise 2, TA Left, TA Diverge, TA Right, TA Warn, TA Night Fog, Takedown 1, Takedown 2, Left Alley, Right Alley, Left Indicator, Right Indicator, Hazards, Left Indicator 2, Right Indicator 2, Hazards 2.
- template (12): TA Left, TA Diverge, TA Right, TA Warn, Stage 3 Yelp, Left Door Kill, Right Door Kill, Left Indicator, Right Indicator, Brakes, LA, RA.
- basicxml: none.

## 3. Q1 — where does the stage cycle come from?

**What the files declare.** Every file carries an explicit cycle:
`<ControlGroup name="Stages" cycle="CYCLE_STAGES" …><Modes><Mode>…`
with **text-content** entries —
- the three packs: `Stage 1`, `Stage 2`, `Stage 3` (plus separate TA / Cruise / Takedown / Alley groups, which are not stage cycles);
- basicxml: `Stage 1` only;
- the template: `Stage 1`, **`Stage 2, TA Diverge`** (one entry naming
  two modes: the stage plus a TA overlay DLS layers on at that step),
  and `Stage 3` — whose entry carries its own `toggle="TOGGLE_STAGE3"`
  attribute.

**Before the fix:** our parser never read `<ControlGroups>` at all;
slots were hardcoded to the mode names "Stage 1"/"Stage 2"/"Stage 3".
That agreed with every file in this set by convention — but a config
whose cycle walks different modes, a different order, or fewer modes
would have been staged wrong with no warning.

**After the fix:** `DlsStageCycleNames()` reads the group bound to
`cycle="CYCLE_STAGES"` (name `Stages` accepted as fallback signal) and
`ParseDlsText` assigns slots by its list, in order, first comma token
per entry (overlay companions like the template's TA Diverge are not
slotted; the mode still counts dormant from its own definition). A
defined mode the group does not list among its first three entries is
dormant **even if named like a stage** — the declaration is
authoritative. With no usable group, the old name matching applies
unchanged. Proof on host: all five real files produce **byte-identical
dumps before/after**; a synthetic reversed group (`Stage 2`, `Stage 1`)
flips the slots to follow the group; a group listing only `Phaser`
promotes Phaser to slot 1 and sends the defined-but-unlisted Stage 1
to dormant; the shipped no-group self-test sample parses exactly as
before.

## 4. Construct audit — what the parser does with each real construct

| construct | verdict |
|---|---|
| Comma id lists, up to 18 ids in one `<Item>` | expanded in order, all sharing the item's sequence — bit-exact |
| **Siren ids 21–32** (these cars define 32-light layouts; the engine models 20, `kDlsMaxLights` — every stock carcols setting defines exactly 20) | ids > 20 silently skipped by `DlsAddItemIds`. Benign where the skipped sequences are `0x00000000` — true for **all Stage 1s** and umk's Stage 2 (explicit "off" entries for lights 21–32; nothing visible lost). **Real loss:** mpower + scouts Stage 2 skip ids 29 (`0x05050505`) and 30 (`0x50505050`) — two lights' choreography dropped on a 20-light rig. Not a misparse; a documented engine ceiling, unchanged by this fix |
| 24-item-per-mode cap (`kDlsMaxSeqItems`) | never reached by a stage mode after the ≤20 filter (max stored = 20 in every stage of every file); dormant modes aren't itemized |
| Sequence strings | every sequence in all five files is exactly 32 chars (censuses 70/77/77/0/40) — nothing truncated by the 32-step word or the 40-char attribute buffer; alphabet is 0/1 only |
| Comments containing markup (mpower: 6, incl. a 3,551-char commented-out audio block; scouts: a commented-out `<Triggers>`) | the parser does not strip comments, so every comment body was audited: they contain only `AudioMode`/`Sound`/`Requirements`/`Time`/`Speed` markup — no `<Mode`, `<Item`, `<Sequences` or close-tag text, so no ghost modes/items and no premature element ends occur in this set. (Latent hazard for arbitrary files, not a defect here) |
| Extra mode sub-elements: `Yield`, `Extras`, `SirenSettings`, `Triggers`, `Requirements` | ignored; only `<Sequences>` is read, and only for stage modes |
| Sequences-free Stage 3 (all three packs: flag, `Triggers`/`Yield`/`Extras`, **no `<Sequences>`**) | handled — mode present on the flag alone |
| Extra top-level elements `<DefaultMode>`, `<PatternSync>` | ignored; the first `<Modes>` in each file is the real mode list |
| `apply_default_siren_settings` on a dormant mode (mpower's `Phaser`) | inert — the flag is only read for stage slots. Correct: Phaser is a horn-triggered overlay, not a stage |
| Attributes | no `<Item>` in the set carries anything beyond `id`/`sequence`; mode names ≤ 14 chars (< 48 cap); no multi-line tags (0 newlines inside tags anywhere), so the attr reader's space/tab rule is satisfied everywhere in this set |
| Single `<Model>` per file, CRLF endings | both fine; cycle-name extraction trims `\r` |
| Unknown special-id tokens (`leftCornerLight`-style) | none occur — the only special tokens in the whole set are the template's four head/tail names, all known to `DlsKindForName` |

## 5. Q2 — basicxml's sequences-free default-siren Stage 1

**Before the fix: a dark, silent car — no crash.** The parse was
always fine (valid; Stage 1 in slot 1 with the flag set, 0 items,
marked present). But `DlsRunInstance` computed the native-siren demand
as `stage == 3 && mode->applyDefaultSiren && seated`, so the flag on
Stage 1 could never fire. Harness truth table for basicxml's parsed
config, player seated, old formula: siren = 0 at stages 0, 1, 2, 3.
Stage 1 has no items to sequence, stages 2–3 don't exist in the file —
the car's **only** mode was a complete no-op at every cycle step,
contradicting DLS semantics ("the car's native siren, under DLS
control", with the file's siren audio modes all keyed to
`LightMode Stage 1 active`).

**After the fix:** the demand is `mode->applyDefaultSiren && seated`
at whichever stage is active. basicxml at Stage 1 now runs the native
siren (stock pattern + siren audio) while the player is seated, and
nothing at Off. If a handover mode also carries sequences, they still
render — the sequencing loops run independently of the siren demand.
The packs' Stage 3 handovers behave exactly as before (flag on slot
3), and the embedded fleet configs are untouched (their stage 3s carry
the flag).

## 6. Fixes made (both defects were genuine)

1. **Parser — declared stage cycle** (`src/main.cpp`): new
   `DlsStageCycleNames()` + slot assignment in `ParseDlsText` from
   the config's Stages control group; conventional Stage 1/2/3 name
   matching kept as the no-group fallback. Header comment updated.
2. **Engine — handover flag honored at any stage** (`DlsRunInstance`):
   the `in.stage == 3` term removed from `wantSiren`; comment
   overwritten to state the any-stage rule.
3. **Self-test** (boot, `lspdnx-selftest.txt`): added a second sample
   pinning both behaviors — reversed declared cycle (slot 1 = Stage
   2's item, slot 2 = the sequences-free handover Stage 1, dormant 0)
   — plus a report line: `PHASE2 dls cycle slot1 items=1 slot2
   handover=1 OK`. Existing checks untouched.

No other engine behavior changed. Host verification after the fix:
dumps for all five files byte-identical to the pre-fix run (which was
itself bit-exact against ElementTree ground truth).

## 7. Build

| | bytes | SHA256 | ModuleId |
|---|---|---|---|
| before | 110,592 | `a085d6cecfcdbe4bf0320a18771b82a89e6229edb71e5ca9e6de414a23e13a55` | (of that build) |
| **after** | **114,688** | **`481567020188bd8a8380f588e76ec44952160f9ab7126c94bdd82785a9acc760`** | **`77171d36dd96467948aff8e44cb0bf454b9f0b3c`** |

`build.sh` post-checks PASS. `build/lspdnx.nro` is the deliverable.

**Hardware check for StarkillerVv:** fill real model names into
basicxml's `vehicles=`, install it as `lspdnx-dls-<model>.xml`, take
that car out: D-pad Left once → Stage 1 = **native siren lights +
sound while seated**, Off stops it. And `lspdnx-selftest.txt` should
show the new `PHASE2 dls cycle … OK` line with `PHASE2 PASS`.

---

# Part 2 — extended set (22 files, 68 model bindings)

Same method as Part 1, on the post-fix parser: the shipped parser
span compiled on the host, driven by a manifest of every
(file, declared model) pair, plus one negative control per file.
Ground truth recomputed with ElementTree, this time with
cycle-derivation-aware expectations (slots from each file's declared
Stages group). **Result: all 68 pairs bit-exact (items, order,
sequence words, per-slot `apply_default_siren_settings`, dormant
counts), all 22 negatives rejected, no parser bug found — no code
changed, no rebuild for this pass.** Every file in the extended set
declares a Stages control group; every sequence in the whole corpus
is exactly 32 chars; the longest `id` attribute is 56 chars (< 96
cap); the longest `vehicles=` list is 12 models (~110 chars < 160).

## Per-file results (new arrivals)

| file | binds | modes | dormant | stage slots (items / flag) |
|---|---|---|---|---|
| bravo/bravolguard/lguardarjent.xml | lguard, lguardal | 7 | 4 (TA Left/Diverge/Right, Takedown) | S1 16 items +flag, S2 15 +flag, S3 flag-only |
| bravo/bravolguard/lguardled.xml | lguardcont, lguardeveron, lguardfc, lguardri, lguardyo | 1 | 0 | **only mode is "Stage 3" (flag-only) → lands in slot 1** |
| bravo/bravolguard/lguardrotators.xml | lguardst, lguardsk | 1 | 0 | same single-mode shape → slot 1 |
| bravo/bravopranger/saspbf400.xml | parkbf400 | 1 | 0 | same → slot 1 |
| bravo/bravopranger/saspcode3.xml | **12 models** incl. stock `pranger` | 6 | 3 (TA) | S1 13 +flag, S2 8 +flag, S3 flag-only |
| bravo/bravopranger/saspcode3ta.xml | 8 models | 6 | 3 (TA) | S1 14 +flag, S2 9 +flag, S3 flag-only |
| bravo/bravopranger/saspliberty.xml | prangerri, prangeryo2, prangerme2 | 6 | 3 (TA) | S1 14 +flag, S2 6 +flag, S3 flag-only |
| bravo/bravopranger/saspmx7000ta.xml | sasplguardlr, prangerlrold, prangerstanier2, saspsteed | 4 | 3 (TA, flags inert) | "Stage 3" flag-only → **slot 1** |
| bravo/bravopranger/saspoutlaw.xml | proutlaw, prangerverus | 1 | 0 | single mode → slot 1 |
| bravo/bravopranger/sasppursuit.xml | 5 models | 6 | 3 (TA) | S1 14 +flag, S2 12 +flag, S3 flag-only |
| bravo/bravopranger/sasprotators.xml | 7 models (4 shared with mx7000ta — lightbar variants of the same cars) | 4 | 3 (TA) | "Stage 3" flag-only → slot 1 |
| bravo/bravopranger/saspslick.xml | prangerlr2, prangeralk9 | 4 | 1 (Takedown) | S1 11 items from a single `<Item>`, S2 9 from one, S3 flag-only |
| bravo/bravopranger/saspstalk.xml | prangerstalker | 3 | 0 | S1 14 +flag, S2 11 +flag, S3 flag-only |
| bravo/bravopranger/saspstalkxl.xml | parkstalker | 3 | 0 | S1 18 +flag, S2 13 +flag, S3 flag-only |
| bravo/bravopranger/saspvector.xml | prangerpat | 4 | 3 (TA) | "Stage 3" flag-only → slot 1 |
| lspd_vista.xml | policeold71 | 3 | 0 | S1 20 items +flag, S2 20 +flag, S3 flag-only; ids reach 22 → 2 ids skipped per stage by the 20-light ceiling |
| sahpicv.xml | sahpicv | 6 | 3 (Yelp, Park 2, Park 3) | **S1: 6 items AND the handover flag together** (ids 5/6 live: `0x07070707`/`0x70707070`), S2 6 items, S3 6 items +flag |
| norwalksheriff.xml | norwalksheriff | 7 | 4 (TA) | see below — the exception file |

Notes on shapes the small files prove out:

- **The bravo pattern is flag-driven.** Most bravo stages carry
  `apply_default_siren_settings="true"` *alongside* their sequences,
  and their Stage 3 is flag-only. With the Part 1 engine fix, those
  stages now run sequenced lights and the native siren together, as
  authored; before the fix the flags on Stages 1–2 were ignored.
- **Single-mode files validate the cycle derivation in the wild.**
  Six files' entire config is one mode named "Stage 3" whose Stages
  group reads `['Stage 3']`. The derivation puts it in **slot 1**:
  first D-pad press = the handover. Pure name matching (pre-fix)
  parked it in slot 3 behind two dead steps.
- **sahpicv Stage 1** is the combined shape from the fix mandate —
  sequences *and* the flag on one mode — and behaves accordingly.

## norwalksheriff.xml — what 125 KB breaks (and what it doesn't)

125,276 B, one model, 7 modes. Two independent findings, **neither
is a parser bug**:

1. **The file never reaches the parser on console.** `DlsResolve`
   reads SD configs via `scriptReadFile` with capacity
   `sizeof(g_xmlWork) - 1` = 65,535 B, and the host's `Storage::Read`
   (ScriptHookV-NX `source/core/storage.cpp`) refuses any file
   larger than capacity outright — error `0x10001`, returns false,
   **no partial data, no truncation, no overrun**. `norwalksheriff`
   is not in the embedded fleet table, so the resolver falls through
   to "no DLS config": the car is simply never lighting-controlled.
   (For scale: `<Modes>` spans bytes 1,191–124,732 of the file; a
   hypothetical 64 KiB prefix would land mid-Stage-2 and couldn't
   even close `<Modes>` — but that path never executes.) Every
   other file in the corpus is ≤ 23,319 B and unaffected. Raising
   the ceiling would mean a bigger shared scratch buffer — a design
   call, not a parser fix, and pointless without finding 2 resolved.
2. **Its stage choreography is written in a schema our engine
   doesn't consume.** 118,269 of the 125,276 bytes are three
   ~38.7 KB per-mode `<SirenSettings>` blocks (DLS v2's per-mode
   carcols override: falloff, cone angles, per-light `<sequencer
   value="…">` patterns). The stage modes contain **no `<Sequences>`
   at all**. The parser handles the file cleanly — binds, valid,
   dormant = 4 (the TA modes, which do use `<Sequences>`), Stage 3
   present on its flag — but Stages 1–2 store zero items because
   there is nothing in the driven subset to store; only the Stage-3
   native handover would ever fire. Driving this file as authored
   would require implementing SirenSettings sequencers (a different
   pattern source than carcols + `<Sequences>`), not fixing a parse
   defect. The same blocks appear in miniature inside the
   neversober81 modes (Part 1 §4) and are ignored there too — those
   files work because their stages *also* carry `<Sequences>`.
