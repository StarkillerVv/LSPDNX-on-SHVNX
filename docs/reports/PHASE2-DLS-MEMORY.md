# Phase 2 — DLS on the memory backend (real DLS)

Built 2026-10-18 on StarkillerVv's go, after the Route B probe line
closed the §6 gate 4 of 4 (DLS-MEMORY.md §5q: the sequencer reads
the global siren-settings table **live** per beat; adoption = none).

**Deliverable:** `build/lspdnx.nro` — 126,976 B, SHA256
`734586d356f2221ece53fdabafcf463298d1701642d0e8522c65798736e94935`,
ModuleId `af8b6b2df317857f04065c9e0df0235fbae307b7` (SHA1 stamp by
build.sh, as always). Build audits PASS (fingerprint 5/5 against
bindings.hpp + the game ELF; signature audit: 9 settings × 20
colors unmask exactly to kDlsFleet, model→setting map consistent
across the provenance comment and `kDlsModelSettings`). Rebuilds
are byte-identical. Post-checks PASS (NRO magic/size/ModuleId, no
DT_INIT_ARRAY ctors).

## What was reused vs new

**Reused, untouched in behavior** (the parked Route A build's input
side, in this same tree):

- The DLS v2 XML parser (`ParseDlsText`): ControlGroups-derived
  stage cycle, `apply_default_siren_settings` honored at any stage,
  comma id lists, special ids, dormant-mode counting — bit-exact
  against the 22-config corpus, as before.
- Config resolution: SD override `lspdnx-dls-<model>.xml` →
  embedded default → none (`DlsResolve` + the 8-entry cache).
- The carcols tables (`kDlsFleet`: 16 models, 20 lights, colors)
  and the embedded choreography (`BuildEmbeddedDls`, incl. the
  `police` template stage items).
- The DLS menu page (Stage / Config / Vehicle rows) and the
  DPadLeft stage cycle (0-1-2-3-0, driver only, menu closed).
- The special-light composition for head/tail/indicator items
  (pair-OR headlights/tails, per-side indicators) — see below.

**New** (donor: `routeb-diff/src72`, the hardware-proven probe):

- `src/svc.s` — the probe's svc 0x6 stub, verbatim (proven runs
  3–10; mechanically identical to the host's own stub).
- The memory backend inside `src/main.cpp` (the "DLS memory
  backend" section): svc-validated memory helpers, the main-base
  fingerprint walk, the XOR-masked F2 signature tables, the
  region collect → sort/dedupe → disposition pass (v6.1 module
  grouping: MOD0/shape leaders, bounded followers, type-5 heap
  never absorbed, own-image exclusion, main-image allowlist), the
  stream matcher (ring continuity across chunks/regions), found-
  block collection, the §6 verify gate + snapshot, stage
  application, restore, and the applied-state reconciler
  (`DlsMemSync`).

## The backend swap

- `GRAPHICS::DRAW_LIGHT_WITH_RANGE` and the whole siren-bone
  rendering path (`DlsResolveBones`, bone probes, the tuned
  env-light constants) are **deleted**. Grep proof: the only
  remaining `DRAW_LIGHT` occurrence in `src/main.cpp` is the
  Phase 2 header comment recording the deletion; there are zero
  code references.
- The parked engine's `apply_default_siren_settings` handover
  (`SET_VEHICLE_SIREN` on/off) is also **deleted** — `SET_VEHICLE_
  SIREN` now appears **zero** times in the source. The memory
  contract's adoption clause forbids touching the vehicle's siren
  state to make a pattern land, and the flag is expressed the PC
  way instead: restore the id's block to stock and write nothing
  while the stage holds. (The player runs the siren; the hardware
  test does exactly that.)
- `DlsRunInstance` keeps only the special items: head/tail/
  indicator sequences are stepped per frame and driven with the
  same natives as before. They have no slots in the settings
  table (the block is exactly 20 siren records), so table writes
  cannot express them; dropping them would have silently cut the
  template Stage 3 wig-wags and every config's headlight items.

## Where the scanner lives in the plugin lifecycle

`Run()` calls `DlsMemTick()` every tick, immediately before
`DlsTick()`. It advances a four-phase state machine in slices —
base search (512 svc-walk steps/call) → region collect (512/call,
then sort + dedupe + dispositions in one pass) → chunked scan
(time-boxed: ≥4 chunks, stop at ~2 ms of game time, 64-chunk hard
cap per call) → done. Matcher state (ring, stream cursor, F2
throttle) persists between calls, so slicing is invisible to the
scan. Nothing else waits on it: duty, doors, garages and the menu
run from the first tick; DLS simply stays dark until the table is
located, and the DLS page says so (Stage row "no table", footer
"locating the siren table (boot scan)…" / "siren table not
found"). On the probe line the same scan took the better part of
a minute of game time; expect the same order here.

Selection follows the probe's proven rule: the first order-0
(RGB) found block per id wins; an id the scan didn't see directly
is derived by 0x5E8 pitch from the nearest found block — and the
verify gate (below) is what makes a derived address safe. If the
scan finishes with no blocks, the backend fails dark for the
whole session.

## The §6 contract, mapped to code

| Contract | Code |
|---|---|
| Boot re-scan; one block addresses all ids at 0x5E8 pitch | `DlsMemTick`/`DmScanStep`/`DmNoteFoundBlock`; `DlsMemBlockFor` (exact found block, else pitch derivation) |
| Verify before first write: header 20 / id / BPM 220 / 20 colors byte-exact vs embedded carcols | `DlsMemVerifyBlock` (colors vs `0xFF000000 \| SigColor(...)`, the audit-checked masked table) |
| Snapshot the id's original 0x5E8 before its first write | `DlsMemVerifyBlock` reads into `g_dlsMemSnap`; one active id ⇒ one snapshot buffer |
| Writes: in-place u32 per light record (block + 0x48 + light×0x48), FlashSeq +0x20 | `DlsMemApplyMode` via `DmWriteWord32` (writable-validated + readback-checked per word; a mid-apply fault restores the snapshot before failing) |
| Adoption: NONE — never touch vehicle siren state | No siren native is called by the engine at all (grep: 0) |
| Restore = write the snapshot back | `DlsMemWriteSnapshotBack` (span validated writable, full 0x5E8 written back, full readback comparison; failure is sticky in diagnostics) |
| Only one player-active id | `DlsMemState` applied record (`apId/apStage/apCfg/apWritten/apDefault`) reconciled by `DlsMemSync` every tick |

**Restore triggers** (all in `DlsMemSync` / `DlsMemReleaseAll`):
stage → 0; instance detach (vehicle deleted, or shutdown when
entering another DLS vehicle / garage store-delete); the active
setting id changes (previous id restored first); the resolved
config object changes (cache recycle); a default-siren stage
takes over a written id. A stage change on the same id + config
needs no restore-first — application overwrites all 20 FlashSeq
words. Config *source* changes reach the engine as a different
`DlsCfg` pointer/source via `DlsResolve`, which the reconciler's
tuple compare catches.

**Sequence mapping:** the parser stores char *i* of a config
sequence at bit *i*; the table's FlashSeq wants bit (31 − *i*),
so application bit-reverses the parser word
(`DlsBitReverse32`). This is the convention proven in runs 3–10
(mask/pattern bit position = 31 − (beat mod 32); a parser word
`0x55555555` is the alternating pattern starting ON at step 0).
Lights a mode does not name get FlashSeq 0 (dark) — the parked
engine's treatment (a mode replaces the whole light show).

## Decisions / flagged ambiguities

1. **Colors are never written.** DLS items in the parked data
   model carry no color (colors live in `DlsCfg.lightRgb`, sourced
   from carcols — exactly what already sits in the table, as the
   verify gate proves byte-exactly). Per the contract ("if the
   mode's item carries a color… otherwise leave the stock color
   word untouched"), the +0x38 write hook is `DlsMemApplyMode`
   if a future config dialect grows per-item colors.
2. **RotationSeq is never written.** The parked model has no
   rotation data; stock stays (0xFFFFFFFF in every fleet block).
   Conservative option taken, per spec.
3. **Duplicate siren id within one mode: last item wins.** One
   word per light exists in the table; no corpus config exercises
   duplicates.
4. **A stage slot whose mode is not present** (config defines
   fewer stages than the 0–3 cycle) **applies as all-dark** (20
   zero FlashSeq words) — the parked engine rendered nothing for
   such a slot, so the visible result matches.
5. **Models with a config but no sirenSettings id** (`police5`,
   `policeb2`, `pbus`, and SD-config-only models) get no memory
   control — there is no block to address. The Stage row shows
   "no id". The fleet's 16 mapped models are unaffected.
6. **apply-default stages no longer force the siren on** (the
   parked build did, via `SET_VEHICLE_SIREN`). Deliberate: the
   contract forbids touching vehicle siren state, and PC DLS
   doesn't own the siren switch either — it restores default
   settings and the native sequencer plays them when the siren
   runs.
7. **Multi-copy caveat (run 9):** duplicate table-like copies
   exist in memory; selection is the probe's (first order-0 block
   in address order), which the run-10 write test proved is the
   live table. The verify gate guards correctness of content,
   not liveness — if a future boot ever picked a dead copy, the
   symptom would be "stages apply in the self-test counters but
   patterns don't change", and the anchor row (`tbl=`) names the
   block that was used.
8. **Main-image allowlist needs the fingerprint base.** If the
   base search ever failed, the scan still runs (module grouping
   is structural) but main's own regions lose their allowlist —
   fail-dark direction only.

## Diagnostics (lspdnx-selftest.txt)

All pre-existing rows are unchanged. Two rows are added, and the
file is now **overwritten** whenever the backend's diagnostics
change (scan completion, each stage application, each restore), so
the sent-back file shows the final state, not the boot state:

- `PHASE2 dlsmem scan=<running|found|notfound> blocks=<n>
  [tbl=<anchorId>@0x<anchorBlock>]`
- `PHASE2 dlsmem id=<activeId|-> stage=<n|-> applies=<n>
  restores=<n> vfail=<n> <OK|RESTOREFAIL>`

The self-test performs **no** test writes: verification shown in
the rows happens through real stage application only (a safe
verify-only pass over the live table was deliberately not added).

## Hardware test

See the run script in the delivery message (stock v1.1, all
routeb probes removed, Stanier id-13 stage walk, police2 id-1,
sheriff sharing id 13; files back: `lspdnx-selftest.txt` +
`stations.txt` + observations).

## Headlight independence (2026-10-18)

**Rule (StarkillerVv): no DLS config may ever touch the headlights —
they are completely independent.** Both failure directions were seen
on hardware the same day:

- Oliver Raw's police3 SD config carries all-zero sequences on
  `leftHeadLight` / `rightHeadLight` / `leftTailLight` /
  `rightTailLight` in its Stage 3, and the engine drove those items
  with per-step natives — entering Stage 3 **forced the headlights
  off**.
- The embedded/default choreography's Stage 3 carried the template's
  head/tail wig-wag items — entering Stage 3 **forced the headlights
  on** and wiggled them.

**What was removed (src/main.cpp):**

- `DlsRunInstance`: the head/tail composition is gone. The two
  drive blocks (`VEHICLE::SET_VEHICLE_LIGHTS`,
  `VEHICLE::SET_VEHICLE_TAIL_LIGHTS`), their mode-exit reset
  branches, and the switch cases for `kDlsHeadL` / `kDlsHeadR` /
  `kDlsTailL` / `kDlsTailR` were deleted; those kinds now fall
  through the item loop untouched. The `DlsShutdownInstance`
  lights/tails restore pair went with them — the instance never
  imposes lights state, so shutdown has nothing of ours to restore;
  the vehicle's lights are whatever the game and player left.
- `BuildEmbeddedDls`: `DlsAddWigWag()` and both call sites (template
  `police` Stage 3, generated Stage 3) deleted. Every embedded /
  generated Stage 3 is now a pure `apply_default_siren_settings`
  handover carrying zero items.
- The `DlsInstance` fields `lightsMode` / `tailDriven` / `tailOn`
  and the `g_p2n.setLights` / `g_p2n.setTail` native probes were
  removed; a source grep over `src/` confirms zero remaining
  references to either native.

**What deliberately did NOT change:**

- **Parser fidelity.** The four special ids still parse to their
  kinds and are stored as items (config counts stay truthful — the
  boot fixture still asserts a parsed Stage 3 headlight item). They
  are parsed-but-inert: bookkeeping unchanged, application skips
  them. SD configs need no edits; Oliver's file works as shipped,
  its Stage 3 zeros now simply do nothing.
- **Apply-default semantics.** A Stage 3 with
  `apply_default_siren_settings` still hands the SIRENS to the
  vanilla sequencer (block restored to stock, nothing written while
  the stage holds), and the fleet test still records it as DEFAULT
  via the flag. If the game's own stock pattern flashes lamps
  during that handover, that is vanilla behavior — not config
  interference; the distinction matters and is on record here.
- **Indicators — the flagged seam.** `leftIndicator` /
  `rightIndicator` special items keep their per-step native drives
  exactly as before. StarkillerVv named headlights only; the rule
  extends to indicators by his word, not by assumption.

**Self-test honesty:** the printed rows are unchanged (`s3siren=`
still reports the apply-default flag). One internal assertion did
change meaning and was updated: embedded police Stage 3 composition,
`itemCount == 4` → `itemCount == 0` — it now verifies the
independence property (pure handover, zero driven items) instead of
the old wig-wag set.

**Build:** 167,936 B, SHA256
`cd555140676f0317b28b6947c66958f72483c058cd7a0c0d5c0c1861c409e257`,
ModuleId `1b2f3bbc885b6d4cf1f3037d78259df6007d3e6f` — fingerprint
audit 5/5, signature audit PASS, post-checks PASS, byte-identical
across two rebuilds.

**Retest (four combinations):** police3 with the SD config and
headlights ON — cycle to Stage 3, headlights stay on; headlights
OFF — Stage 3 must not turn them on. Embedded/default config (e.g.
the Stanier, no SD override) with headlights OFF — Stage 3 stays
dark, no forced-on, no wig-wags; headlights ON — Stage 3 leaves
them on. In all four, Stage 3 sirens behave as before (stock
handover). Files back: `lspdnx-selftest.txt`.

## Headlight regression, tap/hold rework, config cycling (2026-10-18)

One build, three workstreams: the "only high beam" regression
from the independence build above, the eaten D-pad Left taps, and
the DLS page Config-row cycling StarkillerVv asked for.

### 1. "You broke the original headlight control.. Now only high beam"

**Mechanism, with the evidence graded.** The headlight control is
D-pad Right (his clarification; the siren is L3). Three candidate
paths were audited end to end:

- **Input path — RULED OUT.** The headlight control id is **74**
  (`INPUT_VEH_HEADLIGHT`, dev_ng `commands_pad.sch`; the count
  through the enum's sequential values agrees with the plugin's
  own anchor constants at 27/75/76). Traced through every
  suppression set in the plugin: the 48-id menu capture
  (menu-open only; enumerated in full — 74 absent), the on-duty
  phone block (`DISABLE_CONTROL_ACTION` of 27 + the contiguous
  172–186 cellphone range — 74 outside it), the LB-held phone
  gate (27 + 172), and the RB-branch X suppression (203, group 2
  only). Those are all the `DISABLE_CONTROL_ACTION` call sites
  that exist. DoorLock only *reads* id 190 (frontend right) on
  foot (`CtrlJust` — a query); it disables nothing. Nothing in
  the plugin ever disables or consumes control 74 in any state.
- **Probe misalignment — RULED OUT.** `ProbePhase2Natives`
  assigns every flag as `g_p2n.<field> =
  nativeIsAvailable(0x<hash>ULL)` — named field + explicit hash
  literal per line; there is no positional table to shift when
  `setLights`/`setTail` were removed. All 27 assignments were
  re-verified mechanically against `include/natives.h`: 27/27
  hashes resolve to the natives the fields intend (the four
  name differences are the expectation labels, not the code:
  `groundZ` = `GET_GROUND_Z_FOR_3D_COORD`, the `near*` flags =
  the `IS_ANY_*_NEAR_POINT` family). The one lights getter,
  `lightsState` (`GET_VEHICLE_LIGHTS_STATE`), is probed but
  never called anywhere.
- **Lights-call census.** The ONLY lights-affecting calls left
  in `src/` are `SET_VEHICLE_INDICATOR_LIGHTS` (DLS indicator
  specials + the pullover's hazard pair). Zero
  `SET_VEHICLE_LIGHTS` / `SET_VEHICLE_TAIL_LIGHTS` /
  `SET_VEHICLE_FULLBEAM` / brake-light call sites remain, and
  `SET_VEHICLE_EXTRA` is probed but never called. So within a
  fresh session the table writes are the **only** lever the
  plugin has on the headlight circuit — the masking story's
  shape holds: pre-independence, the per-step
  `SET_VEHICLE_LIGHTS`/`SET_VEHICLE_TAIL_LIGHTS` drives (and the
  shutdown restore pair) kept actively managing the lights
  circuit in exactly the configurations under test; with the
  drives deleted per the independence rule, whatever the
  FlashSeq writes do to a headlight-sharing lamp stands
  unopposed.

**What the table data says.** The stock blocks were re-extracted
from the run 6.1 captures (every block validated: header count
20 + id + all 20 colors byte-exact vs `kDlsFleet`). Findings:

- The sequencer's own headlight channel is NOT fed by the 20
  records: runs 3–5/10 account for all 20 records as the A1/A2
  siren-lamp cohorts, and the dedicated headlight pair A3 in the
  per-vehicle SirenBuffer is pure beat bookkeeping
  ([one-hot(beat), one-hot(beat−1)] in every on-state). The
  settings **header** record carries the head/tail sequencer
  words at +0x38/+0x3C = `55555555`/`AAAAAAAA` — identical in
  every fleet setting dumped (1, 2, 12, 13). `DlsMemApplyMode`
  never writes the header (records only), and restore is a
  faithful whole-block write-back, so that channel is untouched
  by construction.
- **Settings 2 (police3) and 12 (fbi/fbi2): ids 10 and 11 are
  WHITE (`ffffff`) with stock FlashSeq `55555555` / `AAAAAAAA`**
  — a complementary alternating pair, and the only non-padding
  white ids in either setting. Every stage application writes 0
  (dark) to both for any mode that doesn't name them (a mode
  replaces the whole light show). Those are the lamps the
  low-beam circuit shares on those models: pinned dark for as
  long as a stage stands, low beam dead; the high beam is a
  separate circuit and kept answering — the reported symptom
  exactly.
- Settings 1/13 (Stanier, police2 — no white ids at all), 4 and
  7 (none), 5/8 and 6 (whites only as stock-dark padding) offer
  **no per-setting identification from the table data** — said
  plainly: if the symptom reproduces on the Stanier, the record
  data cannot name the ids, and the contingency is to stop
  zeroing unnamed ids for that setting (stage look becomes
  named-replace over the stock pattern). Not shipped
  pre-emptively: it changes every stage's look fleet-wide and
  contradicts the observed-good unlisted = dark behavior.

**The fix.** `DlsMemApplyMode` never writes the headlight-bound
ids — `DlsMemIsHeadlightId`: settings 2 and 12, ids 10 and 11.
Skipped ids keep their stock words (the apply path is the
table's only writer; restore is whole-block). The independence
rule is intact (no native drives returned; configs still cannot
touch head/tail specials), and the fleet test is unaffected by
construction: its stage verdicts are counter-based
(applies/verify deltas), the verify gate reads colors only, and
applies still counts once per application.

**Residual risk.** The 10/11 identification is data-grounded
(only white pair, complementary, in exactly the two modern
settings) but not lamp-proven — the parked lamp-identification
problem; the hardware retest below is the proof. If police3's
low beam is still pinned with the skip standing, the white pair
is exonerated and the fallback above (per-setting
preserve-stock-for-unnamed) is the next step, on his word.

### 2. D-pad Left tap/hold — eaten taps

StarkillerVv: *"sometimes it doesn't register if I don't release
my finger super quickly."* The as-built path (`DlsTick`): press
tracked from its rising edge; crossing 450 ms while still down
fired the mute toggle and set `g_dleftConsumed`; a release
before the threshold fired the stage cycle. Dead paths found,
with the code evidence:

- **DP-1 (the common one).** A hold ≥450 ms with the siren OFF
  at the press: the hold branch set `consumed = true`
  unconditionally ("the hold is spent either way") but the
  toggle itself was gated on `g_dleftSirenOn &&` a live
  re-check — so nothing was written, no feed posted, and the
  release couldn't cycle either. A completely dead press — and
  most driving is siren-off. Any intended tap that merely
  lingered past 450 ms died the same way.
- **DP-2.** Siren on at the press, off at the threshold tick
  (the `IS_VEHICLE_SIREN_ON` re-check): consumed, no toggle,
  dead.
- **DP-3.** Gate drop mid-press (menu opens, player exits or is
  ejected, instance rebinds): the gate branch reset
  `g_dleftDown`/`g_dleftConsumed` without classifying the press
  — a sub-threshold tap in progress was silently dropped.
- **DP-4 (boundary race).** Classification depended on which
  tick first sampled the still-down state past 450 ms vs the
  release tick — ±1 frame of jitter around the threshold, so
  the effective tap zone felt far smaller than 450 ms. His
  sentence is DP-1 + DP-4: anything but a flick got eaten.
- **DP-5 (latent).** The detach path (vehicle ceases to exist)
  left `g_dleftDown` set across instances; a later release
  could classify against the wrong car. Cleared on detach now;
  that is also the one documented exception below.

**New timing contract (the guarantee).** Every distinct press
produces exactly one action, exactly once:

- Classification is by **measured duration** (rising-edge
  sample → release sample), threshold widened 450 → **600 ms**.
  A press that crosses the threshold between the last
  down-sample and the release is classified a hold at the
  release — no sampling race remains inside or near the tap
  zone.
- Sub-threshold → the stage cycle (release-fired). At/past
  threshold → the mute toggle: fires at the crossing while
  held, or at the release per the rule above.
- **The toggle always fires — siren on or off.** With the siren
  on it flips the live state exactly as before (state read at
  the press edge, so the port's hold-left transient can't
  invert it). With the siren off it writes the **latent** muted
  flag and the feed says so honestly: "Siren muted (latent)" /
  "Siren sound on (latent)". The latent state is tracked
  plugin-side (`g_dlsMutedLatent`; no SDK getter exists under
  an off siren), re-derived from live reads at every rising
  edge the siren is on and re-synced at every plugin mute
  write — this toggle, the pullover's Code 3 engage
  (muted = true) and snapshot restore (muted = saved value).
- Gate drop mid-press **classifies the press at the drop** by
  duration-so-far and fires its one action against the bound
  instance — never a silent discard. Single exception: the
  vehicle ceasing to exist mid-press drops the press (nothing
  left to act on).
- Unchanged: tap/hold on D-pad Left, the single-instance mute
  feed (`NotifyMute`, its own handle), the stage feed, menu
  capture, the phone rules, horn/blip initiation edges.

### 3. DLS page Config cycling (StarkillerVv's spec, revised)

*"On the DLS page at the config option, I would like to be able
to cycle through the configs I have installed."* — and his
revision: the numbered extras are **universal**, not per-model.

- **Cycle** (Config row, Left/Right), for the model of the
  vehicle the DLS instance is bound to: **Embedded** → **SD
  slot 1** (`lspdnx-dls-<model>.xml`, the existing override) →
  **Extra 1..6** (`lspdnx-dls-extra.xml`,
  `lspdnx-dls-extra-2.xml` … `lspdnx-dls-extra-6.xml`, only
  those that exist) → back to Embedded. Row value shows the
  active source: "Embedded", "SD file", or "Extra N".
  **Amendment (2026-10-22, StarkillerVv's order): extras are
  now 10** — the cycle runs Extra 1..10 (`lspdnx-dls-extra.xml`
  … `lspdnx-dls-extra-10.xml`), selection codes 1..12. The LXP3
  store needed no format change: each entry's selection is a
  full word, so only the load-time range check widened; picks
  stored under the old range read identically.
  **Amendment 2 (2026-10-22, StarkillerVv's order): a Livelights
  tier follows the Extras** — **Livelights 1..10**, selection
  codes 13..22, row value "Livelights N". Per-model files on the
  Livelights editor's stem: on the card
  `lspdnx-Livelights-<model>.xml`, `-2` … `-10`. The host
  prefixes the calling plugin's id verbatim, so these are the
  editor's own `Livelights-<model>*.xml` exports renamed with
  the `lspdnx-` prefix — the editor writes under its own
  "Livelights" id and its files are not readable by this plugin
  until renamed. Same widening mechanics: full-word selections,
  only the load-time range check widened (to 22); picks stored
  under the older ranges read identically.
- **Extras are force-bound**: an extra's parsed Modes/sequences
  apply to the current car regardless of the file's own
  `<Model vehicles>` list (ignored for extras — the parser's
  binding check is skipped on that path only). Sequences are
  id-based, so they drive the current car's setting; colors are
  never written, as always. *By design, his call: an extra
  authored for a different car's layout runs its patterns on
  whatever car it is applied to.* The Livelights tier shares
  the rule: the filename binds the model, and the file's own
  `<Model vehicles>` list is not consulted on that path either.
- **Existence = probe read** (the settings API has no
  directory listing): per model, on the first cycle press, the
  candidate files (twenty-two since the second 2026-10-22
  amendment) are
  read + parsed once and the slot map
  cached for the session — never per frame. A file that exists
  but does not parse is **skipped in the cycle and named in the
  feed** ("DLS: Extra 2 config invalid - skipped").
- **Live apply**: the pick is persisted, the model re-resolves,
  and if the config object changed the stage lands at 0 —
  `DlsMemSync` sees the new config pointer and restores the old
  application first, exactly like a config change always has.
- **Persistence**: `DlsPickStore` — a journaled SavedSettings
  record (tag `0x4C585033`, files `lspdnx-dlspick-a.bin` /
  `lspdnx-dlspick-b.bin` in the settings folder), keyed by model
  hash → selection code (0 never cycled, 1 Embedded, 2 SD 1,
  3..8 Extra 1..6; 3..12 Extra 1..10 since 2026-10-22; 13..22
  Livelights 1..10 since the second 2026-10-22 amendment), up to
  32 models. The pick is per model and
  independent per car: Extra 3 can be police3's remembered pick
  and another car's at the same time.
- **One resolution path**: `DlsResolve` consults the pick for
  every caller (its cache entries are keyed by model + pick),
  so attach, the DLS page and the fleet test all agree — the
  fleet test now also reports `cfg=extra` for a model whose
  pick is an extra (the self-test's sheriff resolve check
  accepts source 3 for the same reason). A pick whose file has
  vanished or stopped parsing falls back to the default
  resolution; the pick stays stored.
- **Default path unchanged**: for a never-cycled model the pick
  is 0 and resolution is the pre-cycling code path step for
  step — same read (`dls-<model>.xml`), same strict parse, same
  color inheritance, SD slot 1 wins, else Embedded, else none.
  The refactor into `DlsTryFile` is a pure extraction of that
  block (parse into a local, assign on success only).
- **Guards**: the row is inert with no DLS vehicle context (as
  before) and while a fleet test runs (the whole adjust path
  is, as the stage row already was). **Mid-stop interaction,
  flagged not improvised**: a config cycle during a traffic
  stop does restore + stage 0 to the DLS instance and leaves
  the stop machine untouched, per the live-apply rule; the
  stop's own end-of-stop stage restore then applies the
  restored stage *number* under the new config. No other
  interaction found — the stop snapshots siren/muted state,
  never the config.

**Build:** 176,128 B, SHA256
`802425d1a6fa15a3fad23d3df6c9d2b25b5824a16a2139b04e061d57b90324ed`,
ModuleId `004b4d2eb58a5fda3a12477e8172dd05f8b26bc3` — fingerprint
audit 5/5, signature audit PASS, post-checks PASS, byte-identical
across two rebuilds.

**Retest (combined).** Files back: `lspdnx-selftest.txt` (+
`lspdnx-stations.txt` if anything logs) and his word on the
controls.

1. *Headlight matrix.* police3 (Interceptor) with the SD file
   installed: at NO stage, then stages 1, 2, 3 — at each, cycle
   D-pad Right off → low → high → off; the control must behave
   exactly like a no-plugin game (low beam answers at every
   stage). Back to stage 0: still exact. Stanier, embedded
   config: same matrix (expected exact — no headlight ids exist
   in its table; if low beam is pinned there, say so and the
   §1 contingency goes in).
2. *Taps.* In the patrol car (siren state irrelevant): ten
   ordinary-speed D-pad Left taps in a row = ten stage cycles,
   ten stage feed lines, none eaten. Then a deliberate ~1 s
   hold with the siren OFF: exactly one feed line — the
   (latent) toggle — never silence; engage the siren with L3
   after a latent mute and it should come up silent.
3. *Config cycling.* Copy a second config in as
   `lspdnx-dls-extra.xml` (and, if handy, a deliberately broken
   one as `lspdnx-dls-extra-2.xml`). In the Interceptor, open
   the DLS page and cycle the Config row: Embedded → SD file →
   Extra 1 (the broken Extra 2 is stepped over and named in
   the feed) → back to Embedded; stages follow the selected
   file at each stop, landing at stage 0 on each change.
   Restart the game: the last pick for the Interceptor is
   still the active config when you take it out again, and
   another model still resolves its own default until it is
   cycled itself.

## Headlight control — D-pad Right tap/hold (2026-10-18)

StarkillerVv's spec, sequenced after the menu round 2 in the
same build: custom headlight control on D-pad Right — one tap =
headlights on/off, hold = flip high beam / low beam — replacing
the vanilla off→low→high cycle while driving. Build
`build/lspdnx.nro`, 176,128 B, SHA256
`364e51ede9ea032a7b24de4647ae31e23b9e5b7b7cda3da96b6c29df76af1ca1`,
ModuleId `7340d7e881ed9811077d297f7ea40265d478c51f` (the menu
round-2 build; audits PASS, byte-identical rebuilds).

### Control and contexts

D-pad Right in a vehicle = INPUT_VEH_HEADLIGHT, id 74 (dev_ng
CONTROL_ACTION enum; the previous build's capture audit is what
pinned the id). `HeadlightTick()` runs from Run() after
DlsTick(). The handler is active only while the player is in
the driver seat (same computation as DlsTick's driving gate)
with the menu closed. In that context id 74 is disabled in
groups 0+2 every frame and read through the disabled-aware
`CtrlDown`, so a press can never double-act (vanilla cycle +
ours). While the menu is open the handler is inert, and id 74
joined the menu capture set (48 → 49 ids, see MENU-CHROME.md's
INPUT-SUPPRESSION addendum) so the game cannot toggle
headlights behind an open menu either; the menu reads Right
for row adjust through the same disabled-aware path as always.
On foot the handler is inert and disables nothing — DoorLock's
on-foot right-D-pad use reads frontend id 190, a different id,
so there is no conflict.

### Gestures — the D-pad Left discipline, verbatim

Same exactly-once contract as the reworked D-pad Left scheme:
classification by measured press duration at the same 600 ms
threshold (`kHeadlightHoldMs`, deliberately the same value),
one action per press, no dead presses.

- **Tap (< 600 ms) → power toggle**, fired on release: lights
  off → on (applying the remembered beam), on → off.
- **Hold (≥ 600 ms) → beam toggle** low ↔ high, fired ONCE at
  the threshold crossing while still held; the release after a
  hold does nothing. A crossing that falls between the last
  down-sample and the release classifies as a hold at the
  release — the same press can never classify two ways.
- **Context lost mid-press** (the gate drops: menu opens,
  player leaves the vehicle): the press is classified at the
  drop by its duration-so-far and fires its one action IF its
  target is still his — a menu opening over the car he is
  still seated in classifies and fires. If the bound vehicle
  ceased to exist, or he is no longer seated in it, the press
  dies with its context and nothing acts on a car he has left
  (the same exception class as the D-pad Left scheme's
  vehicle-gone drop).

### State handling

State is read live, never assumed. `GET_VEHICLE_LIGHTS_STATE`
— probed as `lightsState` since Phase 2, first called here —
returns lights-on and beam; it is read when a car binds and at
every fire. The plugin remembers the selected beam per bound
vehicle (session-level, one slot, the DLS instance's binding
discipline): binding to a car reads its live beam as the
starting memory; turning the lights ON applies the remembered
beam; a hold while the lights are OFF flips the remembered
beam for next time and does nothing visible. No feed lines —
the state is directly visible.

### Natives (verified before use — standing rule)

- `SET_VEHICLE_LIGHTS(Vehicle, int32_t mode)`, hash
  `0xe5283b3a324d3fb0` (dev_ng commands_vehicle.sch; SDK
  wrapper natives.h). Mode enum `VEHICLE_LIGHT_SETTING`
  (commands_vehicle.sch): 0 NO_VEHICLE_LIGHT_OVERRIDE, 1
  FORCE_VEHICLE_LIGHTS_OFF, 2 FORCE_VEHICLE_LIGHTS_ON, 3
  SET_VEHICLE_LIGHTS_ON, 4 SET_VEHICLE_LIGHTS_OFF. The handler
  uses the **FORCE pair (1/2)**: a player toggle must hold its
  state, while the SET pair is momentary — the game's own
  light logic resumes over it. Shipped call-site evidence:
  Rockstar's own freemode scripts call the FORCE pair
  (`GB_GANGOPS_VEHICLES.sch`, `fm_content_vip_contract_1_
  ballas.sch`: `SET_VEHICLE_LIGHTS(veh, FORCE_VEHICLE_
  LIGHTS_ON)`), and the shipped Switch mod script Simple-Zombie-NX
  calls `FORCE_VEHICLE_LIGHTS_OFF`; the SET pair appears only
  inside a re-applied-at-night proc. (MG's own source tree has
  no SET_VEHICLE_LIGHTS / SET_VEHICLE_FULLBEAM call sites —
  dev_ng plus the shipped Rockstar scripts carry the
  verification.)
- `SET_VEHICLE_FULLBEAM(Vehicle, bool)`, hash
  `0x7eeabc35fcfa08b7` (dev_ng commands_vehicle.sch; SDK
  wrapper matches).
- `GET_VEHICLE_LIGHTS_STATE(Vehicle, int32_t* on, int32_t*
  beam) -> bool`, hash `0x9a899383ad37fc41` (dev_ng declares
  INT out-params; the SDK wrapper matches; the probe already
  carried this hash).

Both write natives were added to the Phase 2 probe set
(`g_p2n.setLights` / `g_p2n.setFullbeam`). **Fail-safe:** the
handler arms only when all three natives are registered; if
any is missing it never suppresses id 74 and vanilla keeps the
control — no half-owned input.

### Boundaries

This is a player control, not a config: it does not engage the
headlight-independence rule, which binds DLS configs and the
engine's settings-table writes — the never-write-ids-10/11 fix
in `DlsMemApplyMode` (settings 2/12) stands exactly as-is, and
no config gains any path to the headlights through this. The
handler shares no state with the D-pad Left stage/mute scheme
(disjoint id, disjoint state struct), the traffic-stop
machinery, or the fleet test — its gate (driving, menu closed)
excludes the fleet test's menu-open walk outright, and it acts
only on an actual D-pad Right press.

### Hardware check

In a car, menu closed: tap = headlights on, tap again = off;
hold = the beam flips while the finger is still down (≈600 ms),
hold again = back; a hold with the lights off changes nothing
visible but flips the beam the lights come back on with. Open
the menu and tap D-pad Right: the row adjusts, headlights
untouched. On foot: vanilla, untouched. On the Interceptor at
DLS stages 1–3 the control behaves identically (independence
both ways: stages never move the headlights, the control never
moves a stage).

## Headlight latch fix — the sample read the wrong control group (2026-10-19)

StarkillerVv (2026-10-19 21:21): *"Once i light up headlight of
police stanier car, they wont close or go to high beam.. stuck
in place.."* — then: *"Its the same with othe cars."* Full
investigation: `docs/HEADLIGHT-STANIER-INVESTIGATION.md`. The
root was the press sample, not the Stanier, not setting 13,
not the DLS engine (source-exonerated there, §3 of the
investigation):

- **The defect.** The section above says the press was "read
  through the disabled-aware `CtrlDown`" — that routing was
  the bug. `CtrlDown` reads **group 2 (FRONTEND_CONTROL)**
  only; its group-0 fallthrough is deliberately scoped to ids
  189/190 (the G-11 fix). Id 74 is a **group 0
  (PLAYER_CONTROL)** vehicle action with no frontend binding,
  so `CtrlDown(74)` never saw a press: the classifier never
  ran, neither fire was ever reached, and the tick's own
  every-frame disable of (0/2, 74) froze the lamps in
  whatever state they held — on stays on, no off-tap, no
  beam-hold, on every car at every stage. (The ON he saw was
  the game's own: engine-on auto-lights.) Id 74 through
  `CtrlDown` was the only vehicle action in the tree read
  through the frontend helper; the horn is group-0-explicit.
- **The fix.** The sample at HeadlightTick's press site is now
  a dedicated group-0 disabled-aware read in the horn's shape —
  `(IS_CONTROL_PRESSED(0, 74) || IS_DISABLED_CONTROL_PRESSED(0, 74))
  && !CtrlDown(kCtrlLb)`. `CtrlDown` is NOT widened (its
  group-2-first semantics are load-bearing elsewhere); census
  proof: `CtrlDown(kCtrlVehHeadlight)` has 0 call sites after
  the change and every other `CtrlDown` consumer is the
  identical set as before. The (0+2, 74) disables, the 600 ms
  classifier, and the per-vehicle beam memory are unchanged.
- **Fire logging (the rank-2 instrument).** Every tap/hold
  fire now writes ONE stations.txt line (16-entry ring, fires
  only — nothing per frame):
  `hl tap t=<ms> veh=<h> pre=<on>,<beam> ok=<0/1> src=<read|tracked|none> write=<OFF|ON|NONE> post=<on>,<beam>`
  and `hl hold … mem=<b>-><b> … write=<BEAM|NONE> …`, where
  pre/post are the raw `GET_VEHICLE_LIGHTS_STATE` outs (-1 =
  the untouched sentinel itself) and ok= says whether the
  pre-write read was sentinel-valid.
- **Sentinel fallback.** The investigation's one unprovable
  link was whether this port ever writes those outs (rank 2).
  Both fires branched on the read, so a dead read would have
  kept killing every fire silently even with the sample
  fixed. `HeadlightCtl` now carries a tracked on/off state
  for the bound vehicle (seeded from the live read at
  binding, updated by every fire's own write): a fire whose
  read is sentinel-invalid branches on the tracked state
  instead and its line says `src=tracked`; a valid read is
  always authoritative (`src=read`); no state at all logs
  `src=none` with `write=NONE` — visible, never silent. The
  build is correct in both worlds, and his retest log proves
  which world the port is in.
- **Knowingly not fixed here — G-02.** With the sample alive,
  the seated guard-booking confirm press (`StopPadJust(
  kCtrlRight)` at a dropoff; AUDIT-FLAW-REGISTER G-02,
  VERIFIED-DEFECT) now actually classifies as a headlight
  tap: **the headlights flip once per booking confirm.**
  Expected behaviour until Phase 4 — G-02 is a register item
  awaiting StarkillerVv's call, and this build does not touch
  it.

Build: 770,048 B, SHA256
`756b40fe9e54bdd9d6d8f59e85807ff65e2e21c4e6355cdb50ca2414004b8ea2`,
ModuleId `d11c05aeb87e6a2d1717928db16cbe602d2f5755` (on the
custody cuff round `b1a2573b…`). Hardware check: any car,
stage 0 — tap on, tap off, hold flips the beam, tap off;
stations.txt shows one `hl` line per gesture with `post=`
agreeing with his eyes. Repeat at stage 3 on the Stanier.

## Headlight audit — "something is forcing the headlights to stay on" (2026-10-19)

StarkillerVv (2026-10-18 23:32): *"something is forcing the headlights to
stay on..? Find what it is and fix it please."* Full census of the tree,
the fleet data re-derived from the run 6.1 stock captures, and the
handler audited line by line. Two defects found and fixed; one honest
remainder, stated at the end.

### 1. Census — every headlight-affecting write in src/

| Site | Writes | Verdict |
|---|---|---|
| `HeadlightFireTap` / `HeadlightFireHold` (HeadlightTick) | `SET_VEHICLE_LIGHTS` FORCE pair, `SET_VEHICLE_FULLBEAM` — the ONLY `SET_VEHICLE_LIGHTS`/`SET_VEHICLE_FULLBEAM` call sites in the tree (grep + hash census: probes at `g_p2n.setLights`/`setFullbeam` are the only other mentions) | The player's own control; primitives verified correct (below), but its state READ had an unverifiable link — hardened (§3) |
| `DlsMemApplyMode` (DLS memory engine) | FlashSeq u32 per lamp record, all config sources (embedded / SD / extra) | **Defect**: white lamps outside settings 2/12 were overwritten every stage — fixed by the color rule (§2) |
| `DlsRunInstance` indicator specials | `SET_VEHICLE_INDICATOR_LIGHTS` on the bound car | Indicators only; head/tail specials inert since the independence fix. The flagged seam — untouched, per his rule (headlights named, indicators not) |
| Pullover hazards (stop code) | `SET_VEHICLE_INDICATOR_LIGHTS` on the **target** car only | Not the officer's car, not headlights. Clean |
| Garage preview / vehicle scene | No lights native at all; preview engine OFF (`SET_VEHICLE_ENGINE_ON(pv, false, …)`) | The claim cannot set or inherit a forced light state. Clean |
| Fleet test | No lights native; two `SET_VEHICLE_ENGINE_ON(…, true, …)` (test car, final car) | Engine-on is vanilla auto-light behaviour thereafter, player-controllable. Its stage applications ride `DlsMemApplyMode` — covered by §2 |
| Route A `DRAW_LIGHT_WITH_RANGE` path | Deleted 2026-10-18 | Absent from the tree (one comment mention remains) |

HeadlightTick primitives, re-verified against dev_ng + the SDK this
pass: `VEHICLE_LIGHT_SETTING` enum (commands_vehicle.sch:108-114) is
0 = NO_OVERRIDE, **1 = FORCE_VEHICLE_LIGHTS_OFF, 2 =
FORCE_VEHICLE_LIGHTS_ON** (the code's constants are right; the SET pair
3/4 stays rejected as momentary); `SET_VEHICLE_LIGHTS` hash
0xe5283b3a324d3fb0 and `SET_VEHICLE_FULLBEAM` 0x7eeabc35fcfa08b7 match
in dev_ng, natives.h and the probe set; `GET_VEHICLE_LIGHTS_STATE`
(dev_ng commands_vehicle.sch:3398) is `FUNC BOOL (VEHICLE_INDEX,
INT &bLightsOn, INT &bFullBeam)` = 0x9a899383ad37fc41 — the wrapper's
`(Vehicle, int32_t*, int32_t*)` marshalling and parameter order are
correct. MG ships no call site for any of the three (grep: none), so
dev_ng + the SDK are the authorities, and they agree.

### 2. The white-lamp write matrix (the defect)

White test: a lamp is white iff its stock color — the carcols word in
`kDlsFleet` / `SigColor`, the same table the verify gate checks
byte-exact before any write — is **0xFFFFFF**. (The fleet palette has
16 colors; 0xFFFFFF is the only white. Near candidates are
unambiguous: 0xFF0A0A/0xFF1405 are red-dominant, 0x47A0FF blue,
0xFF7B00/0xE07800 amber.) Stock FlashSeq words below are from the
run 6.1 captures (all nine blocks re-validated: header + 20 colors).

| Setting (models) | White lamps | Stock FlashSeq | Stage 1 (pre-fix) | Stage 2 (pre-fix) |
|---|---|---|---|---|
| 2 (police3) | 10, 11 | 55555555 / AAAAAAAA — live pair | skipped (hardcoded) | skipped (hardcoded) |
| 12 (fbi, fbi2) | 10, 11 | 55555555 / AAAAAAAA — live pair | skipped (hardcoded) | skipped (hardcoded) |
| 5 (policet, policeold1) | **4** | **FFFFFFFF — live, steadily on** | **written 0** | **written WigA** |
| 5 | 9–20 | 00000000 — padding | written 0 (no-op) | written WigA |
| 6 (policeb) | 15–20 | 00000000 — padding | written 0 (no-op) | written WigA |
| 8 (policeold2) | 9–20 | 00000000 — padding | written 0 (no-op) | written WigA |
| 1, 4, 7, 13 | none | — | — | — |

(Stage 3 is apply-default everywhere shipped: the block stands
restored and the engine writes nothing. SD/extra configs feed the same
apply loop, so a parsed config naming a white lamp — or not naming
one, since unnamed lamps are written 0 — hit the same exposure on
settings 5/6/8; the 2/12 pair was protected only because the skip sat
in the same loop.)

**Mechanism.** The 2026-10-18 low-beam fix hardcoded (setting 2|12,
ids 10|11). The fleet's other white lamps kept being overwritten at
every stage application on the generated choreography: unnamed →
0 (stage 1), "white/amber ride the red phase" → the WigA word
(stage 2). Setting 5's lamp 4 is the conviction-grade case: a live
white lamp the stock show holds steadily ON, turned off at stage 1
and flashed at stage 2 by our own writes — the engine driving a
white lamp against the headlight independence rule, on the
policet/policeold1 the fleet test and the garage roster both use.
The padding tails are written too; whether a given model has
physical lamps behind those records is the parked lamp-mapping
question, and the rule below makes it moot.

**Fix — the color rule.** `DlsMemApplyMode` now skips a lamp iff
`DlsMemIsWhiteLamp(id, light)`: the lamp's stock color from
`SigColor(SettingIndexOfId(id), light, 0)` is 0xFFFFFF. The
hardcoded pair is deleted; it is exactly the subset of the rule
where the color is white at ids 10/11 in settings 2/12, so the
hardware-proven protection is preserved by construction, and
settings 1/4/7/13 are untouched (no white lamps — the build's
signature audit re-verifies the tables). Fail-safe shape: a write
to an id is only ever contemplated after `DmCheckBlock` has
verified that id's colors byte-exact against this same table, so
at the skip test the colors are always known; the helper's
unidentifiable arm (s < 0) skips the write — a skipped write can
darken a stage look, never touch a lamp wrongly. White lamps keep
their stock words at every stage: on setting 5, lamp 4 now burns
steady with the siren exactly as stock intends; the cost is the
white wig-wag component of stage 2 on 5/6/8 — the independence
rule's price, the same one 2/12 already paid. Restore interplay is
unchanged (whole-block write-back; never-written words restore as
themselves). Fleet-test verdicts are counters — unaffected.

### 3. HeadlightTick — the read link hardened

The handler's logic audited clean (classification, drop-fire,
per-vehicle beam memory, probe arming — and the vehicle scene
claim sets no light state for it to inherit, §1). One link could
not be verified from any source: **what the native's BOOL return
means**. dev_ng declares `FUNC BOOL` with the state in the two
INT& outs and documents neither a success meaning nor a state
echo. The old `HeadlightReadState` treated a false return as call
failure — under a state-echo return convention, one direction of
the toggle is silently dead on hardware, and the handler (which
suppresses vanilla id 74 on every driving frame) owns the control
either way. The read now ignores the return entirely: the outs are
initialized to −1 sentinels and trusted only if the native wrote
them. Correct under both conventions; no other behaviour changed.

### 4. The honest remainder

For the Stanier (setting 13) and the Interceptor (setting 2), this
build's data **exonerates the table path completely**: setting 13
has no white lamps at all, setting 2's only whites are the
protected pair, and the header head/tail words (+0x38/+0x3C) are
never written by anything. If, on the retest below, headlights
still move on their own in those two cars, no write in this tree
produces it, and the discriminating evidence is: (a) does it
happen at DLS stage 0 with the siren off (isolates the sequencer
entirely), (b) does it happen in a civilian car (HeadlightTick
binds there too; DLS does not), (c) the self-test's dlsmem line
for the session (was a stage ever applied to the car's id).

### Retest matrix (Stanier + Interceptor)

At each DLS stage 0 / 1 / 2 / 3: tap D-pad Right — headlights
toggle off/on and **stay exactly as left**; hold — beam flips once
at ~600 ms. On policet / policeold1 / policeb / policeold2,
stages 1–2 must no longer move any white lamp (setting 5's lamp 4
burns steady with the siren, as stock). Send the self-test's
dlsmem line with any failure.
