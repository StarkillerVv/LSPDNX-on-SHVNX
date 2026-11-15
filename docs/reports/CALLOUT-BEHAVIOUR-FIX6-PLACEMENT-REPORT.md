# Callout Behaviour Fix 6 — Beside-the-Road Spawn Placement (D2)

**Candidate:** `0ba2456563c2b08b511ba4886e4a9f30305a35a4fbea05b70bebc74204e27d72`
**Size:** 1,179,648 B — a new size in the stack (the recorded neighbours are
1,175,552 B and 1,171,456 B), so no size collision; verify by SHA-256 anyway.
**ModuleId:** `492c567b0b6f6cefaa3a245f642186ba292d82e4` · badge v0.9.4
**Base:** `1c0261d9541071f186b74ffd999ad86b4d0ce1917ed6dc16a16a491a9aa11473`
(Fix 5), clean-reproduced byte-for-byte before any edit.
**Manifest diff vs the `1c0261d9` source ZIP:** exactly 3 files —
`src/callouts.cpp`, `src/callouts.h`, `src/selftest.cpp`.

## What changed (placement only)

The default spot picker anchors a scene on `GET_CLOSEST_VEHICLE_NODE_WITH_HEADING`
— a live traffic lane — and every subject offset in the planner is a few metres,
so on-foot subjects spawned standing **in the road** (the original photo
complaint). Per StarkillerVv's D2 decision ("Beside the road — PC way"), the
anchor of an on-foot scene now resolves to the road's **edge** beside the node.

**One central change, in the spot/anchor resolution** (`CalloutFindSpot`'s
road-node path — the only path that ever produced a lane anchor):

1. A pure classifier, `CalloutSpotEdgeClass(arch, variant, descIdx, sheetIdx)`,
   mirrors `CalloutPlanScene`'s own branches and sorts the resolved scene into
   **Foot** (pure on-foot), **Mixed** (subjects on foot beside a scene vehicle),
   or **Keep** (the anchor stays on the node).
2. For Foot/Mixed scenes, `CalloutResolveEdge` resolves the edge point:
   - **Pass 1/2 — the game's own ped-safe coord.** `GET_SAFE_COORD_FOR_PED`
     (dev_ng `commands_path.sch:343`, hash `0x1555f0fa7ba4fe0f`, registered =
     true in the host native index; SDK signature matches dev_ng's VECTOR
     first parameter). Candidates step off the node along its heading's right
     vector (the `CalloutOffset` frame) at 5.5 m and 8.5 m, random first side.
     Pass 1 asks pavement-only (`bOnlyOnPavement` + `GSC_FLAG_ONLY_PAVEMENT`);
     pass 2 drops the pavement demand (a rural roadside has no pavement
     polygons — the dirt shoulder is the edge there) with
     `GSC_FLAG_NOT_INTERIOR | GSC_FLAG_NOT_WATER`.
   - **Fallback — the perpendicular shoulder point**, ground-snapped with
     `GET_GROUND_Z_FOR_3D_COORD` (hash `0x9cd4cbf2bbe10f00`, registered = true;
     the probe the pullover/DLS lines already carry).
   - A candidate is accepted only inside the pure window `CalloutEdgeAccept`:
     **2–14 m** from the node horizontally (nearer is still the lane, farther
     is a different place) and **within 4 m** of the node's height (no rooftop
     or underpass snaps).
   - **If nothing resolves, the node stands.** Placement never fails a scene.
3. The resolved point becomes the stored anchor (`s.ax/ay/az`); the raw node is
   kept in new scene fields (`s.nx/ny/nz`, `s.edge`). Both natives are
   probe-gated (`g_con.safeCoord` / `g_con.groundZ`); an unprobed native simply
   leaves the node standing.

**Per-entity split (Mixed scenes).** The planner gained one local,
`NA = CalloutNodeAnchor()` (the raw node when an edge resolved, else the
anchor itself). Exactly eight vehicle steps — the ones in Mixed branches —
anchor on `NA`; every ped step keeps offsetting from the anchor (now the edge):

| Scene | Vehicle step kept on the node |
|---|---|
| A1 v7 Prison Transport | the bus |
| A1 v1 dispute objects (descs 3/14/15) | the disputed car / taxi / van |
| A1 v2 (incl. Blocked Driveway) | the subject's car |
| A1 Noise - Band (desc 2) | the band's vehicle, behind them |
| A2 v8 Officer Shootout | the robbers' car |
| A6 v2 Suspicious Vehicle | the subject's car |
| A6 v6 Poaching | the hunter's car |
| A6 v1 Vandalizing (desc 61) | the victim car |

Seat steps reference their vehicle step, so seated occupants follow their
vehicle automatically. In every Keep scene `NA == A` and the split is
invisible.

**Classification summary** (resolved arch/variant, the planner's own shape):
Foot — A1 lone peds & generic branch (welfare, drunk, sleeper, urination,
trespassing, harassment, exposure), A1 plain disputes, A2 knife / brandish /
open carry / shots / fight / public peace / armored gunman, A6 warrant
standing (desc 49), citizens arrest, stalking, suspicious person / garage /
ATM loiterers, A7 ATM robbery. Mixed — the table above. Keep — below.

## Consumer audit (every reader of the anchor)

All consumers read the **same stored anchor**, so an edge-resolved scene is
consistent everywhere — no split-brain:

- **Scene blip** (`CalloutMakeBlip`, `ADD_BLIP_FOR_COORD(CalloutAnchor())`) —
  sits where the subjects stand.
- **Arrival latch** (scene tick, officer↔anchor < 25 m) and the 650 m abandon
  rule — measured to the edge point; the shift is ≤ ~9 m against a 25 m latch.
- **Wander centres** (`kCoFxWanderPed` executor reads `s.ax/ay/az` directly) —
  loiterers mill around the edge point, not the lane. `kCoFxWanderFwd`
  (Stalking's victim) derives from the ped's own coords — follows the ped.
- **Engage rings** (Fix 1/4: `CalloutA2SingleTick`, `CalloutA6EngageTick`)
  measure officer↔subject ped positions — the peds moved with the planner, so
  the rings follow without a code change (verified by reading both ticks).
- **Page gate** (`CalloutOfficerAtScene`, 6 m / 40 m), **Tier-3 backup
  dispatch anchor**, **EMS casualty note + EMS start point**, the **accept
  zone read** — all read the stored anchor or the resolved spot; all follow.
- **Tow service** (back-point node re-query, drive-to target, 14 m arrival
  radius) — serves vehicle scenes, whose anchors never move; in a Mixed scene
  the truck targets the edge point a few metres from the car, inside its own
  arrival radius.
- **Duty props** (`CalloutPlaceDutyProps`) — A3/A4/A5 scenes only, all Keep.
- **Choreo sync origins / advance checks** — sheet scenes only, all Keep.
- **Speed-trap proximity, drive-off resolution, chase internals** — A5/A4/A6
  vehicle scenes, all Keep; their anchors are byte-identical to before.

## Verified, not moved

- **Tier-4 sheet scenes** (Hostage Situation, Drug Transaction): the
  classifier returns Keep on `sheetIdx >= 0` before any archetype rule — the
  cast stays choreographed across its authored anchor, as the brief holds.
- **Store/bank named-spot tables and the MVA point tables**: `CalloutFindSpot`
  returns from those paths before the road-node picker exists; the new
  out-params mirror the authored spot there (`edgeOut = false`). The MVA rows
  the brief names as mixed examples therefore never move — they were already
  off-lane by table, which this build verified rather than changed.
- **The stop tableaux** — A1 v6 Sergeant Requested, A6 v8 Supervisor Traffic
  Stop, A6 v18–21 Traffic Stop Backup family: classified Keep, stated as an
  exception rather than forced. The stopped car (driver seated) is the scene's
  home and the standing officer stands *at* it; shifting the officer to the
  pavement would tear the tableau apart.
- **A6 v22 K9 Backup Required** (subject waits at his car — waiting is that
  call's fiction, the audit's BEHAVES row) and **A6 v0 Outstanding Arrest
  Warrant** (subject seated in his own car; the car is his home) — Keep.
- **A3 / A4 / A5 / A8** — held out by the fix brief's family list and verified
  unflagged by the placement audit: A3's cordon props anchor with the body,
  A4's incidents are vehicle scenes, A5's are duty scenes, A8 spawns nothing.
- **Chase family (A6 v9–17)** — cars on road nodes, correct as shipped; this
  fix is placement, not the parked-posture question (§6's parked-family note
  is a separate, already-decided item).

## Placement proof in the log

Once per edge-resolved scene, at accept, in the station log's existing
one-off line voice (StrBuf + StopLogCp, the choreo/blip-keeper pattern):

```
callout spot edge 'Person With Knife' off 7 m
```

A missing line on an on-foot call means the resolution fell back and the node
stood — the fallback is visible by its absence, never silent in aggregate.

## Self-test

The classifier's full branch table and the acceptance window's boundaries are
pinned in the boot battery, folded into the existing Check2 expression (the
Fixes 1–5 pattern): census **116, delta 0**; the `passed=8` headline is
untouched.

## Gates

- Base `1c0261d9` clean-reproduced byte-for-byte before editing ✓
- Fingerprint audit **5/5** · signature audit **PASS** · post-checks **PASS** ✓
- Clean build == incremental build, byte-identical ✓
- Host suite **162 passed / 0 failed** — stated plainly: it covers the pure
  DLS decision functions only and does not exercise callout placement; this
  build's proof is the boot-battery pins above plus the hardware row below ✓
- Rebuild from the delivered source ZIP alone reproduces the NRO
  byte-for-byte ✓ (all 76 ZIP entries byte-identical to the built tree)

## Deliverables

- NRO: `lspdnx-0ba24565.nro` — SHA-256
  `0ba2456563c2b08b511ba4886e4a9f30305a35a4fbea05b70bebc74204e27d72`,
  1,179,648 B, ModuleId `492c567b0b6f6cefaa3a245f642186ba292d82e4`
- Source ZIP: `lspdnx-src-0ba24565.zip` — SHA-256
  `2f0dcd66843e29bfb7224ddd2b829babac621262b1da16f26bb98dd7d28074fe`

## Hardware row

Accept any on-foot callout (a loiterer, the knife man, a dispute) — the
people are at the **side of the road** now, not standing in the traffic lane,
and `stations.txt` carries a `callout spot edge '<name>' off <n> m` line for
the scene. Car scenes (a suspicious vehicle, the poacher's car, a chase) still
sit on the road, with their people beside them at the edge.
