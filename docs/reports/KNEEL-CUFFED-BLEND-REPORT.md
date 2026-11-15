# KNEEL-CUFFED-BLEND-REPORT — the cuffed-kneel layer goes production, entry flash fixed

**Candidate:** SHA-256 `14730501cd3e4b09cea98bacc1552ab1a10b6c285153187d90a935386f8f1ef3`
· 1,114,112 B · ModuleId `6d2a1170bb341d4ba0afbf17a96d881324a6081a`
**Source ZIP:** `lspdnx-src-14730501.zip` · SHA-256 `1a03ab8d1739d235f4ca29b03d6efe3539ab70c0d0c731c5cbc908e5656c1fea` · 898,177 B · 82 entries
⚠ **Size collision:** 1,114,112 B is now a **twelve-way** collision among the delivered
NROs on disk (`52fe9d59`, `55b3ad46`, `57fd04ce`, `5ce3e2d9`, `6be8ac43`, `86e42630`,
`b67dc0ba`, `c9f2ae3c`, `e14a5b1e`, `e9838608`, `fee4328d`, this candidate). The hash is
the only identity — verify it before copying to SD.
**Badge:** v0.9.4, unchanged. **Status: source-implemented only — NOT hardware-proven.**

## Base discipline

This build stacks on the stack tip `fee4328d055d23512c033a1fb4ee6b3188a3295544156037f1433089da82c123`
— NOT on the diagnostic `c9f2ae3c`. The working tree still held the diagnostic's state;
exactly three files differed from the fee4328d source ZIP (`src/custody.cpp`,
`src/custody.h`, `src/dls_mem.cpp` — the diagnostic's whole diff). Those three were
restored from `lspdnx-src-fee4328d.zip`, after which the tree matched the ZIP exactly.
The untouched tree was then clean-built and reproduced `fee4328d…` byte-for-byte
before any edit. The diagnostic's Part A (ptx stage logging, siren-state dedupe) did
NOT come along: `src/dls_mem.cpp` is pristine, no Part A string exists anywhere in the
tree, and the packaged diff against the fee4328d ZIP is exactly two files —
`src/custody.cpp` and `src/custody.h`.

## The defect and the probe verdict it answers

A cuffed suspect ordered to kneel held the surrender pose — hands up — because the
port's `random@arrests` family carries no cuffed-kneel clip, and neither PC mod has
one (LSPDFR's KneelOnGround never checks the cuff decision; Stop The Ped's kneel is
"hands on the back of the head" by its own readme). Probe `c9f2ae3c` layered the
tree's standing cuffed idle (`mp_arresting`/`idle`) over the kneel hold as a
secondary upper-body anim. **Hardware verdict (2026-11-14): the layered pose WORKS —
cuffed + kneeling = hands behind his back — BUT his hands visibly go UP in the air
first, then come back.** Cause: the probe applied the layer in the posture leg's
hold-confirmed branch, so the plain surrender kneel played alone for the whole
confirm window (up to the 1,500 ms verify window) before the layer landed.

## The change (custody posture / cuff-presentation code only)

1. **Adopted layer.** Kneel posture + the entry's cuff decision ⇒ `mp_arresting`/`idle`
   (`CustodyPlayCuffIdle`'s exact dict/clip/blends) as a secondary `TASK_PLAY_ANIM`
   with flags `1 | 16 | 32` (AF_LOOPING | AF_UPPERBODY | AF_SECONDARY — dev_ng
   `commands_task.sch:828-829`; the shipped `re_prisonerlift.sc:870/874` plays that
   combination live, `re_arrests.sc:2337` names it for an arrest anim). Tracked by the
   probe's per-span bit, now a production flag `kPresKneelLayer = 64`; application is
   `CustodyKneelLayerApply`, removal `CustodyKneelLayerOff`, supervision
   `CustodyKneelLayerLeg`. Removal route: `STOP_ANIM_TASK` (`0x227b2dd85a708e68`,
   dev_ng `commands_task.sch:1694`, SDK `natives.h` wrapper identical), probe-gated
   through `g_cun.stopAnim` like every other custody native.
2. **Entry fix — the point of the build.** In the posture leg's issue branch, the layer
   is issued in the SAME TICK as the kneel clip, immediately after the kneel clip's
   `TASK_PLAY_ANIM` call, whenever the entry is already cuffed. `CustodyPostureOrder`
   runs the leg synchronously, so the arms are pinned as the kneel starts moving —
   there is no hands-up window. The same same-tick issuance covers the leg's
   theft-recovery re-issues.
3. **Cuff while kneeling.** In `CustodyCuffToggle`'s cuff branch, after the decision
   lands (and after that branch's task wipe, which kills the kneel hold with
   everything else), a kneeling entry runs `CustodyPostureLeg` synchronously —
   exactly as `CustodyPostureOrder` runs it — so the kneel clip is re-issued and the
   layer lands immediately after it, in the verb's own tick, no standing up. The rest
   of the standing package (the cuffing pair, the standing pose) still waits for
   Get Up, per Prep 7; only the layer moved up.
4. **Backstop kept.** The hold-confirmed supervision application remains, bit-guarded
   (apply only if the span bit is clear), once per continuous span — it covers any
   path that missed points 2/3. Its other half is the guard: a cuff decision that
   ever lifts without the strip is removed there via `STOP_ANIM_TASK`.
5. **Removal, as the probe proved.** Uncuff while kneeling routes through
   `CustodyStripCuffs` (which logs the layer's end before `pflags` dies — the
   probe's site, kept verbatim in shape) and the verb's `CLEAR_PED_TASKS`; the plain
   surrender kneel is then re-issued by the posture leg and continues. Get Up, Sit,
   uncuffed kneel, and rising are the base build's behaviour (see the span-end note
   below for how the rise stays clean).
6. **Logging.** One line per layer span, as in the diagnostic: `custody kneel-layer-on`
   / `custody kneel-layer-off` in stations.txt (CustodyLog idiom, name + seed). No
   other logging changes; nothing from the diagnostic's Part A is present.

### Span-end correctness (beyond the probe — disclosed)

The probe's bit was cleared only by the strip and the leg guard. A span that ended
any other way — Get Up above all — would have left the bit set with its anim dead
(`CustodyToStanding` wipes all tasks), and every later kneel span of the same entry
would then have skipped the layer forever (the bit-guarded apply reads "already
applied"). The probe never exercised a second span; production closes it:

- `CustodyToStanding` and `CustodyPostureClear` clear the bit silently beside their
  task wipes (the anim dies with the wipe; the owning verb's own log line records the
  transition). Every posture exit routes through one of them or the strip — audited:
  Grab / Follow / Place / Take Out settle / transport commit / booking / posture-miss.
- Get Up stops the layer at the exact moment the get-up clip issues
  (`CustodyKneelLayerOff` with the STOP route + the off log line), in both issuance
  paths — the verb's loaded-dict branch and the leg's streamed-dict (stage 3)
  branch — so the rise is the base build's get-up clip alone, arms free.
- A direct Kneel → Sit switch stops the layer the same way; Sit carries no layer.

### Named readings / degradations

- **Arrest upgrade of a kneeling detained ped** (`CustodyApplyArrest` lands the cuff
  decision outside the Cuff verb): not a same-tick point — the backstop applies the
  layer within one supervision pass (500 ms cadence). There is no new hands-up flash
  in that path: he was already in the (correct, uncuffed) surrender kneel; his arms
  simply come back up to one pass later. Out of this build's ordered points; recorded
  here so the behaviour is a decision on record, not an oversight.
- **Dict not loaded at the issuance tick:** if `mp_arresting` has not streamed in
  when the kneel clip issues, the apply requests it and leaves the bit clear; the
  backstop lands the layer on the confirmed hold — the probe's own fallback shape.
  In the common path (arrested standing first, package presented) the dict is long
  loaded and the issuance is same-tick.

## Gates

- Fingerprint audit **5/5** · signature audit **PASS** · post-build checks **PASS**
  (both pipelines).
- Clean build == incremental build **byte-identical** (both produced
  `14730501…`; `cmp` clean).
- Host suite **162 passed / 0 failed** — unchanged; no check added, removed, or
  re-pinned (it covers the pure DLS decision functions; this is a live custody path,
  so its proof is the hardware rows below).
- Boot census **115, unchanged** (Check 9 / Check1 10 / Check2 96; delta 0 — no boot
  battery added or moved; the posture self-test's pure functions are untouched).
- Package manifest vs the `fee4328d` ZIP: identical 82-entry list; contents differ in
  exactly two files — `src/custody.cpp`, `src/custody.h`; all 82 entries verified
  byte-identical to the built tree.

## Hardware proof rows

- **(a)** Cuffed suspect → **Kneel Down**: his hands go behind his back AS he kneels —
  no hands-up flash first. (The probe's flash is the defect this build exists to kill;
  stations.txt shows `custody kneel-layer-on` on the same beat as `custody kneel`.)
- **(b)** Kneeling UNcuffed suspect → **Cuff / Uncuff** (cuff him): his arms come back
  in the same moment, while he stays kneeling — no standing up, no Get Up needed.
- **(c)** While he is kneeling cuffed → **Cuff / Uncuff** (uncuff him): the surrender
  pose returns (hands up) and the kneel holds; `custody kneel-layer-off` in the log.
- **(d)** Kneeling cuffed → **Get Up**: he rises on the plain get-up clip and the
  standing cuffed package is exactly as before (prop + standing idle). Then
  **Kneel Down** again: the layer applies again on the new span (the span-end fix —
  a second `custody kneel-layer-on` for the same name).
- **(e)** Female suspect, cuffed → **Kneel Down**: same behaviour on the
  `random@homelandsecurity` clips (the layer is gender-independent — `mp_arresting`
  rides over `knees_loop_girl` the same way).
