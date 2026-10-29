# Prep — LSPDNX for the Livelights changes (prepared 2026-10-24)

Scope: steadylight (Stanier Stage 1 spec, docs/STAGE1-STANIER-SPEC.md),
per-stage Siren Auto/Off, the 4-stage model 0–3 (Stage 0 = copy of Stage 1,
his edited configs in ~/workspace/dls-stage0/), and the siren-state rule
("if siren audio set to off in a stage, has siren on should also be off").

## 0. The landmine this prep exists for

The current parser caps the stage cycle at **3** names
(`char cycleNames[3][48]`, main.cpp:6966; `DlsCfg.stages[3]`, main.cpp:6415).
Modes are slotted by their position in the config's own Stages control
group (main.cpp:6991). His edited configs list **four** (Stage 0, 1, 2, 3):
fed to the current build, Stage 3 falls off the list and demotes to a
dormant mode while Stages 0–2 shift into slots 0–2 — the pullover stage
silently disappears and every stage shows the wrong content.
**Do not run the dls-stage0 configs on the current build.**

## 1. Stage model: 3 slots → 4, OFF becomes its own state

- `DlsCfg.stages[3]` → `stages[4]`; `cycleNames[3][48]` → `[4][48]` (and the
  DlsStageCycleNames caller cap with it).
- Name fallback (no declared cycle) gains `"Stage 0"` → slot 0; 1/2/3 keep
  slots 1/2/3.
- Runtime stage state today is `0 = OFF, 1..3 → cfg.stages[stage-1]`
  (consumers at main.cpp:8539, 8728, 10293, plus self-test checks at
  12803+). New model: OFF is a separate state; numbered stages map 1:1,
  `cfg.stages[stage]`. Every `stages[stage - 1]` consumer shifts.
- Cycle (proposal, the one open choice): the tap walks
  **OFF → the config's declared cycle in order → OFF**. Corpus configs
  (declaring 1-2-3) feel exactly as today; his configs walk
  OFF → 0 → 1 → 2 → 3 → OFF. There is always a true OFF.
- Pullover doctrine unchanged: only stage 3 initiates a stop.
- **Stage 3 is RESERVED (final model, declared 2026-10-24 10:51):**
  "Stage 3 is stock, no need config — stage 0-1-2 are defined by
  config." Stage 3 names the vehicle's STOCK siren setting: it stays
  in the cycle/group (reachable), but no config mode content defines
  it — **the parser IGNORES any Stage 3 mode a file carries**, and
  applying Stage 3 = full snapshot restore (sequences, BPM, head/tail
  back to stock). This formalizes what the fleet path already did
  (embedded Stage 3 = applyDefaultSiren + zero items) and extends the
  rule to SD configs. His edited configs match: Stage 3 mode blocks
  removed from all six dls-stage0 files, group entries kept
  (verified 2026-10-24). Livelights v11 implements the same model
  editor-side (Stock slot; exports emit modes for 0–2 only).

## 2. The Siren field — format decision (made once, here)

**HOLD (StarkillerVv, 2026-10-24 09:42, clarified 09:44): wait on
the siren mute function.** The attribute may parse into DlsMode as
data, but the runtime function below is NOT implemented or shipped
— it was **held pending the Livelights v9 silent-burn verdict; the
verdict landing releases the build** (the verdict is the trigger,
not a separate go-ahead). **RELEASED by his direct order
2026-10-25** (BUILD STATUS 8), **and the semantics below were
CORRECTED the same day on his hardware verdict** (BUILD STATUS 9):
the first build's reading of "siren state off" as a disengage was
wrong — see the corrected Off semantics.

Attribute on `<Mode>`, same idiom as `apply_default_siren_settings`:

```xml
<Mode name="Stage 1" siren="off">
```

Absent or `siren="auto"` = **Auto**. `DlsMode` gains `int8_t siren`
(0 = Auto, 1 = Off). This definition is the contract the Livelights editor
will export against later.

Semantics:
- **Auto** — today's behaviour exactly: the stage leaves the vehicle's
  muted-siren state as it stands. Auto stages (expressly Stage 2 and
  Stage 3) are governed SOLELY by the manual muted-siren toggle; the
  stage never forces mute or unmute there and never writes ACT_AS_IF.
- **Off** — the stage mutes the siren audio and sets has_siren_on
  off, WITHOUT touching the siren system:
  (a) the stage **never calls `SET_VEHICLE_SIREN`** — engagement is
  not the stage's business, and the siren system stays ON so the
  stage lighting burns (the first build's disengage killed the
  Stage 0/1 lights on hardware — his verdict, 2026-10-25);
  (b) while the stage runs, the audio is latched muted via
  `SET_VEHICLE_HAS_MUTED_SIRENS(veh, true)`, with the manual
  toggle's own latent preserved untouched underneath;
  (c) has_siren_on is set off via
  `SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON(veh, false)` (hash
  0xa0525d286052cdd0), so game AI treats the car as siren-off —
  the symptom he tests is AI traffic yielding to a silent car:
  under an Off stage, traffic must NOT yield even though the
  system is engaged;
  (d) the mod's own siren-on consumers for the player's DLS
  vehicle read the same EFFECTIVE state
  (`IS_VEHICLE_SIREN_ON && !offLatch`); consumers reading other
  vehicles stay native;
  (e) leaving Off → Auto restores muted to the manual toggle's
  latent and ACT_AS_IF to match engagement (true iff
  `IS_VEHICLE_SIREN_ON` at exit).
  If the ACT_AS_IF native is unavailable the Off stage fails dark
  (inert, logged once) — there is no disengage fallback.
- The manual mute hold is unchanged: it wins over Auto stages; Off stages
  are forced regardless of the mute flag.

## 3. Silent burn — the one verdict-dependent piece

**SUPERSEDED (2026-10-25, BUILD STATUS 9):** under the corrected
§2 semantics a siren="off" stage never disengages the siren
system, so the buffer-alive-while-disengaged question below is
moot for the mod's silent stages; the buffer pin uses its normal
BeatNumber gate on every stage. The original text stands as the
record of the question as posed.

Whether the siren buffer drives the lamps while the siren system is
disengaged is OPEN until the Livelights v9 Silent burn hardware verdict
lands. Everything else in this prep is verdict-independent. The silent-
stage drive must sit behind one isolated function so the verdict slots
in: buffer alive while off → the §2 semantics as written; buffer dead
while off → the fallback is per-tick re-assert of the stage's sequences
for as long as a silent stage runs (write-order work, ours). Do not
report the silent Stage 1 as done before the v9 verdict.

## 4. Per-stage BPM — the load-bearing half of steadylight

Steady sequences at a config's stock BPM still flash on hardware
(Livelights v7: steadylights on, 20/20, 356 applies, still flashing) —
sequences alone are garnish; the clock carries it. The current apply
path writes only per-light records (block + 0x48 + …, main.cpp:8475);
it never touches the setting header.

- `DlsMode` gains `int32_t bpm` (0 = none). Attribute: `bpm="3520"`.
- On stage entry: if the mode carries a bpm, write it to the siren
  setting header +0x2C (Steadybar-verified offset). If it carries none,
  restore the setting's stock BPM — snapshotted at first touch of that
  setting. Leaving to OFF restores too.
- This is per-stage by application even though the header is per-setting:
  each stage entry writes or restores, so stages never inherit the
  previous stage's clock.

## 5. Per-stage head/tail (Stanier Stage 1 needs tails off)

**Amended 2026-10-24 10:21 (his declaration): "Make sure headlight
and taillight are also per stages."** The head/tail tri-state is
per-stage, not per-setting: each stage 0–3 carries its own heads and
tails pair (Auto/Off/On/Pattern per channel, docs/HEADTAIL-TRISTATE.md
vocabulary), and applying a stage applies its pair. Stage 0 starts as
Stage 1's copy under the clone rule. This supersedes the earlier
"`heads=` reserved, do not build" line.

Interim state: build ae2f2bb7 shipped a `tails="off"` attribute on
`<Mode>` (absent = Auto; entry zeroes the tail sequencer words,
header +0x38/+0x3C; exit restores the snapshot). Treat that attribute
as INTERIM: the editor side (Livelights v10) is checking whether the
DLS format round-trips per-stage head/tail through the in-mode
sequence items real configs already use (leftHeadLight /
rightHeadLight / leftTailLight / rightTailLight items inside stage
modes — cf. Oliver Raw's police3 Stage 3). When that verdict lands,
the representation is settled once, for both channels; do not extend
the attribute mechanism to heads until then.

## 6. First consumer: the Stanier Stage 1 look

Embedded police (Stanier, setting 13) Stage 1 mode becomes:
all-ones sequences ×20 lamps, `siren="off"`, `bpm="3520"`,
`tails="off"`. That is the declared spec (docs/STAGE1-STANIER-SPEC.md)
expressed in the format defined above.

**F-speed caveat stands:** the recipe's F-speed 2.000 (record +0x18
float) has no field in this package. If the shipped look dips without
it, per-stage record floats are the follow-up — not smuggled in here.

## 7. His edited configs (~/workspace/dls-stage0/)

**Status (2026-10-24 09:41): these configs are NOT READY yet**
(his word) — drafts only; do not ship or install them, and the §9
retest's config step is not satisfiable with them until he says
they're ready. The code work depends on the format, not their final
content.

**Correction (2026-10-24 09:36): the police3 edits are CANCELLED.**
The edited set is FIVE configs — police.xml and
lspdnx-dls-extra-1..4.xml — each carrying a real
`<Mode name="Stage 0">` cloned from its Stage 1 and a 4-entry Stages
group (Stage 0 first). After §1 they load as authored.
Both police3 configs (the Livelights-export police3 and Oliver Raw's
lspdnx-dls-police3) were withdrawn — their Stage 0 additions do not
stand, and his uploaded originals were never modified. Police3
configs therefore declare only stages 1-2-3 and cycle
OFF → 1 → 2 → 3 → OFF; the parser handles mixed sets per-file, as
each file's own Stages group defines its cycle.

## 8. Self-test / audit additions

- Parser checks: a 4-name declared cycle maps Stage 0/1/2/3 → slots
  0/1/2/3; `siren=` / `bpm=` / `tails=` attributes parse into DlsMode;
  fallback names still map Stage 1/2/3 for corpus configs; embedded
  Stanier Stage 1 carries the three attributes + all-ones sequences.
- Fingerprint + signature audits untouched (fleet tables unchanged).
- FEATURES.md: note the stage-model change and the new attributes as
  the editor export contract.

## 9. Hardware retest (one sheet, after the build)

1. SD configs from ~/workspace/dls-stage0/ installed.
2. Cycle OFF → 0 → 1 → 2 → 3 → OFF: Stage 0 lit, identical to Stage 1.
3. Stanier Stage 1: steady lamps (no flash, no dip), tails dark, silent.
4. **His symptom:** drive past traffic in that stage — traffic must NOT
   yield (has_siren_on reads off).
5. Stage 3 still initiates a pullover; mute hold still works on an
   Auto stage; leaving Stage 1 restores stock BPM + tails (Stage 2/3
   look stock).
6. stations.txt + selftest.txt pulled the same boot.

## Open choices (flagged, not silently decided)

- §1 cycle bookends: OFF at both ends (proposal above).
- §2/§4/§5 attribute names (`siren=`, `bpm=`, `tails=`) — defined here;
  they become the editor's export contract, so renaming later costs an
  editor change too.
- §3 silent-burn mechanism: held pending the Livelights v9
  silent-burn verdict; the verdict landing releases the build.
- BUILD STATUS (2026-10-24): §§1/4/5/6 landed in build ae2f2bb7
  (839,680 B, ModuleId 15a97d7d); §2 siren= parses as data only
  (the hold above); §8 self-tests added (11 new counted checks,
  incl. the 4-stage FORMAT fixture — the dls-stage0 files remain
  drafts, pending his "configs ready" word for retest use).
- BUILD STATUS 2 (2026-10-24): §1's final model landed in build
  7df4f2e1 (839,680 B, ModuleId 43fd9546) — Stage 3 RESERVED =
  stock: parser ignores Stage 3 mode content (counted dormant),
  slot canonicalized to the stock mode (identical to the embedded
  builder's), DlsMemSync routes stage 3 to the snapshot-restore
  path by number; 6 new counted checks (87 → 93) pin the ignore
  rule, group-entry-only registration, and embedded equivalence.
- BUILD STATUS 3 (2026-10-24): Stage 3 is the DEFAULT stage on a
  car (his word, anchored at game launch) — landed in build
  2a4616fc (839,680 B, ModuleId 94bf5a49): kDlsStageDefault = 3
  at the instance init/attach/shutdown/vehicle-gone sites, the
  backend's apStage default/resets, the selector audition's
  start + per-car resets, and DlsCycleConfig's config-change
  landing (the launch rule extended in-session — flagged for
  his veto). Cycle shape unchanged (OFF stays in the walk).
  2 new counted checks (93 → 95): a fresh instance/backend pair
  sits at Stage 3 before any input; DlsAttach lands there.
  This build also supersedes the v1.4.1 migration package's NRO.
- BUILD STATUS 4 (2026-10-24): the cycle loses Off entirely
  (his ruling, picked from presented options: "No Off in the
  cycle at all — stages 0–3 only") — landed in build 61cafede
  (843,776 B, ModuleId 1f802670): DlsStageStep walks the
  declared cycle only, wrapping; a current stage outside the
  cycle (incl. the kDlsStageOff sentinel, now internal-only:
  no-stage / no-config / no-desire) enters at the first
  declared stage forward, the last going back. The cycle
  notification is now "DLS: N" (his rename — no "Stage", no
  Off post). Default stage unchanged (3 at launch/attach;
  config-change landing on 3 stands, veto flag as in STATUS
  3). 3 new counted checks (95 → 98): the reverse walk, the
  from-outside entries, and the embedded 3 → 1 → 2 → 3 walk;
  the two OFF-bookended walk pins re-pinned to cycle-only
  walks. This build also supersedes the v1.4.1 migration
  package's NRO.
- BUILD STATUS 5 (2026-10-24): the cycle is ALWAYS 0-1-2-3
  (his ruling: "I want all 4 staged 0-1-2-3. 0 to 2 will be
  defined by config") — landed in build 9843bd9d (839,680 B,
  ModuleId f654ebdb): DlsStageStep walks the fixed {0,1,2,3}
  modulo 4; the declared Stages group no longer governs
  membership or walk order (still parsed — it gates which
  modes land). The §1 canonicalization generalizes: any slot
  0-2 a config does not define is canonicalized to the stock
  mode (DlsSetStockMode, one helper for both producers), so
  an undefined stage applies as the full snapshot restore,
  identical in kind to Stage 3; validity is captured before
  canonicalization, so stock slots never confer validity.
  5 new counted checks (98 → 103): an undefined parsed slot
  is canonical-stock field-for-field; a Stage-1-only config
  walks 0→1→2→3 with 0/2/3 all stock; the embedded stage 0
  slot is canonical-stock. The declared-order {2,1} walk pin
  and the no-group fallback {1,3} cycle pin re-pinned to the
  fixed walk/cycle.
- BUILD STATUS 6 (2026-10-24): the DEFAULT (embedded)
  config's authored stages renamed to 0-2 (his follow-on:
  "rename default config stages to 0-2 instead 1-3") —
  landed in build 1fd9d0d7 (839,680 B, ModuleId 5a1d5837):
  BuildEmbeddedDls's looks shift down one slot in both
  branches (old Stage 1 → Stage 0 — the Stanier consumer;
  old Stage 2 → Stage 1), and Stage 2 is AUTHORED stock (the
  canonical stock mode written explicitly — the builder does
  not pass through parser canonicalization, so an undefined
  slot would not behave as stock). Slot 3 stays reserved
  stock. Embedded pins moved with the slots (counted total
  unchanged, 103); config files' own numbering untouched.
  This build also supersedes the v1.4.1 migration package's
  NRO.
- BUILD STATUS 7 (2026-10-25): the mod LEARNS the Livelights
  v22 contract (his word, on declaring his final configs:
  "Once i have a good config ill make lspdnx learn it" — the
  finals are docs/final-configs/lspdnx-dls-police.xml and
  lspdnx-dls-sheriff.xml, identical content, model line
  aside). CANDIDATE, UNSHIPPED: build d7d731ad (872,448 B,
  ModuleId cc7bbf49) — FEATURES.md's pin stays at 1fd9d0d7
  until his hardware verdict, and the v1.4.1 migration
  package is untouched (this candidate is NOT in it).
  Parser + compose mirror the editor exactly (its parse
  helpers ported verbatim): per-Item phase= (hundredths,
  [0, 6.28], legacy lattice spellings normalize; malformed /
  finer precision reads absent) composes to record +0x14 as
  float(hundredths) * 0.01f; per-Mode steady= / steadyon=
  (absent master = set non-empty, the editor's rule) /
  steadyf= (default 2.0) compose to record +0x18 on set
  members only — sequences are NEVER forced (the file's
  baked patterns are the pattern source); brightness=
  (hundredths 25..200) scales the snapshot's stock colour
  word at compose ((v*h + 50) / 100 per channel, clamped,
  alpha kept — the editor's proven scaling); boost="3520"
  writes header BPM 3520 over bpm= over stock. Every
  composed word follows the header discipline: authored
  value or the snapshot's stock word, written on every
  apply, so stage switches leave no residue and the full
  snapshot restore still owns every exit; white lamps stay
  never-written (all four record words now). A mode
  carrying only the new attributes counts present (the
  editor's rule). siren= is UNCHANGED — parse-and-carry
  data only; the mute/disengage runtime stays HELD pending
  the silent-burn verdict (§2/§3). stations.txt gains a
  "DLS stage:" line counting the applied stage's items /
  phases / steady members / master / brightness / boost /
  bpm / siren, and selftest.txt a "PHASE2 dls final" line.
  12 new counted checks (103 → 115): both finals embedded
  verbatim and parsed field-for-field (sets, masters,
  steadyf, all 7 phases, siren flags, item counts), Stage
  0/1 composed against a stock image word-for-word
  (incl. light 6: all-ones pattern but NOT a steady
  member — stock +0x18), stage-switch residue equality,
  brightness/boost parse + compose (boost over bpm; the
  0xFF804020 @150 = 0xFFC06030 model value), rate
  precedence, legacy defaults, and the malformed set
  (phase 7.5 / 1.234 / 6.29, steadyf "abc", brightness
  500, boost "3000", stray steady ids — all read absent).
  Audits 5/5 + signature PASS + post-checks PASS;
  byte-identical across two builds.
- BUILD STATUS 8 (2026-10-25): the v23 contract + the
  siren runtime, in candidate f2b5dafd (892,928 B,
  ModuleId 7a54d9b9) built on d7d731ad. FEATURES pin
  STAYS at 1fd9d0d7; the migration package is
  untouched; the candidate is unshipped pending his
  hardware verdict.
  * pin=/pintimes= parse into DlsMode (pin, pinClock
    default Clock, pinNamed; exact spellings only,
    malformed reads absent; a pin-only mode counts
    present), mirroring the Livelights v23 contract.
  * The buffer pin RUNS: the editor's EdPin runtime
    ported as a per-frame driver for the player's
    current vehicle instance — engages while the
    applied stage is 0-2, its steady master is On and
    its pin slot is On; validates the buffer exactly
    like the editor (own-address low32, size 0x190,
    type 0x08000001, host vtable) before any write;
    writes ONLY A1/T1/A2/T2 (+0x54/+0xA4/+0xBC/+0x10C)
    with the stage's pintimes mode; stands down on
    stage/vehicle change, Stage 3, pin-off stages and
    backend failure (fail dark). Never touches the A3
    pair, +0x17C/+0x180, or +0x184/+0x188. Engagement,
    release and the editor-shaped diagnoses log to
    stations.txt (the new "DLS runtime:" ring).
  * Head/tail items APPLY (his 2026-10-25 order; the
    2026-10-18 independence rule is amended in the
    data-model comment): an explicit item composes
    its header word (Off = 0, On = all-ones, Pattern =
    bit-reversed authored word, the editor's
    convention) at +0x30/+0x34/+0x38/+0x3C; absent
    channel = the snapshot word; an explicit tail
    item wins over tails=, which applies only when
    NO tail items are present; every apply writes
    all four words deterministically. His finals are
    the discriminating fixture (Stages 0/1 all-zero
    items -> all four words 0; Stage 2 none -> the
    snapshot words).
  * siren="off" IS A RUNTIME BEHAVIOUR in this
    candidate (his direct order 2026-10-25, releasing
    the §2/§3 hold): an Off stage never engages the
    siren; entering it from engaged actively
    disengages (SET_VEHICLE_SIREN false) and latches
    the vehicle muted while the toggle's own latent
    is preserved; re-engagement under the latch is
    suppressed the frame it appears; leaving restores
    the prior Auto behaviour exactly. AUTO stages —
    expressly Stage 2 (no siren= in his finals) and
    Stage 3 (stock) — are governed SOLELY by the
    manual muted-siren toggle: no stage-side force,
    the Stage 3 stock restore never touches mute
    state, a mute toggle flipped on an Auto stage
    follows immediately through the existing
    machinery, and the Off latch releases INTO that
    rule. The transition table is a pure function
    (DlsSirenStep) with one isolated runtime shell
    (DlsSirenTick). stations.txt logs transitions +
    a capped 1 Hz state line (stage, sirenOn,
    audioOn, muted, toggle, owner=stage-off|toggle).
    The acceptance symptom is his: while an Off stage
    runs, IS_VEHICLE_SIREN_ON must read false (the
    state lines show it) so AI traffic does not
    yield for the silent car.
  * Pin x siren coordination: on a siren="off" stage
    the pin does NOT gate on BeatNumber — it
    validates and drives, and its capped 1 Hz
    "pin offwatch" lines (beat / clock / a1 / tmax,
    as found) answer the open engine question: is
    the buffer alive while the siren is disengaged?
    On Auto stages the editor's normal validated-
    but-off diagnosis stands and no writes flow.
  * 19 new counted checks (115 -> 134): pin parse
    (synthetic + malformed + finals pin-off), the
    finals' head/tail compose, a Pattern item,
    tails= vs item precedence, stage-switch residue
    including header words, the siren transition
    table (Auto inert, Auto->Off disengage+latch,
    Off re-engagement suppressed, Off->Auto with the
    toggle ON stays muted / OFF resumes), and the
    state-line shapes pinned exactly.
  Audits 5/5 + signature PASS + post-checks PASS;
  byte-identical across two builds.
- BUILD STATUS 9 (2026-10-25): the siren="off" fix, in
  candidate c42f58a8 (888,832 B, ModuleId 37d8ff1a)
  built on f2b5dafd. FEATURES pin STAYS at 1fd9d0d7;
  the migration package is untouched; the candidate
  is unshipped pending his hardware verdict. The
  pin/pintimes and head/tail parts of f2b5dafd are
  unchanged except the pin coordination note below.
  * HARDWARE FAILURE RECORDED: f2b5dafd's siren
    runtime implemented an Off stage as an active
    disengage (SET_VEHICLE_SIREN false). His verdict
    (2026-10-25): "Siren off doesnt turn the siren
    of, only mutes the siren and sets
    has_siren_on=off..... Because now no lights on
    on stage 0 and 1." The disengage killed the
    siren system and with it the Stage 0/1 lighting.
    That semantics is dead; §2 above is corrected.
  * The fix: an Off stage NEVER touches
    SET_VEHICLE_SIREN (a source fixture asserts no
    call site exists in the DLS siren path). It
    latches SET_VEHICLE_HAS_MUTED_SIRENS(veh, true)
    (manual toggle latent preserved underneath, as
    before) and SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON
    (veh, false) — hash 0xa0525d286052cdd0, probed
    in the g_p2n block; unavailable -> the stage
    fails dark (inert, logged once), never a
    disengage fallback. Exit Off -> Auto restores
    muted to the toggle's latent and ACT_AS_IF to
    the live engagement; Auto stages write no
    ACT_AS_IF besides that exit restore and keep
    following the muted toggle alone.
  * Effective state: the mod's own siren-on
    consumers for the player's DLS vehicle read
    IS_VEHICLE_SIREN_ON && !offLatch (audio reads
    likewise). Rerouted: the D-pad Left rising-edge
    latent sampler in DlsTick (a latched press can
    no longer adopt the stage's mute as the toggle
    latent), StopBegin's prevSiren prime, StopEnd's
    leftSiren, the pullover idle sirenNow, and the
    stop supervision siren-off sample. Left native:
    DlsSirenTick's own reads (they compute the
    effective state), DlsDleftFireHold's engagement
    read (the manual toggle's own feed wording), and
    every read of OTHER vehicles (StopCandidate,
    ChkVehicleOk).
  * Pin coordination simplified back: the siren
    stays engaged on Off stages, so the pin uses
    its normal BeatNumber gate everywhere — the
    no-gate exception, the offwatch lines and their
    state are removed. Everything else about the
    pin is exactly as f2b5dafd built it.
  * stations.txt: transition lines and the capped
    1 Hz state line gain actAsIf + the EFFECTIVE
    hasSirenOn — "siren state: stage=N sirenOn=
    <native> audioOn=<native> muted=<m> actAsIf=<a>
    hasSirenOn=<effective> toggle=<t> owner=
    stage-off|toggle". On an Off stage the expected
    line is sirenOn=1 audioOn=0 muted=1 actAsIf=0
    hasSirenOn=0.
  * 4 new counted checks (134 -> 138): the siren
    transition table overwritten to the corrected
    plan (Off entry/steady: mute true + ACT_AS_IF
    false only; exits: mute = toggle latent,
    ACT_AS_IF = engagement; Auto rows write
    nothing), the effective-latch truth table, and
    both state-line shapes pinned exactly in their
    new form.
  Audits 5/5 + signature PASS + post-checks PASS;
  byte-identical across two builds.
