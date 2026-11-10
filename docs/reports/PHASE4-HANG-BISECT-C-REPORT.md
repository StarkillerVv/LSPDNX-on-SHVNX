# PHASE 4 HANG — BISECT C REPORT (boot sequencing: heavy load held until the MRPD interior is active)

**Status: BUILT — diagnostic only, joins no stack. Awaiting one hardware boot.**

## Candidate

- **SHA-256: `5ce3e2d9d3be339c4e346cb9ce3832251bee768cd3883dc964fe1d8e57736962`**
- ModuleId `262884fe45a76ee7b5503d9c0e6e518a8dec3572`
- File: `lspdnx-5ce3e2d9.nro` (hash re-verified on disk after copying)
- ⚠ **SIZE COLLISION: 1,114,112 B — the same size as `e9838608`,
  `6be8ac43`, bisect A `57fd04ce` AND bisect B `86e42630`.** Five
  builds now share this size. SHA-256 is the only distinguisher —
  verify it after copying to the card, or the test is void.

## Why this build exists

StarkillerVv's direction (2026-11-07 17:54): *"Once the mrpd interior
is active then maybe continue the heavy load?"*

Every bisect so far varied **what** runs at boot; none varied the
**order**. On the hanging builds the plugin does three heavy things
inside the game's MP transition window, starting on frame 1:
`DLC::ON_ENTER_MP` fires (MrpdIplTick), the boot self-test starts
(`SelfTest::Step`, much heavier in Phase 4 — corpus + compose, census
211 vs 181), and the DLS memory scan starts (`DlsMemTick`, 731
regions). Diagnostic #2 proved the plugin finishes all of it while
the game never finishes the transition. This bisect reorders the
boot: fire the MP load first, let the game finish its transition
undisturbed, and only then run the heavy load. Bisect A's and B's
switches are **not** in this build — the full runtime and the full
self-test are on; they just start later.

## Baseline

The tree stood at bisect B (6be8ac43 + the `selftest.cpp` stub). All
63 snapshot files were restored from `lspdnx-src-6be8ac43.zip` and
the tree verified **byte-identical to the 6be8ac43 snapshot** before
the change was applied (the only differing file was
`src/selftest.cpp`, restored). Bisect C therefore differs from
`6be8ac43` by exactly the boot gate below: `src/core.cpp` (+49/−3)
and `src/core.h` (+6). No bisect A/B switch is present in tree or
binary.

## The change — the boot gate (src/core.cpp)

One bool, `g_bootGateOpen` (core.cpp:1830), computed once per frame
in `Run()` immediately after `MrpdIplTick()` runs (core.cpp:2014), so
the IPL state it reads is the current frame's. While the gate is
closed, exactly two calls are held:

- `DlsMemTick()` (core.cpp:2048) — the DLS memory scan does not start;
- `if (test.stage < 4) test.Step()` (core.cpp:2092) — the boot
  self-test does not advance.

**Everything else runs exactly as in 6be8ac43**: `MrpdIplTick` from
the first frame (ON_ENTER_MP fires immediately, IPL requests and
form tracking proceed), `DlsTick`, all subsystem ticks, input, menus.
One consequence by construction: the welcome screen keys off
`test.stage >= 4`, so it appears after the gate opens instead of
before — it is not separately gated, it simply follows the test.

### Settle condition (exact)

The gate opens the first frame all three terms hold:

1. `g_mrpdIplRequested` — MrpdIplTick has issued `REQUEST_IPL` for
   the MRPD name;
2. `g_mrpdIplForm != 0` — the streamer has a name form **ACTIVE**
   (`1` = primary, `2` = trailing-underscore). This is MrpdIplTick's
   distinct "MRPD interior active" state, and it is reachable only
   after `ON_ENTER_MP` ran (without the MP changeset the heist IPL is
   not in the streamer's world at all) and only on a tick where the
   player exists;
3. `PlayerReady(ped)` is true on that same frame — the player is
   back in the world.

### Fallback (frame-counted, disclosed)

If the settle condition is not met, a frame counter
(`g_bootGateFrames`, incremented once per loop frame while the gate
is closed) releases the gate unconditionally at
**5,400,000 frames** (`kBootGateFallbackFrames`, core.cpp:1832) and
logs one line — `gate released by fallback` — to the station ring,
flushed to stations.txt immediately. The game timer cannot measure
this (diagnostic #2: it reads 0/frozen for the whole transition), so
the budget is frames: 5,400,000 is 90 s at a nominal 60 fps; at the
fastest free-run rate diagnostic #2 observed (~69,000 frames/s) it
is ~78 s. Either way it lands long after a healthy ~10 s transition
(≤ ~0.7M frames even free-running), and it guarantees the gate can
never leave the mod sitting dead — test and scan always start
eventually.

### Why src/core.h changed (+6 lines)

The gate reads duty.cpp's IPL state (`g_mrpdIplRequested`,
`g_mrpdIplForm`), which had no extern declarations. Two externs were
added beside the existing `g_mrpdMpRan` / `g_mrpdMpEntered`
declarations (same pattern). Nothing else in core.h changed, and no
other file was touched.

## Gates

- Incremental (`build-inc.sh`) and clean (`build.sh`) builds
  **byte-identical** (`cmp` direct) — both `5ce3e2d9…`.
- Fingerprint audit **5/5** + signature audit **PASS** + post-checks
  **PASS** on both runs.
- Manifest vs the 6be8ac43 snapshot: only `src/core.cpp` and
  `src/core.h` differ (above).
- Census **211 unchanged** (Check 9 + Check1 10 + Check2 192 — the
  self-test itself is untouched; it only starts later).
- Tests NRO `.campaign/lspdnx-drawsoff-cr03.nro` preserved at
  `82d2bda5f719…`. `TASK_ARREST_PED` 0 in source and binary. The
  fallback line `gate released by fallback` is present in the built
  NRO (strings-verified).

## How to read the boot

| Result | Meaning |
|---|---|
| **BOOTS** ("Entering Online" completes) | Boot order / transition starvation is convicted: on frame 1 the Phase 4 boot load (self-test + scan) competes with the game's transition and the game loses. Fix direction: make this sequencing permanent in the real candidate — MP load first, heavy load after the interior is active. |
| **STILL HANGS** (60 s on "Entering Online") | Sequencing is cleared: the transition fails even with the heavy load held out of its window (and the fallback will have released the gate in the void — check stations.txt for `gate released by fallback`). The remaining zone is the `DlsResolve` file reads / boot side. |

## The run (simple words)

1. Copy `lspdnx-5ce3e2d9.nro` to the card and **check the SHA-256
   starts `5ce3e2d9`** — it is the same size as four other builds.
2. Load it manually from the MG menu, the same way as the other
   boots.
3. "Entering Online" should complete as usual. **When you are back
   in the world, give it a few seconds** — only then do the
   self-test and the DLS scan start (that delay is the change
   working, not a new fault). If it boots, send selftest.txt +
   stations.txt if handy.
4. If it is still on "Entering Online" at 60 seconds, kill the game
   and send **stations.txt zipped** — the gate/fallback lines in it
   say whether the settle ever landed.

## Deliverables

- `~/workspace/lspdnx-5ce3e2d9.nro` — the candidate (above).
- `~/workspace/lspdnx-src-5ce3e2d9.zip` — source ZIP, 67 entries,
  same recipe as the baseline ZIP, integrity PASS, contents verified
  == tree. SHA-256
  `4b601a5d1e27ddfafd748a805ffb6fa188ad9c5120561b08bf74462ed9803a01`.
- This report, identical copies at `docs/PHASE4-HANG-BISECT-C-REPORT.md`
  and the workspace root.

Hardware NOT TESTED — this build exists to be booted once, for the
boots/hangs verdict.
