# LSPDNX — Migration to the new DLS config setup (Phase 4) — PREP

Prepared 2026-11-07 from StarkillerVv's order in the main chat. This is the
preparation document; implementation dispatches to the LSPDNX build chat on
his GO. Nothing is built yet.

## Inputs — the new default configs

Thirteen SirenEditor-format configs, staged verbatim at
`docs/new-dls-defaults-2026-11-07/`:

- `police.xml` — the master (his upload `police_12_p0jz.xml`, setting 13),
  authored by him in SirenEditor and Stage-3-fixed in the editor session.
- `sheriff.xml`, `police2.xml`, `police3.xml`, `police4.xml`, `fbi.xml`,
  `fbi2.xml`, `sheriff2.xml`, `pranger.xml`, `riot.xml`, `policeold1.xml`,
  `policet.xml`, `policeold2.xml` — the fleet port (zip
  `stanier-port-2026-11-07-v2`), group-first off the YFT bone map, **v2
  pairing included**: mirrors take dash behaviour, bumpers take grille
  behaviour (verified in the files: police2 Stage 2 bumpers 15–18 carry the
  grille patterns, dark in Stage 1; sheriff2/pranger mirrors 9/10 steady in
  Stage 2; police3 mirrors 13/14 steady, front bumper 15/16 with the grille).
  The `PORT-REPORT.md` inside the zip is the v1 report — its "no-analogue
  lamps dark" note is superseded by the v2 files themselves.
- `policeb.xml` — the 14th default, hand-adapted for the bike (no
  lightbar groups), delivered by him 2026-11-07 14:06 and staged with the
  others; verified against the family (3 declared stages, Stage 3
  stock + pullover, same attribute set, all sequences 32 steps).
- NOT covered: **ambulance, firetruk** (nothing for now — settled answer
  5 below).

These thirteen become the embedded defaults, one per car, replacing the
current Livelights-era embedded defaults.

## Format census — what the new files actually use

- `<Stages>` declaration: 3 stages; Stage 3 carries `stock="1"`.
- `<Mode>` attributes used: `mute="1"`, `yield="0"`, `pullover="0|1"`,
  `steadyon="0|1"`, `steady="…"` (id list), `brightness="110"`,
  `breathe="0"` (Stage 1). No `bpm=`, no `siren=` (split into mute/yield),
  no `steadyf` (removed from the format).
- Per-item: `color="FF4800"` (Stage 1 amber) and `phase="3.14"` (direction
  carrier — Back on the lightbar lamps in Stage 1) ride on the items of the
  stage that authors them.
- Head/tail items present with all-zero sequences in Stages 1–2, absent in
  the Stock stage. A Stock stage's mode carries behaviour only
  (`pullover="1"`); its sequences are dormant.
- Design: Stage 1 = muted, no-yield, amber alternating bar (facing back) +
  amber rear, dash/grille dark, brightness 1.10, Breathe off. Stage 2 =
  steady ends + dash, double-flash groups, stock colours, brightness 1.10.
  Stage 3 = stock pattern + pullover allowed.

## New control scheme (his words, 2026-11-07)

- **Tap D-pad Left** — siren ON and cycle: from OFF it always enters at
  **Stage 1**; further taps advance 1 → 2 → … → x, where x is the stage
  count declared in that car's config.
- **Hold D-pad Left** — siren OFF.
- **Hold D-pad Down** — mute toggle. (Mute moves off D-pad Left; hold-Left
  is the off switch now.)
- The press-classification contract carries over unchanged: classification
  by measured press duration, every distinct press produces exactly one
  action exactly once, a release after a hold never fires the tap action.
- Recorded assumption (not asked): entering a vehicle starts in the OFF
  state; duty start likewise.

## What this migration replaces

1. **Stage model.** The universal 0-based walk (0→1→2→3→0) with an imposed
   stock Stage 3 is replaced by declared 1-based stages plus an explicit
   OFF state. Stock exists only where a config declares `stock="1"`, and
   applying a stock stage = full snapshot restore of that car's siren
   setting. Storage grows past the fixed four (format range 1..8,
   refuse-whole, never truncate — Phase 4 contract).
2. **Pullover gate.** The hardcoded stage-3 initiation gate is replaced by
   the per-stage `pullover=` field. In these defaults only Stage 3 allows
   a stop to start.
3. **Siren behaviour legs.** The old `siren=` bundle is replaced by the
   live `mute=` / `yield=` legs. Mute keeps the siren engaged and
   silences audio. **Yield governs LSPDNX's mod-internal effective
   siren state only** (stop initiation and other internal readers) —
   CORRECTED 2026-11-07: his hardware test in the editor ran the exact
   October scenario (siren engaged, muted, yield pinned off) and
   traffic still yielded; the game source agrees (the act-as-if native
   `SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON` is additive-only and both
   programs write that same native). No setting stops AI traffic
   yielding to an engaged siren; the only true no-yield state is the
   siren fully off, which kills the lights. The October "does not
   yield" record was the mechanism's intent, not a hardware proof —
   what October proved was lights burning while muted.
4. **Brightness.** LSPDNX's parser widens from 25..200 to **0..1000**
   (hundredths), and the corona (+0x28) compose is ported into LSPDNX —
   today LSPDNX has no corona compose, so values above 1.00 (these files
   run 110) cannot show in game until this lands. LSPDNX's self-test
   fixture 7 uses `brightness="500"` as its out-of-range example and must
   move to 1001.
5. **Steady.** `steadyon=` / `steady=` honoured as authored. `steadyf` is
   legacy-accepted, never emitted; LSPDNX writes it flat at the default
   2.0 (every real config carries "2" — re-saves behave identically).
6. **Breathe.** `breathe=` per stage needs a mod-side behaviour in LSPDNX:
   port the editor's proven forcer approach (veh+0x1230 pointer,
   query-first validation) into the DLS engine. New work item — the editor
   forcer is the reference, it is not shared code today.
7. **Config tiers.** The Embedded → SD → Extra 1–10 → Livelights 1–10
   chain and the Config cycle die. One embedded default per car (above),
   replaced per car by `dls-<model>.xml` in LSPDNX's settings folder when
   present.
8. **Boot state.** "Stage 3 default at launch" dies; a car starts OFF.

## What stays

- Engine protection rules: the white-lamp rule (settings 2/12, ids 10/11
  never written — these files already zero them; the rule still guards
  override files), BPM absent = stock (these files author no `bpm=`),
  head/tail authored as items (omitted in an override = Auto, as today).
- The compose/apply engine itself; only its inputs and walk change.
- Base: build on the current tree tip (the `443095a7` stack). The DLS
  On/Off menu setting's fate is Question 3.

## Acceptance (the Phase 4 contract, unchanged)

- One shared fixture corpus — these 13 files first — passes in BOTH the
  SirenEditor suite and the LSPDNX suite: parse, walk/entry/stock,
  compose records, behaviour legs all agree.
- Nothing the editor emits is inert or differently read in LSPDNX.
- Legacy Livelights-era finals behave bit-for-bit in the new interpreter.

## Settled answers (StarkillerVv, 2026-11-07 14:05)

1. **Wrap.** Tap at the last stage wraps back to Stage 1.
2. **Off state.** Siren OFF (hold Left) is the off state (stock restored,
   DLS inert while off); pressing D-pad Left from off turns the siren on
   at Stage 1.
3. **Menu setting kept.** The DLS On/Off setting stays in the menu,
   alongside the hold-to-off keybind.
4. **Tap D-pad Down reserved.** It will eventually control something in a
   future siren implementation; for this migration the tap does nothing,
   only the hold (mute) acts.
5. **Unported cars.** Nothing for ambulance and firetruk for now — no
   embedded config, plain stock, no DLS stages. **policeb: he will
   provide the config** (hand-adapted in the lamp-map chat 2026-11-07);
   it joins the staged defaults as the 14th file when he sends it.
6. **Mute precedence.** The manual mute is what's applied (Auto) unless
   the config specifies mute on or off for that stage; a Stock stage is
   Auto. So `mute=` is tri-state per stage: forced On / forced Off /
   absent = Auto = the manual (latent) mute state applies. Stage entry
   never resets the manual mute; the hold-Down toggle always updates it,
   and it takes audible effect whenever the active stage is Auto.
