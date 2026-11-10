# MENU GATE + PROMPTS — the stacked build: prompt suppression, muted-tap unmute, and the menu/LB classifier gates

**Orders:** three follow-ups stacked on `e04b8f48`, all
StarkillerVv's, 2026-11-10: (1) kill the "Start Recording /
Turn On Action Replay" feed pair the game's own way (the
selector-global route derived in
`SELECTOR-GLOBAL-INDEX-2026-11-10.md`); (2) while the
siren is muted, tapping D-pad Down unmutes it with the
tone at Wail (his new request); (3) opening the MG menu
(LB + D-pad Down) must not cycle the tone, and while ANY
menu is open — MG's or LSPDNX's own — D-pad Left and
D-pad Down must cycle neither stages nor tones.

**Candidate:** SHA-256
`32d63cf0a48d00f708a863e7866a5dccac381550f7c5189cf0d13191c321ab9b`
· 1,089,536 B · ModuleId
`07883ad77005f74d26c32652fe3f4351318ffb78`
⚠ **Size note:** this build is NOT the 1,085,440 B size —
it lands at **1,089,536 B**, a size shared with the three
closed takeover-era builds (`114ef1bf` / `b81ca2e6` /
`c597a358`). The SHA-256 is the only identity. Verify
before copying to SD.
**Supersedes:** `e04b8f48` (Down block widening).
**Base fidelity:** the untouched tree was clean-built
first and reproduced
`e04b8f482bacff3d83004a20940ace71eafc6b665ae2dea6d49be0770ff97848`
byte-for-byte; then the changes were applied.
**Manifest vs the `e04b8f48` source ZIP:** exactly four
files changed — `src/dls_mem.cpp`, `src/dls.h`,
`tools/host-suite/extract.py`,
`tools/host-suite/batteries.cpp.inc`.

## Part 1 — Recording-prompt suppression (the game's own switch)

Mechanism, per the derivation memo: the pair is posted
by the SP selector script and gated, first of all
checks, on the script global
`g_sSelectorUI.bReplayFeedDisabledThisFrame` — the flag
the game's own PROC `DISABLE_REPLAY_RECORDING_UI_THIS_FRAME()` sets for one frame at a time. Its index
in the shipped selector bytecode is **23412** (base
23192 + field offset 220, proven at the read site in
`IS_REPLAY_RECORDING_UI_SAFE_TO_USE()`, the debug-chain
second read, the per-frame clear sequence, and the
neighbouring-field sites). No other index is used
anywhere in this build — the memo's 23011 + 134
calibration figure is a from-source `-final` layout
artefact and appears only in the memo, never in code.

What the build does: in `DlsTick`, inside the exact
context that already calls `DlsDownBlockInput()` —
driving the bound/fleet emergency vehicle, the widened
`e04b8f48` gate — the new `DlsReplayPromptSuppress()`
now also runs every frame:

```cpp
uint64_t* p = getGlobalPtr(23412);  // re-fetched per frame
if (p) *p = 1;                      // never dereferenced blind
```

Safety, as specified: the pointer is re-fetched and
null-checked **every frame** before the write; the first
call's outcome is stations-logged once per session
(`replay prompts: suppress global live, pre-write value=N`,
with N the value seen before our first write); if the
pointer ever comes back null, one line is logged
(`replay prompts: getGlobalPtr(23412) null - suppression off for the session`) and suppression retires for the
session while the input block carries on unchanged.
There is no restore write and none is needed: the
selector copies the flag to its LastFrame slot and
clears the flag itself every frame it is not set
(selector.sc:705–706), so the first frame the driving
context ends, the pair is vanilla again — zero residue,
the game's own contract, the same one its own caller
scripts live under.

Divergence: none. One expectation stated plainly for
the hardware row: intra-frame ordering between this
plugin's tick and the selector's run is the game's own
callers' contract too — a single frame's pair post
racing the very first seated frame is the known vanilla
residue class (a hold that begins on foot keeps its
already-posted pair for its own display time, as the
previous report stated); a hold that begins in the seat
is suppressed from its first frames.

## Part 2 — Muted tap: unmute at Wail

The decision is a pure function beside `DlsToneStep`
(declared in `dls.h`, host-covered):

```cpp
DlsMuteTapPlan DlsMuteTapStep(bool muted, int32_t tone)
    // muted   -> { unmute: true,  tone: Wail }
    // unmuted -> { unmute: false, tone: unchanged }
```

The shell is `DlsToneTap`'s new first branch, ahead of
its surface gates — deliberately: the unmute is a
mute-family action, not a surface action, so it owes
nothing to tone-surface validation (a car whose tone
surface went inert still unmutes on tap). On the tap,
if the manual latent `g_dlsMutedLatent` is on:

- the latent flips through the hold's own firing,
  `DlsDleftFireHold(in.veh)` — the same code path, the
  same native write, and the same feed wording the hold
  unmute posts. That feed line is the action's **one**
  line (the mute family's "Siren sound on", or its
  latent variant when the siren is not engaged — exactly
  as a hold unmute would word it);
- the selection resets to Wail, with `DlsToneRelease()`
  (the standard release: horn bit cleared once, counter
  restored to 0, re-entry wait cancelled) if a burst was
  somehow live — while muted nothing is ever asserted,
  so the release is a bookkeeping no-op in the ordinary
  case;
- the stations ring logs one line:
  `muted tap: unmute, tone reset to Wail`. The tone
  reset is never feed-posted.

While unmuted, taps are `DlsToneStep`'s cycle exactly
as before (Wail → Yelp → Priority → Wail), untouched
code path. The tap classified at a context drop (the
standing contract) routes through the same `DlsToneTap`,
so the muted rule applies there identically.

Host coverage: new battery "tone muted tap (unmute at
Wail)" — muted from each of Wail / Yelp / Priority
(unmute + Wail; from Yelp it reaches Wail directly, no
cycle step through Priority) and unmuted from each
selection (no opinion, selection handed back). Suite
total below.

Edge, stated plainly: the manual latent can only be on
if the mute native answered when it was set (the flip
is `DlsDleftFireHold`'s and it no-ops without the
native), so the branch's unmute can never be promised
against a missing native — the availability probe state
is fixed at boot, not per-press.

## Part 3 — LB gate + any-menu gate for the classifiers

The classifiers are D-pad Left (stage cycle / hold-off —
plus, in DLS-Off mode, the stock-siren-off hold) and
D-pad Down (tone step, mute toggle hold, Part 2's
unmute tap). Both live in `DlsTick`'s classifier block.

### (c) The audit first — what was already true in `e04b8f48`

Verified by reading the shipped classifier code, not
assumed:

1. **Presses that BEGIN inside LSPDNX's own menu never
   entered the classifiers — already true.** The sampling
   branch is gated on `driving && cur == in.veh &&
   !g_menu.open && !CompShellOpen() && !g_welcomeGate &&
   !PlacementActive()`; while the gate holds, no press
   state is ever started. The computer shell, the
   welcome gate and both placement sessions were covered
   by the same terms.
2. **A press IN FLIGHT when LSPDNX's own menu opened
   FIRED — not covered.** Menu-open is a gate failure,
   and the drop branch classifies any in-flight press at
   the drop (only the welcome gate and placements were
   silent classes). Opening the menu mid-press cycled
   the stage / stepped the tone / toggled the mute.
3. **A press spanning a menu's close was not void — not
   covered.** Begun during the menu it never started
   (point 1), but still physically held at the close it
   registered as a brand-new rising edge and could fire
   (hold after the threshold, tap on its later release).
4. **The MG menu had NO gate in `DlsTick` at all — not
   covered.** The only MG-open gate in the tree was the
   CompuTeLink opener's. While navigating MG's menu in
   the car, Left and Down presses ran the classifiers
   live. The opening chord itself also leaked: Down had
   **no LB mask** ("no chord owns LB + Down", in the old
   comment) — LB-then-Down started a Down press (tone
   tap on release, mute toggle at the hold threshold).
   Left **did** have an LB mask, but only for the
   LB-first order: LB arriving mid-Left-press collapsed
   the masked sample to false, which the state machine
   read as the press's release — and fired the tap. The
   mask converted a mid-press LB into a stage cycle.

### What changed

One predicate + one suspension branch + a drop carve-out
+ two swallow latches; no classifier state machine was
rewritten.

- **`DlsMenuOwnsPad()`** (new, beside `DlsTick`): true
  when `g_menu.open` or the computer shell is open
  (their real in-tree state), **or** D-pad Up (188) reads
  disabled in group 0 or group 2 — the MG menu's
  standing pad-disable side effect, the
  CompuTeLink-opener precedent (the 2026-10-19 mgprobe
  verdict: while ragemenu is open it disables 188 in
  both groups every frame). LSPDNX's own 188 disables
  come only from `MenuCaptureInput`, which runs in
  own-UI states (own menu, selector scene, placements,
  the computer shell) — each a pad-owning state where
  the classifiers should stand down anyway, so the
  union is exact for this use.
- **Suspension branch:** in the classifier block, when
  `DlsMenuOwnsPad()` or LB is held (and the outer gate
  otherwise passes), both classifiers stand down for
  that frame: an in-flight press is **cleared without
  classifying** (swallowed whole), and any direction
  still physically down sets its **swallow latch**
  (`g_dleftSwallow` / `g_ddownSwallow`).
- **Swallow latches:** in the running branch, a latched
  direction reads as up until the tick it is physically
  seen up, which clears the latch. A press that spans a
  menu's close — or LB's release — therefore never
  registers as a rising edge; the next genuine press
  (after a real release) works immediately. The old
  Left LB-mask is removed, subsumed: LB-first is the
  suspension from the first frame, and LB mid-press now
  swallows instead of firing the release.
- **Drop carve-out:** in the gate's drop branch, if the
  drop coincides with `DlsMenuOwnsPad()` or LB held,
  the press takes the silent path (state cleared,
  latches set from the physical buttons) instead of
  classifying. Every other drop — leaving the seat, the
  instance rebinding — keeps the standing
  classify-at-the-drop contract byte-for-byte, and the
  welcome-gate / placement silent classes are untouched.

Scope, exactly as ordered: the gates touch **only** the
classifiers' input. Burst timers and deadlines, the
tone surface driver, `DlsSirenTick`, the Down input
block (Part 1's context) and the prompt suppression
all keep running while menus are open. Gate precedence:
suspension wins over Part 2 — a tap inside a menu does
nothing at all, muted or not.

## Hard keeps — verified

Manifest: only `src/dls_mem.cpp` + `src/dls.h` changed
in `src/` (plus the two host-suite files). The tone
machinery (counter `veh+0x1356`, state-observed
re-entry, the `cntNow` burst-active line), the widened
Down block (byte-identical function and context), the
mute model semantics outside Part 2's tap rule,
`DlsSirenStep`, Phase 4, the megaphone and the icons
are untouched. Self-test census **112, unchanged** —
no Check sites were added or removed (`src/selftest.cpp`
is byte-identical, so the census stands by construction;
post-checks PASS).

## Gates

- Fingerprint audit **5/5** · signature audit **PASS** ·
  post-checks **PASS** (both builds).
- Clean build == incremental build **byte-identical**
  (`32d63cf0…` from both, same ModuleId).
- Host suite **160 passed / 0 failed** (154 standing +
  6 new muted-tap checks; no standing check changed).

## Hardware sheet — this candidate, one boot

Setup: Sapphire pack installed as usual; this NRO
loaded. Bring back `stations.txt` if anything misbehaves
— the ring now also carries the `replay prompts:` lines.

1. **Driver's seat, prompts + wheel:** in a police car,
   siren ON on a sounding stage (Stage 2 on the Stanier;
   Stage 1 is mute-authored): hold D-pad Down ~2 s →
   mute toggles ("Siren muted" feed line), **no
   character wheel, NO recording prompts**. Hold again →
   unmute, still clean. In an **ambulance or fire
   truck**: hold Down ~2 s → no wheel, no prompts
   (their lights/siren stay stock — input only).
2. **Tones:** on the sounding stage, step Down taps
   Yelp → Priority → Yelp **without waiting** for bursts
   to end — every step changes the sound; a burst left
   alone still reverts to Wail by itself. The stations
   ring should read `tone burst active tone=… cntNow=…`
   per entry (a consumed Yelp pick reads `cntNow=0`).
3. **Muted tap:** mute the siren (Down hold). Tap Down
   **once** → the sound comes back ("Siren sound on")
   and the tone is Wail — even if Yelp or Priority was
   selected before muting. Then, unmuted, taps cycle
   Wail → Yelp → Priority → Wail normally. A Down hold
   still toggles mute both ways.
4. **Menus:** with the siren sounding, open the **MG
   menu (LB + D-pad Down)** — the tone and stage do not
   change on the chord. Inside it, navigate with
   D-pad Left and D-pad Down — **nothing cycles**
   (no stage change, no tone step, no mute flip, and
   pressing LB mid-press changes nothing either).
   Close it and press Left / Down again — they work
   immediately. Same inside the **LSPDNX menu**: open
   it (LB + D-pad Up) while a press is mid-flight if
   you can — nothing fires on the open — navigate with
   Left / Down, close, and confirm normal behaviour
   resumes on the next fresh press.
5. **Stock contexts unchanged:** on foot and in a
   civilian car, D-pad Down behaves exactly as vanilla
   (wheel and prompts included).

## Deliverables

- `lspdnx-32d63cf0.nro` — SHA-256
  `32d63cf0a48d00f708a863e7866a5dccac381550f7c5189cf0d13191c321ab9b`,
  1,089,536 B (⚠ size shared with three closed
  takeover-era builds — verify the hash).
- `lspdnx-src-32d63cf0.zip` — SHA-256
  `f8505a39d8ee99a81ca169527c710e1bf903a6ef22641380342f1afbccf4d473`,
  862,715 B; 74 files, the `e04b8f48` ZIP's list, every
  entry verified byte-identical to the built tree.
- This report at `docs/MENU-GATE-AND-PROMPTS-REPORT.md`
  (+ root copy `MENU-GATE-AND-PROMPTS-REPORT.md`).
