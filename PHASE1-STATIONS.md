# Phase 1 — Station access expansion: Sandy + Paleto sheriff, MRPD doors

StarkillerVv, 2026-10-17: "also load Paleto and Sandy sheriff at the
same time" — the two sheriff offices join the MRPD heist interior in
the same station-access pass, plus a door bonus at MRPD.

**Consolidation (later the same day):** the sheriff offices'
hardcoded door unlocks were REMOVED at StarkillerVv's direction —
door state at Sandy and Paleto is the DoorLock subsystem's job now,
under its default-unlocked policy (see PHASE1-DOORPOLICY.md). The
stations keep everything else below: cap-IPL removal, the interior
IPL fallback chain, and the pin/activate/un-disable/un-cap sequence.
The MRPD lobby-door unlocks stay.

Recipe source:
his own OAI source, `openallinteriorsnx/source/oai/interiors.sc`
(`OAI_SandySheriffOffice` / `OAI_PaletoSheriffOffice` /
`OAI_PoliceStationRooms`), reimplemented in the plugin's idiom in
`src/main.cpp` (new "station access" section, `StationAccessTick()`
called from `Run()` right after `MrpdIplTick()`). Not a
transliteration: OAI re-runs its procs every frame in range with an
unload branch when the player leaves; LSPDNX triggers once per
session per station and keeps the station open — **no unload /
re-cap / re-lock branches exist**.

All station work rides on the existing boot step: `ON_ENTER_MP` runs
before any station request, so the MP changeset these interiors live
in is already mounted (that is what made the MRPD heist IPL possible).

## Per-station recipe as implemented

Trigger for all three: player within 300 m (3D, OAI's VDIST radius)
of the trigger point, once per session. A sheriff station then walks
a state machine (idle → opening → open, or incomplete after 60 s —
"incomplete" only stops trying; nothing is unloaded).

### Sandy Shores Sheriff — trigger (1856, 3684, 35)

1. `REMOVE_IPL("sheriff_cap")`
2. `REQUEST_IPL` fallback chain (below): primary
   `lr_cs4_10_interior_v_sheriff_milo`, then
   `lr_cs4_10_interior_v_sheriff_milo_`, then OAI's alias `v_sheriff`.
3. Interior at (1853, 3688, 35): once `GET_INTERIOR_AT_COORDS` is
   valid and the instance is disabled or capped —
   `PIN_INTERIOR_IN_MEMORY`, `SET_INTERIOR_ACTIVE(true)`,
   `DISABLE_INTERIOR(false)` if disabled, `CAP_INTERIOR(false)` if
   capped (OAI's exact sequence and condition).
4. ~~Door unlock: `DOOR_SYSTEM_SET_DOOR_STATE(1344911780, …)`~~ —
   REMOVED in the consolidation (see the note at the top); the
   office door is DoorLock's job.

### Paleto Bay Sheriff — trigger (-445, 6017, 32)

1. `REMOVE_IPL("cs1_16_sheriff_cap")`
2. `REQUEST_IPL` chain: primary `hei_cs1_16_interior_v_sheriff2_milo`,
   then `hei_cs1_16_interior_v_sheriff2_milo_`, then OAI's alias
   `v_sheriff2`.
3. Interior at (-447, 6013.5, 32.3): same sequence as Sandy.
4. ~~Door unlocks: `DOOR_SYSTEM_SET_DOOR_STATE(1815504139, …)` and
   `(-588495243, …)`~~ — REMOVED in the consolidation, same as
   Sandy; both office doors are DoorLock's job.

### MRPD door bonus — trigger (447, -980, 31)

Replicates `OAI_PoliceStationRooms`: two unstreamed lobby doors
unlocked by model + coords via
`SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE(model, pos, false, 0, 0, 0)`
(bLockState false = unlock; the native the OAI helper
`OAI_SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE` wraps, by-hash
0x82ef7f252a48dc41 in `oai/natives.sc`):

- model -1320876379 at (446.5728, -980.0104, 30.8393)
- model 749848321 at (453.0793, -983.1894, 30.83926)

Applied on entering the radius and re-applied every 1 s while the
player stays in range (the native records the state for doors that
have not streamed yet); it settles when the player leaves. No
re-lock, ever.

**DoorLock sole-authority amendment (2026-10-20, AUDIT-G F-G3 /
register G-F3):** the re-assertion above no longer applies to a
lobby door DoorLock has claimed. `ApplyMrpdDoors` queries the new
DoorLock-section helper `DoorLockClaimed(model, x, y, z)` —
DoorLock's own session-table key (model + coords rounded to 0.1,
via `FindDoorEntry`) — for each of the two doors and skips its
unlock write for any claimed door, locked or unlocked: DoorLock's
enforcement owns that door's recorded state from then on, so a
player's DoorLock lock at MRPD is never fought by this pass.
Doors DoorLock has never claimed keep the unlock assertion
exactly as above, so an untouched lobby door stays unlocked.
Cadence (1 s), radius (300 m) and the door set are unchanged.
Build `56aa7de0…` (2026-10-20). Retest: lock a lobby door via
DoorLock inside the station — it stays locked; unlock it — it
stays unlocked; untouched lobby doors still passable.

### MRPD IPL name-form fallback (consistency)

The existing heist IPL got the same self-healing pattern: primary
`hei_dt1_19_interior_0_heist_police_dlc_milo`; if it has not
activated ~5 s after the request, the trailing-underscore form
`hei_dt1_19_interior_0_heist_police_dlc_milo_` is also requested
(one-shot). Form tracking records which name the streamer accepted;
the fallback never fires when the primary is already active, and the
near-station keep-alive re-request now keys on "neither form active"
so the two forms can't fight.

## Name-form fallback logic (sheriff stations)

Port precedent is mixed on which form the streamer wants, so the
chain is self-healing: request form A; every ~5 s, while no form has
reported `IS_IPL_ACTIVE` and the interior instance has not appeared,
request the next form (B at +5 s, C at +10 s). First form to report
active wins and is recorded. If the active check never fires but the
interior instance is valid and open at the office coords (it cannot
exist there without its IPL streamed in), that is accepted as the
activation evidence once all forms were tried. Which form activated
is logged per station (see below).

## Natives: verified, guarded, skipped

Every native was checked in Bap's `include/natives.h` before use,
and every call is additionally behind a one-time `nativeIsAvailable`
probe (`ProbeStationNatives()`), so a native the runtime does not
register skips its step silently and is counted in the log instead
of breaking the tick. **None had to be skipped at the source level —
all 12 are in the SDK:** (the consolidation also dropped this
section's `DOOR_SYSTEM_SET_DOOR_STATE` probe and call sites — the
sheriff doors it used to unlock belong to DoorLock now.)

| Native | SDK namespace | Hash | Note |
|---|---|---|---|
| REQUEST_IPL | STREAMING | 0x13a763a67ba2a95b | already used by MRPD code |
| REMOVE_IPL | STREAMING | 0x9d2accf306f3a0c5 | |
| IS_IPL_ACTIVE | STREAMING | 0x8dd54478cfa35f08 | already used by MRPD code |
| GET_INTERIOR_AT_COORDS | INTERIORS | 0xa0f62c1038208492 | namespace is plural: `INTERIORS::` |
| IS_VALID_INTERIOR | INTERIORS | 0xbcc73b466e2b2350 | |
| IS_INTERIOR_DISABLED | INTERIORS | 0xb45cdd8a96e17099 | |
| IS_INTERIOR_CAPPED | INTERIORS | 0xa7e703fa558cb0a2 | |
| PIN_INTERIOR_IN_MEMORY | INTERIORS | 0x62eb051f5ed6dd41 | |
| SET_INTERIOR_ACTIVE | STREAMING | 0x28a0a1eb9d59910d | **present in the C++ SDK** despite being absent from the SanScript-era headers (its hash matches OAI's by-hash redeclaration exactly) |
| DISABLE_INTERIOR | INTERIORS | 0x219e451df8882834 | |
| CAP_INTERIOR | INTERIORS | 0x1bca778ece172164 | |
| SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE | OBJECT | 0x82ef7f252a48dc41 | hash matches OAI's `oai/natives.sc` declaration exactly; the MRPD lobby doors only |

SDK gotcha handled: this SDK's `Vector3` has interleaved padding
fields (`{x, _padX, y, _padY, z, _padZ}`), so coordinates are built
by member assignment (`MakeVec`), never aggregate literals.

## Where the log lives

`stations.txt` in the plugin settings folder (same folder as
`selftest.txt`), rewritten from state on every station event. It
cannot be a section of `selftest.txt`: that file is written once at
boot, before any station has been visited, so no station outcome can
exist at write time. Sample shape:

```
LSPDNX station access (phase 1)
MRPD ipl: primary active
Sandy Shores Sheriff: stage=open form=lr_cs4_10_interior_v_sheriff_milo interior=opened
Paleto Bay Sheriff: stage=idle form=none interior=pending
MRPD lobby doors: unlocked
```

(The sheriff lines carried a `doors=` segment until the
consolidation; it is gone with the unlocks it reported.)

If the runtime ever fails to register one of the guarded natives,
the file gains a `natives unavailable:` line naming them, and the
affected station lines show `skipped` / `skippedCalls=`.

## Build

- Current: `build/lspdnx.nro` — **73,728 B**, SHA256
  `a48bb2973fd14f24be3771e5ed8ca0e0fbe5c8ae46d26b9e656fedd78eb7d9a3`,
  ModuleId `5f94e875ecb5e7439d6de30876167c845f97a4b3`
  (auto-stamped by build.sh, verified non-zero on disk), post-checks
  **PASS**. This build also carries the door-policy consolidation
  and the station map blips — see PHASE1-DOORPOLICY.md.
- The stations build itself was 61,440 B / SHA256 `3aca2e0e…` /
  ModuleId `9f73cc4a…`; BSS was 4,096 B and the image is far under
  the 2 MiB published plugin cap. All seven IPL name strings (both
  sheriff chains, both MRPD forms) were verified present in the
  binary.
- Previous build was 53,248 B / SHA256 `03078c55…` (MP-IPL fix).

## Retest (hardware)

1. **Boot** — one MP transition as before; grab
   `switch/gtav-scripthook/settings/stations.txt` at the end and
   check the per-station lines against what you saw.
2. **Sandy Shores** — drive to the sheriff office (Alhambra Dr). The
   office interior should be open: walk in through the front and
   check the back rooms. (The office door is no longer unlocked by
   this pass — aim at it and DoorLock owns it; see
   PHASE1-DOORPOLICY.md.) stations.txt should read
   `Sandy Shores Sheriff: stage=open` with a `form=` naming the
   accepted IPL form.
3. **Paleto Bay** — same at the Paleto sheriff office: interior
   walk-in, both office doors via DoorLock. stations.txt:
   `Paleto Bay Sheriff: stage=open`.
4. **MRPD full walk** — heist interior as before (locker room /
   cells / back rooms), plus the two lobby doors from
   OAI_PoliceStationRooms: the doors at the lobby positions
   (446.57, -980.01) and (453.08, -983.19) should swing instead of
   sitting locked. stations.txt: `MRPD ipl: primary active` (or
   `underscore active` — that is the fallback working as designed)
   and `MRPD lobby doors: unlocked`.
5. Leave and come back: everything stays open (no re-cap), and no
   station re-triggers (stage stays `open`).
