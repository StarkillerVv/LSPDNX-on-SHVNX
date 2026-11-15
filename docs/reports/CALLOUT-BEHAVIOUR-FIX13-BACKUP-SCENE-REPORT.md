# Behaviour Fix 13 — Backup units on scene (Batch 2: B-10, B-11, B-14, B-23)

**Candidate:** `cef0de3e`
**NRO SHA-256:** `cef0de3e010d9757215993e6ef4c0b682b1b4de30ab7843b904aae829b12e1f0`
**NRO size:** 1,212,416 B (new unique size — no collision)
**ModuleId:** `ae308c9fdef9d5f4075034d5eab19aec4671d526`
**Source ZIP SHA-256:** `d252d2acd26b1af4b3b1a9a8e3ed7fcc9b85238eb9e983a5531c650fd7f39ec6`
**Base:** BF4 candidate `105970d8` — reproduced byte-for-byte (clean build) before any edit.
**Date:** 2026-11-14/15

Batch 2's fifth build (BF5). The audit is `BATCH2-MASTER.md` §§2–4
(`~/workspace/lspdnx-parity-audit/batch2/`); this build covers the S1
system only. B-1 (megaphone) is PARKED by his order and untouched here.

## Gates

- Fingerprint audit: **5/5**; signature audit: **PASS**; post-checks: **PASS**.
- Clean build == incremental build, **byte-identical** (`cef0de3e…`).
- Self-test census: **128** (Check 9 + Check1 10 + Check2 109) — **unchanged
  from BF4**. The new pins are `if (...) ok = false;` lines inside the
  existing `BackupRegistrySelfTest`, so they add no Check sites.
- Host suite: **162 passed, 0 failed**.
- Pin arithmetic verified on the host in float32: worst pin error is
  3.5e-5 (DoorCos(0)) against the 0.01 pin tolerance — the boot
  self-test cannot trip on the new pins.

## Files changed (exactly 3)

| File | Change |
|---|---|
| `src/backup_pursuit.cpp` | B-10 guard-post selection + per-beat re-base; B-11 K9 hook (indication suffix, arrest attempt + return-leg retry, pending flag); B-14 per-beat air re-task; B-23 dismiss loop + revert deletion + tactic-restore move + stale-comment fixes; self-test pins |
| `src/custody.cpp` | New `CustodyArrestContraband` verb (B-11) |
| `src/custody.h` | Its declaration |

## B-10 — Backup units stand at a spot → they guard a person

**Before:** every ground unit posted one static guard point (the deploy-time
midpoint between its parked car and the anchor), computed once, never
recomputed. No unit guarded a suspect or covered a named officer.

**Now:** the guard post is re-based **every supervision beat** to a person,
using the partner's per-beat selection lifted into the registry
(`BackupGuardPost`, backup_pursuit.cpp). The driver guards at the post
point and the pax hold its flanks, so the whole unit re-bases together.
The fallback order, exactly as built:

0. **Nearest live custody ped within 20 m of the officer** — guard 1.2 m
   beside him (the partner's own offset), pax flanks wrapping around the
   suspect's heading. The scan mirrors the partner's (same eligible set,
   same 20 m bound, strict `<` keeps the earliest slot on an exact tie).
1. **No suspect, and the officer has moved > 25 m off the stored anchor**
   — the officer's 10 m watch position (UB's idiom): 10 m from the officer
   toward the unit's vehicle (the officer's facing when the vehicle is
   gone or on top of him), ground-snapped like the deploy point, flanks
   around the officer's heading.
2. **Otherwise — the shipped deploy-time midpoint**, flanks around the
   anchor heading. The stored midpoint (`u.guardX..Z`, `u.ah`) is never
   overwritten; it stays the level-2 source (and the service work point).

Two deliberate details. First, the shipped **8 m drag band** inside
`BackupOfficerGuard` is the re-base hysteresis: an officer already
guarding holds his post until the fresh point drags him past 8 m, then
re-walks — a fast-moving suspect is followed in 8 m steps, not glued.
Second, a **dead custody ped is never a guard target** (one-line deviation
from the partner's scan, which does not check death; the partner himself
is untouched).

Pure helpers, all pinned in `BackupRegistrySelfTest`:
`BackupGuardFallbackLevel` (level boundaries incl. exactly 25 m = midpoint,
25.5 m = watch), `BackupGuardWatchPoint` (toward-vehicle + facing
fallbacks, ±0.01 tolerance for the Taylor/Newton approximations),
`BackupGuardNearestIdx` (nearest wins, earliest on a tie, exactly at
range is out, nothing live is none).

**Not changed:** the staffing matrix, crew generation (B5), the felony
stop (its units never take this path), the partner's own behaviour, the
service branch (EMS/fire/coroner keep the work point), the assist sweep
(the two rules are untouched), K9 heel/attack radii.

**Stated gap:** callout suspects are **not** custody entries until
claimed, so a unit at a callout scene with no custody ped falls back to
the officer anchor / midpoint — it does not guard the callout suspect.
That is the partner rule lifted as-is (custody-only); widening it to
callout role peds is a separate decision. There is also **no stations
log line** for the guard post — the hardware row is visual only.

## B-11 — The K9 search can never change anything → the find arrests

**His decision: build the stop-side verb** (not the callout verb, not
label-only). The PC side is **PC-UNKNOWN** (binary) — this is his design
call implemented on LSPDNX-internal grounds, not a PC diff.

**Before:** the staged search (12 s arrival cap, 4 s sit indication, 6 s
return, same odds as the officer's own searches) posted a feed line and a
journal event and nothing else.

**Now:** a **ped-form** find files the arrest through the stop's own
custody path. The new verb `CustodyArrestContraband(subject, first)`
(custody.cpp) is called from `BackupK9Tick` at the end of the 4 s sit
(stage 1 → 2). Its funnel, in order:

1. Subject exists and alive; on duty.
2. **CustodyVerbContext** — the officer on foot within the 3.0 m verb
   range (B-3's gate, the same constant). Out of range is a *retryable*
   refusal: the find stands recorded and the beat retries each tick of
   the 6 s return leg (`k9ArrestPending`), so the officer walking up
   inside the window still lands it. The refusal line fires once:
   "K9: contraband found - walk up to arrest him".
3. The behaviour-fix-1 A2 gate (`CalloutPedArrestGated`) — an armed
   single whose engage has not resolved refuses with "Ped cannot be
   arrested yet", exactly as the menu verb refuses him.
4. Existing entry: a detained entry upgrades in place via
   `CustodyUpgradeArrest` (G-13 path); an already-arrested /
   transport / tackled / walk-back entry refuses terminally, silently
   (the find is recorded; the man is already arrested).
5. No entry: `CustodyClaim(subject, kCustArrested)` then
   `CustodyApplyArrest` — the 3 s cuffing beat, the handcuffs flag,
   `EV_ARRESTED`, the "Arrested \<name\>" feed line, the log.

**What it writes:** a custody entry with base `kCustArrested`,
`cuffed = 1`, owned by the same supervision leg as every other arrest
(cuffed package, transport, route, cells all treat him as arrested).
The search's own record stands alongside it: the indication feed line
plus the `EV_FRISK` journal event. A no-find stays informational, as
today.

**Custody full:** the claim returns −1, the tick posts "K9: custody
full - contraband noted" once and retries through the return leg; if
the window expires unlanded, the find stays recorded and the manual
Arrest verb remains the route. The pending flag clears wherever the
search ends (dog/target gone, arrival timeout, return complete,
teardown); a fresh search resets it at start.

**Vehicle-form find:** no auto-arrest — there is **no seated arrest**
anywhere in the stop system, and the officer's own vehicle search sets
the precedent (find recorded, no arrest). The indication line gains
the suffix " - order the driver out to arrest" when the car has a
driver, and the ordinary Arrest verb does it once he is out. The
callout system's variant-22 "Arrest (Contraband)" row
(callouts.cpp:4906) is untouched — it belongs to the K9 Backup Required
scene and stays there.

**Stated gap:** if the pursuit ends mid-search (B-23 dismissal), the
search just ends and a pending arrest dies with it — a rare race, the
find stays recorded.

## B-14 — The air unit orbits a fixed point → it follows the target

**Before:** CIRCLE over the dispatch anchor, re-tasked only when the
suspect had moved > 60 m off it; non-pursuit anchors never moved.

**Now:** the anchor (`u.ax..az`) is re-stored **every supervision beat**
and the identical CIRCLE mission (mission 9, 40/55, same heading and
flags) re-tasked onto it — a pursuit-flagged unit onto the seam
suspect's live vehicle position, any other air unit onto the officer's
live position. The 60 m rule is gone. Nothing else reads the air
anchor (the pursuit's visual-contact check reads the heli's live
position, not the anchor), so nothing else moves.

**Source-verified risk, stated plainly:** build 2699's
`CommandTaskHeliMission` (commands_task.cpp:3856) builds a **fresh
`CTaskControlVehicle` per issue** (`GivePedScriptedTask`), so a per-beat
re-task restarts the mission each beat. The heli is therefore likely to
**trail** the moving target rather than settle into a stable circle —
it stays over the action either way, which is the audit's E-3 point.
Whether it reads as a trail or a circle is a hardware row; a
distance-threshold re-task is the follow-up if the trail reads wrong.
No new log line was added (a per-beat line would spam the ring).

## B-23 — Pursuit end keeps units on scene → they dismiss with it

**Before:** a pursuit ending reverted seam units to normal units — fresh
anchor at the player's position, fresh park point, fresh 90 s deadline.
The units that chased with the officer stayed on scene, parked, as if
nothing happened.

**Now:** `PursuitClosePursuit` — the one close funnel (last suspect
resolves, or `PursuitFinish`) — dismisses **every registry unit with
`u.pursuit` set** through `BackupDismissUnit` before the seam clears:
boarding, 5 s warp fallback, drive-off wander at 18.0f, release at
130 m / 90 s; the pursuit-flagged air unit goes through the same
funnel's fly-out leg (GOTO 600 m up-range, release at 250 m / 90 s).
Units already leaving are untouched. **The revert branch is deleted,
not worked around** — the `u.pursuit && !g_bk.pursuitActive` block in
the enroute case is gone, with its three stale comments corrected
(transfer note, park-point claim note, arrival-ramp note).

One side effect moved with the deletion: the revert branch was the
**only caller of `BackupTacticRestore`**. Deleting it without the move
would have leaked every dismissed driver's pursuit tactic override
(aggressiveness 0.1/0.5/1.0) into ambient life on every pursuit end.
The restore now runs inside `BackupDismissUnit` — the dismiss funnel —
so any dismissed unit's driver leaves the profile behind. (It is a
no-op for units that never latched one.)

**Pre-existing residue, not folded in:** `BackupFreeUnit` / teardown
frees still never restore the tactic profile (crew-down and off-duty
paths) — one line, same class, outside this build's scope. Flagged
here so it is not silently inherited.

## What was NOT changed (programme scope)

- Backup staffing matrix, crew generation (B5), felony stop, partner
  behaviour, K9 heel (3.5 m) / attack (20 m) radii, the assist sweep,
  the service/EMS machines, the roadblock engine.
- Megaphone (B-1) — parked by his order; no file touched.
- No new native: every call used already exists in the tree's probed
  vocabulary (`TASK_HELI_MISSION` re-task is the same call the 60 m
  rule already issued; `CustodyClaim` / `CustodyUpgradeArrest` /
  `CustodyApplyArrest` are the stop's own funnel, already called from
  backup_pursuit.cpp by the pursuit claim sites).

## Hardware rows (boot `cef0de3e`, bring selftest.txt + stations.txt)

1. **B-10 guard-a-suspect:** detain or arrest a ped, then call backup to
   the scene — the ground unit's crew should post **beside the
   prisoner**, not at the halfway point between their car and the
   scene. Then walk the officer away from the scene (> 25 m) with no
   prisoner live — the unit should re-post to a point **10 m from the
   officer, toward its car**. (Judge by eye — no stations line.)
2. **B-11 K9 arrest:** K9 on scene, ordered-out driver carrying
   contraband — the dog indicates, then **"Arrested \<name\>"** posts
   and the driver is cuffed/arrested (check the Custody menu + the
   record, not just the feed). No-find: indication line only, nothing
   else. With all 4 custody slots full: "K9: custody full -
   contraband noted". Walk away from the subject during the sit: "walk
   up to arrest him", then close in during the dog's return — the
   arrest should still land.
3. **B-11 vehicle form:** K9-search the stop car with a find — the line
   should read "K9 indication: \<item\> - order the driver out to
   arrest"; order him out and arrest with the normal verb.
4. **B-14 pursuit heli:** air unit joined on a pursuit — the heli
   should stay **over the moving suspect car**. Say whether it holds a
   steady circle or trails behind it (both keep it over the suspect;
   the trail is the expected shape if the mission restarts per issue).
   Air unit on a callout: walk/drive away from the scene — the heli
   should re-base over you.
5. **B-23 pursuit end:** finish a pursuit with backup units joined
   (arrested / lost / given up) — the units should **board, drive off
   and release at range**. None should be left parked on scene at a
   fresh point after the chase.
