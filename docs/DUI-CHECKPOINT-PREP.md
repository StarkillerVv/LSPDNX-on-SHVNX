# DUI Checkpoint — prep (2026-10-19)

His word (main chat, 11:28 EDT): "Would be great to implement
these if possible." **Verdict: yes** — the whole feature assembles
from shipped systems (Scene props + speed zones, pullover
machinery, STP tests, CompuLite, Custody, Pursuit hook). No new
subsystem.

## Sources (filed: pc-mods/DUICheckpoint/)

1. **DuiCheckpoint v1.1** (SHVDN plugin, DuiCheckpoint.dll) — the
   gameplay loop: activate with Period at a spot you choose (readme
   advises a two-lane road for traffic flow); Period again detains
   a car; breathalyzer / drug test (the author pairs it with
   Traffic Policer); **K releases** a clean driver; End closes.
2. **DUI.Project** (Menyoo Spooner scene, Gaming_With_Andy) — 78
   entities, Great Ocean Hwy area (x ≈ −1702…−1741).
3. **DUI_Checkpoint_MapEditor.xml** — 130 props, Rt 68 / Bolingbroke
   area (1224, 1754); one dominant prop ×34 (cone/barrier class).
4. **DUI_Check_Point (FiveM ymap)** — static world placement; the
   two XMLs carry the layout value in readable form.

## Design — a Scene-page operation type

- **Start**: Scene page gains a DUI Checkpoint operation (same
  family as Close Road): preset layouts converted from the two
  XML scenes (Great Ocean Hwy + Rt 68) + free placement at the
  player's spot, per the plugin's two-lane advice. Props deploy
  through the TM placed set; layouts map onto the 46-prop catalog
  where models match.
- **Traffic**: TM speed zone funnels flow through the checkpoint
  lane; obstacle braking handles the queue.
- **The loop** (the plugin's, on our machinery): detain next car →
  it pulls to the inspection point (pullover pathing) → driver
  window interaction = STP stack: ID → CompuLite, **breathalyzer +
  drug swab** (already built, PR fallibility applies) → outcomes:
  clean → release row (his K) and the car rejoins traffic ·
  DUI positive → Custody arrest (+ vehicle tow via the shipped
  tow) · refusal/flee roll → Pursuit hook (foot or car per the
  scenario rules).
- **Incidence**: per-driver intoxication roll in the
  EverydayCallouts family (their MVA model ran 50%; a checkpoint
  wants lower — build-time constant, ~15–25%), weighted by
  time of day (night heavier).
- **End**: closing the operation despawns props/zones through the
  scene registry — total cleanup, same contract as every scene.

## Menu decision (his word, 2026-10-19 11:30 EDT)

**No menu of its own.** Start/close = a Scene page row (Close
Road family). Runtime control = contextual prompts (Detain /
Release), and the driver check opens the existing STP
interaction. Stats ride the Scene row / Records.

**Binding correction (his main-chat decision, 2026-10-19
22:35 EDT, built same evening):** the Detain / Release
prompts read **D-pad Left**, not Right — scoped to the
checkpoint prompt context (on foot, operation open, at the
inspection point). The domains cannot overlap: the DLS
stage/mute classifier samples Left only while driving, and
the checkpoint contexts require the officer on foot. A
bumper-held Left stands the prompts down (StopPadJust's LB
term, mirroring Right's) so LB+Left stays the Pullover
menu's opener during the detained stop. The traffic-stop /
Stop The Ped D-pad Right interact is untouched.

## Queue note

Prepped and pushed 2026-10-19. **BUILD ORDERED (his word,
11:32 EDT: "push it and force build it")** — build now, ahead
of the queue, on the current tree.

## Status — BUILT (2026-10-19) + cone / standing-setup pass (2026-10-19)

Shipped on the Scene page (row 13, "DUI Checkpoint") in
`build/lspdnx.nro` — **729,088 B, SHA256
`40b69f75ddf01a849f04cef0d0ffb13684c261fc6ec91908a2a280a29d850921`,
ModuleId `2537bcdbc3af761f8fb8e678f7344efcd35b493b`** (the
follow-up pass below; the original checkpoint build was
720,896 B / `d0e3bc14…` / `c426c37e…`);
fingerprint 5/5, signature PASS, post-checks PASS, byte-identical
double build, TASK_ARREST_PED census 0. Design as prepped, with
three corrections the build had to make to this prep's own
claims:

1. **Source counts**: the Menyoo file holds **74 placements**
   (39 objects / 19 peds / 16 vehicles), not 78 entities; the
   Map Editor file holds **65 objects** (42 props / 16 vehicles
   / 7 peds), not 130 props. Extraction: Great Ocean Hwy keeps
   **25 cones**, drops 14 warning lights; Route 68 keeps **37
   props** (3 barricades + the 34-cone `prop_mp_cone_04` field),
   drops 5 props. (At the first build the cone model was not in
   the TM catalog and Route 68 kept only its 3 barricades,
   dropping 39; the cone joined the catalog in the follow-up
   pass — his word: the model is heist-update content and his
   install has it.)
2. **PR fallibility does not exist in the shipped test cores**
   (it is a PR-OVERHAUL-PATCH revision note). The checkpoint
   uses the cores verbatim and adds no fallibility layer — a
   reported-vs-truth split would corrupt §19's offence
   detection, which reads the same truth fields; it belongs to
   that future interaction revision.
3. **The flee → pursuit path needed no new wiring**: a detained
   car is a real stop sent by the §22 marker drive, so the §15
   roll at its arrival latches `PursuitStartFromStop` exactly
   like any stop flee. The DUI tow is likewise the checkpoint
   calling the shipped `StopServiceRequest(1)` the moment the
   Custody claim lands.

Intoxication shipped as build constants: **15% day / 25% night**
(20:00–06:00), seeded into the stop's own impairment fields at
the complying arrival (70/20/10 alcohol/drugs/both, §18's own
BAC bands) — see TRAFFICMANAGER.md "DUI Checkpoint" for the
full as-built design, the self-test lines (PHASE5 dui ×2) and
the first-use watches. Awaiting hardware.

**Follow-up pass (2026-10-19, same NRO)**: `prop_mp_cone_04`
in the TM catalog (48 props; Route 68 deploys its full 37);
**standing setups** — both presets physically set up at their
authored anchors all session (props materialize within 300 m,
keeper-healed, Clear Scene cannot eat them); **home blips**
("DUI Checkpoint", badge sprite 60 in yellow, short-range
TRUE — the full-map exception they shipped with was retired
2026-10-19 at StarkillerVv's report: checkpoint blips visible
from anywhere on the map are noise, so they now follow the
station-blip rule; the temporary live blip shares the one
creation, so it is short-range too) at both anchors from boot;
a **flashing live blip** on
temporary/Free operations; and **adoption** — opening a preset
within 60 m of its home runs the operation on the standing
setup (its home blip flashes meanwhile) instead of deploying a
temporary copy. Self-test: the PHASE5 dui anchor line gains a
`homes` check (62 standing props across both homes, blip
positions == template anchors, adoption resolution). Full
as-built detail in TRAFFICMANAGER.md.

## Fix round (2026-10-19, evening — StarkillerVv's hardware report)

Shipped in `build/lspdnx.nro` **749,568 B, SHA256
`8cbfe2ae525bdca764e2a8e65d2919cf9f7cb6b03c1f74541232e5bd7485646b`,
ModuleId `3971b07ae7e3267d7eaffa84ad14d8781ea3154e`** (on the
Callout Manager wide-panel build `cc009fcf…`); fingerprint 5/5,
signature PASS, post-checks PASS, byte-identical double build,
zero warnings, TASK_ARREST_PED census 0. Two defects, both from
his Great Ocean Hwy session (18:17): the scene "should be
placed parallel to the road", and "by spamming it i was able
to get more than one".

**Defect 1 — Great Ocean orientation.** Measured on the mined
source scene (DUI.Project), not inferred: the 25-cone line's
PCA axis is heading **133.4°** (the shipped `srcHeading`), while
the scene's own traffic — 16 dressing vehicles — carries a
perfectly coherent stream (12 vehicles, doubled-angle axis
**46.8°**, coherence 1.00; all-16 mean 50.1°). The cone line
therefore sat **~84–87° off the road's bearing**: the author
built a stop line *across* the highway, and our extraction
faithfully reproduced it (the generator round-trip and the
binary self-test both verify the arrangement — the table was
never corrupt; the frame semantics our runtime was designed
for — line along the road edge, inspection point +3.6 m across
in the travelled lane — were being fed a perpendicular line).
**Fix**: the generator now rotates the Great Ocean arrangement
rigidly about its anchor (−1723.91, 36.29, 65.91 — unchanged)
by **Δ = −83.5°**, onto the road axis derived from the scene's
traffic yaws (doubled-angle mean, one ±25° refinement pass,
signed by the existing traffic-at-+across vote): emitted
`srcHeading` **133.4 → 49.9**. Because the rotation is rigid,
the frame-local table is byte-identical apart from the heading
(the generator's self-verify now checks the table against the
ROTATED source positions, round-trip ≤ 7 mm; the binary
self-test's pins — 25 cones, along span, inspection (474, 360)
— are frame-relative and pass unchanged). The boot standing
setup and adoption use the same table, so both inherit the
rotation; a temporary deploy elsewhere still wraps the
officer's own heading, as designed. **Route 68 — checked, NOT
changed**: its kept axes agree with each other (barrier stop
line 143.4°, cone field 136.0°, shipped frame 136.0°) and its
vehicle yaws carry no coherent traffic stream to convict a
different road bearing (two opposed staged rows facing
±across the frame, coherence ~0.52; the near-anchor "axis" is
the average of two perpendicular families). The identical
defect is not provable from the same evidence, so its frame
stands as authored.

**Defect 2 — spam stacks/cycles checkpoints.** Two convicted
mechanisms, both in the open path:
1. **The deploy window toggled.** `ChkPress` treated a press
   during stage 1 (the staged load, up to the 5 s deadline) as
   a *cancel*. A spam burst therefore ran start → cancel →
   start → …, and every restart re-ran `ChkStart` wholesale:
   models re-requested, the frame re-anchored at the officer's
   *current* position + heading, the deploy re-run. Deployment
   was never atomic, so rapid presses planted and re-planted
   the operation around him.
2. **An adopted operation could not stay open.** The
   supervision's cleared-scene reconcile counts the operation's
   own deployed handles (`g_chk.objs`) — which an adoption
   never records (objCount stays 0 by design; its props are the
   home's fixtures). `alive` therefore read 0 on the first
   500 ms beat and `ChkSupervise` closed every adoption as
   "scene cleared". At a home, spam cycled adopt → auto-close →
   adopt, each cycle re-running `ChkHomeEnsure` and re-posting
   the open/close feeds — more than one checkpoint operation
   from one row.
**Fix**: the stage latch is now hard — `ChkPress` at stage 1
is a no-op (presses during deployment do nothing), a press at
stage 2 keeps the shipped close, and the reconcile skips
adopted operations outright (their props are keeper-owned
fixtures, the one class Clear Scene never eats, so the
condition it guards cannot occur for them). Every close path
still funnels through `ChkClose` exactly once (its stage-0
early return is the single release): row press, deploy abort
(zero props streamed), duty drop in `ChkSupervise`, and the
reconcile. Nothing else in the loop changed — Detain, the
§22 send, seeding, verdicts, tow, counts and the LXP6 layout
persistence are as shipped.

**Retest**: drive to Great Ocean — the standing cone line runs
parallel to the highway, inspection point in the lane beside
it. Open it at the home and spam the row: exactly one
checkpoint, ever (the adopted operation now stays open);
close and reopen normally works. Spam a temporary deploy
elsewhere: presses during "Setting up" are ignored, one
deployment lands, one close removes it.
