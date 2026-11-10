#pragma once
// Megaphone declarations: the megaphone subsystem's whole
// interface — the order-table accessors the menu page renders
// from, and the ONE play entry point. Definitions:
// megaphone.cpp.
//
// STRUCTURE RULE (StarkillerVv, 2026-11-09 — the future-proof
// addendum to the page's build order): the megaphone is a
// DEDICATED subsystem in its own file, not code inside the
// menu. The page (menu.cpp, page 29) is a thin caller: it
// renders rows from the accessors below and calls
// MegaphonePlayOrder on A. It holds no speech logic — no
// context strings, no native calls, no duty gate.
//
// Everything playback lives behind MegaphonePlayOrder, in a
// backend layer inside megaphone.cpp, so the backends swap
// without touching menu code:
//   - SHIPPED backend: the vanilla speech system — the plain
//     PLAY_PED_AMBIENT_SPEECH_NATIVE, the ped's own voice.
//   - MegaphonePlayOrderWithVoice: the voice-pinned
//     (WITH_VOICE) variant of the same backend — the speech
//     probe ladder's fallback leg (the agency voice pin).
//     Reachable inside the subsystem, NOT wired into the
//     shipped entry point: the probe decides whether a later
//     build selects it.
//   - LATER, not built: the Gary Connor recorded lines,
//     played from our audio bank as script sounds — a second
//     backend behind this same interface, chosen per order.
//     The planned couplings (the clear-area ped reaction, the
//     pullover auto-line) also land in megaphone.cpp when
//     their orders come.

// The order table (labels + speech contexts) is DATA in
// megaphone.cpp; the page renders exactly this many rows.
int32_t MegaphoneRowCount();

// Row accessors for the page's draw: the row's label, and its
// value cell (every row's cell reads "Shout").
void MegaphoneRow(int32_t row, const char*& label, StrBuf& value);

// The page's footer line.
void MegaphoneFooter(StrBuf& out);

// THE play entry point. A on a row calls exactly this. It
// owns the whole press: out-of-range is a no-op; OFF DUTY
// posts the house Notify and plays nothing; on duty it stops
// the ped's current ambient speech first, then plays the
// order through the shipped backend. An unregistered speech
// native makes the press a no-op, never a crash.
void MegaphonePlayOrder(int32_t row);

// The voice-pinned fallback leg (see the header note): same
// press contract as MegaphonePlayOrder — duty gate, stop
// first — but the line plays in the pinned voice instead of
// the ped's own. Deliberately NOT called by the shipped play
// path in this build.
void MegaphonePlayOrderWithVoice(int32_t row, const char* voice);
