// btnicons — the Switch button glyphs (StarkillerVv's order
// 2026-11-08: "switch buttons assets to the welcome page and
// top left helptexts. And also lb/rb at the top of the menu").
//
// The art is the White set he picked (Zacksly's Switch Button
// Icons, CC BY 3.0), renamed flat and dropped by him into
// switch/gtav-scripthook/assets/lspdnx/ on the SD card. Nothing
// is embedded in the NRO: the ScriptHookV-NX v1.4.1 texture
// extension (createTexture / drawTexture, SDK extensions.h)
// loads the PNGs from that folder at runtime and draws them as
// screen-space sprites.
//
// The gate is absolute: unless the runtime reports the
// custom-textures capability AND every one of the 14 files
// loads, BtnIconsReady() stays false and every surface renders
// exactly the text it rendered before this TU existed.
#pragma once
#include <cstdint>

enum BtnIcon : int32_t {
    kBtnA = 0,
    kBtnB,
    kBtnX,
    kBtnY,
    kBtnL,
    kBtnR,
    kBtnZL,
    kBtnZR,
    kBtnPlus,
    kBtnMinus,
    kBtnDpadUp,
    kBtnDpadDown,
    kBtnDpadLeft,
    kBtnDpadRight,
    kBtnIconCount
};

// The one load attempt. Call on ticks with a live player: the
// first call checks getScriptHookCapabilities() bit 7 and runs
// the 14 createTexture calls; the verdict latches for the
// session and every later call is a flag read. A missing
// assets folder is a session in text mode, never an error.
void BtnIconsEnsureLoaded();

// True only when the capability bit is set AND all 14 textures
// loaded. The surfaces' single source of truth.
bool BtnIconsReady();

// Start a surface's icon pass: drawTexture instance indices
// are per-frame slots (0..63), so each surface owns a base
// range — welcome 0, corner hint 24, menu 32, callout offer
// prompt 40 — and the draws below consume upward from it.
void BtnIconsBeginSurface(int32_t indexBase);

// Draw one glyph centred at (cx, cy) at the given alpha
// (0..1). `size` is the on-screen HEIGHT in normalized units;
// the width is aspect-compensated inside the draw (the
// normalized x unit is 16/9 the pixels of a y unit on the
// 16:9 screen, so an uncompensated square size draws the
// square PNGs stretched flat — his photo verdict, 2026-11-08).
// No-op when the icons are not ready.
void BtnDrawIcon(BtnIcon icon, float cx, float cy, float size,
                 float alpha);

// The on-screen width a glyph of the given height occupies
// after the aspect compensation — for surfaces that advance
// horizontally per glyph (welcome sequences, the corner
// hint's bar), so their spacing matches what is drawn.
float BtnIconWidth(float height);

// Map an INPUT_* token body (the span between the tildes, as
// menu.cpp's hint parser slices it) to an icon. Returns false
// when the token has no glyph — the caller then keeps the
// whole line on the text path.
bool BtnIconForInputToken(const char* span, int32_t len,
                          BtnIcon& out);

// Parse a welcome-table bind string ("LB + D-pad Up") into its
// icon sequence. '+' words are separators (spacing only).
// Returns the icon count, or -1 when any word is unmapped —
// the caller then keeps the bind's text.
int32_t BtnParseBind(const char* bind, BtnIcon* out, int32_t cap);
