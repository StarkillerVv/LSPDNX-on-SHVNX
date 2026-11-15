# DIAGNOSTIC — Transport Freeze Tracing + Cuffed-Kneel Layer Probe

**DIAGNOSTIC — NOT A STACK CANDIDATE.** This build exists to produce evidence for two open defects from StarkillerVv's 2026-11-14 morning run. It does not join the accepted stack on delivery; what it earns is a log (Part A) and a photo verdict (Part B). Nothing in it is a behaviour fix.

- **Candidate:** SHA-256 `c9f2ae3c096873ea3834efdc7a0e90a00eaaf6c805e180a282ce05e3b9d5c12f` · 1,114,112 B · ModuleId `803b5c530ce8e557bca181071d0e1a7c4ba0d8e4`
- **Base:** `fee4328d055d23512c033a1fb4ee6b3188a3295544156037f1433089da82c123` (the yield-removal tip), clean-built from the untouched tree and reproduced **byte-for-byte before any edit**. Badge stays v0.9.4.
- ⚠ **SIZE COLLISION:** 1,114,112 B is now an **eleven-way** collision among delivered NROs (`52fe9d59`, `55b3ad46`, `57fd04ce`, `5ce3e2d9`, `6be8ac43`, `86e42630`, `b67dc0ba`, `e9838608`, `e14a5b1e`, `fee4328d`, this candidate). The SHA-256 is the only identity — verify it before copying to SD.
- **Diff vs the base:** exactly three files — `src/custody.cpp`, `src/custody.h`, `src/dls_mem.cpp`. The other 73 packaged files are byte-identical to the `fee4328d` ZIP.

## Part B hard gate — PASSED (checked before any Part B code was written)

The probe was forbidden from shipping without a verified secondary-task route. Both halves verified:

1. **dev_ng `commands_task.sch` ANIM_FLAG enum:** `AF_UPPERBODY = 16` (:828, "Only plays the upper body part of the animation") and `AF_SECONDARY = 32` (:829, "The task will run in the secondary task slot. This means it can be used as well as a movement task"). `TASK_PLAY_ANIM` itself at :1577, hash `0x49d97b076e3590ac` — the native the tree already probes and uses.
2. **Shipped-game script example (2699 source tree):** `re_prisonerlift.sc:870` and `:874` play **live** (non-commented) `TASK_PLAY_ANIM(NULL, "random@prisoner_lift", "arms_waving", …, -1, AF_SECONDARY|AF_UPPERBODY|AF_LOOPING)` — the exact flag combination over a primary task. `re_arrests.sc:2337` names the same combination (`AF_UPPERBODY|AF_LOOPING|AF_SECONDARY|…`) for an arrest anim (commented there, but it is the game's own arrest script reaching for the same pattern).

Part B therefore ships in this diagnostic, as specified.

## Part A — transport freeze instruments

His run: arrested a bus driver, transport struggled in (reroutes + the escort fallback), loaded him, and was followed to MRPD; at the dropoff back street the unit disappeared (the `kPtxDepart` release cull) and the game froze solid, console alive. Convicted by timing only — the stations ring held ~15 identical DLS "siren state:" lines and the transport machine had logged almost nothing after pickup.

### A.1 — every stage transition is now on record

One setter, `PtxStageSet`, now carries **every live stage write** in the transport machine — **18 call sites**: the tick's own transitions (Load→Enroute, Enroute→Walkup, EscortRet/Reenter→ToDrop ×4, ToDrop→Depart ×2, the validation re-issue →EscortTo), the escort helpers (BeginTo, DirectLoad, Take, CollectionDone ×2), and the funnels (commit in `CustodyTransportRequest`, `CustodyTransportBusFallback`, `CustodyTransportReroute`, and `CustodyTransportReset` — so fail, cancel, depart-release and every other reset path log their `…->idle` landing). Each transition writes one stations line:

```
ptx stage enroute->walkup count=1 drop=1
```

(from-stage -> to-stage, prisoner count and drop index as they stand at the write; a same-value write logs nothing). The boot self-tests' struct pokes keep their raw writes — they save and restore `g_ptx` whole and are not the live machine.

Three explicit lines ride alongside, at the exact steps the freeze hypothesis touches:

- **Delivery, per prisoner** (both the on-arrival delivery and the stuck-twice deliver-in-place): `custody transport-delivered name=<name> seed=<seed>` in the existing CustodyLog idiom, written **before** `CustodyBookRecord` clears the entry — a hang inside delivery leaves the prisoner's name as the last custody line. (The pre-existing `custody booked … mode=transport` line inside the booking write still follows each one.)
- **Depart release:** `ptx depart release why=dist d=121 age=60123 ready=1` — `why=dist` is the >120 m rule, `why=cap` the 60 s cap, with the firing distance and depart age in ms; `ready=0` marks the distance as the leg's no-officer sentinel rather than a measurement. Written **before** anything is released.
- **Re-route despawn:** `ptx unit despawn stage=<stage> veh=<model>` at the top of `CustodyTransportDespawnUnit` — the deletion itself previously had no line of its own.

Existing `transport` / `transport-reroute` / `transport escort fallback` lines are untouched.

**Success shape, as specified:** on a freeze, stations.txt's last lines name the exact stage and the last completed step (the chain stops mid-air at the hanging leg). On a clean run, the full chain `idle->load->enroute->walkup->escortto->…->todrop->depart->idle` plus the delivery and release lines are on record.

### A.2 — the DLS siren-state flood is deduped

Why his log repeated: it was **not** the transition-gated `siren rt:` line (that one has been signature-gated since the 2026-10-25 lag fix). It was the **periodic** state line below it in `DlsSirenTick`: a 1 Hz cadence that pushed the composed `siren state:` text **every second of a steady stage episode, up to 120 times, whether or not the text had changed**. Sitting in a steady off/muted episode for ~15 s produced ~15 identical lines — and the ring they flooded holds only 32.

The fix is logging-only: the block now composes the line as before and emits it **only when the composed text differs from the last emitted text** (`DlsSirenRt::lastStateText[128]`, cleared at the same two sites that reset `logSig` — vehicle-change pin drop and DLS-off standdown — so a fresh binding/episode always emits its first line). Composition (`DlsSirenStateLine`) is byte-for-byte unchanged, the 1 Hz cadence and the 120-line cap now count *emitted* lines, and no DLS plan, write, or state read is touched.

## Part B — cuffed-kneel layer probe (diagnostic only)

His photo: the Custody menu reads **Cuffed + Kneeling**, but the pose is the surrender kneel — hands up. The census stands: the port's `random@arrests` family has **no cuffed-kneel clip** (arrest_walk, idle_2_hands_up, kneeling_arrest_escape, kneeling_arrest_get_up, kneeling_arrest_idle), and none was invented.

The probe (`CustodyKneelLayerLeg`, called from the Prep 7 posture leg): while an entry's posture is **Kneel** and its hold is confirmed playing, if `e.cuffed` stands, the tree's existing cuffed presentation pose — `mp_arresting` / `idle`, issued with `CustodyPlayCuffIdle`'s exact dict, clip and blend values (8.0 / −8.0 / −1) — is layered over the kneel hold as a **secondary** `TASK_PLAY_ANIM` with flags `AF_LOOPING | AF_UPPERBODY | AF_SECONDARY` (1 | 16 | 32). The flags are the only difference from the standing issuance, and they are the probe variable. Applied once per continuous kneel+cuffed span (`kPresKneelLayer` pflags bit), `custody kneel-layer-on` logged at application.

Removal, per the specified shape: uncuffing while kneeling runs the existing verb flow — `CustodyStripCuffs` names the end (`custody kneel-layer-off`, logged at the strip because the strip zeroes the pflags bit) and the verb's own `CLEAR_PED_TASKS` on a standing entry kills the layer with the hold; the posture leg then re-issues the **plain** kneel hold. A leg-side guard also stops the clip directly (`STOP_ANIM_TASK`, dev_ng `commands_task.sch:1694`, hash `0x227b2dd85a708e68`, SDK-exposed, newly probed as `g_cun.stopAnim`) if a cuff decision ever lifts without the strip. Get Up wipes tasks through `CustodyToStanding` as today and the standing cuffed package presents as before. **Sit, uncuffed kneel, and the rising stages are byte-identical in behaviour to the base** — the layer leg is gated on Kneel + the hold-confirmed branch only.

This is a probe: whether the secondary upper-body blend actually shows hands-behind-back over the kneel — and holds — is the photo's verdict. Adoption into the stack waits for it.

## What did not change

No behaviour change anywhere: the transport machine's stages, timings, watchdog, reroutes, delivery and release rules are the base's, write for write — the setter assigns the same values at the same sites, and the added lines are StopLog/CustodyLog writes only. The DLS change is confined to when one log line is emitted. The kneel layer is additive presentation on one posture of one verb family. Badge stays v0.9.4.

## Gates

- Base reproduced byte-for-byte before editing (`fee4328d…`) ✓
- Fingerprint audit **5/5** · signature audit **PASS** · post-checks **PASS** (both builds)
- Clean == incremental **byte-identical** (`c9f2ae3c…` from both)
- Host suite **162 passed / 0 failed** — unchanged from the base; no check added, moved, or renamed (the instruments are live-path logging and a live-path anim layer, outside the suite's pure-function scope — proof is the hardware script below)
- Boot census **115, unchanged** (Check 9 / Check1 10 / Check2 96) — no self-test check added or moved; the diagnostic adds no boot battery, deliberately

## Deliverables (verified on disk)

- [lspdnx-c9f2ae3c.nro](sandbox://workspace/lspdnx-c9f2ae3c.nro) — SHA-256 above
- [lspdnx-src-c9f2ae3c.zip](sandbox://workspace/lspdnx-src-c9f2ae3c.zip) — SHA-256 `460048b462705f246a9ed029c14d520161957da4cfa3052a65163b14c96ef2de`, 903,503 B; same 82-entry manifest as the `fee4328d` ZIP; all 76 files verified byte-identical to the built tree; contents differ from the base ZIP in exactly `src/custody.cpp`, `src/custody.h`, `src/dls_mem.cpp`

## Hardware script

**Run 1 — the transport chain.** Arrest anyone, Request Transport, follow the van to the station and past delivery until it drives off and releases.

- *If it freezes:* upload stations.txt — the last `ptx stage …` line names the stage it died in, and the last custody line names the last completed step (a `transport-delivered` with no `custody booked` after it convicts the booking write; a `todrop->depart` with no `ptx depart release` convicts the depart leg's wait; a release line with nothing after convicts the release/reset itself). That log is the grade — the freeze is the evidence, not a failed run.
- *If it doesn't freeze:* the full stage chain plus the delivery and `ptx depart release why=…` lines in stations.txt are the grade.
- Either way, the `siren state:` lines should now appear **once per distinct state**, never as identical repeats.

**Run 2 — the kneel photo.** Cuff a suspect, order **Kneel Down**, and take the photo.

- Hands behind his back while kneeling = the blend works.
- Uncuff him **while he is still kneeling** — his hands should return to the surrender pose (plain kneel hold).
- **Get Up** — the standing cuffed package exactly as before.
- Re-cuff + kneel again: `custody kneel-layer-on` / `kneel-layer-off` lines in stations.txt mark each application and removal.
