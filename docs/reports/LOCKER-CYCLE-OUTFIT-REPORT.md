# Locker outfit cycle — selected outfit now shows on the preview

Candidate `e5793349` — 1,241,088 B, SHA-256
`e5793349780e0adee017ec5ce24ed6317d6cae9316c81db860d688f8dc94b12a`,
ModuleId `32e60a33122eab6dd02e397112654f8f53046703`. Base `2aab6932`
(reproduced byte-for-byte before editing).

⚠ **Size collision:** 1,241,088 B — the same size as base `2aab6932`
(and `7adccec6`, `65070a5c`). Boot only after checking the SHA-256.

## Report

StarkillerVv, 2026-11-15 15:06: "It doesnt show the selected outfit
when you cycle the locker room.." No files or photos were uploaded —
a visual report, so the code read is the evidence.

## Convicted cause

A uniform **is** a model. `kUniforms` carries only name / description /
model — no component data. Cycling the Outfit row changes
`g_charLook.uniform`, resets the sliders to defaults and marks the
preview dirty (`LockerMenuAdjustRow`, `src/duty.cpp`, row 0). The tick
(`LockerSceneTick`, every frame) then calls `LockerPreviewSync` — but
the 900563dd preview sync **never staged a model swap**: when the
wanted model differed from `shownModel` it only called
`ApplyCharLookBrowse(ped)`, which applied the just-reset default
slider values onto the ped already standing there. The ped stayed
S_M_Y_COP_01 in default clothes while the menu text changed from
"Cop Male" to "Highway" to "Sheriff" to "SWAT". The code documented
the gap as deliberate (`src/duty.cpp`, old `LockerPreviewSync`):
"A uniform is a model, so it cannot be previewed on him without a
swap; it appears when he confirms and goes on duty."

The same dead end hit the Inventory row while Outfit was Default
(the loadout-ped want never equalled `shownModel` either), and the
sliders only ever dressed the cop model, never the selected uniform.

Input and tick paths were acquitted: Left / Right / A on page 0 all
route to `LockerMenuAdjustRow` (`src/menu.cpp:558-563`), and
`LockerSceneTick` runs every frame (`src/core.cpp:2722`). The
selection changed; the preview never followed it.

## Fix

`LockerPreviewSync` now stages a swap to the selected uniform's model
through the shipped landing block — the same machinery the open uses
for the default cop (`REQUEST_MODEL` + 5 s deadline; the landing
re-dresses with default variation + `ApplyCharLook`, re-poses and
re-freezes). Exactly 4 files changed (`src/duty.cpp`, `src/core.cpp`,
`src/core.h`, `src/parked/eup_parked.h` — comment only):

- **New `LockerPreviewModel()`** (`src/duty.cpp`): the selected
  uniform's model, or the default cop for Default. The duty model
  differs on Default (Confirm sets `presetModel` to the uniform's
  model, or 0 = the Inventory pick's loadout ped) — a loadout ped is
  never a preview model: the loadout tables carry freemode peds by
  construction, and staging one would put freemode back in the
  locker. Uniform models are cop NPC models, so they are safe to
  stage.
- **`LockerPreviewSync`** (`src/duty.cpp`): same model → the existing
  re-dress branch (default variation + `ApplyCharLook`). Different
  model → stage the want (guarded on no stage already in flight, so
  the direct call from `LockerOpen` never re-stages the open).
- **Landing block** (`LockerSceneTick`, `src/duty.cpp`): a selection
  that moved while a model was loading re-syncs on the next tick, so
  the preview follows the selection instead of showing a stale
  uniform. New `openLanded` flag on `LockerState` (set false in
  `LockerOpen`, true at the first landing): the OPEN landing settles
  unconditionally — opening the locker previews the default cop,
  whatever the stored selection says.
- **Dead code removed:** `LockerWantModel()` (its only caller was the
  old preview sync; its duty-semantics note lives on in the
  `LockerPreviewModel` comment) and `ApplyCharLookBrowse()` +
  declaration (its only caller was the old preview sync; the
  same-model branch now dresses with the default-variation reset +
  `ApplyCharLook`, which is safe because the preview ped is always
  a uniform model after the open landing, never the civilian).
  One stale comment in the parked EUP header updated to name
  `LockerPreviewModel`.

Walk-through: open → default cop (unchanged). Cycle Outfit right:
Cop Male (same model, re-dress) → Cop Female → Highway → Sheriff →
Sheriff Female → FIB Agent → SWAT → Ranger → Ranger Female → Default
(back to the default cop) — each step stages that uniform's model and
the ped standing in front of the camera becomes it. Sliders keep
working on the shown model (their caps read the live ped's drawable
counts). Inventory cycling while a uniform is picked re-dresses only.
Last Duty Outfit stages its stored uniform's model. Confirm, abort
and the duty model are untouched.

## What did NOT change

Callout crash instrumentation, the mission-entity calls,
manager-spawn logging, abandon arming, A/B box lift, red-dot blip,
5-tone cycle, L3 hold, welcome screen, heartbeat/watchdog
instrumentation, pullover en-route block, v0.9.5 badge. Confirm still
commits `presetModel` (uniform model, or 0 = loadout ped) and the
agency follows the outfit taken. B-out still restores the civilian
from the held snapshot exactly. The preview is a cop NPC model at all
times — never a loadout ped, never freemode, never the story
character. No self-test pin was added (the behaviour is stateful
scene logic, not a pure function); census held at 129.

## Honest edges

- If a staged uniform model ever missed its 5 s load deadline, the
  landing block keeps the current preview (the shipped timeout
  shape) and the user re-cycles to re-stage. Base-game cop models
  stream constantly around MRPD and land on the first tick in
  practice; the timeout is the pathological case.
- The Inventory row still cannot show its pick: a loadout ped is
  freemode by construction and is never staged. The Outfit row is
  the outfit preview; Inventory selects the shift's loadout, shown
  at Confirm as before.

## Gates

Fingerprint audit 5/5, signature audit PASS, post-checks PASS, clean
== incremental byte-identical, self-test census **129 held**
(Check 9 + Check1 10 + Check2 110), host suite **182/0**.

## Hardware rows

1. Open locker → default cop S_M_Y_COP_01 standing there, as before.
2. Cycle Outfit one by one (Left/Right) → each selected outfit shows
   on the ped: Cop Female, Highway, Sheriff, FIB Agent, SWAT, Ranger
   — the ped changes with the menu value.
3. Cycle back to Default → the default cop again.
4. Nudge a slider on a shown uniform → the variation applies on that
   model.
5. B out → civilian restored exactly. Confirm → duty as today, in
   the selected uniform.
