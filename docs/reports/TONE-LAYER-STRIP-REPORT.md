# TONE-LAYER STRIP — LSPDNX goes back to game-driven sirens

**Order:** StarkillerVv, 2026-11-09 22:15 — "We will strip the tone layer"
(the script-played takeover "is not reliable", his verdict on the
68973ffb boot the same evening).

**Candidate:** SHA-256 `912947d3606be042e8a22fec918341d86f65c78ffb2d38a364e3927a51725682`
· 1,081,344 B · ModuleId `a4784e4550ee8ebbc488a759be7aff44abcf613c`
⚠ **Size collision:** 1,081,344 B is the same size as `00b9b0e4`,
`942e9a3a` and `560c1005` — the SHA-256 is the only identity. Verify
before copying to SD.
**Supersedes:** `68973ffb`. The tone lineage
`3ae19147 → 114ef1bf → b81ca2e6 → c597a358 → a27d32c2 → d1bfc9c8 → 68973ffb`
is **CLOSED by his order** — no further tone-layer builds.
**Base fidelity:** the untouched tree was clean-built first and
reproduced `68973ffb` byte-for-byte.

## What the siren is now

Game-driven, end to end. The Sapphire pack (subsdk6 module +
patchday6ng DLC) re-voices each car's own siren set, and **the game
plays it** — the same route hardware-proved on 2026-11-09 ("It
works!", policeb fix accepted). LSPDNX governs what it governed
before the tone layer existed:

- **Engagement:** D-pad Left tap = siren on + next DLS stage;
  hold Left = off (Phase 4, unchanged).
- **Stage legs:** per-stage `mute=` / `yield=` pins and the manual
  mute model exactly as in the pre-tone line — `DlsSirenStep` is
  untouched and `DlsSirenTick`'s vehicle write is once again
  exactly `plan.mutedValue`.
- **Mute toggle:** hold D-pad Down flips the stored latent
  (`DlsDleftFireHold`, restored verbatim from the delivered
  `6821b2ed` source — feed lines "Siren muted" / "Siren sound on",
  latent variants when the siren is off). A Down tap does nothing.
- **L3 is 100% the game's again** — nothing in this plugin reads,
  disables or samples control 86. Vanilla behaviour, per the game
  source: tap toggles the siren; holding from the wail drives the
  FAST state, which plays the WARNING (priority) recording while
  held; release returns to the wail; with the siren off, L3 is
  the horn.

## What was removed

Files changed: `src/dls_mem.cpp`, `src/core.cpp`, `src/core.h`
(manifest-verified — nothing else). `dls_mem.cpp`: 6,712 → 5,181
lines.

1. **The takeover (dls_mem.cpp).** `DlsSirenTick`'s forced mute
   (`plan.mutedValue || DlsToneTakeoverOwns(...)`) is deleted —
   the write is `plan.mutedValue` again, byte-identical to the
   `6821b2ed` form. The whole tone engine is out: `DlsToneState` /
   `g_dlsTone`, the three per-car tone tables (default / extended
   / stock-primary), the addressing forms (wave / simple /
   wrapper) with the instant-finish watchdog and the voice-dead
   machinery, and every `DlsTone*` function (`DlsToneTick`,
   `DlsTonePlayCurrent`, `DlsToneStopSound`, `DlsToneStandDown`,
   `DlsToneEngagementReset`, `DlsToneMutedEff`,
   `DlsToneTakeoverOwns`, `DlsToneCycleTap`, `DlsToneHelpShow`, …),
   plus its call sites in `DlsTick`'s runtimes block and the
   vehicle-gone detach path.
2. **The L3 machine (dls_mem.cpp + core.h).**
   `DlsL3State` / `g_dlsL3`, `DlsL3Sample`,
   `DlsL3ServicePending`, `DlsL3TapOff` / `DlsL3TapOn`,
   `DlsL3HoldEngage` / `DlsL3HoldRelease`, `DlsL3Forget` and all
   its call sites (stage tap, hold-off, DLS-off entry, detach,
   attach, duty-start edge), the control-86 disable+sample block
   in `DlsTick`, and the drop-classification L3 half.
   `kCtrlVehHorn` in core.h is removed — grep-verified it had no
   remaining reference.
3. **The Down sound-switch / cycle (dls_mem.cpp).**
   `DlsSoundHoldOff` and `DlsDownTap` are removed. The pre-tone
   semantics are restored from the delivered
   `lspdnx-src-6821b2ed.zip`: `DlsDleftFireHold` (comment +
   function byte-identical to `6821b2ed`), the gated Down
   classifier and the drop classification in their `6821b2ed`
   shapes (byte-identical) — hold = mute toggle, tap = nothing.
4. **NotifyTone (core.cpp + core.h).** The tone feed function,
   its globals and its declaration are removed — the tone
   section was its only user (grep-verified). `NotifyMute`'s
   comment is restored to the `6821b2ed` mute/unmute wording.

**Kept, behaviour-identical:** `DlsSirenStep` and the whole mute
model (latent + per-stage pins), the Phase 4 stage system, the
megaphone subsystem, button icons, and everything else in
`68973ffb`.

**Grep evidence (src/, after the strip):** zero matches for
`DlsTone`, `DlsL3`, `g_dlsTone`, `g_dlsL3`, `DlsDownTap`,
`DlsSoundHoldOff`, `NotifyTone`, `kCtrlVehHorn`,
`PLAY_SOUND_FROM_ENTITY`, `GET_SOUND_ID`, `STOP_SOUND`,
`HAS_SOUND_FINISHED`, `RELEASE_SOUND_ID`. The word "tone" (any
case) no longer appears in `dls_mem.cpp`, `dls.cpp`, `dls.h`,
`dls_mem.h`, `core.cpp` or `core.h` at all.

## Gates

- Fingerprint audit **5/5** · signature audit **PASS** ·
  post-checks **PASS** (both builds)
- Clean build == incremental build **byte-identical**
  (`912947d3…`)
- Host suite **128 passed / 0 failed** (the mute model /
  `DlsSirenStep` coverage is unchanged)
- Self-test census **112 — unchanged** (the removed code carried
  no Check call sites; `dls_mem.cpp` / `core.*` contribute zero)

## Hardware sheet (Sapphire pack in, siren.log LOADED first)

1. Tap D-pad Left → Stage 1 + the Sapphire wail, game-played.
2. Hold L3 from the wail → priority (WARNING) while held;
   release → back to the wail.
3. Tap L3 → siren off; tap again → back on.
4. Siren off, hold L3 → the horn sounds.
5. Hold D-pad Down → "Siren muted" + silence; hold again →
   "Siren sound on".
6. Cycle stages with Left taps → stages advance; a stage
   authored muted (the Stanier's Stage 1) runs lights-only,
   as authored.
7. No second voice anywhere — no script sound under or over
   the game's siren at any point.
8. Bring `selftest.txt` (passed=8 expected) + `stations.txt`.
