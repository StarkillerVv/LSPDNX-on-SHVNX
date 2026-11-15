# A/B BOX — LIFETIME + GEOMETRY + DECLINE-RETIRE REPORT

Build: `0209ead839ad85a813cde17fc719dab8988c7aa32e9f77b7a106a177f33dc96e`
(1,167,360 B, ModuleId `f2682774a19edcc9d09e9365234c911ab21105ee`), on
production tip `56fa00e0`. Badge v0.9.4. Scope: `src/callouts.cpp`,
`src/callouts.h`, `src/selftest.cpp` — nothing else (manifest diff vs the
56fa00e0 source ZIP confirms exactly those three files).

His verdict (2026-11-14 15:00, three photos): the A/B box was still not
attached to the dispatch card and not the same size as it, it appeared
over the minimap, and it outlived the card — it should live exactly as
long as the card and decline by default when it disappears. His
amendment (15:10): when declined, the dispatch card should disappear
too, if possible. It is possible; all four items are in this build.

## 1. Lifetime — one shared duration, set at post time

**The value: 17,500 ms**, one constant (`kOfferCardLifetimeMs`) that
both the card and the offer now live by.

Provenance — derived from the build 2699 game source on disk, then set
at post time so the two cannot drift:

- `CGameStream::PostMessageText` (GameStream.cpp) gives a MESSAGETEXT
  post a display time of `(13000 + 25 × body length) × timeMultiplier`
  ms — `GAMESTREAM_SHOWTIME_MESSAGE_TEXT = 13000`,
  `GAMESTREAM_MS_PERCHAR = 25` (GameStream.h). The measured length is
  the composed body after substring insertion, i.e. exactly the string
  this mod builds (`body.len`); the body's `~b~`/`~y~` codes and the
  `~INPUT_*~` token text count as literal characters.
- The plain post native takes no multiplier (defaults to 1.0). The
  **TU variant** (`END_TEXT_COMMAND_THEFEED_POST_MESSAGETEXT_TU`, hash
  `0x450880c8bbf08892`, SDK `natives.h:5685`, registered in the game
  source at the same hash) takes the multiplier. The offer card is now
  posted through it with
  `timeMultiplier = 17500 / (13000 + 25 × bodyLen)`, so the card's
  display duration IS 17,500 ms, and `CalloutStageOffer` sets
  `g_co.offerExpiresAt = now + 17500` from the value the post returns.
  The offer clock and the box (drawn only while the offer stands) read
  that same single expiry. 17,500 sits inside these cards' natural
  range, so the card keeps its familiar feel: his K9 offer's body is
  164 chars (natural 17,100 ms), the earlier Skid Row offer's is 150
  (natural 16,750 ms).
- Fallbacks stay shared, never divergent: if the TU native were
  missing, the plain post is used and the offer reads the natural
  duration from the same formula (`CalloutFeedMessageTextMs`); if
  MESSAGETEXT itself were missing, the plain-ticker fallback posts via
  `Notify()` and the offer reads the ticker formula
  (`10000 + 25 × len`, `GAMESTREAM_SHOWTIME_DEFAULT`). On the shipped
  port both natives are registered (probed at first frame), so the TU
  path is the live one.
- On expiry the shipped refusal runs **exactly as before, only
  sooner** (17.5 s instead of the old flat 30 s): `CalloutDeclineOffer(
  now, true)` — the "expired" log, EV_CALLOUT 8, state to idle, the
  60 s cooldown. The underlying callout is never staged; nothing about
  the refusal semantics changed. Manager force-starts never show an
  offer — untouched. A/B press handling during the window — untouched.
- Known slop, stated plainly: the feed can take up to ~30 settle
  frames (~0.5 s worst case) before a queued card starts showing,
  while the offer clock starts at the post; a short fade and the
  feed's 1000 ms slot linger sit after the display time. Sub-second
  mismatch is inherent to the feed; the ~12.5 s mismatch from the old
  30 s window is gone. Both clocks run on game time (frozen in pause,
  feed included).

## 2. Geometry — the box rect is computed from the composed card

`CalloutOfferBoxRect(subtitle, callLine, zoneLine, detail)` — a pure
function of the rendered lines the mod itself composes (no `~` codes,
no tokens) — runs at stage time; the rect is stored in the offer state
and the per-frame draw only reads it. The fixed constants of build
846b70a2 are gone.

Model: greedy word wrap at 30 chars per line; width
`0.149 + 0.0035 × (longest segment − 27)`, clamped [0.130, 0.160];
left 0.066; box top `0.750 + 0.016 × (wrapped body lines − 4)`, where
the body-line count is wrapped(Call) + wrapped(zone) + wrapped(detail)
+ 1 for the response line's slot. Box height unchanged (0.031).

Measured card rects (his photos; the box's own known rect as the
in-photo ruler; phone photos are angled, so read the ranges as
±~0.005):

| case | left | width | card top | card bottom |
|---|---|---|---|---|
| A — 1000138052, RP 1 line | 0.066 | 0.149 | ≈0.630–0.633 | ≈0.747–0.750 |
| B — 1000138076, RP 2 lines | ≈0.067 | 0.143 | ≈0.637 | ≈0.751 |
| B — 1000138077, RP 2 lines | ≈0.064 | 0.148 | ≈0.637 | ≈0.751 |

Model output vs measurement: case A → x 0.066, w 0.149, box top 0.750
(exact on all three anchors). Case B → x 0.066, w 0.1455 (measured
0.143–0.148 ✓), box top 0.766. The wrap width (30) is bracketed by the
photos: case A's 27-char Call line stood whole; case B's 41-char
detail broke after a 26-char segment because the next word would have
reached 34 — the limit sits in [27, 33]. Per-line height 0.016 is the
photos' text-row pitch (measured 0.014–0.020).

Two notes the photos forced:

- **The response line does not visibly render in the card** in either
  photo set — the visible rows are title / subtitle / Call / zone /
  RP line(s) only. It is therefore counted as a line slot in the
  bottom law (it is a line of the composed body the feed lays out)
  but never as a width candidate; both captures' widths are explained
  by the visible lines alone.
- **Minimap clearance — the two-line case cannot have both.** The
  minimap top is nominally 0.789 in this tree's draw family, and the
  photos' visible map surface reads 0.771–0.785. Case A's box bottom
  is 0.781: clear of the nominal top, inside the photo band's upper
  edge — marginal. Case B's box bottom is **0.797**: past the nominal
  top and past the whole photo-measured band. Staying flush under a
  two-line card and clearing the minimap are mutually exclusive at
  these measurements; the box stays flush (detaching it was the
  original defect) and the overlap in the two-line case is disclosed
  here, not hidden. The choice between flush-with-overlap and any
  other trade is his.

## 3. Decline retires the card (the amendment)

- **Handle source:** the mode-0 post's own return value — both the TU
  and plain MESSAGETEXT posts return the feed item's script ID (the
  same ID space the ticker posts return). `CalloutPostCard` captures
  it when mode 0 posts.
- **Where stored:** `g_co.offerCardHandle` + `g_co.offerCardPosted`
  in the offer state — the same handle + posted-flag discipline as
  the single-instance feed helpers (`NotifyDoor` / `NotifyStage` /
  `NotifyMute` in core.cpp, which retire via
  `HUD::THEFEED_REMOVE_ITEM`, hash `0x35a0954fc4dc4cad`, since
  October). The remove native is probed at first frame with the other
  callout natives.
- **Decline-frame sequence:** B press → `CalloutDeclineOffer(now,
  false)` → first act: `CalloutRetireOfferCard(true)` calls
  `THEFEED_REMOVE_ITEM(handle)` (the feed marks a showing item
  ready-to-remove; a queued one goes to cleanup) and clears the
  stored handle → the shipped refusal body runs (state to idle,
  EV_CALLOUT 8, 60 s cooldown). The box is drawn only while the state
  is the offer state, so card, box and offer all vanish in the same
  frame. On natural expiry the same funnel runs the same blind
  removal — per the game source it is a no-op against an item that
  already left the feed, so nothing stale can be hit; the handle is
  cleared on every exit path regardless.
- **Accept — reported, not changed:** `CalloutAccept` never retired
  the card, and it still doesn't: after an accept the card lives out
  its display duration (now the shared 17.5 s) exactly as shipped.
  The only accept-side change is bookkeeping — the stored handle is
  dropped (without a removal call) so it can never be removed stale
  against a later offer. The off-duty withdrawal does the same.
- **Fallback caveat:** on the plain-ticker fallback path no handle
  exists (`Notify()` discards it), so a decline there ends the offer
  and the box but cannot retire the ticker card early; it still dies
  at the shared expiry. That path is not live on the shipped port
  (both card natives are registered).

## 4. Pins and gates

- Self-test: both photo cases' rects, the two duration formulas, and
  the multiplier identity (× the K9 body's natural 17,100 ms = 17,500)
  are pinned inside the existing firearm-traits Check2 in
  selftest.cpp. **Census 116, delta 0** — the clauses were folded into
  an existing Check2 call site, per the census rule.
- Base `56fa00e0` clean-built and reproduced byte-for-byte before any
  edit. Fingerprint 5/5, signature audit PASS, post-checks PASS,
  clean == incremental byte-identical. Rebuild from the delivered
  source ZIP reproduces the delivered NRO byte-for-byte.
- Host suite: **162 passed, 0 failed** — stated plainly: the suite
  covers the pure DLS decision functions only; this build's seams are
  pinned by the in-NRO boot self-test (census 116) and proven by the
  hardware rows below.

## 5. Deliverables

- NRO: `lspdnx-0209ead8.nro` — 1,167,360 B,
  SHA-256 `0209ead839ad85a813cde17fc719dab8988c7aa32e9f77b7a106a177f33dc96e`.
  **Size note:** 1,167,360 B is a new size in this line (the previous
  tip's 1,163,264 B was a two-way collision) — verify by SHA-256
  before booting, as always.
- Source ZIP: `lspdnx-src-0209ead8.zip` — 980,972 B,
  SHA-256 `4b7ad2b0bd260ff6be5f438660fdc79a75e28df4a34907a3929d7245b6c304c5`;
  76 entries, manifest diff vs the 56fa00e0 ZIP = exactly
  `src/callouts.cpp`, `src/callouts.h`, `src/selftest.cpp`.

## 6. Hardware rows

- (a) Trigger an offer — the A/B box sits flush under the dispatch
  card, same width as the card, no gap — check it on a short-RP
  callout AND on a long one whose RP line wraps to two lines (the
  K9 Backup Required shape from his photos).
- (b) Don't press anything — box and card vanish together at ~17.5 s
  and the call counts as declined: no lingering strip over the
  minimap, no phantom offer afterwards.
- (c) Press B on an offer — the dispatch card disappears immediately,
  in the same moment as the box, not seconds later.
