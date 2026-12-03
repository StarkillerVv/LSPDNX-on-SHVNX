# HELPTEXT INVENTORY — frozen source `lspdnx-src-e5793349.zip`

StarkillerVv, 2026-11-15 15:23: "too much helptext showing up over the map when you get to the scene … just basic and remove what's not used anymore".
Correction recorded the same minute: he means **HELPTEXT**, not health.

Read-only census against the frozen `e5793349` source. Every row is grounded in the code
(file + line). No build, no tree edits.

## How helptext works in this tree — read this first

- The **game's own help bar is DEAD**. `DISPLAY_HELP_TEXT_THIS_FRAME`: **zero** call sites.
  `BEGIN/END_TEXT_COMMAND_DISPLAY_HELP`: **zero** call sites — only availability probes remain
  (`pullover.cpp:218-219`, `traffic_manager.cpp:88-89`, `duty.cpp:2691-2692`), and the flags
  those probes write are **never read anywhere** (verified by grep: declarations + probe lines only).
- The **only live helptext is the CornerHint system**: posts are recorded by `CornerHintPost`
  (`menu.cpp:1207`) and drawn once per frame by `CornerHintDraw` (`menu.cpp:1399`), called at the
  end of `Run`'s loop (`core.cpp:2755`). One top-left bar — left edge `0.010`, centre height
  `0.028`, height `0.036`, black at alpha `128` (his 2026-10-20 "a little bit more transparent"),
  text scale `0.35` — **one line per frame, last post wins**. Button glyphs render through
  `CornerHintDrawIcons` when textures are ready, else plain-text button names
  (`menu.cpp:1226` `CornerHintExpand` — the game's `~INPUT_...~` tokens do NOT substitute on
  this port, so the drawn line expands them).
- Consequence for his complaint: helptext **cannot stack**. "Too much" can only mean (a) the
  single line flickering between competing posts in a busy scene, or (b) he means the
  feed / live-box cluster that also fires on arrival (Group C below — **not** helptext,
  listed so he can pick if that is what he saw).

## Group A — the top-left bar: every live post (11 sites, 9 distinct texts)

| # | Text shown | Where it fires (file:line) | When it appears | Owner | Verdict to make |
|---|-----------|---------------------------|-----------------|-------|-----------------|
| A1 | `D-pad Right Duty` | `duty.cpp:3539` via `DutyPromptLine` (`duty.cpp:2742`) | On foot at a station duty point, off duty | Duty | KEEP / REMOVE |
| A2 | `D-pad Right Vehicle selection` | `duty.cpp:4242` via `DutyPromptLine` | On duty, on foot, in the garage zone, roster non-empty, no menu / no stop | Duty / garage | KEEP / REMOVE |
| A3 | `D-pad Right Speak with driver` — walk-up | `ped_menus.cpp:998` (`StopWalkupTick`) | At the stopped car's window, walk-up context holds | Stop / STP | KEEP / REMOVE |
| A4 | `D-pad Right Speak with driver` — ped | `ped_menus.cpp:3860` (`StopPedTick`) | Ped context, or seated-custody context (driver placed in the patrol car) | Stop / STP | KEEP / REMOVE |
| A5 | `D-pad Right Speak with driver` — contact | `ped_menus.cpp:412-413` (`ContactPrompt`), callers `:642, :652, :657, :701` (bound custody / window / ped forms) | Target-agnostic contact bound (any approached ped/car) | Interaction | KEEP / REMOVE |
| A6 | `D-pad Right Callout: <name>` | `callouts.cpp:8735-8737` | **Only after arrival** — `CalloutHolds()` (`callouts.cpp:4557`): scene arrived, officer on foot, within 6.0 m, no menu, no stop. This is the on-arrival helptext he sees. | Callouts | KEEP / REMOVE |
| A7 | `A Place   B Back   LB/RB Rotate` | `traffic_manager.cpp:1360` | While placing a traffic-scene prop (preview active) | Traffic Manager | KEEP / REMOVE |
| A8 | `D-pad Left Detain vehicle` | `traffic_manager.cpp:2881` via `ChkPromptDraw` (`:2708`) | DUI checkpoint stage 2, at the point, detained-vehicle candidate | Checkpoint | KEEP / REMOVE |
| A9 | `D-pad Left Release vehicle` | `traffic_manager.cpp:2885` via `ChkPromptDraw` | DUI checkpoint stage 2, release context (not over a DUI verdict) | Checkpoint | KEEP / REMOVE |
| A10 | `D-pad Right Hand prisoner to the guard` | `custody.cpp:5985-5986` via `CustodyPrompt` (`:5930`) | At a dropoff with a prisoner, booking idle, no menu | Custody / booking | KEEP / REMOVE |
| A11 | `D-pad Right Book prisoner` | `custody.cpp:5993` via `CustodyPrompt` | At the cells with a prisoner, booking idle | Custody / booking | KEEP / REMOVE |

Notes on Group A:

- A3/A4/A5 are the **same line from three triggers**, not three prompts. Only one can show per
  frame (last post wins), so there is no triple-draw — but the three sites are three chances for
  the line to win the frame over the callout prompt (A6) in a busy arrival.
- A6 is the only helptext that is **arrival-gated by design** (`arrived` is a hard requirement in
  `CalloutHolds`). Everything else in Group A is context-gated, not arrival-gated.
- Nothing in Group A posts while a menu is open (every site checks `g_menu.open` or is
  suppressed by it); the bar also never draws unless posted that exact frame
  (`CornerHintDraw`, `menu.cpp:1400`).

## Dead / removed / missing (no live draw — confirm, don't re-decide)

| # | Element | Evidence | State |
|---|---------|----------|-------|
| D1 | Vehicle-menu combo prompt — `D-pad Right + A Vehicle menu` | `ped_menus.cpp:3594-3600` comment: StarkillerVv killed it in section 25 ("should not show veh search combo on top of the screen"). Combo still works, never advertised. | **Already removed.** Nothing to do. |
| D2 | Game help-bar probes (3 sites) | `pullover.cpp:218-219`, `traffic_manager.cpp:88-89`, `duty.cpp:2691-2692` — availability flags written, never read; the bar they probe is never posted to. | **Dead weight.** Remove the probe lines + flag fields, or leave them (zero visible effect either way). |
| D3 | Tackle prompt — none exists | `CustodyTackleContext` (`custody.cpp:1017`) has no hint post anywhere near it; the D-pad Right sprint tackle is unadvertised. | **Missing, not clutter.** Nothing to remove; flagging in case he wants it added, not cut. |

## Group B — menu-internal footers (inside the open menu only, NOT top-level helptext)

One grouped row — 10 footer functions, each an explanatory line drawn **inside the menu panel**
of its page, visible only while that page is open:

`DlsMenuFooter`, `ToolsMenuFooter`, `PulloverMenuFooter`, `PedMenuFooter`,
`VehicleMenuFooter`, `SearchMenuFooter` (`core.cpp:1354-1491`),
`BackupMenuFooter` (`backup_pursuit.cpp:6789`),
`DispatchMenuFooter` (`callouts.cpp:5862`), `CalloutMgrMenuFooter` (`:6004`),
`CalloutMenuFooter` (`:6178`).
Examples: "The page sets the urgency — code is a choice here only",
"Pursuit tools arm with a live pursuit (LB+Right menu)",
"Available is separate from on-duty — A accepts a …".
They never show over the map and never show unless the menu is open.

| # | Element | Verdict to make |
|---|---------|-----------------|
| B1 | Menu footers (all 10 pages, grouped) | KEEP / REMOVE (removing = blank footer area in the menu; the pages still work) |

## Group C — adjacent on-arrival surfaces (NOT helptext — listed in case this is what he saw)

These fire on scene arrival and sit **over / beside the minimap**. They are not the CornerHint
system, and cutting any of them is a separate decision from helptext:

| # | Element | What it shows | Where / when | Owner |
|---|---------|--------------|--------------|-------|
| C1 | Feed posts — stage / mute / tone | `NotifyStage` / `NotifyMute` / `NotifyTone` (`core.cpp:1100-1145`): one line at a time, each new line retires the previous; bottom-left **over the minimap**, 17.5 s life | DLS stage changes, mute toggles, tone steps | DLS / tones |
| C2 | Feed line `On scene: <name>` | `Notify` at arrival (`callouts.cpp:8164-8167`) | Bottom-left over the minimap, at the arrive latch | Callouts |
| C3 | Live callout box (dispatch box) | "On scene" panel, whole callout from latch to every ending (`callouts.cpp:8491-8530`, `DrawDispatchBox` family) | Bottom-right, right of the minimap | Callouts |
| C4 | Pursuit box | Title (PURSUIT — model + plate) + status line (TIME / PHASE / LV / UNITS / PIT) (`backup_pursuit.cpp:10389` `PursuitDrawPanel`) | Bottom-right, whole pursuit | Pursuit |
| C5 | Dispatch card + A/B offer box | Feed-post card with token A/B line (`callouts.cpp:833`); drawn Accept/Decline box under it (`callouts.cpp:8586` `CalloutDrawOfferPrompt`) | Card bottom-left over the minimap; box under the card, offer lifetime | Callouts |

## Lean (a lean, not a decision)

"Basic", as I would draw it: **keep the CornerHint system exactly as it is** — it is already
minimal (one line, one bar, last post wins). Keep A1, A2, A3–A5 (one line, three triggers),
A6 (the arrival prompt — the point of the feature), A10, A11 (booking prompts — the press
they advertise has no other surface). Keep A7–A9 too: they only exist inside their own
niche contexts (prop placement, DUI checkpoint point) and never show on a callout arrival.

What looks unused: **D2 only** — the three dead help-bar probes (no visible effect, just
delete the lines). D1 is already gone; D3 (tackle) is a missing prompt, not clutter.

If he still sees "too much" on arrival after that, the cut is almost certainly **Group C,
not Group A**: at the arrive latch the corner hint (A6), the feed line (C2), the live box
(C3) and — while the offer is still up — the card + A/B box (C5) all fire within the same
seconds, and C1/C2 sit directly over the minimap. My lean there would be: keep the live
box (C3 — the scene's only persistent panel), and let him pick whether the arrival feed
line (C2) and the tone/stage feed lines (C1) stay. Do not touch the A/B offer box (C5) —
it is the accept/decline control itself.

## Counts

- Live helptext posts: **11 sites, 9 distinct texts** (Group A).
- Dead / removed / missing: **3 rows** (D1 already removed, D2 dead probes, D3 missing tackle prompt).
- Menu-internal footers: **1 grouped row covering 10 pages** (Group B).
- Adjacent on-arrival surfaces: **5 rows** (Group C).
- **Pickable rows total: 19** (11 + 2 dead + 1 footer group + 5 adjacent).
