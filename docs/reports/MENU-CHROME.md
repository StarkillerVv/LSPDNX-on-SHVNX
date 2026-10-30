# Menu chrome rework — smaller panel + page tab strip

StarkillerVv's spec (2026-10-18, with screenshots): the menu is too
large; add a clear indicator of which page you're on when the menu
has more than one page, adapting to the number of pages; "make
something nice, not too basic." Presentation only — navigation,
selection, footers' text, page rows and the direct-open rules are
unchanged.

Build: `build/lspdnx.nro`, 163,840 B,
SHA256 `5eed7e5a0a1633c96e456fe620fbbbcc3a1dc099e2086930d65c310bb465da24`,
ModuleId `d6757e1905702b450de2c88b5b48dcca3a90d6d3`.
build.sh audits PASS (fingerprint 5/5, DLS signature, post-checks
incl. no-DT_INIT_ARRAY); two consecutive builds byte-identical.
Boot self-test code untouched.

## Round 2 — Page row removed, smaller panel, bigger text, header font (2026-10-18)

StarkillerVv's verdict on round 1, from his Duty-page screenshot:
"Menu rework. make it more beautiful. Remove the Page 1st row,
pages only controled with lb rb.. you can add little lb rb icons
in the free spot next tonthe pages tab when theres more than one
pages. Menu too large and text too small.. Title verry ugly..
use nice font". Built on top of build `802425d1…` (headlight fix +
tap/hold rework + config cycling), in the same NRO as the
headlight control (see PHASE2-DLS-MEMORY.md, "Headlight
control"). Everything below supersedes the round-1 geometry;
round 1's sections stay as the record of that build.

Build: `build/lspdnx.nro`, 176,128 B,
SHA256 `364e51ede9ea032a7b24de4647ae31e23b9e5b7b7cda3da96b6c29df76af1ca1`,
ModuleId `7340d7e881ed9811077d297f7ea40265d478c51f`.
build.sh audits PASS (fingerprint 5/5, DLS signature audit,
post-checks); two consecutive builds byte-identical.

### Page row removed — navigation consequences

- Pages switch ONLY via LB/RB. Left/Right on the old Page row no
  longer changes pages; row 0 is a real content row on every page
  (Duty on Duty, Stage on DLS, the first roster car on Garage,
  Target on Pullover).
- Opening lands the selection on the page's FIRST row (the
  opener's existing `g_menu.row = 0` is now the first content
  row). Direct-open rules unchanged: LB+Up opens on Pullover
  while a stop is active; Garage context as before.
- A page flip KEEPS the selection at the same row index,
  clamped to the new page's row count (`MenuSetPage` clamps
  after the flip; MenuTick's per-tick clamp agrees). Round 1
  landed every flip on the Page row instead.
- LB+Up close, RB+Y quick-duty, and the bumper-vs-close
  ordering are untouched, as are the input capture set (but see
  the INPUT-SUPPRESSION addendum below for id 74), the DLS
  Config row cycling, the fleet test, garage and pullover rows.
- Row arithmetic: `MenuCurRows()` returns content counts (Duty
  4; DLS `DlsMenuRowCount()`; Pullover likewise; Garage = roster
  + Store, empty = the 1 placeholder row). `MenuAdjust` and
  `MenuTick` read `g_menu.row` directly as the content index;
  `GaragePreviewTick` reads the highlighted roster row as
  `g_menu.row` (was `g_menu.row - 1`). The Duty footer's
  agency-name condition moved from row 2 to row 1 (the Agency
  row's new index). The boot self-test's menu invariant is
  unchanged (`kMenuRows == 4` still describes the Duty content
  rows).

### Tab strip — LB/RB chips

The `<` / `>` hints are gone. When the cycle holds more than one
page, the strip's end slots (0.026 wide each) carry bumper chips:
LB at the left end, RB at the right end. A chip is two stacked
rects — rim (58,74,94), face (24,32,44), 0.023 × 0.021 outer —
with the letters in (190,205,220) at 0.22, centred: a little
keycap, clearly secondary to the page names between them.
Strip height (0.034), band colour, active-cell fill + light-blue
accent underline, and the single-page rule (no strip, no chips)
are as round 1; the cells now span the width between the chip
slots, and tab labels went 0.27 → 0.30.

### Geometry — round 2 (normalized screen units)

| metric | round 1 | round 2 |
|---|---|---|
| panel width | 0.30 | **0.265** |
| panel left x | 0.045 | 0.045 |
| left text pad / label column x | 0.010 / 0.055 | 0.010 / 0.055 |
| value column offset / x | 0.100 / 0.145 | 0.100 / 0.145 |
| right inner limit | 0.337 | 0.302 |
| row text scale | 0.29 | **0.33** (base; auto-fit) |
| row pitch | 0.038 | 0.040 |
| selection rect height | 0.036 | 0.038 (+ accent tick, below) |
| title bar height | 0.048 | 0.054 |
| title scale / font | 0.40 / font 0 | **0.50 / font 4, caps** |
| tab strip height | 0.034 | 0.034 |
| tab label scale | 0.27 | 0.30 |
| first row offset (tabs / no tabs) | +0.100 / +0.069 | +0.110 / +0.076 |
| footer scale | 0.21 | **0.25** (base; auto-fit) |
| footer offsets (line1 / line2) | +0.034 / +0.060 | +0.036 / +0.066 |
| panel bottom margin | lastRow + 0.084 | lastRow + 0.090 |

Beauty pass within the rails: the title band gains a light-blue
(140,200,255) hairline along its bottom edge (drawn over the
strip seam when the strip is shown), and the selection rect
gains a 0.003-wide light-blue accent tick at its left edge — the
panel, title bar, strip, selection and footer now share one
accent colour and one spacing rhythm. Panel bottoms: Duty with
tabs 0.411 → 0.395; Duty no-tabs 0.361; Pullover (tabs) 0.355;
Garage full (tabs, 15 rows) 0.829 → 0.835 — see the flagged
collision below.

### Title font

Font id 4 verified before use: dev_ng `commands_hud.sch`
TEXT_FONTS enum — `FONT_CONDENSED = 4`, Chalet Comprime Cologne,
GTA's menu-header face; the SDK has `HUD::SET_TEXT_FONT(int32_t)`
plus `LOAD_TEXT_FONT` / `IS_TEXT_FONT_LOADED`. The title draws
through a font-parameterized variant (`DrawTextF`) at 0.50 with
caps literals ("LSPDNX - DUTY" / "- DLS" / "- GARAGE" /
"- PULLOVER"). dev_ng notes the condensed font may need loading
before use, so the first menu draw loads it once, guarded (only
when both natives are registered and the font is not already
loaded); if the natives were absent the draw still sets font 4
and the game renders what it has — the ensure is best-effort
and cannot break the menu. Everything else stays font 0.

### No-clip audit (round 2)

Method as round 1: font-0 advance table, width(s, scale) =
scale × K × Σ advances, worst case K = 0.034 (hardware-
calibrated 0.0306–0.0326; the calibration anchors reproduce
exactly from the table). Every string the menu can render was
enumerated from the sources: all 11 station names ± " (here)",
16 agency names + shorts, all loadout names, 32 vehicle
display names, the 14 roster names + row values, and every
literal label/value/footer including composed Garage/DLS
footers over all stations/agencies. New in round 2, the audit
also runs IN the binary: the advance table is embedded in the
draw path (`MenuFitScale`), so any line whose audited width at
its base scale would cross the right inner limit (0.302) is
drawn at exactly the scale that lands it on the limit — never
clipped, never wrapped. At the calibrated K every fitted line
lands inside the limit.

Results (base scales: rows 0.33, footer 0.25):

- Labels: all fit at full 0.33 (worst: the model name
  "poldominator10", ends 0.132 vs the 0.137 label limit).
- Values: loadouts all at full 0.33 (worst "Rescue Ambulance"
  ends 0.243); DLS vehicle names at full 0.33. The station
  values with " (here)" are the fitting family, each landing
  exactly on 0.302 at worst-case metrics: Downtown, Vinewood,
  La Mesa, Vespucci, Davis and Bolingbroke stay at 0.33; Paleto
  Bay fits to 0.322, Rockford Hills 0.298, Beaver Bush 0.296,
  Sandy Shores 0.293 — and the binding case, Los Santos Intl.
  Airport Field Office (here), fits to 0.250.
- Tabs (4-page cycle, cell width 0.0533): "Pullover" at 0.30 is
  0.0368 wide — 0.008 slack per side. Chips: "LB"/"RB" at 0.22
  are 0.009/0.010 wide inside the 0.020 chip face.
- Title: bounded conservatively with the FONT-0 table (the
  condensed face is narrower by construction): the longest,
  "LSPDNX - PULLOVER", at 0.50 ends 0.232 — 0.070 of slack.
- Footers at base 0.25: the Duty footers, the agency-name line
  and the static hint line all fit at full size.

**Flagged collisions (smaller panel vs bigger text).** Two
places genuinely collide, and auto-fit — not a wider panel,
not a smaller base size elsewhere — is what gives:

1. The longest COMPOSED footers cannot hold 0.25 in a 0.265
   panel: the DLS no-vehicle line fits to ≈0.197, the DLS
   locating line ≈0.207, and Garage footers at the long-named
   stations (LSX + NOOSE + the on-duty suffix) ≈0.206–0.212.
   Those lines render at about round 1's footer size while
   everything else grows. The only alternative was shortening
   the copy, which is outside a chrome pass.
2. The Garage page's panel is height-neutral: 0.829 → 0.835
   (+0.006). Removing the Page row saved a row, but Garage has
   15 content rows and the bigger text needs the slightly
   taller pitch. The page is still narrower (−0.035) and every
   other page is shorter; the trade is flagged here rather
   than silently buying the height back with smaller text.

Method note: round 1's printed ends for the station value and
the "Old Interceptor" label do not reproduce from the round-1
table under its own formula. Round 2 recomputes every line
uniformly from the table (calibration anchors reproduce
exactly), and the runtime auto-fit makes the no-clip guarantee
independent of any single printed number.

## Geometry — before / after (normalized screen units)

| metric | before | after |
|---|---|---|
| panel width | 0.40 | **0.30 (−25.0%)** |
| panel left x | 0.045 | 0.045 (unchanged) |
| left text pad | 0.012 | 0.010 |
| value column offset | 0.125 | 0.100 |
| row text scale | 0.30 | 0.29 |
| row pitch | 0.041 | 0.038 |
| selection rect height | 0.039 | 0.036 |
| footer text scale | 0.25 | 0.21 |
| footer offsets (line1/line2) | +0.039 / +0.067 | +0.034 / +0.060 |
| panel bottom margin | lastRow + 0.098 | lastRow + 0.084 |
| first row Y | 0.144 | 0.144 (no strip) / 0.175 (strip) |

Panel height now: Duty page bottom 0.411 (was 0.406 — the strip's
0.031 is almost fully repaid by the pitch/footer trims); fullest
Garage page bottom 0.829 (was 0.857).

## Tab strip

Directly under the blue title bar, full panel width, 0.034 high:

- **Band:** dark blue-grey rect (16, 22, 33) — a step lighter than
  the panel body, so the strip reads as its own element.
- **Cells:** one per page in the current cycle, in cycle order,
  equal width, names centred (new `DrawTextC` helper, scale 0.27).
- **Active page:** cell filled with the title-bar blue
  (32, 98, 170), name in white, plus a light-blue accent underline
  (140, 200, 255) along the cell's bottom edge — the eye lands on
  it immediately.
- **Inactive pages:** no fill, name in the footer's dim tone
  (148, 166, 184).
- **End hints:** dim `<` / `>` in 0.018-wide slots at both ends
  (LB/RB and the Page row cycle, wrapping).
- **Membership — single source of truth:** new `MenuPageInCycle()`
  (Duty/DLS always; Garage iff `GarageMenuAvailable()`; Pullover
  iff `StopActive()`). `MenuSetPage` was refactored to skip by it
  (identical behaviour), and the strip enumerates pages by it, so
  the indicator can never disagree with actual cycling.
- **Shown iff `MenuCycleCount() > 1`** — with one page in the
  cycle there is no strip and the rows keep the old first-row Y.
  (With today's page set Duty+DLS are always in, so the strip is
  effectively always up; the one-page path is implemented per spec
  and costs nothing.)

## Clipping audit

Method: GTA font-0 (Chalet) per-character advance table, with the
em→screen factor calibrated against StarkillerVv's own Duty
screenshot (three independent strings measured off the photo:
"Downtown Police Station (here)" @0.30, "LSPDNX - Duty" @0.40,
"On duty - end your shift at a station" @0.25 → implied factor
0.0306–0.0326). The audit uses **0.034** (worst case, ~4% over the
highest measured). A line passes if its end lands at least ~0.007
inside the panel's right inner limit (0.290) at that factor; at the
highest *measured* factor every slack below roughly doubles.

Longest pair per page (new geometry):

| page | binding line | ends at | slack |
|---|---|---|---|
| Duty | value "Los Santos Intl. Airport Field Office (here)" @0.29 | 0.2825 | 0.0075 |
| Duty | footer "National Office of Security Enforcement" @0.21 | 0.1350 | 0.155 |
| DLS | footer "DLS: no equipped vehicle - vehicles without a DLS config are not lighting-controlled" @0.21 | 0.2739 | 0.016 |
| DLS | footer "DLS: locating the siren table (boot scan) - stage changes apply when it is found" @0.21 | 0.2608 | 0.029 |
| Garage | footer "Los Santos Intl. Airport Field Office garage - SASPA (on duty to take a vehicle)" @0.21 | 0.2600 | 0.030 |
| Garage | label "Old Interceptor" (limit: value col − 0.008 = 0.092) | 0.0752 | 0.017 |
| Pullover | value "Stopped (held)" / target "poldominator10" | ≤ 0.168 | ≥ 0.12 |
| all | title "LSPDNX - Pullover" @0.40 | 0.1264 | — |
| all | static footer "D-Pad: navigate / adjust    A: select    B: close" @0.21 | 0.1552 | 0.135 |
| strip | widest tab name "Pullover" in the 4-tab layout (cell 0.066) | — | 0.016 per side |

Every other label/value in the mod ends at ≤ 0.19. No line clips.

## Compromises

- **Width landed at −25%, the bottom of the requested band.** The
  binding constraint is the LSX station value ("Los Santos Intl.
  Airport Field Office (here)") — at 0.29 wide its end would cross
  the right inner limit at worst-case metrics. Per the brief's own
  rule, it shrank less rather than clip.
- **Footer scale 0.25 → 0.21** is forced by three long composed
  footers (DLS no-vehicle / locating, Garage station line): at the
  old scale the DLS line alone measures 0.314 — wider than the new
  panel. Footer text is dim secondary copy; at 0.21 it stays
  comfortably readable and every footer now fits with slack.
- Row text 0.30 → 0.29 (imperceptible) buys the station value its
  safety margin without touching the panel width.
- Cell separators between tabs were considered and dropped: band +
  filled active cell + accent underline already reads cleanly, and
  extra hairlines risked visual noise at this size.

Acceptance is StarkillerVv's screenshot verdict on size + tabs.

---

## INPUT-SUPPRESSION — menu-open capture widened to four physical inputs

StarkillerVv's spec (2026-10-18 11:38, corrected 11:40): "When in
any lspdnx menu, bumpers, dpad and a,b buttons should not apply to
the game" — triggers explicitly NOT included (his mid-sentence
correction: "Not the triggers sorry / The bumpers"). Until now
`MenuCaptureInput()` disabled only the 11 ids the menu itself
consumes; the same physical buttons still reached the game under
their group-0 gameplay aliases (D-pad opened the phone, A sprinted
/ entered, B reloaded, bumpers opened the weapon wheel / took
cover). The capture now resolves each of the four physical inputs
to **every** control id that carries it in a gameplay context —
ids verified against the `CONTROL_ACTION` enum in dev_ng
`commands_pad.sch` — and disables all of them in groups 0+2 on
every frame the menu is open (any page). 48 ids total (the
original 11 retained). Triggers, both sticks, X, Y, LS/RS are
untouched and pass through exactly as before.

Addendum (round 2, same build as the chrome above): the capture
set is 49 ids — id 74 (INPUT_VEH_HEADLIGHT, D-pad Right in a
vehicle) joined it with the headlight control, so an open menu
adjusts rows on D-pad Right instead of toggling the headlights
behind itself. See PHASE2-DLS-MEMORY.md, "Headlight control".

Addendum (2026-10-19, build `3da66b0b…`): the recording family
rides the capture via the shared `CaptureReplayControls()` —
170, 288, 289, the editor block 296–328 and 349 (the
INPUT_REPLAY_* family, dev_ng `commands_pad.sch`). Holding
D-pad Down to scroll surfaced the game's "Start Recording /
Turn On Action Replay" help under the minimap (his photo,
2026-10-19 22:12); no capture in the tree disabled any
replay id. The same helper is called by both placement
captures and the welcome screen's gate frames, so no LSPDNX
UI state can surface the prompt. Register entry G-12.

Build: `build/lspdnx.nro`, 167,936 B,
SHA256 `1fe73314be1cf4be7db2607b007cdacc47ee6238c5fb2d64e87f5d1bd03a1937`,
ModuleId `3f52efd5b4b2a02c043c7d3f5fce7277388e54a8`.
build.sh audits PASS (fingerprint 5/5, DLS signature, post-checks
incl. no-DT_INIT_ARRAY); two consecutive builds byte-identical.

### Ids added, by physical input (id — enum name — context)

**D-pad** (existing 187–190 frontend, 27, 172–175 retained):
180 `INPUT_CELLPHONE_SCROLL_FORWARD` (Up, in phone) · 181
`INPUT_CELLPHONE_SCROLL_BACKWARD` (Down, in phone) · 19
`INPUT_CHARACTER_WHEEL` (Down, hold) · 20 `INPUT_MULTIPLAYER_INFO`
(Down) · 46 `INPUT_TALK` (Right) · 47 `INPUT_DETONATE` (Left) ·
77 `INPUT_VEH_HOTWIRE_LEFT` · 78 `INPUT_VEH_HOTWIRE_RIGHT` · 81
`INPUT_VEH_NEXT_RADIO` (Right) · 82 `INPUT_VEH_PREV_RADIO`
(Left) · 83 `INPUT_VEH_NEXT_RADIO_TRACK` (Right) · 84
`INPUT_VEH_PREV_RADIO_TRACK` (Left)

**A** (existing 201 `INPUT_FRONTEND_ACCEPT` retained):
21 `INPUT_SPRINT` · 22 `INPUT_JUMP` · 23 `INPUT_ENTER` · 176
`INPUT_CELLPHONE_SELECT` (in phone) · 136
`INPUT_VEH_PUSHBIKE_PEDAL` · 137 `INPUT_VEH_PUSHBIKE_SPRINT` ·
144 `INPUT_PARACHUTE_DEPLOY`

**B** (existing 202 `INPUT_FRONTEND_CANCEL` retained):
45 `INPUT_RELOAD` · 140 `INPUT_MELEE_ATTACK_LIGHT` · 141
`INPUT_MELEE_ATTACK_HEAVY` · 142 `INPUT_MELEE_ATTACK_ALTERNATE` ·
80 `INPUT_VEH_CIN_CAM` (hold) · 177 `INPUT_CELLPHONE_CANCEL`
(in phone)

**LB** (205 `INPUT_FRONTEND_LB` is newly captured):
37 `INPUT_SELECT_WEAPON` (weapon wheel) · 58
`INPUT_THROW_GRENADE` (tap) · 68 `INPUT_VEH_AIM` (drive-by aim) ·
89 `INPUT_VEH_FLY_YAW_LEFT` · 152 `INPUT_PARACHUTE_BRAKE_LEFT`

**RB** (206 `INPUT_FRONTEND_RB` is newly captured):
44 `INPUT_COVER` · 69 `INPUT_VEH_ATTACK` (drive-by fire) · 76
`INPUT_VEH_HANDBRAKE` · 90 `INPUT_VEH_FLY_YAW_RIGHT` · 153
`INPUT_PARACHUTE_BRAKE_RIGHT`

Deliberately NOT added: every trigger id (24 `INPUT_ATTACK`, 25
`INPUT_AIM`, 71/72 vehicle accelerate/brake, 87/88 fly throttle,
91/92 passenger aim/attack, 114 `INPUT_VEH_FLY_ATTACK`, 207/208
frontend LT/RT, 228/229 script LT/RT) — per his correction;
75 `INPUT_VEH_EXIT` (rides on Y — out of scope, so exiting a car
with the menu up still works; boarding waits for the menu to
close because `INPUT_ENTER` rides on A); the script-group block
218–236 (suppression stays in groups 0+2, as before); and ids
whose pad binding could not be verified against the enum's
families (85 `INPUT_VEH_RADIO_WHEEL`, 51 `INPUT_CONTEXT`)
rather than guessed.

**Correction (item 15 / item 16, 2026-10-20): the 263/264
exclusion above is no longer shipped.** `MenuCaptureInput`
now carries **263 `INPUT_MELEE_ATTACK1` and 264
`INPUT_MELEE_ATTACK2`** in its B alias block, immediately
after 140–142 — the full alias block, matching
`StopComboSuppressMelee` and the placement captures, on the
same "which alias the port binds is not decidable from the
headers" reasoning (AUDIT-I F3). The passage above survives
as the record of the original round's reasoning only.

### Menu-read audit (the bumpers are the menu's own inputs)

Every control read in `src/main.cpp` was inventoried. All
`MenuTick` reads — navigation, Page row, LB/RB page cycling,
A select, B close, the LB+Up close combo — already go through
`CtrlJust` / `CtrlDown` / `NavStep`, which OR the plain and
disabled-control queries, so they keep seeing LB/RB/D-pad/A/B
while those ids are disabled; no menu gesture changes. The only
plain (non-disabled-aware) bumper reads in the file were the
three in `Run()`, all in menu-closed branches: the LB-held phone
gate, the LB+Up opener, and the RB+Y quick-duty gate. All three
were switched to `CtrlDown` so no bumper read anywhere can be
blinded by the new capture. Remaining reads (horn just-pressed
for pullover initiation, DLS tap/hold D-pad Left, DoorLock) already
include the disabled-aware queries and are additionally gated to
menu-closed contexts.

### Hardware check (menu)

Open the menu on foot and in a car. While it is open: D-pad must
not raise the phone, switch the character wheel, change the radio
or talk/detonate; A must not sprint, jump or enter a vehicle;
B must not reload or melee; LB must not open the weapon wheel,
RB must not take cover or pull the handbrake — and every menu
gesture must still work (D-pad navigation, Page row, LB/RB page
cycling, A select, B close, LB+Up close). Triggers should still
aim/fire as usual (out of scope). Close the menu and confirm all
inputs belong to the game again.

---

## PHONE — deactivated while on duty

StarkillerVv's spec (2026-10-18): the phone is deactivated while
ON DUTY — "we don't need this." New `DutyPhoneTick()` runs every
frame in `Run()` and, whenever `g_core.onDuty` holds (any context:
menu open or closed, in a car or on foot), disables the phone
family in groups 0+2: 27 `INPUT_PHONE` plus the whole contiguous
`INPUT_CELLPHONE_*` block 172–186 (Up/Down/Left/Right, Select,
Cancel, Option, Extra Option, both scrolls and the five camera
actions) — the phone can never be raised or driven. Off duty the
tick does nothing and the phone is exactly vanilla. This is
independent of the menu capture above; on duty with the menu open
both sets are simply applied on the same frame.

Close-on-transition: the SDK offers no clean "put the phone away"
native — `DESTROY_MOBILE_PHONE` only destroys the handset object
in the middle of the phone script's own put-away sequence — so no
forced close is attempted. If the phone happens to be up at the
moment duty starts, the suppression strands it unusable (every
control it could be driven with is disabled) until duty ends,
rather than risking a partial-sequence call.

### Correction, yield, removal (2026-10-20)

StarkillerVv's bug report: with the welcome page up (before
duty) an incoming call slid the game's phone up over the page,
and the same happened over an open menu off duty — and the two
UIs did not merely stack: the LSPDNX page rendered INTO the
phone's little screen. A first fix (build `5ff0a9df…`) widened
the suppression above to LSPDNX's own screens; StarkillerVv
rejected it the same day — off-duty incoming calls raising
the phone by itself "is not something i want to kill." That
build was REVERTED in full (the `DutyPhoneTick` gate is the
on-duty term only again, and the helper the widening added
is gone); it is not shipped behaviour and must not be
described as such.

A second fix (build `2eec9c46…`) yielded OUR DRAWS instead:
`PhoneYieldTick()` sampled `GET_MOBILE_PHONE_RENDER_ID` once
per frame into `g_phoneUp`, and all eight screen-space draw
roots (`WelcomeDraw`, `DrawMenu`, `CornerHintDraw`,
`SceneDrawPanel`, `CompDraw`, the Tools draw block, the live
dispatch panel in `CalloutsTick`, `PursuitDrawPanel`) stood
down while the phone was up. On hardware it REGRESSED: the
yield stuck on and the mod rendered nothing at all — no
welcome page, no menu. StarkillerVv's verdict: "Remove that
change u made.. its messy." **The yield is REMOVED in full in
the current build (`61e1785d…`):** `PhoneYieldTick`,
`g_phoneUp`, the native probe, the stations.txt transition
logging and every draw-root check are gone — the tree is as
if the yield never existed, and it must not be described as
a live feature anywhere. The phone-wrap quirk off duty is
back to its pre-yield state — accepted, his call. What
stands is the on-duty suppression above, exactly as it was
before both fixes.

### Hardware check (phone)

On duty (station, garage car, patrol): D-pad Up / phone input
does nothing anywhere — on foot, in a car, with the menu open or
closed; CompuTeLink still opens on plain D-pad Up. Go off duty
at a station: the phone opens and works normally again. Fresh
boot: the welcome page shows, and LB + D-pad Up opens the menu
(the removal check for the 2026-10-20 yield regression — if
either is missing, the removal did not land).

## Round 3 — bigger title, blue selection, slider chevrons (2026-10-18)

His words: "Make title bigger / Highlight should be blue / And
text should stay white when highlighted / If theres a slider,
make sure its evident and pretty at the same time." Chrome-only:
no behavior, gate or page content changes.

### Title

- Scale 0.50 -> **0.64**, still font 4 caps, now drawn through
  `MenuFitScale` against the panel's right inner limit (budget
  0.247). The longest title, "LSPDNX - PULLOVER", audits at
  10.39 em (font-0 metrics — font 4 condensed is narrower in
  reality, so the audit overestimates): it would need a fit of
  0.699 to clip, so it draws at the full 0.64 with margin.
- The title band grows with it: 0.054 -> **0.068** high, and
  everything below shifts by the same +0.014 (strip Y, hairline,
  firstRowY 0.110/0.076 -> 0.124/0.090), so every gap round 2
  established is preserved exactly.
- Row-cap consequence, honestly recomputed: with the strip up,
  panel bottom = firstRowY + (n-1)*0.040 + 0.090. n = 18 ->
  0.969 with the second footer line inside; n = 19 -> bottom
  1.009, footer off-screen. **`kMenuMaxDisplayRows` 19 -> 18.**
  No page is near it: the largest page in the build is the
  Garage at 15 rows (14 roster + Store).

### Selection

- The selected row's band is the chrome blue itself —
  (32, 98, 170), opaque — the title band / active tab colour,
  one family. The old light band (232, 238, 242) is gone.
- Selected label AND value draw **white (255, 255, 255)**;
  the old near-black (12, 16, 20) on the light band is gone.
  The light-blue accent tick at the row's left edge stays.
  Unselected rows are untouched (label 225/232/238, value
  170/195/220).

> **SUPERSEDED the next day (2026-10-19, StarkillerVv's
> reference screenshot — "that's normaly"):** the shipped
> selection chrome is the **LIGHT band (233, 237, 241) with
> DARK text (22, 26, 32)** for both label and value, across
> the whole menu family — `DrawMenu`, the Police Locker and
> the Vehicle Selector panel all read through it; the
> light-blue accent tick at the selection's left edge stays.
> The round-3 blue band / white text above is history, not
> the shipped chrome. (Recorded here in item 16, 2026-10-20;
> the reversal previously lived only in source comments and
> FEATURES.md.)

### Slider chevrons

Every row whose value changes with Left/Right — read off the
pages' own adjust handlers in MenuTick's dispatch, not off the
labels — flanks its value with accent chevrons in the chrome's
accent blue (140, 200, 255): `< value >`. Census:

| Menu | Rows | Handlers |
|---|---|---|
| Duty (0) | 1 Agency, 2 Loadout | MenuAdjust (wraps 16 / loadout count) |
| DLS (1) | 0 Stage, 1 Config | DlsMenuAdjustRow (Stage wraps 4; Config wraps with skip) |
| Pullover (3) | 2 Follow, 3 Mimic, 5 Follow Dist., 6 Follow Style, 7 Mimic Side, 8 Reposition | PulloverMenuAdjustRow (toggles flip; Dist/Style wrap 3; Side/Reposition flip) |
| Ped (4) | 8 Question | PedMenuAdjustRow (wraps 3) |
| Driver (7) | 10 Offence | DriverMenuAdjustRow (wraps 15) |
| Tests (8) | 2 Offence | TestsMenuAdjustRow (wraps 15) |
| Garage (2), Vehicle (5), Search (6) | — none — | no adjust handler exists |

- **Dimming: none, anywhere — honestly.** Every handler in the
  census wraps or flips; no row has a dead direction, so both
  chevrons are always lit. Dimming a side would fake a state
  the handler doesn't have. If a clamped row ever appears, its
  dead side dims then.
- Follow / Mimic carry chevrons because Left/Right genuinely
  flips them (the adjust handler fires the same toggle as A);
  the chevrons say "Left/Right changes this", which is true.
- Select-only rows (Fleet Test, End Stop, Order Out, Issue
  Ticket, the service rows…) and readouts (Station, Vehicle,
  the seven persona readouts…) get NO chevrons — the
  affordance only appears where it means something.
- Mechanics: the three pieces (chevron, value, chevron) draw
  at one shared scale, and the fit runs over the COMPOSED span
  (value em + 2 x (chevron 0.584 + space 0.278) em) against
  the value column's budget — the chevrons count inside the
  budget, so a long value shrinks the whole group and nothing
  crosses the right inner limit. Slider values indent by the
  left chevron + gap (~0.0097 at base scale), uniformly.

### Final scales (round 3)

Title 0.64 (fit-guarded), rows 0.33, tabs 0.30, footer 0.25 —
all else as round 2. Panel width 0.265 unchanged.

### Hardware check (round 3)

Title visibly larger, no clipping on "LSPDNX - PULLOVER" /
"LSPDNX - STOP PED". Selected row: blue band, white text
(round 3 as built — superseded by the light band above).
Agency / Stage / Follow Dist. / Offence rows show `< >` around
the value; Duty / End Stop / readout rows show none. Long
Loadout / Offence values still land inside the panel edge.

## CORNER HINTS — the top-left control indications draw our own bar (2026-10-20)

StarkillerVv's photo (a garage-zone "Vehicle selection" bar)
+ order, 2026-10-20: "The background of all these top corners
control indication should be little bit more transparent."

**What those bars were.** Every standing control prompt in
the mod — Duty (locker point), Vehicle selection (garage
zone), Speak with driver (walk-up / ped / contact forms),
Scene placement's control line, the checkpoint's Detain /
Release, custody's Hand prisoner / Book prisoner, the
callout scene's prompt — posted through the game's help bar
(BEGIN/END_TEXT_COMMAND_DISPLAY_HELP, re-posted per frame
while its context held). The game renders that bar top-left
with a near-opaque black background (~200/255).

**No native controls it (dev_ng census).** END_TEXT_COMMAND_
DISPLAY_HELP takes only (slot, forever, sound, duration).
The HUD table's background setters are THEFEED_SET_BACKGROUND_
COLOR_FOR_NEXT_POST / THEFEED_SET_RGBA_PARAMETER* (the feed
post — a different element, untouched) and SET_TEXT_BACKGROUND
(DISPLAY_TEXT state, which the scaleform help bar never
reads). The HUD-colour replacement natives name no colour
slot for the help bar. There is no verified alpha route.

**The replacement.** The posts are now recorded by
`CornerHintPost` (src/main.cpp) and drawn once per frame by
`CornerHintDraw` at the end of Run's loop: same texts, same
top-left spot, one bar per
frame — the last post in a frame wins, exactly how the
game's single slot 0 collapsed same-frame posts. Bar:
black rect, **alpha 128** (the ask was "a little bit more"
than the game's ~200), height 0.036, left edge 0.010, width
measured from the text via MenuCharEm with an ~INPUT_ token
counted as one glyph (1.1 em); text white, fully opaque,
scale 0.35, inset 0.008. Only the background changed — text,
position and timing are byte-identical to the help posts.
Cost while a hint shows: 1 rect + DrawText's 8 text natives
= 9 calls/frame, replacing a 3-native help post; nothing is
drawn when no context holds (the frame stamp check is one
compare). Game-rendered help (e.g. the game's own hints) is
not ours and is untouched; feed posts, menus/panels and the
welcome screen are untouched.

**Token correction (hardware verdict 2026-10-20, fixed in
build `37074ecc…`).** The claim above that the ~INPUT_
tokens "render identically" was WRONG on this port: the
game's help bar substituted ~INPUT_...~ tokens into button
glyphs, but our DrawText path (DISPLAY_TEXT + the
player-name component) does not substitute them — the
token's internal glyph name leaked as literal text (his
photos: the bar read "b_7 Duty" and "b_7 Vehicle
selection"). Fix: `CornerHintExpand` expands the recorded
line at draw time — INPUT_FRONTEND_RIGHT → "D-pad Right",
INPUT_FRONTEND_LEFT → "D-pad Left", INPUT_FRONTEND_ACCEPT
→ "A", INPUT_FRONTEND_CANCEL → "B" (the welcome table's
plain-label style); an unknown INPUT token drops out
rather than leaking its name; any other ~...~ span copies
verbatim. The recorded text stays byte-identical; only the
drawn string changes.

**Keybind icons — mechanism verdict (2026-10-21, his order
"insert the keybind icon instead of text everywhere its
necessary"; NO icon shipped — no verified route exists).**
Three routes were tested against the port's own data:
(i) *Substituting text pipeline* — DISPROVEN for drawn
text: the DISPLAY_TEXT/"STRING" path provably prints the
glyph name ("b_7" above). The pipelines that substitute
(help bar, feed) are game-rendered with game-owned layout;
using them surrenders the surface. The one differing
component, ADD_TEXT_COMPONENT_SUBSTRING_LITERAL_STRING,
is `#IF IS_DEBUG_BUILD` in dev_ng — absent from retail.
(ii) *Inline glyph codepoints* — DISPROVEN: the port's
font library (`font_lib_efigs_pc.gfx`, all 9 fonts parsed)
contains ZERO Private-Use codepoints (max U+221E). GTA
button glyphs are not font glyphs; they are Scaleform
sprite symbols (the "b_N" names) inside the HUD/frontend
movies, which only Scaleform text fields interpret.
(iii) *DRAW_SPRITE from a game texture dict* —
UNVERIFIABLE on disk: every accessible archive was
censused — update.rpf holds exactly 3 dicts
(frontend.ntd = gradient_background / pgtav_logo /
newsaving / spinner; graphics.ntd = vehicle lights;
fxdecal.ntd = decals), update2.rpf none, and the
base-game archives in this extract are 512-byte stubs, so
no button dict+texture pair can be verified to exist.
Rule applied: no route ships on a guess — every
self-drawn surface keeps its text label (corner bar via
CornerHintExpand, response box "A - Accept"/"B - Refuse",
menu footer lines, welcome binds column, placement
prompt's plain "LB/RB"). The menu header's LB/RB page
chips are already drawn graphics (DrawMenuChip) and are
unchanged. What would unlock icons: the base-game
archives on disk (census for a button dict), or a
hardware probe build testing candidate sprite dicts /
the instructional_buttons Scaleform movie (fullscreen,
game-placed, per-frame cost — CR-03 caution). Separately
verified available if ever wanted: the font's real arrow
glyphs U+2190–U+2193 exist in Chalet (font 0) — arrows,
not Switch pad icons, and A/B/X/Y have no equivalent;
not shipped as "icons". Fit proof (tree MenuCharEm metrics):
the longest expanded hint, "D-pad Right Callout:
Suspicious Activity Parking Garage" = 25.17 em → bar right
edge 0.326 of screen width — no geometry change was
needed; width is still measured from the (expanded) text,
bar/alpha/scale/last-post-wins unchanged. Census behind
the map: exactly four tokens reach the bar tree-wide
(RIGHT ×8 posts, LEFT ×2, ACCEPT ×1, CANCEL ×1); no other
self-drawn surface carries a ~INPUT string (the welcome
table, menus, panels, footers and CompuTeLink all compose
plain labels already), and game-rendered paths (feed
posts) substitute on their own and are untouched.
