#pragma once
// Menu + scene declarations (extracted from core.h, LSPDNX
// Phase 2 step 6g): the menu UI state type, the scene state
// type, the page/row constants, the ReportBuf alias, the
// externs and the Menu*/Scene* prototypes. Per-domain menu-row
// hooks live in their domain headers (tools.h, custody.h,
// traffic_manager.h, duty.h, records.h, callouts.h). The
// include sits at the old SceneState position: SceneState's
// field initializers use kDlsStageDefault, defined just
// above it in core.h. Definitions: menu.cpp + core.cpp.

constexpr float kMenuK = 0.034f;
constexpr int32_t kMenuRows = 4; // the duty flow page's row count
constexpr int32_t kMenuPageCount = 30; // pages 0..29 (2, 7 retired;
                                       // 25..28 the parked EUP
                                       // locker pages; 29 =
                                       // Megaphone, the main
                                       // menu's last page)

using ReportBuf = StrBufT<2048>;

struct MenuUi {
    bool open = false;
    int32_t row = 0;
    int32_t page = 0; // 1 DLS + 10 Traffic Manager — the MAIN
                      // menu (Phase 4 took duty to the locker
                      // room; the TM page joined DLS here after);
                      // 0 duty flow + 9 character subpage — the
                      // duty flow menu (locker-room context only);
                      // 3 pullover — the stop-management menu;
                      // 11 traffic stop + 12 info + 23 questions
                      // subpages — the
                      // Traffic Stop menu (section 25: the old
                      // Driver subpage extracted into its own
                      // menu); 4 stop-the-ped + 8 tests subpage —
                      // the STP menu; 5 vehicle + 6 search
                      // subpage — the vehicle menu. The stop menus
                      // are independent (section 21): they are
                      // never in the main menu's cycle.
                      // (Page 2 was the Garage page; Phase 4's
                      // vehicle scene replaced it — the number is
                      // retired, never reassigned. Page 7 was the
                      // Driver subpage; section 25 retired it the
                      // same way. Page 29 is the Megaphone page:
                      // family 0 like Scene / Tools / Dispatch,
                      // the main menu cycle's last page.)
    int32_t nextUp = 0, nextDown = 0, nextLeft = 0, nextRight = 0;
    // The Questions subpage's return target (section 26
    // amendment, 2026-10-19): page 23 opens from TWO menus —
    // the Traffic Stop page (11) and the Stop The Ped page
    // (4) — and its B walks back to the page that opened it,
    // landing on that page's Ask Questions row. Recorded by
    // both entry rows at open time; the defaults are the
    // original section 26 landing (page 11, row 6).
    int32_t qReturnPage = 11;
    int32_t qReturnRow = 6;
};

struct SceneState {
    bool active = false;
    int32_t station = -1;
    int32_t idx = 0;        // position in the selector roster
    int32_t focus = 0;      // row: 0 vehicle, 1 siren, 2.. extras,
                            // then Color, last = Select & Continue
    Vehicle lastPreview = 0;
    // Siren audition: the stage the Siren row has dialled (the
    // no-stage sentinel = silence; reachable only when the
    // preview model has no DLS cycle) and the engagement
    // bookkeeping — the preview handle
    // the stage is engaged on and at which stage, so a preview swap
    // or a stage change re-engages exactly once.
    int32_t sirenStage = kDlsStageDefault; // a car starts at
                                           // Stage 3, so does its
                                           // audition
    Vehicle sirenPreview = 0;
    int32_t sirenEngaged = -1;
    // Extras the player toggled this scene, as bit masks over
    // extra ids 1..12 — replayed onto a staged-spawn car when the
    // preview itself could not be claimed.
    uint32_t extraTouched = 0, extraOn = 0;
    // Colour row (StarkillerVv, 2026-10-19): the stop dialled
    // on the Color row — 0 = Default (the car's own factory
    // colours, no colour write; the row's initial stop, reset
    // on every car switch), 1..12 = the palette entries. The
    // preview handle the colour state was last applied to, and
    // the stop it currently wears (a fresh preview wears stop
    // 0 by construction) — SceneColorTick keeps the standing
    // preview honest; delivery re-applies.
    int32_t colorIdx = 0;
    Vehicle colorPreview = 0;
    int32_t colorApplied = -1;
    // The standing preview's factory colour pair, captured at
    // its creation (SceneCaptureFactory, before any paint):
    // cycling back to Default restores exactly this pair. The
    // handle guards the capture — a pair is only ever applied
    // to the preview it was read from.
    Vehicle factoryPreview = 0;
    int32_t factoryCol1 = 0, factoryCol2 = 0;
    bool factoryKnown = false;
    uint32_t wantClaim = 0; // model whose staged spawn we await
    // Panel height latch (StarkillerVv, 2026-10-19): while a
    // preview load is in flight — and for the one draw on the
    // swap's completion tick — the panel's layout (row count,
    // Color row, focus clamp) uses THIS extra count: the
    // standing preview's, recorded when the load armed. A
    // switch between cars whose extra counts differ then
    // never steps the panel's bottom edge mid-switch; the row
    // set becomes the new car's on the tick after the swap,
    // inside the same-height panel. -1 = no latch.
    int32_t latchExtras = -1;
    bool latchHold = false; // a swap completed under the latch:
                            // SceneLatchTick releases it on the
                            // next preview tick
    bool armConfirm = false, armCancel = false;
    int32_t lostAt = 0;     // player-not-ready grace deadline
    int32_t nextL = 0, nextR = 0, nextU = 0, nextD = 0;
};

extern MenuUi g_menu;
extern SceneState g_scene;

int32_t MenuFamilyOf(int32_t page);
bool MenuPageInMenu(int32_t page);
// The Megaphone page (29) hooks live in megaphone.h — page
// 29 is a thin caller into the dedicated megaphone subsystem
// (StarkillerVv's future-proof addendum, 2026-11-09), like
// the other per-domain hooks in their domain headers above.
void MenuCaptureInput();
float MenuTextEm(const char* s);
float MenuFitScale(const char* s, float base, float budget);
float MenuCharEm(char c);
void SceneCaptureFactory(Vehicle v);
void SceneLatchArm();
void SceneLatchComplete();
void SceneLatchRelease();
void SceneLatchTick();
bool SceneWantedPreview(uint32_t& modelOut, int32_t& stationOut);
void SceneWashVehicle(Vehicle v);
void MenuTick();
