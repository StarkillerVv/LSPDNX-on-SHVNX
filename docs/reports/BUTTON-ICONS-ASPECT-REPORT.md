# BUTTON ICONS ASPECT FIX — report (2026-11-08)

Stacked on the button-icons candidate `57e7d6ed`. Joins no stack
until his verdict.

## Candidate

- **SHA-256: `2ff54f3123bb0d71fe9d939d948c2984c630443de37c62d3e4e5a646fe6a47b4`**
- ModuleId: `d1514d5fc2bbf889a356b1a52de29eb8445a55b3`
- ⚠ **Size collision: 1,077,248 B — exactly the same size as
  `57e7d6ed`, the build it stacks on.** SHA-256 is the only
  distinguisher; verify the hash before copying to the card.
- Baseline verified byte-identical to `lspdnx-src-57e7d6ed.zip`
  (all 72 entries) before editing.

## The defect, in plain words

His photos on `57e7d6ed`: "I like it but buttons are too
flatten out." The glyphs rendered and the placements were
accepted, but every button came out stretched wide.

The draw call was handed the same number for width and height
in *normalized* screen units — and normalized units are not
square pixels. On a 16:9 screen one unit of width covers 16/9
times as many pixels as one unit of height, so a square PNG
drawn "square" in normalized units lands on screen stretched
16:9 flat.

## The fix

One compensation at the single choke point, `BtnDrawIcon`
(`src/btnicons.cpp`): the `size` argument is now the on-screen
**height**, and the width handed to `drawTexture` is
`height × 9/16` (0.5625). The square PNGs then occupy square
pixels (the Switch screen is 16:9 docked and handheld).
`heightScale` stays 1.0, as before. A new helper,
`BtnIconWidth(height)`, exposes the compensated width so the
surfaces that lay glyphs out horizontally stay in step with
what is drawn:

- **Welcome table** (`src/core.cpp`): glyph sequences advance
  by the compensated width + the same 0.006 gap as before. The
  glyphs also grew a touch — height 0.034 → 0.037 — and the
  rows breathe with them (his "welcome page can be taller
  np"): the row step went 0.052 → 0.055. Both numbers now live
  in one shared pair of constants (`kWelcomeRowY0`,
  `kWelcomeRowStep`) used by the panel builder and the icon
  pass, so the text and glyph layouts cannot drift. Nothing
  else on the page moved: the last row's line is
  0.330 + 6 × 0.055 = 0.660, its glyphs end at ≈ 0.679, clear
  of the duty line at 0.694; the duty line, skip line and
  timer keep their absolute positions.
- **Corner hint** (`src/menu.cpp`): glyph height unchanged
  (0.028); the per-glyph advance that widens the bar is now
  the compensated width + the 0.006 gap, and each glyph is
  centred in its slot by its true width.
- **Menu L/R** (`src/menu.cpp` call sites untouched): sizes
  unchanged (0.026); only the aspect changed, through the
  choke point.

Changed files vs `57e7d6ed`: `src/btnicons.cpp`,
`src/btnicons.h`, `src/core.cpp`, `src/menu.cpp`. The
`menu.cpp` edits are two lines in the corner-hint icon pass —
the advance constant and the glyph centre offset live there,
and the fix's own spec requires the hint's bar widening to use
the corrected width; no other menu behaviour is touched.

## Gates

- Incremental (`./build-inc.sh`, 3 units recompiled) and clean
  (`./build.sh`) builds **byte-identical** (`cmp` direct), both
  `2ff54f31…`.
- Fingerprint audit **5/5** + signature audit **PASS** +
  post-checks **PASS** on both runs.
- Manifest vs `57e7d6ed`: the four files above, nothing else.
- Boot self-test census **112 unchanged** (9 + 10 + 93).
- Host suite re-run: **128 passed, 0 failed** — scope note: the
  suite covers the pure DLS functions, not the icon draw path;
  this fix's proof is his photo check below.
- Tests NRO `82d2bda5…` preserved untouched. `TASK_ARREST_PED`
  **0** in source and binary.

## His check, in simple words

Same three spots as last time — welcome page binds, any corner
hint (walk to a duty point), and the menu's L/R at the top.
The buttons should now be round and square as drawn in the
art, not flattened, and the welcome table sits a touch taller.
As before: the PNGs load from `assets/lspdnx/` on the card;
nothing is embedded in the NRO.

## Deliverables

- `lspdnx-2ff54f31.nro` — SHA-256 above, 1,077,248 B.
- `lspdnx-src-2ff54f31.zip` — SHA-256
  `c95b59e9c9fc8d07b8026939fd51356e5ba13e17149d3926188cb509caeb2125`,
  72 entries (entry set identical to the baseline ZIP),
  integrity PASS, contents verified == tree.

Hardware NOT TESTED — this build exists for the photo check
above.
