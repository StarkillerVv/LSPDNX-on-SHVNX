# Tier 4 Choreography — Build 1 Report (Scene Director + 2 pilot sheets)

**Candidate:** `lspdnx-d80db97f.nro`
**SHA-256:** `d80db97f734d64ac478ea5a40dbfc5c7faa65ab5f36122ea822c29a5dce3ff98`
**Size:** 962,560 B · **ModuleId:** `6bf1c2b9f315ea6b4ab0727fc4b905342d3e2602`
**Baseline:** Tier 3 candidate `47f55301e1ab0ffdb0e34eeec7194dbc311ec4969651173c01e8cb5b8c005763` (950,272 B) — verified on disk before the first edit (both `build/` and `build-inc/` outputs), full 48-file `src/` manifest snapshotted.
**Source ZIP:** `lspdnx-src-d80db97f.zip`, SHA-256 `46d1bf1c1aea81154d715b8530fbd8da292a54879a97e0558c6ab8ee877f7058` (integrity-tested; all five changed files verified byte-identical inside).

This candidate does **not** join the accepted stack on delivery. FEATURES.md, the weekend acceptance sheet, and all frozen artifacts are untouched.

---

## 1. Scope — what this build is

Prep D6 **as written**: the Scene Director + the beat-sheet format + the §7 self-test, and **two pilot sheets only** — "Hostage Situation" and "Drug Transaction". Both are real descriptors now (offer/accept dispatch card + Manager force-start), and their two locked-roster rows are removed.

**Counts for this candidate:** descriptors 92 → **94**, locked roster 50 → **48**, Manager total stays **142**, Tier 4 filter view = **2 startable + 48 locked**. Census 170 → **172** (Check 9 / Check1 10 / Check2 151 → 153; the two new Check2 calls are the choreo sheet test and the choreo machine test). Boot headline **passed=8** stands (no stage 0–2 code touched).

The other 48 Tier 4 names (Kidnapping + all 47 grade-1 rows) are untouched locked rows — no descriptors, no sheets. They are later gated batches, not started here.

## 2. Decision points D1–D8, as implemented

| Point | Ruling implemented |
|---|---|
| **D1** | IN as scoped. Grade-2 (synchronized-scene) beats exist only in the pilot sheets that earned them at the D7 census — in the event, exactly one (Hostage Situation). Every sync beat carries its grade-1 fallback twin; a sync beat that cannot be issued or dies early re-enters as its twin in the same tick and the sheet continues. |
| **D2** | Registry cap kept. Sheets stage at most 4 peds / 2 vehicles; the sheet tables carry the cast inside that budget (Hostage 3+1, Drug 2+1). No ambient-crowd machinery was needed by the pilots. |
| **D3** | Custody only through the shipped seams: the Hostage sheet's `ReleaseSlot` beat releases the hostage from the Director's claim; the claim on the taker happens through the Callout page's ordinary Arrest verb (offered on the final beat / once the principal is released), and the custody-claimed advance event reads the shipped custody registry's arrested state. No custody code was modified. |
| **D4** | No choreography-specific abandon/off-duty handling. The band inherits the shipped rules verbatim: 12-minute deadline → outcome 5, 650 m for 10 s → outcome 4, officer down → outcome 6 (all ahead of the Director in the shipped tick order). |
| **D5** | Degrades keep the Tier 4 name/card (nothing about the descriptor changes); the stations log line is exactly `choreo degrade sheet=<name> beat=<n>`, written through the shipped `StopLogCp` channel. Two sibling lines exist for the fallback mechanism and are named as such: `choreo fallback sheet=<name> beat=<n>` (a sync beat re-issued as its twin — a mechanism event, not a degrade). |
| **D6** | **As prepped (engine + 2 pilots, gated). The all-50 single-candidate amendment was countermanded by StarkillerVv mid-build ("Not all at once") and never shipped.** State of the all-50 work when the correction arrived: **zero source edits had been made** — the build was still in its verification/reading phase (baseline hashes, spec read, shipped machine read, native verification, D7 census). There was no partial non-pilot sheet work to revert, no all-50 candidate was ever produced, and the `src/` manifest was re-verified clean (48/48) after the correction before Build 1 editing began. |
| **D7** | Census done before the pilot sheets were finalized — see §4. Hostage Situation: POSITIVE. Drug Transaction: EMPTY for a synchronized exchange → ships grade-1-only, twins promoted to primary, interlock lost, nothing else. Kidnapping's census belongs to its own batch (Build 2) and was not run here. |
| **D8** | Out of this build's scope, as corrected: no animal or aircraft rows are pilots, so the animal model-class builder change was **not** made and no aircraft staging was attempted. Fire rows remain locked with the rest. |

No stop-rule point was hit: D1–D5 and D7 built as written; D8 was excluded by the correction itself.

## 3. What was built

**Beat-sheet format as data** (`src/callouts.h`, tables in `src/callouts.cpp`): `ChoreoBeat` rows grouped by a `beat` number, with an optional `twin = true` run per beat; exactly one scene-level row per run carries the beat's advance condition, mandatory timeout, and abort answers. Actions: Anim, SyncScene, TaskGoTo, TaskDrive, TaskGeneric (hands-up / aim-at-player / aim-at-slot / flee / combat / stand-still / leave-vehicle / face-player / clear-tasks), Wait, Fx (weapon/armour/health/hands-up through the build executor's own applier shapes), ReleaseSlot, Objective. Advance kinds: Time, DistLt, DistGt, Phase, AnimDone, Event (damaged / arrived-anchor / custody-claim / entered-vehicle / exited-vehicle), TaskState. The §4.4 sizing rules (≤24 beats, every timeout in [1000, 60000], timeout-sum ≤ 240 s, slots inside the 4+2 budget) are asserted by the self-test, not by convention.

**The Scene Director** (in `CalloutSceneTick500`, prep §3): sheet scenes enter reserved stage band **30–39** on arrival (the archetype engage calls are sheet-guarded and never fire for them); the band fork sits ahead of the chase fork (which claims every stage ≥ 20) and first re-checks the shipped deadline/abandon rules, then runs the Director. Actors are registry slots only, system-owned; the Callout page offers no scene verbs during the band except the sheet's own resolution door (Arrest / Let Go on the final beat, or once the principal is released). Issuance happens **once** at beat entry — never re-issued per tick. Grade-2 issuance follows §3.3: dictionaries pre-requested at accept (the drive is the load window), scene created at the anchor with rotation order 2, **all members tasked in the same pass**, loop flag set for the tableau beat; every tick of a sync beat polls running + phase; creation ≤ 0, a missing probe, a cold dictionary, or scene death after a 1 s grace ⇒ the beat re-enters on its twin (`choreo fallback` log line). **Interruption contract (§3.4), checked before advance on every tick:** principal handle invalid ⇒ EndScene(0, no card) · principal dead ⇒ the beat's own `onAbort` answer · principal > 300 m ⇒ EndScene(2, card) · supporting actor gone/dead/fled ⇒ slot retired (if the current beat needs it, the beat degrades to its twin or skips; otherwise the sheet continues) · any non-released actor's health below its beat-entry snapshot, or an actor in melee with the officer ⇒ degrade to the archetype. Degrade = sync stopped, tasks cleared on surviving actors, stage handed to the degrade target's machine (A2/A7 land on their stage 1, the others on stage 0), D5 log line written. Sheet completion is **not** a degrade: the final beat's advance hands the scene to the degrade machine silently, in its resolved posture.

**The two pilot sheets:**
- **Hostage Situation** (descriptor 92; arch A2 = degrade target; variant 90; spot = store). Cast: taker (Subject, pistol), hostage (Worker), accomplice (Robber, pistol), getaway car. Beats: 0 held-hostage sync tableau (`missprologueig_1` `idle_loop_brad`/`idle_loop_femalehostage`, looped; twin = taker aims at hostage, hostage hands-up) → 1 approach (taker aims at officer; advance at 12 m) → 2 the demand (advance at 6 m) → 3 the release (sync `main_brad`/`main_femalehostage`; twin = taker hands-up, hostage runs to the officer) → 4 resolution (hostage ReleaseSlot, taker hands-up, waits on the custody claim). Timeouts trimmed from the prep's worked example to fit the §4.4 sum cap (sum 229 s).
- **Drug Transaction** (descriptor 93; arch A6; variant 90). Cast: dealer (Subject), buyer (Second), one car. Beats: 0 the meet (advance at 15 m) → 1 the exchange (`mp_common` `givetake2_a`/`givetake2_b` as paired anims — the promoted twins) → 2 second exchange, "the deal is done" (advance at 5 m) → 3 resolution (both hands-up; waits on the custody claim on the dealer).

**One deliberate deviation from the prep, stated plainly:** §4.5's prose casts the taker as the Robber and leaves the hostage's role open. As shipped, slot 0 (taker) carries the **Subject** role and the hostage **Worker**. Reason: the shipped resolution machinery keys off roles — `CalloutSubjectPed` resolves Subject → Robber → Driver (with the prep's literal roles, the Callout page's Arrest verb would have targeted the *accomplice*, and in the twin posture could have read the hostage's slot), and the A2 threat sweep counts Robber + Subject/Second as threats (a Robber hostage would be counted a threat). With the shipped assignment, the Arrest verb targets the taker and the sweep never counts the hostage. The prep's §3/§4 mechanics are otherwise followed exactly.

**Descriptor plumbing:** `CalloutDesc` gains a `sheet` field (−1 = none; the two pilots carry 0/1, tier field **5**, variant 90 — a variant no shipped archetype builder reads, so no shipped variant behaviour is touched). The planner gains an early sheet branch that stages the sheet's own cast (archetype builders never see variant 90). The Manager maps tier 5 to filter slot 5 and tags its rows "T4". Backup dispatch for tier 5 uses the shipped generic `BackupOnCalloutAccepted` mapping (the Tier 3 seam, used as shipped; no Tier 3 code changed). RP detail lines added for descriptors 92/93.

## 4. D7 clip census (desk, against the build 2699 source tree)

- **Hostage Situation — POSITIVE.** Dictionary `missprologueig_1`: at `Prologue1.sc:6040–6046` one shared synchronized scene tasks **both** Brad (`idle_loop_brad`) and the female hostage (`idle_loop_femalehostage`) into the **same** scene id and loops it (`SET_SYNCHRONIZED_SCENE_LOOPED(scene, TRUE)`) — a true held-hostage interlock, not two parallel anims. The same dictionary's `main_brad` / `main_femalehostage` pair is the story's held-hostage action (tasked at `Prologue1.sc:5640–5657`; the dict is also used in `missprologueig_2`). The sheet ships grade 2 as designed, twins mandatory and present.
- **Drug Transaction — EMPTY for a synchronized exchange.** No shipped script drives a hand-to-hand exchange through `TASK_SYNCHRONIZED_SCENE` (the sync usages in the ambient deal scripts are commented-out code). The game's exchange pair is `mp_common`'s `givetake2_a` / `givetake2_b`, issued as **paired TASK_PLAY_ANIM** in the game's own ambient code (`re_gangfight.sc:1368` ff.). Per D7 the sheet ships grade-1-only with those twins promoted to primary; it loses only the interlock. The self-test asserts this outcome (exactly one shipped sheet carries sync rows).

## 5. Natives — verification record

Every synchronized-scene command used was confirmed in the SDK `include/natives.h` (name, hash, parameter types) **and** in the host native index (`sdk/native-index.json`, target build `6e3e9b3af5746e74b615bd981080c9271bc22662`), and is probe-gated at runtime through `nativeIsAvailable` (`g_con` probes in `ProbeCalloutNatives`). If any required probe is missing, sync beats go straight to their twins.

| Command | Hash | Index registered | Use |
|---|---|---|---|
| CREATE_SYNCHRONIZED_SCENE | 0x8f5f4164bf5fb513 | true | beat entry |
| TASK_SYNCHRONIZED_SCENE | 0x950b26f4c891073f | true | beat entry (all members, same pass) |
| IS_SYNCHRONIZED_SCENE_RUNNING | 0xce2c78e9fc0b01e3 | true | per-tick interlock check |
| GET_SYNCHRONIZED_SCENE_PHASE | 0x54de1614490c2a83 | true | Phase advance |
| SET_SYNCHRONIZED_SCENE_LOOPED | 0xfe1cd80c2f7cbcfb | true | tableau beat |
| DETACH_SYNCHRONIZED_SCENE | 0x7ff9609f5d8471af | true | teardown |
| PLAY_SYNCHRONIZED_ENTITY_ANIM | 0xaa8557afe4a4a184 | true | probed; not called by the pilot sheets (available to later batches) |
| STOP_SYNCHRONIZED_ENTITY_ANIM | 0xa5d8ba53953077c8 | true | probed; not called by the pilot sheets |
| SET_SYNCHRONIZED_SCENE_ABSOLUTE | 0x6f106c1fa49420d0 | **false** | **designed OUT — no probe, no call site, ever (prep §1.6)** |
| IS_SYNCHRONIZED_SCENE_ABSOLUTE | 0x6d9a34e5a8c709d4 | **false** | **designed OUT — same** |
| CREATE_SYNCHRONIZED_SCENE_WITH_ORIENTATION | — | **absent from the index** | does not exist in 2699 — never called |
| PLAY_SYNCHRONIZED_PED_ANIM | — | **absent from the index** | does not exist in 2699 — never called |

Also newly probed for the grade-1 issuance paths (all registered = true, all already called elsewhere in shipped code except TASK_AIM_GUN_AT_ENTITY, which is verified the same way): TASK_PLAY_ANIM (0x49d97b076e3590ac), REQUEST_ANIM_DICT (0x8fb472886552d737), HAS_ANIM_DICT_LOADED (0x6f940c2636c076ad), TASK_AIM_GUN_AT_ENTITY (0x636b3584208a6d73), GET_IS_TASK_ACTIVE (0x7f528e84564c4d10), IS_ENTITY_PLAYING_ANIM (0xfcf559c8631abed7). Playback flags on sync rows are the shipped **5** (SYNCED_SCENE_USE_PHYSICS | SYNCED_SCENE_DONT_INTERRUPT, `commands_task.sch:56–69`), plus the Director's own loop bit where the sheet asks for a loop. **TASK_ARREST_PED census: 0** (no occurrence anywhere in `src/`). All Vector3 values composed through `MakeVec`; BOOL arguments are TRUE/FALSE literals.

**One approximation, flagged honestly:** the sync issuance passes blend deltas **8.0f / −8.0f** (the values every shipped `TASK_PLAY_ANIM` call in this tree uses). The story scripts' calls pass −1.0 / 1.0 for this command. If the hardware probe row (below) shows the interlock blending weakly or snapping, those two numbers are the first thing to revisit — the twin fallback makes the scene safe either way.

## 6. Self-test (prep §7) and counts

- `CalloutChoreoSelfTest` (Check2): descriptor↔sheet 1:1 for the shipped pilots (names match, arch == degrade target, each sheet bound exactly once); per sheet — beatCount in [1, 24], casts inside the 4+2 budget, every row's timeout in [1000, 60000] and uniform within its run, timeout-sum ≤ 240 s, slots inside the staged cast, action/advance/event/abort kinds in range, sync rows only in primary runs with dict+clip and flags == 5 (+loop bit), every sync beat carrying a twin run, grade field consistent with sync presence, and the D7 outcome asserted (exactly 1 sync sheet).
- `CalloutChoreoMachineSelfTest` (Check2): native-light dry run on the live scene slot (saved/restored, D5 log muted during the run): sheet start enters beat 0; driving the clock forward reaches beat 1 by either the sync-timeout Skip or the twin-fallback Time advance; forcing beat 1 past its timeout lands the degrade posture (sheet cleared, stage 1). If no live officer ped exists in the test environment, the tick stands down at its PlayerReady gate and the test falls back to the data-level invariants (scene row resolves, twin coverage present) — stated here so the boot log's OK is read correctly.
- Updated honestly: `CalloutsTableSelfTest` (t4 == 2; arch wants {23, **11**, 5, 12, 7, **31**, 4, 1}) and `CalloutMgrSelfTest` (locked Tier 4 == 48; tier views {60, 9, 14, 9, 50} where filter 5 is now 2 startable + 48 locked; total 142). PHASE9 gains `t4=` on the callouts line and a new line: `PHASE9 callout choreo sheets=2 sync=1 OK machine OK`.

## 7. Build gates

1. **Incremental `./build-inc.sh`: PASS** — fingerprint audit 5/5, signature audit PASS, post-checks PASS. Recompiled: all 15 C++ units (the change touches `callouts.h` / `core.h` / `selftest.h`, which the whole tree includes; the 2 asm units are not C++ recompiles).
2. **Clean `./build.sh`: PASS** — same audits, post-checks PASS, NRO **byte-identical** to the incremental output (`cmp` clean). `build/tests/lspdnx-drawsoff-cr03.nro` backed up before the clean build and restored after, verified `82d2bda5f719d035e1f467a94ddb9ad44f3e7c35017d5b7621f0102a40e9dcf3`.
3. **`src/` manifest diff vs the pre-build snapshot — exactly 5 files:**
   - `src/callouts.h` — `CalloutDesc.sheet` field; the choreo format types (slots/actions/advance/abort enums, `ChoreoBeat`, `ChoreoSheet`); the scene's Director state block; the sync-family probes; two test prototypes + sheet accessors.
   - `src/core.h` — the two pilot descriptor rows only.
   - `src/callouts.cpp` — locked roster −2 rows; sheet tables; sync probes; planner sheet branch; accept-time sheet binding + dictionary pre-request; the Director (issuance, interruption contract, degrade); band fork + arrival entry + engage guards; objective override; Callout-page band gating; Manager tier-5 mapping/tag; RP lines 92/93; the table/manager test updates; the two choreo tests.
   - `src/selftest.h` — report fields (`coT4`, choreo fields).
   - `src/selftest.cpp` — the two Check2 calls, report plumbing, PHASE9 `t4=` + choreo line.
   
   Nothing else moved — no custody, backup, pursuit, traffic, records, or menu file changed; Tier 3's Backup seam and Transport's custody code were used only as shipped.

**Build-system note (a real catch, recorded):** the first incremental build compiled clean but the NRO post-check rejected it — `ctor/dtor tag 25` (a DT_INIT_ARRAY): giving `CalloutScene::sheetIdx` a default member initializer made `g_co` dynamically initialized. Fixed by removing the NSDMI; `sheetIdx` is assigned unconditionally at `CalloutAccept` from the descriptor before any reader can see the scene, and the header comment now records why the field must stay NSDMI-free.

## 8. Hardware rows (simple words)

1. **Manager — Hostage Situation:** on duty, Callout Manager → Tier 4 filter → "Hostage Situation" shows as a startable T4 row (no lock text). Force-start it, drive to the storefront. Setup delta vs any shipped callout: none — same Manager, same accept.
2. **Manager — Drug Transaction:** same path, "Drug Transaction" row. Force-start, drive in, watch the two men meet and hands meet twice.
3. **The Hostage sync probe row (this is the on-port test of the whole grade-2 mechanism):** on arrival the taker should be *holding* the hostage in one locked pose (not two separate anims), and when you close to about 6 m he should let her go in one motion and she runs/slides out of the hold. If instead they stand in the fallback pose (him aiming at her, her hands up), the sync scene did not take on this port — the callout still plays through on the twins, and `stations.txt` will show a `choreo fallback sheet=Hostage Situation beat=0` (or `beat=3`) line. Either outcome is a clean result; the fallback outcome is data, not a failure.
4. **Interruption row:** start Hostage Situation, arrive, then **shoot or tackle one of the actors before the release** (e.g. shoot the accomplice, or rush the taker). Expected: the staged scene drops at once, the callout continues as an ordinary A2 scene (menu verbs appear, the threat sweep owns the ending), and `stations.txt` gains `choreo degrade sheet=Hostage Situation beat=<n>`. Staging note: use a fresh force-start for this — once the release beat has run, the scene is already in its resolution posture and the row tests nothing.
5. **Natural offer (either pilot):** stay on duty and let dispatch offer one naturally — the card should carry the Tier 4 name and its RP line ("storefront, parking behind…" / "two men, one car…"). No setup beyond normal play; this row is opportunistic, not staged.

**Not tested / not forced by anything in this build:** the sync mechanism itself (row 3 is its first on-port evidence), Kidnapping and the 47 grade-1 rows (locked, later batches), and the §7 machine test's live-actor half (interruption on real actors is row 4).
