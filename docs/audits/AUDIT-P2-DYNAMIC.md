# AUDIT — Phase 2: Dynamic (2026-10-19)

Read-only logic audit of the Pursuit build (675,840 B,
SHA256 `2aecb13a…`). Method: the tick order and state
structures were read in source; every machine's exits were
traced to its cleanup; the interaction cells below are each
answered **handled-by-design** (mechanism named),
**safe-by-accident** (works, but nothing guarantees it), or
**flaw** (register id). The scheduler is cooperative and
single-threaded — there are no thread races; "races" here
are same-tick ordering questions, and the fixed tick order
in `Run()` (main.cpp:27606) answers most of them:
Menu → stations/IPL/blips → DutyPhone → CompuLite →
Tools → DoorLock → DlsMem → Dls → Headlight → FleetTest →
Pullover → Custody → Callouts → Pursuit → Backup → Garage.

## 1. State machines — every state exitable, every exit cleans

| Machine | States | Exits traced | Verdict |
|---|---|---|---|
| Duty | off / on (+ boot recovery) | locker-point toggle only; boot with persisted ON forces OFF + restore; off-duty legs in Custody/Callouts/Stop unwind their systems | ✓ |
| Pullover | 0 idle / 1 pulling-over / 2 stopped (+ CP modes, placement mode, §20 combo arm, service sub-machine) | **single funnel**: `StopEnd(why)` (main.cpp:11450), one `s.phase = 0` site (11552); 8 end reasons; StopServiceTeardown + combo-arm clear inside the funnel; blip removal with the 8-slot graveyard + 500 ms janitor behind it | ✓ |
| Custody entries | free / detained / arrested / escorted / following / seated / booked-out | CustodyClearEntry via Release, booking, transport commit, off-duty unwind (CustodyTick's off-duty leg clears entries + transport + booking + route blip) | ✓ |
| Booking | Idle / FadeOut / Hold (enum main.cpp:18966) | record check BEFORE the fade (never hands into a void); teardown on off-duty; pairs age out at 120 m / 60 s; cells prisoner thaws on area exit | ✓ |
| Prisoner transport | idle → enroute → walkup → loading → deliver → depart | timeouts at every leg (45 s enroute + one relocate retry, 90 s delivery + one retry → deliver-in-place, 60 s depart release); StopEnd does not own it (independent machine — correct, B1's registry separation) | ✓ |
| Services (tow/insurance) | staged load → drive-in → pause → handover → depart | 45 s stuck timeout completes in place; StopEnd tears an in-flight call down; a departing responder survives the stop's end by design and finishes its despawn | ✓ |
| TM placement | closed / placing (preview) | A confirm / B to menu / silent aborts (menu opens, player gone, load fail); placed props persist by design with Delete Last / Clear Scene as their exits | ✓ |
| Garage scene | closed / open (preview staged) | Confirm claims in place; Cancel deletes the preview; context lapse closes it; the preview's own natives probed | ✓ |
| CompuLite shell | closed / computer / tablet × pages | B unwinds page stack → close; subject death/despawn releases the headshot registration (lifecycle probed at build) | ✓ |
| Callouts | Idle / Offer / Active (+ scene stages per archetype; chase scenes 20/21/22) | **scene registry walked by `CalloutEndScene` on every exit**: Code 4, decline (expiry), Dispatch-page End, off-duty (leg in CalloutsTick), officer/driver death terms in supervision, pursuit give-up hook (stage ≥ 20 → PursuitEndFromCallout) | ✓ |
| Backup units | registry slots: spawning → enroute → arrived/positioned → dismissed | per-unit dismiss + Dismiss all sweep **this registry only** (main.cpp:24020, 26295, 26332 — tow/transport excluded by construction, B1); caps 4 ground + 1 air enforced at request | ✓ |
| Felony stop | idle / active (units box, occupants out one at a time) | occupants claimed via Ped → Custody; dismiss of a felony unit mid-procedure: the 250 ms supervisor re-reads slots each beat (BACKUP.md) — handled-by-design, soak-verified (stress corner) | ✓ (watch) |
| Pursuit | inactive / P1 / P2 / P3 (+ foot mode) | endings: arrested (charge filed by name), lost (30 s no-visual), given-up (external end), wrecked (stats); strip deleted at ending; **roadblock cruisers are pursuit-crewed outside any registry — their ending cleanup could not be verified in source (register L-01)** | ⚠ one unverified exit |
| DLS instance | detached / attached per stage 0–3 (+ scan states) | reconciler restores the id block on stage→0, detach, vehicle-gone, id/config change, default-stage takeover; snapshot-before-first-write + readback compare; failures latch dark | ✓ |
| Fleet test | idle / walking 16 models / done | B / menu-close / 10 s out-of-car aborts; end state = fresh police Stanier | ✓ |

No state was found with no exit. One exit (pursuit
roadblock) could not be verified to clean its entities —
the only ⚠ in the table.

## 2. Interaction matrix

| Crossing | Verdict | Mechanism / evidence |
|---|---|---|
| Off duty during prisoner transport | handled | CustodyTick off-duty leg: CustodyTransportFail + entries cleared + booking teardown + route blip removed (main.cpp:20054ff) |
| Off duty during a callout | handled | CalloutsTick off-duty leg: offer withdrawn, active scene → CalloutEndScene(8), availability cleared |
| Death during booking | handled | `CustodyBookTick` runs when PlayerReady (exists + not dead, main.cpp:803); while dead the sequence pauses, pairs age out on the first ready tick; the record write precedes the fade, so no outcome depends on the fade completing |
| Death during a callout / stop / pursuit | handled | every machine's supervision carries officer-dead terms (e.g. callout scene main.cpp:23597; Backup 24875/24921); contexts collapse via PlayerReady and the registry funnels run |
| Pursuit starts during a callout scene | handled | ONE PursuitState; a busy pursuit refuses the callout latch and the driver flees unlatched (PURSUIT.md); a chase-linked scene ending externally ends the pursuit as given-up (CalloutEndScene hook) |
| Backup dismiss during felony stop | handled (watch) | per-unit dismiss walks the unit's own release; the felony supervisor re-reads slots at 250 ms; prep lists this as a soak stress corner — Phase 3 item |
| Menu opens mid-anything | handled | MenuCaptureInput (49 ids, groups 0+2, main.cpp:1585) every open frame; context menus lapse closed when their context dies (family/page gates in MenuPageInMenu); placement/scene/shell each own their input or yield |
| CompuLite shell vs menus/stop/DLS | handled | `CompShellOpen()` terms added to the DLS pad read, headlight, walk-up ×2, vehicle combo and duty-flow gates at build; shell opens only when no menu/placement/scene/fleet-test owns the screen |
| Stop ends under a prisoner transport | handled | separate machines; StopEnd skips custody-held drivers (Custody build); the transport's prisoner is a custody entry, not stop state |
| Callout offer expires during a booking fade | handled | independent states (g_co offer vs g_book); the fade is camera state, the offer is feed state; expiry declines on its own tick |
| Offer accept vs expiry on the same tick | handled | CalloutsTick checks expiry **before** the accept read: at the boundary frame the offer declines. Deterministic, documented here; a player mashing Y on the last frame loses — acceptable, and now explicit |
| DLS vehicle switch mid-pursuit | handled | DLS binds the officer's car; detach/restore on binding change is the reconciler's job; the suspect car is never the bound instance (shared-id pattern visibility is register G-07, not a state bug) |
| Tow attach during a felony stop | handled | services and Backup are separate registries (B1); the attach targets the stop car, the felony box targets its own subject car; both read live entity state per beat |
| ALPR hit on the pursuit suspect | handled | `ToolsSuspended()` (main.cpp:20631) includes PursuitActive() + StopActive() + CalloutBusy() — radar/ALPR go quiet during all three, so no double-flagging and no ticker spam mid-chase |
| Radar-flagged car, then a manual stop of another car | handled | the flag lives 60 s in the tools state; the acquisition sweep prefers the flagged car only while it passes the ordinary candidate test; a stop on any car retires it |
| Locker duty toggle while a prisoner rides | handled | duty changes require on foot at the point; going off duty unwinds custody completely (the prisoner is released by the unwind, never stranded in a restored civilian's car) |
| D-pad Up: phone vs CompuLite vs menu | handled | LB held → menu combo (phone controls suppressed while LB held); on duty, DutyPhoneTick disables the phone block every frame, freeing plain Up for the shell; off duty, plain Up is the phone — the shell is duty-gated |
| Spike strip (TM) vs pursuit | handled | strips are TM props with TM behaviour (burst friend and foe, documented); the pursuit's own strip is pursuit-owned and deleted at the ending |
| Scene props inside a pursuit route | safe-by-accident | props are frozen obstacles; TM's braking layer tasks ambient drivers around them; the pursuit suspect's drive task treats them as world geometry. Nothing special-cases it, nothing needs to |
| Save failure at duty start | handled | civilian snapshot saves BEFORE the loadout applies; a failed save means duty doesn't start (Phase 1 rule, preserved through every later build) |
| Store corruption mid-session | handled | journal layer (P1 §4): bad CRC/length/tag/schema → that store's defaults; no machine reads a store after boot except through its own validated load |

## 3. Timers and races

Cadence inventory (constants read in source): TM obstacle
scan **175 ms**; stop acquisition **250 ms**; Backup
supervision **250 ms**; stop supervision, custody scan,
pursuit beats, scenario/service supervision **500 ms**;
station blip keeper **2 s**; MRPD zone re-assert 500 ms;
ALPR cycle ~2 s. Per-frame work is limited to: panel/menu
drawing, marker drawing, the DLS step clock (30 ms steps),
input reads, and prompt posting — matching the callouts/TM
optimization contracts (timer polls, zero idle scanning).

Single-writer discipline: the stop struct has one writer
per phase transition (StopBegin / supervision / StopEnd
funnel); the custody list is written by Custody verbs +
its 500 ms supervision; stores are written only by their
own Save() callers at event points (filings, bookings,
settings changes) — no per-frame save exists anywhere
(grep-verified pattern: Save calls sit in event handlers,
and SavedSettings::Save itself read-back-verifies).
Cooldown/expiry pairs (offer 30 s vs accept, join intervals
vs caps, despawn ranges vs re-requests) are all
compare-against-GET_GAME_TIMER deadlines evaluated in one
tick function each — no cross-tick shared mutable timers
were found outside the owning struct.

## 4. FULL input census

55 named control constants (main.cpp:27–120) + the capture
sets. Every read goes through a small set of helpers:
`CtrlJust/CtrlDown` (**group 2 only**, main.cpp:1504–1511 —
menu navigation), `StopPadJust` (groups 0+2 — stop/custody/
duty contexts, the §21.8 fix), direct PAD reads for the
vehicle contexts, and per-context DISABLE sets.

| Control | Contexts that read it | Disambiguation |
|---|---|---|
| **D-pad Right (190 frontend / 74 vehicle / 46 talk alias in capture)** | DoorLock toggle (on foot, 1.5 m of a door); walk-up Traffic Stop menu; ped menu; §20 vehicle combo (Right+A); duty point prompt; garage scene prompt; custody booking prompts (guard/cells); tackle press; TM — none; headlight tap/hold (id 74, seated) | Context lattice: menu open > shell open > placement > stop contexts (walkup/ped/combo holds) > custody prompts (menu-closed, dropoff/cells geometry) > DoorLock (yields to ALL of: duty points, garage, stop holds, custody holds, right-arm) > headlight (seated + menu closed). **Two pairs are separated by geometry/timing alone and are register items: DoorLock's group-2-only read (G-01) and the booking-confirm press also classifying as a headlight tap (G-02)** |
| D-pad Left (189 / 74-family aliases) | DLS stage cycle (tap) + mute (hold ≥600 ms); TM placement rotate is LB/RB, not Left | in-vehicle only, stage machinery; tap/hold classified by measured duration, exactly one action per press (802425d1 contract) |
| D-pad Up (188 / 27 / 172) | main menu (with LB); CompuLite (plain, on duty); phone (suppressed on duty + while LB held) | LB term separates menu from shell; DutyPhoneTick separates shell from phone |
| D-pad Down (187) | menu nav; character wheel alias captured | menu capture |
| LB (205) | menu combo modifier; Backup menu modifier (LB+Right); phone suppression while held; TM placement rotate (LB/RB) | LB+Up = main menu; **LB+Right = Backup menu (independent family)**; LB alone in placement = rotate — placement owns its capture, menus closed |
| RB (206) | menu page cycle; TM placement rotate | context: menu open vs placing |
| A (201) | menu confirm; §20 combo second key (250 ms arm); placement confirm; scene confirm | arm-window + context gates; the §20 punch is suppressed during the arm (melee set disabled) |
| B (202) | menu back/close; placement → back to Scene page; scene cancel | per-context handlers, one owner at a time |
| Y (204) | callout offer accept; tackle is Right, not Y | offer state only; Y has no other live reader |
| X (203) | menu adjust family | menu only |
| L3 (stick click) | siren toggle — **the game's own control; LSPDNX never reads it** | the stop cancel samples siren STATE, never the press (§14 doctrine) |
| Horn (86) | stop initiation (tap, via window); hold-horn reposition (800 ms, Stopped) | phase-gated: initiation contexts vs Stopped-only reposition; a tap during a stop does nothing by design |
| Melee (140/141/142 + legacy 263/264) | never read; **disabled** in: menu capture (140–142), §20 combo arm, TM placement capture (all five) | suppression-only ids |
| Stick axes (30/31 on foot, 59/60 in vehicle) | Mark Position slide; TM placement slide | owning mode's capture; read via the mode's axis merge |
| Right stick (1/2) | camera only — explicitly REMOVED from TM placement capture (his 23:23 model) | — |
| Phone block (27, 172–186) | disabled on duty (DutyPhoneTick) + while LB held | — |
| INPUT_VEH_EXIT (75) | **never disabled** (documented exclusion — the player can always leave a car) | — |

No control has two live meanings in the same context
except the two register pairs above (G-01/G-02), both
D-pad Right family, both consequences bounded (a door
toggle that may not fire; a headlight flip on a booking
confirm).

## 5. Failure-injection review

| Failure | Behaviour | Verdict |
|---|---|---|
| Native absent at runtime | probe structs gate arming (183 probe sites); features fail dark (DLS stays dark until located; headlight handler never arms/suppresses) | fails closed |
| DLS table not found / verify fails | reconciler latches the id failed; stage writes stop; restores attempted with readback compare | fails closed |
| Settings write/read failure | SavedSettings::Save read-back-verifies; Load falls to the other journal slot, then defaults; duty refuses to start if the civ snapshot can't save | fails closed |
| Model never loads | staged-load deadlines everywhere (fleet test 5 s, services 5 s, transport 5 s, TM 5 s + catalog drop-and-log, garage preview blocked flag, backup staged spawns) | fails closed, no wedge |
| Entity deleted by the game mid-scene | existence re-checks precede state advances in every supervision beat sampled (stop, custody, transport, services, callouts, backup, pursuit); vanished subjects end their machine through the normal funnel | fails closed |
| Scene spot invalid (callouts) | precomputed spot tables only; spawn validates via the archetype builders' own checks; the machine dry-run covers state exits | fails closed (soak-verified for spot quality) |
| Player death | §2 rows: contexts collapse via PlayerReady; registries unwind on the first ready tick; booked pairs age out | fails closed |
| Blip removal refused | graveyard: 8 slots, REMOVE_BLIP retried every 500 ms for the session (hardware-proven fix) | bounded |
| Store file from a newer/older build | schema/tag/count/CRC gate → defaults (P1 §4) | fails closed |
| Guard model not streamed at booking fade | booking degrades to prisoner-alone; the record still writes (CUSTODY.md) | degrades, documented |
| GET_ALL_VEHICLES ABI (TM + Tools vehicle buffers) | shipped-scripts size-prefix layout + defensive clamping; **the one unverified ABI shape in the tree** | FIRST-USE-WATCH (register W-01) |

## 6. Phase 3 watch list (soak checks)

For AUDIT-P3: each item names what to do and what settles
it. Entity-count checkpoints (custody list, scene
registry, backup registry, TM props) at every 10 min
checkpoint cover the leak class globally.

1. **DoorLock toggle on foot** at any door (G-01): does the
   toggle fire first try? Settles G-01 and W-09 together.
2. **On-foot menu navigation** (duty flow at the locker;
   Traffic Stop menu at a window): nav + Right prompts on
   foot (W-09).
3. **Booking confirm headlight check** (G-02): confirm a
   guard booking seated — do the headlights flip?
4. **TM dense-traffic braking** (W-01): barriers on a busy
   road — braking layer live, no crash, no hitch.
5. **K9 SIT indication** (W-02): dog search on ped + vehicle.
6. **Dispatch card render** (W-03): icon, DISPATCH title,
   agency subtitle, blue call name, yellow zone name.
7. **Y accept** (W-04): accept two offers with Y.
8. **Zone names** (C-04): three cards in three areas —
   names match the map.
9. **Roadblock cleanup** (L-01): end a pursuit that used a
   roadblock; entity counts back at baseline next checkpoint.
10. **Headlight discriminators** (W-05): Stanier/Interceptor
    — if lights still self-move: does it happen at stage 0?
    in a civilian car? Send the session's dlsmem line.
11. **PIT thresholds** (W-06): two judged contacts; feed
    verdicts sane.
12. **Driveable/engine-health probes** (W-07): a wrecked
    suspect bails instead of driving a corpse.
13. **Radar/ALPR beeps** (W-08): read blip vs hit tone
    distinguishable.
14. **Dismiss-all during a felony stop** (prep stress
    corner): procedure unwinds, no orphan box units.
15. **Max overlap**: full backup + pursuit + a TM scene
    running — counts return to baseline after.
16. **Repeated duty cycles** (≥3 in the hour): snapshot
    restore exact each time (clothes/weapons), boot rule
    untouched.
17. **AI DLS pattern** (G-07): an AI car sharing the
    officer's setting id shows the stage pattern — confirm
    and accept as documented physics, or flag for the
    per-vehicle question.
18. **Coroner autopsy report** (~40 s after clear) arrives.
