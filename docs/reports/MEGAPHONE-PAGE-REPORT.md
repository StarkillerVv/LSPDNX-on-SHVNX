# MEGAPHONE PAGE — BUILD REPORT (2026-11-09, amended same day for the subsystem refactor)

**Candidate:** `560c10053e4d591ca005e8740a5c96f903c7074a2a0c6e10d8d02ba5908a8f55`
**Size:** 1,081,344 B · **ModuleId:** `f44d59c51e14b5b8eb503e919f771d458dbca940`
**Base:** `942e9a3a` (the Megaphone page build below), itself stacked
on `00b9b0e4` (cycle_tone) — the unmodified tree was clean-built
FIRST and reproduced `00b9b0e4f1424a93ef6c2d2bf23c0db5aa98cb2b8c10b15b833bdfd6b1099d2d`
byte-for-byte before any change (fidelity gate); before the
refactor, the tree was verified byte-identical to the delivered
`942e9a3a` source zip (all 72 files).
**Deliverables:** `~/workspace/lspdnx-560c1005.nro`,
`~/workspace/lspdnx-src-560c1005.zip` (SHA-256
`b798eab70dfb45d4158b834d7fcd577c559941ee2d93472eca3d0f8064969318`,
848,888 B, 74 files — the 942e9a3a set plus `src/megaphone.cpp` /
`src/megaphone.h`; written from the built tree).

> ⚠ **SIZE COLLISION:** 1,081,344 B is now shared by THREE builds —
> `00b9b0e4` (cycle_tone), `942e9a3a` and this one (`560c1005`).
> Verify the SHA-256 before copying to SD; size cannot tell them
> apart.

> **SUPERSESSION:** this candidate (`560c1005`) SUPERSEDES
> `942e9a3a` — same behaviour, new structure (the dedicated
> megaphone subsystem; section "The refactor" below). **`942e9a3a`
> should not be booted.** The sections below the refactor section
> are the original page build's record, amended only where the
> refactor changed what they name (entry point, file list).

## What was built

A **Megaphone page** in the LSPDNX main menu (StarkillerVv's order,
2026-11-09), stacked on the `00b9b0e4` tip. Each row shouts an order
through the vanilla speech system on the player ped.

## The refactor (2026-11-09 addendum) — the dedicated subsystem

StarkillerVv's structure requirement, issued minutes after the
page build: *"make sure it's future proof, we will need a
dedicated megaphone file later in the src build."* In `942e9a3a`
the page lived inline in src/menu.cpp; this candidate moves the
whole feature into its own subsystem. **Behaviour is identical to
`942e9a3a`** — same page, rows, contexts, stop-first rule, duty
gate and Notify text, same native gating. Only the structure
changed.

### Layout

- **src/megaphone.h** — the subsystem's whole interface, with the
  structure rule recorded in its header: the order-table
  accessors (`MegaphoneRowCount`, `MegaphoneRow`,
  `MegaphoneFooter`) and the ONE play entry point
  (`MegaphonePlayOrder`), plus `MegaphonePlayOrderWithVoice`,
  the voice-pinned fallback leg's entry (below).
- **src/megaphone.cpp** — a new translation unit, registered in
  BOTH build lists (build.sh `UNITS`, build-inc.py `UNITS`; 19 →
  20 units compiled). It holds:
  - the 8 orders as **DATA** (`kMegaphoneOrders`: label + context
    pairs, verbatim from the inline build);
  - the row accessors (value cell `Shout`, footer text verbatim);
  - the **play entry point** `MegaphonePlayOrder(row)` and the
    shared press front half (bounds → ON-DUTY gate + the house
    Notify → `PlayerReady`);
  - the **backend layer** (below).
- **src/menu.cpp is now a thin caller.** The page definition
  stays (page 29, family 0, last in the cycle, tab `Megaphone`,
  title `LSPDNX - MEGAPHONE`, the A-dispatch branch, the
  row-count/draw branches) and it calls the subsystem:
  `MegaphoneRowCount()` / `MegaphoneRow()` / `MegaphoneFooter()`
  to render, `MegaphonePlayOrder(row)` on A. **No speech native
  calls, no context strings, no duty logic remain in menu.cpp**
  (grep-clean: no `AMBIENT_SPEECH`, no `SPEECH_PARAMS`, no
  context literals; the old `MegaphoneMenu*` names exist nowhere
  in the tree anymore).
- **src/menu.h** — the four inline `MegaphoneMenu*` prototypes are
  replaced by a pointer note (page 29's hooks live in
  megaphone.h, like the other per-domain hooks in their domain
  headers).

### The backend seam (structure only — no second backend built)

Inside megaphone.cpp, playback routes through a small backend
layer so a future backend swaps in without touching menu code:

- `MegaphoneStopSpeech(ped)` — the stop-current-first rule,
  shared by every backend (STOP native, `nativeIsAvailable`
  gated, fail dark).
- `MegaphonePlayVoiceSpeech(ped, order)` — the **shipped**
  backend: the plain `PLAY_PED_AMBIENT_SPEECH_NATIVE` after the
  stop, the ped's OWN voice, `"SPEECH_PARAMS_FORCE_MEGAPHONE"`,
  SyncOverNetwork TRUE — byte-for-byte the `942e9a3a` call
  sequence (both gates checked, then STOP, then PLAY).
- `MegaphonePlayVoiceSpeechPinned(ped, order, voice)` — the
  voice-pinned variant of the same backend
  (`PLAY_PED_AMBIENT_SPEECH_WITH_VOICE_NATIVE`,
  `0x49c085d876a9986d`, SyncOverNetwork FALSE per dev_ng's
  declared default for that native), exposed as
  `MegaphonePlayOrderWithVoice(row, voice)`. It is compiled in
  and reachable inside the subsystem — the probe ladder's second
  rung — but **deliberately not wired into the shipped entry
  point**: `MegaphonePlayOrder` selects the own-voice backend,
  exactly as `942e9a3a` shipped.
- The Gary Connor recorded lines (bank playback as script
  sounds) become a second backend beside these, chosen per
  order, when that order comes; the planned couplings
  (clear-area ped reaction, pullover auto-line) also land in
  megaphone.cpp. Nothing of either is built here — the seam and
  the header comment recording it are all this build adds.

### Files changed in the refactor (manifest-verified vs `942e9a3a`)

- **NEW src/megaphone.h, src/megaphone.cpp** — the subsystem.
- **src/menu.cpp** — the inline Megaphone section deleted (row
  table, hash/params constants, the four hook definitions);
  `#include "megaphone.h"` added; the three call sites renamed
  to the subsystem interface.
- **src/menu.h** — the four hook prototypes replaced by the
  pointer note above.
- **src/selftest.cpp** — the only adjustment the move requires:
  `#include "megaphone.h"` (the doorlock.h direct-include
  precedent) and the existing `menuOk` term now reads
  `MegaphoneRowCount() == 8` through the subsystem interface.
  Same `Check1(menuOk)` call site, **census stays 112**
  (census.py: Check 9 + Check1 10 + Check2 93, before and after).
- **build.sh, build-inc.py** — `src/megaphone.cpp` appended to
  both unit lists.

### Placement

- **Page 29, family 0 (main menu)** — the main menu's cycle is now
  Scene (10) → Tools (13) → Dispatch (15) → **Megaphone (29)**, so
  Megaphone is the LAST page on the right, per the order.
- Why 29: page numbers 2 and 7 are retired ("never reassigned"),
  25–28 are the parked EUP locker pages, and 0–24 are all assigned.
  29 is the first unclaimed number; `kMenuPageCount` goes 25 → 30.
- Membership is by `MenuPageInMenu(29) == true` inside family 0
  (placed before the `page >= 25` retired exclusion, which still
  pins 25–28 out). The page holds whenever the main menu is open;
  its rows are duty-gated at activation (the Dispatch pattern —
  membership is not the gate). Title bar: `LSPDNX - MEGAPHONE`;
  tab: `Megaphone`.
- The standing menu input rule is untouched — the page rides the
  existing `MenuTick`/`MenuCaptureInput` machinery (bumpers +
  D-pad + A + B captured while open), no parallel input handling.

### Rows (8) and shipped contexts

| Row | Label | Context | Provenance |
|----|-------|---------|-----------|
| 0 | Stop the vehicle | `PULL_OVER` | engine hardcoded megaphone context (2699) |
| 1 | Stop the vehicle - warning | `PULL_OVER_WARNING` | engine hardcoded |
| 2 | Stop on foot | `MEGAPHONE_FOOT_PURSUIT` | engine hardcoded |
| 3 | Chase vehicle | `CHASE_VEHICLE_MEGAPHONE` | Megaphone UI context |
| 4 | Clear the area | `MEGAPHONE_PED_CLEAR_STREET` | engine hardcoded |
| 5 | Clear the area - panic | `CLEAR_AREA_PANIC_MEGAPHONE` | Megaphone UI context |
| 6 | No loitering | `NO_LOITERING_MEGAPHONE` | Megaphone UI context |
| 7 | Announce arrival | `COP_ARRIVAL_ANNOUNCE_MEGAPHONE` | Megaphone UI context |

One context per row; the alternates on record
(`STOP_VEHICLE_CAR_MEGAPHONE`, `STOP_VEHICLE_CAR_WARNING_MEGAPHONE`,
`STOP_ON_FOOT_MEGAPHONE`, `CLEAR_AREA_MEGAPHONE`) are NOT shipped —
they are the probe's follow-up ladder (below).

### Playback behaviour

On A (`MegaphonePlayOrder`, src/megaphone.cpp — menu.cpp only
forwards the row):

1. Off duty → `Notify("Megaphone: go on duty to use the megaphone")`
   (the house duty-gate line, Dispatch's "go on duty to take a call"
   register), nothing plays.
2. Player ped via `PlayerReady` (invalid ped → no-op).
3. Both speech natives gated by `nativeIsAvailable` — unavailable =
   fail dark (no-op), never a crash.
4. `AUDIO::STOP_CURRENT_PLAYING_AMBIENT_SPEECH(ped)` first, then
   `AUDIO::PLAY_PED_AMBIENT_SPEECH_NATIVE(ped, context,
   "SPEECH_PARAMS_FORCE_MEGAPHONE", true)` — the ped's OWN voice
   (plain variant; NO voice pin in this build). The params string is
   the build's own megaphone speech-param object name (dev_ng
   `commands_audio.sch`, SPEECH_PARAMS enum: FORCE_MEGAPHONE);
   SyncOverNetwork = dev_ng's default TRUE.
5. No duck code: the engine ducks the car's siren during megaphone
   speech itself (2699 source, vehicleaudioentity.cpp).

Excluded per the order (not built): clear-area ped reactions
(walk-off/panic), pullover auto-line, Gary Connor recorded voices,
voice pinning, chopper/boat rows, any drop-the-gun row (no verified
context exists).

### Native verification (standing rule — three sources agree)

| Native | Hash | SDK natives.h | Host native-index.json | dev_ng |
|---|---|---|---|---|
| PLAY_PED_AMBIENT_SPEECH_NATIVE | `0xb0c559bd7d5d270d` | `(Ped, const char* Context, const char* Params, bool SyncOverNetwork)` | registered: **true**, same signature | `commands_audio.sch:677`, `(PED_INDEX, STRING, STRING, BOOL = TRUE)`, same hash |
| STOP_CURRENT_PLAYING_AMBIENT_SPEECH | `0x642eeab0cfc6a636` | `(Ped)` | registered: **true** | `commands_audio.sch:899`, same hash |
| PLAY_PED_AMBIENT_SPEECH_WITH_VOICE_NATIVE (compiled in as the subsystem's pinned variant — NOT the shipped default path) | `0x49c085d876a9986d` | `(Ped, const char* Context, const char* VoiceName, const char* Params, bool SyncOverNetwork)` | registered: **true** | `commands_audio.sch:685`, `(PED_INDEX, STRING, STRING, STRING, BOOL = FALSE)`, same hash |

## Files changed — original page build (`942e9a3a`; the refactor's own file list is in its section above)

- **src/menu.h** — `kMenuPageCount` 25 → 30 (+ comment); `MenuUi.page`
  comment gains the page-29 note; the four `MegaphoneMenu*` hook
  declarations.
- **src/menu.cpp** — the Megaphone section (row table, RowCount / Row
  / Footer / ActivateRow, the two native-hash constants, the params
  constant) after `MenuActivateDuty`; `MenuPageName` gains
  `"Megaphone"`; `MenuPageInMenu` gains the page-29 membership term;
  `MenuCurRows` gains the page-29 branch; `MenuTick` gains the
  page-29 A-dispatch branch; `DrawMenu` gains the page-29 branch
  (title `LSPDNX - MEGAPHONE`); family-map comment updated. No new
  translation unit — build.sh / build-inc.py unit lists untouched.
- **src/selftest.cpp** — the minimal menu-check extension (below).

Rows render with value `Shout` (the Questions page's `Ask` pattern);
pure action rows, so `MenuRowIsSlider` stays false for the page
(no chevrons — Left/Right adjust nothing).

**Tab-strip fit note (disclosed):** with four tabs the strip cells
narrow to 0.05325. "Megaphone" measures 5.281 em → 0.0539 at the
audit's worst-case kMenuK (0.034), 1.2% over the cell; at the
hardware-calibrated kMenuK (0.0306–0.0326) it measures 0.0485–0.0517
and fits. Tab text is not fit-scaled anywhere in the tree, and the
title bar carries the full name regardless.

## Self-test extension (exactly what was added, and why)

The boot self-test censuses the menu shape inside the existing
`Check1(menuOk)` (src/selftest.cpp). The extension changes NO call
site — **the census stays 112** (census.py: Check 9 + Check1 10 +
Check2 93, before and after):

1. `kMenuPageCount == 25` → `== 30` — the pin must follow the
   constant it pins.
2. Two terms added to the `menuOk` conjunction:
   `MenuFamilyOf(29) == 0` and `MegaphoneMenuRowCount() == 8` —
   the new page's shape, pinned in the same style as every other
   page's family/row-count terms.
3. The comment block gains the page-29 note, including why there is
   deliberately NO `MenuPageInMenu(29)` term: that answer is
   family-gated on the open page (the duty flow, family 4, at
   boot) and is false by design in the test — the page-14
   reasoning already documented at the same check.

## Gates

Original page build (`942e9a3a`):

- Fingerprint audit **5/5**; signature audit **PASS** (both builds).
- Clean build == incremental build **BYTE-IDENTICAL** (cmp):
  `942e9a3a…`. Post-checks **PASS** on both.
- Host suite **128 passed / 0 failed** — scope honesty: the suite
  covers the pure DLS decision functions only; it does NOT cover
  the menu/speech path. The speech leg's proof is the hardware
  probe below.
- Src manifest before/after: exactly menu.cpp, menu.h,
  selftest.cpp differ.

Refactor build (`560c1005`, this candidate):

- Fingerprint audit **5/5**; signature audit **PASS** (both build
  drivers run both audits).
- Clean build == incremental build **BYTE-IDENTICAL** (cmp):
  `560c1005…`, 20 units compiled (megaphone.cpp among them).
  Post-checks **PASS** on both.
- Host suite **128 passed / 0 failed** — same DLS-only scope as
  above; the speech path's proof remains the hardware probe.
- Self-test census **112**, unchanged (census.py total call
  sites: Check 9 + Check1 10 + Check2 93).
- Src manifest vs the `942e9a3a` source zip: exactly build.sh,
  build-inc.py, src/menu.cpp, src/menu.h, src/selftest.cpp
  differ; src/megaphone.cpp + src/megaphone.h are new; the other
  67 files are byte-identical.

## HARDWARE PROBE SHEET

Playback in the duty persona's own voice is the one UNPROBED leg
(the speech natives are registered; whether the persona's voice
carries these contexts on this port is what this build exists to
learn). Identity first: the NRO on the card must hash to
`560c1005…` (size collides with `00b9b0e4` and `942e9a3a` — and
`942e9a3a` itself should not be booted; this candidate supersedes
it, same behaviour).

**Setup:** on duty, in a police car, near a target vehicle (a
traffic stop or any car ahead). Siren on for the duck check.

**Steps:**
1. Open the menu (LB + D-pad Up); RB through the pages: Scene →
   Tools → Dispatch → **Megaphone** (last page, title
   `LSPDNX - MEGAPHONE`, 8 rows, every value `Shout`).
2. Select **"Stop the vehicle"** (row 0).
   - **PASS:** an audible PA/megaphone line in the officer's voice.
     In the car with the siren sounding, the siren should duck
     while the line plays (engine behaviour).
3. Walk all 8 rows and note WHICH speak and which are silent —
   the split matters: rows 0/1/2/4 are the engine's own contexts,
   rows 3/5/6/7 are Megaphone UI contexts; a split verdict scopes
   the follow-up to the silent family only.
4. Off-duty check: go off duty, open the page (still present),
   press a row → the feed line "Megaphone: go on duty to use the
   megaphone" and NO line plays.
5. Also bring back selftest.txt + stations.txt from the boot
   (the menu census terms ride the headline: passed=8 expected).

**If silent — the follow-up ladder (later builds, in order):**
1. **Alternate contexts** for rows 1/2/3/5 (his numbering: Stop the
   vehicle / Stop the vehicle - warning / Stop on foot / Clear the
   area): `STOP_VEHICLE_CAR_MEGAPHONE`,
   `STOP_VEHICLE_CAR_WARNING_MEGAPHONE`, `STOP_ON_FOOT_MEGAPHONE`,
   `CLEAR_AREA_MEGAPHONE`.
2. **WITH_VOICE agency pin:** `PLAY_PED_AMBIENT_SPEECH_WITH_VOICE_NATIVE`
   (`0x49c085d876a9986d`, registered) pinning the duty agency's cop
   voice, if the persona's own voice carries no megaphone lines.
The probe result fixes the shipped contexts per row; no context is
changed in this build on inference.
