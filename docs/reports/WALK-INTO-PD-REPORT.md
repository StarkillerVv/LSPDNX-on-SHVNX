# WALK INTO THE PD — correction build (2026-11-14)

**His correction, verbatim:** "They should walk into the pd.." — the booking
guard and prisoner walk INTO the police station, not out to the street. This
build replaces only Fix 4's walk targets in `8381fb02`; Fixes 1–3 of that
build are byte-identical here.

**Candidate:** SHA-256 `54ed17c968ded49b98d8a83154b6bc7deafde171c66ca3b33eed5adcba2a59f5`
· 1,114,112 B · ModuleId `33b24122555bb8b0669a4b47675cb786c2c375be`
⚠ **Size collision: 1,114,112 B is now a FOURTEEN-way collision** among the
delivered NROs on disk (incl. `55b3ad46`, `e14a5b1e`, `fee4328d`, diagnostic
`c9f2ae3c`, kneel adoption `14730501`, four-fix `8381fb02`). The hash is the
only identity — verify before copying to SD.

**Base discipline:** the untouched tree clean-built first and reproduced
`8381fb02459f43686459d7a1da6f74ffffb9bc7b1f4b4beb8b110ef96ccc867f`
byte-for-byte before any edit. Badge stays v0.9.4.
**Diff vs the `8381fb02` source ZIP: exactly ONE file — `src/custody.cpp`.**
`src/custody.h` is untouched; no constant had to move.

**Gates:** fingerprint **5/5** · signature **PASS** · post-checks **PASS** ·
clean == incremental **byte-identical** · host suite **162 passed / 0 failed**
(unchanged — it covers the pure DLS functions, not this live path) · census
**115, unchanged** (9 + 10 + 96; no boot battery touched).

## The change

`CustodyBookWalkAway()` no longer derives its targets from the booking
vehicle (the 8381fb02 shape: `<<-1.2,-45,0>>` / `<<1.2,-49,0>>` behind the
car, out the back to the street). It now looks up a per-dropoff row in a new
table, `kCustodyBookIn[5]` (beside the dropoff data in custody.cpp):

- **Prisoner** → the station's inside point, `TASK_GO_TO_COORD_ANY_MEANS`
  at 1.4 m/s (speed unchanged).
- **Guard** → his own inside point, a few metres short of the prisoner's,
  pulled back toward the door with a lateral step — he escorts in from
  behind/beside, never queues on the prisoner's point or the doorway line.
  1.5 m/s (unchanged).

Everything else stands: the walk is issued at the fade-in by the same tick,
the face tasks are cleared before each issue, the guard keeps his
mission-entity + keep-task latches through the walk, the keeper window
(officer >120 m or 60 s) and the full release sequence are unchanged, and
there is still **no early despawn** — inside the building (or held at its
door) the pair is out of the lot's sight, and the keeper takes them on
schedule. Two deliberate side-effects of absolute targets, stated plainly:
the walk no longer needs the booking vehicle, so the old dead-vehicle /
`GET_OFFSET` probe-miss skips are gone (an out-of-range drop index or a
`goToCoord` probe miss still skips the walk, keeper unchanged). At issuance
the walk logs one stations line in the tree's StopLog idiom —
`book-walk-in drop=<i> to=<x>,<y>` (the prisoner's inside point, integer
metres) — so the next run's log proves which point each station used.

## The five stations — door / inside points and their evidence

Entrance anchors are **LSPDFR 0.4.9's own `stations.xml`** (the file this
tree's dropoffs already come from): each station's `Position` is the
entrance point LSPDFR puts the officer at, with the heading he takes
standing there. Those headings face OUT of the station (officer at the
door, facing the street — consistent at all four exterior stations), so
the inside point = entrance stepped **4.0 m against its heading**
(`inward = (−sin H, cos H)`), and the guard's point = the inside point
pulled **2.4 m back** along that step plus **1.2 m lateral**. MRPD is the
exception, below. Z is the entrance floor level from the same anchor.

| Drop | Station | Entrance (evidence) | Prisoner inside | Guard inside |
|---|---|---|---|---|
| 0 | Vinewood | 638.50, 1.75, 82.80 @ h70 (stations.xml) | 634.74, 3.12, 82.80 | 637.41, 3.43, 82.80 |
| 1 | Downtown / MRPD | rear door from the back lot (see below) | **464.44, −1007.45, 25.56** | 467.03, −1008.15, 25.56 |
| 2 | Sandy Shores | 1848.73, 3689.98, 34.27 @ h28 (stations.xml) | 1846.85, 3693.51, 34.27 | 1849.04, 3691.95, 34.27 |
| 3 | Paleto Bay | −448.22, 6008.23, 31.72 @ h135 (stations.xml) | −451.05, 6005.40, 31.72 | −450.20, 6007.95, 31.72 |
| 4 | LSIA Field Office | −864.61, −2408.92, 14.03 @ h60 (stations.xml) | −868.07, −2406.92, 14.03 | −865.39, −2407.08, 14.03 |

**MRPD (the proven case).** The dropoff (479.84, −1021.21, 27.59) sits in
the back lot against the building's south face; the station's back door is
the door from that lot, and the corridor just inside it is the target
class. The inside point used is the tree's own proven one: the
cells-corridor point (464.44, −1007.45, 25.56) — Arrest Manager's walk-in
booking point inside this exact interior, already in this tree as the
cells-booking placement and hardware-proven as a point inside the loaded
interior. No corridor coordinate was invented: this is the only inside
point at MRPD with documentary evidence behind it. It is the LOWER-floor
corridor (the cell floor), not the ground-floor corridor — the one place
this build knowingly departs from the "just inside, same floor" target
class, because the alternative was inventing a ground-floor point. The
guard's point is the same corridor pulled 2.4 m back toward the rear-door
side (the dropoff direction) plus 1.2 m lateral. Interior existence is
corroborated by bob74's verified IPL record for the building's interior
(`hei_dt1_19_interior_0_heist_police_dlc_milo_`, centre 453.06, −993.37,
34.70, in the OAI database) and by LSPDFR's Downtown entry itself, whose
ScriptName is literally `downtownInterior` with its Position inside the
lobby (450.07, −993.06, 30.0).

**The other four** have **no enterable interior in the game** — no
walk-in geometry exists to evidence beyond the entrance itself. Their
inside points are the evidenced entrances stepped the same few metres
past the threshold line, per the derivation above; nothing else was
invented. Per-station notes:

- **Vinewood** — FLAGGED, two counts. (a) The evidenced entrance is the
  FRONT (east) door, ~107 m from the rear-lot dropoff: the walk leaves
  the lot and goes around the complex. At 1.4 m/s the keeper's 60 s can
  fire en route if the officer stays; the release is the normal one (no
  pop — the pair simply becomes the game's mid-walk). If the lot-side
  door is wanted instead, that's a follow-up order with a hardware
  check. (b) No interior: expect the closed-door stall (below).
- **Sandy Shores** — entrance ~22 m north of the dropoff (dropoff is on
  the south side; the front door faces north). Short walk around to the
  door. No interior.
- **Paleto Bay** — entrance ~11 m north-east of the rear-lot dropoff, the
  shortest walk of the five. No interior.
- **LSIA** — entrance ~45 m south of the dropoff (dropoff on the parking
  side; the office entrance faces south). The walk goes around the
  building. No interior.

**Route tried and closed (for the record):** exact door-entity
coordinates from the game's own map data. The port's map files are
Switch-format resources (`.nmap`, magic `0x405BAFC0`, e.g.
`dt1_19_interior_v_policehub_milo_.nmap` inside `switchi.rpf` →
`downtown_01_metadata.rpf`); CodeWalker reads only the PC RSC7 format,
and GTAVPatcher.Core exposes no callable Switch→PC resource converter
(whole-pack pipeline only). Extracting door placements would need a
Switch-resource parser — out of scope for a target correction. The 2699
source tree carries code + schemas only, no map data; bob74's database
covers interiors (used above), not door placements.

## Navmesh caveat (per station)

`TASK_GO_TO_COORD_ANY_MEANS` paths on the navmesh from where the pair
stands. At **MRPD** the route crosses the back doorway and the interior
stair to the cell floor: IF the port's interior navmesh does not connect
the lot to that floor, the pair stalls at the back door — the acceptable
failure shape, and the hardware row below is what decides it. At the
**four exterior stations** the closed entrance door is not a navmesh
opening at all: the pair will walk to the door and stand at the
threshold, delivered-to-the-door, until the keeper releases them. That
is expected there, not a stall defect.

## Hardware rows

1. **(MRPD)** Guard booking at the back lot: after the fade-in the pair
   walks to the back door and inside — the lot is left empty behind
   them. Follow them in: both should be inside, prisoner at the cells
   corridor, guard just behind him; the stations log carries
   `book-walk-in drop=1 to=464,-1007`. If they stall in the doorway
   instead, report exactly where each one stopped (door, vestibule,
   stair) — that pins the navmesh break.
2. **(One other station)** Same check at a second dropoff — Paleto Bay
   is the shortest walk: the pair should walk around to the front door
   and stand at it (no interior there — at the door IS the pass);
   log line `book-walk-in drop=3 to=-451,6005`.
3. **(Regression)** Keeper release unchanged: book at MRPD, go inside
   with them and watch — at 60 s (or when you leave past 120 m) the
   pair is released by the full sequence exactly as before, no early
   despawn while you stand there.
