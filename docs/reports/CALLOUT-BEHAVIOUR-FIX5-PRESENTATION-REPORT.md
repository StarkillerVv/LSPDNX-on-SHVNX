# Callout Behaviour Fix 5 — Presentation Layer (D5) + Park Bench Sleeper (D6)

**Candidate:** `1c0261d9541071f186b74ffd999ad86b4d0ce1917ed6dc16a16a491a9aa11473`
**Size:** 1,175,552 B — **unique size, no collision** with any delivered candidate (verify by SHA-256 anyway).
**ModuleId:** `acfe9e55bc6a8883243959ed5535252b202b306b`
**Base:** `44dab6fb7bb97913d76223af36617acec6581d54a0f0df169d535718d23f52ef` (Fix 4), reproduced byte-for-byte before any edit.
**Badge:** v0.9.4 (unchanged).
**Manifest diff vs the 44dab6fb source ZIP:** exactly 3 files — `src/callouts.cpp`, `src/callouts.h`, `src/selftest.cpp`.

Presentation only. No behaviour logic, outcomes, charges, or verb flows changed anywhere in this build. Every anim is a spawn task issued through the tree's existing Fx pass; it ends or is superseded exactly the way the tree's other spawn tasks are — when a verb, a combat branch, or a custody claim tasks the ped, or when the scene ends.

---

## DISCLOSURE FIRST — D6 bench spots: NAMED EXCEPTION (not built)

The Park Bench Sleeper gets his lying presentation in this build (below), but **the real bench spot table (D6) is NOT in this build, and no bench coordinates were invented.** The investigation was run to ground before this was called:

- The port's map data is a custom conversion: ymaps are `.nmap` files (drawables `.ndr`, textures `.ntd`) inside nested region RPFs inside the `switch*.rpf` containers. The downtown set was extracted and the RPF resource format cracked (16-byte header + raw deflate of the system segment).
- The `.nmap` entity packing does **not** follow the standard CMapData layout: the system segments contain **no archetype joaat hashes** (searched `prop_bench_01a` `0x6ba514ac`, `prop_bench_02`, `prop_phonebox_02`, `prop_bin_05a` across base + `_strm_0` nmaps — zero hits) and entity positions are **not plain float triples** (an in-range float-pair scan found only chance-level noise). The headers use segment-encoded pointers and mixed hash/pointer tables that resist the standard read.
- Every other candidate source was checked and is empty: `update.rpf` / `update2.rpf` carry no maps; `common.rpf` holds only a tiny `scenarios.ipl` (a few Scene_Root rows near Vespucci, no benches); `common.rpf`'s `data/levels/gta5/resident/*_props.meta` files are 266-byte stubs on this port, not placement data; the build 2699 source tree is game code only — its scripts contain **no hardcoded bench coordinates** (only scenario names such as `PROP_HUMAN_SEAT_BENCH` in test scripts); bob74's IPL zips are interiors only.

So: the sleeper keeps the shipped road-node spot in this build and lies flat there. The bench spot class is **not** shipped as dead code (an empty table plus a never-firing picker branch would read as a stub). **Unblock path:** a verified bench census — positions recorded on hardware at known benches, or a future `.nmap` format crack — then the spot class and table land in one small build.

---

## What changed

Five new presentation Fx kinds (18–22) share one executor case and one pure anim table, `CalloutFxAnimFor(kind, iparam, &dict, &clip, &flags)` (callouts.cpp), pinned in the boot battery. The executor mirrors Fix 4's vandal-anim discipline: `REQUEST_ANIM_DICT` then `TASK_PLAY_ANIM(ped, dict, clip, 8.0, -8.0, -1, flags, 0.0, false, 0, false)`, both probe-gated (`g_con.reqDict` / `g_con.playAnim`).

### 1. Dispute pairs argue from spawn
Every A1 two-party dispute row — the variant-1 family (Parking Dispute, Customer Refusing To Leave, Trespassing – Motel / Property / Taxi Yard, Neighbor Harassment, Domestic Dispute, Store Dispute, Taxi Driver Dispute, Delivery Driver Dispute, Garbage Collection Dispute), the dispute-objects rows (Parking / Taxi Driver / Delivery Driver, which share the variant-1 branch), and Blocked Driveway Dispute (variant 2: subject + homeowner) — both parties now play the game's own two-ped argument pair from spawn: the subject gets clip `idle_a` (the talker), the second party `argue_b`, both looping. The brief's "Verbal Dispute / Noise Complaint" names map to this family — no descriptors carry those exact names; Noise Disturbance is a lone-ped row and already wanders (Fix 4).

### 2. Drunk (#4) + Public Peace (#29) stagger
Both rows now play the game's own drunk idle, looping, from spawn. **The anim replaces the Fix 4 wander on these two rows** — a ped takes one spawn task: a second same-frame task issue deletes the first's still-queued event (source-proven mechanic), so planning both would leave the wander dead and the plan dishonest. The staggering anim is itself the anti-statue presentation. The dedicated drunk movement-set native stays unintroduced (it is a candidate, not in the tree's vocabulary) — the choreo anim route is the build, per the brief.

### 3. Park Bench Sleeper (#19) lies down
The sleeper plays a back-lying idle, looping, from spawn — flat on his back instead of standing upright at the spot. The Wake Up verb is untouched (it ends the scene; the anim dies with it, as every scene task does). Bench placement: see the named exception above — he lies at the shipped spot until a verified bench census exists.

### 4. Injured Cop (#90) is down
The injured officer plays the game's own injured idle — a hurt man sitting, waiting for help — looping from spawn, with the game's own flags for that clip (`AF_LOOPING | AF_USE_KINEMATIC_PHYSICS`). His shipped 30-health Fx is unchanged, his partner keeps his shipped standing posture, and the aid flow (Log & Clear / EMS dispatch) is untouched.

### 5. A5 crews work from spawn
- **Road Repair Assistance (#45)** and **Lane Closure (#44)**: worker 1 works a clipboard idle (the foreman), worker 2 directs traffic — both looping from spawn.
- **Traffic Control After Crash (#43)**: this scene's only ped is the crash's own driver (a civilian, `kCoRoleDriver`) — there is no crew ped. He gets the traffic-direction clip: he waves traffic around his own wreck until the officer takes over, which is the call's name. Stated plainly so the read is on record.
- Ambulance Escort (#46, variant 5) and the speed trap / blocking-traffic rows are not crew scenes and are untouched.

---

## Anim provenance — every clip cited from the game's own script code

No clip name was guessed. Each pair below is a dict/clip the game's own build 2699 scripts request and play; file/line citations are into the extracted source tree at `~/workspace/gtav-source/GTAV Source/`.

| Fx kind | Dict | Clip | Flags | Cited at |
|---|---|---|---|---|
| Argue (subject) | `oddjobs@assassinate@hotel@` | `idle_a` | AF_LOOPING (1) | `Assassin_Valet.sc:460` — `TASK_PLAY_ANIM(pedTalkers[0], dict, "idle_a", …, -1, AF_LOOPING)`; dict requested at :407. The game's own two-ped argument. |
| Argue (second) | `oddjobs@assassinate@hotel@` | `argue_b` | AF_LOOPING (1) | `Assassin_Valet.sc:461` — the paired line for `pedTalkers[1]`. |
| Drunk | `random@drunk_driver_1` | `drunk_idle` | AF_LOOPING (1) | `re_drunkdriver.sc:808-814` assigns the variation (`drunk_idle` is the standard of the three); played at :1112 `TASK_PLAY_ANIM(…, -1, AF_LOOPING)`. Also cited in `Taxi_TakeItEasy.sc`. |
| Sleep (lying) | `amb@world_human_sunbathe@female@back@base` | `base` | AF_LOOPING (1) | `GB_GANGOPS_PEDS.sch:8184` — `GET_PED_ANIM_DICT` / `GET_PED_ANIM_STRING` return this exact pair for a back-lying ped, and the flags function beside it returns AF_LOOPING. Sibling dict `…@idle_a` is also cited as a streamed anim in `Assassin_Multi.sc:425`. |
| Wounded | `missfra2` | `lamar_base_idle` | AF_LOOPING \| AF_USE_KINEMATIC_PHYSICS (1 \| 262144) | `Franklin2.sc:382` sets the injured-anim dict `"missfra2"` ("Set up Lamar sitting and waiting" — injured); played at :9142 with exactly these flags. |
| Work — clipboard | `amb@world_human_clipboard@male@idle_a` | `idle_a` | AF_LOOPING (1) | `Solomon1.sc:419` declares the dict; :1169 plays it AF_LOOPING. |
| Work — direct traffic | `missheist_agency2aig_1` | `direct_traffic_c` | AF_LOOPING (1) | `agency_heist2.sc:5513` — played via TASK_PLAY_ANIM on a construction worker directing traffic. One-shot inside a sequence there; AF_LOOPING is this build's adaptation (the same move Fix 4 made for the vandal anim). |

Flag values from dev_ng `commands_task.sch`: AF_LOOPING = 1 (:824), AF_USE_KINEMATIC_PHYSICS = 262144 (:847).

**Honesty notes on the table:**
- The lying pair's dict is female-named because it is the *only* back-lying dict/clip pair cited anywhere in the game's script code. Anim dicts are not gender-locked at the engine level; the game's own ambient code pairs this dict for a back-lying ped. It is cited, not invented — and the naming is disclosed here rather than hidden.
- Rejected after search: no `combat@damage@` / writhe TASK_PLAY_ANIM citation exists in the SP scripts (the wounded row uses the Franklin2 injured idle instead); Prologue's `lying_dead_brad` is a dead pose — wrong for a hurt-but-alive officer; hammering/drill/welding exist only as scenario *names* (`WORLD_HUMAN_CONST_DRILL` etc.), never as dict/clip pairs in script code, so no tool-work clip is cited and none was invented.

---

## Further disclosures

- **Question does not clear the argue anims** — it doesn't task the peds today either. The pair keeps arguing behind the stage-1 menu until a resolving verb (Warn / Cite / Arrest / custody) tasks a ped or the scene ends. The verb flow itself is byte-identical to the shipped one.
- **The Drunk / Public Peace wander removal is deliberate** (see §2): on those two rows Fix 4's wander is superseded, not layered. Every other Fix 4 loiter row keeps its wander untouched.
- **Injured Cop posture:** the cited clip is a *sitting* injured idle — the game's own "hurt, alive, waiting for help" presentation. There is no cited lying-wounded NPC loop in the script code; a dead pose would be wrong and was not used.
- **Host suite scope:** the host suite covers the pure DLS decision functions only — it does not exercise callout presentation. This build's proof is the boot battery pins (the anim table) plus the hardware rows below.

## Gates

- Base `44dab6fb` clean-built untouched and reproduced byte-for-byte before editing.
- Fingerprint audit 5/5 · signature audit PASS · post-checks PASS (clean and incremental).
- Clean build == incremental build, byte-identical (`1c0261d9…` both).
- Rebuild from the delivered source ZIP reproduces the NRO byte-for-byte.
- Boot self-test census: **116** (unchanged — the anim-table pins were folded into the existing Check2 battery, no check added or removed).
- Host suite: **162 passed / 0 failed** (DLS decision functions only — see the scope note above).
- Tests NRO hash `82d2bda5…` preserved (untouched by this build).

## Hardware rows (simple words)

Boot this build. `selftest.txt` should still end with the usual pass line (census 116).

1. **Dispute** (Parking Dispute, Domestic Dispute, any "…Dispute" / trespassing argument call): when you arrive, the two people are **arguing — gesturing at each other** — not standing still facing each other. Question / Warn / Cite / Arrest work exactly as before.
2. **Drunk** and **Public Peace Disturbance**: the man **staggers / sways drunk in place** when you arrive, instead of walking around or standing still. Everything else about the call is the same.
3. **Park Bench Sleeper**: the man is **lying flat on his back** at the spot instead of standing upright. Wake Up works as before. (He is not on a real bench yet — that part needs bench positions we can verify; see the first section of this report.)
4. **Injured Cop**: the hurt officer is **sitting on the ground, clearly injured**, next to his car. His partner stands by as before, and Log & Clear / EMS work as before.
5. **Road Repair / Lane Closure**: the two workers are **working** when you arrive — one with a clipboard, one waving traffic past. **Traffic Control After Crash**: the crashed car's driver is **waving traffic around his wreck**.
