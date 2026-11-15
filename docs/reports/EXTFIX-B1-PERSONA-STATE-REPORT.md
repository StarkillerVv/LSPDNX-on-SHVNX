# EXTFIX-B1 — "One home per fact" (persona-bound state)

Extended-scan fixes, Build 1 of the programme. StarkillerVv's order:
fix G-D2→G-D4 (done, `da6f39cf`), then everything from the extended
scan. This build closes master rows **X-1, X-4, X-6, X-10** at source
level, plus the **fail-to-provide** amendment (his pick 2026-11-14:
"Add it — refusal is its own offence", Traffic Policer model).

## Candidate

- **SHA-256: `60024d5b4cf8c6c7ff9ccbd8a9e642cab534b3ed2fd66d1c6a6a0c7bd942fb27`**
- Size: 1,138,688 B · ModuleId `8ff5f06398ed5ecdebfb423501fbeb8f0e4af35f`
- Base: `da6f39cf0f1167c97cd1afc89d58892383427ef6b0619e56a1bf815eedd34009`
  — the untouched tree was clean-built first and reproduced the base
  byte-for-byte before any edit. Badge v0.9.4.
- **⚠ SIZE COLLISION: 1,138,688 B is the SAME size as the base
  `da6f39cf`.** The two NROs are indistinguishable by size — verify
  SHA-256 before copying to the SD card.

## Gates

- Fingerprint audit 5/5 · signature audit PASS · post-checks PASS.
- Clean build == incremental build (identical SHA-256 above).
- Self-test census **116 — delta 0**. Every new pin lives inside an
  existing self-test body (RecordsSelfTest, ToolsAlprSelfTest,
  StopOffencesSelfTest), so no new Check call sites exist. The
  ensure-and-generate decision has **no new pure seam** to pin: it is
  PersonaEnsureSlot's existing Gate A/D plus a ready check, exercised
  only against live entities — stated plainly rather than padded.
- Host suite **162 passed / 0 failed** — reported plainly: the suite
  covers the pure DLS decision functions only. This build's paths
  (impairment, contraband, custody, pursuit, ALPR) are proven by the
  hardware rows below, not by the host suite.

## X-1 · Impairment lives on the persona

- `PersonaRec` gains `impairBac` / `impairDrugs`, **live-record only**
  — decided from the record's own field discipline: the durable LXP7
  layout carries state other systems *write* and must outlive the
  session (licence, wanted, arrests). Impairment is a generation
  trait, in the carries/firearmLicensed class, which also live only
  on the live record; Traffic Policer's own per-ped dictionaries are
  session state too. **No durable field, no saved-format change —
  existing saves are untouched.**
- Rolled **once** in `GeneratePersona`, from the shipped stop
  distribution translated faithfully into levels by the pure
  `PersonaImpairFromRolls`: draw ≥ 85 → BAC 8 + [0,8) (0.08–0.15);
  70–84 → 3 + [0,5) (0.03–0.07); else 0; drugs = independent 20%.
  Same four draws, same order, same fail-sober-without-probe idiom.
- `StopRollImpairment` is now a **read**: it latches the persona's
  levels into the stop/contact cache. If the persona is reserved but
  not yet generated it does **not** latch — the core tick generates
  within a beat and a later press reads the real truth instead of a
  latched sober. All existing readers (breathalyzer, swab, drinking
  question, checkpoint verdict via the cache) work unchanged.
- `StopBegin` no longer wipes a walk-up contact's test truth:
  `breathDone` / `swabDone` (and the refusal latch, below) transfer
  when the contact was this driver; the levels themselves never
  needed transferring — they are the persona's.
- The DUI checkpoint's seeding is now a **writer**:
  `PersonaForceImpairment` (the Traffic Policer setter's shape)
  forces values onto the persona through the checkpoint's existing
  gate (hour incidence %, kind bands, BAC bands — unchanged).
  Deliberate consequence, stated: a gate **miss writes nothing** —
  the driver's generated truth stands, where the old code pre-empted
  the stop sober. A hit's values now outlive the checkpoint.
- Callout DUI variants (B-8) force over-limit values at scene
  creation (`CalloutFinishAccept`, BAC = the shipped forced band
  8–15, generated drug truth preserved): A4 variant 0 with its
  plan-time intoxication roll, A1 variant 4. `CalloutBreath` now
  **reads the subject's persona**; re-tests agree with each other
  and with a later traffic stop. The per-press roll survives only as
  the no-persona fallback (pool full / ped gone).

## Amendment · Fail-to-provide (Traffic Policer model)

Source facts (TP 2025 source, on disk): `Traffic Policer.ini`
`FailToProvideChance=15` — "chance to determine if a person gives a
valid sample of breath"; `Breathalyzer.cs:208` rolls it **ahead of
every level branch** (sober drivers refuse too), the reading becomes
−1, and readings are **cached per ped forever** — a permanent trait.
TP's surface is the notification "The person failed to provide a
valid breath sample." **The drug swab is NOT coupled**: DrugTestKit
has no fail mechanic anywhere; the refusal is breath-only.

- Persona trait `impairRefuses`, rolled as the fifth draw of the
  generation pass through the pure gate `PersonaImpairRefuses`
  (draw < 15 ≡ TP's Next(1,101) ≤ 15). It never re-rolls.
- `StopBreathalyzerCore`: a refusing driver yields the **refusal
  outcome instead of a reading** — feed line "Breathalyzer: failed
  to provide a valid sample", journal EV_BREATHALYZER code 3,
  stations log `result=refused` (no BAC segment — no reading
  exists). `breathDone` is set (the attempt is spent; repeat
  presses report the same refusal, TP's cached −1).
- Offence picker gains row 16 **"Fail to Provide Sample"** ($1000,
  the dataset's own price), new evidence kind `kOffFailToProvide`,
  detected off the encounter's refusal latch. Appended last — every
  shipped offence id keeps its number.
- **Dataset entry, disclosed precisely:** the Lucianboi pack DOES
  carry the offence — as misdemeanour **charge 185,
  "(M)Failure/Refusing to Provide Blood or Breath Sample"** ($1000).
  The picker's currency is citations and the citation table carries
  **no** fail-to-provide entry, so the row files under the closest
  DUI-family citation, **45 "Driving under the Influence
  (VEH § 23153)"** — the same shape G-D3 used for Revoked — and
  charge 185 stays reachable through CompuTeLink's File Charge.
- Consistency guards: the **DUI - Alcohol picker row no longer
  detects off a refused attempt** (no reading was obtained), and the
  **checkpoint DUI verdict's alcohol leg requires a real reading**
  for the same reason. The refusal is its own offence, never a DUI
  pass.
- Scope line, deliberate: the callout page's breath verb is not
  refusal-wired — the amendment scoped the refusal to the stop UI,
  and callout scenes are authored encounters.

## X-6 · Contraband exists

- `PersonaSeedContraband(seed)`, derived at generation in the
  firearm-trait idiom (seed-derived, no durable field): category
  bitmask — bit 0 drugs, bit 1 illicit goods; a carrier holds one
  category, sometimes both.
- **Rate disclosure:** the p-files give **no** contraband rate (PC's
  per-ped list is proven, its rate is not). Per the brief, the rate
  is the firearm-carry rate's class: **1 in 8**, on residue 3 —
  deliberately different from carry's residue 5, so the two traits
  are independent dice.
- The Questions page's over-denial branch is unchanged code, now
  live. Search rolls are **seeded** by the truth (before → after):
  - Frisk: **25% → 60%** per press when the subject carries.
  - Vehicle search: **20% → 50%** per compartment when the car's
    driver carries (coupled stop's driver, or the standalone car's
    seated driver with a resolved persona; no driver → flat rate).
  - Backup K9 indication follows both, preserving its stated
    "same odds as a hand find, by construction" invariant.
  - Clean personas keep today's rates exactly. The callout K9
    deterministic scene latch is untouched (scenes stay authored).

## X-4 · Write paths generate

- One helper, `PersonaEnsureGenerated`: ensure **and** generate
  synchronously (the shipped generator, G-D2 mix included — no
  second generator). −1 is a genuine failure only (pool full / ped
  gone). Read paths and the API handlers keep the lazy form.
- Adopted at: the callout threat-sweep flee write (PersonaEnsureSlot
  swapped — first-contact A2/A7/A4 flees now take wanted); a **new
  write at the stage-22 unlatched-escape site** (was: no write site
  at all) mirroring the sweep's live + durable wanted; the pursuit
  charge/wanted writers (`PursuitForceSuspectPersona` refreshes the
  suspect's slot + seed under Gate C; the wanted writer's durable
  half now **logs** its genuine failure, like the charge writer
  always did); and the custody seed link (`CustodyEntryLink`
  generates the entry's own ped when ungenerated; Gate C unchanged).
- Booking's refusal now **logs its reason**:
  `record-refused-noseed` / `record-refused-store` custody lines at
  the refusal, on top of the callers' existing feed lines.

## X-10 · ALPR stamp mirrors live

- The stamp's field set is factored into the pure
  `ToolsAlprStampValues` (6 → wanted; 7 → licence 1; 8 → 2;
  9 → 4; 10 → 4), consumed by **both** the durable stamp and the
  new live mirror, so they cannot diverge in what they carry.
  (Flag 10's truth source is licence 5 but the shipped stamp
  writes 4 — a pre-existing wart, preserved verbatim, out of
  scope.) The G-D1 migration keeps its wider set (licence +
  suspension months) on the bind path; the live record has no
  suspension field and the stamp writes none.
- When the stamp lands for a seed with an already-resolved live
  persona, the same fields mirror into it in the same call.

## Self-test pins added

- RecordsSelfTest: contraband derivation (determinism, seed 0 → 0,
  values within the two category bits, carrier count over seeds
  1..800 in [60,140] around 1-in-8); impairment bracket edges
  (69/70/84/85/99, bands 3/7/8/15, drug edge 19/20); fail-to-provide
  gate edge (14 refuses, 15 does not).
- ToolsAlprSelfTest: the stamp field set (6/7/8/9/10/0/5).
- StopOffencesSelfTest: count 17; the fail-to-provide row's
  evidence kind, $1000 fine, and citation mapping 45.

## Manifest diff vs `lspdnx-src-da6f39cf.zip` (14 files)

api.h · backup_pursuit.cpp · callouts.cpp · compulite_tables.h ·
core.h · core_types.h · custody.cpp · duty.cpp · ped_menus.cpp ·
pullover.cpp · pullover.h · records_computelink.cpp · tools.cpp ·
traffic_manager.cpp. No build scripts, no tools, no other files.

## Hardware rows

- (a) Breath-test a driver, end the stop, stop him again — same
  reading family, no sober↔drunk flip.
- (b) Walk-up contact test → formal stop on the same man — no
  re-roll, the test stands (no second breath test needed).
- (c) DUI callout (MVA intoxicated / drunk disturbance) — the
  driver tests over the limit.
- (d) A contraband driver over-denies at the Questions page
  ("I don't actually have one..." class answer) and searches find
  noticeably more often on him; clean drivers search as before.
- (e) Flee a callout as first contact — he is wanted afterwards
  (check him in CompuTeLink). Same for an unlatched stage-22
  escape.
- (f) Fail-to-provide: breath-test drivers until one refuses
  (~1 in 7) — feed shows "failed to provide a valid sample", the
  picker's **Fail to Provide Sample** row shows detected and
  files; the same man refuses at every later stop; a refused
  test does **not** light the DUI - Alcohol row.
- Bring stations.txt + selftest.txt (passed=8 expected).
