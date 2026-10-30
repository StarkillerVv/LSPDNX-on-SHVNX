# Phase 1 — MRPD IPL fix: enter the MP map mode first

## Problem

The MRPD heist interior IPL (`hei_dt1_19_interior_0_heist_police_dlc_milo`)
never loaded on hardware. As StarkillerVv suspected, `hei_*` IPLs live in
the **MP changeset**, which single player never mounts — `REQUEST_IPL`
alone cannot stream content that is not in the SP world. There is no
bypass on this port; the script mods (mpld/oai) hit the same wall and
solved it the same way this build now does, from inside the plugin.

## Change (`src/main.cpp` only)

The MRPD IPL section (moved above the self-test so the report can read
its state) now runs a one-time MP-maps step before the first IPL request,
inside `MrpdIplTick()`:

1. On the first tick where the player ped exists, if the step has not
   been attempted this session:
   - Check availability with `nativeIsAvailable(0xfa1496e29f396739)`.
   - If available, call **`DLC::ON_ENTER_MP()`** — Bap's wrapper in
     `include/natives.h` for the exact hash dev_ng's `commands_dlc.sch`
     declares (`NATIVE PROC ON_ENTER_MP() = "0xfa1496e29f396739"`).
     Record `g_mrpdMpRan = (getNativeCallStatus() == NativeCall_Ok)`.
   - Set the session flag and return — the first `REQUEST_IPL` only
     fires on a later tick, never before the MP step has run.
2. If the native is unavailable, the step is skipped gracefully and the
   IPL request is still attempted on the next tick.
3. Everything after is unchanged: request the IPL once, re-request it if
   `IS_IPL_ACTIVE` goes false within 300 m of the Downtown Police
   Station, never `REMOVE_IPL`.

No other behavior changed (duty, menu, snapshot, API, persistence
untouched).

Self-test: `selftest.txt` gains one line after the boot-duty line —
`PHASE1 mp maps: ON_ENTER_MP ran` (or `not run` if the native was
unavailable / the call failed).

Verified in the built ELF: the hash `0xfa1496e29f396739` is materialized
twice in `MrpdIplTick` (availability check + the inlined wrapper call).

## Expected on-console signature

Shortly after loading into SP, the game performs its **MP transition:
roughly a 10 s freeze, camera/player locked, rotating loading circle
bottom-right, a brief "entering online" notice** — then control returns.
That freeze is the healthy signature of `ON_ENTER_MP` (the same one the
original scripts produced), not a hang. It happens exactly once per session.
The heist interior streams in afterwards.

## Build

- `build/lspdnx.nro` — **53,248 B**
- SHA256 `03078c55d4db4c317e4403dc51864f39d6aa76ca93a15b909982e080ded551d8`
- ModuleId `822948e67f7dcc5f2a4621f23da763f529c2b8d8` (auto-stamped,
  verified non-zero on disk)
- Post-checks: **PASS**

## Retest

1. Install the new `lspdnx.nro`, boot the game, load into Story Mode.
2. **Wait out the one-time MP transition** (~10 s freeze with the
   loading circle and "entering online" notice). Control returns on its
   own — do not restart during it.
3. Head to Mission Row / Downtown Police Station and go inside.
4. Check the **full heist interior** is present: locker room, cells,
   back rooms — not just the SP lobby shell.
5. Optional: check `switch/gtav-scripthook/settings/lspdnx-selftest.txt`
   shows `PHASE1 mp maps: ON_ENTER_MP ran`.
