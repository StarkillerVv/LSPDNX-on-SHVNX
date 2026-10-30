# Head/Tail sequencer tri-state — Auto / Off / On (+ Pattern)

**Origin:** StarkillerVv, Livelights side chat, 2026-10-22 00:37–00:39 EDT ("manage the taillights flashing also? With on/off" → "On/off/auto.. And tell lspdnx agent about it so he knows how to process it!").

## The data

Every siren setting's header record carries four sequencer words besides the 20 lamp records: **left headlight, right headlight, left taillight, right taillight**. They gate how the head/tail lamps flash while the siren runs. Switch table (run-6.1 proven): header = first 0x48 slot of the setting block; +0x00 count 20, +0x0C setting id, +0x2C BPM 220, pattern words sighted at +0x38/+0x3C. Candidate assignment (PC carcols order LH, RH, LT, RT shifted by the Switch BPM position): **+0x30 LH, +0x34 RH, +0x38 LT, +0x3C RT — UNPROVEN**, discriminated by the Livelights v5 hardware test.

## The tri-state (how any consumer processes a head/tail channel)

- **Auto** (default; also = channel absent from a config): the word is **not written** — the stock table value stands and the game decides. This is exactly LSPDNX's current inert behaviour for head/tail items.
- **Off**: write `0x00000000` — the lamp never flashes with the siren.
- **On**: write `0xFFFFFFFF` — the lamp burns steady while the siren runs.
- **Pattern**: write the authored 32-step sequence word (flashing management; the step editor in the tool, the sequence element in a config).

## Consumers

- **Livelights tool v5** (building 2026-10-22): four EXP rows (Head L/R, Tail L/R) cycling Auto/Off/On/Pattern at the candidate offsets; Auto restores the stock word if the row overrode it earlier in the session; whole-block snapshot/restore covers the header. Carcols export carries the words; DLS XML has no head/tail state beyond its existing (inert-in-mod) items.
- **LSPDNX mod**: process head/tail items under this tri-state. Auto/absent = never write (unchanged from today). An **explicit** Off/On/Pattern state in a config is honoured — that is the point of authoring it in the tool.

## Tension flagged (do not silently resolve)

The **headlight independence rule (2026-10-18)** — "no DLS config may ever touch the headlights" — made head/tail items unconditionally inert in the mod. The tri-state amends it for **explicit states only**: Auto keeps the rule's protection in full; Off/On/Pattern apply only where a config states them deliberately. If StarkillerVv wants heads excluded even from explicit states (tails only), that is a one-line scope change — confirm with him rather than assume.

## Amendment (2026-10-24, StarkillerVv's order): head/tail values are PER STAGE

"Make sure headlight and taillight are also per stages." The tri-state above
(Auto/Off/On/Pattern per channel) is held **per stage (0–3)**, like the per-stage
Siren Auto/Off: each stage carries its own heads and tails states, and applying a
stage applies its own pair. Stage 0 starts as stage 1's copy (the standing
stage-0 clone rule). The editor implements this in Livelights v10; whether the
DLS file format round-trips per-stage head/tail (real configs carry
leftHeadLight/rightHeadLight/leftTailLight/rightTailLight as sequence items
inside stage modes) is being verified against the extracted parser — the mod
should treat per-stage as the semantic regardless.
