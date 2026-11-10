// LSPDNX — Megaphone: the megaphone subsystem behind the
// main menu's last page (29) — the order table, the play
// entry point and the speech backend layer.
// A dedicated file on StarkillerVv's future-proof order
// (2026-11-09, the addendum to the page's build order): the
// page in menu.cpp is a thin caller — it renders rows from
// the accessors and forwards A to MegaphonePlayOrder — while
// every order, context string and speech call lives here, so
// the recorded-voice bank backend and the planned couplings
// (the clear-area ped reaction, the pullover auto-line) land
// in this file later without touching menu code. See
// megaphone.h for the interface contract.
#include "core.h"
#include "megaphone.h"

namespace {

// ---------- The orders (DATA) -----------------------------------------------
// The megaphone orders (StarkillerVv, 2026-11-09: a page
// under the main menu — "it should be the last page on the
// right"). Every row is a shout: A stops the ped's current
// ambient speech, then plays the row's context through the
// vanilla speech system on the player ped.
// Four of the contexts are the engine's own hardcoded
// megaphone contexts (the 2699 source pass: those contexts
// get the PA echo/volume treatment, and the game ducks the
// car's siren while a megaphone line plays — engine
// behaviour, no code here); the other four are the Megaphone
// UI contexts. Whether the duty persona's voice carries
// these contexts on this port is UNPROVEN — this build is
// the probe, and the report's probe sheet names the
// follow-up ladder (alternate contexts, then the WITH_VOICE
// pin) as later builds. No ped reactions are wired to the
// shouts (the clear-area walk-off/panic behaviours are
// excluded scope).
struct MegaphoneOrder {
    const char* label;
    const char* context;
};
constexpr MegaphoneOrder kMegaphoneOrders[] = {
    {"Stop the vehicle", "PULL_OVER"},
    {"Stop the vehicle - warning", "PULL_OVER_WARNING"},
    {"Stop on foot", "MEGAPHONE_FOOT_PURSUIT"},
    {"Chase vehicle", "CHASE_VEHICLE_MEGAPHONE"},
    {"Clear the area", "MEGAPHONE_PED_CLEAR_STREET"},
    {"Clear the area - panic", "CLEAR_AREA_PANIC_MEGAPHONE"},
    {"No loitering", "NO_LOITERING_MEGAPHONE"},
    {"Announce arrival", "COP_ARRIVAL_ANNOUNCE_MEGAPHONE"},
};
constexpr int32_t kMegaphoneOrderCount =
    int32_t(sizeof(kMegaphoneOrders) / sizeof(kMegaphoneOrders[0]));

// ---------- The speech natives ------------------------------------------------
// Hashes verified three ways before first use (SDK
// natives.h, the host native index, dev_ng
// commands_audio.sch:677/685/899): the plain PLAY, its
// WITH_VOICE variant, and the STOP.
constexpr uint64_t kHashPlayAmbientSpeech = 0xb0c559bd7d5d270dULL;
constexpr uint64_t kHashPlayAmbientSpeechWithVoice =
    0x49c085d876a9986dULL;
constexpr uint64_t kHashStopAmbientSpeech = 0x642eeab0cfc6a636ULL;
// The speech params: the build's own megaphone speech-param
// object name (dev_ng commands_audio.sch, the SPEECH_PARAMS
// enum's FORCE_MEGAPHONE entry) — FORCE so a deliberate row
// press always speaks, MEGAPHONE for the PA playback shape.
const char* const kMegaphoneSpeechParams =
    "SPEECH_PARAMS_FORCE_MEGAPHONE";

// ---------- The backend layer -------------------------------------------------
// Playback sits behind these two steps so a second backend
// can be selected per order later (the Gary Connor bank
// lines as script sounds) without the entry point — or the
// menu — changing shape. Both steps fail dark: an
// unregistered speech native makes the press a no-op, never
// a crash (the speech natives are registered in the host
// index; the gate is the standing belt over every first-use
// native in the tree).

// Stop whatever the ped is currently saying — the
// stop-current-first rule every backend honours.
bool MegaphoneStopSpeech(Ped ped) {
    if (!nativeIsAvailable(kHashStopAmbientSpeech)) return false;
    AUDIO::STOP_CURRENT_PLAYING_AMBIENT_SPEECH(ped);
    return true;
}

// SHIPPED backend: the vanilla speech system, the ped's OWN
// voice (the plain PLAY native; no voice pin in this build).
bool MegaphonePlayVoiceSpeech(Ped ped, const MegaphoneOrder& order) {
    if (!nativeIsAvailable(kHashPlayAmbientSpeech)) return false;
    if (!MegaphoneStopSpeech(ped)) return false;
    AUDIO::PLAY_PED_AMBIENT_SPEECH_NATIVE(
        ped, order.context, kMegaphoneSpeechParams, true);
    return true;
}

// The voice-pinned variant of the same backend: the line
// plays in `voice` instead of the ped's own (dev_ng's
// WITH_VOICE form; its SyncOverNetwork default is FALSE).
// The probe ladder's fallback leg — compiled in and
// reachable, deliberately not selected by the shipped play
// path below.
bool MegaphonePlayVoiceSpeechPinned(Ped ped,
                                    const MegaphoneOrder& order,
                                    const char* voice) {
    if (!nativeIsAvailable(kHashPlayAmbientSpeechWithVoice))
        return false;
    if (!MegaphoneStopSpeech(ped)) return false;
    AUDIO::PLAY_PED_AMBIENT_SPEECH_WITH_VOICE_NATIVE(
        ped, order.context, voice, kMegaphoneSpeechParams, false);
    return true;
}

// The press's shared front half, identical for every
// backend: the row must exist, the officer must be ON DUTY
// (off duty posts the house Notify and plays nothing), and
// the player ped must be live.
bool MegaphonePressPed(int32_t row, Ped& ped) {
    if (row < 0 || row >= kMegaphoneOrderCount) return false;
    if (!g_core.onDuty) {
        Notify("Megaphone: go on duty to use the megaphone");
        return false;
    }
    ped = 0;
    return PlayerReady(ped);
}

} // namespace

int32_t MegaphoneRowCount() { return kMegaphoneOrderCount; }

void MegaphoneRow(int32_t row, const char*& label, StrBuf& value) {
    if (row < 0 || row >= kMegaphoneOrderCount) row = 0;
    label = kMegaphoneOrders[row].label;
    value.Add("Shout");
}

void MegaphoneFooter(StrBuf& out) {
    out.Add("A shouts the order through the megaphone - on duty "
            "only");
}

void MegaphonePlayOrder(int32_t row) {
    Ped ped = 0;
    if (!MegaphonePressPed(row, ped)) return;
    MegaphonePlayVoiceSpeech(ped, kMegaphoneOrders[row]);
}

void MegaphonePlayOrderWithVoice(int32_t row, const char* voice) {
    if (!voice || !voice[0]) return;
    Ped ped = 0;
    if (!MegaphonePressPed(row, ped)) return;
    MegaphonePlayVoiceSpeechPinned(ped, kMegaphoneOrders[row],
                                   voice);
}
