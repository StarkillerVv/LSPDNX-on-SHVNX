# Welcome Screen — prep + build spec (2026-10-19)

His word (main chat, 13:05 EDT): a welcome screen when the game
boots / LSPDNX loads — "pretty and welcoming", shows all the
controls, says go to any PD to get on duty, stays 30 seconds,
bottom text "press any button to skip/continue". Then: "Prepare
and ship force" — build it now.

## The screen

- **Trigger**: LSPDNX load — first player tick after boot
  self-test passes. Once per session. Shows regardless of duty
  state (pre-duty, it is the front door of the mod).
- **Lifetime**: 30 seconds, then auto-dismiss. **Any button
  dismisses immediately** (skip/continue). The dismissing press
  is consumed — it must not leak into the menu/other handlers.
- **Look** (LSPDNX design family — the menu/CompuLite palette,
  stock-texture chrome):
  - Full-screen panel, dark blue backdrop.
  - Header: **LSPDNX** title large + a welcoming line
    ("Welcome to LSPDNX" + version line). **Type scale (his
    hardware verdict, 2026-10-19 16:02 EDT, clarified 16:03):
    the **"Welcome to LSPDNX" heading itself must be MUCH
    bigger** (it is the hero line) and all body text bigger
    (controls rows, duty line, bottom line) — as shipped it
    reads too small on the console screen.**
  - **Controls table** (the shipped census, headline rows only):
    - Open menu — **LB + D-pad Up**
    - Backup menu — **LB + D-pad Right**
    - CompuLite — **D-pad Up** (computer in a police car,
      tablet on foot)
    - Siren stages — **D-pad Left** (cycle 0–3)
    - Speak / interact — **D-pad Right** (at a driver window
      or a ped)
    - Vehicle options — **D-pad Right + A** (by the car)
    - Tackle — **D-pad Right** while sprinting at a fleeing ped
  - **Duty line** (his words): "Go to any police station to
    get on duty — the locker room starts your shift."
  - **Bottom line, verbatim**: "Press any button to
    skip/continue" — visible the whole 30 seconds. **Under it, a
    horizontal timer bar displaying the 30 seconds** (drains
    across the screen's lifetime; his word 13:08 EDT).
- **World behaviour**: display only — no world freeze, no
  camera work; the player just stands in the world behind it.
  Menu-open is suppressed while the screen is up (the any-button
  dismiss owns input for its lifetime).

## Notes

- Draw only while up (prebuilt panel, per the optimization
  contract — no per-frame construction cost when it's gone).
- Boot recovery / interrupted-shift messaging stays where it
  already lives (self-test/feed) — the welcome screen does not
  absorb it.

## Status — BUILT (2026-10-19)

**Build: 733,184 B, SHA256 `ccf5757f…`, ModuleId `14e91888…`**
(supersedes 40b69f75). Audits: fingerprint 5/5, signature PASS,
post-checks PASS, byte-identical double build, zero warnings,
TASK_ARREST_PED census 0.

As specced, with these implementation facts on record:

- **Wiring**: `WelcomeTick(selfTestDone)` runs at the top of
  Run()'s loop, before every input consumer; it arms on the
  first player tick after the self-test reaches stage 4,
  once per session (phase never returns to pending).
- **Consumption** (the dismiss press cannot leak): the gate
  flag `g_welcomeGate` makes the mod's three just-pressed
  helpers (CtrlJust / StopPadJust / StopHornJust — a grep
  census proves those + Run()'s own branches are the whole
  edge surface) answer false; Run()'s menu block is skipped
  outright; the two duration classifiers (DLS D-pad Left,
  Headlight D-pad Right) sample CtrlDown, which stays truthful,
  and carry the gate in their own gates with the classify-fire
  suppressed. After a dismiss the gate holds a **swallow tail**
  until every census button is back up, so the press's
  physical tail can't classify as a fresh press downstream.
- **Census = 59 ids**: frontend family (D-pad, face, bumpers,
  199/200 pause class) + group-0 gameplay aliases (the
  MenuCaptureInput resolution + phone family) + stick clicks
  (26 / 79 / 36). **Triggers and stick axes do NOT dismiss.**
- **Panel**: prebuilt flat draw list, 30 elements (backdrop,
  sprite-or-rect body + band in CompuLite's exact pairs,
  hairline, title, welcome + version lines, 7 controls rows
  with dim notes, duty line, skip line, bar track + the one
  dynamic fill rect whose width = remaining/30000, anchored
  left under the skip line). Self-test line:
  `PHASE0 welcome panel=30 rows=7 life=30000 census=59 OK`.
- **Version line**: "v0.1 Preview" — the project's release
  target (GOAL.md); no version constant existed in-tree
  before this build.
- Awaiting hardware.

## FIX — gate latch (2026-10-19 15:19 hardware report)

**Build: 733,184 B, SHA256 `d52dd013…`, ModuleId `a09facbb…`**
(supersedes ccf5757f). Audits: fingerprint 5/5, signature PASS,
post-checks PASS, byte-identical double build, zero warnings,
TASK_ARREST_PED census 0.

- **What happened**: StarkillerVv's first launch on ccf5757f —
  NO keybinds worked at all: D-pad Left (DLS) dead, LB + D-pad
  Up menu wouldn't open, D-pad Right dead (couldn't get on
  duty). Exactly the paths the welcome gate suppresses.
- **Mechanism (convicted in the source)**: the swallow tail
  was `phase 2: g_welcomeGate = WelcomeAnyDown()` — the gate
  held until **all 59 census ids read up simultaneously**
  across the four read variants (IS_CONTROL_PRESSED /
  IS_DISABLED_CONTROL_PRESSED × groups 0+2 = 236 reads,
  incl. cross-group and disabled-pressed reads nothing else
  in the mod polls at that breadth). At least one census id
  reads permanently down on his console; the phase machine
  had no other exit (phase 1 self-terminates at 30 s, phase 0
  publishes gate-down), so the tail latched for the session.
  Which single id sticks is NOT convictable from source alone
  — no hardware log existed; the fix below is built so the
  next boot's stations.txt names it if it ever matters again.
- **The redesign**: (1) the tail's wait set is a **down-mask
  snapshotted at the dismiss frame** — only ids actually down
  then can hold the gate; (2) a **hard failsafe**:
  `kWelcomeTailCapMs = 2000` — the gate force-lifts at
  dismiss + 2 s whatever the reads say (while the screen is
  UP the gate may hold its full 30 s, as specced; the cap
  runs from the dismiss moment); (3) gate publication is
  total — every WelcomeTick path writes this frame's verdict;
  (4) **logging** to stations.txt, published-state pattern:
  `welcome show` · `welcome dismiss why=<id|timeout>` ·
  `welcome gate failsafe hold=<id>` (only when the cap fires)
  · `welcome gate lift dt=<ms>`.
- **Unchanged**: the panel, the 30 s life, the 59-id dismiss
  census, the timer bar, the consumption contract while the
  screen is up. Self-test line unchanged in shape
  (`PHASE0 welcome panel=30 rows=7 life=30000 census=59 OK`);
  its counted check now also asserts the mask capacity
  (census ≤ 64), the 2 s cap constant and the tail's rest
  state.

## AMENDMENT — type scale (his verdict, 2026-10-19 16:02, clarified 16:03)

Shipped in the combined fix build `5e00b200…`. The panel
read too small on the console screen. Per his clarification,
the hero is the **"Welcome to LSPDNX" heading itself**
(0.34 → **0.72**); the header-band LSPDNX wordmark keeps its
shipped treatment (0.64, font 4). Body text grows with it:
controls rows 0.30 → **0.36** (pitch 0.046 → 0.052), version
line 0.25 → 0.30, duty line 0.28 → **0.34**, skip line
0.30 → **0.40**, timer bar 0.010 → 0.012 thick. The panel
widens/tallens to fit (0.560 → 0.620 wide, 0.640 → 0.700
tall, top 0.148 → 0.130) — structure, content, layout order,
the 30 s lifetime, the timer bar and the dismiss behaviour
are unchanged, and the element census is unchanged, so the
self-test line keeps its shape:
`PHASE0 welcome panel=30 rows=7 life=30000 census=59 OK`.
All widths verified against the tree's own text metrics
(MenuTextEm) before shipping — no line reaches the panel's
inner edge.
