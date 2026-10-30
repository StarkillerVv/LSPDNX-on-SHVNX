# Scope 3 — G-02 booking/headlight input-conflict fix

**Authorization:** StarkillerVv, 2026-10-30 (combined-audit dispositions,
Item 4 §G-02): "APPROVE FIX — suppress headlight tap during live booking
confirmation using a read-only custody predicate." Scope limited to the
booking/headlight conflict; the DLS lighting sequencer, patterns,
configuration and brightness are expressly outside scope.

**Stacked on:** candidate `5cff0126` (post-Scope-2 tree; census 181).
**Candidate:** `70701284e465fd9f2cc86b12e8c4b9c8e3b7ac0ea29be282d78c34d9e89b0595`
**Size:** 987,136 B (same size as baseline — SHA-256 is the distinguisher)
**ModuleId:** `8fc97b770c625081d9646d0bd9cbe61c359636cd`

## The defect

The seated booking-confirm press (D-pad Right, read by CustodyTick as the
dropoff hand-over confirm) also fired the headlight tap, because
`HeadlightTick` (src/dls_mem.cpp) runs earlier in the frame
(core.cpp:2003, CustodyTick at :2009) and its gate carried no
custody/booking term — one headlight flip per booking, live and cosmetic,
open since 2026-10-20 as his reserved Phase 4 call (combined audit,
IDCARD-AUDIT.md Item 4 §G-02; register AUDIT-CONSOLIDATED I-F1/G-02).

## The fix (exactly the authorized shape)

1. **Custody exposes a read-only predicate** — `CustodyBookingConfirmLive`
   (src/custody.cpp, declared in src/custody.h). It is true exactly on the
   frames CustodyTick's press block will read a D-pad Right press as the
   dropoff hand-over confirm: on duty, the book machine idle
   (`g_book.stage == kBookIdle`), the menu closed, and the dropoff context
   live. Definition, verbatim:

```cpp
bool CustodyBookingConfirmLive(Ped officer) {
    if (!g_core.onDuty) return false;
    if (g_book.stage != kBookIdle) return false;
    if (g_menu.open) return false;
    int32_t idx = -1;
    return CustodyDropoffContext(officer, idx) >= 0;
}
```

   Read-only proof: the body contains no assignment, no latch and no
   consume of any booking or custody state — three early-out reads and
   one call to the shipped `CustodyDropoffContext`, which is itself a
   pure geometric evaluation (vehicle, speed, distance, entry scan) that
   writes only its out-parameter (a local here). That function's one
   side channel is `ProbePhase2Natives`, the tree's run-once native
   probe, which has always already latched before any caller runs
   (HeadlightTick itself calls it first). The cells walk-in confirm is
   deliberately excluded: that press lands on foot, where the headlight
   classifier cannot run, so including it would widen the suppression
   beyond the conflict.

2. **HeadlightTick's gate gains that one term** (src/dls_mem.cpp):
   `bookLive` joins the gate condition and the drop branch's classify
   guard — the placement terms' silent-class idiom ("in the gate and in
   the guard below"), so a headlight press already in flight when the
   confirm arms dies silently instead of classifying at the drop.
   dls_mem.cpp also gains `#include "custody.h"` (the tree's convention:
   the consuming TU includes the domain header; no core.h move was
   needed) and a hoist of the existing `PlayerReady(ped)` call into a
   `ready` local so the predicate is only evaluated with a valid
   officer. No other gate term changed; the booking flow itself is
   untouched — the confirm press still confirms.

3. **The game-facing half (necessary, and inside the gate term's own
   mechanics):** with the classifier stood down, its every-frame
   `DISABLE_CONTROL_ACTION` of id 74 lapses. The tree's own placement
   captures document what happens then: "the vanilla headlight cycle
   behind it" fires on the press. No capture owns the booking context
   (the placement editors have their own), so while `bookLive` holds,
   the drop branch issues the same two disables itself — the vanilla
   cycle never sees the confirm press either. The booking read is
   frontend id 190, a different control from vehicle id 74, so the
   disable cannot starve the booking press. During the confirm window
   the game-facing control state is therefore identical to shipped
   (74 disabled every frame while driving); the only behavioural delta
   is that the handler's own tap/hold classification does not run.

**Fencing:** nothing else in dls_mem.cpp changed — the diff's dls_mem
hunks are the include line and HeadlightTick only. No sequence, BPM,
config, brightness, stage, or siren code was touched anywhere.

## Suppression-window trace

The confirm state is a standing geometric context (officer driving,
stopped < 0.25 m/s, within 4 m of a dropoff point, an arrested prisoner
seated in his vehicle), re-evaluated every frame by CustodyTick's press
block. It is armed by that context — in prior frames, while the prompt
"~INPUT_FRONTEND_RIGHT~ Hand prisoner to the guard" is standing — never
by the press. Frame order inside Run(): HeadlightTick (core.cpp:2003)
runs before CustodyTick (core.cpp:2009).

| Booking-confirm lifecycle | Predicate at HeadlightTick | Headlight behaviour |
|---|---|---|
| Context not live (any other driving) | false (context read < 0) | Byte-identical to shipped: gate live, classifier samples, tap/hold as before |
| Armed / live (officer stopped at dropoff, prompt standing, no press) | **true** | Classifier stood down; id 74 stays disabled; no tap, no hold, no vanilla cycle. A press begun in this window is never sampled |
| **Confirm press frame** | **true** — stage is still `kBookIdle` and the context still live when HeadlightTick runs; `CustodyBookGuardStart` runs later this same frame, in CustodyTick | **The press is suppressed on its own frame**: no handler tap, no vanilla flip. CustodyTick then reads frontend 190 and the booking starts exactly as shipped |
| Press in flight when the context arms (headlight press sampled in an earlier frame, context arms mid-press) | true at the drop frame | Dies silently at the drop (guard term), the placement idiom — it does not classify |
| Completed (press read; stage = kBookFadeOut → kBookHold → idle) | false from the next frame (stage != idle) | Ordinary headlight input unchanged during and after the booking sequence |
| Refused start (E-02 live-pair refusal: stage stays idle, prompt still standing) | true while the prompt stands | Presses still route to the booking start attempt, so they remain suppressed — the confirm is still live |
| Cancelled / context lost (officer drives off, speed ≥ 0.25 m/s, prisoner state changes, menu opens, off duty) | false the same frame the term breaks | Gate resumes normal sampling that frame; behaviour byte-identical to shipped for every non-confirm frame |

Coextensiveness: the predicate's four terms are exactly CustodyTick's
press-block conditions (`g_core.onDuty` reachability, stage idle, menu
closed, dropoff context) minus the press itself. Wherever the predicate
is false, the gate condition, the guard, and the disable block evaluate
exactly as the shipped code — the fix's footprint is the live-confirm
window and nothing wider.

## Build evidence

- Incremental `./build-inc.sh`: fingerprint audit 5/5, signature audit
  PASS, post-checks PASS. Recompiled 11 units (the custody.h fan-out +
  the new includer): core.cpp, selftest.cpp, doorlock.cpp,
  traffic_manager.cpp, custody.cpp, callouts.cpp, backup_pursuit.cpp,
  dls_mem.cpp, pullover.cpp, ped_menus.cpp, menu.cpp; relink yes.
- Clean `./build.sh`: fingerprint 5/5, signature PASS, post-checks PASS.
- **Clean == incremental: `cmp` byte-identical.** Both runs produced
  SHA-256 `70701284e465fd9f2cc86b12e8c4b9c8e3b7ac0ea29be282d78c34d9e89b0595`,
  987,136 B, ModuleId `8fc97b770c625081d9646d0bd9cbe61c359636cd`.
- 48-file src/ manifest vs the `5cff0126` snapshot: exactly 3 files
  changed (src/custody.cpp, src/custody.h, src/dls_mem.cpp); the other
  45 byte-identical.
- Census (`.campaign/split/census.py`): Check 9 / Check1 10 /
  Check2 162 = **181, unchanged** — no self-test was added, per scope.
- Tests NRO preserved at its existing path:
  `.campaign/lspdnx-drawsoff-cr03.nro` = `82d2bda5…` after the clean
  build.
- Baseline `5cff0126` NRO and snapshots untouched.

## Proposal only (not implemented)

If a future scope wants a counted check for this gate, the natural pure
seam is the predicate's boolean combination factored as
`CustodyConfirmGate(onDuty, stage, menuOpen, dropoffLive)` with a
Check2 over its truth table (only (true, kBookIdle, false, true) is
live). Not built here: no new check was authorized for this scope.

## Hardware row (simple words)

Book a prisoner the seated way: drive a seated, arrested prisoner to a
station dropoff, stop, and press D-pad Right on the "Hand prisoner to
the guard" prompt — the booking starts and **the headlights no longer
flip**. At every other time — driving, stopped anywhere else, during
the booking fade itself — the headlight tap and beam hold work exactly
as before. Not tested on hardware; this is a source-review candidate.

## Complete source diff

```diff
diff -ru baseline/src/custody.cpp src/custody.cpp
--- baseline/src/custody.cpp
+++ src/custody.cpp
@@ -1607,6 +1607,29 @@
 };
 CustodyBooking g_book;
 
+// G-02 (2026-10-30, his Phase 4 call): the seated booking
+// confirm's liveness, exposed read-only for HeadlightTick's
+// gate. True exactly on the frames CustodyTick's press block
+// will read a D-pad Right press as the dropoff hand-over
+// confirm: on duty, the book machine idle, the menu closed,
+// and the dropoff context live. A pure query over that state
+// — it writes no booking or custody state and consumes
+// nothing; the context evaluation it runs is the same
+// per-frame geometric read CustodyTick itself performs (its
+// only side channel is the tree's run-once native probe,
+// long since latched by the time any caller runs). The
+// confirm state it reports is armed by the context (the
+// officer stopped at a dropoff, prisoner seated), never by
+// the press it gates. The cells walk-in confirm is
+// deliberately not part of it: that press lands on foot,
+// where the headlight classifier cannot run.
+bool CustodyBookingConfirmLive(Ped officer) {
+    if (!g_core.onDuty) return false;
+    if (g_book.stage != kBookIdle) return false;
+    if (g_menu.open) return false;
+    int32_t idx = -1;
+    return CustodyDropoffContext(officer, idx) >= 0;
+}
 void CustodyBookGuardStart(int32_t idx, int32_t drop) {
     if (g_book.stage != kBookIdle) return;
     // A previous booked pair still live in its keeper window
diff -ru baseline/src/custody.h src/custody.h
--- baseline/src/custody.h
+++ src/custody.h
@@ -188,6 +188,12 @@
 extern Blip g_custodyRouteBlip;
 
 int32_t CustodyCellsContext(Ped officer);
+// G-02: read-only exposure of the seated booking confirm's
+// liveness for HeadlightTick's gate — true exactly on the
+// frames CustodyTick will read a D-pad Right press as the
+// dropoff hand-over confirm. A pure query over custody
+// state: writes and consumes nothing.
+bool CustodyBookingConfirmLive(Ped officer);
 Ped CustodyHeldPed();
 bool CustodyPedBusy(Ped ped);
 Ped CustodySubjectPed(float range);
diff -ru baseline/src/dls_mem.cpp src/dls_mem.cpp
--- baseline/src/dls_mem.cpp
+++ src/dls_mem.cpp
@@ -3,6 +3,7 @@
 // Split unit (docs/MAIN-CPP-SPLIT-PLAN.md): code moved by pure
 // code motion from main.cpp (DLS memory sections).
 #include "core.h"
+#include "custody.h"
 #include "dls.h"
 #include "menu.h"
 #include "duty.h"
@@ -2979,7 +2980,8 @@
     Ped ped = 0;
     Vehicle cur = 0;
     bool driving = false;
-    if (PlayerReady(ped) && g_p2n.vehIn) {
+    const bool ready = PlayerReady(ped);
+    if (ready && g_p2n.vehIn) {
         cur = PED::GET_VEHICLE_PED_IS_IN(ped, false);
         if (cur) {
             driving = g_p2n.seatPed &&
@@ -2987,8 +2989,19 @@
         }
     }
     const int32_t now = MISC::GET_GAME_TIMER();
+    // G-02 (2026-10-30, his Phase 4 call): while the seated
+    // booking confirm is live, D-pad Right is custody's press,
+    // not a headlight press. The predicate is custody's
+    // read-only exposure of exactly the state its own tick
+    // reads the press under; this tick runs earlier in the
+    // frame than CustodyTick, and the state it reads was armed
+    // by the dropoff context in prior frames, not by the press
+    // itself — so the term is already true on the confirm
+    // press's own frame. The term joins placement's silent
+    // class: in the gate here and in the guard below.
+    const bool bookLive = ready && CustodyBookingConfirmLive(ped);
     if (!driving || g_menu.open || CompShellOpen() ||
-        g_welcomeGate || PlacementActive()) {
+        g_welcomeGate || PlacementActive() || bookLive) {
         // Context drop. A pending press classifies at the drop and
         // fires its one action when its target is still his — the
         // menu opened over the car he is still seated in (driving
@@ -3008,9 +3021,23 @@
         // the placement captures suppress 74 too, which also
         // keeps the vanilla cycle from seeing the press once
         // this handler's own every-frame disable stands down).
-        // No custody/booking term is added here (G-02 stays as
-        // it stands, unapproved).
-        if (!g_welcomeGate && !PlacementActive() &&
+        // The booking term is the same silent class again: a
+        // headlight press in flight when the confirm arms dies
+        // with the context, never classifies.
+        if (bookLive) {
+            // The game-facing half of the G-02 term: with the
+            // classifier stood down, its every-frame disable
+            // of 74 lapses, and no capture owns the booking
+            // context (the placement editors have their own) —
+            // so the handler keeps the control disabled itself
+            // while the confirm is live, and the vanilla
+            // headlight cycle never sees the confirm press
+            // either. The booking read is frontend 190, a
+            // different id: this disable cannot starve it.
+            PAD::DISABLE_CONTROL_ACTION(0, kCtrlVehHeadlight, true);
+            PAD::DISABLE_CONTROL_ACTION(2, kCtrlVehHeadlight, true);
+        }
+        if (!g_welcomeGate && !PlacementActive() && !bookLive &&
             g_hl.down && !g_hl.consumed && g_hl.veh &&
             cur == g_hl.veh && driving &&
             ENTITY::DOES_ENTITY_EXIST(g_hl.veh)) {
```
