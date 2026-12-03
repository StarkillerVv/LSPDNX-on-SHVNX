# Changelog

All notable changes to LSPDNX, per release.

<!-- Convention (StarkillerVv, 2026-10-29): welcome-screen version
badge changes are never listed as changelog entries. -->

## v0.9.6 — 2026-12-02

Build `0db1214b` (1,306,624 B, ModuleId `1344c050`), badge build
on tip `6f96fdb5`. **The public release** — the repository went
public with this version. Status: source-reviewed; cumulative
hardware acceptance still HOLD (see the README's Known bugs
section for the honest list).

Everything stacked since v0.9.5:

- **The post-v0.9 audit programme, closed and built.** Three
  audits — pursuits, stops, custody — then the fixes built one by
  one (PF, SF, CF chains; 26 candidates in all). His decisions
  stand as built: booking counts even with zero filed charges;
  frisk takes the PC shape (2–5 items, mostly legal); licence
  expiry counts down on play time; court verdicts are authored at
  filing and publish on a wall clock. The pursuit audit's PUR-14
  conviction, the stops audit's arrest-is-not-an-ending ruling and
  the custody audit's wanted-clears-at-booking are all in.
- **Records store rebuilt — 360 people** (cases scale to 432).
  Old saves do not migrate: the first boot starts the store
  clean, by design.
- **FIB siren-index fix (hardware-confirmed).** fbi/fbi2 store
  siren index 1, not their carcols id 12 — the game renders both
  from the sheriff/police block. DLS writes now key off the
  vehicle's resolved model-info index for every car; config
  selection stays by carcols id.
- **White-lamp colour rule.** A white-stock lamp with an authored
  colour in a declared stage takes the full composed record;
  lamps with no authored colour get no writes. Headlight
  protection stands.
- **Tone-mute fix.** Yelp, Yelp 2, Priority and Wail 2 go silent
  at once on hold-Down mute and when cycling onto a muted stage;
  unmute returns plain Wail.
- **Whole-mod blip rework** — helicopter 15, police car 42,
  duty car 56, A6 route 58, A1/A8 and the red dot on sprite 1.
- **Tools page rework** — radar and ALPR default Off on a fresh
  boot, Fleet Test removed, Radar Mode row removed (always Auto),
  the page reorganised.
- **Locker previews** — the outfit preview ped (S_M_Y_COP_01)
  with the preview-sync fix; the dispatch card's A/B box lifted
  clear of the minimap (bottom 0.768, same width as the card);
  the pullover gate (no pullover while driving to an accepted
  dispatch call); manager logging.
- Reports: `docs/reports/CF-CHAIN-REPORT.md`,
  `docs/reports/INDEX-FIX-REPORT.md`,
  `docs/reports/DLS-WHITE-FIX-REPORT.md`,
  `docs/reports/TONE-MUTE-FIX-REPORT.md`,
  `docs/reports/BLIP-VARIETY-REPORT.md` and the audit/fix
  reports filed alongside them.

## v0.9.5 — 2026-11-14

Build `e8c56d0e` (1,216,512 B, ModuleId `dd6d8b40`), badge build on
the Batch 2 callout-behaviour tip `560e1b55`. Status:
source-reviewed; cumulative hardware acceptance still HOLD —
gameplay fixes are being worked through, and this is a
pre-release.

- **Callout-behaviour fixes 1–14.** The callout scene layer
  reworked end to end: scenes engage on arrival (A2 core);
  robbers aim at the clerk from spawn; fights, bar fights and
  shots-fired are already in progress on arrival; the loiter
  layer (nobody stands as a statue anymore); the presentation
  layer and roadside spawn placement; cruising spawns patrol;
  the three leftover scene types finished; and the Batch 2
  lifecycles — pursuit (passengers latch, surrender waits for a
  walk-up, the post-bail run ends tired or fighting), stop
  subjects (rolls on walk-up, passengers ordered out one at a
  time), driver orders, EMS/coroner (heal in place, re-scan
  every 5 s), backup on scene, custody/transport NPCs.
- **Owner binding (G-D1).** A pulled-over driver is the
  registered owner of the car, except stolen cars and the rare
  borrowed-car case (~1 in 25 each); ALPR flags stamped on a
  phantom owner migrate onto the bound driver.
- **Blip rework.** The A6 orange callout blip is the wanted star
  (sprite 58) and the on-duty car marks sprite 56.
- **Phone-draw leak fixed** — menus no longer draw inside the
  phone screen; **recording-prompt flag fix** (the release
  selector's flag at 23145) and the final default DLS configs are
  in this line too.
- Retirements from the 2026-11-14 refresh stand: `pullover=`
  (gate is the siren sounding) and `yield=` are gone from the
  engine and the editor; old files load with them ignored.
  Reports: `docs/reports/CALLOUT-BEHAVIOUR-FIX1-A2-REPORT.md`
  through `docs/reports/CALLOUT-BEHAVIOUR-FIX14-CUSTODY-TRANSPORT-REPORT.md`,
  `docs/reports/OWNER-BINDING-REPORT.md`,
  `docs/reports/BLIP-VARIETY-REPORT.md`,
  `docs/reports/PHONE-DRAW-LEAK-REPORT.md`,
  `docs/reports/PROMPT-FIX-23145-REPORT.md`,
  `docs/reports/FINAL-DEFAULTS-2026-11-14-REPORT.md`,
  `docs/reports/V095-BADGE-REPORT.md`.

## v0.9.4 — 2026-11-10

The accumulated line since v0.9.3: the Phase 4 lighting migration,
the Megaphone, the siren sound work and the control fixes. Each
piece carries its own report in `docs/`. This release also bundles
**SirenEditor** as a second asset (below). Status: source-reviewed;
cumulative hardware acceptance still HOLD — gameplay fixes are
being worked through, and this is a pre-release.

**Refreshed 2026-11-13 — same version, new build.** The release
assets were replaced with build `cb95a0cd` (1,097,728 B, ModuleId
`269eb0c5`), which stacks the parity-audit gameplay fix queue on
top of the original v0.9.4 build:

- **PUR-14** — a callout scene ending no longer terminates a live
  pursuit; the pursuit-end path now carries an origin guard.
- **CUS-11** — prison-guard handover fixed: both booking sites run
  the full release sequence and the pair walks away at fade-in.
- **Mimic Side re-wire** — the row now flips the live formation
  mid-stop, matching the PC originals' live behaviour.
- **Parking Ticket** — new Vehicle menu action filing through the
  shared citation path and the CompuTeLink parking offences.
- **Speedgun (VST-14)** — on-foot speed check on the Tools page,
  sharing the radar's readout and capture machinery.
- **PUR-02** — multi-suspect pursuits: up to 4 suspects, per-suspect
  state with a shared pursuit shell, first-latched primary, charges
  filed once at the final suspect; same-scene joins only.

Reports: `docs/reports/PUR14-GUARD-REPORT.md`,
`docs/reports/CUS11-HANDOVER-REPORT.md`,
`docs/reports/MIMIC-SIDE-REWIRE-REPORT.md`,
`docs/reports/PARKING-TICKET-REPORT.md`,
`docs/reports/SPEEDGUN-REPORT.md`,
`docs/reports/PUR02-MULTI-SUSPECT-REPORT.md`.

**Refreshed 2026-11-14 — same version, new build.** The release
assets were replaced with build `fee4328d` (1,114,112 B, ModuleId
`5d3257b0`), which stacks the whole 2026-11-13/14 queue on top of
the `cb95a0cd` refresh:

- **SirenEditor bridge (both plugins)** — SirenEditor's *Save to
  LSPDNX* now writes a config straight into LSPDNX's settings
  folder, expanded per bound model as `dls-<model>.xml`
  (protocol v1.1: if a target already exists, the first press
  writes nothing and asks; a confirmed overwrite keeps the old
  file as `dls-<model>.xml.bak`). The editor asset on this
  release is likewise refreshed to build `78d7569f`, stacking
  the bridge client, the overwrite-ask flow and the two
  retirements below. Reports:
  `docs/reports/SIRENEDITOR-BRIDGE-REPORT.md`,
  `docs/design/SIRENEDITOR-BRIDGE-BRIEF.md`,
  `docs/specs/SIRENEDITOR-BRIDGE-AMENDMENT-1.md`.
- **`pullover=` retired** — the per-stage pullover gate is gone
  from both plugins: the attribute is legacy-accepted in old
  files, ignored, and never emitted. Traffic-stop initiation is
  now gated on the siren **sounding** (engaged and not muted),
  one rule in DLS-On and DLS-Off alike, and the 14 embedded
  defaults were stripped of the attribute. Reports:
  `docs/reports/PULLOVER-GATE-REMOVAL-REPORT.md`,
  `docs/reports/PULLOVER-DEFAULTS-STRIP-REPORT.md`.
- **`yield=` retired** — the same retirement on both sides:
  legacy-accepted, ignored, never emitted; the editor no longer
  writes the act-as-if flag, and LSPDNX's internal
  effective-state consumer is removed (stop logic reads the
  plain siren state). Report:
  `docs/reports/YIELD-REMOVAL-REPORT.md`.
- **Take Out of Vehicle** — the Custody Place row becomes *Take
  Out of Vehicle* for a seated subject: he leaves the seat and
  custody is kept. Report:
  `docs/reports/TAKE-OUT-OF-VEHICLE-REPORT.md`.
- **Kneel / Sit / Get Up orders** — new Custody rows 9–11 hold a
  subject kneeling or sitting (gender-correct clips proven from
  the port's own data) until a movement verb or Get Up releases
  him. Report: `docs/reports/KNEEL-ORDERS-REPORT.md`.
- **Backup mechanics programme** — items 1–12 plus a
  docs-corrections pass: response speeds by code (30 / 20 /
  13 m/s), arrival ramp, partner guard, chase stacking, spawn
  placement and distance, air anchor and dismiss fly-out,
  occlusion-aware respawn, intercept driving, tactic lite,
  slot/EMS composition — and **Code 2 backup now runs lights
  on, sound off** (the Ultimate Backup model). Reports:
  `docs/reports/BACKUP-MECH-*.md`; living reference:
  `docs/reports/BACKUP.md`.
- **FEATURES.md re-pinned** to this build and fully updated:
  the Phase 4 lighting model, the bridge, both retirements and
  everything above are listed there as built / source-reviewed
  with hardware acceptance pending — no new ✅ without a
  hardware pass.

- **Phase 4 — SirenEditor config format.** LSPDNX lighting now
  reads the SirenEditor format: stages are declared per config and
  truly 1-based, cars boot with the siren OFF, tap D-pad Left turns
  the siren on and cycles stages (always entering at Stage 1,
  wrapping at the last), hold D-pad Left turns it off, hold D-pad
  Down toggles mute. Per-stage `pullover=`, `mute=` (tri-state:
  forced on / forced off / auto), `brightness=` 0–1000 with the
  corona compose, and the Breathe forcer (lights hold while on
  foot) are all honoured. Fourteen embedded defaults cover the
  fleet; `yield=` governs only LSPDNX's internal siren state.
  Reports: `docs/reports/PHASE4-MIGRATION-REPORT.md`,
  `docs/reports/PHASE4-YIELD-CORRECTION-REPORT.md`,
  `docs/reports/PHASE4-SIREN-ENGAGE-REPORT.md`,
  `docs/reports/PHASE4-BREATHE-HOLD-FIX-REPORT.md`.
- **Boot hang bisected and fixed.** The Phase 4 line initially hung
  at the online transition; the bisect series and the boot fix are
  in `docs/reports/PHASE4-HANG-*.md` and
  `docs/reports/PHASE4-BOOT-FIX-REPORT.md`.
- **Megaphone page.** A new menu page, last in the page cycle:
  eight spoken lines (pull over, warnings, clear the area, arrival
  announce) played through the game's own speech with megaphone
  treatment, on duty. Report:
  `docs/reports/MEGAPHONE-PAGE-REPORT.md`.
- **Button glyphs.** Drawn menu surfaces now show real controller
  glyphs (PNG assets loaded at runtime) instead of text tokens.
  Reports: `docs/reports/BUTTON-ICONS-REPORT.md`,
  `docs/reports/BUTTON-ICONS-ASPECT-REPORT.md`.
- **Siren sound — final model.** An LSPDNX tone engine (full
  takeover with a Wail/Yelp/Priority ladder) was built and then
  removed again by decision: the shipped model is the game's own
  tones, with LSPDNX controlling engagement, stage and mute only.
  While muted, tapping D-pad Down now brings the sound back at
  Wail. Reports: `docs/reports/TAKEOVER-TONE-CYCLE-REPORT.md`,
  `docs/reports/TONE-LAYER-STRIP-REPORT.md`,
  `docs/reports/CYCLE-TONE-REPORT.md`,
  `docs/reports/MUTE-TOGGLE-RELIABILITY-REPORT.md`.
- **Menu gates + prompt suppression.** While any menu is open
  (LSPDNX's or the MG menu), D-pad Left/Down no longer reach the
  car's systems — no stage cycle, no tone or mute change, including
  presses already in flight when the menu opened and the LB combos.
  The character-selector prompt pair that leaked while holding
  D-pad Down in the driver's seat is suppressed through the game's
  own script flag. Reports: `docs/reports/MENU-GATE-AND-PROMPTS-REPORT.md`,
  `docs/reports/DPAD-DOWN-BLOCK-REPORT.md`,
  `docs/reports/DPAD-DOWN-BLOCK-2-REPORT.md`.

**Bundled asset — SirenEditor v1.0** (`sireneditor.nro`,
SHA-256 `7045a5bc…`, 307,200 B): the companion editor for the
siren behaviour file — three-page menu (Config / Stage / Lights),
live preview, per-stage Breathe, per-light colour and brightness
0–1000, editing the same config format LSPDNX now reads. Its
source-review programme is closed; its hardware acceptance
(SE-F03) is still open.

## v0.9.3 — 2026-10-30

The accumulated line since v0.9.2, under the new version designation.
Every scope below went through StarkillerVv's scope-by-scope
source-review audit (the post-v0.9 audit programme, now closed at
source-review level); each carries its own report in `docs/`.

- **DoorLock fixes (D-series).** Cell-aware door identity: two
  doors whose positions quantize to the same engine cell are
  detected and logged instead of silently aliasing; split records
  (the same physical door held under two keys) are detected and
  logged, never auto-healed; lock/unlock enforcement aims at the
  key-verified live door position; a door first seen as an
  unstreamed dummy completes its apply when it resolves live.
  Report: `docs/reports/DOORLOCK-FIXES-REPORT.md`; audit:
  `docs/audits/DOORLOCK-AUDIT.md`.
- **Dispatch card background reverted.** The callout offer card —
  and the two Code 4 cards that share its post — post with the
  game's original background again; the dark-blue background that
  shipped in v0.9.2 does not ship in this build. Report:
  `docs/reports/DISPATCH-CARD-REVERT-REPORT.md`.
- **Traffic-stop flee/compliance replacement.** The scenario roll
  is replaced by conditions first, dice last: a wanted driver
  flees by car, deterministically, with no dice; ordinary
  non-wanted drivers keep a 3% residual flee chance (2.4% by car /
  0.6% on foot — an invented figure, labelled as such in the
  code). Behind a trait gate (the driver carries a firearm and is
  unlicensed, wanted, or felony-warranted) a shoot-and-flee
  outcome replaces the plain flee: its main branch is firing from
  the car while fleeing, with shoot-then-flee on foot and an
  aim standoff as the minority branches. The firearm persona
  model behind the gate (carries / licensed, derived from the
  persona seed) also surfaces on the CompuTeLink persona page
  ("Firearm licence: Valid / None") and in the stop's question
  set ("Is there a firearm in the vehicle?"). Report:
  `docs/reports/FLEE-COMPLIANCE-REPORT.md`.
- **Post-audit persistence delta.** Four persisted-value reads now
  validate as unsigned before narrowing (the licence and
  case-state words, the Traffic Manager store selectors, the
  Backup store unpack). This is a scoped delta only — it does not
  complete persistence hardening; further narrowing sites remain a
  recorded open follow-up. Report:
  `docs/reports/POST-AUDIT-V2-REPORT.md`.
- **Shots-fired reporting grounded on observation (F1/F2).** The
  journal still records the selected scenario outcome at
  selection, but the "shots fired" feed lines now post only when
  firing is actually observed (`IS_PED_SHOOTING`) — the car branch
  through the pursuit's observation watch, the foot branch through
  its own bounded poll. Report: `docs/reports/FLEE-REPORTING-FIX-REPORT.md`.
- **Flee-foot remedy (F5).** The shipped leave-vehicle +
  smart-flee pair could never execute as a pair (a second scripted
  task flushes the first's queued event), so flee-foot drivers
  mostly drove off. The remedy issues the leave alone and gates
  the smart flee on exit confirmation, supervised by state that
  outlives the stop and the pursuit; a custody claim stops a
  supervisor before any flee is issued, and a 3,500 ms timeout
  degrades to a possible vehicle escape (documented, never a
  guaranteed foot flee). Report: `docs/reports/F5-REMEDY-REPORT.md`;
  closeout trace: `docs/reports/F5-CLOSEOUT-TRACE.md`.
- **Custody transport F-1.** The escorted-handoff un-commit tail
  no longer fails a whole prison-bus batch when the removed
  prisoner was the last unseated one: batches with prisoners
  already aboard complete, and batches still loading resume.
  Report: `docs/reports/TRANSPORT-F1-FIX-REPORT.md`; audit:
  `docs/audits/TRANSPORT-AUDIT.md`.
- **Tier 4 F-1.** The two pilot sheets' longest beats exceeded
  the choreography format's own per-beat ceiling, so the sheets
  failed their own self-test; the beats are trimmed to the
  60,000 ms ceiling (the ceiling itself is unchanged). Hostage
  Situation's sheet now sums 164 s, Drug Transaction's 175 s,
  both under the 240 s cap. Report:
  `docs/reports/TIER4-F1-FIX-REPORT.md`; ownership audit:
  `docs/audits/TIER34-OWNERSHIP-AUDIT.md`.
- **Frisk illegal-carry discovery (Scope 2).** When a pat-down
  succeeds on a driver who carries a firearm without a licence,
  the find is the firearm itself and the station log marks the
  discovery `firearm=unlicensed`; licensed carriers and
  non-carriers frisk exactly as before, and the random-item path
  is unchanged. Knowledge only: nothing is charged, filed or
  recorded automatically — the charge, where the officer wants
  one, goes through the manual File Charge flow as always.
  Vehicle search is not integrated (deferred). Report:
  `docs/reports/SCOPE2-FRISK-DISCOVERY-REPORT.md`.
- **Booking-confirmation headlight suppression (Scope 3).** The
  seated booking-confirm press (D-pad Right) no longer also fires
  the headlight tap: while the booking confirmation is live, a
  read-only custody predicate suppresses the headlight
  classifier's classification of that press. Ordinary headlight
  input is unchanged at all other times. Report:
  `docs/reports/SCOPE3-G02-FIX-REPORT.md`.

Build: 987,136 B, SHA-256
`748260fb457522122997f50a28dfd4c419aaded37fd8463e12da077f3760de7f`,
ModuleId `5346449a1a2b961885e57879fbf97a96560b591c`.
Lineage: v0.9.2 (`b599a078`) through the DoorLock fixes, the
dispatch-card revert, the flee package, the post-audit delta, the
F1/F2 and F5 fixes, the Transport and Tier 4 F-1 corrections and
correction Scopes 1–3 (Scope 1 was comment-only and changed no
binary), to this candidate.

Status: pre-release. Built and gated (audits 5/5, signature PASS,
post-checks PASS, boot self-test census 181); the source in this
repository reproduces this exact NRO byte-for-byte. Every scope in
this release holds a source-review GO; cumulative Switch hardware
acceptance is HOLD — everything past the `71984a4b` pin, this
release included, is hardware NOT TESTED. Branches that cannot be
deliberately staged stay NOT FORCED: untested, never counted as
passed.

## v0.9.2 — 2026-10-29

The accumulated line since v0.9.1, under the new version designation.

- Welcome-screen version badge now reads `v0.9.2`
  (`kWelcomeVersion`, `src/core.cpp` only — the chrome-blue chip is
  unchanged). Build report: `docs/reports/V092-BADGE-REPORT.md`.
- **Custody — Transport Options 1+2.** Escorted handoff: the
  transport driver walks each prisoner to the vehicle (grab, walk to
  a rear door point, shipped enter/warp/confirm ladder), with a
  progress sampler and a silent per-prisoner fallback to the direct
  load if the escort stalls. Prison bus: at 2 or more prisoners a
  prison bus is dispatched from the nearest bus station (Paleto Bay
  or LSIA) instead of the van — seat count read from the vehicle
  itself at first spawn, per-passenger booking on delivery, whole-job
  cancel. Report: `docs/reports/TRANSPORT-OPTIONS12-REPORT.md`.
- **Tier 3 callouts — all 9 startable.** Traffic Stop Backup,
  Traffic Stop Backup 2, Traffic Stop Backup 3, Traffic Stop Backup
  Required, K9 Backup Required, Prison Transport, Ambulance Escort,
  Injured Cop and Officer Shootout are real callouts now, each
  dispatching its own package of Backup units anchored at the scene.
  Report: `docs/reports/TIER3-CALLOUTS-REPORT.md`.
- **Tier 4 choreography — Build 1.** The scene Director (beat sheets
  as data, run on the scene tick, with per-beat timeouts and an
  interruption contract) plus the first two sheets: **Hostage
  Situation** (grade 2 — true synchronized-scene interlock, with
  grade-1 fallback twins) and **Drug Transaction** (grade 1 — its
  clip census found no synchronized exchange in the game, so the
  twins are the sheet). The other 48 Tier 4 callouts remain locked
  for later batches. Report: `docs/reports/TIER4-CHOREOGRAPHY-REPORT.md`;
  design: `docs/design/CHOREOGRAPHY-PREP.md`.
- **Dispatch card background.** The callout offer card — and the two
  Code 4 cards, which share its post — now posts with a dark-blue
  background (`HUD_COLOUR_MENU_BLUE_EXTRA_DARK`); icon, title,
  lines, keybind glyphs and lifetime are identical. Report:
  `docs/reports/DISPATCH-CARD-REPORT.md`; semantics:
  `docs/specs/DISPATCH-CARD-SEMANTICS.md`.
- **ID card.** Asking for ID at a stop now also posts LSPDFR's
  STATE ISSUED IDENTIFICATION card on the genuine handover —
  `char_multiplayer` icon, the persona's name as subtitle and blue
  body line, and the gender / born line under it, from the persona
  the records system already carries. Report:
  `docs/reports/ID-CARD-REPORT.md`.

Build: 966,656 B, SHA-256
`b599a078416435b142e9d2d86ec9a02a2d3f9cbd931c274e87bbc83a6352fa2b`,
ModuleId `112afc0ec2562bde93af48f27cf91a4dea907489`.

Status: pre-release. Built and gated (audits 5/5, signature PASS,
post-checks PASS, boot self-test census 172); the source in this
repository reproduces this exact NRO byte-for-byte. Features are
hardware-verified up to the `71984a4b` pin (v0.9); everything
accumulated since — this release included — awaits StarkillerVv's
source reviews and the consolidated Switch pass. Branches that
cannot be deliberately staged stay NOT FORCED: untested, never
counted as passed.

## v0.9.1 — 2026-10-29

Welcome-screen version badge.

- The welcome screen (the mod's home page at launch) now shows the
  version as a chrome-blue badge chip under the "Welcome to LSPDNX"
  hero — band blue (32,98,170) with the light-blue (140,200,255)
  hairline, version centred in white — replacing the old small dim
  "v0.1 Preview" line.
- Version designation: `kWelcomeVersion` is now `v0.9.1`.

Nothing else changes: this build is v0.9 plus the badge
(`src/core.cpp` only). Build report:
`docs/reports/V091-WELCOME-BADGE-REPORT.md`.

Build: 937,984 B, SHA-256
`2a8411bbfb4a2f1231252d9728b8fd8b1c50e7070e6e5e740b25a41def80bcd5`,
ModuleId `594febce36d9e44aac7440d16bba1da4e30d60e9`. Same size as
v0.9 — verify the SHA-256, not the size.

Status: built and source-verified (audits 5/5, post-checks PASS,
self-test census unchanged at 169). The only hardware check is
visual — boot and confirm the blue v0.9.1 badge under the title.
Like v0.9, this release precedes the consolidated hardware pass for
the accumulated changes since `71984a4b`.

## v0.9 — 2026-10-29

First release. The complete mod: station-gated duty (16 agencies, 30
loadouts, 11 stations) with civilian snapshot/restore, Police Locker
and Vehicle Selector, DLS lighting on stock cars, traffic stops and
Stop The Ped interaction, Speed Radar and ALPR, custody and station
booking, the CompuTeLink computer with citations and court, Traffic
Manager and DUI checkpoints, DoorLock, 83 playable callouts plus 14
Tier 2 chase callouts, backup and services, auto-panic, pursuits, and
journaled persistence throughout.

Build: 937,984 B, SHA-256
`9a992f69df794c474da83b3b0cbc8df7b6e704c837e2afc1943ebe759af1effe`,
ModuleId `051439fe02d60db30fda7b1d6aeee2d4e056904a`.

Status at release: built and source-reviewed (deep gameplay audit
G-01 to G-14 closed at source level); the feature set is
hardware-verified on Switch up to `71984a4b` (the build FEATURES.md
is pinned to), and the accumulated changes since that pin await the
consolidated hardware pass.

## v0.8 — 2026-10-25 (released 2026-10-29)

Build `71984a4b` — the build FEATURES.md is pinned to, released
retroactively so the release history is complete before v0.9.

- The complete phase-built feature set (duty/locker, DLS, traffic
  stops, custody, CompuTeLink and court, Traffic Manager, DUI
  checkpoints, DoorLock, callouts, backup, EMS, auto-panic,
  pursuits).
- The `main.cpp` split into 15 units — pure code motion, self-test
  counts identical.
- The duplicated-table fix: one definition per table
  (1,019,904 B → 921,600 B); all ten generators emit the
  single-copy form.

Build: 921,600 B, SHA-256
`71984a4bb6e444b034ef85d4d8c990c89fb38b8e15c6911caa3817134c1aa45c`,
ModuleId `3220d858e638f4b60eac43175640479922ced22b`.
Source: the `release/v0.8` branch snapshot (tag `v0.8`), which
builds byte-identical to the shipped file.

Status: structure-only changes over the hardware-tested line in
FEATURES.md; this binary's own spot-check boot was folded into the
later consolidated hardware pass and is still outstanding.

## v0.7 — 2026-10-25 (released 2026-10-29)

Build `5fafac50` — the last build before the `main.cpp` split,
released retroactively.

- The complete phase-built feature set in a single 45,056-line
  `src/main.cpp`.
- Final change: the DLS stage 0–2 lag fix (station-log throttle,
  siren line on state change only, pin-block cache).

Build: 892,928 B, SHA-256
`5fafac50d8aa00b121711172e9e42185fe33d7c310aa2e6a00110020fc4a7e0d`,
ModuleId `a6d65a8d5ab0d54d8562210879509373ec69d503`.
Source: the `release/v0.7` branch snapshot (tag `v0.7`),
reconstructed from the split campaign's preserved pre-split
source and verified to build byte-identical to the shipped file.

Status: hardware-tested — StarkillerVv's "Lag fixed!" verdict,
2026-10-25.
