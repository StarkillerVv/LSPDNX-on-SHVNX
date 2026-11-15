# CUFFED-POSE LIFECYCLE — the pose is supervised now, not trusted

**Candidate:** `3d0b02e4d8c4766ee323f1e0eb443648e5881c5a340c4d5824561f742cc5adec` · 1,118,208 B · ModuleId `29683026feed1d7271ef81cd193b0c2da5cef260`
**Base:** `5364d04c879f9ee72bae80437f25b826527b5ea51efadfab810155355d55c7cb` (the undetain toggle) — the untouched tree clean-built and reproduced it byte-for-byte before any edit. Badge stays v0.9.4.
**Diff vs the base ZIP:** exactly 2 files — `src/custody.cpp`, `src/custody.h`. Source-implemented; the hardware rows at the bottom are the proof, not this text.

⚠ **SIZE COLLISION:** 1,118,208 B is a **four-way** collision among delivered NROs on disk (`5364d04c` the base, `5913222d`, `7d9dc034`, and this `3d0b02e4`). The SHA-256 is the only identity — verify it before copying to the SD card.

**His three reports, one defect (2026-11-14):** (1) arrest doesn't always put the hands behind the back right away — often a grab + release is needed to make it stick; (2) when transport is requested, the hands are not behind the back anymore; (3) pushing a cuffed suspect removes the hands-behind-back pose.

## Source pass — what the code proved

**The arrest completion (base custody.cpp).** `CustodyApplyArrest` sets the cuff decision + handcuffs flag and issues a 3 s hands-up. `CustodyArrestLeg` (base :4527), on the 500 ms custody cadence, waits out the hands-up, plays the cuffing pair (b_cuff / a_cuff), and at pair+1800 ms lands the package via `CustodyPresent(e, true)` — prop + `CustodyPlayCuffIdle` (mp_arresting "idle", AF_LOOPING) — and sets `presented = 1`.

**CONVICTED — the pose verify was one-shot, and its failure path was itself a kill.** On the first presented scan, the leg read `IS_ENTITY_PLAYING_ANIM(idle)` exactly once (base :4535-4547). On a miss it logged `cuffed-nopose` and called `CustodyStandStill` (base :487) — `CLEAR_PED_TASKS` + `TASK_STAND_STILL` — so a pose that was merely *late* (issued over the pair's tail, still registering on the ped's scripted-anim stack) was destroyed by its own fallback. Two corollaries, both in the code: a `playingAnim` *probe* miss also read as a pose miss (`ok = g_cun.playingAnim && …`), stand-stilling a pose nobody had actually checked; and after that single read — pass or fail — **no path ever verified or re-issued the pose again** for a standing entry. The presented branch only retried the prop.

**CONVICTED — every later task theft was permanent in the standing states.** The tree already knew how to repair a pose — the Held leg re-issues the idle when its playing-read fails (base :4736-4745), and the posture leg re-issues its hold after a theft — but the standing arrested / detained-cuffed cases had no equivalent. A shove (report 3) hands the ped to the game's stumble reaction, the idle dies, and nothing noticed. This is also report (1) whenever the killer was anything after the one-shot check.

**LABELLED CANDIDATE — why the one-shot read intermittently missed at all.** The idle is issued while b_cuff may still own the scripted-anim stack; whether the port queues, replaces, or delays the idle past the +500 ms check is engine behaviour the source cannot settle. What the code proves is that ANY false read at that single check was final — and its fallback actively cleared tasks. The fix does not depend on which engine behaviour it is: a late pose is now simply re-issued until it reads playing.

**His workaround, explained by the code.** Grab `CLEAR_PED_TASKS` then re-presents over the attach; release runs `CustodyToStanding` (:1230), which clears tasks and issues a *fresh* `CustodyPresent(e, true)` at a quiet moment, with no arrest-sequence tail left to compete. It stuck because nothing afterwards fought it — not because anything supervised it.

**Transport (base custody.cpp).** The commit (`CustodyTransportRequest`, :3319 in base numbering) issues no task to a standing prisoner — his idle, if playing, survives the request instant. But from the commit on, `CustodySupervise`'s transport case maintained `CustodyPresent(e, false)` — **prop + flag only, never the pose**: no verify, no re-issue, for the entire transport span. A pose already dead at request time (e.g. by the arrest leg's one-shot kill minutes earlier) stayed dead through the whole pre-pickup wait — which is when he looks at the prisoner standing there. The only re-issuances in the span were machine events, each one-shot and unverified: `PtxEscortTake` (clear + attach + `CustodyPresent(e, true)`), and fail/cancel returns through `CustodyTransportReturnPrisoner` → `CustodyToStanding`.

## The fix

**One mechanism: `CustodyPoseMaintain` (custody.cpp:682)** — verify-and-repair on the callers' existing 500 ms cadence, using the tree's verified read (`IS_ENTITY_PLAYING_ANIM(ped, kCuffDict, "idle", 3)` — the old verify's own shape, the Held leg's repair read):

- **Playing** → never re-issued. The first playing read of a span logs the `cuffed` verdict once (the `kPresPoseChecked` latch, repurposed from the one-shot) and resets the episode budget.
- **Not playing** → a loss episode. Re-issue via `CustodyPlayCuffIdle`, spending from a bounded budget of **6 re-issues per continuous episode** (`kPresPoseRepairMax`, :370 — ~3 s at cadence, enough to ride out a shove reaction or the pair's tail). The first not-playing read past the spent budget declares the episode: one `cuffed-nopose` line, latched by `kPresPoseLost` (:360), and repairs stand down until the pose is seen playing again or the span restarts.
- **Not a loss:** a cuff dictionary that hasn't streamed in (requested, no budget spent — the `CustodyPlayCuffIdle` gate mirrored); a verify-probe miss (stands down silently — unverifiable is not failed; the old code stand-stilled on exactly this).
- **The destructive fallback is removed from the verify path.** `CustodyStandStill` survives only where it was honest: at the arrest package, for a pose that could never be *issued* at all (probe miss at package time) — unchanged, stand-still + `cuffed-nopose` as before.
- A fresh `CustodyPresent(e, true)` (the package, `CustodyToStanding`, the grab, the escort take) starts a fresh episode — budget and declared-loss reset with the issuance; `poseFix` (the new entry field, custody.h:69) also resets at claim, strip, clear, and the Cuff verb's leg rewind, beside the fields it joins.

**Where it runs:**
1. **The arrest leg's presented branch** (custody.cpp:4649) — replaces the one-shot verify. Covers standing **arrested** entries and **detained-cuffed** entries (the two states that route to the leg — exactly where the standing cuffed package applies today). This one site covers reports (1) and (3): the arrest tail, and any later theft incl. the shove.
2. **The transport case** (custody.cpp:4793), gated by the new `PtxPrisonerStanding` (:4729). Covers report (2)'s standing phases, precisely:
   - **Covered:** the pre-pickup wait — unit loading / en route / walk-up bridge / escort walking to him (stages `kPtxLoad`, `kPtxEnroute`, `kPtxWalkup`, `kPtxEscortTo` for a standing take), for every committed prisoner standing on foot.
   - **Not covered, by design:** while he is the escort's charge in the machine-owned phases (attached under `g_ptx.holding`, the escort-back and load legs, the direct-load leg — the take re-presents over the attach and those tasks own him); a car collection's exit sub-steps (`escFromCar` — the leave task owns him until the take); and every seated phase — in the unit at pickup, on the ride, and at delivery, where `CustodyBookRecord` clears his entry while he sits in the van and the unit departs whole. The seat owns his pose there; the transport flow has no standing moment at delivery to present.
   - A fail/cancel return needs no new code: it lands through `CustodyToStanding` (fresh issuance, fresh episode) into the arrested state, where the arrest leg's repair now supervises him.
   - One unchanged boundary, named: a transport request pressed inside the ~2 s cuffing-pair window hands him over before his package completes (the arrest leg stops at the state flip, as today); the escort take's re-presentation is his pose from there, as today.

**Log vocabulary** — same two lines, refined meanings: `cuffed` = the pose was *seen playing* (first playing read of the span; in the healthy case that's the scan after the package, as before). `cuffed-nopose` now means one of two declared outcomes: the pose could never be issued at the package (unchanged), or a loss episode spent its whole repair budget unrecovered (new). A repair that recovers logs nothing extra — the absence of `cuffed-nopose` after an arrest is the healthy sign.

**Not disturbed:** the kneel layer and every posture interplay (postured entries route to the posture leg before the arrest leg, and the repair is never called for them — it also self-gates on the standing callers only); the cuff decision model (`e.cuffed` is read, never written, by the new code); prop/flag handling (`CustodyStripCuffs` / `CustodyUnpresent` untouched apart from the `poseFix` reset line in the strip); the Held leg's own attach repair (left exactly as shipped); the pair, the package, and every verb's behaviour.

## Gates

- Base reproduced byte-for-byte before editing: **5364d04c…** ✓
- Fingerprint audit **5/5** · signature audit **PASS** · post-checks **PASS** (both pipelines)
- Clean build == incremental build **byte-identical** (sha256 + cmp)
- Host suite **162 passed / 0 failed** — unchanged; it covers the pure DLS decision functions, not this live custody path
- Boot census **115, unchanged** (delta 0 — no boot battery added or touched)

## Deliverables

- `lspdnx-3d0b02e4.nro` — SHA-256 `3d0b02e4d8c4766ee323f1e0eb443648e5881c5a340c4d5824561f742cc5adec`, 1,118,208 B, ModuleId `29683026feed1d7271ef81cd193b0c2da5cef260`
- `lspdnx-src-3d0b02e4.zip` — SHA-256 `a0bd8a50eca1e9d99dd699ec9b756243c9721c564b5849c6d81bb7242f5653cf`, 912,237 B, 82 entries — manifest identical to the `5364d04c` ZIP, contents byte-identical to the built tree, differing from the base ZIP in exactly `src/custody.cpp` + `src/custody.h`

## Hardware rows

- **(a)** Arrest 5 suspects in a row — every one ends hands-behind-back with NO grab/release needed (count any that still need it; a `cuffed` line per arrest in stations.txt and no `cuffed-nopose` is the healthy log shape).
- **(b)** Arrest, request transport, watch the prisoner while the van comes — the pose holds standing; at delivery/booking handover he stands cuffed-posed again untouched. (In this flow the delivery itself is seated — he rides in the van and the booking writes from there; the standing checks are the wait before pickup and, on a cancel/fail, the return beside the van.)
- **(c)** Push/shove a cuffed suspect — he stumbles, then his arms return behind his back on their own within a couple of seconds.
- **(d)** Regressions: the kneel layer still applies and strips as in `14730501` (cuffed kneel = layered pose, uncuff while kneeling = surrender pose back, Get Up = the standing package); grab/escort/place flows unchanged.
