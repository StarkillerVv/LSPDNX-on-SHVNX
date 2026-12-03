# A/B BOX — LIFT CLEAR OF THE MINIMAP REPORT

Build: `ee5d24309199f444de2df4564d10bdce2cadb33dd54352907e2b00c4d10daef7`
(1,224,704 B, ModuleId `fa373bad7bd8ddbcfeaad6826e779581126755ca`), on
production tip `1f207b29`. Badge v0.9.5. Scope: `src/callouts.cpp`,
`src/callouts.h`, `src/selftest.cpp` — nothing else (manifest diff vs the
1f207b29 source ZIP confirms exactly those three files).

**Size note:** 1,224,704 B is the same size as base `1f207b29` — a
two-way collision; verify by SHA-256 before booting, as always.

His pick (2026-11-15 11:47, option A on the overlap question): lift the
Accept/Decline box clear of the minimap. His refinement in the same
message: "And same larger as dispatch card. And no gap between dispatch
card." Read plainly: the box is the same width as the dispatch card,
and there is no gap between the card and the box.

## 1. The card cannot be raised — what was built instead

The dispatch card is a game-rendered feed notification (posted via
`END_TEXT_COMMAND_THEFEED_POST_MESSAGETEXT_TU`); the mod has no lever
to move it. Checked before building:

- The SDK exposes no feed-position native. The full `THEFEED_*` list
  (`ScriptHookV-NX/include/natives.h:5541-5667`) is show/hide/pause/
  flush, background colour, RGBA, flash, vibrate, freeze, and remove —
  nothing takes a position.
- `THEFEED_SET_SNAP_FEED_ITEM_POSITIONS` is not a position control:
  in the build 2699 source (`GameStream.cpp:115, 2077, 2695, 2965`) the
  flag only decides whether a newly shown item snaps into place
  (`SNAP_NEXT_FEED_ITEM_INTO_POSITION` on the scaleform movie) instead
  of animating in. The scaleform movie positions the items; the C++
  side only manages the post list, timing, and that animation flag.

So the literal "raise the card and the box together" is not
implementable as written. What is built achieves the same visible
result: the box slides up over the card's bottom strip, so card and
box read as one unit — same width, no gap, bottom clear of the
minimap. The difference between "the card moved" and "the box slid up
over the card" is invisible to him, because the strip the box covers
carries no visible card content (below).

## 2. Geometry — the lift clamp

`CalloutOfferBoxRect` still computes the flush rect first (top =
`0.750 + 0.016 × (bodyLines − 4)`, width from the longest rendered
line, left 0.066), then clamps the bottom:

- Box bottom is clamped to **0.768** — 0.003 above the highest
  measured minimap top (0.771; the photo band is 0.771–0.789, nominal
  0.789 in this tree's draw family).
- The box height is now one shared constant, `kOfferBoxHeight =
  0.031f` (`src/callouts.h`), used by the rect clamp and by
  `CalloutDrawOfferPrompt` alike (verified in float32: the old draw
  expression `0.006f + 0.025f` equals the literal `0.031f`, so the
  draw is byte-identical in behaviour). The rect and the panel can
  never drift apart again.

Result, both photo cases (float32-verified):

| case | flush top | flush bottom | lifted top | lifted bottom |
|---|---|---|---|---|
| A — 1-line RP (Suspicious Parked Car) | 0.750 | 0.781 | **0.737** | **0.768** |
| B — 2-line RP (K9 Backup Required) | 0.766 | 0.797 | **0.737** | **0.768** |

The clamp fires for every real composition (the shortest flush bottom
is 0.781 > 0.768), so any longer composition (a three-line RP, if one
ever stages) lifts further by the same rule instead of needing a new
constant.

Three requirements, checked against the measurements:

- **Bottom clears the minimap:** 0.768 < 0.771 in both cases.
- **Same width as the dispatch card:** unchanged from the 0209ead8
  model — the box width is computed from the same lines the feed
  sizes the card from (case A 0.149 vs card 0.149; case B 0.1455 vs
  card 0.143–0.148). No width change was needed; the width formula
  already reproduces the card.
- **No gap:** the lifted box top (0.737) sits 0.013–0.014 *inside* the
  card's bottom edge (card bottom ≈0.750 / ≈0.751). The box overlaps
  the card rather than abutting it — attached by overlap, no gap.
  The overlapped strip is the response line's slot, which carries no
  visible text in either photo set (the visible rows are title /
  subtitle / Call / zone / RP line(s) only), so the box covers no
  visible card content. The box panel is opaque, so the seam reads as
  one continuous unit.

## 3. What did NOT change

- Lifetime: the shared 17.5 s expiry (`kOfferCardLifetimeMs`) is
  untouched — card, box and offer still die together.
- Decline still retires the card in the same frame (the
  `THEFEED_REMOVE_ITEM` funnel); accept still leaves the card to live
  out the 17.5 s; expiry still counts as declined by default.
- Card content, the A/B press handling, the 5-tone cycle, the L3
  hold, the locker, the welcome screen, the heartbeat/watchdog
  instrumentation from `1f207b29`, and the v0.9.5 badge are all
  untouched. No game logic, input, DLS, custody, callout, backup, or
  menu behaviour changed anywhere.

## 4. Pins and gates

- Self-test: both photo cases' lifted tops are pinned inside the
  existing A/B Check2 call site (0.7355–0.7385), and the clearance
  requirement itself is pinned directly — `top + kOfferBoxHeight <
  0.771f` for each case — not just implied by the top range.
  **Census 129, delta 0** — the clauses were folded into an existing
  Check2 call site, per the census rule.
- Base `1f207b29` clean-built and reproduced byte-for-byte before any
  edit. Fingerprint 5/5, signature audit PASS, post-checks PASS,
  clean == incremental byte-identical (same SHA-256 `ee5d2430…`).
  Rebuild from the delivered source ZIP reproduces the delivered NRO
  byte-for-byte.
- Host suite: **182 passed, 0 failed** — stated plainly: the suite
  covers the pure DLS decision functions only; this build's seams are
  pinned by the in-NRO boot self-test (census 129) and proven by the
  hardware rows below.

## 5. Deliverables

- NRO: `lspdnx-ee5d2430.nro` — 1,224,704 B,
  SHA-256 `ee5d24309199f444de2df4564d10bdce2cadb33dd54352907e2b00c4d10daef7`.
- Source ZIP: `lspdnx-src-ee5d2430.zip` — SHA-256
  `49f0029a99f8af8c9f814269fa8d8617e8ed04984d823368acb1c1ba33c6f7bb`;
  76 entries, manifest diff vs the 1f207b29 ZIP = exactly
  `src/callouts.cpp`, `src/callouts.h`, `src/selftest.cpp`.

## 6. Hardware rows

- (a) Trigger a two-line-RP callout offer (the K9 Backup Required
  shape) — screenshot: the A/B box sits fully above the minimap, no
  part of it overlapping the map; same width as the dispatch card;
  no gap between card and box — one unit.
- (b) Same check on a one-line-RP callout (the Neighbor Harassment
  shape from his 2026-11-15 photo): box clear of the minimap, same
  width, no gap.
- (c) Press A — the scene starts as before, the card lives out its
  17.5 s. Press B on a fresh offer — the card and the box vanish in
  the same frame, as before. No change to either behaviour beyond
  the box's position.
