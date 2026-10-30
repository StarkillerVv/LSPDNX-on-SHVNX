# AUDIT — Area I: Input + UI (READ-ONLY)

Date: 2026-10-20. Auditor: Area I child (one of 11 parallel
audit children). No source was edited, nothing was built,
nothing was fixed. This document is the audit's only write.

## Pin

- Tree: `~/workspace/LSPDNX-on-SHVNX`
- `build/lspdnx.nro` SHA256
  `78bc6999542f73e1925cda8b9589a7669f5367209497fd82057fe1db477e1aa2`
  (re-hashed at audit start — matches the brief)
- `src/main.cpp`: 39,226 lines (matches the brief)
- Governing docs read: `MENU-CHROME.md`,
  `docs/AUDIT-FLAW-REGISTER.md` (G-11/G-12/G-13 in full),
  `docs/CR3-DRAW-CENSUS.md`.
- All line numbers below are the pinned tree's.

Grades: **Crash / Leak / Logic / Cosmetic**. "Latent" = the
defect is in source, the scenario has not been hardware-run.

---

## 1. Combo-ownership census

Read primitives (all §3): `CtrlJust/CtrlDown` (1960/1980),
`NavStep` (1990, repeat wrapper over CtrlJust/CtrlDown),
`StopPadJust` (13494), `StopHornJust/Down` (13471/14530),
the dedicated headlight sample (8711), the welcome census
reads (38651/38657).

| Combo / press | Sole consumer | Evidence | Stands down |
|---|---|---|---|
| LB+Up (menu closed) | Run opener → page **13 unconditionally** (§28.1) | 39063–39085: `g_menu.page = 13` with no stop/context term | — |
| LB+Up (menu open) | MenuTick close | 2315 | Page 22 intercepted first (see §4); page 23: LB+Up still closes outright (2328 is B-only) |
| LB+Left (menu closed, stop active) | Run opener → Pullover page 3 | 39086–39115 | DLS classifier carries the LB term (8371); every plain-Left/Right reader via StopPadJust stands down (13505) |
| LB+Right (menu closed, on duty) | Run opener → Backup page 17, raw four-variant read inline | 39116–39138 | Plain-Right readers stand down: StopPadJust LB term, DoorLock LB term (5562), Callout opener LB term (31809), Headlight LB term (8714) |
| Plain Up (on duty, no UI up) | CompuTeLink opener (`CompUpJust`) | 23947, 24012 | LB held → return (24009); MG gate (§3); menu/scene/placement/fleet-test terms (24006) |
| Plain Right, window context | Walk-up: opens Traffic Stop p11, or arms Right+A combo near the stop car | 15865 | DoorLock yields (StopWalkupHolds, 5562ff) |
| Plain Right, ped context | StopPedTick: opens Ped p4, or arms combo | 17732 | mutually exclusive with window context by driver seat state |
| Plain Right, contact (no stop) | ContactTick: window/ped form press, else first-contact bind | 15634/15639/15650 | unbound branch yields to Duty/Garage/Custody/Callout/Chk Holds (15645ff) |
| Plain Right, any vehicle (solo) | StopVehicleSoloTick: arms solo Right+A combo | 17710–17732 | yields to walkup/ped contexts and the whole Holds family first |
| Plain Right, duty point | DutyFlowTick → Locker (p0) | 10839 | context: on foot, ≤2 m of a duty point |
| Plain Right, garage zone | GarageSceneTick prompt → SceneOpen | 11585 | on duty, on foot, garage zone, no stop |
| Plain Right, custody | CustodyTick: dropoff hand-over (27171), cells booking (27178), tackle (27185) | 27124ff | dropoff is in-vehicle; cells/tackle check StopPed/StopWalkup Holds — **but not CalloutHolds (F4)** |
| Plain Right, callout scene | CalloutsTick → Callout p16 (`CtrlJust(kCtrlRight) && !CtrlDown(kCtrlLb)`) | 31809 | CalloutHolds gate; menu-open term — **but not CustodyHolds (F4)** |
| Plain Right, door in reach | DoorLockTick toggle | 5562 | yields to LB + StopWalkup/StopPed/StopRightArm/Duty/Garage/Custody/Callout/Chk Holds — the widest yield lattice in the tree |
| Plain Left, checkpoint | ChkTick: Detain (21780) / Release (21784) | 21769ff | contexts mutually exclusive; shell/menu/placement stand-down (21769) |
| D-pad Left tap/hold (driving) | DLS classifier: tap = stage cycle on release, hold ≥600 ms = siren mute toggle | 8371 sample: `CtrlDown(kCtrlLeft) && !CtrlDown(kCtrlLb)` | gate: driving + bound instance + menu closed + shell closed + welcome gate down (8347) — **no placement term (F2)** |
| D-pad Right tap/hold (driving) | Headlight classifier via id 74 (§3) | 8711 | LB term; menu/shell/welcome terms — **no custody/booking term (F1 = register G-02), no placement term (F2)** |
| Horn (86) tap, DLS stage 3 | Pullover initiation window | 18099 (`StopHornJust`) | full context gate at 18035ff (driving, on duty, stage 3, LB free, menu closed) |
| Horn held (seated) | Stop reposition (`StopHornDown`) | 15019 | — |
| R3 (26) in locker | Face Camera | 10770 `CtrlJust(kCtrlLookBehind)` | menu-open only (locker scene requires the menu) — **group-2-only read (F9)** |
| A / B, callout offer live | Offer accept (A) / refuse (B) | 31782/31784 | `offerInputFree`: UI-up latch (`offerBtnBlock`), StopActive, custody-transport, book stage, fleet test — the B that closes a menu cannot reach it the same frame |
| A / B / D-pad / LB / RB, menu open | MenuTick only | 2302ff | capture §2; openers are in the mutually exclusive `else-if` chain behind `g_menu.open` in Run |
| LB / RB, menu open | Page cycle prev/next (`CtrlJust(kCtrlLb/Rb)`) | 2386/2387 | LB+Up close is checked (and returns) before these, so a bare LB press flips, the chord closes — never both |

**`CtrlJust(kCtrlLeft)` census (the brief's test): exactly
ONE direct call site tree-wide** — the Pullover opener at
39087. Every other Left consumer reads through `NavStep`
(menu/shell/scene navigation, mutually exclusive with the
opener by the `g_menu.open` branch in Run), `CtrlDown`
(DLS classifier sample, with its own LB term), or
`StopPadJust` (ChkTick, with the LB stand-down inside the
helper).

**Double-toggle verdict:** the historical defect class (one
combo handled in two places) does **not** occur for any
bumper chord. Run's opener chain is a single `if / else-if`
ladder keyed on `g_menu.open` (39058–39138): a frame either
ticks the open menu (whose LB+Up arm closes, 2315) or reads
the openers, never both; every opener calls
`MenuCaptureInput()` on its opening frame (39085, 39115,
39138, 10849, 15874ff, 31813) so the same press cannot be
re-read as navigation. Two residual overlaps survive the
lattice and are booked as findings: F1 (booking vs
headlight — different control ids, same physical button)
and F4 (custody vs callout opener — same helper family,
missing cross-term).

---

## 2. Capture sets vs alias blocks (G-13 lesson)

Alias blocks (dev_ng `CONTROL_ACTION`, as carried in the
tree's constants, main.cpp:36–161):

- **LB = {205, 37, 58, 68, 89, 152}**
- **RB = {206, 44, 69, 76, 90, 153}**

Every capture below disables in **groups 0+2**,
`DISABLE_CONTROL_ACTION(0/2, id, true)` per frame.

| Capture path | Site | Set | Alias verdict |
|---|---|---|---|
| `MenuCaptureInput` | 2105–2171 | **49 ids** (counted) + `CaptureReplayControls()` | LB block complete (205/37/58/68/89/152); RB block complete (206/44/69/76/90/153); A {201,21,22,23,176,136,137,144}; B {202,45,140,141,142,80,177}; D-pad {187–190,27,172–175,180,181,19,20,46,47,77,78,81–84,74}. **Gap: melee aliases 263/264 absent (F3)**. Phone ids 178/179/182–186 absent — unreachable: the raise id 27 is captured, and on duty `DutyPhoneTick` covers the whole block (below) |
| `CaptureReplayControls` | 2035–2048 | {170, 288, 289, 296–328, 349} = the G-12 family | Complete; called by menu capture, both placement captures, CompuTeLink shell (via menu capture), and all three welcome gate phases (38847/38857/38883) |
| `CaptureWeaponWheelControls` | 2063–2073 | {37, 12, 13, 14, 15} | Complete for its scope; called ONLY by the two placement captures, by design |
| `StopPlaceCapture` | 14723–14766 | 23 ids (stick 30–35/59/60, A/B + aliases) + replay + wheel | **Bumper blocks complete post-RB-fix — verified**: LB {205, 37 via wheel helper, 58, 68, 89, 152}; RB {206, 44, 69, 76 (carried as the A-in-vehicle alias), 90, 153}. No D-pad ids — see F2 |
| `TmPlaceCapture` | 19878–19928 | 29 ids (same stick/A/B core + Y + melee set **incl. 263/264**) + replay + wheel | **Bumper blocks complete post-RB-fix — verified**: LB {205, 37 via wheel, 58, 68, 89, 152}; RB {206, 44, 69, 76, 90, 153}. No D-pad ids — see F2 |
| `DutyPhoneTick` | 2536–2545 | 27 + contiguous 172–186, groups 0+2, every on-duty frame regardless of UI | Complete for the phone family |
| CompuTeLink shell (open) | 23955 | delegates to `MenuCaptureInput()` every open frame | Same set/verdict as menu capture |
| Vehicle selector scene (active) | 11589 | `MenuCaptureInput()` every active frame | Same set; **opening frame uncaptured (F8)** |
| `StopComboSuppressMelee` | 17537–17547 | {140,141,142,263,264} while a Right+A arm is pending | Complete incl. legacy aliases — the set the menu capture lacks (F3) |
| LB-held phone suppression (Run) | 39044–39048 | {27, 172} only, while LB is down | Deliberately narrow: kills the phone raise on the frames before an LB+Up press lands; not a UI capture |
| Headlight suppression | 8682–8683 | {74} groups 0+2, every gated frame (driving, menu closed) | Single-id by design; read back through the dedicated sample (§3) |
| Welcome gate frames | 38847/38857/38883 | `CaptureReplayControls()` only | No pad capture by design: the gate consumes presses logically via `g_welcomeGate` (§3), it does not disable the pad |

World prompt contexts (walk-up, duty, garage, custody,
checkpoint, DoorLock) run **no capture at all** — the game
keeps the pad and the mod reads edges logically. That is
the shipped design for every on-foot prompt, uniform across
the tree; it is not booked as a finding.

---

## 3. Edge-read census (G-11 class)

| Reader | Site | Groups | Variants | Controls / callers |
|---|---|---|---|---|
| `CtrlJust` | 1960–1978 | **2**, plus **0 for 189/190 only** | normal + disabled | All menu/shell/scene input; DoorLock Right (5562); Locker R3 (10770); callout offer A/B; callout scene Right (31809, widened via the 190 term); CalloutMgr exits |
| `CtrlDown` | 1980–1987 | **2**, plus **0 for 189/190 only** | normal + disabled | LB terms everywhere; arm checks (scene/placement/offer latch); DLS Left sample (8371, widened via the 189 term) |
| `StopPadJust` | 13494–13511 | **0+2** | normal + disabled | All plain Right/Left world prompts; `CompUpJust`. LB stand-down inside for 189/190 (13505) |
| `StopHornJust` / `StopHornDown` | 13471 / 14530 | **0+2** | normal + disabled | 86 only |
| Headlight sample | 8711–8714 | **0 only** | normal + disabled | **74 only** — the dedicated group-0 disabled-aware sample (the HeadlightTick fix); `CtrlDown(74)` is never used |
| `WelcomePadJust/Down` | 38651/38657 | **0+2** | normal + disabled | the 59-id dismiss census |
| Backup opener (inline) | 39117–39122 | **0+2** | normal + disabled | 190, four-variant shape written out |
| `StopPlaceAxis` | 14790ff | 0, 2 | `GET_DISABLED_CONTROL_NORMAL` | stick axes 30/31 + 59/60 (analog, not edges) |
| MG gate | 24004–24005 | 0, 2 | `IS_CONTROL_ENABLED` | **188 only** — `!IS_CONTROL_ENABLED(0,188) \|\| !IS_CONTROL_ENABLED(2,188)`; **172 and 27 are never gate terms** (DutyPhoneTick disables them itself on duty — gating on them would kill the opener) |

Findings from the census:

- **No remaining group-2-only read of 189/190 exists.**
  Every 189/190 read in the tree funnels through
  `CtrlJust/CtrlDown` (widened), `StopPadJust` (0+2), or
  the inline Backup-opener shape (0+2). The G-11 fix is
  complete and has a side effect the register has not
  caught up with: **G-01's premise is stale** — DoorLock's
  toggle (5562) reads `CtrlJust(kCtrlRight)`, which since
  the G-11 fix returns the group-0 edge for 190, so the
  toggle is no longer group-2-only. Booked as F10
  (register hygiene, not a code defect).
- **74 is read at exactly one site**, the dedicated
  sample (8711). No generic-helper read of 74 exists.
- `CompUpJust` (23947–23949) = `StopPadJust(188) ||
  StopPadJust(172) || StopPadJust(27)` — pressed +
  disabled-pressed variants on all three ids, groups 0+2,
  via the helper. It is **load-bearing against
  DutyPhoneTick**: on duty 27/172 are disabled every
  frame, so only the disabled-variant reads can see the
  opener press at all. The MG gate is evaluated on 188
  before the opener fires and a gated press logs one
  `compulink gate blocked mg-open` line instead of
  opening (24004–24020).
- Welcome consumption: `CtrlJust`, `StopPadJust` and
  `StopHornJust` all return false while `g_welcomeGate`
  holds (1961, 13472, 13495); `CtrlDown` deliberately
  stays truthful and the two duration classifiers carry
  the welcome term in their own gates (8347, 8658) with
  the silent-drop class on gate entry. Run's menu/opener
  ladder is skipped outright while the gate holds
  (39058).
- One group-2-only survivor outside the D-pad family:
  **Locker Face Camera, `CtrlJust(26)`** — booked as F9.

---

## 4. Menu topology

`kMenuPageCount = 25` (2237), pages 0–24.
`MenuFamilyOf` (2238ff), `MenuPageInMenu` (2252ff),
`MenuCurRows` (2175ff), `DrawMenu` row arms (2865ff) and
`MenuTick` dispatch (2400ff) were cross-checked page by
page: **the row-count function, the render arm and the
activate dispatch name the same function family for every
live page.**

| Page | Name | Family | Rows (source) | Cycle |
|---|---|---|---|---|
| 0 | Police Locker | 4 | 10 off duty / 2 on (`LockerMenuRowCount`) | own strip slot (CHARACTER OPTIONS), no tabs |
| 1 | DLS | 0 | 4 (`DlsMenuRowCount`) | **in NO cycle** — `MenuPageInMenu(1)==false`; render/dispatch arms remain as defensive defaults (register C-03 class) |
| 2 | — retired (Garage scene) | 0 (default) | — | excluded explicitly; **no assignment site exists** |
| 3 | Pullover | 1 | 10 | family of one — no cycle |
| 4 | Ped (Stop The Ped) | 2 | 7 | ped cycle |
| 5 | Vehicle | 3 | 3 | vehicle cycle |
| 6 | Search | 3 | 5 | vehicle cycle |
| 7 | — retired (Driver subpage) | 0 (default) | — | excluded explicitly; **no assignment site exists** |
| 8 | Tests | 2 | 4 | ped cycle |
| 9 | — retired (Character; locker absorbed it) | 4 | — | `MenuPageInMenu(9)==false` explicitly; **no assignment site exists** |
| 10 | Scene (Traffic Mgr) | 0 | 14 | **main cycle** |
| 11 | Traffic Stop | 5 | 9 | traffic-stop cycle |
| 12 | Info | 5 | 7 | traffic-stop cycle |
| 13 | Tools | 0 | 10 (`6 + DlsMenuRowCount`) | **main cycle** |
| 14 | Custody | 2 | 9, +1 while transport-cancel row visible | ped cycle |
| 15 | Dispatch | 0 | 6, +1 per live suggestion (≤8) | **main cycle** |
| 16 | Callout | 6 | 1 + actions (≤11) | family of one |
| 17 | Assist | 7 | 6 | backup cycle |
| 18 | Pursuit | 7 | 7 | backup cycle |
| 19 | Tactical | 7 | 9 | backup cycle |
| 20 | Services | 7 | 4 | backup cycle |
| 21 | Units | 7 | `BackupUnitRowCount() + 3` | backup cycle |
| 22 | Callout Manager | 8 | 1 + window (≤18, `kMgrWindow = 17`) | **in NO cycle, not even its own** |
| 23 | Questions | 5 | 7 | traffic-stop cycle |
| 24 | Info (ped) | 2 | 7 | ped cycle |

- **Retired pages 1, 2, 7, 9: verified never reassigned.**
  A census of every `g_menu.page =` site (10847, 14832,
  15512–17697, 18607ff, 20069, 30959, 31119, 31811,
  39084–39137, plus `MenuSetPage`'s skip-by-`MenuPageInMenu`)
  contains no assignment to 1, 2, 7 or 9.
- **Main cycle = pages 10 / 13 / 15 only** (family 0's
  live set). Family 1 (Pullover) and family 8 (Manager)
  are in **no cycle**: each is a family of one,
  `MenuMenuCount()==1`, no tab strip, LB/RB wrap to self.
- **Geometry** (DrawMenu, 3040ff): page 22 wide —
  `w = 0.70`, `valueX = x + w − 0.20`; page 23 enlarged —
  `w = 0.320`, rows at scale 0.42 on pitch 0.052, band
  0.050, footer/hint 0.32; **all other pages standard** —
  `w = 0.265`, `valueX = x + 0.100`, pitch 0.040, row
  0.33, band 0.038. (Page 23's value column sits at
  `x + w − 0.075`, its values being the two short words
  Ask/Asked.) Row cap `kMenuMaxDisplayRows = 18` (1894)
  clamps both the tick and the draw.
- **Questions return target:** defaults 11/6 (1926–1927);
  the Traffic Stop entry records `qReturnPage=11,
  qReturnRow=6` (18607–18608 — row 6 **is** its Ask
  Questions row, verified against `TrafficStopMenuRow`);
  the Ped entry records `4 / 2` (17857–17858 — row 2
  **is** its Ask Questions row, verified against
  `PedMenuRow`). B on page 23 restores both (2328–2331)
  before the generic B-close.
- **B behaviour:** info pages 12 and 24 have **no
  intercept** — they fall through to the generic
  `CtrlJust(kCtrlCancel)` close at 2333, i.e. B closes to
  the game (their render arms are readout-only and
  MenuTick gives them no dispatch, 2475ff/2480ff).
  Manager page 22: MenuTick intercepts the page whole
  (2305–2310) before every generic exit; **both** of its
  exits — B / LB+Up in `CalloutMgrMenuTick` (31163) and
  A on an entry (`CalloutMgrActivateEntry`) — land on
  Dispatch page 15 (`CalloutMgrBackToDispatch`, 31119).
  No path leaves the menu from page 22.

---

## 5. Slider census

`MenuRowIsSlider` (2808–2843) cross-checked against every
adjust handler reachable from MenuTick's dispatch
(2400–2520), `CalloutMgrMenuTick`, and the selector
scene's input (11648ff). Draw side: slider rows draw the
three-piece compose (`< value >`, one shared fit over the
composed span) at exactly the census rows in `DrawMenu`
(3170ff) and in `SceneDrawPanel` for its own set.

| Page | Slider rows (census) | Adjust handler | Match |
|---|---|---|---|
| 0 Locker (off duty) | 0, 2–8 | `LockerMenuAdjustRow`: 0 Outfit, 2–7 uniform, 8 Inventory | ✓ (row 1 = action-on-adjust, see F5) |
| 1 DLS | 0, 1 | `DlsMenuAdjustRow` (8826) | ✓ |
| 13 Tools | 0–7 | `ToolsMenuAdjustRow` (27745): 0–5 tools, 6–7 via DLS rows 0–1 | ✓ exact — rows 8 (Vehicle readout) / 9 (Fleet Test) correctly excluded |
| 3 Pullover | 2, 3, 5, 6, 7, 8 | `PulloverMenuAdjustRow` (18444) | ✓ |
| 4 Ped | 1 (Question) | `PedMenuAdjustRow`: row 1 only | ✓ |
| 11 Traffic Stop | 3 (Offence) | `TrafficStopMenuAdjustRow`: row 3 only | ✓ |
| 8 Tests | 2 (Offence) | `TestsMenuAdjustRow`: row 2 only | ✓ |
| 10 Scene/TM | 0, 2, 3, 7, 10, 11 | `TmMenuAdjustRow` (20624) | **✗ row 13 also adjusts (F5)** |
| 15 Dispatch | 0, 1 | `DispatchMenuAdjustRow` (30923) | ✓ |
| 17–21 Backup | `BackupRowIsToggle` rows | `BackupMenuAdjustRow` (36355) — the same predicate set, page by page | ✓ |
| 22 Manager | 0 (Filter) | `CalloutMgrMenuTick` Filter arm (31196ff) | ✓ |
| 5, 6, 12, 14, 16, 23, 24 | none | no adjust dispatch exists | ✓ |
| Selector scene (not a menu page) | rows 0, 1, Color (drawn set, 11502) | Left/Right cycles 0/1/Color; **extra rows also toggle on Left/Right** (11690ff) | **✗ extras adjust without chevrons (F5)** |

**No dead slider exists in the tree**: every row the
census names has a working adjust path (the G-08/G-11
class is absent). The mismatch direction is the reverse
— three adjust-capable rows draw **without** chevrons
(F5). All handlers wrap or flip; no clamped row exists,
so no chevron is ever wrongly lit/dimmed.

---

## 6. Fit proofs

Method: the tree's own metrics — `MenuCharEm` table
(2617), `MenuTextEm` (2699), `MenuFitScale` (2704),
`kMenuK = 0.034` (worst case; hardware-calibrated
0.0306–0.0326). Recomputed independently in Python from
the same advance table. **Floor** = 90% of the surface's
base scale — the only floor stated in-tree (the pursuit
panel's "10% floor (0.243)" at 38311). `MenuFitScale`
guarantees no string ever clips on any fitted surface;
the question below is only how far below base a string
shrinks.

| Surface | Binding string | em | Fit scale (base) | Verdict |
|---|---|---|---|---|
| Menu rows, standard (label budget 0.082) | "Call Vehicle Insurance" (p5) | 9.95 | **0.242** (0.33) | below floor 0.297 — F6 |
| | "Request Tow Service" (p5) | 9.50 | **0.254** (0.33) | below floor — F6 |
| | "Responded (lifetime)" (p15) | 9.23 | **0.261** (0.33) | below floor — F6 |
| | "Search The Vehicle" (p5) | 8.73 | **0.276** (0.33) | below floor — F6 |
| Menu rows, standard (value budget 0.157) | longest values (loadouts, station composites) | ≤8.8 | 0.33 full | ✓ |
| Menu title, standard (budget 0.247, font-0 bound) | "LSPDNX - TRAFFIC STOP" | 12.22 | 0.594 (0.64) | ✓ above floor 0.576; font 4 is narrower in reality, so this is a conservative bound |
| Menu footer (budget 0.247) | DLS no-vehicle line | 36.96 | **0.197** (0.25) | below floor 0.225 — F6 (already the documented MENU-CHROME compromise) |
| | DLS locating line | 35.13 | **0.207** (0.25) | below floor — F6 (same documented compromise) |
| | all other footers + both hint lines | ≤20.4 | 0.25 full | ✓ |
| Page 22 (label budget 0.482 / tag budget 0.192) | "Roadway Hazard - Person In Traffic" / "T4 - needs Choreography" | 15.89 / 11.39 | 0.33 / 0.33 full | ✓ nothing on the page shrinks (matches the in-source proof at 3055ff) |
| Page 23 (label budget 0.227) | "Do you know why I stopped you?" | 14.67 | 0.42 full (raw fit 0.455) | ✓ |
| Tabs (no fit scaling; centred `DrawTextC` at 0.30) | widest tab per family ("Traffic Stop" 5.11 em = 0.052 in a 0.071 cell; "Services" 0.039 in 0.0426) | — | fixed 0.30 | ✓ every tab fits its cell |
| CompuTeLink computer (pw 0.70) | longest table name 31.9 em / detail 37.1 em (in-source census, 23675ff) | — | rows 0.38, detail 0.28 via fit | ✓ |
| CompuTeLink tablet filings (wide geometry, valOff 0.450) | worst citation item 33.51 em | 33.51 | raw fit 0.383 ≥ base 0.38 | ✓ full scale (matches in-source proof) |
| CompuTeLink person card (colBudget 0.199 comp / 0.139 tablet) | DOB line "DOB 12 September 1985 · Age 28 · Female" | 20.01 | **0.293** (0.34) | shrinks 14% — marginally below the 90% floor (0.306); name (font-4, fit on font-0 metrics) and WANTED line fit full |
| | card rows (right column, valOff 0.210 comp / 0.130 tablet) | — | 0.38 via fit against the column budgets | ✓ |
| Callout dispatch panel (w 0.238, budget 0.222) | longest call name 15.67 em / objective 17.06 em | — | render 0.144 / 0.157 wide at full 0.27 | ✓ nothing shrinks |
| Pursuit panel (w 0.300, budget 0.284) | maximal status line 31.79 em | 31.79 | 0.263 (0.27) | ✓ inside its own stated floor (0.243) |
| ALPR cards (w 0.148) | longest reason "Owner: licence suspended" 11.78 em | 11.78 | renders 0.120 at 0.30 | ✓ |
| Corner hints (no fit; width from `CornerHintEm`, token = 1.1 em) | TM placement line (2 tokens) | 15.32 | bar w = 0.198 at 0.35 | ✓ all hint lines ≤0.20 wide, top-left, no clip mechanism needed |
| Welcome screen (fixed scales, **no MenuFitScale**) | "Speak / interact" + note ends at x 0.452 vs bind column 0.545; CompuTeLink note ends 0.505; duty line 32.13 em = 0.371 wide centred in the 0.620 panel | — | fixed 0.36 / 0.34 | ✓ verified geometrically; the margin on the CompuTeLink row is the tightest (0.040) |

**Fit verdict:** nothing clips anywhere. Sub-floor
shrinkage is confined to F6's menu labels, the two
already-documented DLS footers, and the person-card DOB
line (0.293 vs a 0.306 floor — reported inside F6's
evidence, not separately graded).

---

## 7. Draw accounting

Counting unit (the census's own): `DrawText/DrawTextC/
DrawTextF` = **8 HUD natives** each; rect/sprite = 1
GRAPHICS call; a TXD-loaded check = 1 native.

**Tools surfaces — recount from the pinned source**
(the radar panel of the old census is **gone**: the
presentation rework at 28440ff replaced it with one
bottom-centre line):

| Surface | Count |
|---|---|
| `ToolsDrawRadarReadout` (28451) | 1 text = **8** |
| `ToolsDrawAlpr` idle (28565ff gate) | TXD check = **1** |
| ALPR alert card | panel 1 + accent 1 + 3 texts ×8 = 26 (+1 TXD check) |
| ALPR ticker card | rect 1 + plate 8 + quadrant 8 + chip 1 = **18/card**, max 6 reads = 108 |
| **Tools worst (radar + alert + 6 reads)** | 8 + 1 + 26 + 108 = **143** |
| **Tools typical cruise (radar on, 2 reads, no alert)** | 8 + 1 + 36 = **45** |

The recount **matches the brief's post-diet figures
exactly (worst 143, cruise 45)**. The in-tree
`docs/CR3-DRAW-CENSUS.md` §1 still carries the pre-diet
panel (205 worst / 99 cruise) and §2 rows for surfaces
that no longer exist in that form — booked as F7
(documentation only; **no source growth**).

Coexistence arithmetic (same frame, from source gates):

- Custody route markers (+3: 2×DRAW_MARKER +
  GET_ENTITY_COORDS) are **not** a Tools suspend term —
  driving ceiling 143 + 3 = **146**.
- A corner hint (+9: 1 rect + 1 text) can post on a
  driving frame (custody dropoff prompt) — arithmetic
  ceiling **155**. The Tools radius marker (+1) cannot
  add: it draws only while the Tools page is open, which
  suspends the panels.
- Pursuit panel: panel 1 + TXD 1 + accent 1 + 2 texts
  = **19** (suspends Tools). Dispatch objective panel:
  panel 1 + TXD 1 + accent 1 + 3 texts = **27**
  (suspends Tools). Both live together (callout-born
  pursuit): 46, with the pursuit panel stacked above
  (§8).
- `DrawMenu` worst frame (page 22, 18 rows): 3 prims +
  title 8 + rows 18×16 + slider row extra 16 + footer
  16 = **331**. Largest tabbed frame (Backup family,
  9 rows, 5 tabs): ≈ **298**. Selector panel worst
  (16 rows + right-justified overlay texts at 11
  natives each): ≈ **353**. CompuTeLink shell ≈ **213**
  (computer, card page, 9 rows) / ≈181 (tablet, 7 rows).
  Welcome screen: 29 items = 23 texts ×8 + 6 prims +
  1 TXD check = **191** for its once-per-session life.
  All of these are mutually exclusive with the Tools
  panels (suspend terms) and with each other.
- Corner hint while shown: **9** (matches MENU-CHROME's
  stated cost); 0 when no context posts.

**Draw verdict:** no growth anywhere against the
post-diet baseline; the CR-03-relevant driving regime is
at 143 worst / 45 cruise, down from the pre-diet
205 / 99 the in-tree census still prints.

---

## 8. Chrome

- **Selection band — verified in the ONE shared
  renderer:** `DrawMenu` draws the selected row as
  rect (233, 237, 241) with label **and** value text in
  (22, 26, 32) (3149, 3158–3161), plus the (140, 200,
  255) accent tick. `SceneDrawPanel` replicates the
  same treatment exactly (11493ff). One deviation:
  the CompuTeLink shell's own renderer keeps the older
  chrome-blue band (32, 98, 170) with white text
  (23880ff) — its own documented design system, booked
  as observation F11, not a renderer fork of DrawMenu.
- **`MenuFitScale` constants — verified:** title 0.64
  font 4 (3099), panel w 0.265, row 0.33, footer 0.25,
  tabs 0.30, pitch 0.040, row cap 18 (1894, 3040ff).
  Tab strip: band (16, 22, 33), active cell (32, 98,
  170) + (140, 200, 255) underline, LB/RB keycap chips
  in the 0.026 end slots when the cycle holds >1 page.
- **Corner-hint bar — verified:** black rect alpha
  **128** (`kHintBgAlpha`), left edge **x 0.010**, centre
  **y 0.028**, height **0.036**, text scale **0.35**,
  inset 0.008 (2737ff). Semantics: `CornerHintPost`
  overwrites the single slot and stamps it with
  `g_frameNo`; `CornerHintDraw` runs once at the end of
  Run's loop and draws only if the stamp equals the
  current frame — **last post in the frame wins**, a
  stale post can never draw (2774ff, 39210ff).
- **Live panels — verified:** both bottom-anchored with
  bottom edge **0.790**; dispatch panel **w 0.238**,
  rows at **0.27** (31847ff); pursuit panel **w 0.300**,
  rows at 0.27, and the **stacking rule in code**: when
  the dispatch panel is also drawable the pursuit panel
  shifts up by the dispatch height + 0.006 gap (38317ff).
  Both draw "DISPATCH"/title + line through
  `MenuFitScale`; draw counts unchanged by the rework
  (27 / 19, §7).

---

## Findings

### Crash
None found in Area I.

### Leak

**F2 — Placement sessions do not stand down the DLS /
headlight classifiers, and neither placement capture
suppresses the D-pad — Latent.**
Evidence: the DLS classifier's gate (8347) is
`driving && cur == in.veh && !g_menu.open &&
!CompShellOpen() && !g_welcomeGate` — no
`g_place.active` / `g_tm.placing` term; HeadlightTick's
gate (8655ff) is the same shape. Neither
`StopPlaceCapture` (14723) nor `TmPlaceCapture` (19878)
disables 189, 190 or 74. Both placements are reachable
while seated — StopPlaceTick's own comment calls the
seated officer "exactly the normal case" (14850ff, the
59/60 axis merge exists for it), and `TmPlaceStart` has
no on-foot gate (the Scene page opens in a car via
LB+Up). Scenario: placing a Mark Position marker or a
TM prop from the driver's seat, tap D-pad Left → DLS
stage cycles under the editor; tap D-pad Right →
headlight tap fires on release. The game actions are
suppressed (the classifiers own them), so nothing
reaches the game — what leaks is the *mod's own*
lighting state changing underneath a modal editor whose
captures claim the pad.

**F3 — Menu capture lacks the melee aliases 263/264
that two sibling captures carry — Latent.**
Evidence: `MenuCaptureInput`'s B family is
{202, 45, 140, 141, 142, 80, 177} (2145–2151) — no
`kCtrlMeleeAttack1/2`. `StopComboSuppressMelee`
(17537–17547) and `TmPlaceCapture` (19915–19916) both
disable 263/264 alongside 140–142, on the stated
reasoning that which alias the port binds "is not
decidable from the headers". MENU-CHROME documents the
menu capture's exclusion as deliberate (unverified
binding), but the G-13 lesson is exactly this shape: an
alias carried in one capture and missing in another is
a leak if the missing one is the bound one. Scenario
(only if the port binds melee to 263/264): A or B in
any menu throws a melee attack behind the menu.

**F8 — Selector opening frame runs no capture —
minor, one frame.**
Evidence: every menu opener calls `MenuCaptureInput()`
on its opening frame (39085, 39115, 39138, 10849,
15874ff, 31813); `SceneOpen` (10974) does not, and
`GarageSceneTick`'s active half — which captures every
frame (11589) — first runs on the *next* tick, its
prompt half having returned after `SceneOpen` (11585).
Scenario: on the single opening frame, D-pad Right's
game aliases (46 INPUT_TALK et al.) are live; the press
is the opener itself, so exposure is one frame and one
button. (`CompOpen` has the same shape, but its button
— Up — is already covered on that frame by
`DutyPhoneTick`'s 27/172 suppression on duty, and the
shell is on-duty-only.)

### Logic

**F1 — Booking confirm press also fires the headlight
tap (register G-02, still open in the pinned tree).**
Evidence: `HeadlightTick`'s gate (8655ff) has no
custody/booking term; it runs before `CustodyTick` in
Run's frame order; the dropoff booking press is
`StopPadJust(kCtrlRight)` while seated (27171). The
same physical D-pad Right press presents as control
190 to the booking read and as control 74 to the
headlight sample. Scenario: seated at a dropoff with a
prisoner, tap Right to hand over → booking starts and
the headlights toggle on the release frame. Bounded,
visible, no state corruption. (Carried from the
register; verified not fixed in this pin.)

**F4 — Custody Right-presses and the callout scene
opener do not yield to each other — Latent.**
Evidence: CustodyTick's cells booking (27178) and
tackle (27185) check `!StopPedHolds() &&
!StopWalkupHolds()` but not `CalloutHolds()`;
CalloutsTick's scene opener (31809) checks
`CalloutHolds()` + LB but not `CustodyHolds()` or the
book stage. CustodyTick runs earlier in Run's order, so
its action fires first and does not close the frame to
the opener. Scenario: a Right press at a callout scene
anchor that simultaneously satisfies the cells context
(MRPD cells point within the scene's 6 m, arrested
prisoner in reach) books the prisoner **and** opens
the Callout page on the same press; the sprint-tackle
form (tackling the scene's fleeing ped at the anchor)
has the same shape. Contrived geometry, but it is the
double-fire class §1 otherwise proves absent.

**F9 — Locker Face Camera reads R3 group-2-only —
Latent (watch).**
Evidence: `CtrlJust(kCtrlLookBehind)` at 10770;
`CtrlJust` widens to group 0 for 189/190 only (1975),
so id 26 is read on group 2 (normal + disabled)
alone, inside a menu/scene context — the G-11 class
shape. No hardware record either way was found in the
docs read; the welcome census reads 26 four-variant
(38622), which proves the tree treats the group-0 read
as meaningful elsewhere. If the group-2 R3 edge does
not report in the locker scene, Face Camera is dead
and silent. Watch item, not a verified defect.

### Cosmetic

**F5 — Three adjust-capable rows draw without slider
chevrons (the reverse of the dead-slider class).**
(a) TM page 10 row 13 "DUI Checkpoint":
`TmMenuAdjustRow` case 13 cycles the layout via
`ChkMenuAdjustLayout` (20654), but `MenuRowIsSlider`
case 10 (2835ff) omits row 13 — Left/Right works,
nothing advertises it. (b) Locker row 1 "Last Duty
Outfit": Left/Right (and A) wear the stored look via
`LockerMenuAdjustRow` row 1 (10409ff); the census
deliberately classes it an action row. (c) Selector
scene extra rows: Left/Right toggles the extra
(11690ff) but `SceneDrawPanel`'s slider set is
{0, 1, Color} only (11502). All three are
Left/Right-duplicates-A toggles, so the affordance is
under-advertised, never wrong.

**F6 — Fit shrinkage below the 90%-of-base floor on
four menu labels and the two DLS footers.**
Numbers in §6: "Call Vehicle Insurance" 0.242,
"Request Tow Service" 0.254, "Responded (lifetime)"
0.261, "Search The Vehicle" 0.276 against base 0.33 /
floor 0.297 (all on the standard label budget 0.082);
DLS footers 0.197 / 0.207 against base 0.25 / floor
0.225 — the footers are the compromise MENU-CHROME
already flags on the record; the four labels are not
flagged anywhere. Nothing clips (`MenuFitScale` lands
every line on its limit); the person-card DOB line
(0.293 vs floor 0.306) is the same class, marginal.

**F7 — `docs/CR3-DRAW-CENSUS.md` is pre-diet.**
Its §1 counts the retired radar panel (worst 205,
cruise 99, "FLAGGED hint"), §2 lists the retired
per-frame offer help prompt (3/frame — the offer is
now a one-shot feed card) and context prompts at
3/frame (now the 9-call corner hint), with line
references to the pre-rework tree. The pinned source
recounts to worst 143 / cruise 45 (§7). Documentation
only; the source is the better state.

**F10 — Register G-01's premise is stale (hygiene).**
G-01 states DoorLock's toggle reads group-2-only via
`CtrlJust`; since the G-11 fix, `CtrlJust` returns the
group-0 edge for 189/190 (1975–1977), so the toggle at
5562 reads groups 2+0 today. The register entry should
be retested/closed on that basis rather than waiting
for a DoorLock-specific fix that the G-11 change
already delivered as a side effect.

**F11 — Observation: two selection treatments
coexist.** DrawMenu + the selector use the light band
(233, 237, 241) / dark text (22, 26, 32); the
CompuTeLink shell keeps the chrome-blue band
(32, 98, 170) / white text (23880ff). Each is
internally consistent and documented in its own
section; noted only because §8's "one shared renderer"
statement is true of the menu family, not of every
surface in the mod.

---

## Per-section verdicts

1. **Combo ownership — PASS with two booked overlaps**
   (F1, F4). Every chord has exactly one consumer;
   `CtrlJust(kCtrlLeft)` has exactly one direct site;
   LB+Up assigns page 13 unconditionally; the DPadLeft
   classifier's LB term is present and correct.
2. **Captures vs aliases — PASS with two latent gaps**
   (F2's D-pad hole in placement, F3's 263/264). Both
   placement captures verified to carry the **full**
   LB/RB alias blocks post-RB-fix, in groups 0+2, plus
   the replay (G-12) and wheel families. Menu capture =
   49 ids + replay, blocks complete. DutyPhoneTick =
   27 + 172–186 complete.
3. **Edge reads — PASS.** No group-2-only 189/190 read
   remains; 74 has exactly one dedicated group-0
   disabled-aware sample; `CompUpJust` and the MG gate
   (188 first term, 172/27 never terms) verified as
   specified. One watch item (F9, R3).
4. **Topology — PASS.** 25 pages enumerated; families,
   cycles (main = 10/13/15; families 1 and 8 in no
   cycle), retired pages (1/2/7/9 never assigned),
   page 22/23 geometry, qReturnPage/qReturnRow
   (11/6 and 4/2, both landing on their Ask Questions
   rows), and B behaviour (12/24 close to game; 22's
   both exits → Dispatch 15) all verified in source.
5. **Sliders — PASS, reverse mismatch only (F5).**
   No dead slider; three adjust-capable rows lack
   chevrons.
6. **Fit — PASS (no clipping anywhere), F6 booked.**
   All surfaces recomputed on the tree's metrics;
   sub-floor shrinkage is confined to four labels, the
   two documented DLS footers, and the marginal DOB
   line.
7. **Draw accounting — PASS.** Source recount matches
   the post-diet baseline exactly (worst 143, cruise
   45); coexistence ceiling 155 arithmetic; no growth.
   The in-tree census doc is stale (F7).
8. **Chrome — PASS.** Light selection band with dark
   text in the one shared DrawMenu renderer; all
   MenuFitScale constants, the corner-hint bar
   (alpha 128, x 0.010, centre y 0.028, h 0.036, text
   0.35, last-post-wins + frame stamp) and the live
   panels (bottom 0.790; dispatch w 0.238 rows 0.27;
   pursuit w 0.300 + stacking rule) verified at their
   sites.
