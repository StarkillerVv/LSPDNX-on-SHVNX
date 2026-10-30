# Pursuit — implementation prep (2026-10-19)

> AMENDED by docs/PR-OVERHAUL-PATCH.md §P1–P2 (enhanced PIT model,
> capability-flagged join pool). Read both before building.

Spec: StarkillerVv, main chat 2026-10-19 00:31 ("Prepare pursuit").
Sources: LSPDFR 0.4.9 decomp pursuit/tactics architecture,
PoliceBackup (auto-join model), the PORTING_PLAN pursuit notes, and
our own Phase 3 flee outcomes that this subsystem completes.

## 0. What starts a pursuit

1. **Traffic stop flee-car outcome** (the scenario roll's 7%) — the
   stop converts in place: same car, same driver, pursuit state on.
2. **Callout-born**: Tier 2 chases (stolen family, HitAndRun,
   HighSpeedPursuit…) and A2/A7 scenes whose suspects flee by car.
3. Nothing else. No ambient random pursuits — the player starts
   every pursuit by engaging, like LSPDFR.

## 1. Suspect AI

Engine driving task, parameters updated on timers (no per-tick
logic). Escalation profile over pursuit time:
- **Phase 1 (0–30 s)**: fast but road-legal-ish — speeds, late
  braking, no sidewalk.
- **Phase 2 (30–90 s)**: reckless — red lights, oncoming lanes,
  near-miss risks.
- **Phase 3 (90 s+)**: desperate — full risk, off-road cuts,
  collision-prone. (Desperation ALSO feeds the backup heli rule.)
Bail-out: car disabled (engine dead / undriveable / pinned >5 s) →
driver bails on foot → foot chase → the custody tackle/arrest flow
takes over seamlessly. Surrender: boxed in and stationary ~4 s with
officers on scene → hands up → custody. Passengers: stay with the
car; handled by custody at the end like stop passengers.

## 2. Player tactics (no new menu — Backup menu gains pursuit rows)

- **PIT**: authorized by dispatch once the pursuit passes Phase 1
  (feed: "PIT authorized"). Contact events tracked — a PIT that
  spins/disables the suspect is the clean end; stats count it.
- **Spike strip**: Backup menu row while a pursuit is active —
  a unit ahead on the suspect's route deploys (the TM spike prop
  p_stinger_03 is the same object family). Success = tires →
  Phase-3 handling degrades → bail-out soon after.
- **Roadblock**: Backup menu row — two units position ahead across
  the road; suspect AI reacts (brake/swerve/ram at desperation).
- **Air support**: automatic via the Backup desperation rule —
  spotlight tracks the suspect, loss-of-visual timer pauses while
  the heli has eyes.

## 2b. Automatic roadblocks (added 2026-10-19 — Automatic Roadblocks 0.8.1)

The roadblock is ONE deployment engine with two triggers: the
player's Backup-menu row (manual) and this automatic system.
- **Timing model** (AR's own values): first deployment allowed
  **90 s** into the pursuit, then at most one per **60 s**.
- **Pursuit levels 1–5** refine our 3 phases: level rises on the
  90 s clock AND immediately on events (officer down, shots fired,
  a block bypassed). Level drives block strength — L1: one car +
  cones · L2: two cars · L3: + spike strip at AR's 0.4 chance ·
  L4: + intersection blocks that funnel the suspect toward the
  main block · L5: full closure, heaviest composition.
- **Placement**: a vehicle node ahead on the suspect's route (not
  the player's); intersection blocks on the side roads at L4+.
  Traffic slows at the block (TM speed-zone tech); night blocks
  get light props from the TM catalog; composition props come
  from the TM/barrier catalog (police-do-not-cross class).
- **Outcomes are events**, reported as feed lines (AR's wav names
  are the event list): deployed · bypassed · hit · spike deployed
  (left/middle/right) · spike hit · officer down at the block.
  A bypassed block despawns as the pursuit leaves it; everything
  is pursuit-registry property and dies with the pursuit.
- The deploying unit is a Backup-pipeline unit (capability flag:
  roadblock) that drives to the spot and sets up — no teleporting
  scenery; if no unit can make it in time, dispatch denies the
  deployment (feed line), like AR's request-denied path.
- **Close Road** (AR's quick action) ports to the TM/Scene side,
  not pursuit: one tap closes the player's current road at the
  nearest intersection (barrier line + slow zone, ≤60 m) — a
  small addition row in the Scene family when TM is next revised.

## 3. AI officers (the Backup seam)

Auto-join per Backup §4 (interval joins toward the pursuit cap,
agency = region matrix, DLS stage 3). AI tactics: containment
follow (hold distance, don't ram) until PIT is authorized, then
PIT attempts join the player's; roadblock/spike requests task the
nearest AHEAD unit, not the followers. AI never initiates contact
in Phase 1.

## 4. Endings (every one writes stats + records)

- **Arrested**: bail/surrender → custody pipeline; evading + the
  stop's original offences file from the computer (charges exist in
  the Lucianboi penal pack).
- **Lost**: distance + no-visual timer (30 s without eyes — player,
  AI, or heli) → "Suspect lost" feed, pursuit closes Code 4-lost,
  the vehicle/person records keep their wanted flags (ALPR will
  find them again).
- **Given up**: End via Dispatch page / backup dismiss — same lost
  bookkeeping minus the timer.
- **Wrecked**: suspect crashes out → scene becomes A3/A4 work
  (secure + custody/EMS as apt).
All endings unwind via the registry: AI units dismiss themselves,
panels clear, availability restores.

## 5. HUD

One persistent panel (the radar panel family): suspect vehicle +
plate, pursuit time, phase, units on scene, PIT status. Nothing
else drawn per frame.

## 6. Stats

Persona stats gain: pursuits, pursuits won/lost, PITs, tackles
(shared with custody). The pursuit incident logs to the journal
like EV_ARRESTED does, so court/records see the full story.

## 7. Optimization (heaviest state in the mod — contract applies)

Suspect logic on 500 ms timers · AI governed by the Backup caps ·
join spawns staged · the panel is the only per-frame work ·
pursuit state lives in ONE struct (like the scene registry) —
cleanup walks it on every ending, no orphaned AI drivers.

## 8. Build order + self-test

Roadmap slot: after Backup (Custody ✓ → Callouts → Backup →
Pursuit). Build: suspect core + endings → PIT/spike/roadblock
tactics → AI tactics → T2 callouts unlock. Self-test: state-machine
dry-run (start/phase/endings), stat counters, registry invariant —
no world spawn, same pattern as PHASE8/PHASE9.
