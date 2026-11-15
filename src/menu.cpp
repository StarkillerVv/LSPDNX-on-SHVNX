// LSPDNX — Menus: the paged menu engine, every page's row
// providers, and the corner hint.
// Split unit (docs/MAIN-CPP-SPLIT-PLAN.md): code moved by pure
// code motion from main.cpp (Menus + corner hint sections).
#include "core.h"
#include "dls.h"
#include "menu.h"
#include "pullover.h"
#include "custody.h"
#include "duty.h"
#include "btnicons.h"
#include "megaphone.h"

// ---------- Menus --------------------------------------------------------------
// Paged menus, opened/closed with LB held + D-pad Up just pressed
// (this loop is the combo's only toggle owner) — except the duty
// flow menu, which opens from the locker-room prompt (Phase 4).
// Pages switch on LB / RB just pressed ONLY — there is no Page
// row (round-2 chrome, StarkillerVv, 2026-10-18): the tab strip
// under the title bar names the cycle and carries LB/RB chips in
// its end slots, and display rows are the page's own content rows.
// Opening lands the selection on the page's first row; a page flip
// keeps the selection at the same row index, clamped to the new
// page's row count (MenuSetPage). The duty flow rows follow the
// flow's own order: status, agency, character, go on/off duty.

// Display-row capacity of the menu panel (content rows only).
// The honest ceiling is set by the strip-shown geometry: panel
// bottom = firstRowY + (n-1)*0.040 + 0.090 must stay on screen
// with the second footer line inside it. Round 2's band gave
// 19; round 3's taller title band (+0.014 on firstRowY) costs
// exactly one row — n = 18 lands the bottom at 0.969 with the
// footer inside, n = 19 pushes the bottom to 1.009 and the
// second footer line off the screen (MENU-CHROME.md, Round 3).
// Section 21's subpage split keeps every page well under it.
MenuUi g_menu;

const char* MenuPageName(int32_t page) {
    // The tab strip is narrow and its text is not fit-scaled, so
    // the Stop The Ped page tabs as "Ped"; its title bar carries
    // the full name (DrawMenu).
    return page == 1 ? "DLS"
           : page == 13 ? "Tools"
           : page == 3 ? "Pullover"
           : page == 4 ? "Ped"
           : page == 5 ? "Vehicle"
           : page == 6 ? "Search"
           : page == 11 ? "Traffic Stop"
           : page == 12 ? "Info"
           : page == 24 ? "Info"
           : page == 23 ? "Questions"
           : page == 8 ? "Tests"
           : page == 14 ? "Custody"
           : page == 15 ? "Dispatch"
           : page == 16 ? "Callout"
           : page == 22 ? "Manager"
           : page == 17 ? "Assist"
           : page == 18 ? "Pursuit"
           : page == 19 ? "Tactical"
           : page == 20 ? "Services"
           : page == 21 ? "Units"
           : page == 9 ? "Character"
           : page == 29 ? "Megaphone"
           : page == 10 ? "Scene"
                       : "Duty";
}

bool CtrlJust(int32_t action) {
    if (g_welcomeGate) return false; // welcome screen consumption
    if (PAD::IS_CONTROL_JUST_PRESSED(2, action) ||
        PAD::IS_DISABLED_CONTROL_JUST_PRESSED(2, action))
        return true;
    // D-pad Left/Right (189/190): on this port the frontend
    // group's left/right edges do not fire in the mod's menu /
    // scene contexts — every slider that read them group-2-only
    // was dead on hardware (the Vehicle Selector's Vehicle row,
    // 2026-10-19; the menu and locker rows share the read),
    // while the same physical presses read through the
    // groups-0+2 helpers (StopPadJust) fired fine at the duty /
    // garage prompts. Add the group-0 read for these two
    // actions only; every other action keeps its group-2-only
    // semantics (AUDIT-FLAW-REGISTER G-11).
    if (action == kCtrlLeft || action == kCtrlRight)
        return PAD::IS_CONTROL_JUST_PRESSED(0, action) ||
               PAD::IS_DISABLED_CONTROL_JUST_PRESSED(0, action);
    return false;
}
bool CtrlDown(int32_t action) {
    if (PAD::IS_CONTROL_PRESSED(2, action) ||
        PAD::IS_DISABLED_CONTROL_PRESSED(2, action))
        return true;
    if (action == kCtrlLeft || action == kCtrlRight)
        return PAD::IS_CONTROL_PRESSED(0, action) ||
               PAD::IS_DISABLED_CONTROL_PRESSED(0, action);
    return false;
}
// Just-pressed, then held-repeat (280 ms initial, 70 ms repeat).
bool NavStep(int32_t action, int32_t& nextRepeat) {
    const int32_t now = MISC::GET_GAME_TIMER();
    if (CtrlJust(action)) { nextRepeat = now + 280; return true; }
    if (CtrlDown(action) && now >= nextRepeat) { nextRepeat = now + 70; return true; }
    return false;
}
int32_t DisplayAgency() {
    return g_core.agencyExplicit ? g_core.selAgency : g_core.agency;
}
// (CanEditSelection died with the locker Agency row: selection
// edits are the locker's own rows now, each gated on the
// off-duty frame inside LockerMenuAdjustRow.)

// (The old MenuAdjust agency slider is gone: the Police
// Locker's Agency row adjusts through LockerMenuAdjustRow,
// same SET_AGENCY invoke.)
void MenuActivateDuty() {
    if (FleetTestActive()) {
        // A duty change swaps the player model + loadout; doing it
        // under the fleet test's walk would invalidate the run.
        Notify("Fleet test running - finish or abort it first");
        return;
    }
    Ped ped = 0;
    if (!PlayerReady(ped)) return;
    int32_t st = 0;
    if (!DutyPointContext(ped, true, kDutyPointRange, st)) {
        Notify("LSPDNX: Step into the locker room marker to change duty");
        return;
    }
    const bool on = ScriptHook::invoke<int32_t>(LxApi::IS_ON_DUTY) != 0;
    ScriptHook::invoke<int32_t>(LxApi::SET_DUTY, !on);
    // The flow's job is done: close back to the game (LSPDFR's
    // locker room hands you over to the world in uniform / as a
    // civilian; the model swap stages in the background).
    g_menu.open = false;
}

// ---------- Megaphone (page 29, the main menu's last page) -------------------
// A thin caller only (StarkillerVv's future-proof addendum,
// 2026-11-09): the orders, the speech contexts and every
// speech call live in the dedicated megaphone subsystem
// (megaphone.cpp, behind MegaphonePlayOrder) — this file
// renders the page's rows from its accessors and forwards A
// to its play entry point. No speech logic here.

// The recording family, disabled in groups 0+2 — called by
// every input capture in the tree (the menu capture, both
// placement captures, the welcome screen's gate frames), so
// while ANY LSPDNX UI is up the game's recording prompt can
// never surface. Per-frame like every capture here: the moment
// no UI is up, nothing calls this and recording outside our UI
// is exactly vanilla.
void CaptureReplayControls() {
    PAD::DISABLE_CONTROL_ACTION(0, kCtrlSaveReplayClip, true);
    PAD::DISABLE_CONTROL_ACTION(2, kCtrlSaveReplayClip, true);
    PAD::DISABLE_CONTROL_ACTION(0, kCtrlReplayStartStop, true);
    PAD::DISABLE_CONTROL_ACTION(2, kCtrlReplayStartStop, true);
    PAD::DISABLE_CONTROL_ACTION(0, kCtrlReplayStartStop2, true);
    PAD::DISABLE_CONTROL_ACTION(2, kCtrlReplayStartStop2, true);
    for (int32_t id = kCtrlReplayBlockFirst;
         id <= kCtrlReplayBlockLast; ++id) {
        PAD::DISABLE_CONTROL_ACTION(0, id, true);
        PAD::DISABLE_CONTROL_ACTION(2, id, true);
    }
    PAD::DISABLE_CONTROL_ACTION(0, kCtrlReplaySnapmatic, true);
    PAD::DISABLE_CONTROL_ACTION(2, kCtrlReplaySnapmatic, true);
}

// The weapon wheel family, disabled in groups 0+2 — called
// ONLY by the two placement captures (TmPlaceCapture,
// StopPlaceCapture). Placement holds LB as a working modifier
// and RB is one press away; on this pad either bumper's hold
// surfaces through INPUT_SELECT_WEAPON (37), so the game's
// weapon wheel opened over the placement editor (his reports,
// 2026-10-19). Per-frame like every capture: the moment
// placement ends, nothing calls this and the wheel is exactly
// vanilla. No placement code reads any of these ids —
// placement's own bumper reads are the frontend ids (205/206)
// through CtrlJust/CtrlDown's disabled-aware path, untouched
// here — so placement input is fully functional throughout.
void CaptureWeaponWheelControls() {
    PAD::DISABLE_CONTROL_ACTION(0, kCtrlWeaponWheelUd, true);
    PAD::DISABLE_CONTROL_ACTION(2, kCtrlWeaponWheelUd, true);
    PAD::DISABLE_CONTROL_ACTION(0, kCtrlWeaponWheelLr, true);
    PAD::DISABLE_CONTROL_ACTION(2, kCtrlWeaponWheelLr, true);
    PAD::DISABLE_CONTROL_ACTION(0, kCtrlWeaponWheelNext, true);
    PAD::DISABLE_CONTROL_ACTION(2, kCtrlWeaponWheelNext, true);
    PAD::DISABLE_CONTROL_ACTION(0, kCtrlWeaponWheelPrev, true);
    PAD::DISABLE_CONTROL_ACTION(2, kCtrlWeaponWheelPrev, true);
    PAD::DISABLE_CONTROL_ACTION(0, kCtrlSelectWeapon, true);
    PAD::DISABLE_CONTROL_ACTION(2, kCtrlSelectWeapon, true);
}

// Input capture: while the menu is open, the game must not act on
// the four physical inputs the menu is driven with — LB / RB, the
// D-pad, A and B (StarkillerVv, 2026-10-18; this widens the
// 2026-10-17 menu-inputs-only set — triggers are explicitly NOT in
// it, his correction). Each physical input is resolved to EVERY
// control id that carries it in a gameplay context: in group 2 the
// pad surfaces under the frontend ids, in group 0 under context
// actions (sprint / reload on the face buttons, the phone family
// on the D-pad, drive-by aim / fire on the bumpers, and so on) —
// a frontend-only list leaked the phone and A/B actions on
// hardware (PHASE1-MENUCAPTURE2), so every alias is disabled, in
// both groups, on every frame the menu is open. Runs
// unconditionally at the top of every MenuTick — including frames
// that close the menu below — and on the frame the menu opens.
// Anything outside the four inputs (triggers, both sticks, X, Y,
// LS / RS) still passes through untouched, so the player can walk
// and work the camera with the menu up; note the enter-vehicle
// action rides on A, so boarding a car waits for the menu to
// close (exiting is on Y and still works). Disabling is per-frame,
// so closing the menu (stop calling this) hands the whole set
// straight back to the game. The menu's own reads use the
// disabled-control queries (CtrlJust/CtrlDown), which still see
// these controls, so navigation, LB/RB page cycling and the
// LB + Up close combo are unaffected; the bumper reads in Run()
// were switched to CtrlDown for the same reason (audit note in
// MENU-CHROME.md). The recording family rides along via
// CaptureReplayControls (2026-10-19): it is not one of the
// four inputs, but the prompt it drives surfaced under the
// menu on a plain navigation hold.
void MenuCaptureInput() {
    static constexpr int32_t kMenuCaptureIds[] = {
        // D-pad — frontend + gameplay aliases
        kCtrlDown,           // 187 INPUT_FRONTEND_DOWN
        kCtrlUp,             // 188 INPUT_FRONTEND_UP
        kCtrlLeft,           // 189 INPUT_FRONTEND_LEFT
        kCtrlRight,          // 190 INPUT_FRONTEND_RIGHT
        kCtrlPhone,          //  27 INPUT_PHONE (Up, group 0)
        kCtrlCellphoneUp,    // 172 (Up, group 0)
        kCtrlCellphoneDown,  // 173 (Down, group 0)
        kCtrlCellphoneLeft,  // 174 (Left, group 0)
        kCtrlCellphoneRight, // 175 (Right, group 0)
        kCtrlCellphoneScrollFwd,  // 180 (Up, in the phone)
        kCtrlCellphoneScrollBack, // 181 (Down, in the phone)
        kCtrlCharacterWheel, //  19 (Down, hold)
        kCtrlMultiplayerInfo, //  20 (Down)
        kCtrlTalk,           //  46 (Right)
        kCtrlDetonate,       //  47 (Left)
        kCtrlVehHotwireLeft, //  77 (Left)
        kCtrlVehHotwireRight, //  78 (Right)
        kCtrlVehNextRadio,   //  81 (Right)
        kCtrlVehPrevRadio,   //  82 (Left)
        kCtrlVehNextRadioTrack, //  83 (Right)
        kCtrlVehPrevRadioTrack, //  84 (Left)
        kCtrlVehHeadlight,   //  74 INPUT_VEH_HEADLIGHT (Right, in a
                             // vehicle) — added with the headlight
                             // control (PHASE2-DLS-MEMORY.md): with a
                             // menu open, D-pad Right must adjust
                             // rows, not toggle the headlights behind
                             // the menu (round-2 workstream 2)
        // A
        kCtrlAccept,         // 201 INPUT_FRONTEND_ACCEPT
        kCtrlSprint,         //  21
        kCtrlJump,           //  22
        kCtrlEnter,          //  23
        kCtrlCellphoneSelect, // 176 (in the phone)
        kCtrlPushbikePedal,  // 136
        kCtrlPushbikeSprint, // 137
        kCtrlParachuteDeploy, // 144
        // B
        kCtrlCancel,         // 202 INPUT_FRONTEND_CANCEL
        kCtrlReload,         //  45
        kCtrlMeleeLight,     // 140
        kCtrlMeleeHeavy,     // 141
        kCtrlMeleeAlternate, // 142
        kCtrlMeleeAttack1,   // 263 INPUT_MELEE_ATTACK1 — the
                             // legacy alias of LIGHT (dev_ng's
                             // own rename note at the constants);
                             // StopComboSuppressMelee and
                             // TmPlaceCapture both carry 263/264
                             // immediately after 140-142 on the
                             // "which alias the port binds is
                             // not decidable" reasoning, and this
                             // set lacked them (AUDIT-I F3,
                             // G-13 shape) — added 2026-10-20 in
                             // the siblings' position. (MENU-
                             // CHROME.md still documents the old
                             // exclusion as deliberate; that text
                             // is corrected in campaign item 16.)
        kCtrlMeleeAttack2,   // 264 INPUT_MELEE_ATTACK2 (= HEAVY)
        kCtrlVehCinCam,      //  80 (hold)
        kCtrlCellphoneCancel, // 177 (in the phone)
        // LB
        kCtrlLb,             // 205 INPUT_FRONTEND_LB
        kCtrlSelectWeapon,   //  37 (weapon wheel)
        kCtrlThrowGrenade,   //  58 (tap)
        kCtrlVehAim,         //  68 (drive-by aim)
        kCtrlVehFlyYawLeft,  //  89
        kCtrlParachuteBrakeLeft, // 152
        // RB
        kCtrlRb,             // 206 INPUT_FRONTEND_RB
        kCtrlCover,          //  44
        kCtrlVehAttack,      //  69 (drive-by fire)
        kCtrlVehHandbrake,   //  76
        kCtrlVehFlyYawRight, //  90
        kCtrlParachuteBrakeRight, // 153
    };
    for (int32_t id : kMenuCaptureIds) {
        PAD::DISABLE_CONTROL_ACTION(0, id, true);
        PAD::DISABLE_CONTROL_ACTION(2, id, true);
    }
    CaptureReplayControls();
}

// Row counts are content rows only — there is no Page row.
int32_t MenuCurRows() {
    if (g_menu.page == 1) return DlsMenuRowCount();
    if (g_menu.page == 13) return ToolsMenuRowCount();
    if (g_menu.page == 3) return PulloverMenuRowCount();
    if (g_menu.page == 4) return PedMenuRowCount();
    if (g_menu.page == 24) return PedInfoRowCount();
    if (g_menu.page == 5) return VehicleMenuRowCount();
    if (g_menu.page == 6) return SearchMenuRowCount();
    if (g_menu.page == 11) return TrafficStopMenuRowCount();
    if (g_menu.page == 12) return TrafficStopInfoRowCount();
    if (g_menu.page == 23) return TrafficStopQuestionsRowCount();
    if (g_menu.page == 8) return TestsMenuRowCount();
    if (g_menu.page == 14) return CustodyMenuRowCount();
    if (g_menu.page == 15) return DispatchMenuRowCount();
    if (g_menu.page == 16) return CalloutMenuRowCount();
    if (g_menu.page == 22) return CalloutMgrMenuRowCount();
    if (g_menu.page >= 17 && g_menu.page <= 21)
        return BackupMenuRowCount();
    if (g_menu.page == 0) return LockerMenuRowCount();
    if (g_menu.page == 10) return TmMenuRowCount();
    if (g_menu.page == 29) return MegaphoneRowCount();
    return kMenuRows; // page 0: the duty flow's four rows
}
// Menus and their pages (section 21 — StarkillerVv, 2026-10-18:
// "Vehicle tab, stop the ped, trafic stop are independent now.
// No more in the main menu"). There is no longer one paged menu:
// each feature owns a context-anchored menu, and Phase 4 took the
// last two pages out of the main menu the same way — duty lives
// at the locker room, vehicles at the garage scene — so the MAIN
// menu now holds the DLS page alone.
//   family 0 (main):    10 Scene, 13 Tools (the TM page joined
//                       the main menu on StarkillerVv's word,
//                       2026-10-18 — see TRAFFICMANAGER.md; the
//                       Tools page joined with Radar + ALPR and
//                       took the DLS rows in as its section —
//                       page 1 keeps its number and row code but
//                       left the cycle, RADAR-ALPR.md);
//                       15 Dispatch rides it too, and 29
//                       Megaphone closes it — the last page
//                       on the right (StarkillerVv, 2026-11-09)
//   family 1 (stop mgmt): 3 Pullover
//   family 2 (ped):     4 Ped, 8 Tests subpage, 14 Custody
//                       subpage (CUSTODY.md), 24 Info subpage
//                       (the section 18 amendment — the ped
//                       page's readouts, split like page 12)
//   family 3 (vehicle): 5 Vehicle, 6 Search subpage
//   family 4 (duty):    0 Duty flow, 9 Character subpage
//                       (retired), 25..28 retired (the EUP
//                       locker pages — Outfit Files / Outfits
//                       / Variations / Character — parked
//                       2026-10-21: src/parked/eup_parked.h)
//   family 5 (traffic stop): 11 Traffic Stop, 12 Info subpage,
//                       23 Questions subpage (section 26)
//                       (section 25 — the section 21 Driver
//                       subpage extracted into its own menu)
//   family 6 (callout): 16 Callout — the scene-interaction page
//                       (Dispatch, page 15, rides the MAIN menu:
//                       family 0, next to Scene and Tools)
//   family 7 (backup):  17 Assist, 18 Pursuit, 19 Tactical,
//                       20 Services, 21 Units — the independent
//                       LB + D-pad Right menu (BACKUP.md)
//   family 8 (manager): 22 Callout Manager — the temporary
//                       page off Dispatch's last row (prep 0b);
//                       a family of one so no cycle includes it
// MenuPageInMenu is the single source of truth for which pages
// the CURRENTLY OPEN menu cycles through: same family, and the
// page's own context holding. MenuSetPage skips by it and
// DrawMenu's tab strip names pages by it, so the two can never
// drift apart; the strip therefore shows only the open menu's
// own pages, and only when it has more than one.

                                     // 25..28 retired — parked EUP)
int32_t MenuFamilyOf(int32_t page) {
    if (page == 3) return 1;
    if (page == 4 || page == 8 || page == 14 || page == 24) return 2;
    if (page == 5 || page == 6) return 3;
    if (page == 0 || page == 9) return 4;
    if (page == 11 || page == 12 || page == 23) return 5;
    if (page == 16) return 6;
    if (page >= 17 && page <= 21) return 7; // Backup (BACKUP.md)
    if (page == 22) return 8; // Callout Manager (prep 0b): a
        // family of one — the temporary page is in NO menu's
        // LB/RB cycle, not even its own (MenuTick intercepts it)
    return 0;
}
bool MenuPageInMenu(int32_t page) {
    if (MenuFamilyOf(page) != MenuFamilyOf(g_menu.page))
        return false;
    if (page == 2) return false; // retired (the garage scene)
    if (page == 7) return false; // retired (the Driver subpage)
    if (page == 29) return true; // Megaphone: the main menu's
        // last page — a family-0 member with no context of its
        // own, so it holds whenever the main menu is open; its
        // rows are duty-gated at activation instead (the
        // Dispatch pattern: membership is not the gate)
    if (page >= 25) return false; // retired (the EUP locker
        // pages 25..28, parked 2026-10-21)
    if (page == 1) return false; // DLS lives under Tools (page 13)
    if (page == 3) return StopActive();
    if (page == 11 || page == 12 || page == 23)
        return TrafficStopPageAvailable();
    if (page == 4) return StopPedPageAvailable();
    if (page == 24) return StopPedPageAvailable(); // the ped
        // Info subpage (the section 18 amendment): same
        // context as the ped page it splits from
    if (page == 8) return TestsPageAvailable();
    if (page == 14) return CustodyPageAvailable();
    if (page == 16) return CalloutPageAvailable();
    if (page == 22) return g_menu.page == 22; // the Manager is
        // reachable only from the Dispatch page's last row and
        // never joins a cycle (prep 0b, the Custody pattern)
    if (page >= 17 && page <= 21) return true; // Backup: the
        // officer's radio — its pages hold while the menu is
        // open on duty (MenuTick closes it when duty drops)
    if (page == 5 || page == 6) return VehiclePageAvailable();
    if (page == 9) return false; // retired (the Character page —
        // the Police Locker absorbed it, 2026-10-19)
    return true;
}
int32_t MenuMenuCount() {
    int32_t n = 0;
    for (int32_t p = 0; p < kMenuPageCount; ++p)
        if (MenuPageInMenu(p)) ++n;
    return n;
}
// Page cycling (LB/RB only — there is no Page row): pages wrap
// WITHIN the open menu; pages outside it (other menus, or a
// subpage whose context lapsed) are skipped. The selection
// keeps its row index across a flip, clamped to the new page's
// row count.
void MenuSetPage(int32_t dir) {
    int32_t p = g_menu.page;
    for (int32_t n = 0; n < kMenuPageCount; ++n) {
        p = (p + dir + kMenuPageCount) % kMenuPageCount;
        if (!MenuPageInMenu(p)) continue;
        break;
    }
    g_menu.page = p;
    const int32_t rows = MenuCurRows();
    if (rows > 0 && g_menu.row >= rows) g_menu.row = rows - 1;
    if (g_menu.row < 0) g_menu.row = 0;
}
void MenuTick() {
    MenuCaptureInput();
    // The Callout Manager page (22) is intercepted whole (prep
    // 0b, his exit rule 2026-10-19): BOTH of its exits — a
    // selection and Back — land back on the Dispatch page, and
    // the generic closes below (B, LB + Up) must never fire
    // from it: no exit path leaves the menu from the Manager.
    if (g_menu.page == 22) {
        CalloutMgrMenuTick();
        return;
    }
    // LB + Up closes too (same single toggle owner as the opener). LB is
    // read through CtrlDown: group 2's D-pad is disabled while the menu
    // is open, so the plain pressed query alone would miss it.
    if (CtrlDown(kCtrlLb) && CtrlJust(kCtrlUp)) {
        g_menu.open = false;
        return;
    }
    // The Questions subpage's Back lands on the page it was
    // opened from (section 26) instead of closing: the one
    // page whose B walks back a level (the Callout Manager's
    // exit-rule precedent, one family over). The return target
    // is recorded at open time (the section 26 amendment: the
    // ped page's Ask Questions entry opens the same page), so
    // B lands on the opener — Traffic Stop (11) or Stop The
    // Ped (4) — on its Ask Questions row. LB + Up above still
    // closes outright from it, as from Info.
    if (g_menu.page == 23 && CtrlJust(kCtrlCancel)) {
        g_menu.page = g_menu.qReturnPage;
        g_menu.row = g_menu.qReturnRow;
        return;
    }
    if (CtrlJust(kCtrlCancel)) { g_menu.open = false; return; }
    // The duty flow menu belongs to its locker-room point: walk
    // away from the point (past the hold radius) or step into a
    // vehicle and it closes outright, back to the game — the stop
    // menus' rule, applied to the flow.
    if (g_menu.page == 0 && !DutyFlowContextHolds())
        g_menu.open = false;
    // The independent stop menus (section 21) follow the opposite
    // rule: they have no main-menu page to fall back to, so when
    // their context dies under the open menu — the stop ends, the
    // Traffic Stop menu's Stopped state passes, the driver is no
    // longer out, the officer walks away from the stop car — the
    // menu CLOSES, back to the game, exactly as B would. (End
    // Stop / Let Go pressed on a stop page itself lands here too:
    // StopEnd clears the stop during the dispatch below, and
    // this rule closes the menu behind it on the next tick.)
    if (g_menu.page == 3 && !StopActive()) g_menu.open = false;
    if ((g_menu.page == 11 || g_menu.page == 12 ||
         g_menu.page == 23) &&
        !TrafficStopPageAvailable())
        g_menu.open = false;
    if ((g_menu.page == 4 || g_menu.page == 8 ||
         g_menu.page == 24) &&
        !StopPedPageAvailable())
        g_menu.open = false;
    // The Custody page rides the ped family but its context is
    // its own (the stop's ordered-out driver OR a custody ped
    // in reach) — it closes when that dies, like its siblings.
    if (g_menu.page == 14 && !CustodyPageAvailable())
        g_menu.open = false;
    // The Callout page is a context menu too: its scene context
    // dying (the callout resolves, the officer walks away)
    // closes it outright.
    if (g_menu.page == 16 && !CalloutPageAvailable())
        g_menu.open = false;
    // The Backup menu is the officer's radio: it lives on duty
    // and closes outright when duty drops under it.
    if (MenuFamilyOf(g_menu.page) == 7 && !g_core.onDuty)
        g_menu.open = false;
    if ((g_menu.page == 5 || g_menu.page == 6) &&
        !VehiclePageAvailable())
        g_menu.open = false;
    if (!g_menu.open) return;
    // LB / RB just pressed are the ONLY page controls (the Page row
    // is gone, round-2 chrome): RB = next page, LB = previous, same
    // MenuSetPage rules (context pages skipped outside their
    // context; the selection keeps its row index, clamped). No
    // fight with the close combo: that one needs LB held + D-pad
    // Up just pressed and is handled (and returned) above, so a
    // bare LB press reaches here and flips. The bumpers are in the
    // menu capture set like everything else; these reads go through
    // the disabled-aware queries, so capture does not hide them
    // from the menu.
    if (CtrlJust(kCtrlRb)) { MenuSetPage(1); return; }
    if (CtrlJust(kCtrlLb)) { MenuSetPage(-1); return; }
    const int32_t rows = MenuCurRows();
    if (rows <= 0) {
        g_menu.row = 0;
        return;
    }
    if (g_menu.row >= rows) g_menu.row = rows - 1;
    if (NavStep(kCtrlUp, g_menu.nextUp))
        g_menu.row = (g_menu.row + rows - 1) % rows;
    if (NavStep(kCtrlDown, g_menu.nextDown))
        g_menu.row = (g_menu.row + 1) % rows;
    const int32_t row = g_menu.row; // content row (no Page row offset)
    if (g_menu.page == 0) {
        // The Police Locker: off duty the selection rows cycle
        // with Left/Right and advance with A (Select) — Last
        // Duty Outfit wears its stored look on any of them;
        // Confirm (last row) saves the selection and starts
        // the shift. On duty the page is the two-row status
        // frame (Status / Go Off Duty) and its last row ends
        // the shift — the shipped off-duty path.
        if (g_core.onDuty) {
            if (CtrlJust(kCtrlAccept) && row == 1) MenuActivateDuty();
        } else {
            if (NavStep(kCtrlLeft, g_menu.nextLeft))
                LockerMenuAdjustRow(row, -1);
            if (NavStep(kCtrlRight, g_menu.nextRight))
                LockerMenuAdjustRow(row, 1);
            if (CtrlJust(kCtrlAccept)) {
                if (row == LockerMenuRowCount() - 1) LockerConfirm();
                else LockerMenuAdjustRow(row, 1);
            }
        }
    } else if (g_menu.page == 1) {
        if (NavStep(kCtrlLeft, g_menu.nextLeft))
            DlsMenuAdjustRow(row, -1);
        if (NavStep(kCtrlRight, g_menu.nextRight))
            DlsMenuAdjustRow(row, 1);
        if (CtrlJust(kCtrlAccept) && row == kDlsFleetTestRow)
            FleetTestStart();
    } else if (g_menu.page == 13) {
        // Tools: toggles + radar settings adjust here; the DLS
        // section routes through ToolsMenuAdjustRow into the
        // same DLS cores the old page 1 drove, and Fleet Test
        // still fires on A at its row.
        if (NavStep(kCtrlLeft, g_menu.nextLeft))
            ToolsMenuAdjustRow(row, -1);
        if (NavStep(kCtrlRight, g_menu.nextRight))
            ToolsMenuAdjustRow(row, 1);
        if (CtrlJust(kCtrlAccept) &&
            row == kToolsDlsBase + kDlsFleetTestRow)
            FleetTestStart();
    } else if (g_menu.page == 10) {
        // Traffic Manager: sliders cycle with Left/Right; the
        // action rows fire on A (Place enters the placement
        // mode and closes the menu behind it).
        if (NavStep(kCtrlLeft, g_menu.nextLeft))
            TmMenuAdjustRow(row, -1);
        if (NavStep(kCtrlRight, g_menu.nextRight))
            TmMenuAdjustRow(row, 1);
        if (CtrlJust(kCtrlAccept)) TmMenuActivateRow(row);
    } else if (g_menu.page == 3) {
        if (NavStep(kCtrlLeft, g_menu.nextLeft))
            PulloverMenuAdjustRow(row, -1);
        if (NavStep(kCtrlRight, g_menu.nextRight))
            PulloverMenuAdjustRow(row, 1);
        if (CtrlJust(kCtrlAccept)) PulloverMenuActivateRow(row);
    } else if (g_menu.page == 4) {
        if (NavStep(kCtrlLeft, g_menu.nextLeft))
            PedMenuAdjustRow(row, -1);
        if (NavStep(kCtrlRight, g_menu.nextRight))
            PedMenuAdjustRow(row, 1);
        if (CtrlJust(kCtrlAccept)) PedMenuActivateRow(row);
    } else if (g_menu.page == 5) {
        // The Vehicle page's rows are pure actions: A fires the
        // entry; Left/Right adjust nothing there.
        if (CtrlJust(kCtrlAccept)) VehicleMenuActivateRow(row);
    } else if (g_menu.page == 6) {
        // The Search page's rows are pure actions: A searches the
        // compartment; Left/Right adjust nothing there.
        if (CtrlJust(kCtrlAccept)) SearchMenuActivateRow(row);
    } else if (g_menu.page == 11) {
        if (NavStep(kCtrlLeft, g_menu.nextLeft))
            TrafficStopMenuAdjustRow(row, -1);
        if (NavStep(kCtrlRight, g_menu.nextRight))
            TrafficStopMenuAdjustRow(row, 1);
        if (CtrlJust(kCtrlAccept)) TrafficStopMenuActivateRow(row);
    } else if (g_menu.page == 12) {
        // The Info page's rows are readouts only: A and
        // Left/Right have no job here (the generic navigation
        // above — Up/Down, LB/RB, B — still applies).
    } else if (g_menu.page == 24) {
        // The ped Info page (the section 18 amendment):
        // readouts only, exactly as page 12 — no dispatch;
        // B closes, LB/RB cycle the ped family.
    } else if (g_menu.page == 23) {
        // The Questions page (section 26): every row is an
        // ask — A puts the question to the driver; Left/Right
        // adjust nothing here. B walks back to the page that
        // opened it (the intercept above), LB/RB cycle the
        // family as usual.
        if (CtrlJust(kCtrlAccept)) TrafficStopQuestionsActivateRow(row);
    } else if (g_menu.page == 8) {
        if (NavStep(kCtrlLeft, g_menu.nextLeft))
            TestsMenuAdjustRow(row, -1);
        if (NavStep(kCtrlRight, g_menu.nextRight))
            TestsMenuAdjustRow(row, 1);
        if (CtrlJust(kCtrlAccept)) TestsMenuActivateRow(row);
    } else if (g_menu.page == 14) {
        // Custody: every row is an action — A fires the verb;
        // Left/Right adjust nothing here.
        if (CtrlJust(kCtrlAccept)) CustodyMenuActivateRow(row);
    } else if (g_menu.page == 15) {
        // Dispatch: Available + Frequency are Left/Right
        // toggles/sliders; End current fires on A.
        if (NavStep(kCtrlLeft, g_menu.nextLeft))
            DispatchMenuAdjustRow(row, -1);
        if (NavStep(kCtrlRight, g_menu.nextRight))
            DispatchMenuAdjustRow(row, 1);
        if (CtrlJust(kCtrlAccept)) DispatchMenuActivateRow(row);
    } else if (g_menu.page == 16) {
        // Callout: every row below the readout is an action.
        if (CtrlJust(kCtrlAccept)) CalloutMenuActivateRow(row);
    } else if (g_menu.page >= 17 && g_menu.page <= 21) {
        // Backup: A fires the row's request / dismiss / toggle;
        // Left/Right adjust the toggle rows (Partner, Hardcore
        // joins, Auto-dispatch).
        if (NavStep(kCtrlLeft, g_menu.nextLeft))
            BackupMenuAdjustRow(row, -1);
        if (NavStep(kCtrlRight, g_menu.nextRight))
            BackupMenuAdjustRow(row, 1);
        if (CtrlJust(kCtrlAccept)) BackupMenuActivateRow(row);
    } else if (g_menu.page == 29) {
        // Megaphone: every row is a shout — A forwards the
        // row to the megaphone subsystem's play entry point;
        // Left/Right adjust nothing here.
        if (CtrlJust(kCtrlAccept)) MegaphonePlayOrder(row);
    }
}

// Phone off while on duty (StarkillerVv, 2026-10-18: "we don't
// need this"): on every frame the player is ON DUTY — menu open or
// closed, in a car or on foot — the whole phone family is disabled
// in both groups, so the phone can never be raised: INPUT_PHONE
// (the D-pad Up raise control) plus the contiguous
// INPUT_CELLPHONE_* block, 172–186 (the raise/use controls and
// every in-phone action). The SDK offers no clean "put the phone
// away" native — DESTROY_MOBILE_PHONE only destroys the handset
// object in the middle of the phone script's own put-away
// sequence — so if the phone happens to be up at the moment duty
// starts it is stranded unusable by this suppression (every
// control it could be driven with is in the disabled set) rather
// than forced down with a partial call; going off duty hands the
// phone straight back. Off duty nothing here runs and the phone
// is vanilla. Independent of the menu capture: on duty with the
// menu open, both sets are simply applied on the same frame.
void DutyPhoneTick() {
    if (!g_core.onDuty) return;
    PAD::DISABLE_CONTROL_ACTION(0, kCtrlPhone, true);
    PAD::DISABLE_CONTROL_ACTION(2, kCtrlPhone, true);
    for (int32_t id = kCtrlCellphoneUp;
         id <= kCtrlCellphoneCameraExpression; ++id) {
        PAD::DISABLE_CONTROL_ACTION(0, id, true);
        PAD::DISABLE_CONTROL_ACTION(2, id, true);
    }
}

// No taxi hailing while on duty (StarkillerVv, 2026-11-14: "Stop
// being able to wave a taxi while on duty"). The mechanism, from
// the 2699 game source: the hail is the single-player script
// taxiLauncher.sc's CONTEXT INTENTION — when its state machine
// finds a hail target it registers "Press ~INPUT_CONTEXT~ to
// hail a Taxi" (help label TXM_H01) and fires the hail anim on
// HAS_CONTEXT_BUTTON_TRIGGERED (HAIL_STATE_DETECT_HAIL). The
// game's own veto is a taxi-script global
// (g_bTaxiHailingIsDisabled, Taxi_globals.sch:407 — "set by
// scripts to temporarily block player being allowed to hail"),
// written by the script proc DISABLE_TAXI_HAILING; there is NO
// native for it, so a plugin cannot use that lever without
// owning the taxi script's global index. What the plugin CAN
// do, in the phone suppression's exact shape, is take the
// button away for exactly the hailing context: while the
// TXM_H01 help is on screen — the intention's only visible
// state, and the press it invites is the hail — INPUT_CONTEXT
// is disabled in both groups. Every other context intention
// keeps its button (the help is taxi-only text), entering a
// taxi as a passenger is a different flow and is untouched,
// and off duty nothing here runs. The help read rides the
// text-command pair the scripts themselves use
// (commands_hud.sch:3162's wrapper: BEGIN 0xb65782d82090bb33 +
// END 0x73cb3406a86a3a02, HELP_TEXT_SLOT_STANDARD = 0; both
// SCR_REGISTER_SECURE in commands_hud.cpp:7986-7987 — the
// one-shot IS_THIS_HELP_MESSAGE_BEING_DISPLAYED 0x9c07a167 is
// SCR_REGISTER_UNUSED at :8199 and is deliberately NOT used).
// A probe miss retires the suppression silently (stock hail).
void DutyTaxiHailTick() {
    if (!g_core.onDuty) return;
    static int32_t probed = 0; // 0 unprobed, 1 live, -1 retired
    if (probed == 0) {
        probed = (nativeIsAvailable(0xb65782d82090bb33ULL) &&
                  nativeIsAvailable(0x73cb3406a86a3a02ULL))
                     ? 1
                     : -1;
    }
    if (probed < 0) return;
    HUD::BEGIN_TEXT_COMMAND_IS_THIS_HELP_MESSAGE_BEING_DISPLAYED(
        "TXM_H01");
    if (!HUD::END_TEXT_COMMAND_IS_THIS_HELP_MESSAGE_BEING_DISPLAYED(
            0))
        return;
    PAD::DISABLE_CONTROL_ACTION(0, kCtrlContext, true);
    PAD::DISABLE_CONTROL_ACTION(2, kCtrlContext, true);
}

// Duty car anti-theft lock (StarkillerVv, 2026-11-14: "Can you
// stop npcs to break in emergency cars? Because mine got stolen
// on a traffic stop" — and his amendment: "Just make sure its
// unlocked for the arrested person to get in").
//
// THE MECHANISM, convicted from the 2699 game source before any
// code was written. The per-player lock
// (SET_VEHICLE_DOORS_LOCKED_FOR_PLAYER, 0xceefce6c0d7566c9)
// CANNOT do this job: its only entry gate,
// CTaskVehicleFSM::IsVehicleLockedForPlayer (TaskVehicleBase.cpp:
// 4007), returns true solely when the entering ped IsAPlayerPed()
// — an NPC is never a player ped, so the bit is invisible to the
// thief. What an NPC's entry task DOES respect is the vehicle's
// own door lock state (eCarLockState, VehicleDefines.h:102):
// a tasked entry into a CARLOCK_LOCKED car dies at the door
// (TaskEnterVehicle.cpp:3283 seat/warp refusal, :3500 warp/wait
// refusal, and the TryLockedDoor path for the walk-up entry),
// while CARLOCK_LOCKED_INITIALLY is no protection at all — the
// entry code itself flips it to UNLOCKED for any entrant
// (TaskEnterVehicle.cpp:15271 player branch, :15335 "AI unlock
// initially locked cars to get in"). So the lock used here is
// the plain one the tree already writes in the garage
// (SET_VEHICLE_DOORS_LOCKED, 0x3b2646b62e7bbe11 — dev_ng
// commands_vehicle.sch:1693, SDK natives.h:22979, game
// commands_vehicle.cpp:15402 SCR_REGISTER_SECURE / impl :836
// -> CVehicle::SetCarDoorLocks; values are the eCarLockState
// pair VEHICLELOCK_UNLOCKED = 1 / VEHICLELOCK_LOCKED = 2).
// The plain lock blocks the officer too, so the lock is
// MANAGED, keyed to his own presence:
//   - he is IN the car            -> unlocked (stock driving);
//   - he is on foot within 3.5 m  -> unlocked (his approach is
//     his key: he reaches the door and gets in freely);
//   - a custody entry is walking to this car (kCustEntering)
//     -> unlocked (the amendment: Place in Vehicle must land
//     while the lock is on — the tasked entry AND the
//     supervision's warp fallback both refuse a locked car,
//     WarpIfPossible at TaskEnterVehicle.cpp:9183);
//   - otherwise, on foot and away -> LOCKED.
// Exits never check locks at all (TaskExitVehicle.cpp carries
// zero lock references), so Take Out, Release-from-seat and the
// transport escort's collection exit out of his car all work
// with the lock on and need no window.
//
// WHICH CAR: one tracked slot, fed by the tree's own tracking —
// the vehicle he is currently driving on duty (OfficerVehicle
// transitions; taking ANY car on duty moves the protection and
// releases the old one, so a mid-shift swap protects the new
// car, not the abandoned one), adopted from g_garage.vehicle
// when a selector car has been claimed but not yet entered, so
// the claimed car is covered from the claim, not first entry.
// Going off duty releases the lock and drops the slot; the
// garage's own field is never written by this tick. Scope is
// "the car he is driving on duty", emergency or not: the order
// names emergency cars, but the tree's duty-vehicle unit is the
// ride itself, and a commandeered civilian car gets the same
// protection while it is his ride.
//
// HYGIENE: both natives probe-gated (a miss retires the whole
// feature — stock locks, no partial behaviour). Writes happen
// only on a desired-state change, plus a 500 ms readback
// re-assert (GET_VEHICLE_DOOR_LOCK_STATUS, 0xa09765d2ade13cae)
// because the game can move the state itself (an entry flips
// LOCKED_INITIALLY, the garage writes its preview/claim pair);
// a re-assert that changes nothing writes nothing. One
// stations line per actual write, transitions only.
// RESIDUAL, stated plainly: the approach window is a radius,
// not an identity check — a thief already standing at the door
// in the same seconds the officer walks up to his own car
// shares the unlocked moment. The window exists only while the
// officer is within 3.5 m of the car, which is when he is
// standing right there.
static Vehicle g_dutyLockVeh = 0;    // the tracked duty vehicle
static int32_t g_dutyLockHeld = 0;   // state we hold: 0 unknown,
                                     // 1 unlocked, 2 locked
void DutyCarLockApply(Vehicle veh, int32_t state, const char* why) {
    VEHICLE::SET_VEHICLE_DOORS_LOCKED(veh, state);
    g_dutyLockHeld = state;
    char line[128];
    int len = 0;
    line[0] = '\0';
    LogCat(line, len, 128, "duty car lock=");
    LogNum(line, len, 128, state);
    LogCat(line, len, 128, " veh=");
    LogNum(line, len, 128, int32_t(veh));
    LogCat(line, len, 128, " why=");
    LogCat(line, len, 128, why);
    StopLogCp(line);
}

void DutyCarLockTick() {
    static int32_t probed = 0; // 0 unprobed, 1 live, -1 retired
    if (probed == 0) {
        probed = (nativeIsAvailable(0x3b2646b62e7bbe11ULL) &&
                  nativeIsAvailable(0xa09765d2ade13caeULL))
                     ? 1
                     : -1;
    }
    if (probed < 0) return;
    if (!g_core.onDuty) {
        // Off duty the car is stock: release our lock if we hold
        // one, and drop the slot (g_garage.vehicle is the
        // garage's own field and is left exactly as it was).
        if (g_dutyLockVeh && g_dutyLockHeld == 2 &&
            ENTITY::DOES_ENTITY_EXIST(g_dutyLockVeh))
            DutyCarLockApply(g_dutyLockVeh, 1, "offduty");
        g_dutyLockVeh = 0;
        g_dutyLockHeld = 0;
        return;
    }
    // FIX11 (S4-9, LockPlayerDoors): while a traffic stop is
    // live the stop's own door lock owns the officer's car
    // (StopCpTick, 500 ms) — this lock stands down, so the
    // two never fight over the same doors. On stop end the
    // duty lock resumes and heals the state within 500 ms
    // (its re-assert reads the actual state against its own
    // want, so a stop-locked car unlocks on the first tick
    // after the stop ends — no write is needed at StopEnd).
    if (StopActive()) return;
    const Ped ped = PLAYER::PLAYER_PED_ID();
    if (!ped) return;
    const Vehicle cur = OfficerVehicle(ped);
    if (cur && cur != g_dutyLockVeh) {
        // He took another car: protection moves with him and
        // the abandoned car goes back to stock.
        if (g_dutyLockVeh && g_dutyLockHeld == 2 &&
            ENTITY::DOES_ENTITY_EXIST(g_dutyLockVeh))
            DutyCarLockApply(g_dutyLockVeh, 1, "switch");
        g_dutyLockVeh = cur;
        g_dutyLockHeld = 0; // resolved by the desired state below
    }
    if (!g_dutyLockVeh && g_garage.vehicle &&
        ENTITY::DOES_ENTITY_EXIST(g_garage.vehicle))
        g_dutyLockVeh = g_garage.vehicle; // claimed, not yet entered
    if (!g_dutyLockVeh) return;
    if (!ENTITY::DOES_ENTITY_EXIST(g_dutyLockVeh)) {
        g_dutyLockVeh = 0;
        g_dutyLockHeld = 0;
        return;
    }
    int32_t want = 2;
    const char* why = "away";
    if (cur == g_dutyLockVeh) {
        want = 1;
        why = "inside";
    } else {
        bool placing = false;
        for (int32_t i = 0; i < kCustodyCap; ++i) {
            if (g_custody[i].state == kCustEntering &&
                g_custody[i].veh == g_dutyLockVeh) {
                placing = true;
                break;
            }
        }
        if (placing) {
            want = 1;
            why = "place";
        } else {
            const Vector3 pp = ENTITY::GET_ENTITY_COORDS(ped, false);
            const Vector3 vp =
                ENTITY::GET_ENTITY_COORDS(g_dutyLockVeh, false);
            const float dx = pp.x - vp.x, dy = pp.y - vp.y;
            if (dx * dx + dy * dy <= 3.5f * 3.5f) {
                want = 1;
                why = "near";
            }
        }
    }
    const int32_t now = MISC::GET_GAME_TIMER();
    static int32_t nextAssertAt = 0;
    if (want != g_dutyLockHeld) {
        DutyCarLockApply(g_dutyLockVeh, want, why);
        nextAssertAt = now + 500;
    } else if (now >= nextAssertAt) {
        nextAssertAt = now + 500;
        if (VEHICLE::GET_VEHICLE_DOOR_LOCK_STATUS(g_dutyLockVeh) !=
            want)
            DutyCarLockApply(g_dutyLockVeh, want, "reassert");
    }
}

// ---------- the duty car's map mark (blip variety N3, 2026-11-14)
// ----------
// The officer's own car, findable on the map after custody
// runs and transport pickups: the officer icon (57) in blue on
// the tracked duty vehicle (the lock tick's g_dutyLockVeh),
// standing ONLY while he is on duty and on foot — in any
// vehicle (his own above all) the mark retires, and off duty
// it retires with the lock's tracking. One entity blip,
// created and removed on transitions only; the vehicle it
// rides is remembered so a swap re-marks the new car.
Blip g_dutyCarBlip = 0;
static Vehicle g_dutyCarBlipVeh = 0;
void DutyCarBlipTick() {
    const Vehicle veh = g_dutyLockVeh;
    bool want = false;
    if (g_core.onDuty && veh &&
        ENTITY::DOES_ENTITY_EXIST(veh)) {
        const Ped ped = PLAYER::PLAYER_PED_ID();
        if (ped) want = OfficerVehicle(ped) == 0; // on foot
    }
    if (!want) {
        StopRemoveBlip(g_dutyCarBlip);
        g_dutyCarBlipVeh = 0;
        return;
    }
    if (g_dutyCarBlip && g_dutyCarBlipVeh == veh) {
        if (!g_sn.blipExists || HUD::DOES_BLIP_EXIST(g_dutyCarBlip))
            return; // standing — or unprovable, the keepers' rule
        g_dutyCarBlip = 0; // the game took it; replace below
        g_dutyCarBlipVeh = 0;
    }
    StopRemoveBlip(g_dutyCarBlip); // a swap retires the old mark
    ProbeStopNatives();
    if (!g_sn.blipAdd) return;
    g_dutyCarBlip = HUD::ADD_BLIP_FOR_ENTITY(veh);
    if (!g_dutyCarBlip) return;
    BlipGraveyardForget(g_dutyCarBlip);
    BlipSetSprite(g_dutyCarBlip, 56); // COP_PATROL (his pick
    // 2026-11-14, was 57 RADAR_TRACE_COP_PLAYER; shares the
    // sprite with the K9 handler's mark by his choice)
    if (g_sn.blipColour) HUD::SET_BLIP_COLOUR(g_dutyCarBlip, 3);
    g_dutyCarBlipVeh = veh;
}

void DrawText(const char* text, float x, float y, float scale, int r, int g,
              int b) {
    HUD::SET_TEXT_FONT(0);
    HUD::SET_TEXT_SCALE(scale, scale);
    HUD::SET_TEXT_COLOUR(r, g, b, 255);
    HUD::SET_TEXT_CENTRE(false);
    HUD::SET_TEXT_DROPSHADOW(1, 0, 0, 0, 140);
    HUD::BEGIN_TEXT_COMMAND_DISPLAY_TEXT("STRING");
    HUD::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(text);
    HUD::END_TEXT_COMMAND_DISPLAY_TEXT(x, y, 0);
}

// DrawText, horizontally centred on x (the tab strip's labels).
void DrawTextC(const char* text, float x, float y, float scale, int r, int g,
               int b) {
    HUD::SET_TEXT_FONT(0);
    HUD::SET_TEXT_SCALE(scale, scale);
    HUD::SET_TEXT_COLOUR(r, g, b, 255);
    HUD::SET_TEXT_CENTRE(true);
    HUD::SET_TEXT_DROPSHADOW(1, 0, 0, 0, 140);
    HUD::BEGIN_TEXT_COMMAND_DISPLAY_TEXT("STRING");
    HUD::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(text);
    HUD::END_TEXT_COMMAND_DISPLAY_TEXT(x, y, 0);
}

// DrawText with an explicit font (the menu title only — everything
// else stays font 0 through DrawText / DrawTextC above).
void DrawTextF(const char* text, float x, float y, float scale, int32_t font,
               int r, int g, int b) {
    HUD::SET_TEXT_FONT(font);
    HUD::SET_TEXT_SCALE(scale, scale);
    HUD::SET_TEXT_COLOUR(r, g, b, 255);
    HUD::SET_TEXT_CENTRE(false);
    HUD::SET_TEXT_DROPSHADOW(1, 0, 0, 0, 140);
    HUD::BEGIN_TEXT_COMMAND_DISPLAY_TEXT("STRING");
    HUD::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(text);
    HUD::END_TEXT_COMMAND_DISPLAY_TEXT(x, y, 0);
}

// The title font: 4 = FONT_CONDENSED in dev_ng's TEXT_FONTS enum
// (commands_hud.sch) — Chalet Comprime Cologne, GTA's menu-header
// face. dev_ng notes the condensed font may need loading before
// use ("call before you need to use the font"), so the first menu
// draw loads it once when the host registers both natives; if it
// is somehow already loaded, or the natives are absent, the draw
// below simply sets font 4 and the game renders what it has — the
// ensure is best-effort and can never break the menu.
constexpr uint64_t kHashLoadTextFont = 0xd5d9531c1640e0bdULL;
constexpr uint64_t kHashIsTextFontLoaded = 0x6828b4b08d3d122dULL;
void EnsureMenuTitleFont() {
    static bool tried = false;
    if (tried) return;
    tried = true;
    if (nativeIsAvailable(kHashIsTextFontLoaded) &&
        nativeIsAvailable(kHashLoadTextFont) &&
        !HUD::IS_TEXT_FONT_LOADED(4))
        HUD::LOAD_TEXT_FONT(4);
}

// Font-0 (Chalet) per-character advances in em, and the audit
// constant kMenuK (screen width = scale * kMenuK * sum of
// advances): the no-clip audit's table (MENU-CHROME.md), embedded
// so the draw path can auto-fit. A line whose audited width at its
// base scale would cross the panel's right inner limit is shrunk
// by exactly the factor that lands it on the limit at worst-case
// metrics; nothing else ever shrinks. kMenuK = 0.034 is the
// audit's worst case (the hardware-calibrated value measures
// 0.0306–0.0326), so fitted lines land inside the limit on screen.
float MenuCharEm(char c) {
    if (c >= '0' && c <= '9') return 0.556f;
    switch (c) {
        case ' ': return 0.278f;
        case '!': return 0.278f;
        case '"': return 0.355f;
        case '#': return 0.556f;
        case '$': return 0.556f;
        case '%': return 0.889f;
        case '&': return 0.667f;
        case '\'': return 0.222f;
        case '(': return 0.333f;
        case ')': return 0.333f;
        case '*': return 0.389f;
        case '+': return 0.584f;
        case ',': return 0.278f;
        case '-': return 0.333f;
        case '.': return 0.278f;
        case '/': return 0.278f;
        case ':': return 0.278f;
        case ';': return 0.278f;
        case '<': return 0.584f;
        case '=': return 0.584f;
        case '>': return 0.584f;
        case '?': return 0.556f;
        case '@': return 1.015f;
        case '_': return 0.556f;
        case 'A': return 0.722f;
        case 'B': return 0.667f;
        case 'C': return 0.722f;
        case 'D': return 0.722f;
        case 'E': return 0.667f;
        case 'F': return 0.611f;
        case 'G': return 0.778f;
        case 'H': return 0.722f;
        case 'I': return 0.278f;
        case 'J': return 0.5f;
        case 'K': return 0.667f;
        case 'L': return 0.611f;
        case 'M': return 0.833f;
        case 'N': return 0.722f;
        case 'O': return 0.778f;
        case 'P': return 0.667f;
        case 'Q': return 0.778f;
        case 'R': return 0.722f;
        case 'S': return 0.667f;
        case 'T': return 0.611f;
        case 'U': return 0.722f;
        case 'V': return 0.667f;
        case 'W': return 0.944f;
        case 'X': return 0.667f;
        case 'Y': return 0.667f;
        case 'Z': return 0.611f;
        case 'a': return 0.556f;
        case 'b': return 0.556f;
        case 'c': return 0.5f;
        case 'd': return 0.556f;
        case 'e': return 0.556f;
        case 'f': return 0.278f;
        case 'g': return 0.556f;
        case 'h': return 0.556f;
        case 'i': return 0.222f;
        case 'j': return 0.222f;
        case 'k': return 0.5f;
        case 'l': return 0.222f;
        case 'm': return 0.833f;
        case 'n': return 0.556f;
        case 'o': return 0.556f;
        case 'p': return 0.556f;
        case 'q': return 0.556f;
        case 'r': return 0.333f;
        case 's': return 0.5f;
        case 't': return 0.278f;
        case 'u': return 0.556f;
        case 'v': return 0.5f;
        case 'w': return 0.722f;
        case 'x': return 0.5f;
        case 'y': return 0.5f;
        case 'z': return 0.5f;
        default: return 0.556f;
    }
}
float MenuTextEm(const char* s) {
    float f = 0.0f;
    for (; *s; ++s) f += MenuCharEm(*s);
    return f;
}
float MenuFitScale(const char* s, float base, float budget) {
    const float f = MenuTextEm(s);
    if (f <= 0.0f) return base;
    const float fit = budget / (kMenuK * f);
    return fit < base ? fit : base;
}

// ---------- corner hint (the top-left control indications) -----------------
// Every standing control prompt in the mod — the duty point's
// "Duty", the garage's "Vehicle selection", the walk-up's
// "Speak with driver", Scene placement's control line, the
// checkpoint's Detain/Release, custody's booking prompts, the
// callout scene's prompt — used to post through the game's
// help bar (BEGIN/END_TEXT_COMMAND_DISPLAY_HELP). dev_ng's
// HUD table gives NO control over that bar's background:
// END_TEXT_COMMAND_DISPLAY_HELP takes only (slot, forever,
// sound, duration), and the only background setters in
// commands_hud.sch are THEFEED_* (the feed post — a different
// element) and SET_TEXT_BACKGROUND (DISPLAY_TEXT state, which
// the scaleform bar never reads). So the bar came out
// near-opaque black whatever we posted — StarkillerVv
// 2026-10-20: "The background of all these top corners
// control indication should be little bit more transparent".
// The posts are now RECORDED here and drawn once per frame by
// CornerHintDraw at the end of Run's loop: same texts, same
// top-left spot, one bar per frame (last post in the frame
// wins — the game's single slot 0 collapsed same-frame posts
// the same way), background black at alpha kHintBgAlpha (the
// game's bar reads ~200; 128 is the "a little bit more" he
// asked for). The text itself stays fully opaque — only the
// background lightened, per his words.
// ONE CORRECTION to the original design (hardware verdict,
// his photos 2026-10-20): the game's help bar substituted
// ~INPUT_...~ tokens into button glyphs, but our DrawText
// path (DISPLAY_TEXT + the player-name component) does NOT
// substitute them on this port — the token's internal glyph
// name leaked as literal text ("~INPUT_FRONTEND_RIGHT~ Duty"
// drew as "b_7 Duty"). The DRAWN line is therefore expanded
// by CornerHintExpand below: each known ~INPUT_*~ token
// becomes the button's plain-text name in the welcome
// table's style. The recorded text in g_hintText stays
// verbatim — only the drawn string changes.
constexpr int32_t kHintBgAlpha = 128;
constexpr float kHintScale = 0.35f;
constexpr float kHintBarX = 0.010f;  // bar left edge
constexpr float kHintBarCY = 0.028f; // bar centre height
constexpr float kHintBarH = 0.036f;
constexpr float kHintPadX = 0.008f;  // text inset inside the bar
char g_hintText[160];                // plain .bss, no initializers
uint32_t g_hintFrame = 0;            // frame the text was posted in
uint32_t g_frameNo = 0;              // Run's frame counter (loop end)
// Width of a hint line in em. CornerHintDraw measures the
// EXPANDED line (CornerHintExpand), where no ~INPUT_...~
// token survives; the 1.1 em token allowance below remains
// only as the guard for a raw string ever being measured.
// Any other ~...~ span is a control code and renders as
// nothing.
float CornerHintEmLen(const char* s, int32_t len) {
    if (len < 0) {
        len = 0;
        while (s[len]) ++len;
    }
    float f = 0.0f;
    for (int32_t i = 0; i < len; ++i) {
        if (s[i] == '~') {
            int32_t e = i + 1;
            while (e < len && s[e] != '~') ++e;
            if (e < len && s[e] == '~') {
                if (e - i - 1 >= 5 && s[i + 1] == 'I' &&
                    s[i + 2] == 'N' && s[i + 3] == 'P' &&
                    s[i + 4] == 'U' && s[i + 5] == 'T')
                    f += 1.1f;
                i = e;
                continue;
            }
        }
        f += MenuCharEm(s[i]);
    }
    return f;
}
float CornerHintEm(const char* s) { return CornerHintEmLen(s, -1); }
void CornerHintPost(const char* text) {
    int32_t i = 0;
    for (; text[i] && i < int32_t(sizeof(g_hintText)) - 1; ++i)
        g_hintText[i] = text[i];
    g_hintText[i] = '\0';
    g_hintFrame = g_frameNo;
}
// The drawn line, expanded from g_hintText by CornerHintExpand.
// Every known token SHRINKS under its label (22 chars of
// ~INPUT_FRONTEND_RIGHT~ become 11 of "D-pad Right"), so the
// expansion can never outgrow the recorded text; the cap below
// is a guard, not a budget.
char g_hintDraw[224];  // plain .bss, no initializers
bool HintSpanIs(const char* s, int32_t len, const char* name) {
    int32_t i = 0;
    for (; name[i]; ++i)
        if (i >= len || s[i] != name[i]) return false;
    return i == len;
}
void CornerHintExpand() {
    int32_t o = 0;
    const int32_t cap = int32_t(sizeof(g_hintDraw)) - 1;
    for (int32_t i = 0; g_hintText[i] && o < cap; ++i) {
        if (g_hintText[i] != '~') {
            g_hintDraw[o++] = g_hintText[i];
            continue;
        }
        int32_t e = i + 1;
        while (g_hintText[e] && g_hintText[e] != '~') ++e;
        if (!g_hintText[e]) {  // lone '~': passes through
            g_hintDraw[o++] = g_hintText[i];
            continue;
        }
        const int32_t len = e - i - 1;
        const char* span = g_hintText + i + 1;
        const bool isInput = len >= 6 && span[0] == 'I' &&
            span[1] == 'N' && span[2] == 'P' && span[3] == 'U' &&
            span[4] == 'T' && span[5] == '_';
        if (isInput) {
            const char* label = nullptr;
            if (HintSpanIs(span, len, "INPUT_FRONTEND_RIGHT"))
                label = "D-pad Right";
            else if (HintSpanIs(span, len, "INPUT_FRONTEND_LEFT"))
                label = "D-pad Left";
            else if (HintSpanIs(span, len, "INPUT_FRONTEND_ACCEPT"))
                label = "A";
            else if (HintSpanIs(span, len, "INPUT_FRONTEND_CANCEL"))
                label = "B";
            // An unknown INPUT token drops out entirely rather
            // than leaking its internal glyph name the way the
            // unsubstituted token did ("b_7").
            if (label)
                for (int32_t k = 0; label[k] && o < cap; ++k)
                    g_hintDraw[o++] = label[k];
            i = e;
            continue;
        }
        // Any other ~...~ span (colour codes and kin) copies
        // verbatim, tildes included — the draw path treats it
        // exactly as it did before the expansion existed.
        for (int32_t k = i; k <= e && o < cap; ++k)
            g_hintDraw[o++] = g_hintText[k];
        i = e;
    }
    g_hintDraw[o] = '\0';
}
// The icon form of the corner hint (btnicons; his order
// 2026-11-08: button assets on the top-left helptexts). The
// recorded line is segmented: every mapped ~INPUT_*~ token
// becomes a glyph, everything else stays a verbatim text run
// (colour spans included, exactly as CornerHintExpand copies
// them, and a lone '~' stays a literal char in its run, as
// the expansion treats it). The shapes the callers actually
// post are one leading token + text — "~INPUT_FRONTEND_RIGHT~
// Speak with driver" — plus the placement line's two-action
// form ("~INPUT_FRONTEND_ACCEPT~ Place   ~INPUT_FRONTEND_
// CANCEL~ Back   LB/RB Rotate"): both ride this one pass.
// ANY unmapped INPUT token anywhere, or more than 3 glyphs,
// declines the whole line back to the text expansion — never
// a half-icon line. Returns false (nothing drawn) whenever
// the icons are not ready or the line carries no token.
bool CornerHintDrawIcons() {
    if (!BtnIconsReady()) return false;
    struct Seg {
        bool glyph;
        BtnIcon icon;
        int32_t at;  // text runs: offset into g_hintText
        int32_t len; // text runs: char count
    };
    Seg segs[10];
    int32_t nSeg = 0, nGlyph = 0;
    int32_t total = 0;
    while (g_hintText[total]) ++total;
    int32_t runAt = 0, i = 0;
    while (i < total) {
        if (g_hintText[i] != '~') {
            ++i;
            continue;
        }
        int32_t e = i + 1;
        while (e < total && g_hintText[e] != '~') ++e;
        if (e >= total) {
            ++i; // lone '~': a literal char inside the run
            continue;
        }
        const int32_t len = e - i - 1;
        const char* span = g_hintText + i + 1;
        const bool isInput = len >= 6 && span[0] == 'I' &&
            span[1] == 'N' && span[2] == 'P' && span[3] == 'U' &&
            span[4] == 'T' && span[5] == '_';
        if (!isInput) {
            i = e + 1; // the span stays inside the text run
            continue;
        }
        BtnIcon icon;
        if (!BtnIconForInputToken(span, len, icon)) return false;
        if (nGlyph >= 3) return false;
        if (i > runAt) {
            if (nSeg >= 10) return false;
            segs[nSeg].glyph = false;
            segs[nSeg].icon = kBtnA;
            segs[nSeg].at = runAt;
            segs[nSeg].len = i - runAt;
            ++nSeg;
        }
        if (nSeg >= 10) return false;
        segs[nSeg].glyph = true;
        segs[nSeg].icon = icon;
        segs[nSeg].at = 0;
        segs[nSeg].len = 0;
        ++nSeg;
        ++nGlyph;
        i = e + 1;
        runAt = i;
    }
    if (total > runAt) {
        if (nSeg >= 10) return false;
        segs[nSeg].glyph = false;
        segs[nSeg].icon = kBtnA;
        segs[nSeg].at = runAt;
        segs[nSeg].len = total - runAt;
        ++nSeg;
    }
    if (nGlyph == 0) return false;
    // A text run right after a glyph gives up one leading
    // space: the glyph's advance already carries the gap.
    for (int32_t s = 1; s < nSeg; ++s) {
        if (!segs[s].glyph && segs[s - 1].glyph &&
            segs[s].len > 0 && g_hintText[segs[s].at] == ' ') {
            ++segs[s].at;
            --segs[s].len;
        }
    }
    const float kGlyphSize = 0.028f;
    // Advance = the glyph's compensated on-screen width (the
    // aspect fix, 2026-11-08) + the gap after it.
    const float kGlyphAdvance = BtnIconWidth(kGlyphSize) + 0.006f;
    float w = kHintPadX * 2.0f;
    for (int32_t s = 0; s < nSeg; ++s) {
        if (segs[s].glyph) {
            w += kGlyphAdvance;
        } else if (segs[s].len > 0) {
            w += kMenuK * kHintScale *
                 CornerHintEmLen(g_hintText + segs[s].at,
                                 segs[s].len);
        }
    }
    GRAPHICS::DRAW_RECT(kHintBarX + w * 0.5f, kHintBarCY, w,
                        kHintBarH, 0, 0, 0, kHintBgAlpha, false);
    BtnIconsBeginSurface(24);
    float cx = kHintBarX + kHintPadX;
    char runBuf[sizeof(g_hintText)];
    for (int32_t s = 0; s < nSeg; ++s) {
        if (segs[s].glyph) {
            BtnDrawIcon(segs[s].icon,
                        cx + BtnIconWidth(kGlyphSize) * 0.5f,
                        kHintBarCY, kGlyphSize, 1.0f);
            cx += kGlyphAdvance;
            continue;
        }
        if (segs[s].len <= 0) continue;
        int32_t k = 0;
        for (; k < segs[s].len; ++k)
            runBuf[k] = g_hintText[segs[s].at + k];
        runBuf[k] = '\0';
        DrawText(runBuf, cx, kHintBarCY - 0.0117f, kHintScale,
                 255, 255, 255);
        cx += kMenuK * kHintScale *
              CornerHintEmLen(runBuf, segs[s].len);
    }
    return true;
}
void CornerHintDraw() {
    if (g_hintFrame != g_frameNo || !g_hintText[0]) return;
    if (CornerHintDrawIcons()) return;
    CornerHintExpand();
    const float w = kHintPadX * 2.0f +
                    kMenuK * kHintScale * CornerHintEm(g_hintDraw);
    GRAPHICS::DRAW_RECT(kHintBarX + w * 0.5f, kHintBarCY, w,
                        kHintBarH, 0, 0, 0, kHintBgAlpha, false);
    DrawText(g_hintDraw, kHintBarX + kHintPadX,
             kHintBarCY - 0.0117f, kHintScale, 255, 255, 255);
}

// A tab-strip bumper chip (round-2 chrome): two stacked rects — a
// mid-grey keycap rim over a dark face — with the letters centred,
// sized to sit inside the strip's end slots and clearly secondary
// to the page names between them.
void DrawMenuChip(float ccx, float ccy, const char* text) {
    GRAPHICS::DRAW_RECT(ccx, ccy, 0.023f, 0.021f, 58, 74, 94, 255, false);
    GRAPHICS::DRAW_RECT(ccx, ccy, 0.020f, 0.018f, 24, 32, 44, 255, false);
    DrawTextC(text, ccx, ccy - 0.008f, 0.22f, 190, 205, 220);
}

// Round-3 chrome: which rows are SLIDERS — their value changes
// with Left/Right — read off the pages' own adjust handlers
// (MenuTick's dispatch): Duty 1/2 (MenuAdjust: Agency, Loadout),
// DLS 0/1 (DlsMenuAdjustRow: Stage, Config), Pullover 2/3/5/6/7/8
// (PulloverMenuAdjustRow: Follow, Mimic, Follow Dist., Follow
// Style, Mimic Side, Reposition), Ped 1 (PedMenuAdjustRow:
// Question), Traffic Stop 3 (TrafficStopMenuAdjustRow: Offence —
// the section 21 Driver page's row 10, renumbered when section
// 25 made the page its own menu), Tests 2
// (TestsMenuAdjustRow: Offence). Every one of them wraps or
// flips — no handler clamps at an end — so both chevrons are
// always honestly lit (MENU-CHROME.md, Round 3 census).
// Select-only and readout rows return false: the affordance
// must mean something.
bool MenuRowIsSlider(int32_t page, int32_t row) {
    switch (page) {
        case 0: // the Police Locker: Outfit, the six uniform
                // sliders (Head..Props) and Inventory cycle off
                // duty — chevrons on every one. Last Duty
                // Outfit (1) also draws chevrons: Left/Right
                // wears the stored look through
                // LockerMenuAdjustRow (its A-press behaviour is
                // unchanged — the row stays an action on A).
                // Confirm (9) is a button: no chevrons. On duty
                // nothing cycles
            return !g_core.onDuty &&
                   (row == 0 || row == 1 || (row >= 2 && row <= 8));
        case 13: // Tools: radar + ALPR toggles, radar Mode /
                 // Threshold / Units / Radius, DLS Stage (the
                 // Config slider died with the tiers, Phase 4)
            return row <= 6;
        case 15: // Dispatch: Available (toggle) + Frequency
                 // (cycle) adjust; the rest are readouts / A
            return row <= 1;
        case 22: // Callout Manager: the Filter row cycles
            return row == 0;
        case 1: return row == 0 || row == 1;
        case 3:
            return row == 2 || row == 3 || row == 5 || row == 6 ||
                   row == 7 || row == 8;
        case 4: return row == 1;
        case 11: return row == 3;
        case 8: return row == 2;
        case 10: // Traffic Manager: Catalog, Repeat, Ground
                 // Snap, Scene slot, Zones, Braking cycle, DUI
                 // Checkpoint layout (row 13, TmMenuAdjustRow
                 // case 13 cycles it via ChkMenuAdjustLayout)
            return row == 0 || row == 2 || row == 3 || row == 7 ||
                   row == 10 || row == 11 || row == 13;
        case 17: case 18: case 19: case 20: case 21:
            // Backup: the toggle rows (Partner / Hardcore /
            // Auto-dispatch) render as sliders.
            return BackupRowIsToggle(page, row);
        default: return false;
    }
}

void DrawMenu() {
    // Rows are gathered per page into fixed arrays — display rows
    // ARE the page's content rows (no Page row since the round-2
    // chrome). The panel height follows the row count. Under the
    // title bar sits the tab strip (see below); the first row's Y
    // absorbs it when it is shown.
    const char* labels[kMenuMaxDisplayRows];
    StrBuf values[kMenuMaxDisplayRows];
    int32_t count = 0;
    // Display-window offset: a page whose row count exceeds
    // the panel's 18-row capacity fills a window starting
    // here and the row loop maps display row i to content
    // row drawFirst + i. The only consumer was the EUP
    // outfit pages (parked 2026-10-21), so it stands at 0
    // for every shipped page; the mapping below is generic.
    int32_t drawFirst = 0;
    StrBuf line1;
    const char* title = "LSPDNX - DUTY";
    if (g_menu.page == 0) {
        // The Police Locker (Stage 1, docs/DUTY-FLOW-PREP.md):
        // LSPDFR's locker menu in the house skin — Outfit /
        // Last Duty Outfit / the six uniform sliders /
        // Inventory / Confirm off duty; on duty the same frame
        // reads as the two-row status page (Status / Go Off
        // Duty) and its last row ends the shift. The line
        // under the menu is the selected row's description
        // (LSPDFR's own texts where the decomp has them).
        title = "POLICE LOCKER";
        const int32_t n = LockerMenuRowCount();
        count = n;
        for (int32_t i = 0; i < n && i < kMenuMaxDisplayRows; ++i)
            LockerMenuRow(i, labels[i], values[i]);
        line1.Add(LockerMenuRowDesc(g_menu.row));
    } else if (g_menu.page == 1) {
        title = "LSPDNX - DLS";
        const int32_t n = DlsMenuRowCount();
        count = n;
        for (int32_t i = 0; i < n && i < kMenuMaxDisplayRows; ++i)
            DlsMenuRow(i, labels[i], values[i]);
        DlsMenuFooter(line1);
    } else if (g_menu.page == 13) {
        title = "LSPDNX - TOOLS";
        const int32_t n = ToolsMenuRowCount();
        count = n;
        for (int32_t i = 0; i < n && i < kMenuMaxDisplayRows; ++i)
            ToolsMenuRow(i, labels[i], values[i]);
        ToolsMenuFooter(line1);
    } else if (g_menu.page == 3) {
        title = "LSPDNX - PULLOVER";
        const int32_t n = PulloverMenuRowCount();
        count = n;
        for (int32_t i = 0; i < n && i < kMenuMaxDisplayRows; ++i)
            PulloverMenuRow(i, labels[i], values[i]);
        PulloverMenuFooter(line1);
    } else if (g_menu.page == 4) {
        title = "LSPDNX - STOP PED";
        const int32_t n = PedMenuRowCount();
        count = n;
        for (int32_t i = 0; i < n && i < kMenuMaxDisplayRows; ++i)
            PedMenuRow(i, labels[i], values[i]);
        PedMenuFooter(line1);
    } else if (g_menu.page == 5) {
        title = "LSPDNX - VEHICLE";
        const int32_t n = VehicleMenuRowCount();
        count = n;
        for (int32_t i = 0; i < n && i < kMenuMaxDisplayRows; ++i)
            VehicleMenuRow(i, labels[i], values[i]);
        VehicleMenuFooter(line1);
    } else if (g_menu.page == 6) {
        title = "LSPDNX - SEARCH";
        const int32_t n = SearchMenuRowCount();
        count = n;
        for (int32_t i = 0; i < n && i < kMenuMaxDisplayRows; ++i)
            SearchMenuRow(i, labels[i], values[i]);
        SearchMenuFooter(line1);
    } else if (g_menu.page == 11) {
        title = "LSPDNX - TRAFFIC STOP";
        const int32_t n = TrafficStopMenuRowCount();
        count = n;
        for (int32_t i = 0; i < n && i < kMenuMaxDisplayRows; ++i)
            TrafficStopMenuRow(i, labels[i], values[i]);
        TrafficStopMenuFooter(line1);
    } else if (g_menu.page == 12) {
        title = "LSPDNX - INFO";
        const int32_t n = TrafficStopInfoRowCount();
        count = n;
        for (int32_t i = 0; i < n && i < kMenuMaxDisplayRows; ++i)
            TrafficStopInfoRow(i, labels[i], values[i]);
        TrafficStopInfoFooter(line1);
    } else if (g_menu.page == 24) {
        title = "LSPDNX - INFO";
        const int32_t n = PedInfoRowCount();
        count = n;
        for (int32_t i = 0; i < n && i < kMenuMaxDisplayRows; ++i)
            PedInfoRow(i, labels[i], values[i]);
        PedInfoFooter(line1);
    } else if (g_menu.page == 23) {
        title = "LSPDNX - QUESTIONS";
        const int32_t n = TrafficStopQuestionsRowCount();
        count = n;
        for (int32_t i = 0; i < n && i < kMenuMaxDisplayRows; ++i)
            TrafficStopQuestionsRow(i, labels[i], values[i]);
        TrafficStopQuestionsFooter(line1);
    } else if (g_menu.page == 8) {
        title = "LSPDNX - TESTS";
        const int32_t n = TestsMenuRowCount();
        count = n;
        for (int32_t i = 0; i < n && i < kMenuMaxDisplayRows; ++i)
            TestsMenuRow(i, labels[i], values[i]);
        TestsMenuFooter(line1);
    } else if (g_menu.page == 14) {
        title = "LSPDNX - CUSTODY";
        const int32_t n = CustodyMenuRowCount();
        count = n;
        for (int32_t i = 0; i < n && i < kMenuMaxDisplayRows; ++i)
            CustodyMenuRow(i, labels[i], values[i]);
        CustodyMenuFooter(line1);
    } else if (g_menu.page == 15) {
        title = "LSPDNX - DISPATCH";
        const int32_t n = DispatchMenuRowCount();
        count = n;
        for (int32_t i = 0; i < n && i < kMenuMaxDisplayRows; ++i)
            DispatchMenuRow(i, labels[i], values[i]);
        DispatchMenuFooter(line1);
    } else if (g_menu.page == 16) {
        title = "LSPDNX - CALLOUT";
        const int32_t n = CalloutMenuRowCount();
        count = n;
        for (int32_t i = 0; i < n && i < kMenuMaxDisplayRows; ++i)
            CalloutMenuRow(i, labels[i], values[i]);
        CalloutMenuFooter(line1);
    } else if (g_menu.page == 22) {
        title = "LSPDNX - CALLOUT MANAGER";
        const int32_t n = CalloutMgrMenuRowCount();
        count = n;
        for (int32_t i = 0; i < n && i < kMenuMaxDisplayRows; ++i)
            CalloutMgrMenuRow(i, labels[i], values[i]);
        CalloutMgrMenuFooter(line1);
    } else if (g_menu.page == 10) {
        title = "LSPDNX - SCENE";
        const int32_t n = TmMenuRowCount();
        count = n;
        for (int32_t i = 0; i < n && i < kMenuMaxDisplayRows; ++i)
            TmMenuRow(i, labels[i], values[i]);
        TmMenuFooter(line1);
    } else if (g_menu.page >= 17 && g_menu.page <= 21) {
        title = "LSPDNX - BACKUP";
        const int32_t n = BackupMenuRowCount();
        count = n;
        for (int32_t i = 0; i < n && i < kMenuMaxDisplayRows; ++i)
            BackupMenuRow(i, labels[i], values[i]);
        BackupMenuFooter(line1);
    } else if (g_menu.page == 29) {
        title = "LSPDNX - MEGAPHONE";
        const int32_t n = MegaphoneRowCount();
        count = n;
        for (int32_t i = 0; i < n && i < kMenuMaxDisplayRows; ++i)
            MegaphoneRow(i, labels[i], values[i]);
        MegaphoneFooter(line1);
    } else {
        // Defensive default: page 1 (DLS) is the only page that
        // can reach the draw without a family context of its own.
        title = "LSPDNX - DLS";
        const int32_t n = DlsMenuRowCount();
        count = n;
        for (int32_t i = 0; i < n && i < kMenuMaxDisplayRows; ++i)
            DlsMenuRow(i, labels[i], values[i]);
        DlsMenuFooter(line1);
    }
    if (count > kMenuMaxDisplayRows) count = kMenuMaxDisplayRows;
    if (count < 1) count = 1;
    // Panel chrome, round 2 (MENU-CHROME.md): narrower panel
    // (0.30 -> 0.265) and BIGGER text (rows 0.29 -> 0.33, footer
    // 0.21 -> 0.25, tabs 0.27 -> 0.30, title in the condensed
    // header font at 0.50). No line can clip: every label, value
    // and footer line is drawn through MenuFitScale, which shrinks
    // a line by exactly the factor that lands it on the right
    // inner limit at the audit's worst-case metrics — in practice
    // only the long station values and the longest composed
    // footers take any shrink; everything else draws at base.
    // Round 3 (MENU-CHROME.md): the title grows again (0.50 ->
    // 0.64, fit-scaled, band 0.054 -> 0.068, everything below
    // shifts by the same +0.014 so every gap is preserved), the
    // selection band goes chrome blue with white text, and
    // slider rows flank their value with accent chevrons.
    // The Callout Manager (page 22) is the one wide page (his
    // screenshot, 2026-10-19): 142 roster rows whose names ran
    // at fit scale ~0.15 in the standard panel. It renders at
    // the CompuTeLink-computer width (0.70) through this same
    // renderer, and its value column moves to a fixed tag
    // column 0.20 in from the wide panel's right edge, so every
    // row's tier / lock tag lines up in one column and the name
    // takes the rest of the width at full scale. Fit audit over
    // the shipped roster at the tree's own metrics: the worst
    // name ("Roadway Hazard - Person In Traffic") measures
    // 0.178 against a 0.482 label budget, the worst tag ("T4 -
    // needs Choreography") 0.128 against 0.192, the Filter
    // slider's composed span 0.088 — nothing on the page
    // shrinks. Every other page keeps the standard geometry,
    // term for term.
    const float x = 0.045f;
    const float w = g_menu.page == 22 ? 0.70f
                    : g_menu.page == 23 ? 0.320f
                                        : 0.265f;
    const float cx = x + w / 2.0f;
    const float top = 0.075f;
    const float labelX = x + 0.010f;
    const float valueX = g_menu.page == 22 ? x + w - 0.20f
                         : g_menu.page == 23 ? x + w - 0.075f
                                             : x + 0.100f;
    const float limit = x + w - 0.008f; // right inner limit
    // The Questions page (23) is the one ENLARGED page (his
    // order, 2026-10-19: "Questions text should be way
    // bigger"): rows at 0.42 on a 0.052 pitch in a 0.050
    // selection band, footer and hint at 0.32, in the wider
    // panel above with its value column at w - 0.075 (its
    // values are two short words: Ask / Asked). In the
    // standard panel the longest question ("Do you know why
    // I stopped you?", 14.67 em) fitted to 0.164 — half the
    // nominal row scale. Fit proof at the shipped terms (the
    // tree's own em metrics, kMenuK 0.034): the label budget
    // 0.227 fits that question at raw 0.455, the title at raw
    // 0.820 against its 0.64 base, the footer at 0.448 and
    // the hint at 0.437 against 0.32, the "Asked" value at
    // 0.695 against 0.42 — every raw fit clears its base, so
    // NOTHING on the page is shrunk by MenuFitScale; every
    // string draws at its full base scale. Every other page
    // keeps the standard geometry, term for term.
    const bool qPage = g_menu.page == 23;
    const float rowPitch = qPage ? 0.052f : 0.040f;
    const float rowScale = qPage ? 0.42f : 0.33f;
    const float bandH = qPage ? 0.050f : 0.038f;
    const float textOff = qPage ? 0.016f : 0.012f;
    const float footScale = qPage ? 0.32f : 0.25f;
    const float footOff = qPage ? 0.045f : 0.036f;
    const float hintOff = qPage ? 0.083f : 0.066f;
    const float bottomPad = qPage ? 0.115f : 0.090f;
    // Tab strip: names every page in the CURRENTLY OPEN menu
    // (membership from MenuPageInMenu — the same rule MenuSetPage
    // skips by, so an independent stop menu's strip shows only
    // its own pages), the active page filled with the title blue,
    // and — new in round 2 — LB / RB bumper chips in the strip's
    // end slots instead of the old < / > hints, since the bumpers
    // are now the only way to change pages. Shown only when the
    // open menu holds more than one page.
    const int32_t cycleCount = MenuMenuCount();
    // The Police Locker is a menu of one page; its strip slot
    // carries the section header (CHARACTER OPTIONS) instead of
    // page tabs — same geometry, no chips, nothing to cycle.
    const bool lockerStrip = g_menu.page == 0;
    const bool tabs = cycleCount > 1 || lockerStrip;
    const float firstRowY = top + (tabs ? 0.124f : 0.090f);
    const float lastRowY = firstRowY + float(count - 1) * rowPitch;
    const float bottom = lastRowY + bottomPad;
    GRAPHICS::DRAW_RECT(cx, (top + bottom) / 2.0f, w, bottom - top, 10, 14,
                        20, 215, false);
    // Title bar: blue band; the title itself in font 4 (see
    // EnsureMenuTitleFont), caps, sized up for the condensed
    // face — round 3 grows it again (0.50 -> 0.64) in a taller
    // band (0.054 -> 0.068), and the draw goes through
    // MenuFitScale against the panel's right inner limit, so
    // the longest title ("LSPDNX - TRAFFIC STOP", section 25)
    // can never clip: MenuFitScale shrinks it by exactly the
    // factor that lands it on the limit at worst-case metrics;
    // shorter titles draw at the full 0.64.
    GRAPHICS::DRAW_RECT(cx, top + 0.034f, w, 0.068f, 32, 98, 170, 255,
                        false);
    EnsureMenuTitleFont();
    DrawTextF(title, labelX, top + 0.015f,
              MenuFitScale(title, 0.64f, limit - labelX), 4, 255, 255,
              255);
    if (tabs) {
        const float stripH = 0.034f;
        const float stripY = top + 0.068f;
        const float stripCY = stripY + stripH / 2.0f;
        const float chipSlot = 0.026f;
        GRAPHICS::DRAW_RECT(cx, stripCY, w, stripH, 16, 22, 33, 255, false);
        if (lockerStrip) {
            DrawTextC("CHARACTER OPTIONS", cx, stripCY - 0.011f, 0.30f,
                      148, 166, 184);
        } else {
            if (BtnIconsReady()) {
                // The strip's end slots carry the real bumper
                // art instead of the letter chips (his order,
                // 2026-11-08: lb/rb at the top of the menu) —
                // sized to the slot, so the strip's layout is
                // untouched either way.
                BtnIconsBeginSurface(32);
                BtnDrawIcon(kBtnL, x + chipSlot / 2.0f, stripCY,
                            0.026f, 1.0f);
                BtnDrawIcon(kBtnR, x + w - chipSlot / 2.0f,
                            stripCY, 0.026f, 1.0f);
            } else {
                DrawMenuChip(x + chipSlot / 2.0f, stripCY, "LB");
                DrawMenuChip(x + w - chipSlot / 2.0f, stripCY,
                             "RB");
            }
            const float cellW = (w - 2.0f * chipSlot) / float(cycleCount);
            int32_t ci = 0;
            for (int32_t p = 0; p < kMenuPageCount; ++p) {
                if (!MenuPageInMenu(p)) continue;
                const float cellCx = x + chipSlot + cellW * (float(ci) + 0.5f);
                if (p == g_menu.page) {
                    GRAPHICS::DRAW_RECT(cellCx, stripCY, cellW - 0.002f,
                                        stripH, 32, 98, 170, 255, false);
                    GRAPHICS::DRAW_RECT(cellCx,
                                        stripY + stripH - 0.0018f,
                                        cellW - 0.002f, 0.0036f, 140, 200, 255,
                                        255, false);
                    DrawTextC(MenuPageName(p), cellCx, stripCY - 0.011f,
                              0.30f, 255, 255, 255);
                } else {
                    DrawTextC(MenuPageName(p), cellCx, stripCY - 0.011f,
                              0.30f, 148, 166, 184);
                }
                ++ci;
            }
        }
    }
    // Light-blue hairline under the title bar (over the strip seam
    // when the strip is shown) — the title band's finishing edge.
    GRAPHICS::DRAW_RECT(cx, top + 0.0695f, w, 0.003f, 140, 200, 255, 255,
                        false);
    for (int32_t i = 0; i < count; ++i) {
        const float rowY = firstRowY + float(i) * rowPitch;
        const bool sel = g_menu.row == i + drawFirst;
        if (sel) {
            // Selection treatment aligned to StarkillerVv's
            // reference (2026-10-19, his main-menu screenshot —
            // "that's normaly"): a LIGHT band with DARK text,
            // superseding round 3's chrome-blue band for the
            // whole menu family (the locker and the Vehicle
            // Selector read through this same treatment).
            GRAPHICS::DRAW_RECT(cx, rowY, w, bandH, 233, 237, 241, 255,
                                false);
            // Accent tick at the selection's left edge.
            GRAPHICS::DRAW_RECT(x + 0.0015f, rowY, 0.003f, bandH, 140,
                                200, 255, 255, false);
        }
        const float ty = rowY - textOff;
        const float ls =
            MenuFitScale(labels[i], rowScale, (valueX - 0.008f) - labelX);
        const int32_t lr = sel ? 22 : 225, lg = sel ? 26 : 232,
                      lb = sel ? 32 : 238;
        const int32_t vr = sel ? 22 : 170, vg = sel ? 26 : 195,
                      vb = sel ? 32 : 220;
        DrawText(labels[i], labelX, ty, ls, lr, lg, lb);
        if (!MenuRowIsSlider(g_menu.page, i + drawFirst)) {
            const float vs =
                MenuFitScale(values[i].buf, rowScale, limit - valueX);
            DrawText(values[i].buf, valueX, ty, vs, vr, vg, vb);
            continue;
        }
        // Slider row (round 3): the value is flanked by accent
        // chevrons — < value > — drawn as three pieces at one
        // shared scale. The chevrons and their spacing count
        // inside the value's fit budget (the fit runs over the
        // composed span), so a long value shrinks the whole
        // group together and nothing crosses the right limit.
        const float valEm = MenuTextEm(values[i].buf);
        const float chevEm = MenuCharEm('<'); // '>' measures the same
        const float gapEm = MenuCharEm(' ');
        const float totEm = valEm + 2.0f * (chevEm + gapEm);
        float vs = rowScale;
        if (totEm > 0.0f) {
            const float fit = (limit - valueX) / (kMenuK * totEm);
            if (fit < vs) vs = fit;
        }
        const float chevW = kMenuK * chevEm * vs;
        const float gapW = kMenuK * gapEm * vs;
        const float valX = valueX + chevW + gapW;
        // Chevron colour: the accent on dark rows; on the light
        // selection band the chrome blue keeps them readable.
        const int32_t cr = sel ? 32 : 140, cg = sel ? 98 : 200,
                      cb = sel ? 170 : 255;
        DrawText("<", valueX, ty, vs, cr, cg, cb);
        DrawText(values[i].buf, valX, ty, vs, vr, vg, vb);
        DrawText(">", valX + kMenuK * valEm * vs + gapW, ty, vs, cr,
                 cg, cb);
    }
    const float fb = limit - labelX;
    DrawText(line1.buf, labelX, lastRowY + footOff,
             MenuFitScale(line1.buf, footScale, fb), 150, 168, 185);
    // The hint line: the locker's off-duty frame carries the
    // prep's own hints (Face Camera on R3, Select on A, Back on
    // B); every other page keeps the house line.
    const char* hint = (g_menu.page == 0 && !g_core.onDuty)
                           ? "R3: Face Camera    A: Select    B: Back"
                           : "D-Pad: navigate / adjust    A: select    "
                             "B: close";
    DrawText(hint, labelX, lastRowY + hintOff,
             MenuFitScale(hint, footScale, fb), 150, 168, 185);
}

