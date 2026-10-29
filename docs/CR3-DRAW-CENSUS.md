# CR-03 draw census — Tools panels + every per-frame draw while driving

**HISTORICAL (item 16, 2026-10-20):** the counts in §1 below
(worst **205** / cruise **99**, the 62-draw radar panel, the
retired per-frame offer help and context-prompt surfaces) are
the **pre-diet** census of the gate-build tree — kept as the
measured basis the diet was scoped from, not as the current
state. The diet shipped with the Speed Radar full replace:
radar panel 62 → 8 draws/frame (`ToolsDrawRadarReadout`, a
single bottom-centre line), **combined worst 205 → 143,
typical cruise 99 → 45** (accounting in
docs/CR3-ACCEPTANCE.md). The current recount, re-derived
exactly by the 2026-10-20 audit (areas F + I), is **worst
143 / cruise 45**.

READ-ONLY census, counted from `src/main.cpp` on the gate-build
tree (30fa1cdb), 2026-10-19. Written after StarkillerVv's
draws-off discriminator run convicted the Tools panel draws:
draws OFF, 622 sweeps (heavier than every firing session), full
mixed session, zero crash — against 5 logged firings with draws
ON. This document is the measured basis the fix is scoped from.
No source was edited for this census; no build was run.

**Counting unit.** One "call" = one native invocation submitted
to the game. On this HUD API a text element is not one call:
`DrawText` / `DrawTextC` (main.cpp:2375 / :2388) each expand to
**8 HUD natives** — SET_TEXT_FONT, SET_TEXT_SCALE,
SET_TEXT_COLOUR, SET_TEXT_CENTRE, SET_TEXT_DROPSHADOW,
BEGIN_TEXT_COMMAND_DISPLAY_TEXT, ADD_TEXT_COMPONENT_SUBSTRING_
PLAYER_NAME, END_TEXT_COMMAND_DISPLAY_TEXT. A rect or sprite is
1 GRAPHICS call. All panel text in the mod goes through these
two helpers, so every count below is (elements × 8) + rects.

---

## 1. Per-frame census — Tools surfaces (draws ON, as shipped)

Draw sites: `ToolsDrawRadar` (main.cpp:25404), `ToolsDrawAlpr`
(:25486), called from `ToolsTick` (:25626–25627).

### ToolsDrawRadar — 62 calls/frame, 70 with the FLAGGED hint

| Element | Calls | Kind | Static vs dynamic |
|---|---|---|---|
| `ToolsTxdReady()` → HAS_STREAMED_TEXTURE_DICT_LOADED | 1 | native (non-draw) | — (REQUEST_STREAMED_TEXTURE_DICT fires once per session) |
| Panel background (`ToolsPanelRect`: DRAW_SPRITE gradient or DRAW_RECT fallback) | 1 | GRAPHICS | static chrome |
| Header accent bar (DRAW_RECT) | 1 | GRAPHICS | static chrome |
| Header text "RADAR - \<mode\>" (DrawText) | 8 | HUD text | static while mode unchanged |
| Patrol speed "YOU nnn" (DrawText) | 8 | HUD text | dynamic (value from the 250 ms poll cache) |
| Zone chips ×3 — each DRAW_RECT + letter DrawTextC | 3 × 9 = 27 | GRAPHICS + HUD | letters static; rect colour follows zone state (poll cadence) |
| Target speed, big (DrawTextC) | 8 | HUD text | dynamic (poll cache; "--" when no target) |
| Sub line "LIMIT nnn [LOCK peak]" (DrawTextC) | 8 | HUD text | limit static; LOCK segment on lock events |
| FLAGGED hint (DrawTextC, only while a flag is live, ≤ 60 s) | 8 | HUD text | static for the flag's life |
| **Total** | **62** (70 with hint) | 5 GRAPHICS + 56 HUD (+8) + 1 TXD check | |

The panel draws in full even with no target — state (a) is the
standing cost of "radar on" whenever the context is live.

### ToolsDrawAlpr — 1 call idle; 135 max

| Element | Calls | Kind | Static vs dynamic |
|---|---|---|---|
| `ToolsTxdReady()` → HAS_STREAMED_TEXTURE_DICT_LOADED | 1 | native (non-draw) | — |
| Alert card (only while a hit is pinned): panel rect/sprite 1 + accent DRAW_RECT 1 + 3 texts ("ALPR HIT", plate, flag line) × 8 | 26 | GRAPHICS + HUD | static for the pin's life |
| Ticker card × N (N = readCount, 0–6): card DRAW_RECT 1 + plate DrawText 8 + quadrant DrawText 8 + status-chip DRAW_RECT 1 | 18 per card | GRAPHICS + HUD | static between scans; a new card appears at most once per scan (≥ 2 s apart) |
| **Total** | **1 + 26 (if pinned) + 18 × N** → max **135** | | |

### Steady states (both systems on, context live, not suspended)

| State | Calls/frame | @30 fps | @60 fps |
|---|---|---|---|
| (a) Radar panel alone | 62 | 1,860/s | 3,720/s |
| (b) Radar + FLAGGED hint | 70 | 2,100/s | 4,200/s |
| (c) ALPR alone, no reads, no alert | 1 | 30/s | 60/s |
| (c′) ALPR alone, 6 reads | 109 | 3,270/s | 6,540/s |
| (d) ALPR + alert pinned (6 reads) | 135 | 4,050/s | 8,100/s |
| (e) ALPR + full 6-line ticker (no alert) | 109 | — same as (c′) | |
| (f) **Worst case: radar + hint + alert + 6 reads** | **205** | **6,150/s** | **12,300/s** |
| Typical cruise (both on, 2 reads, no alert/flag) | 99 | 2,970/s | 5,940/s |

Worst-case split: **19 GRAPHICS + 184 HUD text natives + 2 TXD
checks** per frame.

### Non-draw natives in the draw path

- HAS_STREAMED_TEXTURE_DICT_LOADED — 1 per panel function per
  frame (counted above; ×3 on frames where the pursuit or
  callout panel also draws — those regimes are exclusive, §2).
- `VehicleModelName(flagModel)` in the FLAGGED hint: **zero
  natives in steady state** — the game-names resolver is
  cache-first (GET_DISPLAY_NAME_FROM_VEHICLE_MODEL fires at
  most once per model per session, on a cache miss).
- Everything else the panels render comes from the 250 ms
  poll's cache (`g_tools` fields, store settings, stored
  ticker strings). **The draw path makes no entity calls**
  (the S-2 fix's doing: the flagged model is cached at flag
  time). Per-frame CPU-only work: ~6 StrBuf compositions in
  the radar panel, 1 in the alert card.
- `ToolsTick` itself, outside the draws: GET_GAME_TIMER ×1,
  DOES_ENTITY_EXIST ×0–2 (flag/alert housekeeping),
  ToolsProbeNatives (once per session). The 250 ms poll's
  entity work is unchanged by any draw restructure and is
  **not** part of this census's fix scope — the discriminator
  exonerated it (sweeps ran, draws off, no crash).

### The load-bearing observation

**Panel content bandwidth is 4 Hz by construction.** Every
value the panels show — patrol speed, target speed, zone
states, lock peak, ticker cards, the alert — is refreshed by
the 250 ms poll or by discrete events (lock, flag, scan). No
pixel of either panel can change more often than the poll
repaints its cache. At 60 fps the shipped code re-submits
identical primitives ~15 times per actual content change;
at 30 fps, ~7 times. The submission volume, not the
information, is what scales with frame rate.

---

## 2. Cadence facts + every other per-frame draw while driving

**Call chain**: `Run()` (main.cpp:35773) runs once per script
frame; `ToolsTick()` is called unconditionally at :35921. The
draw section runs whenever `g_tools.ctxLive && !ToolsSuspended()`
(:25620) — i.e. **every frame**, no frame-skip, no timer. The
suspend predicate (StopActive / menu open / CompuLink shell /
TM placing / selector scene / fleet test / CalloutBusy /
PursuitActive, :25054) means the Tools panels never coexist
with the stop, pursuit or callout surfaces below.

Other per-frame draw surfaces reachable while driving, counted
the same way:

| Surface | Calls/frame | When | Coexists with Tools panels? |
|---|---|---|---|
| Pursuit panel (`PursuitDrawPanel`, :35124): panel 1 + accent 1 + 2 texts ×8 + TXD check 1 | **19** | pursuit active | No — PursuitActive suspends Tools |
| Callout objective panel (:28818): panel 1 + accent 1 + 3 texts ×8 + TXD check 1 | **27** | callout accepted | No — CalloutBusy suspends Tools |
| Callout offer help prompt (BEGIN/ADD/END DISPLAY_HELP, :28736) | **3** | offer window (~30 s) | No — offer is a CalloutBusy state |
| Stop target marker (:13778): DRAW_MARKER 1 + GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS 1 | **2** | stop active (incl. the driving/follow phase) | No — StopActive suspends Tools |
| Mark-Position markers (:14016/:14022): +2 DRAW_MARKER | +2 | stop placement only (on foot) | No |
| Custody route markers (:24369/:24375): 2 × DRAW_MARKER (+ GET_ENTITY_COORDS 1) | **3** | driving a prisoner, ≤ 60 m from the dropoff | **YES** — custody is not a ToolsSuspend term; true arithmetic worst case is 205 + 3 = **208** on a transport run with a full ticker, an alert pinned and a flag live |
| Duty-point marker (:10363): DRAW_MARKER 1 | 1 | on foot at a station | No (Tools context needs a vehicle) |
| Context prompts (walk-up :14527, custody :24388, checkpoint :19550, callout scene :28799, locker) | 3 each | on foot, in range | No (on foot) |
| DUI checkpoint | 0 draws | open checkpoint | Props are real objects; prompt only (above) |
| Menus (DrawMenu) / CompuLink shell / selector | menu-scale, per frame while open | UI open | No — all are ToolsSuspend terms; officer is parked/on foot |

Scope conclusion: in the
...[truncated 6032 chars]