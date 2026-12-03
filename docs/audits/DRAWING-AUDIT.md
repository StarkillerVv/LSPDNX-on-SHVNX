# DRAWING AUDIT — LSPDNX (frozen source `e5793349`)

Read-only census. No tree edits, no builds. Basis: `~/workspace/lspdnx-src-e5793349.zip`
(extracted read-only to `~/workspace/audit-src-e5793349/`). The live tree
`~/workspace/lspdnx-rewrite` held a probe build in progress and was not touched.

**Why this exists:** the game crashes on the `[RAGE] RenderThread` with the CR-03
signature (PC game+0x22e9be4, LR +0x2316e74, Data Abort 0x11d, X3=1) — a game-side
defect in the draw-list recording (`rage::sga::CommandBufferNVN`) where a draw-list
item carries a bad pointer. October 2026 proved the mod's per-frame panel draws are
the trigger (5 crashes with radar draws on, 1 clean heavy run with draws off).
StarkillerVv's ruling: the draw load is EVERY system, not just dispatch/callout.
The fix direction is a draw diet: keep every feature, draw less (lower cadence,
fewer items). This audit is the basis for that diet.

**Scope note:** this audit counts what the mod submits to the renderer each frame.
It does not claim the diet fixes CR-03 — the fault is game-side, and the 2026-10-21
callout-drive census already showed draw *volume* does not separate firing profiles;
a *standing* per-frame surface under sustained driving does. The diet shrinks the
standing surface. That is the whole claim.

## Cost model (counted from the definitions, not assumed)

| Primitive | Cost per call | Definition |
|---|---|---|
| `DrawText` / `DrawTextC` / `DrawTextF` (one text line) | **8 HUD natives** | `menu.cpp:971-1012` — FONT, SCALE, COLOUR, CENTRE, DROPSHADOW, BEGIN_TEXT_COMMAND_DISPLAY_TEXT, ADD_TEXT_COMPONENT, END_TEXT_COMMAND_DISPLAY_TEXT. Full state re-set per call, no caching, no batching anywhere in the tree |
| `DrawTextR` (right-aligned) | **10 natives** | `duty.cpp:4042-4055` — adds RIGHT_JUSTIFY set/reset + WRAP |
| `DRAW_RECT` / `DRAW_SPRITE` / `DRAW_MARKER` | **1 native each** | |
| `ToolsPanelRect` (one panel) | **2 natives** | 1× `HAS_STREAMED_TEXTURE_DICT_LOADED` (`ToolsTxdReady`) + 1× `DRAW_SPRITE` or `DRAW_RECT` fallback (`tools.cpp:1297-1312`) |
| `BtnDrawIcon` (one button glyph) | **1 runtime `drawTexture`** | Not a game native; SHVNX texture route (`btnicons.cpp:69`) |
| Feed post (`Notify` family) | **3 natives, one-shot** | BEGIN + ADD + END_TEXT_COMMAND_THEFEED_POST_TICKER; +1 `THEFEED_REMOVE_ITEM` when retiring a previous single-instance line |
| Feed-post card (dispatch card, ID card) | **3–4 natives, one-shot** | Game renders the card afterwards at zero per-frame cost to us |
| Blip ops (`ADD_BLIP_*`, `SET_BLIP_*`, `REMOVE_BLIP`, `DOES_BLIP_EXIST`) | **1 native each, event-time** | Blips are map objects, not per-frame draws; keepers poll at 500 ms |

**Persistence rule (matters for every THIN below):** a rect/text/marker drawn in one
frame exists only for that frame — it must be re-issued every frame to stay visible.
This is the one methodological disagreement in the census (see §1): Group B holds
that lowering a visible draw's cadence makes it flicker; Groups A/C/D assume a
2nd-frame / 4 Hz redraw of static chrome is invisible. The audit does not settle it
from source — see the open question in §1.

## Headline

### Total draw rows by system (74 rows listed, 70 pickable)

| System | Rows | Per-frame cost while live (natives/frame) |
|---|---|---|
| Shared machinery + welcome + menus + feed | 14 | Welcome 172–225 (≤30 s, once/session); menu 218–360 while open; render-id pin 2 always; hint 9–28 posted frames only; feed 0 (event-only) |
| Callouts + pursuit + backup + pullover + ped menus | 26 pickable (28 listed) | Callout box 26; offer box 20/34 (≤17.5 s); pursuit panel 18; hint 9–10 shared; stop marker ~3; ground markers 2; backup 0 |
| Tools / radar / ALPR + DLS + traffic manager | 14 pickable (15 listed) | Radar 8; ALPR worst 135 (alert 27 + ticker 108); DLS 0; checkpoint/prop prompts 9 (hint only) |
| Duty / garage + CompuTeLink + custody + self-test + megaphone + doorlock | 16 pickable (17 listed) | Garage panel 349 typical / 545 max while open; CompuTeLink 154–213 while open; everything else 0–6 |
| Helptext (folded — see §6) | — | 11 live posts through the one shared hint draw (9–10/frame max, last post wins); 3 dead probes; 10 menu footers (inside the menu panel) |

Blips: **17 real `ADD_BLIP` call sites** (see §5) — all created once at event seams,
removed through the verified remover; only recurring work is 500 ms keepers.

### Per-frame load estimate (HUD/GRAPHICS natives per frame, worst realistic stacks)

| Situation | Natives / frame |
|---|---|
| Idle on duty, nothing live, radar/ALPR off | **2** (render-id pin only) |
| Idle on duty, standing at a ped/car (walk-up/contact context) | **11–12** (pin 2 + hint 9–10) |
| Cruise, radar + ALPR on, 2 ticker cards, no alert | **47** (pin 2 + radar 8 + ALPR 37) |
| Cruise, radar + ALPR on, alert pinned + 6 ticker cards | **145** (pin 2 + radar 8 + ALPR 135) |
| Live callout, officer en route | **37–38** (pin 2 + box 26 + hint 9–10) |
| Live callout + live pursuit + radar + ALPR (2 cards), menu closed | **≈117** (pin 2 + radar 8 + ALPR 63 + callout 26 + pursuit 18) |
| Live callout-born pursuit, both boxes + hint + stop marker (no tools) | **59–61** |
| Menu open, typical 8-row page (+ radar/ALPR on) | **≈290** |
| Menu open, callout manager, 18 rows | **≈362** |
| CompuTeLink open (person card, wanted) | **≈215** (tools suspended while open, so no radar/ALPR on top) |
| Garage selector open, typical / max | **≈351 / ≈547** |
| Welcome up, first ≤30 s of the session | **≈174–227** (on top of the idle baseline) |
| Pause menu active | **0** (`WAIT(100); continue;` — no draws at all) |

### Top thinning candidates (ranked by saving)

1. **ALPR ticker at 4 Hz** (tools T4) — worst case 143 → ~35/frame average. The
   single biggest cut. Content changes at most once per 2 s scan; zero information loss.
2. **ALPR alert card at 4 Hz** (tools T3) — with (1), the whole ALPR surface costs
   ~9 natives/frame average at full ticker + alert.
3. **DrawMenu every 2nd frame** (A-4) — 218–360 → 109–180 while any menu is open.
   Largest steady-state saving. Subject to the §1 flicker question; dirty-flag is the
   safer form (see lean).
4. **CompuTeLink dirty-flag / 10–15 Hz** (D) — 154–213 → ~0 while the page is static.
5. **Garage panel dirty-flag / 10–15 Hz** (D) — 349–545 → ~0 while static. Largest
   single burst in the mod.
6. **Radar readout at poll cadence** (tools T1) — 8 → ~1.3/frame average. Content is
   already the 250 ms poll cache.
7. **Welcome every 2nd frame** (A-1) — 172–225 → 86–113. Once per session, ≤30 s.
8. **Cache `ToolsTxdReady()`** (shared primitive) — 1 native/frame per live box
   (2 when callout + pursuit stack). Re-check at 1 s.
9. **CompuTeLink double layer** (D) — sub-bar and footer each draw a sprite *and* a
   rect at the same geometry, rect after sprite at higher alpha: 2 wasted sprites/frame.
   Needs one hardware photo to confirm no visible change.
10. **Station-blip keeper: name re-assert on creation only** (D) — saves ~33 natives
    per 2 s keeper pass (name never changes).
11. **Callout box to 2 rows at stage 20** (B) — −8/frame in the worst case, but
    **verify first**: what `panelLine` holds at stage 20 was not checked.
12. **REMOVEs (hygiene, zero load):** the 3 dead game help-bar probes
    (`pullover.cpp:218-219`, `traffic_manager.cpp:88-89`, `duty.cpp:2691-2692` —
    flags written, never read); the ID-card Notify name prefix (name triplicated,
    licence state only in the Notify — event-only, a duplication nit, not a diet item).

## 1. The one open question — flicker vs dirty-flag

Group B (callouts/pursuit) states the persistence rule flatly: a rect/text/marker
lives one frame, so drawing a visible element every 2nd frame makes it blink
(30 Hz at 60 fps docked, 15 Hz at 30 fps handheld — a strobe), and the diet lever
for boxes is **element count and concurrent draws, not cadence**. Groups A/C/D
propose 2nd-frame / 4 Hz redraws for static chrome (menu, welcome, ALPR ticker,
CompuTeLink, garage panel) on the assumption that 30 Hz redraw of static content
is invisible.

The source cannot settle this — it is a rendering fact about the port, not a code
fact. Two things are true regardless:

- **Dirty-flag redraw sidesteps the question entirely and saves more.** The menu,
  CompuTeLink, garage panel, and ALPR ticker/alert card are all static between
  discrete changes (a press, a new scan, a new card). Redrawing only when the
  content changes costs ~0/frame while static and can never flicker, because the
  element is either drawn every frame while its content is fresh or not drawn at
  all — there is no in-between cadence to blink. Every surface the groups propose
  for cadence thinning already has a discrete change signal (input event, 250 ms
  poll, scan event).
- **Cadence thinning is the fallback, and it needs one hardware check.** If a
  surface's content changes continuously (the welcome timer bar, the pursuit TIME
  row ticking once per second), dirty-flag alone does not apply, and a 2nd-frame
  draw must be verified on hardware — handheld 30 fps is the strict case — before
  it ships. A 1-frame-late redraw of a menu is invisible; a 15 Hz blink is not.

**Lean:** build the diet on dirty-flag first (menu, CompuTeLink, garage, ALPR
ticker/alert, radar readout on content change). Verify 2nd-frame drawing on
hardware once, handheld, before applying cadence thinning to any visible surface.

## 2. Corrections found during the census (verified in code)

These correct claims made in earlier documents or in this audit's own brief. Each
was verified by grep/read against the frozen source, not assumed.

1. **The stage/mute/tone feed lines do NOT have a 17.5 s life.** The helptext
   inventory's Group C row C1 states it, and Group C's D1 row repeats it. Wrong:
   grep for `17500` / `17.5` finds the figure only at `callouts.cpp:7195, :7254,
   :7259` and `callouts.h:784` (`kOfferCardLifetimeMs = 17500`) — all the **callout
   offer card's pinned duration**. The `Notify*` functions (`core.cpp:1050-1145`)
   set no duration at all; the feed ticker's lifetime is the game's own.
2. **`duty.cpp` has exactly ONE `ADD_BLIP` call site, not three.**
   `HUD::ADD_BLIP_FOR_COORD` at `:2035` (station blips). The other two hits are
   comments (`:1951`, `:2030`). The duty-car blip lives in `menu.cpp:939-968`.
   (Same class of miscount: `pullover.cpp` shows 4 `ADD_BLIP_FOR` hits, but two
   are boot-time `nativeIsAvailable` probes at `:168, :182`; the real sites are
   `:796` and `:3231`. True total across the tree: **17 real call sites**.)
3. **`DrawTextR` is not the welcome screen.** `duty.cpp:4042-4055`, `BEGIN_TEXT_COMMAND_DISPLAY_TEXT`
   at `:4051`. Its only callers in the whole tree are the garage panel's
   bottom-right overlay (`:4223` vehicle name, `:4225` agency line).
4. **The ID card's `"Name - licence Valid"` top line is a Notify ticker, not part
   of the feed card** (`ped_menus.cpp:956-960`). Only the *name* half is duplicated
   (triplicated, in fact — Notify + card subtitle + card body line 1); the licence
   state appears nowhere else at presentation. Removable in part only: drop the name
   prefix from the Notify, or fold the licence state into the card. Event-only,
   zero steady-state cost.
5. **`selftest.cpp`'s ~12 `Draw*` matches are all false positives** — counters
   (`clPatDraw`, `clVehDraw`), dice-roll comments, `FriskTierForDraw`, a log
   string. Zero draw natives in the file; the only draw-adjacent call is the
   one-shot boot-verdict `Notify` at `:2530`. Nothing survives past boot.
6. **Offer-box cost is 20 (icons) / 34 (fallback), not 19 / 33.** Group A
   undercounted by 1: the panel costs 2 natives (`ToolsTxdReady` check + sprite/
   rect), not 1. Group B's count (20 = 2 panel + 2 glyphs + 2×8 text) is the
   consistent one — it also matches the dispatch box (26 = 2 + 3×8) and the
   pursuit panel (18 = 2 + 2×8). Likewise the ALPR alert card is 26 + the
   separate 1-native TXD check = 27 combined; Group A's "27" and Group C's
   "T2 1 + T3 26" are the same number split two ways.

## 3. The pickable list — every draw, one row each

Picks are StarkillerVv's; this list only classifies. KEEP = leave as is.
THIN = draw less (cadence or dirty-flag as noted). REMOVE = delete the draw.
Event-only rows cost zero in steady state; thinning them saves nothing.

### 3.1 Shared machinery, welcome, menus, feed (Group A — `core.cpp`, `menu.cpp`, `btnicons.cpp`)

| # | Draw | Cost | When | Pick |
|---|---|---|---|---|
| A-1 | **Welcome panel** (`WlDrawAll`, `core.cpp:1837`): the tree's only prebuilt draw list — **35 of 36 items** (4 panel rects, 7 sprites, 4 dividers, 11 row labels, 9 row values; the in-code "30 → 32 of 36" comment is stale). Rebuilt at ~1 s; flushed every frame while phase 1 stands (≤30 s, once/session) | 172/frame (icons-ready path), 225/frame (text fallback) | Once per session, first ≤30 s | **THIN** — every 2nd frame, or dirty-flag (content changes ~1/s: timer bar, stage text). Halves the one burst every session pays. Nothing else is ever this expensive this briefly |
| A-2 | Welcome bind glyphs (`BtnDrawIcon`, ~9/sprite-ready frame) | 1 drawTexture each | Inside A-1 | **THIN** with A-1 |
| A-3 | **Render-id pin** (`ScriptGfxRenderIdTick`, `core.cpp:2218`) | 2/frame, unconditional | Every frame | **KEEP** — it *is* the phone-screen leak fix; per frame by design |
| A-4 | **DrawMenu panel** (`menu.cpp:1478`): 2 rects + title + up to 18 row texts + hint lines | ≈218/frame typical 8-row page; ≈262 locker off-duty; ≈360 callout manager (18 rows) | While any menu is open | **THIN** — every 2nd frame (or dirty-flag; all menu inputs are discrete). Biggest steady-state win in the mod. Do NOT remove the footer/hint lines (A-14) outright — they are the page's only statement of its controls |
| A-5 | Tab-strip chips / row icons inside DrawMenu | included in A-4 | While menu open | **THIN** with A-4 |
| A-6 | **Corner-hint bar** (`CornerHintDraw`, `menu.cpp:1399`): 1 rect + 1 text, or 1 rect + icons + texts. Gate `g_hintFrame == g_frameNo && g_hintText[0]` — draws only on frames a poster posted | 9 natives (text path), 10–28 (icons path) | Posted frames only | **KEEP** — the tree's one well-built draw: single slot, all systems share it, never double-posts |
| A-7 | `Notify` (stacking feed line, `core.cpp:1050`) | 3, one-shot | Event | **KEEP** |
| A-8 | `NotifyDoor` (single-instance, `core.cpp:1067`) | 3 (+1 retire), one-shot | DoorLock open/close events | **KEEP** |
| A-9 | `NotifyStage` (single-instance, `core.cpp:1094`) | 3 (+1 retire), one-shot | D-pad Left stage changes | **KEEP** |
| A-10 | `NotifyMute` (single-instance, `core.cpp:1109`) | 3 (+1 retire), one-shot | Mute toggle | **KEEP** |
| A-11 | `NotifyTone` (single-instance, `core.cpp:1129`) | 3 (+1 retire), one-shot | D-pad Down tone changes | **KEEP** |
| A-12 | Duty-car blip (sprite 56, colour 3) — see §5 | event-time | Transitions only | **KEEP** |
| A-13 | Helptext posts (11 live) — see §6 | inside A-6 | Context frames | **KEEP** (the draws are already one shared draw) |
| A-14 | Menu footers / hint lines (10 pages) — see §6 | inside A-4 | While menu open | **THIN** with A-4 (never remove — sole statement of page controls) |

### 3.2 Callouts, pursuit, backup, pullover, ped menus (Group B)

Worst realistic frame for the group: **57–59 natives** (callout box 26 + pursuit
panel 18 + hint 9–10 + stop marker ~3). The group is already dieted once: the 59-call
drawn offer card was retired for the game-rendered dispatch card, the boxes share one
construction, the hint is deduplicated, keepers run at 500 ms.

| # | Draw | Cost | When | Pick |
|---|---|---|---|---|
| B-1 | **Live callout box** (`DrawDispatchBox`, `callouts.cpp:8517`): 1 panel + 3 texts (title / objective / distance+timer). Strings rebuilt at 500 ms, drawn per frame. Gate `!g_menu.open && state==kCoActive && scene.used` | 26/frame | While a callout is active | **KEEP** — live state (distance updates continuously); the only lever is B-24's stage-20 row drop, verify-first |
| B-2 | **Offer prompt box** (`CalloutDrawOfferPrompt`, `callouts.cpp:8567`): panel + A/B glyphs (or fallback text) | 20/frame icons, 34 fallback | Exactly while the offer stands (≤17.5 s) | **KEEP** — must stand exactly as long as the offer; thinning risks it vanishing mid-decision |
| B-3 | Dispatch card (feed post, `callouts.cpp:812-897`) — the actual offer | 3–4, one-shot | On offer | **KEEP** — game-rendered, zero per-frame cost |
| B-4 | Callout page prompt (callout menu row hint, via A-6) | inside A-6 | Menu open | **KEEP** |
| B-5 | Live box + pursuit box concurrency (see B-9) | 26 + 18 stacked | Callout-born pursuit | **KEEP** as a pair; the diet question is B-24, not cadence |
| B-6 | *(no scene markers exist in `callouts.cpp` — blips only; no dedicated arrival feed card — arrival = blip + one latched ticker line)* | 0 | — | — |
| B-7 | Callout scene blip (archetype table, §5) + 500 ms keeper | event-time | While callout active | **KEEP** |
| B-8 | Flee blip (sprite 1, red 1) + keeper | event-time | While suspect flees | **KEEP** |
| B-9 | **Pursuit panel** (`PursuitDrawPanel`, `backup_pursuit.cpp:10389`): panel + 2 texts (suspects line / TIME row) | 18/frame | While a pursuit is live | **KEEP** — TIME ticks 1/s; panel is the pursuit's only HUD. Dirty-flag possible except the timer row |
| B-10 | Pursuit suspect blips (58 flashing primary / 1 secondaries, red 1) | event-time | While pursuit live | **KEEP** |
| B-11 | Spike-strip blip (1, orange 51, scale 0.5) | event-time | While strip deployed | **KEEP** |
| B-12 | Roadblock blip (145, red 1) | event-time | While roadblock up | **KEEP** |
| B-13 | Backup unit blips (type table, §5) | event-time | While units spawned | **KEEP** — backup draws *nothing* per frame: ~40 event `Notify` one-shots + blips only |
| B-14 | Partner blip (171, blue 3) | event-time | While partner active | **KEEP** |
| B-15 | **Stop arrow marker** (`StopDrawMarker`, `pullover.cpp:2963`): `DRAW_MARKER` + ring | 2–3/frame | While a stop is live | **KEEP** — positional feedback; cadence-thinning a moving marker is the worst flicker case |
| B-16 | Ground marker pillar + ring (placement / marker travel) | 2/frame, already distance-gated at 200 m | While placing or travelling | **KEEP** |
| B-17 | Stop blip (139, white 4, scale 0.8) | event-time | While stop live | **KEEP** |
| B-18 | Marker blip (38, red 1) | event-time | While marker placed | **KEEP** |
| B-19 | Blip graveyard janitor (`pullover.cpp:949`) | 500 ms, empty-gated | Always (no-op when empty) | **KEEP** — zero cost when nothing to reap |
| B-20 | Dead help-bar probe (`pullover.cpp:218-219`) — probed, never read | 0/frame | — | **REMOVE** — hygiene only; decision owned by HELPTEXT-INVENTORY D2 (§6) |
| B-21 | Walk-up prompt (via A-6) | inside A-6 | Near a ped on duty | **KEEP** |
| B-22 | Contact prompt (via A-6) | inside A-6 | Contact context | **KEEP** |
| B-23 | ID card feed post (`StopPostIdCard`, `ped_menus.cpp:897-917`) | 4, one-shot | On Request ID press only; repeat press no-ops | **KEEP** |
| B-24 | **VERIFY-FIRST candidate:** callout box to 2 rows at stage 20 (pursuit owns the scene) | −8/frame in the worst case | Callout-born pursuit | **THIN (unverified)** — needs one read of `CalloutObjectiveRefresh`'s stage-20 branch before it can be claimed |
| B-25 | Traffic-stop / vehicle-page prompts (via A-6) | inside A-6 | Context frames | **KEEP** |
| B-26 | Stop-end / service prompts (via A-6) | inside A-6 | Context frames | **KEEP** |
| B-27 | *(already removed in-tree: the 59-call drawn offer card — retired for B-3; listed so nobody re-adds it)* | — | — | — |
| B-28 | Service blip (68; tow orange 51 / insurance white 4) | event-time | While service en route | **KEEP** |

Group B's own thinning candidates, in its order: (1) cache `ToolsTxdReady()` —
1 native/frame per live box; (2) B-24 verify-first; (3) B-20 removal. And its
explicit non-candidate: **cadence-thinning any rect/text/marker in this group**
(one-frame persistence = visible flicker). See §1.

### 3.3 Tools / radar / ALPR, DLS, traffic manager (Group C)

The radar diet already happened: the radar surface is 1 text line (8/frame), down
from 62–70 pre-diet. **ALPR is now the whole problem: 135 of the 143 worst-case
frame.** Typical cruise (radar + ALPR, 2 ticker cards) = 45/frame — matches
`docs/CR3-ACCEPTANCE.md` exactly; no drift since 2026-10-20.

| # | Draw | Cost | When | Pick |
|---|---|---|---|---|
| C-1 | **Radar readout** (`ToolsDrawRadarReadout`, `tools.cpp:1331`): 1 text line, content = the 250 ms poll cache | 8/frame | While radar on | **THIN** — redraw at the 250 ms poll cadence (or on content change): 8 → ~1.3/frame average, zero information loss |
| C-2 | TXD check (`ToolsTxdReady`, `tools.cpp:1297`) | 1/frame per live panel | While any tools panel live | **THIN** — cache, re-check at 1 s (B's candidate 1; same fix) |
| C-3 | **ALPR alert card** (`ToolsDrawAlpr`, `tools.cpp:1342`): panel + accent + 3 texts; content static for the card's whole 10 s life (`kToolsAlprCardMs`) | 26/frame (+1 TXD check) | While an alert is pinned (≤10 s) | **THIN** — 4 Hz (or dirty-flag; content never changes during its life): 26 → ~6.5/frame average |
| C-4 | **ALPR ticker** (up to 6 cards × panel + 2 texts) | 18/frame per card, 108 max | While ticker cards live | **THIN** — 4 Hz: 108 → ~27/frame average worst case. Content static between scans (scan cadence ≥2 s). Fallback cut if more is needed: drop the per-card quadrant letter (−48 at 6 cards) |
| C-5 | Capture blips (58, red; cap 4, 60 s life, `ToolsAddBlip`, `tools.cpp:712`) + ALPR alert blip (same route) | event-time | On capture / alert | **KEEP** |
| C-6 | Radius feedback ring (1 `DRAW_MARKER`, ≤1 s per arming) | 1/frame briefly | On arming | **KEEP** |
| C-7 | Overspeed capture card + ALPR HIT line (feed posts) | 3–4, one-shot | On event | **KEEP** |
| C-8 | Speedgun draws | 0 | — | **KEEP** — no draws of its own; shares the C-1 readout line |
| C-9 | **DLS draws nothing per frame in either mode.** `dls.cpp` has zero `GRAPHICS::`/`HUD::` calls (the old `DRAW_LIGHT_WITH_RANGE` path is deleted, noted at `dls.cpp:19`); `dls_mem.cpp` has exactly one HUD site (the fleet-test feed post, `:6251`) | 0/frame | — | **KEEP** — stage/mute/tone feedback is the feed posts A-9/A-10/A-11 (3–4 per press, single-instance). DLS Off: zero posts (tap inert, hold switches the stock siren off) |
| C-10 | Traffic Manager direct draws | 0 | — | **KEEP** — no direct draws at all; its 3 prompts post to the shared hint (C-11) |
| C-11 | TM prompts via hint (prop placement `traffic_manager.cpp:1360`; Detain vehicle `:2881`; Release vehicle `:2885`; via `ChkPromptDraw` `:2708`) | inside A-6 (9/frame max) | While the context holds | **KEEP** |
| C-12 | Checkpoint blips (`ChkMakeBlip`, `:1987`): sprite 570, yellow 5, short-range, named "DUI Checkpoint" — 2 standing home blips (2 s keeper, ~6 natives/2 s) + 1 live op blip (removed on every close path) | event-time | Checkpoint set / live | **KEEP** |
| C-13 | Scene props | 0 draws | — | **KEEP** — props are real objects, not draws |
| C-14 | Dead help-bar probe (`traffic_manager.cpp:88-89`) | 0/frame | — | **REMOVE** — hygiene; HELPTEXT D2 (§6) |
| C-15 | CR3 test switch `kToolsDrawsOffForCr03Test` (`tools.h:12`) | — | — | Note only: **false** in this source — the diet, not the kill switch, is the standing answer |

CR3 radar pre-audit verification against the frozen source: S-1 confirmed in shape
at 1/8th the volume; **S-2 MOOT** (the FLAGGED hint and its draw-path
`GET_ENTITY_MODEL` were removed in the 2026-10-19 rework); **S-3 FIXED in-tree**
(the EXISTS re-check at `tools.cpp:1219-1223`, cited by comment); S-4/S-5 sound.

### 3.4 Duty / garage, CompuTeLink, custody, self-test, megaphone, doorlock (Group D)

Baseline on-duty on-foot: **3–4 draw items** (~15–25 natives) — duty marker 1,
shared hint rect+text 2, door spheres 0–1. Everything else in the group is
event-driven or throttled.

| # | Draw | Cost | When | Pick |
|---|---|---|---|---|
| D-1 | **Garage roster panel** (`SceneDrawPanel`, `duty.cpp:4056`): typical E≈6 → 43 texts + 5 rects; max E=12 → 67 texts + 5 rects. All inputs are discrete (scroll, select) | ≈349/frame typical, ≈545 max | While the selector is open | **THIN** — dirty-flag or 10–15 Hz redraw. The single biggest burst in the group; static between presses |
| D-2 | Garage bottom-right overlay (`DrawTextR` ×2, `duty.cpp:4223/:4225` — vehicle name + agency) | inside D-1 (2×10 natives) | While selector open | **THIN** with D-1 |
| D-3 | Duty-point marker (`duty.cpp:3528`): 1 `DRAW_MARKER`/frame within 60 m of a station | 1/frame in range | On duty, near a station | **KEEP** |
| D-4 | Station blips ×11 (`CreateStationBlip`, `duty.cpp:2032`; keeper `StationBlipsTick` `:2051`, 2000 ms): sprite 60, colour 3 (Bolingbroke, index 10, = 55 grey), display 4, short-range, named. Keeper pass ≈ 99 natives / 2 s. Never removed by the mod | event-time + keeper | Always (created once) | **KEEP**, with one **THIN**: the keeper re-asserts the name triple every pass though the name never changes — re-assert on creation only, saves ~33 natives/pass |
| D-5 | Duty prompts (`DutyPromptLine`) | inside A-6 | Context frames | **KEEP** — funnels into the single shared hint draw; already deduplicated |
| D-6 | Dead help-bar probe (`duty.cpp:2691-2692`) — probed, never used | 0/frame | — | **REMOVE** — hygiene; HELPTEXT D2 (§6) |
| D-7 | **CompuTeLink panel** (`CompDraw`, `records_computelink.cpp:2703`): computer list 32 items; person card up to 38 items | ≈186/frame (list), ≈213 (person card), ≈154 (tablet) | While CompuTeLink is open | **THIN** — dirty-flag or 10–15 Hz redraw; all inputs discrete, content static between them |
| D-8 | **CompuTeLink double layer**: sub-bar (`:2807` sprite + `:2810` rect) and footer (`:2969` sprite + `:2973` rect) each draw a sprite AND a rect at the same geometry, rect after sprite at higher alpha | 2 wasted sprites/frame inside D-7 | While open | **REMOVE one layer per band** — drop the sprite or the rect in each pair. Needs one hardware photo to confirm no visible change |
| D-9 | ID-card Notify line (`ped_menus.cpp:956-960`) — see correction §2.4 | 3, one-shot | On Request ID | **THIN (event-only nit)** — drop the name prefix (triplicated); keep the licence state, which lives nowhere else. Zero steady-state saving |
| D-10 | Custody rect/sprite/text draws | **none exist** — zero `DRAW_RECT`/`DRAW_SPRITE`/`DrawText` in `custody.cpp` | — | **KEEP** (nothing to thin) |
| D-11 | Custody route markers (pillar + ring, gold) | 2/frame, only within 60 m of dropoff with a seated arrested prisoner | Transport leg | **KEEP** |
| D-12 | Custody prompts (`CustodyPrompt`) | inside A-6 | Context frames | **KEEP** — same shared hint slot |
| D-13 | Custody blips: prisoner 188/yellow 5/flashing (≤4 entries), transport van 67/blue 3, route-to-jail 526/yellow 5 + `SET_BLIP_ROUTE` — see §5 | event-time | Transitions only | **KEEP** |
| D-14 | Self-test draws | **none** — all ~12 `Draw*` matches are false positives (§2.5); only the one-shot boot-verdict `Notify` (`selftest.cpp:2530`) | Boot only | **KEEP** — nothing survives past boot |
| D-15 | Megaphone draws | **zero** (grep-verified — only AUDIO speech natives + 1 off-duty Notify) | — | **KEEP** (nothing to thin) |
| D-16 | DoorLock locked-door sphere marker (`doorlock.cpp:1176`) | 0–1/frame within 1.5 m of a locked door | Proximity only | **KEEP** |
| D-17 | Duty-car blip — counted at A-12 (same draw; not double-counted here) | — | — | — |

## 4. What draws every frame — the standing surface

The systems that submit draws on **every** frame while their state stands:

| Surface | Natives/frame | Gate |
|---|---|---|
| Render-id pin | 2 | Unconditional |
| DrawMenu (any page) | 218–360 | Menu open |
| Garage selector panel | 349–545 | Selector open |
| CompuTeLink panel | 154–213 | CompuTeLink open |
| ALPR ticker (≤6 cards) | 0–108 | Ticker cards live |
| ALPR alert card | 27 | Alert pinned (≤10 s) |
| Live callout box | 26 | Callout active, menu closed |
| Offer prompt box | 20/34 | Offer standing (≤17.5 s) |
| Pursuit panel | 18 | Pursuit live |
| Radar readout | 8 | Radar on |
| Corner hint | 9–28 | Posted frames only (any system) |
| Welcome panel | 172–225 | Phase 1, ≤30 s, once/session |
| Stop arrow marker | 2–3 | Stop live |
| Ground / custody route markers | 2 | Placing / travelling / transport leg |
| Duty-point marker | 1 | Within 60 m of a station |
| DoorLock sphere | 0–1 | Within 1.5 m of a locked door |

Everything not in this table is event-time (feed posts, blips) or zero (DLS,
backup panels, traffic manager direct draws, custody rects, self-test, megaphone).

## 5. Blip census — every `ADD_BLIP` site (17 real call sites)

Blips are map objects created once at event seams; they cost nothing per frame.
Keepers poll `DOES_BLIP_EXIST` at 500 ms. Every blip below is removed through the
verified remover (`StopRemoveBlip`, `pullover.cpp:983-1000`) or its system's own
close path. (Grep shows 21 `ADD_BLIP_FOR` hits in the tree; 4 are not call sites —
2 comments in `duty.cpp`, 2 boot-time availability probes in `pullover.cpp:168,182`.)

| # | Blip | Sprite | Colour | Created at | Lifetime / removal |
|---|---|---|---|---|---|
| 1 | Duty car (`menu.cpp:939-968`) | **56** | 3 (blue) | Vehicle becomes the duty car | Create-once per vehicle; removed on vehicle change / off duty |
| 2 | Station ×11 (`duty.cpp:2035`) | **60** | 3 (blue); Bolingbroke (index 10) 55 (grey) | Boot / duty init | Standing; keeper re-asserts every 2 s; never removed by the mod |
| 3 | Callout scene (`callouts.cpp:3621`, archetype table) | A1 **1** · A2 **58** · A3 **274** · A4 **145** · A5 **570** · A6 **58** · A7 **52** · A8 **1** | A1 3 · A2 1 · A3 4 · A4 1 · A5 5 · A6 51 · A7 1 · A8 4 | Callout offered/accepted | While the callout stands; 500 ms keeper |
| 4 | Fleeing suspect (`callouts.cpp`) | **1** | 1 (red) | Suspect flees | While fleeing |
| 5 | Backup unit (`backup_pursuit.cpp:1720`, `BackupUnitBlipFace`) | LocalPatrol **42** · StatePatrol **42** · LocalSWAT **128** · NooseSWAT **235** · K9 **56** · Bike **42** · LocalAir **15** · NooseAir **422** · Ambulance **61** · Firetruck **39** · Coroner **274** | 3 · 53 · 3 · 54 · 3 · 3 · 3 · 54 · 4 · 51 · 55 | Unit spawned | While the unit exists |
| 6 | Partner (`backup_pursuit.cpp`) | **171** | 3 (blue) | Partner activated | While partner active |
| 7 | Pursuit suspect (`backup_pursuit.cpp`) | **58** primary (flashing) · **1** secondaries | 1 (red) | Pursuit starts / suspect added | While the pursuit lives |
| 8 | Spike strip (`backup_pursuit.cpp`) | **1** | 51 (orange), scale 0.5 | Strip deployed | While deployed |
| 9 | Roadblock (`backup_pursuit.cpp`) | **145** | 1 (red) | Roadblock placed | While up |
| 10 | Traffic stop (`pullover.cpp:796`) | **139** | 4 (white), scale 0.8 | `StopBegin` | While the stop is live |
| 11 | Placed marker (`pullover.cpp:3231`) | **38** | 1 (red) | Marker placed | While placed |
| 12 | Service — tow / insurance (`ped_menus.cpp`) | **68** | 51 (orange, tow) · 4 (white, insurance) | Service requested | While en route |
| 13 | Tools capture / ALPR alert (`tools.cpp:712`) | **58** | 1 (red) | Capture or ALPR hit | Cap 4 standing; 60 s life |
| 14 | DUI checkpoint (`traffic_manager.cpp:1987`) | **570** | 5 (yellow), short-range, named "DUI Checkpoint" | Checkpoint set | 2 standing home blips (2 s keeper) + 1 live op blip, removed on every close path |
| 15 | Custody prisoner (`custody.cpp`) | **188** | 5 (yellow), flashing | Ped detained/arrested | ≤4 entries; while in custody |
| 16 | Custody transport van (`custody.cpp`) | **67** | 3 (blue) | Transport requested | While transport active |
| 17 | Custody route-to-jail (`custody.cpp`) | **526** | 5 (yellow) + `SET_BLIP_ROUTE` | Transport leg starts | While routing to jail |

## 6. Helptext — folded in (source: `~/workspace/HELPTEXT-INVENTORY.md`)

The inventory's 19 pickable rows are a cross-cutting view of draws already listed
in §3 — no double count. Summary of what it establishes:

- **11 live helptext posts** (prompts) all funnel into the one shared corner-hint
  draw (A-6): the mod never draws two hint bars. Cost is 9–10 natives on posted
  frames regardless of how many systems post; last poster wins. KEEP all.
- **3 dead game help-bar probes** — flags probed at boot, written, never read:
  `pullover.cpp:218-219`, `traffic_manager.cpp:88-89`, `duty.cpp:2691-2692`
  (rows B-20, C-14, D-6 above). REMOVE — hygiene only, zero per-frame saving.
  The inventory owns this decision (its D2).
- **10 menu footers** live inside the DrawMenu panel (A-14). They are each page's
  only statement of its controls — thin with the panel, never remove outright.
- **5 adjacent surfaces** the inventory flagged that are not helptext proper:
  the stage/mute/tone feed lines (A-9/A-10/A-11), the walk-up/contact prompts
  (B-21/B-22), the live callout box (B-1) and pursuit panel (B-9), the offer box
  (B-2). All classified in §3.
- **One inventory claim is corrected by this audit:** its Group C row C1 gives the
  stage feed line a "17.5 s life" — wrong; see §2.1. The 17.5 s figure belongs
  only to the callout offer card.

## 7. Lean (a lean, not a decision — StarkillerVv makes the picks)

If I had to order the diet as one build, in this sequence:

1. **Dirty-flag the four static giants first** — DrawMenu (A-4), CompuTeLink (D-7),
   garage panel (D-1), ALPR ticker + alert card (C-3/C-4). All four are static
   between discrete changes; dirty-flag takes the worst realistic frame from ~145
   (cruise) / ~290 (menu open) / ~547 (garage) down to the live-state floor, with
   zero flicker risk and zero information loss. This is most of the diet in one move.
2. **Radar readout on content change** (C-1) — same mechanism, tiny surface.
3. **Cache `ToolsTxdReady()`** (C-2) — one-line-class fix, saves on every live box.
4. **Welcome every 2nd frame or dirty-flag** (A-1) — the session's one burst;
   dirty-flag covers the static rows, the timer bar is the only continuous part.
5. **Remove the CompuTeLink double layer** (D-8) after one confirming photo, and
   **the 3 dead probes** (B-20/C-14/D-6) as hygiene in the same pass.
6. **Station keeper name-on-creation only** (D-4) — small, free.
7. **Hold cadence thinning of live boxes** (B-1, B-2, B-9, B-15) until the §1
   flicker question is answered on hardware, handheld. These are the surfaces
   whose content is genuinely live; if anything in them gets thinned, it should
   be element count (B-24, after its verification read), not cadence.
8. **Leave the feed posts, blips, hint bar, and render-id pin alone.** They are
   already the well-built part: event-time, single-instance, deduplicated,
   or load-bearing (the pin).

Expected result if 1–6 land: idle/cruise frames fall to the pin + live-state
floor (~2–30 natives depending on what's live), menu-open frames to ~10–40,
and the only surfaces still drawing every frame are the ones whose content
actually changes every frame.

## 8. Counts

- **74 rows listed** in §3 (A 14 · B 28 · C 15 · D 17); **70 pickable**
  (excluding B-6 "no draw exists", B-27 "already removed", C-15 note-only,
  D-17 cross-reference).
- Picks across the 70: **KEEP 52 · THIN 14 · REMOVE 4** (the 3 dead probes
  B-20/C-14/D-6, plus D-8 — one of the two CompuTeLink double layers).
  D-4 (station blips) is counted KEEP and carries one embedded thinning
  (name re-assert on creation only); B-24 is the one THIN marked unverified.
- **17 blip call sites** censused in §5.
- Helptext: 19 inventory rows folded (§6), 0 additional unique draws.
- Per-frame extremes: **2** (idle floor) → **≈547** (garage selector at max,
  the single largest burst) → **≈117** (worst realistic driving stack, menu closed).

*Method: four parallel census passes over the frozen tree (core/menu/feed ·
callouts/pursuit/backup/pullover · tools/DLS/traffic · duty/CompuTeLink/custody),
each row grep- or read-verified against the source with file:line, cross-checked
against `HELPTEXT-INVENTORY.md` and `docs/CR3-ACCEPTANCE.md`. Disagreements
between passes were reconciled by direct reads (§2.6). No source was modified.*
