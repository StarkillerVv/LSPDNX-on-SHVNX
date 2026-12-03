# Prison Transport early code 4 — investigation

Read-only, against the frozen `lspdnx-src-3c9814eb.zip` source (the build the
2026-11-15 15:47 session ran — stations.txt stamps "live box off (bisect
probe)"). The callout code is identical in `185ce45f` except the box flag.
No build, no tree edits.

StarkillerVv's report: *"the call out I launched didn't end correctly. It
just cleared in the middle of it."*

## Verdict: CONVICTED

**The escort observe-dwell ended the callout.** Prison Transport's
resolution verb, "Escort Transport" (`kCoActObserve`), does not move
anything — it sets `s.stage = 9` (callouts.cpp:5680-5684), and from then on
the scene tick's dwell block (callouts.cpp:8540-8562) adds 500 ms to
`s.dwellMs` on every 500 ms tick while the officer is within 30 m of the
scene anchor. At `dwellMs >= s.f[3]` — the 20,000 ms "escort dwell goal"
written at build time (callouts.cpp:2573) — it calls
`CalloutEndScene(0, true)`: outcome 0, the `callout code4` line in his log.

That is the designed ending, and it is also exactly what he described: he
presses the callout's headline verb, gets a notify that doesn't even say
"escort" ("You observe the stop from a distance." — the generic observe
text), nothing in the world changes (bus parked, driver seated, prisoner
standing hands-up, guard standing), and ~20 s later, while he is still
standing at the scene, the callout silently clears. No escort ever happens;
the "escort" is a 20-second presence timer, and its completion arrives
mid-scene with no visible event.

Every other outcome-0 path is acquitted below with evidence. The one
alternative that cannot be excluded from the logs alone is the "Leave" row
(immediate `CalloutEndScene(0, true)`, callouts.cpp:5516-5526) — but a
deliberate Leave press ends the callout the same moment it is pressed, not
"in the middle of it", and it is the designed hand-back door, so it does
not fit his report. `CalloutEndScene` logs only the outcome number, never
which door fired — see the instrumentation note at the end.

## 1. The scene and its intended resolution

Descriptor (core.h:935, index 88): tier field 4 (Tier 3), archetype A1,
variant 7. As a Tier 3 skin it also dispatches a real Backup package to the
anchor on accept (`BackupTier3Dispatch`; package = LocalPatrol ×2,
backup_pursuit.cpp:4469).

Build (callouts.cpp:2554-2574), matching his `callout built` line exactly:

| Step | What | His log |
|---|---|---|
| vehicle | prison bus `pbus` (0x885F3671), parked at the anchor | vehs=1/1 at the latch |
| #1 seat step | bus driver (cop model), `kCoRoleDriver`, seated in the bus — seat steps print @0,0,0 by design | `#1=131843@0,0,0` |
| #2 ped step | guard officer (cop model), `kCoRoleSecond`, standing at offset (1.0, 3.0) | `#2=132099@34,-1042,29` |
| #3 ped step | the prisoner (civilian), `kCoRoleSubject`, at offset (0, 4.6) facing back, with `kCoFxHandsUp` — hands up under the guard's watch | `#3=132355@34,-1040,29` |

`callout arrive … alive=3/3` — the whole cast was alive at the latch; the
phase file's last stamp (arrive latch, timer=124161) reads peds=3/0/0/3,
vehs=1/1. Nothing died, fled, or vanished.

Intended play (build comment, callouts.cpp:2555-2561; action list,
callouts.cpp:4973-4981): open the Callout page on scene → **Speak With
Guard** (flavour line; moves stage 0→1, ends nothing) → **Escort
Transport** (the resolution verb) — or **Leave** to hand the scene back
(immediate outcome 0). There is no Arrest row for this scene: the prisoner
is already held, and he is not the player's to claim from the Callout page.

## 2. Every path that can produce outcome 0 for this scene

Traced through `CalloutSceneTick500` (callouts.cpp:8085+, 500 ms cadence,
callouts.cpp:8856-8863) and the Callout page's action handler:

**Tick-side**

- **Observe dwell (callouts.cpp:8554-8558) — THE mechanism.** Gate:
  `(A5 && variant <= 2 && arrived) || s.stage == 9`. For A1 v7 only the
  stage-9 term can fire, and stage 9 is set in exactly one place:
  `kCoActObserve` (grep-verified, callouts.cpp:5681 is the only
  `s.stage = 9` in the file). Then `dist < 30` (officer to anchor; he had
  arrived, latch is <25 m) accumulates `dwellMs`; `f[3] = 20000` completes
  it. The Tier 3 gate inside the block (`t3GateClosed`) applies only to
  descIdx 86 (Traffic Stop Backup Required), not to this scene.
- Threat sweep (`CalloutThreatSweep`, ends at callouts.cpp:6448) — runs
  only for A2/A7 at stage ≥ 1, A4 at stage 7, A6 v0 stage 3, A6 v6
  stage ≥ 1. Its threat predicate (callouts.cpp:6370-6386) names A2/A4/A6
  roles only. A1 is never swept. **Acquitted.**
- Tow completion close (callouts.cpp:1668-1672) — requires a tow in
  flight and is gated to A4 v5 / A6 v3 / A3 v2. This scene offers no Tow
  row. **Acquitted.**
- Assisted drive-off (callouts.cpp:8585-8597, `s.f[2] > 0`) — `f[2]` is
  set only by the Warn/Assist/WarnOff verbs; the build writes only
  `f[3]`, and none of those verbs is on this scene's page. **Acquitted.**
- A5 speed trap (callouts.cpp:8564-8577), A8 false-alarm dwell
  (8579-8585), A4 v2 assist completion (8599-8621), the Tier 4 choreo
  band (8131-8161, stage 30-39) and the chase fork (8166-8169,
  stage ≥ 20) — each gated to another archetype/stage. **Acquitted.**
- The remaining tick endings are other outcome numbers, and his log's
  `outcome 0` excludes them by value: officer dead → 6 (8110-8113),
  12-minute deadline → 5 (8179-8183), abandon → 4 (8221-8232; also
  impossible — he arrived, and the session ran only ~140 s past the
  latch per heartbeat timer=263893).

**Menu-side (Callout page rows for A1 v7: Speak With Guard / Escort
Transport / Leave — callouts.cpp:4976-4980)**

- **Escort Transport** → stage 9 → the dwell above. **The mechanism.**
- **Leave** → immediate outcome 0 (callouts.cpp:5516-5526). Designed
  hand-back; does not fit "cleared in the middle of it" (see verdict).
- Speak With Guard → flavour line + stage 1; ends nothing
  (callouts.cpp:5289-5330, generic branch).
- All other outcome-0 action handlers (Warn, Wake, Cite, LogClear,
  ReleaseSuspect, Arrest→1) belong to rows this scene never offers.
  **Acquitted.**

**Spawn-state candidates (Q3's "already satisfied at birth")**

- The dwell is *not* pre-satisfied: `f[3] = 20000` is written at build,
  but `dwellMs` starts at 0 and accumulates only inside the stage-9
  gate; the prisoner being hands-up / "already held" is presentation
  only — no code counts him as resolved or in custody (the custody
  sweep that resolves other scenes is the threat sweep, which excludes
  A1; `CustodyHasEntry` is consulted at scene *release*, not as a
  resolution check). Nothing about the spawn state can end this scene
  on its own: with no menu press, this scene has **no** tick-side path
  to outcome 0 at all before its 12-minute deadline.

## 3. Fix shape (not built)

The defect is presentational, not structural: a static presence timer is
wearing an "Escort" label. In order of increasing scope:

1. **Minimum:** make the end legible — an escort-specific notify on the
   verb press (not "You observe the stop from a distance."), and let the
   existing objective line (callouts.cpp:6304-6307 already computes the
   dwell remainder for stage 9) show the countdown as the scene's
   objective, so the completion never arrives silently.
2. **Proper:** make the escort an event — on the verb, the driver starts
   the bus and drives off (the tree's own drive-away shape,
   `TASK_VEHICLE_DRIVE_WANDER` as the A4/A5 drive-off family uses), and
   the scene resolves on the bus departing (the `f[2]` drive-off rule's
   >40 m shape, callouts.cpp:8585-8597) or on the officer following it
   for the dwell — the dwell then measures an escort that is visibly
   happening.
3. Either way, gate the dwell on Speak With Guard first (stage ≥ 1), so
   the resolution verb cannot be fired cold on arrival.

## 4. Instrumentation note

`CalloutEndScene` logs only `callout code4 '<name>' outcome 0` — no
reason. Leave vs Escort-dwell cannot be discriminated from stations.txt
after the fact (this investigation convicted by elimination + fit to his
report, not by a log line). One line at each outcome-0 call site —
`callout end '<name>' reason=dwell|leave|warn|…` written to the callout
ring at `CalloutEndScene` time (a reason parameter or a set-before-call
field) — would make the next report of this class one-line diagnosable.
