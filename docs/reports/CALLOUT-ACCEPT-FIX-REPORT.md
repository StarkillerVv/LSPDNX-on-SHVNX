# Callout accept fix — Neighbor Harassment: no blip, nobody on scene

**Candidate:** `3836b0d32aaed8a7c80a58d7e19b87fc983c6ae12761aeeb3e8eede80a87e187`
**Size:** 1,220,608 B — **same size as the base `64af0c00`; verify by SHA-256 before booting.**
**ModuleId:** `f8ce07965d50ca8ebd11e297b362875030038722`
**Base:** `64af0c00` (reproduced byte-for-byte before any edit)
**Date:** 2026-11-15

## His report

Accepted the callout "Neighbor Harassment, Textile City — Code 2" via the A/B box.
First report: "No blip, And nobody on scene." Then, corrected twice:

1. The trajectory **IS** drawn — the GPS route exists. A route is attached to a blip, so the
   blip EXISTS as a route target; its marker just does not render.
2. No suspect, nobody on scene — and there should be **2**. The Neighbor Harassment scene
   is supposed to spawn two peds and spawns zero.

Full symptom: **accept recorded, trajectory drawn, blip marker not rendering, zero of two
scene peds present.**

## Evidence read

- Photo `~/workspace/user/files/1000138699_5_c10b.jpg` — feed-post dispatch card,
  "Neighbor Harassment, Textile City — Code 2", RP: member of the public, A Accept / B Decline.
- `~/workspace/user/files/stations_19_9f3e.txt` (62 lines, truncated mid-line at the end):
  `callout spot edge 'Neighbor Harassment' off 4 m` · `blip sprite 32 ok` ·
  `callout accepted 'Neighbor Harassment' outcome 1` · `callout blip re-asserted` ·
  `blip sprite 56 ok` · later `duty car lock=2 veh=38658 why=away` then
  `duty car lock=1 veh=38658 why=near` (he drove away from and back near the duty car).
  The ring was flooded by ~25 identical `siren state:` lines again — spawn lines, if any,
  may have been evicted; their absence proves nothing.
- `~/workspace/user/files/selftest_16_6ki2.txt`: passed=8, failed=0; "menu rows=4 FAIL" is
  the known stale pin.
- Store bins decoded: `callouts-b_6_y65d.bin` = LXP10 settings store, 8 words
  [frequency=2, lifetime responded=5, lifetime offered=16, lifetime Code 4s=5, 0,0,0,0] —
  lifetime stats only, no scene-ped state. `state-a_17_jojg.bin` / `state-b_18_3g36.bin` =
  LXP1 duty store (onDuty 0→1 across the session, gen 0x5b→0x5c). `tm-a_20_37na.bin` =
  "6PXL" store. The other bins are the usual before/after store pairs; **no store records
  scene-ped state**. Siren in this session: stage 2, on, muted (muted=1, audioOn=0) —
  not related to the callout.

## Convicted defect — the blip (fixed)

- Descriptor (`src/core.h:830`): `{"Neighbor Harassment", 1, kCoArchA1, 1, 2, 0, 7, 0, 0, -1, -1}` —
  tier 1, archetype A1 (talk & resolve), variant 1, **2 peds**.
- Scene blip face (`CalloutArchBlip`, `src/callouts.cpp:3453`): `case kCoArchA1: sprite = 32;
  colour = 3;` — sprite **32 (RADAR_TRACE_OBJECTIVE)**. A8 also uses sprite 32 (colour 4).
- Sprite 32 is **T3** in `docs/BLIP-VARIETY-PROPOSAL.md` (line 84): present in the 2699
  `BLIP_SPRITE` enum only, never used by the game's own SP scripts, never hardware-proven.
  This is the exact symptom class of the 2026-11-14 A6 investigation (traced path but no
  blip, because sprite 49's artwork does not render in this port's HUD, fixed by sprite 58
  in `c510560a`). The route is drawn from the blip's position + colour, not the sprite
  artwork; `BlipSetSprite`'s readback (`blip sprite 32 ok`) proves the stored value stuck,
  not the pixels. The keeper (`CalloutBlipKeep`) re-asserted the blip once after the game
  took it — and re-created it iconless again, exactly as in the A6 case.
- The accept path itself is **acquitted**: "callout accepted … outcome 1" is logged only
  from `CalloutFinishAccept`, which runs after the scene build passed the G-11 gate.

**Fix:** A1 and A8 scene blip sprite 32 → **1** (the default dot), colours kept (A1 blue 3,
A8 white 4). Sprite 1 is the proven pre-variety face — the whole mod wore it for months and
he saw blue circles everywhere. 58 is the wrong meaning for a calm dispute and already
A2's + A6's face (would collide); 60/188/526 are wrong meanings. Other T3 rows (A3 274,
A4 145, A5 570, A7 52) are NOT convicted by this report — left alone, named here as the
same-class latent risk (T3 alone doesn't convict; the missing-blip REPORT convicts — 58
was also T3 before his hardware verdict).

## Spawn half — NOT convicted from code (instrumented, not guessed)

The whole chain was read in full; no guessed fix was shipped:

- Chain: offer → `CalloutFindSpot` (node 230–560 m from the officer, edge resolve via
  GET_SAFE_COORD_FOR_PED; spot = edge, node kept separately) → `CalloutAccept` (stores
  s.ax/ay/az = edge spot, s.nx/ny/nz = node, s.edge = true; logs "callout spot edge …
  off 4 m") → `CalloutPlanScene(cls)` (A1 variant 1, descIdx 11: exactly 2 ped steps —
  `CalloutPlanPed(civ, offset 0,−1.6f)` subject + `CalloutPlanPed(CalloutCivPedModel(cls),
  offset 0,+1.6f)` second, each with `kCoFxArgueAnim`; `civ` = `CalloutCivPedModel(cls)`,
  a random pick from `kCalloutPedCity` (30 base-game ambient models) or `kCalloutPedCounty`
  (11), all base-game, none DLC) → `CalloutDriveBuild` (driven per-frame from CalloutsTick;
  2 s per model `kCoModelLoadMs`, 20 s overall `kCoBuildOverallMs`; create + effects atomic
  in the same call) → G-11 total-failure gate (plan with entity steps and NOT ONE created →
  `CalloutLog("buildfail")`, "Dispatch: unable to raise that call", outcome 8,
  `CalloutFinishAccept` NEVER runs) → `CalloutFinishAccept` (only call site of
  `CalloutLog("accepted", d, 1)` at callouts.cpp:4214; blip via `CalloutMakeBlip` first,
  then the accepted log).
- Since "callout accepted" logged, FinishAccept ran, so **≥1 ped was created**.
  Creation = `PED::CREATE_PED(kCustodyPedType = 4 CIVMALE, model, anchor ±1.6 m)` +
  `SET_BLOCKING_OF_NON_TEMPORARY_EVENTS` + `CalloutRegPed` (s.peds[0..3]). Argue anim =
  `oddjobs@assassinate@hotel@`, clips `idle_a` / `argue_b`, AF_LOOPING, −1 (Fix 5, cited
  from Assassin_Valet.sc:460-461), applied via `CalloutBuildApplyFx` (REQUEST_ANIM_DICT +
  TASK_PLAY_ANIM in one breath). No DELETE_PED/DELETE_ENTITY anywhere in callouts.cpp.
  `CalloutSceneTick500` does nothing to A1 peds before or after arrival (no A1 engage
  call; only A2/A7/chase/cruise have arrival actions). Arrival latch: dist < 25 m.
  Abandon rule: dist > 650 m for 10 s ends the call (outcome 4); deadline 12 min.
  `CalloutEndScene` releases registry peds via `SET_PED_AS_NO_LONGER_NEEDED` and logs
  `CalloutLog("code4"/"abandoned"/"ended", …)` — no end line for this callout in
  stations_19, but the ring flood could have evicted it, so its absence proves nothing.
- `CalloutRand` is sound (`GET_RANDOM_INT_IN_RANGE`, or `lo` if the randomInt probe is
  off — deterministic, not broken). `CalloutPlanAdd` is clean (no off-by-one; fx[3] per
  step). The A2 knife ped (same creation call, same distance, same blocking) demonstrably
  worked on hardware (2026-11-14 session: subject standing in the road). No A1v1 argue
  pair has ever been hardware-verified on this build line.

**Mechanism built — two one-shot log lines, in the existing log voice:**

1. `callout built '<name>' #<step>=<handle>@<x>,<y>,<z> … peds=<built>/<steps>` — at
   DriveBuild completion, logged **before** the G-11 gate so a total failure logs it too.
   Names what the build actually created: handle + spawn coords per ped step.
2. `callout arrive '<name>' built=<built>/<steps> alive=<alive>/<peds>` — at the arrival
   latch, counting registry peds with DOES_ENTITY_EXIST + !IS_ENTITY_DEAD.

Reading the next run: **built 0/N → creation failed** (the fix follows from the evidence);
**built N/N + alive 0/N → created then removed** by the game; **built N/N + alive N/N →
the peds exist** (wrong place, or the officer wasn't at the spot). The scene-end line
already exists (`code4`/`abandoned`/`ended`); the siren-state ring flood is a separate
logging job, not built here.

## Files changed

Exactly **1 file**: `src/callouts.cpp`

- `CalloutArchBlip` — A1 sprite 32 → 1 (colour 3 kept); A8 sprite 32 → 1 (colour 4 kept).
- `CalloutDriveBuild` completion — the `callout built …` line (before the G-11 gate).
- `CalloutSceneTick500` arrival block — the `callout arrive …` line.

## What did NOT change

Offer card, A/B box geometry/lifetime, 5-tone cycle, L3 hold, locker, welcome screen,
v0.9.5 badge. No self-test pins were added or changed (census holds at 129); the hardware
rows below are the proof. The A/B minimap question ("Accept decline card still not
right..") is still open pending his answer — not part of this build.

## Gates

- Base `64af0c00` reproduced byte-for-byte before editing (clean build SHA-256
  `64af0c009c3128bacd7de104250ee82eb66edf55fe7f737bfe8ae70d61f7707d`, fingerprint 5/5,
  signature PASS, post-checks PASS).
- Clean build: fingerprint audit 5/5, signature audit PASS, post-checks PASS.
- Incremental build: **byte-identical** to the clean build (`3836b0d3…`, 1 unit recompiled:
  callouts.cpp).
- Self-test census: **129** (held).
- Host suite: **182/0** (nothing removed/weakened).
- Process note: the first clean-build invocation was disrupted by a service restart
  mid-compile (no NRO was produced); the re-run completed clean and all gates above were
  run on that build.

## Hardware rows for StarkillerVv

1. **Accept a callout from the A/B box** (any archetype; ideally Neighbor Harassment or
   any A1/A8 callout) → blip **visible** on the map and minimap (blue dot for A1, white
   dot for A8), trajectory as before.
2. **Drive to it** → the two peds on site, arguing. stations.txt should show
   `callout built '<name>' peds=2/2 …` and `callout arrive '<name>' built=2/2 alive=2/2`.
3. **Decline** → card retires the same frame, no scene, no built line.
4. **If a scene is still empty on this build:** send the full stations.txt (not truncated)
   — the built/arrive lines name the failing leg; do not re-report "nobody on scene"
   without them.
5. Bring stations.txt + selftest.txt (passed=8 expected; "menu rows=4 FAIL" is the known
   stale pin).

## Deliverables

- NRO: `~/workspace/lspdnx-3836b0d3.nro` — SHA-256
  `3836b0d32aaed8a7c80a58d7e19b87fc983c6ae12761aeeb3e8eede80a87e187`, 1,220,608 B.
- Source ZIP: `~/workspace/lspdnx-src-3836b0d3.zip` — SHA-256
  `de89de27dd17914f7f1c943603d1c40f7b29236e53efe72bd40b6dde8b528156`, 76 files.
- This report: `~/workspace/lspdnx-rewrite/docs/CALLOUT-ACCEPT-FIX-REPORT.md`
  (+ root copy `~/workspace/CALLOUT-ACCEPT-FIX-REPORT.md`).
