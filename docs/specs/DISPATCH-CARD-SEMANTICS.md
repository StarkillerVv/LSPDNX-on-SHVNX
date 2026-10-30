# Dispatch card — feed-post background-colour semantics (desk pass, 2026-10-29)

**Desk pass only — read-only on every tree.** Game side: the build 2699 source at
`~/workspace/gtav-source/GTAV Source/src/dev_ng/` (all game citations below are
relative to that root). LSPDNX side: `~/workspace/LSPDNX-on-SHVNX/src/`, read for
`CalloutPostCard`'s exact call sequence only. Question: can the callout offer
card's background be made dark blue, content untouched, via
`THEFEED_SET_BACKGROUND_COLOR_FOR_NEXT_POST` — and if so, exactly how?

---

## BUILD-READY VERDICT

**Yes — the change is supported, on the exact path the offer card uses.**

- **Pass index `63` = `HUD_COLOUR_MENU_BLUE_EXTRA_DARK`** — the darkest blue in
  the game's `eHUD_COLOURS` table (game/frontend/hud_colour.h:20 ff.; the only
  blue whose name carries "EXTRA DARK"; ranked list in §1). RGBA is *not* in the
  source tree — the values live in the shipped data file
  `common:/DATA/UI/HUDCOLOR.DAT` and are resolved by Scaleform from the index
  at render time, so the build needs only the index. Runner-up if 63 reads too
  near-black on hardware: `11` = `HUD_COLOUR_BLUEDARK`.
- **Placement:** one call, `HUD::THEFEED_SET_BACKGROUND_COLOR_FOR_NEXT_POST(63)`,
  placed in `CalloutPostCard` (src/callouts.cpp) **immediately before the
  `if (g_co.hasMsgText)` branch at callouts.cpp:621** — i.e. before
  `BEGIN_TEXT_COMMAND_THEFEED_POST`, outside/before the branch so both card
  forms consume it (the MESSAGETEXT card and the flattened `Notify()` ticker
  fallback). Nothing else in the sequence changes. Probe-gate the call on the
  native's availability (hash `0xa5d2a61128a52bee`), the tree's standing
  first-use pattern (cf. `kHashThefeedRemoveItem`, core.cpp).
- **Lifetime:** one-shot — the value is parked on the game stream and consumed
  by the *next* post allocated after the call, then reset; it never persists
  to a second post.
- **Caveat (the only one that can change behaviour beyond the background):**
  the parked value is consumed by the next post of *any* kind. Inside
  `CalloutPostCard` the set and the post are straight-line code in one
  function call, so no other LSPDNX post can intervene — the leak is not a
  practical risk there. The single residual edge: if the card's own post is
  refused *before* allocation (the feed/message-text gate at
  game/frontend/GameStream.cpp:815 — feed disabled or the phone-feed
  preference off), the parked colour survives and would land, once, on
  whatever post comes next. Allocation-level failures do **not** leak (the
  allocator clears the flag itself, §3).

---

## 1. What the command does, and what the colour int means

**The command.** `CommandTheFeedSetBackgroundColorForNextPost(s32 color)`
(game/script/commands_hud.cpp:299–302) does exactly one thing:

```cpp
CGameStreamMgr::GetGameStream()->SetNextPostBackgroundColor( static_cast<eHUD_COLOURS>(color) );
```

Registered `SCR_REGISTER_SECURE` at commands_hud.cpp:7930 with hash
`0xa5d2a61128a52bee`. One correction to the premise this pass was given: there
is **no `CScriptTextConstruction::SetBackgroundColorForNextPost`** — the
construction layer (BEGIN/END text commands) never sees the value. It is
parked directly on `CGameStream`:

```cpp
void CGameStream::SetNextPostBackgroundColor( eHUD_COLOURS color )   // GameStream.cpp:2604-2608
{
    m_bSetFeedBackgroundColor = true;
    m_bgColor = color;
}
```

(`m_bgColor` is documented in game/frontend/GameStream.h:627–629: "This value
is sent to Scaleform through SET_NEXT_FEED_POST_BACKGROUND_COLOR after
SetBackgroundColorForNextPost() is called", with the pending flag
`m_bSetFeedBackgroundColor` at GameStream.h:638.)

**Consumption.** Every feed post, of every type, is allocated through
`CGameStream::AllocPost`, which calls `SetPostChangeBgColor(&m_PostList[i])`
(GameStream.cpp:2967). That function (GameStream.cpp:2154–2162) is the whole
mechanism:

```cpp
void CGameStream::SetPostChangeBgColor( gstPost* post )
{
    if ( m_bSetFeedBackgroundColor )
    {
        post->m_bChangeBgColor = true;
        post->m_eBgColor = m_bgColor;
        m_bSetFeedBackgroundColor = false;      // <- the one-shot reset
    }
}
```

At render, `CGameStream::PostToScaleform` (the SET method) emits the colour
to Scaleform immediately before the post's own component, and only for a post
carrying the flag (GameStream.cpp:2082–2089):

```cpp
if ( Post->m_bChangeBgColor )
    if (BeginMethod(MovieId, …, "SET_NEXT_FEED_POST_BACKGROUND_COLOR"))
        { AddParamInt( Post->m_eBgColor ); EndMethod(); }
```

A post that is not coloured defaults to `m_bChangeBgColor = false` /
`m_eBgColor = HUD_COLOUR_INGAME_BG` (gstPost reset, GameStream.h:340–341).

**What the int means.** It is an **index into the `eHUD_COLOURS` enum** — not
RGBA, not a raw value. The enum is defined at game/frontend/hud_colour.h:20
(`HUD_COLOUR_PURE_WHITE = 0`, sequential thereafter,
`HUD_COLOUR_MAX_COLOURS = 235`) and mirrored for scripts at
game/script_headers/hud_colours.sch (same order, `PURE_WHITE = 0`). I diffed
the two enumerations programmatically: **every shared name has the identical
value in both** — the only differences are aliases (`.sch` STAR/STARLIGHT/
STARDARK at 25–27 where `.h` has RADAR_HEALTH/RADAR_ARMOUR/RADAR_DAMAGE, and
CS/CS_DARK at 218–219 where `.h` has CHALLENGE_SERIES/_DARK). So an index
means the same colour on both sides of the script boundary.

How an index resolves to RGBA: natively, `CHudColour::GetRGBA` reads a table
loaded by `CHudColour::SetValuesFromDataFile()` from the shipped data file
**`common:/DATA/UI/HUDCOLOR.DAT`** (game/frontend/hud_colour.cpp:35–137, the
open at :58) — that file is game data and is **not in this source tree**, so
exact RGBA values cannot be quoted from source. For the feed path it doesn't
matter: the C++ side never resolves the colour; it passes the **index itself**
to Scaleform (`AddParamInt(Post->m_eBgColor)` above), and the frontend
resolves it. The build therefore needs the index, not the RGBA.

**The blues in the table, darkest first.** Ranking basis, stated honestly:
the enum's own names/designations — with RGBA in a data file outside the
tree, name semantics are the only in-tree darkness evidence, and for the top
entry they are unambiguous ("EXTRA DARK" is a superlative no other blue
carries).

| Rank | Index | Name | Note |
|---|---|---|---|
| 1 | **63** | **HUD_COLOUR_MENU_BLUE_EXTRA_DARK** | menu-background family; the darkest blue available — **use this one** |
| 2 | 11 | HUD_COLOUR_BLUEDARK | the base palette's dark blue; runner-up |
| 3 | 61 | HUD_COLOUR_MENU_BLUE | the standard menu blue |
| 4 | 9 | HUD_COLOUR_BLUE | base blue |
| 5 | 10 | HUD_COLOUR_BLUELIGHT | lightest of the named blues |

Other blue-named entries are brand/special-purpose, not background
candidates: NORTH_BLUE 134, PLATFORM_BLUE 136, FACEBOOK_BLUE 139,
NORTH_BLUE_OFFICIAL 164, HB_BLUE 178, DEGEN_BLUE 212. For reference, the
default background every uncoloured post carries is **HUD_COLOUR_INGAME_BG =
140** (GameStream.h:341) — that is what index 63 would replace on this one
card.

**Shipped-script precedent.** The mechanism is used by the game's own
scripts exactly as a decoupled "next post" setter:
script/dev_ng/multiplayer/include/public/net_mission_joblist.sch calls
`THEFEED_SET_BACKGROUND_COLOR_FOR_NEXT_POST(HUD_COLOUR_HEIST_BACKGROUND /
HUD_COLOUR_LOW_FLOW / HUD_COLOUR_HDARK / HUD_COLOUR_ADVERSARY)` (lines 1351–
1377) from a standalone proc that runs *before* the invite post is built
elsewhere — confirming the value is designed to be parked ahead of a post,
not woven into its construction.

## 2. Path coverage — does it reach the offer card's ender?

**The card's exact sequence today** (src/callouts.cpp:588–636,
`CalloutPostCard`): the offer (mode 0) composes the body (blue `Call:` line,
yellow zone/Code line, RP detail line, token keybind line), then, gated on
`g_co.hasMsgText` (the availability probe of the MESSAGETEXT native's hash
`0x3b81b9627e7885cf`, callouts.cpp:535, latched at :564):

```cpp
HUD::BEGIN_TEXT_COMMAND_THEFEED_POST("STRING");                       // :622
HUD::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(body.buf);              // :623
HUD::END_TEXT_COMMAND_THEFEED_POST_MESSAGETEXT(                       // :628-630
    "CHAR_CALL911", "CHAR_CALL911", false, 4, "DISPATCH", CalloutDeptLine());
```

If the probe failed, the else branch posts the same content flattened
through `Notify()` (src/core.cpp, `END_TEXT_COMMAND_THEFEED_POST_TICKER`).

**Trace of the MESSAGETEXT path.** `CommandEndTheFeedPostMessageText`
(commands_hud.cpp:358–361) → `CScriptTextConstruction::
EndTheFeedPostMessageText` (game/script/script_text_construction.cpp:177–
201) → `CGameStream::PostMessageText` (GameStream.cpp:812), which allocates
via `AllocPost(GAMESTREAM_TYPE_MESSAGE_TEXT, …)` (GameStream.cpp:823) →
`SetPostChangeBgColor` (GameStream.cpp:2967). **The background colour is
consumed on exactly this path.** The offer card is in the covered family.

**The ticker path is covered identically** (this matters for §3/§4):
`CommandEndTheFeedPostTicker` (commands_hud.cpp:383–386) →
`CScriptTextConstruction::EndTheFeedPostTicker`
(script_text_construction.cpp:207–224) → `CGameStream::PostTicker`
(GameStream.cpp:924) → `AllocPost(GAMESTREAM_TYPE_TICKER, …)`
(GameStream.cpp:929) → same consumption. `END_…_TICKER_WITH_TOKENS`
(commands_hud.cpp:404–407) is the same ender with `bHasTokens = true` —
same path, same coverage. So the flattened fallback card would be coloured
too (hence the verdict's placement before the branch), and so would any
other post — see the leak discussion.

## 3. Lifetime — one-shot, and the leak question

**One-shot.** The pending flag is cleared at the moment of consumption
(GameStream.cpp:2160, quoted in §1). Nothing re-arms it; a second post in
the same frame, or any later post, gets the default `HUD_COLOUR_INGAME_BG`
unless the setter is called again. There is no persistence and no per-post
memory beyond the post's own `m_eBgColor`.

**Failure paths.** If `AllocPost` itself refuses, it clears the flag on
both of its failure exits — stream inactive / video-editor pause cap
(GameStream.cpp:2950) and no free post slot (GameStream.cpp:2998) — so a
colour set for a post that fails *at allocation* does **not** leak. The one
hole is a post function that returns *before* reaching `AllocPost`:
`PostMessageText` early-outs at GameStream.cpp:815 when the stream is
globally disabled, the message-text type is disabled, or the phone-feed
preference (`PREF_FEED_PHONE`) is off — in that case the flag stays parked
and the *next successful post of any type* inherits the colour, once.

**Does the colour leak onto an unrelated post in LSPDNX's real call
order?** For `CalloutPostCard` specifically: **no practical risk.** The set
and the post are straight-line statements inside one function invocation in
one tick; no other LSPDNX system runs between them, and LSPDNX's other feed
posters (the `Notify()` tickers in core.cpp, the door/stage/mute feed lines,
the tools capture card at tools.cpp:737–740) all post at their own call
sites, never inside this one. CalloutPostCard is also only called at offer
time (`CalloutStageOffer`, callouts.cpp:867) and at Code-4 conclusion for
the same card family, so a set call added there fires only when a card is
actually being posted. The §3 hole above (preference-gated early-out) is
the only residual: worst case, one unrelated post renders dark blue once,
and the card itself missed its colour that time because its post never
happened.

## 4. Interactions

- **Ticker closer / WITH_TOKENS:** same allocator, same consumption (§2).
  No special interaction — which cuts both ways: it is why the fallback
  card is covered, and why a *stranded* parked value (§3) would land on a
  ticker as readily as on a message-text post.
- **THEFEED_REMOVE_ITEM:** no interaction. Removal
  (`CGameStream::RemoveItem`, GameStream.cpp:494–515) only transitions an
  already-allocated post toward cleanup; it neither reads nor clears the
  parked flag, and a coloured post, once allocated, keeps its own
  `m_eBgColor` whether or not it is later removed. LSPDNX's door/stage/mute
  handles behave exactly as today.
- **MESSAGETEXT icon / text-colour parameters:** independent.
  `PostMessageText` builds an 11-parameter post (GameStream.cpp:838–847):
  message, TXD, TXN, IsImportant, **Icon (param 4)**, character name,
  subtitle, crew tag, Icon2, trim flag, **name colour (param 10,
  `iNameColor`)**. The background mechanism writes only the gstPost fields
  `m_bChangeBgColor` / `m_eBgColor` (GameStream.h:277–278) — it touches
  neither the CHAR_CALL911 icon, nor the title/subtitle, nor the name
  colour, nor the body's inline `~b~`/`~y~` text colours. The card's
  content and layout are untouched by construction.
- **IsImportant parameters:** a separate mechanism (`SetPostImportantParams`
  — RGBA flash/vibrate copied only when a post is marked important). The
  card passes `IsImportant = false`; no interaction.
- **Second post in the same frame / stacking:** the setter allocates
  nothing and increments nothing (the sequence counter moves in
  `AllocPost`, GameStream.cpp:~2978). A set call is **not** a post for the
  stacking rule: it cannot retire, stack, or displace any standing feed
  item. The coloured post itself is an ordinary post in every respect
  (allocation, show time from message length at GameStream.cpp:822,
  stacking, expiry) — the background is the *only* difference, applied at
  first render via the SET method (§1). Feed lifetime and stacking
  behaviour are unchanged.

## 5. FREEZE_NEXT_POST — OUT OF SCOPE (follow-up lever only, NOT in the coming build)

`CommandTheFeedFreezeNextPost` (commands_hud.cpp:324–327) →
`CGameStream::FreezeNextPost()` (GameStream.cpp:2588–2590) sets
`m_bFreezeNextPost`; the next `AllocPost` stamps that post frozen and
resets the flag (GameStream.cpp:2962–2963) — the same one-shot pattern as
the background colour. A frozen post is exempt from queue-flush removal
(GameStream.cpp:472), its expiry alarm is skipped while showing
(GameStream.cpp:792–794), and it may render even while the stream is paused
(`CanShowPost`, GameStream.cpp:2937–2940). Only
`THEFEED_CLEAR_FROZEN_POST` unfreezes (all frozen posts at once).

For the offer card this would mean pinning the card on screen past its
30-second offer window until explicitly cleared — while LSPDNX's offer
state expires on its own clock, leaving a stale, unanswerable card
standing. It is also global-next-post scoped, so a mistimed call could
freeze an unrelated post instead. **Verdict on the lever: a bad idea for
this card; recorded here only so the option is priced. Not recommended,
not in scope.**

## 6. SDK side and LSPDNX's current use of the family

**SDK declaration** (~/workspace/ScriptHookV-NX/include/natives.h:5637–5639),
exactly one parameter, matching the game command:

```cpp
inline void THEFEED_SET_BACKGROUND_COLOR_FOR_NEXT_POST(int32_t color) {
    ScriptHook::invoke<void>(0xa5d2a61128a52beeULL, color);
}
```

Neighbours: `THEFEED_FREEZE_NEXT_POST()` at natives.h:5652–5654 (hash
`0xa3a13cfc0759da78`) and `END_TEXT_COMMAND_THEFEED_POST_TICKER_WITH_TOKENS
(bool, bool)` at natives.h:5700–5702 (hash `0x0b47c28802142e86`) — all three
SECURE-registered in the game (commands_hud.cpp:7930, :7936, :7953) and
marked registered=true in the host index (per main chat's verification).
The dev_ng script declaration types the parameter as the enum:
`NATIVE PROC THEFEED_SET_BACKGROUND_COLOR_FOR_NEXT_POST(HUD_COLOURS color)`
(game/script_headers/commands_hud.sch:2169) — so per the tree's
enum-not-int discipline, the build should pass the named index's value with
a comment naming `HUD_COLOUR_MENU_BLUE_EXTRA_DARK`, not a bare unexplained
63.

**LSPDNX's tree today** (grep of `THEFEED` over src/, verified for this
pass): the tree uses only `BEGIN_TEXT_COMMAND_THEFEED_POST`,
`END_TEXT_COMMAND_THEFEED_POST_MESSAGETEXT` (callouts.cpp:628,
tools.cpp:739), `END_TEXT_COMMAND_THEFEED_POST_TICKER` (core.cpp,
dls_mem.cpp:3320) and `THEFEED_REMOVE_ITEM` (core.cpp, dls_mem.cpp:3316),
plus the remove-item probe pattern. **Zero** uses or declarations of
`THEFEED_SET_BACKGROUND_COLOR_FOR_NEXT_POST`, `THEFEED_FREEZE_NEXT_POST`,
or `END_TEXT_COMMAND_THEFEED_POST_TICKER_WITH_TOKENS` — the coming build is
the family's first use, and the SDK wrapper already exists, so no new
declaration work is needed beyond the probe gate.

---

## Closing statement

This was a desk pass only: no code, no builds, no edits to any tree; the
only write is this file. The semantics **do** support the requested change:
index **63** (`HUD_COLOUR_MENU_BLUE_EXTRA_DARK`), one call immediately
before the `g_co.hasMsgText` branch in `CalloutPostCard`, one-shot, content
and lifetime untouched. The two honest unknowns are data-side, not
mechanism-side: the exact RGBA of index 63 lives in the shipped
`HUDCOLOR.DAT` (outside this source tree), so "darkest blue" rests on the
enum's own naming — if 63 proves too near-black on the Switch's screen,
index 11 (`HUD_COLOUR_BLUEDARK`) is the one-line fallback; and the
preference-gated early-out in §3 is a source-level reading, with the
practical exposure for this call site assessed as nil-to-one-post.
