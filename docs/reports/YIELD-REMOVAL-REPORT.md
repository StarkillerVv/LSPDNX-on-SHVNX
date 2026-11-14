# YIELD= REMOVAL — REPORT

StarkillerVv's direct order ("REMOVE yield= from everywhere"),
2026-11-13. The LSPDNX side of the yield retirement (the
SirenEditor side retired it in its own build). Modelled on the
pullover= removal (candidate `390f3aea` + defaults strip
`5462a003`) — with one deliberate difference in shape, stated
under the census: pullover= is parsed-then-dropped (its field
survives as inert data); yield= is removed whole — field,
parse, leg resolution, and the effective-state mask — because
the order names the attribute everywhere and the mask was its
last behavioural consumer.

**Candidate:** `fee4328d055d23512c033a1fb4ee6b3188a3295544156037f1433089da82c123`
(1,114,112 B, ModuleId `5d3257b0bf4bda8c6b3ab1de8e29b15e9f837abc`)
**Base:** stack tip `e14a5b1e…` (backup mechanics #12), reproduced
byte-for-byte from the untouched tree before any edit.
**⚠ SIZE COLLISION:** 1,114,112 B is now a **TEN-way** collision
(52fe9d59, 57fd04ce, 5ce3e2d9, 6be8ac43, 86e42630, b67dc0ba,
e9838608, 55b3ad46, e14a5b1e, fee4328d). Verify by SHA-256
before copying to SD — the size tells you nothing.

---

## 1. CONSUMER CENSUS (taken before the change)

Every `yield` consumer in the tree, classified:

**The attribute leg (REMOVED):**
- **Field:** `DlsMode::yieldLeg` (src/dls.h) — the parsed
  `yield=` value, -1/0/1.
- **Parser:** store at src/dls.cpp (~:1078,
  `mode.yieldLeg = DlsParseLegAttr(mb, me, "yield")`); the
  declared-format presence rule carried a `mode.yieldLeg >= 0`
  term (~:1195); the stock-stage canonicalization saved and
  restored the field around `DlsSetStockMode` (~:1232/1237).
  (Census notes, not the attribute: `<Yield>` at dls.cpp:554 is
  a legacy-format ELEMENT name parsed-past and counted; the
  remaining hits in dls.cpp are the English word.)
- **Demand:** `DlsSirenDemand` (src/dls.cpp ~:1394) —
  `yieldPin = mode->yieldLeg >= 0 ? mode->yieldLeg :
  mode->siren ? 0 : -1;` — the explicit leg won over the
  siren= bundle.

**The §3.4 effective-state consumption (REMOVED):**
- `DlsSirenEffectiveOn(Vehicle, bool)` (decl src/dls.h ~:300;
  def src/dls_mem.cpp ~:2033) — masked a native siren read by
  the runtime's yield-off pin for the pinned vehicle, built on
  `DlsSirenApplyLatch` (src/dls_mem.cpp ~:2030).
- `DlsSirenGateState` (src/dls_mem.cpp ~:2064) — already plain
  since the pullover build (`nativeOn && nativeAudioOn` in
  both modes); only its comment still pointed at EffectiveOn.

**Readers of the effective state — exactly ONE remained:**
- ped_menus.cpp (~:1498-1501): the traffic stop's siren-off
  ending sample, `DlsEnabled() ? DlsSirenEffectiveOn(...) :
  sirenNative`. No other caller of EffectiveOn existed
  (grep-verified across src/).

**Kept bit-for-bit (NOT consumers of the attribute):**
- The LEGACY bundle yield leg in `DlsSirenStep`
  (src/dls_mem.cpp): the ACT_AS_IF writes + owed restore, the
  declared-format internal-pin rows, the full pure-function
  contract — suite-pinned, untouched.
- `DlsSirenRt::yieldPinned` / `yieldOff`, the tick's
  derivations, the vehicle-change pin drop, the DLS-off
  teardown step call, the resets.
- `DlsSirenApplyLatch` — survives as the runtime state line's
  hasSirenOn arithmetic (its only remaining caller is
  DlsSirenTick's state-line computation).
- `DlsStageLog::yield` (src/dls.h) — filled from
  DlsSirenDemand at dls_mem.cpp:1678 as bundle-resolved data.
  Census finding: the printed stage line (duty.cpp) does NOT
  print mute/yield/pull at all — the field is filled-but-
  unprinted struct data, same as S.mute / S.pull.
- The tick's fail-log string "stage yield= legs inert" —
  fires only on legacy configs; retained as a legacy log
  string.
- **Boot self-test:** selftest.cpp had NO yield /
  EffectiveOn / Demand / SirenStep references at all
  (grep-verified, five patterns empty) — census expectation
  was 115 unchanged; the post-edit census confirms 115.

## 2. PER-READER BEHAVIOUR VERDICTS

- **Stop-ending sample (ped_menus.cpp) — THE ONE BEHAVIOUR
  CHANGE.** Before: under DLS On, the sample read
  `nativeOn && !yieldOff` on the pinned vehicle — entering a
  yield-off stage mid-stop read as siren-off and ended the
  stop through the siren-off ending (arm delay + debounce).
  This applied to authored `yield="0"` stages AND to
  `siren="off"` bundle stages in both formats (the old
  comment's own doctrine). After: the sample is the plain
  native system state in both modes (the ternary collapsed;
  DLS Off had read plain since 2026-11-01). A
  sounding-but-yield-off stage now reads ON; cycling onto an
  Off stage mid-stop no longer ends the stop while the siren
  stays engaged. A mute still never ends a stop; a real
  siren-off still does. This change flows directly from §3.4's
  read simplifying — it is the removal working as ordered,
  named here because it is observable.
- **Pullover gate + blip baselines:** already plain since
  `390f3aea` (`DlsSirenGateState` = nativeOn &&
  nativeAudioOn); unchanged.
- **DlsSirenTick hasSirenOn / runtime state lines:** log-only
  consumers of yieldOff; computation kept as-is — it remains
  the legacy pin's true presentation. On declared configs the
  bundle pin is now log-only residue (named observation, not
  surgically gated: gating it is none of the order's sentences
  and would orphan the step's declared rows from their only
  caller).
- **Stage log (S.yield):** data only, now bundle-resolved;
  no reader existed before or after.
- **Tones / DLS engage / breathe / compose:** no yield
  readers (grep-verified); untouched.

## 3. WHAT WAS REMOVED

1. `DlsMode::yieldLeg` field (src/dls.h) — gone;
   `grep -rn "yieldLeg" src/` = 0 hits.
2. Parser store line + the §3 legs comment (src/dls.cpp):
   legs parsed = mute= / pullover=; yield= is NOT looked up.
   This parser has no known-attribute list — unsearched
   attributes are ignored by construction, so "never looked
   up" IS the legacy-accept-and-ignore, and no stored value
   can dormant-resurrect the leg (the field itself is gone).
   Deliberate divergence from pullover='s shape, for the
   record: pullover= keeps a field because its retirement
   kept the parse; yield='s order removes the attribute from
   everywhere, so nothing is stored.
3. Declared presence-rule term `mode.yieldLeg >= 0 ||`
   (src/dls.cpp). **Named consequence:** a declared mode
   whose ONLY authored content is yield= no longer counts
   present — identical to the same file with the attribute
   deleted, which is exactly the proof-row contract (pinned
   by the new host-suite battery, §5).
4. Stock-stage canonicalization carry of yield
   (src/dls.cpp) — both the save and the restore lines gone;
   mute leg + pullover data + breathe still ride the carry.
5. `DlsSirenDemand` leg term (src/dls.cpp): now
   `yieldPin = mode->siren ? 0 : -1;` — bundle-only.
   Signature unchanged.
6. `DlsSirenEffectiveOn` — declaration and definition
   deleted whole. Remaining mentions in src/ are dated
   retirement notes only (3 comment sites).
7. ped_menus.cpp ending sample — ternary collapsed to the
   plain `sirenNative`; both governing comments rewritten to
   the new doctrine (see verdict 1).
8. Comment corrections wherever the deleted machinery was
   described as live: dls.h (siren bundle basis, stage-log
   field, demand decl, step amendment), dls_mem.cpp (rt
   framing, the ApplyLatch block, the GateState comment tail,
   the DleftCycleTap "mute= leg", the Phase 4 paragraph).
   Dated retirement notes record each deletion in place.

## 4. CONFIG STRIP (the 14 embedded defaults)

`yield="0"` occurred exactly ONCE per config, on Stage 1's
Mode line (`<Mode name="Stage 1" mute="1" yield="0"
steadyon="0" …>`), in BOTH homes. Removed the token
` yield="0"` (leading space + token):

- **14 occurrences** in the staged texts
  (docs/new-dls-defaults-2026-11-07/*.xml) — all `"0"`, 0 × `"1"`.
- **14 occurrences** in src/dls_defaults.h — same split.
- Post-strip spacing is clean (`mute="1" steadyon="0"`);
  zero `yield="` attributes remain in either home
  (grep-verified).
- **Verbatim invariant verified BEFORE and AFTER the strip:**
  all 14 embedded raw strings byte-identical to their staged
  files (extractor-checked), and the host suite's corpus
  battery (which parses all 14) passes 29/29 on the stripped
  texts.
- **RETAINED, flagged:** the police.xml line-2 header comment
  still contains the prose `(mute=/yield=/pullover=)` —
  format documentation in a comment, not an attribute; left
  untouched per the pullover-strip precedent (identical text
  in dls_defaults.h).
- The `dls-import/` community configs still carry yield= —
  NOT touched: imported source material, not defaults; the
  parser ignoring the attribute covers them.

## 5. HOST SUITE — every changed check, named

Total: **162 passed / 0 failed** (was 160). Arithmetic:
160 − 1 (one demand check deleted) + 3 (new battery) = 162.

- **"siren step + demand" battery: 24 → 23 checks.**
  - DELETED: the demand battery's leg-override row —
    `dm.yieldLeg = 1; DlsSirenDemand(...); HS_CHECK(mp == 0
    && yp == 1);` (−1). The leg it exercised no longer
    exists; there is nothing to convert it to.
  - CONVERTED: the stock-stage demand row — was
    `dm3.yieldLeg = 0` (authored leg on a stock stage), now
    `dm3.siren = 1` (bundle Off on a stock stage). Expectation
    UNCHANGED (`mp == -1 && yp == 0`): mute forced Auto, the
    bundle's yield demand stands.
  - REWORDED (checks stand verbatim): three comment blocks —
    the ApplyLatch check (now described as the state line's
    arithmetic), the declared yield=0 row (now the bundle row
    a declared stock stage produces), the declared yield=1
    row (contract pinned for a value the demand no longer
    produces).
  - All other step/demand checks stand — DlsSirenStep's
    contract is untouched, so its rows (legacy ACT_AS_IF,
    declared pins, owed restore) pin the same behaviour.
- **"corpus: 14 embedded defaults" battery: 29 checks,
  count unchanged.** One ANDed term deleted from the per-file
  check (`cc.stages[1].yieldLeg == 0 &&`) — the field is
  gone, so no struct reading remains to pin; the shape
  comment updated ("Stage 1 = muted / …", plus the strip
  note). The battery still parses all 14 stripped defaults.
- **NEW battery "yield legacy attribute": 3 checks** —
  the legacy-ignore proof, mirroring pullover's battery.
  Fixture: declared stages 1/2(stock)/3; Stage 1 carries
  `yield="0"` + one Item; Stages 2 and 3 carry `yield="1"`
  only. Pins: the file parses with declaration + stock stage
  intact; Stage 1 present (via its Item); **Stage 3 NOT
  present** (the presence consequence, §3.3); the stage walk
  steps 1→2→3→1; and DlsSirenDemand returns Auto/Auto on
  Stage 1 and on the stock stage — the attribute contributes
  NOTHING to the demand.
- **README battery table:** "siren step + demand" 24 → 23;
  new "yield legacy attribute | 3" row added.

## 6. GATES

- Base reproduction: untouched tree clean-built first —
  `e14a5b1e…` byte-for-byte. ✔
- Fingerprint 5/5, signature audit PASS, post-checks PASS
  (both builds). ✔
- Clean == incremental byte-identical (`cmp` clean). ✔
- Boot census: **115, unchanged** (Check 9 / Check1 10 /
  Check2 96) — selftest.cpp untouched, no yield references
  existed to move. ✔
- Host suite: 162 passed / 0 failed. ✔
- Badge stays v0.9.4. Weekend stack + backup mechanics
  #1–#12 untouched (package diff below proves it).

## 7. DELIVERABLES (verified on disk)

- NRO: `~/workspace/lspdnx-fee4328d.nro` —
  SHA-256 `fee4328d055d23512c033a1fb4ee6b3188a3295544156037f1433089da82c123`,
  1,114,112 B, ModuleId `5d3257b0bf4bda8c6b3ab1de8e29b15e9f837abc`.
- Source ZIP: `~/workspace/lspdnx-src-fee4328d.zip` —
  SHA-256 `35c86a6f27a699bfd36b18fef7b9c3d7df7e3b47b5e1bcf5892af1b435876641`,
  82 members, byte-identical to the built tree.
- **Manifest diff vs the e14a5b1e ZIP — exactly 7 files:**
  src/dls.h, src/dls.cpp, src/dls_mem.cpp, src/ped_menus.cpp,
  src/dls_defaults.h, tools/host-suite/batteries.cpp.inc,
  tools/host-suite/README.md. The other 69 files are
  byte-identical. (The staged XMLs under
  docs/new-dls-defaults-2026-11-07/ were edited identically
  but are not package members.)

## 8. HARDWARE PROOF ROWS (owed — his run)

a. A saved config carrying `yield="0"` and `yield="1"`
   stages loads and behaves identically — siren, pullover
   gate, tones — to the same file with the attribute
   deleted. (Source-level: the attribute is never looked up;
   the fixture battery pins the parse half.)
b. The embedded defaults load with the attribute absent —
   Stage 1 still muted-with-lights (the mute= leg is
   untouched), stages cycle 1→2→3→1.
c. A sounding stage starts a pullover exactly as before
   (the gate was already plain; nothing in its path moved).
d. The ending-sample change made observable: mid-stop,
   cycle onto an Off (siren="off") stage — the stop no
   longer ends while the siren stays engaged; switch the
   siren itself off and the stop ends as before.
e. Boot sheet: selftest.txt passed=8, census headline
   unchanged; stations.txt shows the usual stage lines.
