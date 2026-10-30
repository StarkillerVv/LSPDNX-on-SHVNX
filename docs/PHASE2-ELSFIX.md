# Phase 2 — ELS env-light blowout fix (2026-10-17)

## Hardware verdict that drove this

StarkillerVv, on the Houston Tahoe (`police`, author VCF by BOYDEAD02
from SD) at night: **"Lightbar is not good."** His two screenshots show
one magenta/purple wash centered on the car instead of red and blue at
the bar: a saturated purple pool on the ground under the car, pink glow
tracing the window frames, rocker panels and wheel arches, and the cabin
interior lit purple.

## Audit method

Read of the full env-light path in `src/main.cpp`, plus a host build of
the plugin's own parser + pattern library + draw math (extracted
unmodified) run over `vcf-import/lspdnx-vcf-police.xml`, simulating
`ElsRunInstance`'s mask composition and `ElsDrawEnv`'s photometrics for
every pattern step at stages 1–3. The numbers below are the engine's
own arithmetic, not estimates.

## Suspect-by-suspect verdicts

1. **Env lights drawn once per group at one position — NOT PRESENT.**
   `ElsDrawEnv` (`src/main.cpp:3796`) loops extras 1–12 and draws one
   `DRAW_LIGHT_WITH_RANGE` per *currently lit* extra, at that extra's
   own EOVERRIDE offset and color (call at :3809–3813). The parser is
   faithful too — verified by running it: all nine env extras of the
   Houston VCF parse with their exact colors and offsets (Extra01 red
   @ −0.54, Extra02 blue @ −0.09, Extra03 red @ +0.09, Extra04 blue
   @ +0.54, all Z 0.83, etc.). No position ever collapses to the
   vehicle origin.

2. **Offsets applied in the wrong frame — NOT PRESENT.** Positions go
   through `ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS`
   (`src/main.cpp:3809`), the same heading-rotated, origin-relative
   helper PC ELS semantics assume, fed the VCF offsets verbatim; the
   converted model payloads are byte-identical to PC, so the model
   pivot the offsets were authored against is unchanged. Z 0.83 lands
   on the lightbar, as authored. (The pool sits *under* the car because
   the bar is ~1.5 m above the road and the lights' range reaches the
   ground — expected geometry once the lights burn at the bar; it was
   the pool's saturation, not its location, that was wrong.)

3. **Double-drawing (pattern step + re-assert) — NOT PRESENT.** One
   instance (`g_els[0]`), `ElsTick` calls `ElsRunInstance` once per
   tick (:4166), which calls `ElsDrawEnv` once. `ElsReassert` touches
   `SET_VEHICLE_EXTRA` only — it draws nothing.

4. **The adopted "Better ELS Reflections" multipliers blowing out —
   CONFIRMED, root cause.** The effective per-light values were
   range 7.0 × 0.3 = **2.1 m** and intensity 3.0 × 1.8 = **5.4**
   (`g_elsLight.extraLts`, consumed only at `src/main.cpp:3805`).
   The 1.8 multiplier comes from a PC ELS.ini tune whose numbers scale
   ELS.asi's *own* base levels; here they were stacked on this
   engine's invented all-1.0 bases (range 7.0 / intensity 3.0).
   Simulated stage 3 for the Houston VCF, the busy steps lit **four
   point lights at 5.4 each inside a ~1.1 m span at the bar** —
   channel sums red 10.8 + blue 5.4 + white 5.4 — at 38 ms steps.
   No renderer keeps colors separate under that: near surfaces clip,
   red+blue sums to magenta, and the unoccluded point lights flood the
   cabin and the ground pool. Exactly the screenshots.

   Contributing factor, recorded but **not** changed here: the
   reconstructed PRML pattern for this VCF (ID 115 → library slot
   `115 % 6 = 1`, steps {0x3, 0x0, 0xC, 0x0}) lights positional pairs
   {1,2} / {3,4}, and this VCF interleaves colors (1 red, 2 blue,
   3 red, 4 blue), so red and blue are co-lit within each pair. The
   stock sample VCF's colors *are* positional halves, which is why
   the same tables looked sane against it. With the intensity fixed,
   each head's own color dominates its near field and the pools read
   red/blue again; the pattern library remains a reconstruction
   (Route A caveat) and per-VCF pattern authoring is a separate job.

## The change (tuning, labeled as such)

One table entry in `src/main.cpp` (`g_elsLight`, :2858) plus its
explaining comment:

| EnvLtMultExtraLts | Before | After | Effective (base 7.0 / 3.0) |
|---|---|---|---|
| Siz | 1.3 | 1.3 (unchanged — no size knob on this native) | — |
| Rng | 0.3 | **0.35** | range 2.10 m → **2.45 m** |
| Int | 1.8 | **0.6** | intensity 5.4 → **1.8** per light |

Re-simulated stage 3 after the change: per-light intensity **1.8**,
busy-step channel sums red 3.6 / blue 1.8 / white 1.8 (was
10.8 / 5.4 / 5.4) — a 3× cut where it clips, with the pool's reach
kept (slightly widened range at lower intensity, so the spill reads
as a pool, not a blob). Cruise env inherits the cut (×0.35 scale, as
before). Takedown / scene / corona classes are untouched — hardware
has not faulted them, and they are off or white-only in this VCF's
test path.

## Build

- `build/lspdnx.nro` — 135,168 B
- SHA256 `eaaa3dfe670a5a72ab54b5945203a4b32d3ed5df592caf5579a4481fc7d48b2f`
- ModuleId `87cc2d6bb83c44449aaf62ef9b14eba43d797783` (stamped by build.sh, post-checks PASS)
- Supersedes the door-feed build `49711c6b…` / ModuleId `62da430e…`;
  cumulative — door, station and garage code untouched.

## What StarkillerVv should see differently

Same car, same VCF, night, stage 3: the lightbar reads as distinct
red and blue heads again; the ground spill is a dimmer red/blue pool
hugging the car instead of a saturated purple blob; the pink rimming
on the window frames, rocker panels and arches and the purple cabin
flood should be gone or nearly so. Stage 2 (LO) and cruise dim
proportionally. If the spill now reads *too* weak, the single knob is
`EnvLtMultExtraLts` Int (0.6 → 0.8) — one line, say the word.
