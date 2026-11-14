# PULLOVER-GATE-REMOVAL-REPORT — the `pullover=` stage gate is deleted; initiation is the universal sounding rule

**Order:** StarkillerVv, 2026-11-13 — remove the `pullover=` stage gate; gate
pullover initiation on the siren sounding, one rule for both DLS modes.

**Candidate:** `390f3aeaeddc265153349164cb3050f22f26fe32b45055b403663a740c9db0cc`
· 1,101,824 B · ModuleId `3f7f31be5695ac792d20a3a04634070476ce7624`
· base: the untouched tree first reproduced
`bf13c0c6ee081a3528f68107aa6ca37997df7a40ebf0004b8db37afe5f4a887e`
(bridge Amendment 1) byte-for-byte; badge stays v0.9.4.

⚠ **Size collision:** 1,101,824 B is now **four-way** among the NROs in
`~/workspace` — `68973ffb` and `d1bfc9c8` (closed script-play takeover-era),
`bf13c0c6` (the base), and this candidate. The SHA-256 is the only identity.

## The rule as built

A traffic stop starts only while the officer's siren is **SOUNDING** —
engaged and not muted — in DLS-On and DLS-Off alike, plus the pre-existing
conditions, unchanged: on duty, driving a DLS-configured police vehicle, no
fleet test, menu closed, LB free, fail-closed native probes, and the gesture
(a horn tap, or the siren blipping on) behind a valid in-cone target.

The gate, as built in `PulloverTick`'s idle branch (ped_menus.cpp):

```cpp
const bool sirenNow =
    driving && g_sn.sirenOn &&
    DlsSirenGateState(cur,
                      VEHICLE::IS_VEHICLE_SIREN_ON(cur),
                      g_sn.sirenAudioOn &&
                          VEHICLE::IS_VEHICLE_SIREN_AUDIO_ON(cur));
...
const bool ctx = driving && g_core.onDuty &&
                 !FleetTestActive() && !g_menu.open &&
                 !CtrlDown(kCtrlLb) &&
                 g_dls.veh == cur && g_dls.cfg &&
                 sirenNow &&
                 g_sn.park && g_sn.closestVeh; // fail closed
```

where `DlsSirenGateState` (dls_mem.cpp) is now, in both modes:

```cpp
bool DlsSirenGateState(Vehicle veh, bool nativeOn,
                       bool nativeAudioOn) {
    (void)veh;
    return nativeOn && nativeAudioOn;
}
```

That is the formula its DLS-Off leg always carried; the On leg's
yield-masked read is gone from this helper. The `ctx` ternary that used
to pick the stage permission (On) or `sirenNow` (Off) is replaced by
`sirenNow` alone.

**The effective-state notion used (found, not invented):** the Phase 4
§3.4 helpers in dls_mem.cpp — `DlsSirenEffectiveOn` and
`DlsSirenGateState`, the latter documented in dls.h as "the siren state
the traffic stop's initiation gate and its blip baseline read". This
build changes only that helper's On leg. The mute half of "sounding"
needs no new read: both named mute sources resolve into the ONE value
`DlsSirenTick` writes to `SET_VEHICLE_HAS_MUTED_SIRENS` — the mute
pin's value while a stage's `mute=` leg holds the car
(`rt.mutePinned ? rt.muteValue : toggleMuted`, toggleMuted =
`g_dlsMutedLatent`, the manual latent), and the game folds that write
into `bSirenMutedByScript`, which is exactly what
`IS_VEHICLE_SIREN_AUDIO_ON` reports (`GetIsSirenAudioOn()` =
`!bSirenMutedByScript && !bSirenMutedByCode && bHasSiren && bSiren &&
!bRandomlyDelaySiren`, game source VehicleFlags.h). Manual mute and a
stage's forced `mute=` therefore both block initiation through the
existing write path and the existing native read — no parallel mute
read was added.

## Desk proof

**Deletion complete.** `grep -rn "DlsStagePulloverAllowed" src/` →
**0 hits** (definition, dls.h declaration, the PulloverTick call site,
and every comment reference in shipped source are gone). The host suite
references were updated separately, below.

**Ending logic untouched.** The deliberate siren-off ending — the
active-stop branch in ped_menus.cpp: arming delay `kStopCancelArmMs`,
debounce `kStopSirenOffChecks`, its own sample
(`DlsSirenEffectiveOn` in On, the raw native in Off) — is byte-for-byte
the base's code; it never called the changed helper. The only
end-adjacent movement is the UNITS of the two blip-baseline primes
(StopBegin, StopEnd), which call `DlsSirenGateState` and so track the
gate's units exactly as their own comments require ("the baseline and
the sample must speak the same state or the edge lies"). In DLS-Off
those units are bit-identical to before. In-tree diff audit confirms
`src/pullover.cpp` changed **comments only** — the Mimic re-wire and
all ending code there are untouched.

**Every other consumer of the per-stage pullover bit, disposed:**

1. **Parser store** (dls.cpp, `mode.pullover = DlsParseLegAttr(...,
   "pullover")`) — KEPT. The attribute still parses into its field;
   this is the legacy acceptance (the `steadyf=` pattern): old files,
   his saved files and the embedded defaults load exactly as before.
2. **Declared-format presence rule** (dls.cpp, `mode.pullover >= 0`
   counts a mode present) — KEPT, deliberately: load semantics stay
   bit-identical (a mode whose only authored content is `pullover=`
   still counts present, a file still validates the same way). The
   value preserved has no behavioural reader left.
3. **Stock-stage canonicalization carry** (dls.cpp, `pull` saved
   across `DlsSetStockMode`) — KEPT with the field; it carries data
   and decides nothing (its comment now says so).
4. **Stage log** (dls_mem.cpp `S.pull = wantMode->pullover`, printed
   by duty.cpp's stage line) — KEPT; diagnostics only.
5. **Traffic Manager checkpoint** (`StopBegin(...,"checkpoint")`,
   traffic_manager.cpp) — checked: it never read the permission (the
   deleted function's only call site was PulloverTick); unaffected.
6. **ped_menus.cpp header doctrine quote** ("stage-3 initiation") —
   a dated record of StarkillerVv's 2026-10-19 words; left as
   history. The live gate comments carry the current rule.

**Consequences, stated plainly (all follow from the order's own
definition — sounding = engaged + not muted):**

- **`yield=` no longer gates initiation.** A `yield="0"` stage whose
  siren sounds can now start a stop; before, the yield pin masked the
  gate's On read to off. The yield leg still governs the mod-internal
  effective state for its remaining readers (the siren-off cancel's
  sample among them) — it just cannot make an audibly sounding siren
  read as silent at the gate. `yield=` does not mute anything; the
  order's blocking set is {not engaged, manual mute, stage forced
  mute}, and yield is in none of it.
- **The blip edge is the sounding rising edge in both modes** (as Off
  already had it): engaging muted raises no edge; unmuting, or
  cycling from a mute-forced stage to a sounding one, raises one —
  the same gesture shape DLS-Off has shipped with since 2026-11-01.
- **Fail-closed, symmetric:** if the `IS_VEHICLE_SIREN_AUDIO_ON`
  native were unavailable, the On-mode gate now also stays shut (the
  `g_sn.sirenAudioOn &&` term). Off already failed closed this way;
  the existing `g_sn.park && g_sn.closestVeh` terms are the same
  doctrine.
- **DLS-Off initiation is bit-identical** — its leg's formula did not
  change (proof row c is a regression row, not a new behaviour).

**Embedded defaults choice: the `pullover=` text is KEPT** in all 14
defaults (Stage 1 `pullover="0"`, Stage 2 `pullover="0"`, Stage 3
`pullover="1"`). They are his SirenEditor exports verbatim; the
attribute is inert, and stripping 42 authored lines would be pure
diff noise against files he re-exports from the editor anyway.

## Host suite — every changed check, named

Baseline (untouched tree): **160 passed / 0 failed**. After:
**160 passed / 0 failed**. Four checks changed, all because they
asserted the deleted function or its semantics:

1. **Battery "pullover truth table" → REPLACED** by "pullover legacy
   attribute" (1 check for 1 check). The old check asserted
   `DlsStagePulloverAllowed` across the embedded/legacy/stock cases —
   the function no longer exists. The replacement asserts the
   remaining testable contract: a declared fixture carrying
   `pullover="0"`/`pullover="1"` (stock stage included) parses whole,
   the values land as data through the canonicalization carry, and
   the stage walk steps over them unread.
2. **"declaration edge forms", zeroCfg check:** trailing term
   `!DlsStagePulloverAllowed(&zeroCfg, 1)` dropped (function
   deleted); the declaration/drop assertions around it are unchanged.
3. **"declaration edge forms", fiveCfg check:** term
   `!DlsStagePulloverAllowed(&fiveCfg, 5)` dropped; the parse
   assertion `fiveCfg.stages[5].pullover == 0` is kept.
4. **"declaration edge forms", saCfg check:** the two permission
   terms (`DlsStagePulloverAllowed(&saCfg, 2)`,
   `!DlsStagePulloverAllowed(&saCfg, 1)`) replaced by
   `saCfg.stages[2].pullover == -1` — absent-as-data on a stock stage
   with no stock Mode; the lead comment reworded to match.

Kept untouched: every parse-fixture assertion of stored `pullover`
values (embedded police Stage 3 == 1; the corpus configs' 0/0/1;
fiveCfg == 0) — they assert the legacy parse, which did not change.
The suite README's battery row was updated to the new battery name.

## Gates

- Fingerprint audit **5/5** · signature audit **PASS** · post-checks
  **PASS** (both builds).
- Clean build == incremental build **byte-identical**
  (`390f3aea…` from both `build.sh` and `build-inc.sh`).
- Host suite **160 passed / 0 failed** (baseline 160/0; see named
  changes above).
- Census **114, unchanged** (Check 9 / Check1 10 / Check2 95 — no
  self-test site was touched).
- Manifest diff vs the `bf13c0c6` source ZIP (76 files, list
  identical): exactly 7 files differ — `src/dls.cpp`, `src/dls.h`,
  `src/dls_mem.cpp`, `src/ped_menus.cpp`, `src/pullover.cpp`
  (comments only), `tools/host-suite/batteries.cpp.inc`,
  `tools/host-suite/README.md`. Bridge files, the badge
  (`core.cpp`), and the whole weekend stack are byte-identical to
  the base.

**Deliverables (verified on disk):**
- `~/workspace/lspdnx-390f3aea.nro` — SHA-256
  `390f3aeaeddc265153349164cb3050f22f26fe32b45055b403663a740c9db0cc`,
  1,101,824 B, ModuleId `3f7f31be5695ac792d20a3a04634070476ce7624`
- `~/workspace/lspdnx-src-390f3aea.zip` — SHA-256
  `138ee7671f6c7485b2fb4cb721a651b192b5fa72e9b268131dbf43096ba83df1`,
  881,276 B, 76 files, every entry byte-identical to the built tree
- This report at `docs/PULLOVER-GATE-REMOVAL-REPORT.md` (+ tree-root
  copy)

## Hardware proof rows (his boot)

(a) DLS-On, a stage that formerly had pullover Off (Stage 1 of his
police config), siren sounding, blip behind a car → stop starts
(previously refused).
(b) Same setup but muted → no start.
(c) DLS-Off mode: behaviour unchanged.
(d) A config file carrying `pullover=` loads with no error and no
effect.
(e) Siren-off mid-stop still ends the stop as today.

**Desk note on row (a), for the tester's benefit (not a change to the
row):** in the embedded police config, Stage 1 is authored BOTH
`pullover="0"` AND `mute="1"` — its mute leg holds the audio muted by
design (first tap = lights only). Under the new rule a Stage 1 press
now fails on **silence** (row b's ground) instead of on the stage
gate; the start row (a) is exercised the moment the siren actually
sounds — on Stage 2 of the same config (formerly `pullover="0"`, no
forced mute) a sounding blip now starts a stop where the stage gate
used to refuse it, and any formerly-Off stage behaves the same once
sounding. The implementation distinction matters for reading a
verdict: a Stage 1 refusal with the siren muted is the new rule
working, not the old gate surviving — the old gate is gone from the
binary (0 references, desk-proven above).
