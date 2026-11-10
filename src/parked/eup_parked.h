#pragma once
// PARKED — the EUP locker (Stages 1–3, built 2026-10-20):
// the outfit catalog pages 25/26/27 (Outfit Files / Outfits /
// Variations over the baked LSPDFR + EUP Law & Order catalog),
// the Character page 28 (freemode customization), the freemode
// duty path (the pick's precedence over the loadout ped /
// preset model, the skin + variation dress at FinishDutyOn),
// the LXP14 CharStore that persisted mode + pick + skin, and
// their self-test blocks.
//
// REMOVED from the shipped build 2026-10-21 (StarkillerVv:
// "We can park eup locker, only keep the original one we
// have"): the original Police Locker (page 0 — the 9 restored
// standalone uniforms + sliders + Last Duty Outfit + Inventory) is
// the only locker again. This file is NEVER included by the
// build; everything below is verbatim from src/main.cpp at
// build 5c103d32 (the last EUP build), kept as the restore
// source.
//
// The catalog tables are parked alongside at
// src/parked/eup_tables_parked.h (GENERATED — the generator
// is parked at tools/parked/gen_eup_tables.py; its inputs are
// the LSPDFR 0.4.9 decomp XMLs and the EUP Law & Order 8.3 /
// Serve & Rescue 1.5 packs under
// ~/workspace/lspdnx_dlcs/police-dlc/source/).
//
// NOT parked (shared infrastructure, still shipped in
// src/main.cpp): the FaceStore (LXP15) civilian face pairing —
// CaptureFace / SaveCapturedFace / RestoreFaceApply, the civ
// snapshot's word-121 token, HeadBlendData, the freemode model
// constants. The pairing is snapshot correctness (it rides
// BeginDutyOn, LockerOpen, FinishRestore and
// LockerFinishRestore), not EUP surface; only its origin was
// EUP Stage 2.
//
// The LXP14 store FILES (char-a.bin / char-b.bin on the SD)
// are left untouched and unread by the shipped build: nothing
// instantiates CharStore, nothing loads them. Restoring the
// code below plus the seams listed at the bottom of this file
// brings his saved mode + pick + skin back exactly.
//
// Dependencies the blocks below assume (all still shipped):
// the SavedSettings journal, the store tag constants
// (kStoreTagChar stays in main.cpp — the stores self-test
// still pins all 15 LXP tags), FloatBits/BitsFloat, the menu
// core (MenuUi, DutyFlowContextHolds), the station log
// (LogCat/LogNum/LogHex32, g_stationLogDirty), StrBuf, the
// ped component/prop natives, and — for the skin appliers —
// HeadBlendData + the head/hair natives (still in main.cpp
// with the face pairing).

#include <stdint.h>

// ---------- EUP locker character store (LXP14) ------------------------------
// The EUP outfit pages' persisted state (EUP Locker Stage 1,
// docs/EUP-LOCKER-PREP.md): the locker mode plus the last
// applied catalog pick. Journaled like the stores above (tag
// 0x4C585045 = "LXP14", files char-a.bin / char-b.bin).
// Layout v1 (48 words, FROZEN — Stage 2 filled the reserved
// words, the version stays 1 and the word count stays 48):
// w0 mode (0 = Standard, 1 = EUP freemode), w1 pickFile,
// w2 pickOutfit, w3 pickVariation (catalog indices, -1 =
// none), w4 pickGender (0 male, 1 female, -1 = none);
// the skin section: w5 skinGender (-1 unset / 0 male /
// 1 female), w6 skinCustomized (0/1), w7..w12 blend
// heads/tex (6 int32), w13..w15 blend mixes (float
// bit-cast), w16 eyeColour (-1 = unset), w17..w29
// overlay[13] packed (value int8 at bits 0..7, stored as
// value+1 so -1/none = 0; opacity x100 at bits 8..15,
// 0 = unset -> apply 1.0), w30..w42 overlayTint[13] packed
// (rampType bits 0..7, tint bits 8..15, tint2 bits 16..23;
// all-zero = no tint call), w43 hairTint, w44 hairTint2
// (-1 = unset), w45 hairDrawable (-1 = unset), w46
// hairTexture, w47 spare zero. Load validates every pick
// index against the baked catalog counts (eup_tables.h)
// and clamps an out-of-range pick to none. Legacy handling:
// Stage 1 saves zero-filled w5..47, so they load with
// skinCustomized = 0 — the skin is unset and ApplySkin is
// a no-op; that IS the pre-Stage-2 behaviour, unchanged.
struct FreemodeSkin {
    int32_t gender = -1;
    bool customized = false;
    int32_t blend[6]{};
    float blendMix[3]{};
    int32_t eyeColour = -1;
    bool overlayPresent[13]{};
    int32_t overlayValue[13];
    int32_t overlayOpacity100[13]{};
    bool overlayTintPresent[13]{};
    int32_t overlayRamp[13]{};
    int32_t overlayTint[13]{};
    int32_t overlayTint2[13]{};
    int32_t hairTint = -1;
    int32_t hairTint2 = -1;
    int32_t hairDrawable = -1;
    int32_t hairTexture = 0;
    FreemodeSkin() {
        for (int i = 0; i < 13; ++i) overlayValue[i] = -1;
    }
};
// Pack/unpack of the skin section only (w5..w47 of the
// 48-word CharStore record; w0..w4 stay the pick section's).
void PackFreemodeSkin(const FreemodeSkin& s, uint32_t (&w)[48]) {
    w[5] = uint32_t(s.gender);
    w[6] = s.customized ? 1u : 0u;
    for (int i = 0; i < 6; ++i) w[7 + i] = uint32_t(s.blend[i]);
    for (int i = 0; i < 3; ++i) w[13 + i] = FloatBits(s.blendMix[i]);
    w[16] = uint32_t(s.eyeColour);
    for (int i = 0; i < 13; ++i) {
        w[17 + i] = s.overlayPresent[i]
                        ? (uint32_t(s.overlayValue[i] + 1) & 0xFFu) |
                              ((uint32_t(s.overlayOpacity100[i]) & 0xFFu)
                               << 8)
                        : 0u;
        w[30 + i] = s.overlayTintPresent[i]
                        ? (uint32_t(s.overlayRamp[i]) & 0xFFu) |
                              ((uint32_t(s.overlayTint[i]) & 0xFFu) << 8) |
                              ((uint32_t(s.overlayTint2[i]) & 0xFFu) << 16)
                        : 0u;
    }
    w[43] = uint32_t(s.hairTint);
    w[44] = uint32_t(s.hairTint2);
    w[45] = uint32_t(s.hairDrawable);
    w[46] = uint32_t(s.hairTexture);
    w[47] = 0;
}
void ParseFreemodeSkin(const uint32_t (&w)[48], FreemodeSkin& s) {
    s = FreemodeSkin{};
    s.gender = int32_t(w[5]);
    if (s.gender < -1 || s.gender > 1) s.gender = -1;
    s.customized = w[6] != 0;
    for (int i = 0; i < 6; ++i) s.blend[i] = int32_t(w[7 + i]);
    for (int i = 0; i < 3; ++i) s.blendMix[i] = BitsFloat(w[13 + i]);
    s.eyeColour = int32_t(w[16]);
    for (int i = 0; i < 13; ++i) {
        const uint32_t v = w[17 + i];
        s.overlayPresent[i] = v != 0;
        s.overlayValue[i] = int32_t(v & 0xFFu) - 1;
        s.overlayOpacity100[i] = int32_t((v >> 8) & 0xFFu);
        const uint32_t t = w[30 + i];
        s.overlayTintPresent[i] = t != 0;
        s.overlayRamp[i] = int32_t(t & 0xFFu);
        s.overlayTint[i] = int32_t((t >> 8) & 0xFFu);
        s.overlayTint2[i] = int32_t((t >> 16) & 0xFFu);
    }
    s.hairTint = int32_t(w[43]);
    s.hairTint2 = int32_t(w[44]);
    s.hairDrawable = int32_t(w[45]);
    s.hairTexture = int32_t(w[46]);
}

struct CharStore {
    ScriptHook::Util::SavedSettings<48> store;
    int32_t mode = 0;
    int32_t pickFile = -1;
    int32_t pickOutfit = -1;
    int32_t pickVariation = -1;
    int32_t pickGender = -1;
    FreemodeSkin skin;
    CharStore() : store(kStoreTagChar, 1, "char-a.bin", "char-b.bin") {}
    void Load() {
        uint32_t w[48]{};
        if (!store.Load(w)) return;
        mode = int32_t(w[0]) == 1 ? 1 : 0;
        pickFile = int32_t(w[1]);
        if (pickFile < 0 || pickFile >= kEupFileCount) pickFile = -1;
        pickOutfit = int32_t(w[2]);
        if (pickOutfit < 0 || pickOutfit >= kEupOutfitCount)
            pickOutfit = -1;
        pickVariation = int32_t(w[3]);
        if (pickVariation < 0 || pickVariation >= kEupVariationCount)
            pickVariation = -1;
        pickGender = int32_t(w[4]);
        if (pickGender < -1 || pickGender > 1) pickGender = -1;
        ParseFreemodeSkin(w, skin);
    }
    void Save() {
        uint32_t w[48]{};
        w[0] = uint32_t(mode);
        w[1] = uint32_t(pickFile);
        w[2] = uint32_t(pickOutfit);
        w[3] = uint32_t(pickVariation);
        w[4] = uint32_t(pickGender);
        PackFreemodeSkin(skin, w);
        (void)store.Save(w);
    }
};
CharStore* g_charStore = nullptr;

// ----- from the duty section: the EUP shift test, the
// forward declarations, and the skin appliers -------------
// An EUP shift: CharStore mode is EUP Freemode AND a catalog
// pick is standing (the same test at BeginDutyOn's model
// resolution and at FinishDutyOn's dress step).
bool IsEupDutyShift() {
    return g_charStore && g_charStore->mode == 1 &&
           g_charStore->pickVariation >= 0 &&
           g_charStore->pickVariation < kEupVariationCount;
}
void EupDutyLogPush(uint32_t model, int32_t applied, int32_t skipped,
                    int32_t skin);
void EupApplyForDuty(Ped ped, int32_t varIdx, int32_t& applied,
                     int32_t& skipped);

// Per-field skin appliers (EUP Stage 3 factoring): the full
// apply below and the Character page's live per-field applies
// share these exactly — one implementation of each field's
// native calls, so the preview can never drift from the duty
// dress. Blend: the full SET_PED_HEAD_BLEND_DATA from the
// skin (isParent=false). Overlay: a present slot applies at
// its packed opacity (0 = unset -> 1.0) plus its tint call
// when a tint word is present; an absent slot writes nothing.
// Eye: only when set. Hair component (slot 2): only when a
// drawable is set, count-verified exactly like
// EupApplyVariation's items.
void SkinApplyBlend(Ped ped, const FreemodeSkin& sk) {
    PED::SET_PED_HEAD_BLEND_DATA(ped, sk.blend[0], sk.blend[1],
                                 sk.blend[2], sk.blend[3], sk.blend[4],
                                 sk.blend[5], sk.blendMix[0],
                                 sk.blendMix[1], sk.blendMix[2], false);
}
void SkinApplyOverlay(Ped ped, const FreemodeSkin& sk, int32_t slot) {
    if (slot < 0 || slot >= 13 || !sk.overlayPresent[slot]) return;
    const float opacity =
        sk.overlayOpacity100[slot] == 0
            ? 1.0f
            : float(sk.overlayOpacity100[slot]) / 100.0f;
    PED::SET_PED_HEAD_OVERLAY(ped, slot, sk.overlayValue[slot],
                              opacity);
    if (sk.overlayTintPresent[slot])
        PED::SET_PED_HEAD_OVERLAY_TINT(ped, slot, sk.overlayRamp[slot],
                                       sk.overlayTint[slot],
                                       sk.overlayTint2[slot]);
}
void SkinApplyEye(Ped ped, const FreemodeSkin& sk) {
    if (sk.eyeColour >= 0)
        PED::SET_HEAD_BLEND_EYE_COLOR(ped, sk.eyeColour);
}
void SkinApplyHairComp(Ped ped, const FreemodeSkin& sk) {
    if (sk.hairDrawable < 0) return;
    const int32_t nd =
        PED::GET_NUMBER_OF_PED_DRAWABLE_VARIATIONS(ped, 2);
    if (sk.hairDrawable >= nd) return;
    const int32_t nt = PED::GET_NUMBER_OF_PED_TEXTURE_VARIATIONS(
        ped, 2, sk.hairDrawable);
    if (sk.hairTexture >= 0 && sk.hairTexture < nt)
        PED::SET_PED_COMPONENT_VARIATION(ped, 2, sk.hairDrawable,
                                         sk.hairTexture, 0);
}
// Apply a whole skin to a freemode ped: no-op unless the
// skin is customized. Head blend first, then overlays, eye
// colour, and the hair component — the per-field appliers
// above, in this order.
void ApplySkinData(Ped ped, const FreemodeSkin& sk) {
    if (!ped || !sk.customized) return;
    SkinApplyBlend(ped, sk);
    for (int32_t slot = 0; slot < 13; ++slot)
        SkinApplyOverlay(ped, sk, slot);
    SkinApplyEye(ped, sk);
    SkinApplyHairComp(ped, sk);
}
// Apply the CharStore skin to a freemode ped (FinishDutyOn's
// EUP dress step, before the outfit variation): no-op unless
// the skin is customized.
void ApplySkin(Ped ped) {
    if (!ped || !g_charStore) return;
    ApplySkinData(ped, g_charStore->skin);
}

// ----- from the station-log section: the EUP ring -------
// EUP outfit applies for stations.txt (published by the EUP
// outfit pages in the Phase 4 section): one line per apply —
// the catalog indices and the applied/skipped counts (the
// skip count is the missing-content discipline made visible:
// a variation whose DLC content is not installed skips those
// items, never forces them). The HlLog ring's pattern;
// SaveStationLog prints it.
constexpr int32_t kEupLogEntries = 16;
constexpr int32_t kEupLogLineCap = 96;
char g_eupLog[kEupLogEntries][kEupLogLineCap] = {};
int32_t g_eupLogHead = 0;  // next write slot
int32_t g_eupLogCount = 0; // lines written, capped at
                           // kEupLogEntries

void EupLogPush(int32_t file, int32_t outfit, int32_t var,
                int32_t applied, int32_t skipped) {
    char* line = g_eupLog[g_eupLogHead];
    g_eupLogHead = (g_eupLogHead + 1) % kEupLogEntries;
    if (g_eupLogCount < kEupLogEntries) ++g_eupLogCount;
    int len = 0;
    const int cap = kEupLogLineCap;
    line[0] = '\0';
    LogCat(line, len, cap, "eup apply file=");
    LogNum(line, len, cap, file);
    LogCat(line, len, cap, " outfit=");
    LogNum(line, len, cap, outfit);
    LogCat(line, len, cap, " var=");
    LogNum(line, len, cap, var);
    LogCat(line, len, cap, " applied=");
    LogNum(line, len, cap, applied);
    LogCat(line, len, cap, " skipped=");
    LogNum(line, len, cap, skipped);
    g_stationLogDirty = true;
}

// The EUP duty dress (published by FinishDutyOn, EUP
// Stage 2): one line per EUP shift start, in the same ring
// SaveStationLog prints with the locker applies above.
void EupDutyLogPush(uint32_t model, int32_t applied, int32_t skipped,
                    int32_t skin) {
    char* line = g_eupLog[g_eupLogHead];
    g_eupLogHead = (g_eupLogHead + 1) % kEupLogEntries;
    if (g_eupLogCount < kEupLogEntries) ++g_eupLogCount;
    int len = 0;
    const int cap = kEupLogLineCap;
    line[0] = '\0';
    LogCat(line, len, cap, "eup duty model=");
    LogHex32(line, len, cap, model);
    LogCat(line, len, cap, " applied=");
    LogNum(line, len, cap, applied);
    LogCat(line, len, cap, " skipped=");
    LogNum(line, len, cap, skipped);
    LogCat(line, len, cap, " skin=");
    LogNum(line, len, cap, skin);
    g_stationLogDirty = true;
}

// ----- from the menu section: the pages' nav state ------
// EUP outfit pages' navigation state (session only — the
// persisted pick lives in CharStore, LXP14): which catalog
// file / outfit the browser is standing on. -1 = none.
struct EupNavState {
    int32_t fileSel = -1;
    int32_t outfitSel = -1;
};
EupNavState g_eup;

// ----- EUP outfit pages (family 4, pages 25..27) ------------------------------
// EUP Locker Stage 1 (docs/EUP-LOCKER-PREP.md, StarkillerVv
// 2026-10-20): the baked catalog (src/eup_tables.h — LSPDFR
// defaults + EUP Law & Order's 18 custom files; Serve &
// Rescue carries no outfit XML and contributes 0) browsed
// from the Police Locker as Outfit Files -> Outfits ->
// Variations, on NEW pages only — page 0 and every existing
// page are untouched. The pages hold on the duty-flow
// context (MenuPageInMenu / MenuTick), RB from the locker
// reaches them, and applying a variation dresses the
// locker-scene player ped in place. The pick and the locker
// mode persist in CharStore (LXP14); nothing here touches
// g_charLook, the preset model, or any page-0 state. Since
// Stage 2 the duty path reads the persisted mode + pick:
// an EUP shift dresses a freemode officer (BeginDutyOn /
// FinishDutyOn, in the duty section).
//
// Missing-content discipline: a variation item applies
// only when the posed ped's LIVE counts cover it (drawable
// < GET_NUMBER_OF_PED_DRAWABLE_VARIATIONS, texture <
// GET_NUMBER_OF_PED_TEXTURE_VARIATIONS; the prop pair
// likewise) — an item whose DLC content is not installed
// is logged (the stations.txt eup line's skipped count)
// and skipped, never forced. A prop drawable of -1 clears
// the anchor and counts as applied. All seven natives were
// verified three-way on 2026-10-20 (dev_ng commands_ped.sch
// hashes == SDK natives.h hashes, host native-index
// registered:true for every one): GET_NUMBER_OF_PED_
// DRAWABLE_VARIATIONS 0x37684f94e628d1ac, GET_NUMBER_OF_
// PED_TEXTURE_VARIATIONS 0x91e7da9eaffb9499, GET_NUMBER_OF_
// PED_PROP_DRAWABLE_VARIATIONS 0x83174885c2f9e9d2,
// GET_NUMBER_OF_PED_PROP_TEXTURE_VARIATIONS
// 0x7827f3e641387ab3, SET_PED_COMPONENT_VARIATION
// 0xe3752b10dc995e95, SET_PED_PROP_INDEX 0xd9d122a54ffe62b8,
// CLEAR_PED_PROP 0x920bb8b58bb3563a.
int32_t EupOutfitCountForFile(int32_t file) {
    int32_t n = 0;
    for (int32_t i = 0; i < kEupOutfitCount; ++i)
        if (kEupOutfits[i].file == file) ++n;
    return n;
}
int32_t EupVariationCountForOutfit(int32_t outfit) {
    int32_t n = 0;
    for (int32_t i = 0; i < kEupVariationCount; ++i)
        if (kEupVariations[i].outfit == outfit) ++n;
    return n;
}
// The r-th outfit of a file / variation of an outfit, as a
// global catalog index (-1 when out of range).
int32_t EupOutfitAt(int32_t file, int32_t r) {
    if (r < 0) return -1;
    for (int32_t i = 0; i < kEupOutfitCount; ++i) {
        if (kEupOutfits[i].file != file) continue;
        if (r == 0) return i;
        --r;
    }
    return -1;
}
int32_t EupVariationAt(int32_t outfit, int32_t r) {
    if (r < 0) return -1;
    for (int32_t i = 0; i < kEupVariationCount; ++i) {
        if (kEupVariations[i].outfit != outfit) continue;
        if (r == 0) return i;
        --r;
    }
    return -1;
}
// The display window's first row for a page of `total`
// rows: the 18-row panel shows the slice that keeps the
// selection visible (DrawMenu's drawFirst for pages
// 25..27; every other page draws from 0).
int32_t EupDrawFirst(int32_t total) {
    if (total <= kMenuMaxDisplayRows) return 0;
    int32_t first = g_menu.row - (kMenuMaxDisplayRows - 1);
    if (first < 0) first = 0;
    if (first + kMenuMaxDisplayRows > total)
        first = total - kMenuMaxDisplayRows;
    return first;
}

int32_t EupFileMenuRowCount() { return 1 + kEupFileCount; }
void EupFileMenuRow(int32_t row, const char*& label, StrBuf& value) {
    if (row == 0) {
        label = "Locker Mode";
        value.Add(g_charStore && g_charStore->mode == 1
                      ? "EUP Freemode"
                      : "Standard");
        return;
    }
    const int32_t file = row - 1;
    if (file < 0 || file >= kEupFileCount) {
        label = "-";
        return;
    }
    label = kEupFiles[file].name;
    value.Num(EupOutfitCountForFile(file));
}
int32_t EupOutfitMenuRowCount() {
    if (g_eup.fileSel < 0 || g_eup.fileSel >= kEupFileCount)
        return 0;
    return EupOutfitCountForFile(g_eup.fileSel);
}
void EupOutfitMenuRow(int32_t row, const char*& label, StrBuf& value) {
    const int32_t outfit = EupOutfitAt(g_eup.fileSel, row);
    if (outfit < 0) {
        label = "-";
        return;
    }
    label = kEupOutfits[outfit].name;
    value.Num(EupVariationCountForOutfit(outfit));
}
int32_t EupVariationMenuRowCount() {
    if (g_eup.outfitSel < 0 || g_eup.outfitSel >= kEupOutfitCount)
        return 0;
    return EupVariationCountForOutfit(g_eup.outfitSel);
}
void EupVariationMenuRow(int32_t row, const char*& label,
                         StrBuf& value) {
    const int32_t var = EupVariationAt(g_eup.outfitSel, row);
    if (var < 0) {
        label = "-";
        return;
    }
    label = kEupVariations[var].name;
    value.Add(kEupVariations[var].gender == 1 ? "Female" : "Male");
}

struct EupApplyResult {
    int32_t applied = 0;
    int32_t skipped = 0;
};
// Dress `ped` in one fully-resolved catalog variation (the
// bake folded its <Base> chain in — see eup_tables.h). The
// missing-content discipline above governs every item.
EupApplyResult EupApplyVariation(Ped ped, int32_t varIdx) {
    EupApplyResult r;
    if (!ped || varIdx < 0 || varIdx >= kEupVariationCount)
        return r;
    const EupVariationDef& v = kEupVariations[varIdx];
    for (int32_t i = 0; i < v.compCount; ++i) {
        const EupCompDef& c = kEupComps[v.compStart + i];
        const int32_t nd =
            PED::GET_NUMBER_OF_PED_DRAWABLE_VARIATIONS(ped, c.id);
        if (c.drawable < 0 || c.drawable >= nd) {
            ++r.skipped;
            continue;
        }
        const int32_t nt = PED::GET_NUMBER_OF_PED_TEXTURE_VARIATIONS(
            ped, c.id, c.drawable);
        if (c.texture < 0 || c.texture >= nt) {
            ++r.skipped;
            continue;
        }
        PED::SET_PED_COMPONENT_VARIATION(ped, c.id, c.drawable,
                                         c.texture, 0);
        ++r.applied;
    }
    for (int32_t i = 0; i < v.propCount; ++i) {
        const EupPropDef& p = kEupProps[v.propStart + i];
        if (p.drawable == -1) {
            PED::CLEAR_PED_PROP(ped, p.anchor);
            ++r.applied;
            continue;
        }
        const int32_t nd =
            PED::GET_NUMBER_OF_PED_PROP_DRAWABLE_VARIATIONS(
                ped, p.anchor);
        if (p.drawable < 0 || p.drawable >= nd) {
            ++r.skipped;
            continue;
        }
        const int32_t nt =
            PED::GET_NUMBER_OF_PED_PROP_TEXTURE_VARIATIONS(
                ped, p.anchor, p.drawable);
        if (p.texture < 0 || p.texture >= nt) {
            ++r.skipped;
            continue;
        }
        PED::SET_PED_PROP_INDEX(ped, p.anchor, p.drawable,
                                p.texture, true);
        ++r.applied;
    }
    return r;
}

// FinishDutyOn's dress step (EUP Stage 2): the same apply
// under the same missing-content discipline, reported
// through out-params for the duty machine far above.
void EupApplyForDuty(Ped ped, int32_t varIdx, int32_t& applied,
                     int32_t& skipped) {
    const EupApplyResult r = EupApplyVariation(ped, varIdx);
    applied = r.applied;
    skipped = r.skipped;
}

void EupMenuActivateRow(int32_t row) {
    if (g_menu.page == 25) {
        if (row == 0) {
            // Locker Mode: flip and persist (Stage 2: the
            // duty path reads this at the next shift start).
            if (!g_charStore) return;
            g_charStore->mode = g_charStore->mode == 1 ? 0 : 1;
            g_charStore->Save();
            return;
        }
        const int32_t file = row - 1;
        if (file < 0 || file >= kEupFileCount) return;
        g_eup.fileSel = file;
        g_eup.outfitSel = -1;
        g_menu.page = 26;
        g_menu.row = 0;
        return;
    }
    if (g_menu.page == 26) {
        const int32_t outfit = EupOutfitAt(g_eup.fileSel, row);
        if (outfit < 0) return;
        g_eup.outfitSel = outfit;
        g_menu.page = 27;
        g_menu.row = 0;
        return;
    }
    if (g_menu.page == 27) {
        const int32_t var = EupVariationAt(g_eup.outfitSel, row);
        if (var < 0) return;
        Ped ped = 0;
        if (!PlayerReady(ped)) return;
        const EupApplyResult r = EupApplyVariation(ped, var);
        // Persist the pick (and the EUP mode with it).
        if (g_charStore) {
            g_charStore->mode = 1;
            g_charStore->pickFile = g_eup.fileSel;
            g_charStore->pickOutfit = g_eup.outfitSel;
            g_charStore->pickVariation = var;
            g_charStore->pickGender = kEupVariations[var].gender;
            g_charStore->Save();
        }
        StrBuf msg;
        msg.Add("Outfit: ");
        msg.Add(kEupOutfits[g_eup.outfitSel].name);
        msg.Add(" - ");
        msg.Add(kEupVariations[var].name);
        if (r.skipped > 0) {
            msg.Add(" (");
            msg.Num(r.skipped);
            msg.Add(" items unavailable)");
        }
        Notify(msg.buf);
        EupLogPush(g_eup.fileSel, g_eup.outfitSel, var, r.applied,
                   r.skipped);
        return; // stay on page 27
    }
}

// ----- Character page (family 4, page 28) -------------------------------------
// EUP Locker Stage 3 (docs/EUP-LOCKER-PREP.md step 6): the
// freemode customization page. Thirteen slider rows over a
// WORKING COPY of the CharStore skin (CharEdit()): the copy
// initializes when the char preview activates — from the
// stored skin when it is customized, else defaults (gender
// = the pick's gender, blend parents 0, shape/skin mixes
// 0.5, everything else unset; the third parents and the
// third mix stay 0 always). The copy's gender is the pick's
// gender at all times — the Gender row is the only gender
// writer, and it writes the pick with the skin. EVERY
// adjust mutates the copy, marks it customized, persists
// the WHOLE CharStore, and applies the changed field live
// to the preview ped through the shared per-field appliers
// (SkinApplyBlend / SkinApplyOverlay / SkinApplyEye /
// SkinApplyHairComp — the same code ApplySkin runs at duty
// dress). A visit with no adjust persists nothing.
//
// Natives: the Stage-2 verified set plus GET_PED_HEAD_
// OVERLAY_NUM (0x3d91d10f4eb20d19 — dev_ng commands_ped.sch
// hash == SDK natives.h hash == host native-index
// registered:true, verified three-way 2026-10-20).
// GET_NUM_EYE_COLORS (0xdedf8e927d94a1cf) FAILED that
// verification: dev_ng and the SDK agree on the hash, but
// the host native-index marks it registered:false — so it
// is NEVER called here and the Eye Colour row clamps to
// the fixed range 0..31 (the freemode eye-colour count on
// this build's data) instead of a live count.
//
// Row map (blend fields are FreemodeSkin's: blend[0..2] =
// shape parents 1..3, blend[3..5] = skin parents 1..3,
// blendMix[0] = shape mix, [1] = skin mix, [2] = third
// mix): 0 Gender · 1 Shape Parent 1 (blend[0]) · 2 Shape
// Parent 2 (blend[1]) · 3 Skin Parent 1 (blend[3]) ·
// 4 Skin Parent 2 (blend[4]) · 5 Shape Mix (blendMix[0],
// shown %) · 6 Skin Mix (blendMix[1], %) · 7 Hair Style
// (hairDrawable) · 8 Hair Colour (hairTint = hairTint2) ·
// 9 Facial Hair (overlay slot 1) · 10 Eyebrows (overlay
// slot 2) · 11 Eyebrow Colour (slot-2 tint word) ·
// 12 Eye Colour. The prep doc's "Skin tone" is rows 3/4/6
// (Skin Parents + Skin Mix) — there is no separate tone
// field in the blend data.
// The working copy lives in zero-init storage and is
// constructed on first use: FreemodeSkin has a user
// constructor, so a file-scope instance would emit a
// DT_INIT_ARRAY dynamic initializer, which the loader
// forbids (the state rule every .bss struct in this tree
// follows). CharEdit() is the only access path.
bool g_charEditBuilt = false;
alignas(FreemodeSkin) uint8_t g_charEditStorage[sizeof(FreemodeSkin)];
FreemodeSkin& CharEdit() {
    FreemodeSkin* p =
        reinterpret_cast<FreemodeSkin*>(g_charEditStorage);
    if (!g_charEditBuilt) {
        *p = FreemodeSkin{};
        g_charEditBuilt = true;
    }
    return *p;
}
struct CharSceneState {
    bool active = false;     // the char preview owns the ped
    bool editInit = false;   // CharEdit() holds this visit's copy
    bool skinLive = false;   // dress applies the copy's skin
    uint32_t stageModel = 0; // freemode model whose load we await
    int32_t stageDeadline = 0;
    uint32_t dressedModel = 0; // stamps of the standing dress:
    int32_t dressedGender = -1; // model + pick gender +
    int32_t dressedVariation = -1; // variation it was dressed with
    int32_t hairCount = 0;   // comp-2 drawable count at dress time
    int32_t baseHairDrawable = -1; // the variation-only hair
    int32_t baseHairTexture = 0;   // (the Hair Style "Default")
    bool baseHairKnown = false;
} g_charScene;

bool CharStrEq(const char* a, const char* b) {
    if (!a || !b) return false;
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}
int32_t CharWrap(int32_t v, int32_t lo, int32_t hi) {
    if (v < lo) return hi;
    if (v > hi) return lo;
    return v;
}
// Initialize the working copy for a visit (idempotent
// within the visit): the stored skin when customized, else
// the defaults — with the gender ALWAYS the pick's.
void CharEnsureEdit() {
    if (g_charScene.editInit) return;
    g_charScene.editInit = true;
    int32_t gender = g_charStore ? g_charStore->pickGender : 0;
    if (gender < 0 || gender > 1) gender = 0;
    if (g_charStore && g_charStore->skin.customized) {
        CharEdit() = g_charStore->skin;
    } else {
        CharEdit() = FreemodeSkin{};
        CharEdit().blendMix[0] = 0.5f;
        CharEdit().blendMix[1] = 0.5f;
    }
    CharEdit().gender = gender;
}
// Persist an adjust: the copy becomes the stored skin
// (customized), the whole CharStore saves, and the preview
// dress from here on applies the copy's skin.
void CharPersistEdit() {
    CharEdit().customized = true;
    g_charScene.skinLive = true;
    if (!g_charStore) return;
    g_charStore->skin = CharEdit();
    g_charStore->Save();
}
// The live preview ped for per-field applies: the char
// scene must be standing dressed (a mid-stage adjust is
// persisted only — the completion dress applies the whole
// copy, so nothing is lost).
bool CharPreviewPed(Ped& ped) {
    ped = 0;
    if (!g_charScene.active || g_charScene.dressedModel == 0)
        return false;
    return PlayerReady(ped);
}
// Facial Hair (slot 1) tint follows Hair Colour: rampType
// 1, tint = tint2 = hairTint when a hair colour is set;
// with no hair colour set there is NO tint word (and, at
// live-apply time, no tint call — SkinApplyOverlay's rule).
void CharSyncBeardTint() {
    if (CharEdit().hairTint >= 0) {
        CharEdit().overlayTintPresent[1] = true;
        CharEdit().overlayRamp[1] = 1;
        CharEdit().overlayTint[1] = CharEdit().hairTint;
        CharEdit().overlayTint2[1] = CharEdit().hairTint;
    } else {
        CharEdit().overlayTintPresent[1] = false;
    }
}

int32_t CharMenuRowCount() { return 13; }
void CharMenuRow(int32_t row, const char*& label, StrBuf& value) {
    CharEnsureEdit();
    const FreemodeSkin& sk = CharEdit();
    switch (row) {
        case 0:
            label = "Gender";
            value.Add(sk.gender == 1 ? "Female" : "Male");
            return;
        case 1: label = "Shape Parent 1"; value.Num(sk.blend[0]); return;
        case 2: label = "Shape Parent 2"; value.Num(sk.blend[1]); return;
        case 3: label = "Skin Parent 1"; value.Num(sk.blend[3]); return;
        case 4: label = "Skin Parent 2"; value.Num(sk.blend[4]); return;
        case 5:
            label = "Shape Mix";
            value.Num(int32_t(sk.blendMix[0] * 100.0f + 0.5f));
            value.Add("%");
            return;
        case 6:
            label = "Skin Mix";
            value.Num(int32_t(sk.blendMix[1] * 100.0f + 0.5f));
            value.Add("%");
            return;
        case 7:
            label = "Hair Style";
            if (sk.hairDrawable < 0) value.Add("Default");
            else value.Num(sk.hairDrawable);
            return;
        case 8:
            label = "Hair Colour";
            if (sk.hairTint < 0) value.Add("Default");
            else value.Num(sk.hairTint);
            return;
        case 9:
            label = "Facial Hair";
            if (!sk.overlayPresent[1]) value.Add("None");
            else value.Num(sk.overlayValue[1]);
            return;
        case 10:
            label = "Eyebrows";
            if (!sk.overlayPresent[2]) value.Add("None");
            else value.Num(sk.overlayValue[2]);
            return;
        case 11:
            label = "Eyebrow Colour";
            if (!sk.overlayTintPresent[2]) value.Add("Default");
            else value.Num(sk.overlayTint[2]);
            return;
        default:
            label = "Eye Colour";
            // The row's range is 0..31 (see the header: the
            // count native is unregistered); an unset eye
            // reads as its range's first value until dialled.
            value.Num(sk.eyeColour < 0 ? 0 : sk.eyeColour);
            return;
    }
}

void CharMenuAdjustRow(int32_t row, int32_t dir) {
    if (dir == 0 || !g_charStore) return;
    CharEnsureEdit();
    Ped ped = 0;
    const bool live = CharPreviewPed(ped);
    switch (row) {
        case 0: {
            // Gender — the coherence rule: the flip moves
            // the PICK to the same outfit's same-name
            // variation of the other gender (pickVariation /
            // pickGender / skinGender all update, persisted
            // together, and the preview re-dresses on the
            // new model). No paired variation: the flip is
            // REFUSED — feed, and nothing changes (no
            // persist, no customization mark).
            const int32_t curVar = g_charStore->pickVariation;
            if (curVar < 0 || curVar >= kEupVariationCount)
                return;
            const int32_t outfit = kEupVariations[curVar].outfit;
            const int32_t target = CharEdit().gender == 1 ? 0 : 1;
            int32_t pair = -1;
            for (int32_t i = 0; i < kEupVariationCount; ++i) {
                const EupVariationDef& v = kEupVariations[i];
                if (v.outfit != outfit || v.gender != target)
                    continue;
                if (!CharStrEq(v.name, kEupVariations[curVar].name))
                    continue;
                pair = i;
                break;
            }
            if (pair < 0) {
                StrBuf msg;
                msg.Add("No ");
                msg.Add(target == 1 ? "Female" : "Male");
                msg.Add(" variation for this outfit");
                Notify(msg.buf);
                return;
            }
            g_charStore->pickVariation = pair;
            g_charStore->pickGender = target;
            g_charStore->pickOutfit = outfit;
            g_charStore->pickFile = kEupOutfits[outfit].file;
            CharEdit().gender = target;
            CharPersistEdit(); // saves pick + skin in one record
            // The preview re-dresses on the other freemode
            // model: invalidate the dress stamps, drop any
            // in-flight stage of the old model, and the tick
            // stages the swap.
            g_charScene.stageModel = 0;
            g_charScene.dressedModel = 0;
            g_charScene.dressedGender = -1;
            g_charScene.dressedVariation = -1;
            return;
        }
        case 1: case 2: case 3: case 4: {
            static const int32_t kBlendIdx[4] = {0, 1, 3, 4};
            const int32_t idx = kBlendIdx[row - 1];
            int32_t v = CharEdit().blend[idx];
            if (v < 0) v = 0;
            if (v > 45) v = 45;
            CharEdit().blend[idx] = CharWrap(v + dir, 0, 45);
            CharPersistEdit();
            if (live) SkinApplyBlend(ped, CharEdit());
            return;
        }
        case 5: case 6: {
            const int32_t idx = row - 5; // blendMix[0] / [1]
            int32_t pct = int32_t(CharEdit().blendMix[idx] * 100.0f +
                                  0.5f);
            if (pct < 0) pct = 0;
            if (pct > 100) pct = 100;
            pct = CharWrap(pct + dir, 0, 100);
            CharEdit().blendMix[idx] = float(pct) / 100.0f;
            CharPersistEdit();
            if (live) SkinApplyBlend(ped, CharEdit());
            return;
        }
        case 7: {
            // Hair Style: -1 (Default) .. liveCount-1,
            // liveCount = the preview ped's comp-2 drawable
            // count (cached at dress time; re-read live when
            // the ped is standing). A stored style past a
            // shrunken count clamps before the step. The
            // texture resets to 0 on any style change.
            int32_t count = g_charScene.hairCount;
            if (live) {
                count = PED::GET_NUMBER_OF_PED_DRAWABLE_VARIATIONS(
                    ped, 2);
                g_charScene.hairCount = count;
            }
            if (count < 1) return;
            int32_t v = CharEdit().hairDrawable;
            if (v >= count) v = count - 1;
            v = CharWrap(v + dir, -1, count - 1);
            CharEdit().hairDrawable = v;
            CharEdit().hairTexture = 0;
            CharPersistEdit();
            if (live) {
                if (v >= 0) {
                    SkinApplyHairComp(ped, CharEdit());
                } else if (g_charScene.baseHairKnown) {
                    // Default: the variation-only hair the
                    // dress captured before the skin's hair
                    // went on — restored count-verified.
                    const int32_t nd =
                        PED::GET_NUMBER_OF_PED_DRAWABLE_VARIATIONS(
                            ped, 2);
                    if (g_charScene.baseHairDrawable >= 0 &&
                        g_charScene.baseHairDrawable < nd) {
                        const int32_t nt =
                            PED::GET_NUMBER_OF_PED_TEXTURE_VARIATIONS(
                                ped, 2, g_charScene.baseHairDrawable);
                        if (g_charScene.baseHairTexture >= 0 &&
                            g_charScene.baseHairTexture < nt)
                            PED::SET_PED_COMPONENT_VARIATION(
                                ped, 2, g_charScene.baseHairDrawable,
                                g_charScene.baseHairTexture, 0);
                    }
                }
            }
            return;
        }
        case 8: {
            // Hair Colour: -1 (Default) .. 63; hairTint and
            // hairTint2 take the same value (both unset at
            // Default). The beard's tint follows (CharSync-
            // BeardTint) in the same persist.
            int32_t v = CharEdit().hairTint;
            if (v > 63) v = 63;
            v = CharWrap(v + dir, -1, 63);
            CharEdit().hairTint = v;
            CharEdit().hairTint2 = v;
            CharSyncBeardTint();
            CharPersistEdit();
            if (live) {
                // Default live: tint 0 is the freemode
                // model's own first hair colour — the
                // preview's stand-in for the no-call state
                // a fresh duty dress produces (the persisted
                // state is exact: -1 = no tint call).
                PED::SET_PED_HAIR_TINT(ped, v >= 0 ? v : 0,
                                       v >= 0 ? v : 0);
                if (CharEdit().overlayPresent[1])
                    SkinApplyOverlay(ped, CharEdit(), 1);
            }
            return;
        }
        case 9: case 10: {
            // Overlays (Facial Hair slot 1 / Eyebrows slot
            // 2): -1 (None) .. GET_PED_HEAD_OVERLAY_NUM-1,
            // opacity stored 100. Slot 1's tint follows Hair
            // Colour; slot 2's tint word is row 11's alone
            // and survives style changes untouched.
            const int32_t slot = row - 8;
            const int32_t count = PED::GET_PED_HEAD_OVERLAY_NUM(slot);
            if (count < 1) return;
            int32_t v = CharEdit().overlayPresent[slot]
                            ? CharEdit().overlayValue[slot]
                            : -1;
            if (v >= count) v = count - 1;
            v = CharWrap(v + dir, -1, count - 1);
            if (v < 0) {
                CharEdit().overlayPresent[slot] = false;
                CharEdit().overlayValue[slot] = -1;
                CharEdit().overlayOpacity100[slot] = 0;
                if (slot == 1) CharEdit().overlayTintPresent[1] = false;
            } else {
                CharEdit().overlayPresent[slot] = true;
                CharEdit().overlayValue[slot] = v;
                CharEdit().overlayOpacity100[slot] = 100;
                if (slot == 1) CharSyncBeardTint();
            }
            CharPersistEdit();
            if (live) {
                if (v >= 0) {
                    SkinApplyOverlay(ped, CharEdit(), slot);
                } else {
                    // None, live: opacity 0 — the overlay
                    // value has no proven removal sentinel
                    // on this build, so the standing overlay
                    // is blanked in place; the persisted
                    // state is exact (absent = skipped by
                    // ApplySkin on a fresh duty ped, which
                    // starts clean).
                    PED::SET_PED_HEAD_OVERLAY(ped, slot, 0, 0.0f);
                }
            }
            return;
        }
        case 11: {
            // Eyebrow Colour: the slot-2 tint word — Default
            // (word zero / no tint call) .. 63, rampType 1,
            // tint = tint2 = the value; stored regardless of
            // whether brows are set.
            int32_t v = CharEdit().overlayTintPresent[2]
                            ? CharEdit().overlayTint[2]
                            : -1;
            if (v > 63) v = 63;
            v = CharWrap(v + dir, -1, 63);
            if (v < 0) {
                CharEdit().overlayTintPresent[2] = false;
                CharEdit().overlayRamp[2] = 0;
                CharEdit().overlayTint[2] = 0;
                CharEdit().overlayTint2[2] = 0;
            } else {
                CharEdit().overlayTintPresent[2] = true;
                CharEdit().overlayRamp[2] = 1;
                CharEdit().overlayTint[2] = v;
                CharEdit().overlayTint2[2] = v;
            }
            CharPersistEdit();
            // Live only with brows standing (a tint call on
            // an unset overlay has nothing to tint); Default
            // live writes tint 0, the same stand-in rule as
            // Hair Colour — the persisted no-call state is
            // what a fresh duty dress reproduces exactly.
            if (live && CharEdit().overlayPresent[2])
                PED::SET_PED_HEAD_OVERLAY_TINT(ped, 2, 1,
                                               v >= 0 ? v : 0,
                                               v >= 0 ? v : 0);
            return;
        }
        default: {
            // Eye Colour: 0..31 — the fixed clamp (GET_NUM_
            // EYE_COLORS is registered:false on this host;
            // see the section header). An unset eye steps
            // from 0.
            int32_t v = CharEdit().eyeColour < 0
                            ? 0
                            : CharEdit().eyeColour;
            if (v > 31) v = 31;
            v = CharWrap(v + dir, 0, 31);
            CharEdit().eyeColour = v;
            CharPersistEdit();
            if (live) SkinApplyEye(ped, CharEdit());
            return;
        }
    }
}

// ----- Character scene (the page-28 live preview) -----------------------------
// CharSceneTick runs alongside LockerSceneTick (called
// right after it in Run) and the two are mutually exclusive
// BY PAGE: LockerSceneTick stages/dresses only on its own
// previewDirty / stageModel state, which page-28 input
// never sets, and this tick stages only while page 28 is
// up. Its staging follows LockerSceneTick's discipline
// exactly: request the model, swap with SET_PLAYER_MODEL
// when loaded, re-fetch the ped, dress ONCE per activation
// / gender / variation change (the dressed stamps prevent
// any per-tick re-dress), 5 s deadline with the locker's
// keep-the-current-preview timeout shape.
//
// The dress: default variation -> the picked EUP variation
// (the variation-only hair is captured here as Hair Style's
// "Default") -> the working copy's skin, but ONLY when the
// skin is live for this visit (already customized at
// activation, or any adjust since — before the first
// adjust of an uncustomized visit the game-default face
// stands) -> hair tint, FinishDutyOn's tail rule.
void CharSceneDress(Ped ped) {
    if (!g_charStore) return;
    const int32_t varIdx = g_charStore->pickVariation;
    PED::SET_PED_DEFAULT_COMPONENT_VARIATION(ped);
    EupApplyVariation(ped, varIdx);
    g_charScene.baseHairDrawable =
        PED::GET_PED_DRAWABLE_VARIATION(ped, 2);
    g_charScene.baseHairTexture =
        PED::GET_PED_TEXTURE_VARIATION(ped, 2);
    g_charScene.baseHairKnown = true;
    g_charScene.hairCount =
        PED::GET_NUMBER_OF_PED_DRAWABLE_VARIATIONS(ped, 2);
    if (g_charScene.skinLive) {
        ApplySkinData(ped, CharEdit());
        if (CharEdit().hairTint >= 0)
            PED::SET_PED_HAIR_TINT(ped, CharEdit().hairTint,
                                   CharEdit().hairTint2 >= 0
                                       ? CharEdit().hairTint2
                                       : 0);
    }
    // The stamps record the ped ACTUALLY dressed (its live
    // model), never an assumed one.
    g_charScene.dressedModel = ENTITY::GET_ENTITY_MODEL(ped);
    g_charScene.dressedGender = g_charStore->pickGender;
    g_charScene.dressedVariation = varIdx;
}
void CharSceneClear() {
    g_charScene.active = false;
    g_charScene.editInit = false;
    g_charScene.skinLive = false;
    g_charScene.stageModel = 0;
    g_charScene.dressedModel = 0;
    g_charScene.dressedGender = -1;
    g_charScene.dressedVariation = -1;
    g_charScene.hairCount = 0;
    g_charScene.baseHairKnown = false;
}
// Hand the ped back to the locker scene: the locker's own
// preview refresh re-dresses it — pointing shownModel at
// the ped's ACTUAL (freemode) model and arming previewDirty
// makes LockerPreviewSync stage LockerWantModel (or, when
// the locker want IS this freemode model, re-dress in
// place through its same-model branch: default variation +
// ApplyCharLook — the same calls LockerSceneTick makes).
void CharSceneHandBack() {
    Ped ped = 0;
    if (PlayerReady(ped))
        g_locker.shownModel = ENTITY::GET_ENTITY_MODEL(ped);
    g_locker.previewDirty = true;
    CharSceneClear();
}
void CharSceneTick() {
    if (!g_charScene.active) {
        // Activation: the menu is open on page 28, the
        // locker scene is up (off duty — an on-duty visit
        // has no scene and swaps nothing; the rows still
        // edit the copy, and a standing EUP duty ped is
        // already the freemode officer), and the locker's
        // own staging has settled (its stage completes
        // first, then this tick stages the freemode model).
        if (!g_menu.open || g_menu.page != 28) return;
        if (!g_locker.active || g_locker.stageModel != 0)
            return;
        CharEnsureEdit();
        g_charScene.active = true;
        g_charScene.skinLive =
            g_charStore && g_charStore->skin.customized;
        g_charScene.dressedModel = 0;
        g_charScene.dressedGender = -1;
        g_charScene.dressedVariation = -1;
    }
    // Exit discipline (verified against the locker close
    // paths — see PHASE4-DUTYFLOW.md §14.2): the menu
    // closing under an active char preview needs NO restore
    // here, on any path. B / LB+Up close and the walk-away
    // lapse all just set g_menu.open=false, and
    // LockerSceneTick (which runs BEFORE this tick) answers
    // !g_menu.open with LockerAbort -> restoreStage ->
    // LockerFinishRestore, whose SET_PLAYER_MODEL(civilian)
    // swaps the whole ped regardless of the preview model
    // it currently wears — the civilian comes back exactly
    // from the held snapshot. Confirm is reachable only
    // from page 0, which the hand-back below precedes, so
    // its snapshot-held BeginDutyOn never meets char state.
    if (!g_menu.open) { CharSceneClear(); return; }
    if (!g_locker.active) { CharSceneClear(); return; }
    if (g_menu.page != 28) { CharSceneHandBack(); return; }
    if (g_locker.stageModel != 0) return; // locker staging owns
        // the ped this frame; the dress stamps re-evaluate
        // once it settles
    Ped ped = 0;
    if (!PlayerReady(ped)) return; // LockerSceneTick's lost-ped
        // discipline owns this case (it drops the scene
        // without touching the snapshot; the clear above
        // follows its active flag down)
    const int32_t now = MISC::GET_GAME_TIMER();
    const uint32_t want =
        (g_charStore && g_charStore->pickGender == 1)
            ? kFreemodeFemale
            : kFreemodeMale;
    if (g_charScene.stageModel != 0) {
        if (STREAMING::HAS_MODEL_LOADED(g_charScene.stageModel)) {
            const uint32_t m = g_charScene.stageModel;
            PLAYER::SET_PLAYER_MODEL(PLAYER::PLAYER_ID(), m);
            STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED(m);
            ped = PLAYER::PLAYER_PED_ID(); // re-fetch
            CharSceneDress(ped);
            if (g_dutyNat.setHeading)
                ENTITY::SET_ENTITY_HEADING(ped,
                                           g_locker.poseHeading);
            if (g_dutyNat.freezePos)
                ENTITY::FREEZE_ENTITY_POSITION(ped, true);
            g_charScene.stageModel = 0;
        } else if (now > g_charScene.stageDeadline) {
            // LockerSceneTick's timeout shape: keep the
            // current preview, drop the stage; the stamps
            // park on the ped actually standing so the tick
            // does not retry every frame — leaving and
            // re-entering the page re-arms the preview.
            g_charScene.stageModel = 0;
            g_charScene.dressedModel =
                ENTITY::GET_ENTITY_MODEL(ped);
            g_charScene.dressedGender = -2;
            g_charScene.dressedVariation = -2;
        }
        return;
    }
    if (g_charScene.dressedModel == want &&
        g_charScene.dressedGender ==
            (g_charStore ? g_charStore->pickGender : 0) &&
        g_charScene.dressedVariation ==
            (g_charStore ? g_charStore->pickVariation : -1))
        return; // standing dressed — nothing per tick
    if (ENTITY::GET_ENTITY_MODEL(ped) == want) {
        CharSceneDress(ped); // already the freemode model:
                             // dress in place
        return;
    }
    STREAMING::REQUEST_MODEL(want);
    g_charScene.stageModel = want;
    g_charScene.stageDeadline = now + 5000;
}

// ----- the removed self-test blocks (verbatim) ----------
// These ran inline in SelfTest::Step() and counted four
// Check2 checks (the catalog census, the CharStore
// loaded-state verdict, the skin pack/parse roundtrip,
// the Character row count). They are recorded here as a
// comment because their locals live in the Step() frame;
// restoring them is a paste back into Step() next to the
// FaceStore block that stayed, plus the TestReport fields
// (eupOk / charStoreOk / charSkinOk / charRowsOk), their
// g_testReport assignments, and the four report lines in
// the seam record at the bottom of this file.
/*
                // EUP outfit catalog (Stage 1, eup_tables.h —
                // generated by tools/gen_eup_tables.py): the
                // file table is the spec's 20 (2 LSPDFR
                // defaults + 18 L&O agency files), L&O carries
                // exactly 134 outfits, and every baked row is
                // in range (files/outfits cross-referenced,
                // component ids 0..11, prop anchors 0..7,
                // comp/prop slices inside their tables). The
                // CharStore (LXP14) loaded with its picks
                // inside the catalog counts (Load clamps an
                // out-of-range pick to none).
                bool eupOk = kEupFileCount == 20 &&
                             kEupLoOutfits == 134 &&
                             kEupDefaultOutfits == 65;
                if (eupOk)
                    for (int32_t i = 0; i < kEupOutfitCount; ++i)
                        if (!kEupOutfits[i].name ||
                            kEupOutfits[i].file < 0 ||
                            kEupOutfits[i].file >= kEupFileCount)
                            eupOk = false;
                if (eupOk)
                    for (int32_t i = 0; i < kEupVariationCount;
                         ++i) {
                        const EupVariationDef& v = kEupVariations[i];
                        if (!v.name || v.outfit < 0 ||
                            v.outfit >= kEupOutfitCount ||
                            (v.gender != 0 && v.gender != 1) ||
                            v.compStart < 0 ||
                            v.compStart + v.compCount >
                                kEupCompCount ||
                            v.propStart < 0 ||
                            v.propStart + v.propCount >
                                kEupPropCount)
                            eupOk = false;
                    }
                if (eupOk)
                    for (int32_t i = 0; i < kEupCompCount; ++i)
                        if (kEupComps[i].id < 0 ||
                            kEupComps[i].id > 11)
                            eupOk = false;
                if (eupOk)
                    for (int32_t i = 0; i < kEupPropCount; ++i)
                        if (kEupProps[i].anchor < 0 ||
                            kEupProps[i].anchor > 7)
                            eupOk = false;
                Check2(eupOk);
                const bool charStoreOk =
                    g_charStore != nullptr &&
                    kStoreTagChar == 0x4C585045u &&
                    (g_charStore->mode == 0 ||
                     g_charStore->mode == 1) &&
                    g_charStore->pickFile >= -1 &&
                    g_charStore->pickFile < kEupFileCount &&
                    g_charStore->pickOutfit >= -1 &&
                    g_charStore->pickOutfit < kEupOutfitCount &&
                    g_charStore->pickVariation >= -1 &&
                    g_charStore->pickVariation <
                        kEupVariationCount &&
                    g_charStore->pickGender >= -1 &&
                    g_charStore->pickGender <= 1;
                Check2(charStoreOk);
                // CharStore skin layout (EUP Stage 2): a
                // synthetic skin packs into the frozen words
                // and parses back field-for-field — the word
                // offsets are the layout assert (blend at
                // w7/w13, overlays at w17/w30, hair at w43).
                FreemodeSkin skinA, skinB;
                skinA.gender = 1;
                skinA.customized = true;
                for (int i = 0; i < 6; ++i) skinA.blend[i] = 10 + i;
                skinA.blendMix[0] = 0.25f;
                skinA.blendMix[1] = 0.5f;
                skinA.blendMix[2] = 0.75f;
                skinA.eyeColour = 3;
                skinA.overlayPresent[1] = true;
                skinA.overlayValue[1] = 4;
                skinA.overlayOpacity100[1] = 80;
                skinA.overlayTintPresent[1] = true;
                skinA.overlayRamp[1] = 1;
                skinA.overlayTint[1] = 7;
                skinA.overlayTint2[1] = 9;
                skinA.overlayPresent[12] = true;
                skinA.overlayValue[12] = -1;
                skinA.overlayOpacity100[12] = 0;
                skinA.hairTint = 5;
                skinA.hairTint2 = 6;
                skinA.hairDrawable = 2;
                skinA.hairTexture = 1;
                uint32_t skinW[48]{};
                PackFreemodeSkin(skinA, skinW);
                ParseFreemodeSkin(skinW, skinB);
                bool charSkinOk =
                    skinW[5] == 1u && skinW[6] == 1u &&
                    skinW[7] == 10u && skinW[12] == 15u &&
                    skinW[16] == 3u && skinW[43] == 5u &&
                    skinW[45] == 2u && skinW[47] == 0u &&
                    skinB.gender == skinA.gender &&
                    skinB.customized == skinA.customized &&
                    skinB.eyeColour == skinA.eyeColour &&
                    skinB.hairTint == skinA.hairTint &&
                    skinB.hairTint2 == skinA.hairTint2 &&
                    skinB.hairDrawable == skinA.hairDrawable &&
                    skinB.hairTexture == skinA.hairTexture;
                if (charSkinOk)
                    for (int i = 0; i < 6; ++i)
                        if (skinB.blend[i] != skinA.blend[i])
                            charSkinOk = false;
                if (charSkinOk)
                    for (int i = 0; i < 3; ++i)
                        if (skinB.blendMix[i] != skinA.blendMix[i])
                            charSkinOk = false;
                if (charSkinOk)
                    for (int i = 0; i < 13; ++i)
                        if (skinB.overlayPresent[i] !=
                                skinA.overlayPresent[i] ||
                            skinB.overlayValue[i] !=
                                skinA.overlayValue[i] ||
                            skinB.overlayOpacity100[i] !=
                                skinA.overlayOpacity100[i] ||
                            skinB.overlayTintPresent[i] !=
                                skinA.overlayTintPresent[i] ||
                            skinB.overlayRamp[i] != skinA.overlayRamp[i] ||
                            skinB.overlayTint[i] != skinA.overlayTint[i] ||
                            skinB.overlayTint2[i] !=
                                skinA.overlayTint2[i])
                            charSkinOk = false;
                Check2(charSkinOk);
                // Character page (EUP Stage 3): the page's
                // row count and its family-4 placement (the
                // topology pin itself is in menuOk above).
                const bool charRowsOk = CharMenuRowCount() == 13 &&
                                        MenuFamilyOf(28) == 4;
                Check2(charRowsOk);
*/

// ----- removed seam fragments (verbatim) ----------------
// The mid-function / wiring fragments that cannot live
// here as code, recorded exactly as they stood, with the
// restore site for each. Everything else the restore
// needs is a one-line re-addition, listed after these.
//
// (1) FinishDutyOn, src/main.cpp — the EUP dress branch
//     (its else body is what ships now, unconditional):
/*
    if (IsEupDutyShift()) {
        // EUP shift (Stage 2): the freemode officer is dressed
        // skin first, then the picked catalog variation, then
        // the skin's hair tint — the default variation and the
        // page-0 uniform look (ApplyCharLook) do not run: the
        // variation IS this shift's dress. The officer's agency
        // identity and inventory still come from the standing
        // agency + loadoutIdx below, exactly as any other shift.
        ApplySkin(ped);
        int32_t applied = 0, skipped = 0;
        EupApplyForDuty(ped, g_charStore->pickVariation, applied,
                        skipped);
        const FreemodeSkin& sk = g_charStore->skin;
        if (sk.customized && sk.hairTint >= 0)
            PED::SET_PED_HAIR_TINT(ped, sk.hairTint,
                                   sk.hairTint2 >= 0 ? sk.hairTint2 : 0);
        EupDutyLogPush(g_core.dutyModel, applied, skipped,
                       sk.customized ? 1 : 0);
    } else {
        PED::SET_PED_DEFAULT_COMPONENT_VARIATION(ped);
        // The default variation is the reset; the restored uniform
        // selection (the original LSPDNX's, 2026-10-19) layers on
        // top of it: the Top (JBIB) variation always — the original
        // duty path's own variation — and the creator's sliders
        // once they have been dialled this session.
        ApplyCharLook(ped);
    }
*/
//
// (2) BeginDutyOn, src/main.cpp — the pick precedence,
//     which sat between the presetModel line and
//     STREAMING::REQUEST_MODEL:
/*
    // EUP precedence (Stage 2): a standing EUP pick (mode ==
    // EUP Freemode + a valid variation) OUTRANKS presetModel —
    // the EUP pages are the newer explicit pick. Page 0 stays
    // the fallback exactly as before when mode == Standard
    // (or no pick stands): this branch is then inert.
    if (IsEupDutyShift())
        g_core.dutyModel = g_charStore->pickGender == 1
                               ? kFreemodeFemale
                               : kFreemodeMale;
*/
//
// (3) SaveStationLog, src/main.cpp — the EUP ring print,
//     which sat between the civ-invalidate block and the
//     face ring print:
/*
    // EUP outfit applies (published by the EUP outfit
    // pages): one line per apply.
    if (g_eupLogCount > 0) {
        const int32_t start =
            (g_eupLogHead + kEupLogEntries - g_eupLogCount) %
            kEupLogEntries;
        for (int32_t i = 0; i < g_eupLogCount; ++i) {
            LogCat(buf, len, cap,
                   g_eupLog[(start + i) % kEupLogEntries]);
            LogCat(buf, len, cap, "\n");
        }
    }
*/
//
// (4) WriteSelfTestFile, src/main.cpp — the four EUP
//     report lines, which sat between the PHASE4 locker
//     line and the PHASE1 facestore line:
/*
    r.Add("\nPHASE4 eup catalog files=");
    r.Num(kEupFileCount);
    r.Add(" outfits=");
    r.Num(kEupOutfitCount);
    r.Add(" variations=");
    r.Num(kEupVariationCount);
    r.Add(" ");
    r.Add(t.eupOk ? "OK" : "FAIL");
    r.Add("\nPHASE4 eup charstore tag=LXP14 words=48 ");
    r.Add(t.charStoreOk ? "OK" : "FAIL");
    r.Add("\nPHASE4 eup charskin roundtrip ");
    r.Add(t.charSkinOk ? "OK" : "FAIL");
    r.Add("\nPHASE4 character rows=13 ");
    r.Add(t.charRowsOk ? "OK" : "FAIL");
*/
//
// (5) One-line re-additions for a restore:
//   - src/main.cpp include block: #include "eup_tables.h"
//     (the tables come back from src/parked/
//     eup_tables_parked.h to src/eup_tables.h).
//   - Run(): the stack local `CharStore charStore;`, the
//     pointer wiring `g_charStore = &charStore;`, the boot
//     `charStore.Load();` (with the other stores' loads),
//     and the per-tick `CharSceneTick();` call after
//     LockerSceneTick().
//   - Menu core: kMenuPageCount 25 -> 29; the MenuPageName
//     entries for 25 "Files" / 26 "Outfits" / 27 "Variations"
//     / 28 "Character"; the MenuCurRows dispatch lines for
//     pages 25..28; MenuFamilyOf's family-4 term gains
//     25..28 back; MenuPageInMenu loses the `page >= 25`
//     retired guard and regains the four context branches
//     (25: DutyFlowContextHolds; 26/27: + the g_eup selection
//     in range; 28: DutyFlowContextHolds && IsEupDutyShift);
//     MenuTick regains the pages' close rules and the two
//     dispatch branches (25..27 A -> EupMenuActivateRow;
//     28 sliders -> CharMenuAdjustRow); MenuRowIsSlider
//     regains `case 28: return true;`; DrawMenu regains the
//     four page branches (titles OUTFIT FILES / OUTFITS /
//     VARIATIONS / CHARACTER, with EupDrawFirst windowing
//     on 25..27).
//   - Menu hooks forward declarations (after LockerConfirm /
//     LockerOpen): the EupFileMenu*/EupOutfitMenu*/
//     EupVariationMenu* set, EupMenuActivateRow, EupDrawFirst,
//     CharMenuRowCount/CharMenuRow/CharMenuAdjustRow and
//     CharSceneTick.
//   - Self-test menuOk: kMenuPageCount pin 25 -> 29, and the
//     four !MenuPageInMenu(25..28) pins become
//     MenuFamilyOf(25..28) == 4 terms plus
//     EupFileMenuRowCount() == 21.
//   - FEATURES.md / PHASE4-DUTYFLOW.md §14 / the locker
//     docs describe the pages again (the parked banners
//     there point back here).
