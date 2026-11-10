// btnicons — see btnicons.h for the contract. The texture
// extension's own rules (SDK docs/EXTENSIONS.md): PNG assets
// are read from assets/<plugin-id>/<filename> (this plugin's
// id is "lspdnx"), flat ASCII names, at most 16 cached
// textures per plugin — this set is 14 — loaded once, outside
// callbacks; a missing file makes createTexture return 0.
#include "script.h"
#include "btnicons.h"

namespace {

// The 14 files, in BtnIcon order, exactly as they sit in
// assets/lspdnx/ on his card (renamed flat from the White
// 128w set: "Pro D-Pad Up.png" -> "dpad_up.png", etc.).
constexpr const char* kBtnFiles[kBtnIconCount] = {
    "a.png",        "b.png",       "x.png",       "y.png",
    "l.png",        "r.png",       "zl.png",      "zr.png",
    "plus.png",     "minus.png",   "dpad_up.png", "dpad_down.png",
    "dpad_left.png", "dpad_right.png",
};

int32_t g_btnIds[kBtnIconCount] = {};
bool g_btnAttempted = false;
bool g_btnReady = false;
int32_t g_btnNextIndex = 0;

// Aspect compensation: normalized screen units are not
// square pixels. On the 16:9 screen (docked and handheld)
// one x unit spans 16/9 the pixels of one y unit, so a glyph
// drawn with equal normalized width and height comes out
// stretched 16:9 flat (his photo verdict, 2026-11-08). The
// PNGs are square, so the width handed to drawTexture is the
// height scaled by 9/16; the drawn glyph is then square in
// pixels.
constexpr float kBtnWidthPerHeight = 9.0f / 16.0f;

bool SpanEq(const char* span, int32_t len, const char* name) {
    int32_t i = 0;
    for (; name[i]; ++i)
        if (i >= len || span[i] != name[i]) return false;
    return i == len;
}

bool WordEq(const char* s, int32_t len, const char* name) {
    return SpanEq(s, len, name);
}

} // namespace

void BtnIconsEnsureLoaded() {
    if (g_btnAttempted) return;
    g_btnAttempted = true;
    if ((getScriptHookCapabilities() &
         SHV_NX_CAP_CUSTOM_TEXTURES) == 0)
        return;
    for (int32_t i = 0; i < kBtnIconCount; ++i) {
        g_btnIds[i] = createTexture(kBtnFiles[i]);
        if (g_btnIds[i] == 0) return; // ready stays false
    }
    g_btnReady = true;
}

bool BtnIconsReady() { return g_btnReady; }

void BtnIconsBeginSurface(int32_t indexBase) {
    g_btnNextIndex = indexBase;
}

void BtnDrawIcon(BtnIcon icon, float cx, float cy, float size,
                 float alpha) {
    if (!g_btnReady) return;
    if (icon < 0 || icon >= kBtnIconCount) return;
    const int32_t id = g_btnIds[icon];
    if (id == 0) return;
    if (g_btnNextIndex > 63) return; // the runtime's slot cap
    drawTexture(id, g_btnNextIndex++, 0, 0,
                size * kBtnWidthPerHeight, size, 0.5f, 0.5f, cx,
                cy, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, alpha);
}

float BtnIconWidth(float height) {
    return height * kBtnWidthPerHeight;
}

bool BtnIconForInputToken(const char* span, int32_t len,
                          BtnIcon& out) {
    if (SpanEq(span, len, "INPUT_FRONTEND_ACCEPT")) {
        out = kBtnA;
    } else if (SpanEq(span, len, "INPUT_FRONTEND_CANCEL")) {
        out = kBtnB;
    } else if (SpanEq(span, len, "INPUT_FRONTEND_X")) {
        out = kBtnX;
    } else if (SpanEq(span, len, "INPUT_FRONTEND_Y")) {
        out = kBtnY;
    } else if (SpanEq(span, len, "INPUT_FRONTEND_LB") ||
               SpanEq(span, len, "INPUT_FRONTEND_LEFT_SHOULDER")) {
        out = kBtnL;
    } else if (SpanEq(span, len, "INPUT_FRONTEND_RB") ||
               SpanEq(span, len,
                      "INPUT_FRONTEND_RIGHT_SHOULDER")) {
        out = kBtnR;
    } else if (SpanEq(span, len, "INPUT_FRONTEND_UP")) {
        out = kBtnDpadUp;
    } else if (SpanEq(span, len, "INPUT_FRONTEND_DOWN")) {
        out = kBtnDpadDown;
    } else if (SpanEq(span, len, "INPUT_FRONTEND_LEFT")) {
        out = kBtnDpadLeft;
    } else if (SpanEq(span, len, "INPUT_FRONTEND_RIGHT")) {
        out = kBtnDpadRight;
    } else {
        return false;
    }
    return true;
}

int32_t BtnParseBind(const char* bind, BtnIcon* out,
                     int32_t cap) {
    int32_t n = 0;
    int32_t i = 0;
    while (bind[i]) {
        while (bind[i] == ' ') ++i;
        if (!bind[i]) break;
        int32_t e = i;
        while (bind[e] && bind[e] != ' ') ++e;
        const int32_t len = e - i;
        const char* word = bind + i;
        i = e;
        if (WordEq(word, len, "+")) continue;
        BtnIcon icon;
        if (WordEq(word, len, "LB")) {
            icon = kBtnL;
        } else if (WordEq(word, len, "RB")) {
            icon = kBtnR;
        } else if (WordEq(word, len, "ZL")) {
            icon = kBtnZL;
        } else if (WordEq(word, len, "ZR")) {
            icon = kBtnZR;
        } else if (WordEq(word, len, "A")) {
            icon = kBtnA;
        } else if (WordEq(word, len, "B")) {
            icon = kBtnB;
        } else if (WordEq(word, len, "X")) {
            icon = kBtnX;
        } else if (WordEq(word, len, "Y")) {
            icon = kBtnY;
        } else if (WordEq(word, len, "D-pad")) {
            // The direction is the next word.
            while (bind[i] == ' ') ++i;
            if (!bind[i]) return -1;
            int32_t e2 = i;
            while (bind[e2] && bind[e2] != ' ') ++e2;
            const int32_t len2 = e2 - i;
            const char* dir = bind + i;
            i = e2;
            if (WordEq(dir, len2, "Up")) {
                icon = kBtnDpadUp;
            } else if (WordEq(dir, len2, "Down")) {
                icon = kBtnDpadDown;
            } else if (WordEq(dir, len2, "Left")) {
                icon = kBtnDpadLeft;
            } else if (WordEq(dir, len2, "Right")) {
                icon = kBtnDpadRight;
            } else {
                return -1;
            }
        } else {
            return -1;
        }
        if (n >= cap) return -1;
        out[n++] = icon;
    }
    return n;
}
