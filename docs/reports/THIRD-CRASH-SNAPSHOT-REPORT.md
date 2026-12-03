# Third Render-Thread Crash — Snapshot Report

**Build:** `2aab6932` — 1,241,088 B, SHA-256
`2aab69329ad308e85ef1236db5bce3904bc1e4319201c125a0a0af3b87c7fe54`,
ModuleId `6a308974c71306523b2c831c76cdf3996216d4b2`
**Base:** `7adccec6` (reproduced byte-for-byte before editing)
**Date:** 2026-11-15
**Source ZIP:** `lspdnx-src-2aab6932.zip`
(SHA-256 `62c8dde3062d236959852978d1e568669691f135c5fe9965bc552cffe8d09ff4`,
75 entries, edited files verified byte-identical to the tree)

**⚠ SIZE COLLISION — verify by SHA-256, not size:** this build is
1,241,088 B, the same size as the base `7adccec6` and as `65070a5c`.
Do not boot by size; check the hash.

**One-line verdict: neither the crashing drawable nor the scene-entity
removal is convicted in this build. What is built is the instrumentation
that names both on the next session — a split dead-vs-deleted census and
a per-tick entity watch — plus a forensic narrowing of the drawable to a
single draw-list slot. No guessed fix is shipped and no drawable was
removed.**

## Files changed (2)

| File | Change |
|---|---|
| `src/callouts.h` | +8 lines: `int32_t entWatch[6]` on `CalloutScene` (after `phaseBand`), the entity watch's last-known state per scene entity (slots 0–3 = peds, 4–5 = vehs; 0 unseen, 1 alive, 2 dead, 3 gone). Cleared by the funnel's struct reset (`s = CalloutScene{}` in `CalloutAccept`), like every other scene field. |
| `src/callouts.cpp` | +129/−8 lines: (a) split census + `cardLive` in `CalloutDrawablesSnapshot`; (b) new `CalloutEntityWatch` (after `CalloutPhaseStamp`); (c) one call site in `CalloutSceneTick500`. |

No other file changed. Verified by diffing the whole tree against the
base source ZIP `lspdnx-src-7adccec6.zip` — exactly these two files
differ.

## Three-log comparison — identical, confirmed from crash 3's log

Read directly from
`01794767969_0100b00b51230000_55_5k06.log` (the faulting thread's
register block) and compared against crashes 1 and 2:

| Field | Crash 1 (Hostage, 42 m) | Crash 2 (TSB3, at latch) | Crash 3 (Hostage, 117 m) |
|---|---|---|---|
| Result | 0x4A8 (2168-0002) | 0x4A8 (2168-0002) | 0x4A8 (2168-0002) |
| Type | Data Abort | Data Abort | Data Abort |
| Fault address | 0 | 0 | 0 |
| Faulting address | 0x11d | 0x11d | 0x11d |
| Thread | [RAGE] RenderThread | [RAGE] RenderThread | [RAGE] RenderThread |
| PC | game+0x22e9be4 | game+0x22e9be4 | game+0x22e9be4 |
| LR | game+0x2316e74 | game+0x2316e74 | game+0x2316e74 |
| X[01] | 2 | 2 | 2 |
| X[02] | 2 | 2 | 2 |
| X[03] | 1 | 1 | 1 |
| X[08] | 1 | 1 | 1 |
| X[10] | 0 | 0 | 0 |
| X[11] | game+0x2316f28 | game+0x2316f28 | game+0x2316f28 |
| X[28] == X[00] | yes | yes | yes (0x1ccded4170) |

Same PC, same LR, same registers in all three. One fault, three
occurrences. No `stall.txt` in any session — sudden death, not a stall.

The faulting address 0x11d is exact: the faulting instruction is
`ldr w8, [x3, #284]` at game+0x22e9be4, and 1 + 284 = 0x11d. The
pointer argument held the value 1, not NULL.

## The drawable — narrowed, NOT convicted

### What the disassembly now proves

The faulting function at game+0x22e9bd0 is a draw-list slot-update,
fully decoded from `elf_main.elf`:

- `(container, w1, w2, x3)` — slot must be ≤ 63; a byte flag at
  `[container, #177]` must be set, else it returns.
- It reads a magic at `[x3, #284]` and compares it to `0x4E564E54`
  ("NVNT"); on mismatch it NULLs x3 and increments a global
  counter (a wrong-type guard). The read itself faults when x3 is
  a small integer, because the read precedes the comparison.
- It maps `w1` to a class via a jump table (w1=2 → class 1, w1=4 →
  class 5, w1=8 → class 2; others → class 0), then caches a
  (handle, pointer, kind) triple in a 5-class × 64-slot registry:
  handles at `[container + class*128 + slot*2 + 1308]` (read) /
  `+2616` (write), pointers at `[container + class*512 + slot*8 +
  4832]`, kind bytes at `[container + class*64 + slot + 2844]`,
  dirty flag at `[container, #3228]`.
- The handle comes from `[x3, #288]` (or 0xFFFF when x3 is NULL);
  the kind from `[x3, #32]` (2/3 → 3, 6 → 4, else 3; 0 when x3
  is NULL).

The caller `FUN_7102316040` iterates a draw list of 72-byte items
(type byte at offset 0, must be 6..24; slot index at offset +52),
dispatching on the type via a jump table. The faulting call site
is at game+0x2316e70, reached only from item **type 15 or 23**
(the only types routing to the array-object case at
0x7102316c30 → 0x7102316d00 → 0x7102316e70). At that site:

- The object comes from a global pointer table
  (`0x7103c2b6f8 + slot*8`, slot = w26 = 2 in all three crashes).
- The object's getter at **vtable +0xb0** is called
  (game+0x2316d74); its return value is moved into x3
  (game+0x2316d7c).
- **x3 is preserved untouched from the getter to the slot-update**
  (no x3 write on the path 0x7102316d7c → 0x7102316e70 — verified
  instruction by instruction). So **x3 = the getter's return
  value, and the getter returned 1.**
- The slot-update is then called with
  `(x28, w1=2, w2=2, x3=1)` — class 1, slot 2, pointer 1 — and
  faults reading `[1+284]`.
- The crash registers confirm the site exactly: X[01]=2 (w1),
  X[02]=2 (w2/slot), X[03]=1 (x3), X[28]==X[00] (x0 = x28, set
  at 0x7102316e60), LR = game+0x2316e74 (the return address after
  the `blr` at 0x7102316e70).

### What remains open

The live drawable set at crash 3's last stamp is named, but **which
entry carries the 1 is not convicted**:

- Blip 13303871, sprite 58, colour 1 (red), route on, alive.
- Live dispatch box on (title + line on, no menu).
- Feed card 20,150 ms old — **past the 17.5 s card lifetime**, so
  the card had already expired ~2.65 s before the crash.

The getter's object class is the missing link, and it is **not**
identified in this pass: the address `0x71022cb9f0` cited in the
previous build's forensics as the object's vtable is a **code
address** (inside the R-X LOAD segment), not a vtable — the
"sanity-check against 0x71022cb9f0" claim is withdrawn as
unverified; no such comparison appears in the case code
(0x7102316d00–0x2316d7c) as disassembled here. Identifying the
getter's class from the binary alone is not done.

### What this build does about the drawable

No drawable was removed and no fix was guessed. The build adds the
discriminator the next session needs:

- **`cardLive=` in the snapshot** — 1 while the offer card is
  inside its pinned 17.5 s display window, 0 once it has expired.
  Crash 3's card was expired (cardAge 20150). If the next crash
  also shows an expired card, that strengthens the card leg; if a
  crash lands with `cardLive=1`, the card leg is refuted.
- **The entity watch** (below) tests the other live hypothesis:
  if the scene entities vanish shortly before the crash, the
  deleted-entity → stale-draw-entry leg is supported; if they are
  all alive at the crash, that leg is dead and the drawable is one
  of the blip / live box / expired card.
- The snapshot's live set (blip, box, menu, title, line, cardAge,
  cardLive, split census) is unchanged in coverage and rides every
  band stamp and the arrive latch as before.

## The peds=0/3 question — answered in code; the 65070a5c fix is refuted

### What the census counts

The old snapshot printed `peds=<alive>/<stored>` and
`vehs=<existing>`. That conflated dead and deleted: `alive=0`
meant each handle either didn't exist or was dead, and the
snapshot could not distinguish them.

`DOES_ENTITY_EXIST` is a **GUID-validity check**
(`fwScriptGuid::IsType<fwEntity>` + `CTheScripts::Frack2()` in
`game/script/commands_entity.cpp:373`) — **not** a streaming
check. A streamed-out entity still resolves, so a handle that
fails it is deleted (unregistered), not merely unloaded.

The new split census prints:

- `peds=<alive>/<dead>/<gone>/<stored>` — alive = exists and not
  dead; dead = exists and dead; gone = a handle is stored but the
  GUID no longer resolves (deleted); stored = handles registered.
  Crash 3's state reads `peds=0/0/3/3`: **0 alive, 0 dead,
  3 gone, 3 stored — all three peds deleted, none merely dead.**
- `vehs=<exist>/<stored>` — crash 3 reads `vehs=0/1`: the one
  stored vehicle is gone. A wrecked vehicle still passes
  `DOES_ENTITY_EXIST`, so `vehs=0` means the vehicle was deleted
  (or never created — but creation is evidenced: no
  `callout create fail` line in that session's stations, and the
  built line shows 3/3).

### The mission-entity fix from 65070a5c did NOT hold — in mechanism

The 65070a5c diagnosis was "the scene peds were never mission
entities, so the population system deleted them", and the fix was
`SET_ENTITY_AS_MISSION_ENTITY(handle, true, true)` at creation.
**That diagnosis is refuted from the game source, and the fix was
a no-op:**

- `CommandCreatePed` (`game/script/commands_ped.cpp:236`) creates
  the ped and calls `CTheScripts::RegisterEntity`, which runs
  `CScriptEntityExtension::OnRegistration(newObject=true)` →
  `SetupMissionState()` →
  `CDynamicEntity::SetupMissionState()`
  (`game/scene/DynamicEntity.cpp:1478`), which does
  `PopTypeSet(POPTYPE_MISSION)`. **A script-created ped IS
  `POPTYPE_MISSION` from birth.** The same holds for
  `CREATE_VEHICLE`.
- `CommandSetEntityAsMissionEntity`
  (`game/script/commands_entity.cpp:4095`) never calls
  `PopTypeSet` itself — it calls `RegisterEntity`, whose body is
  skipped when the entity already has a `CScriptEntityExtension`
  (the `scriptVerifyf(!GetExtension...)` guard). So re-marking a
  `CREATE_PED` ped is a **silent no-op in single-player**,
  harmless because the ped is already mission.
- `CPed::CanBeDeleted` (`game/Peds/Ped.cpp:22482-22503`) returns
  FALSE for a mission ped, and every population deletion caller
  found consults it (`pedpopulation.cpp`, `Population.cpp`,
  `cargen.cpp`, `Vehicle.cpp:5989` `CanBeDeletedSpecial`, which
  also protects a vehicle carrying mission peds). The mod's own
  tick contains no `DELETE_PED`/`DELETE_ENTITY` pre-arrival
  (only `DELETE_VEHICLE` for tow/service vehicles and
  `DELETE_OBJECT` for props).

So the entities were already mission entities before the fix, yet
they are still gone by 117 m (0/3, vehs 0) — **the remover is NOT
the population cleanup, and the 65070a5c fix changed nothing about
the entities' protection.** The removal mechanism is not convicted
from the source in this pass. The remaining explanations are (a)
the peds are dead (refuted for crash 3 by the split census: 0
dead, 3 gone — but the census is a single stamp, and the watch
below is what proves it per-entity), or (b) a deletion path that
does not consult `CanBeDeleted` (reuse-pool timeout,
streaming/culling, script-handler cleanup — searched, not
convicted; the reuse pool's 15-frame timeout destroys peds only
once they are already in the pool, and no path putting a mission
ped in the pool was found).

The Hostage sheet itself does not kill them: beat 0 is the
held-hostage tableau (sync interlock idle loops, stand-still,
hands-up); no weapon is issued in the beats, and the choreo had
not started at band 2 (no choreo lines in the third session's
stations).

### What is built instead of a guessed fix

No fix for the removal is shipped — there is no convicted
mechanism to fix, and re-marking the entities every tick or
teleporting them would be a blind patch. What is built is the
**entity watch** (`CalloutEntityWatch`, `src/callouts.cpp`),
which names the removal on the next session:

- Runs every 500 ms tick, after the build gate (so only once the
  build has landed) and ahead of every stage fork (choreo, chase,
  arrival) — it covers the whole live scene, pre- and
  post-arrival.
- For each of the 6 scene-entity slots (peds 0–3, vehs 4–5) it
  records the last-known state (0 unseen, 1 alive, 2 dead,
  3 gone). On a transition it logs one-shot, to the callout ring
  **and** to `callout-phase.txt` (which survives a crash that
  never saves `stations.txt`):
  `callout entity lost '<name>' #<i> ped|veh <from>-><to> dist=<m>`
  plus the split census on the phase stamp.
- A first-sight alive is silent (the watch arming itself). A loss
  already present at the first post-build tick is logged as
  `unseen->dead|gone`, so the build window is not a blind spot.
- Read-only: it queries handles and logs; it never modifies game
  state. Cost is ≤10 native queries per 500 ms tick, plus one
  `GET_ENTITY_COORDS` only on a transition.

On the next session the watch answers, per entity: **dead or
deleted, and at what timer and distance.** That is the evidence
the removal mechanism needs.

## What did NOT change (stated)

- The crashing drawable was **not** removed, disabled, or worked
  around in any form. The live dispatch box, the scene blip, the
  route, and the feed card all draw exactly as before.
- The manager-spawn logging, the abandon arming, the A/B box
  lift, the red-dot blip, the 5-tone cycle, the L3 hold, the
  locker, the welcome screen, the heartbeat/watchdog
  instrumentation, the pullover en-route block, and the v0.9.5
  badge are untouched.
- No gameplay behaviour changed anywhere: the watch and the
  census split only read handles and write log lines. No native
  call, task, state machine, or menu path was altered.
- The `SET_ENTITY_AS_MISSION_ENTITY` calls from `65070a5c` are
  left in place (harmless no-ops); removing them is a separate
  cleanup, not done here.
- The Binco street snap (`CalloutSnapVehSpot`) and the arrive
  re-park are untouched.

## Gates

- Base `7adccec6` reproduced byte-for-byte before editing
  (clean `./build.sh`: 1,241,088 B,
  SHA-256 `7adccec6…`, ModuleId `a3086477…`).
- Fingerprint audit 5/5, signature audit PASS, post-checks PASS.
- Clean == incremental byte-identical (both
  SHA-256 `2aab6932…`).
- Self-test census **129** held (Check 9, Check1 10, Check2 110).
- Host suite **182/0** (nothing removed or weakened).
- Exactly 2 files changed vs the base source ZIP
  (`src/callouts.cpp`, `src/callouts.h`).

## Hardware rows (StarkillerVv)

Boot `lspdnx-2aab6932.nro` (verify SHA-256
`2aab69329ad308e85ef1236db5bce3904bc1e4319201c125a0a0af3b87c7fe54` —
same size as the last two builds, so check the hash, not the size).

1. Manager-start Hostage Situation, drive to it. No crash is the
   first row; peds alive at arrival is the second.
2. On the drive, watch `stations.txt` (`Callout events:` section)
   and `callout-phase.txt` for `callout entity lost` lines. Each
   one names the ped/vehicle, whether it went dead or gone, and
   the distance. Send both files either way.
3. At each band stamp the snapshot now reads
   `peds=<alive>/<dead>/<gone>/<stored> vehs=<exist>/<stored>`
   and `cardLive=1|0`. A clean run reads `peds=3/0/0/3 vehs=1/1`.
4. If it crashes again, send the new Atmosphere log +
   `callout-phase.txt` + `stations.txt` + `heartbeat.txt` +
   `watchdog.txt`. The phase file's last line now carries the
   entity loss (if any) and the split census at the crash, so the
   next report can say dead vs deleted and whether the card had
   expired.
