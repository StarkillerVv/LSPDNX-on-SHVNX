# Locker camera — findings (2026-10-19)

Research only; no source was modified. Inputs: the LSPDFR 0.4.9
decompilation (`~/workspace/lspdfr049-decompiled`), the shipped
locker code in `src/main.cpp` (build 0d521e1e tree), and
StarkillerVv's hardware reports of 2026-10-19 15:50–15:56 ("the
camera position right now is outside the pd, under ground" /
"the locker camera sits at the garage camera's position" —
confirmed by him).

**Headline: the decomp gave up the exact numbers.** LSPDFR's
locker camera transform is extracted in full in §2 (offset,
rotation, FOV, shake, pose rule, entry/exit choreography) and
its Face Camera in §3. The fallback screenshot reconstruction
is not needed — and where it guessed (~2.5 m out, chest height,
aim at the upper body) the extracted values differ (3.0 m out,
ped-origin + 0.2 up, no aim call — a fixed rotation instead).

---

## 1. The shipped anchor math — convicted

The locker tick as shipped (`src/main.cpp:9230–9257`,
`LockerCamTick`, called every frame from `LockerSceneTick`
at :9445) composes, on paper, from the duty point:

```cpp
const DutyPointDef& p = kDutyPoints[g_locker.station];   // :9232
const float rad = p.heading * 0.017453292f;
const float fx = DoorSin(rad), fy = DoorCos(rad);         // forward
const float dist = g_locker.faceCam ? 1.15f : 2.6f;
const float camZ = p.z + (g_locker.faceCam ? 1.62f : 1.05f);
const float aimZ = p.z + (g_locker.faceCam ? 1.58f : 0.95f);
CAMERA::SET_CAM_COORD(g_locker.cam,
                      Vector3{p.x + fx * dist, p.y + fy * dist, camZ});
CAMERA::POINT_CAM_AT_COORD(g_locker.cam, Vector3{p.x, p.y, aimZ});
```

Intended MRPD values (duty point 452.57, −992.75, 30.69, h180;
`DoorSin`/`DoorCos` at :4155/:4174 are sound — verified at
180°: forward (0, −1)): camera (452.57, −995.35, 31.74) aimed
at (452.57, −992.75, 31.64). The math never reaches the game.

**The defect**: both vectors are passed as brace aggregates.
The SDK's `Vector3` is a padded struct
(`~/workspace/ScriptHookV-NX/include/types.h:56`):

```cpp
typedef struct Vector3 { float x, _padX, y, _padY, z, _padZ; } Vector3;
```

`Vector3{a, b, c}` fills fields in declaration order — `a`→x,
`b`→**_padX** (dropped), `c`→y, and z is never written (0).
What the game actually receives, per call:

| call | intended | delivered |
|---|---|---|
| SET_CAM_COORD (normal) | (452.57, −995.35, 31.74) | **(452.57, 31.74, 0.0)** |
| SET_CAM_COORD (face) | (452.57, −993.90, 32.31) | **(452.57, 32.31, 0.0)** |
| POINT_CAM_AT_COORD | (452.57, −992.75, 31.64) | **(452.57, 31.64, 0.0)** |

A camera at z = 0.0 (sea level) under the downtown street
grid, aiming at a point ~0.1 m from itself — i.e. exactly his
report: outside the PD, underground, the same broken
viewpoint family as the garage rig. The probes are **not**
the cause: the probe hashes in `ProbeDutyNatives`
(`src/main.cpp:8969–8974`) match the SDK's `natives.h`
exactly (CREATE_CAM 0xb93a4265cb0f5b1f, SET_CAM_COORD
0xdee4f5f0b93be664, POINT_CAM_AT_COORD 0x46045ff49485808b),
so the calls land every frame — with scrambled coordinates.

The codebase already owns the correct pattern and says why:
`MakeVec` (`src/main.cpp:2882–2889`) — *"The SDK Vector3 has
interleaved padding fields; build it by member."* Every
hardware-proven Vector3 call in the tree (teleports, markers,
door natives) goes through it. The camera scenes are the only
brace-init users. Full census of `Vector3{` construction
sites in `src/main.cpp`:

- **:9251 / :9255 — the locker pair above (this defect).**
- :9666, :10050, :10060 — the vehicle-selector rig (same
  defect class; his 15:59 photo shows that camera lodged in a
  tree canopy). Moot as a rig — the sweep is being deleted per
  his 15:59 order — but any static preview camera that
  survives must not repeat the pattern.

Secondary shipped deltas (would be wrong even unscrambled):
the FOV is never set (CREATE_CAM default), the camera is
re-asserted every frame instead of set once, and the pose
heading is the station heading (see §4).

## 2. The LSPDFR locker transform — extracted

Host class: **`WSbGKvpxTactjbfaPhwuCvqMYwEoA`** (decomp
`src/LSPD-First-Response/WSbGKvpxTactjbfaPhwuCvqMYwEoA.cs`) —
the station-interior duty-flow controller: stage enum
`None / LockerRoom / Character / Vehicle` (:10–16), holds the
station object (`ZQaAVJdFIGkYdhrijMAiKvHBmigLb`), the menu
host (`KeDmOcQBnQwIJQxctEJXfjdOjwmw`), and the flow's single
`Camera` field. Entry method
`apLcwbnmwENFCJzBAVbsjPMDUECN(station, bool, bool)` (:459);
exit handler `RIegaMhfiIJacZHHDhDozpGeuTtK` (:645).
There is **no camera data in stations.xml for the locker**
(its CamStart/End/Point are the garage rig only) and no
per-station camera table anywhere — everything composes from
the posed ped, live.

### Pose (before the camera is set)

- Generic: ped position = PoliceStationManager's station
  SpawnPoint; ped heading = **(spawnHeading + 180) % 360**
  (:503–504). The manager's MRPD SpawnPoint is the hardcoded
  `SpawnPoint(180f, Vector3(452.57, −992.75, 30.69))`
  (`yWEoSzmQBIjEgqgFqkeDdatQUmdq.cs:144`).
- MRPD hardcoded override branch: position =
  **(459.22, −992.59, 30.68)**, heading = **45** (:573).
- Walk-in variant: `Tasks.GoStraightToPosition(
  doorSpawn.GetOffsetPosition((0, 3, 0)), 1.0,
  doorSpawn.Heading, 0, −1)` (:600) — walk 3 m into the room
  from the door point, facing the door heading.
- `Game.LocalPlayer.HasControl = false` (:508); screen fades
  out 1000 ms (:626) and back in 2000 ms (:606) around the
  entry, with interior-load sleeps on the relevant branches.

### Camera — set ONCE at entry (no per-frame writes exist)

```csharp
cam = new Camera(true);                                   // :618
cam.FOV = 40f;                                            // :544
cam.Shake("HAND_SHAKE", 0.1f);                            // :596
cam.Rotation = new Rotator(-5f, 0f,
    (ped.Heading + 200f) % 360f);                         // :630
cam.Position = ped.GetOffsetPosition(
    new Vector3(-0.5f, 3f, 0.2f));                        // :634
```

- **Position**: ped-local frame (x = right, y = forward,
  z = up, rotated by the ped's heading): **0.5 m to the
  ped's left, 3.0 m in front of him, 0.2 m above his
  origin**.
- **Aim**: no aim call — a fixed rotation: **pitch −5°,
  roll 0, yaw = (pedHeading + 200°) % 360**. The +200 (not
  +180) plus the −0.5 lateral offset is what puts the
  character off-centre in frame against the menu side.
- **FOV 40**; a one-shot **HAND_SHAKE at 0.1** amplitude
  (the subtle handheld life in the LSPDFR locker view).
- Worked MRPD examples: generic pose (ped heading 0) →
  camera (452.07, −989.75, 30.89), rotation (−5, 0, 200).
  Hardcode pose (ped heading 45) → camera ≈ (460.99,
  −990.12, 30.88), rotation (−5, 0, 245).

### Exit

Fade out 2000 ms, unfreeze the ped (:682), the ped walks to
`stationSpawn.GetOffsetPosition((0, −2.5, 0))` facing
`(spawnHeading − 180) % 360` (:686), the camera is deleted
(:719), control returns, fade in 2000 ms (:715).

**Honest limit**: the entry method's control flow is
IL-flattened; which pose branch fires for a given station
(generic vs walk-in vs the MRPD hardcode) depends on
obfuscated branch conditions (station flags + the entry
arguments) that don't fully resolve. The camera transform
itself is branch-independent — it reads the posed ped's
position/heading live — so the fix does not depend on
resolving them. Both MRPD poses are documented above.

## 3. Face Camera — extracted

**The camera never moves. Face Camera turns the PED to face
the camera.**

- The locker menu class is
  **`DyitctHOttOrfWaddYhvrqmqARle`** (Agency / Outfit /
  Variation rows; "Select your character's agency." at
  :295). Its help bindings: `(GameControl)26` → **"Face
  Camera"** (:430), `(GameControl)22` → "Restore Last
  Outfit" (:487). GameControl 26 = LookBehind (R3) — the key
  our build already uses.
- Its per-frame process (`AOMWCyNTqMckirHDdlZDPXxduPGm`,
  :1990) reads just-pressed (group 2, control 26) via the
  input helper `TKPYdOCpCrdsGBBzPgCGEfbvvxZEA.
  GcpQyLNVqmBaiPqqODJiOLtkaqvFA(2, 26)` and calls the Ped
  extension `kOmnpzSUDhsrYwdyAmJyDwDDxJRf` (:2035).
- That extension, verbatim
  (`PRYlENUhEBKuaoFkFNMFExGVCPDF.cs:6890–6898`):

```csharp
public static void kOmnpzSUDhsrYwdyAmJyDwDDxJRf(this Ped P_0)
{
    Vector3 heading = GetGameplayCameraPosition()   // TKPY…JGVgartyOmvQfkaRCVOKBOWZFDWV()
                    - ((Entity)P_0).Position;
    float num = heading.ToNormalized().ToHeading();
    P_0.Tasks.AchieveHeading(num);
}
```

  i.e. **heading := direction from the ped to the rendering
  camera; the ped turns (achieve-heading task) to look into
  the lens.** Re-pressing is a no-op once he faces it.
- Sibling menus bind the same key as **"Turn Around"**:
  `KeDmOcQBnQwIJQxctEJXfjdOjwmw` (help :230; process
  :418–470) implements it as a blind
  `AchieveHeading((heading + 180) % 360)` (:469), gated on
  the ped not already running `CTaskMoveAchieveHeading`
  (:438); `PQZLfKWCawEVEhfVfbkVxAHymBTHA` (help :62) calls
  the face-the-camera extension on open (:221). For a menu
  labelled "Face Camera", the Dyitct semantics are the
  match: **rotate the character, not the camera.**

## 4. Delta — ours vs LSPDFR

| parameter | LSPDNX as shipped (intended) | LSPDFR 0.4.9 |
|---|---|---|
| anchor | duty point (fixed) | the posed ped (live) |
| cam position | point + forward × 2.6, z + 1.05 | ped + (−0.5 right, +3.0 fwd, +0.2 up) in ped frame |
| aim | POINT_CAM_AT_COORD(point, z + 0.95) | fixed rotation: pitch −5, yaw = pedHeading + 200 |
| FOV | never set (create default) | **40** |
| shake | none | HAND_SHAKE, 0.1, once |
| application | re-asserted every frame | **set once at entry** |
| ped pose position | duty point (452.57, −992.75, 30.69 @MRPD) | duty SpawnPoint (same @MRPD); MRPD hardcode alt: (459.22, −992.59, 30.68) |
| ped pose heading | station heading (180 @MRPD) | **spawnHeading + 180** (0 @MRPD); hardcode alt: 45 |
| Face Camera | camera jumps to 1.15 m / z + 1.62, aim z + 1.58 | **ped AchieveHeading toward the camera**; camera static |
| transitions | none (immediate RENDER_SCRIPT_CAMS) | fade out 1000 / in 2000 at entry; out/in 2000 at exit |
| delivered on hardware | **(452.57, 31.74, 0)**, aim (452.57, 31.64, 0) — §1 | n/a |

## 5. Screenshot status

No photograph of the current Police Locker is in
`~/workspace/user/files` as of this check. The two images
from his 15:59 batch: `1000125804_24_uie4.jpg` is an
old-build duty page over an aerial street view (not the
locker); `1000126074_23_x1o6.jpg` is the Vehicle Selector
with its camera lodged in a tree canopy — the Stage-2 rig
showing the same §1 defect class (moot after the sweep
deletion). The "wrong" anchor for the locker is his verbal
hardware report (outside the PD, underground, garage-camera
position), which the delivered coordinates in §1 reproduce
exactly.

## 6. Implementation-ready spec

RAGE's `Camera.Position` / `Camera.Rotation` /
`Entity.GetOffsetPosition` are the natives SET_CAM_COORD /
SET_CAM_ROT / GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS under
the hood, so this reproduces LSPDFR 1:1 at the native level
(frame conventions cancel). Per station, at locker open,
after posing the ped:

1. **Pose**: keep our point (`kDutyPoints[station]`);
   adopt LSPDFR's heading rule — ped heading =
   `(dutyHeading + 180) % 360` (MRPD: 0). Optional Downtown
   fidelity: pose (459.22, −992.59, 30.68) heading 45
   instead (LSPDFR's hardcoded locker pose).
2. Create + activate the cam as now, then **once**:
   - `SET_CAM_FOV(cam, 40.0f)`
   - position in the ped's heading frame —
     `F = (sin h, cos h)`, `R = (cos h, −sin h)`,
     `camPos = pedPos + R·(−0.5) + F·(3.0) + (0, 0, 0.2)`;
     `SET_CAM_COORD(cam, MakeVec(camPos))`. (Or, if verified
     in dev_ng first: `GET_OFFSET_FROM_ENTITY_IN_WORLD_
     COORDS(ped, −0.5f, 3.0f, 0.2f)` and pass its result —
     built by the game, no layout risk.)
   - `SET_CAM_ROT(cam, −5.0f, 0.0f, fmod(pedHeading +
     200.0f, 360.0f), 2)` — replaces POINT_CAM_AT_COORD.
   - `SHAKE_CAM(cam, "HAND_SHAKE", 0.1f)`.
3. **Delete the per-frame re-assertion** (LockerCamTick's
   coord/point writes): LSPDFR's frame is static. A model
   swap re-poses the same ped at the same point/heading, so
   the static frame stays valid across Agency / Character /
   Inventory changes — no re-issue needed.
4. **Face Camera** (R3, INPUT_LOOK_BEHIND just-pressed —
   key unchanged): compute the heading from the ped to the
   camera position and turn the **ped** to it
   (`SET_ENTITY_HEADING` for an instant flip, or the
   achieve-heading task for LSPDFR's smooth turn). Delete
   the 1.15 m / head-height camera variant outright.
5. **Never brace-construct a Vector3 for a native again** —
   MakeVec or a game-built vector, everywhere (§1 census).
6. Optional, cosmetic: LSPDFR's entry/exit screen fades
   (1000/2000 in, 2000/2000 out). His call, not required
   for the framing fix.
