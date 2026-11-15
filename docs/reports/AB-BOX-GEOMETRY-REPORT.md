# A/B BOX GEOMETRY — card-matched width, flush top (2026-11-14)

Candidate: `846b70a27241e216f8c51f1928c2ac34c120657f360c7c10d2e961a8486db06a`
(1,122,304 B, ModuleId `37c517ea8e20f698c5f7da8bb4594e00042948ee`, badge v0.9.4),
stacked on `f43b0edd981b0ce5a06e0093e9355f4273a28fe3322f343599f703d354647cc2`
(reproduced byte-for-byte from the untouched tree before editing).

⚠ **SIZE COLLISION:** 1,122,304 B is now a THREE-WAY collision —
`019a2242` (callout build), `f43b0edd` (phone/prompts build) and this
candidate `846b70a2` all share the size. Identity is the SHA-256 only;
verify before SD copy.

## His verdict that ordered this build

Photo `1000138052` (dispatch card "Suspicious Parked Car / Skid Row -
Code 2" with the new A/B box beneath it): the glyphs and colours
landed — A green Accept, B red Decline — but the box "should be same
larger as dispatch card and no gap between": (1) the box must be the
SAME WIDTH as the dispatch card (it rendered wider, extending past
the card's right edge), and (2) NO GAP (its top edge floated below
the card's bottom edge, over the minimap).

## Source pass

The box (`CalloutDrawOfferPrompt`, callouts.cpp) drew with the
dispatch family's geometry: left 0.068, width 0.238, one row band
tall (0.006 + 0.025), bottom edge pinned to the minimap top 0.789 —
so top = 0.758. Those numbers were the feed/minimap *family's*, not
the card's.

The card is the TheFeed ticker (`CalloutPostCard` mode 0 via
`END_TEXT_COMMAND_THEFEED_POST_MESSAGETEXT`): game-rendered, so its
rect is the feed's layout, not ours, and its width follows its
longest line. It cannot be derived statically — the feed's per-line
fonts/scales live in the game's scaleform, not in the tree. Per the
brief, the geometry is therefore photo-derived.

## Photo measurement (his capture is the ruler)

Measured on photo `1000138052` (grounded bboxes, 0–1000 photo
units): card x 225→515, y 403→488; first-cut box x 228→690,
y 494→516. The box's own rect is known exactly in draw coordinates
(left 0.068, right 0.306, top 0.758, bottom 0.789), so it serves as
the in-photo ruler for both axes:

- x: 462 photo units = 0.238 draw → card left = **0.066**,
  card right = 0.216, card width = **0.149**.
- y: 22 photo units = 0.031 draw → card bottom = **0.750**
  (the first-cut gap was 0.758 − 0.750 = 0.008).

Cross-check: the same y ruler puts the minimap top at 0.791, vs the
0.789 this draw family already used — agreement within 0.002.

## The fix (callouts.cpp only)

`CalloutDrawOfferPrompt` now reads three named constants in one
place, commented as photo-tuned:

- `kOfferCardX = 0.066f` — the card's left edge (box left == card left).
- `kOfferCardW = 0.149f` — the card's width (box width == card width).
- `kOfferCardBottom = 0.750f` — the card's bottom edge, used as the
  box's TOP edge: flush, zero gap.

Everything else is untouched: the row band height (0.031), the
content layout (A glyph + "Accept" green 90,220,90 / B glyph +
"Decline" red 235,70,60, btnicons surface 40, text fallback), the
per-frame `kCoOffer` lifetime keying, and the card itself. Content
budget re-checked at the new width: the row's content spans ≈0.130
(the photo's own content ends at ≈0.198 < card right 0.216), so
nothing is clipped by the narrower box.

The box's bottom edge now ends at 0.750 + 0.031 = **0.781**, which
is 0.008 ABOVE the minimap top (0.789): the flush position moves the
box up off the minimap — it adds no minimap coverage at all (the
first cut's bottom edge sat exactly on the minimap top).

Named variance, stated plainly: the feed sizes the card to its
longest line. The photo card is the LSPD card (subtitle "LOS SANTOS
POLICE DEPT."); the LSSD/SAHP subtitles are 2–3 characters longer
and a long call name can be the widest line, so those cards can
render a touch wider than `kOfferCardW`. The constants are the
one-line retune if a future photo says so.

## Gates

- Base reproduced byte-for-byte first: `f43b0edd…` ✓
- Fingerprint 5/5 · signature PASS · post-checks PASS (clean + incremental)
- Clean == incremental **byte-identical** (both `846b70a2…`; incremental
  compiled exactly 1 unit: callouts.cpp)
- Host suite **162 passed, 0 failed** (no delta — the DLS pure-function
  surface is untouched, as expected for a draw-geometry change)
- Boot self-test census **115** (unchanged — no batteries touched)
- Manifest diff vs the f43b0edd source ZIP: identical 76-entry set;
  full extraction diff = exactly **one file: `src/callouts.cpp`**

## Hardware row

Trigger a callout offer: the A/B box is exactly the dispatch card's
width, its left edge aligned with the card's left edge, and its top
edge touching the card's bottom edge with no gap; the A/B glyphs,
the green/red colours, and the box's life (present exactly while the
offer stands) are unchanged.
