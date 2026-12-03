# XSCAN CHAIN REPORT — the rest of the extended-scan queue (2026-11-16)

**Outcome: no new candidates were built, because there is nothing
left to build.** Every ranked §1 row in the chain's queue was
already closed by the extended scan's own fix programme on
2026-11-14 — seven builds (B1–B7) on top of the G-D build, plus a
post-programme residue fix (Delta 10) — and carried through every
stack since (owner binding → resolution-fix programme → merged
display) into the current tip. The queue picture in the brief was
stale in the same way the G-D picture was that morning: the
master's §1 text reflects its frozen basis `f6254e79`, which
predates the programme; the master's Appendix (Deltas 3–9) and its
Programme Reconciliation record the closures. Rebuilding any row
would either reproduce identical bytes or gratuitously rewrite
working, self-test-pinned code, so each row was verified
seam-by-seam against the **current** tree instead, exactly as the
brief's reconciliation rule prescribes.

## Final tip (unchanged)

`f5fa285d` — SHA-256
`f5fa285d7cc4138167f66cbddb294f6ab8321502292504e308f00fc54042ac84`,
1,261,568 B, ModuleId `96c96bb7e0012833f535d8ae738d0fb6e3fecfd8`.
Source ZIP `lspdnx-src-f5fa285d.zip` (SHA-256 `2fee75cd…`) stands
as delivered. No candidate prefixes were minted in this chain.

## Base gate (untouched tree)

- `build.sh`: fingerprint audit **5/5**, signature audit **PASS**,
  post-checks **PASS**, output **byte-identical to the base**
  (SHA-256 above).
- Host suite: **182 passed, 0 failed.**
- Self-test census **129 held** (tree untouched; selftest.cpp is
  the base's own).

## Every row accounted for

Programme key: B1 `60024d5b` · B2 `b0ff2f51` · B3 `1b14f680` ·
B4 `e81b9f55` · B5 `6ad273fc` · B6 `ea85b696` · B7 `911233d5` ·
residue fix `56fa00e0`. All citations below are current-tree
(f5fa285d) locations, re-read in this chain.

- **X-1 XD-IMPAIR — already-built-verified (B1).** Impairment
  lives on the persona (`impairBac`/`impairDrugs` core_types.h:45,
  `impairRefuses` :55), rolled once at generation
  (`PersonaImpairFromRolls` duty.cpp:435, called :503).
  `StopRollImpairment` (pullover.cpp:4098) no longer rolls — it
  loads the stop's working copy from the persona (:4104). The
  checkpoint forces through the same home (`PersonaForceImpairment`
  duty.cpp:559; traffic_manager.cpp:2643) and the DUI callout
  ensure-generates its subject (callouts.cpp:4538). One truth for
  stop/contact/checkpoint/callout.
- **X-2 Run Plate — already-built-verified (B2).** Run Plate calls
  the populating consult `ToolsAlprFlagFor` (callouts.cpp:6064)
  and stolen is decided by the pure predicate
  `ToolsAlprFlagIsStolen` = flag == 5 (tools.cpp:233), self-test
  pinned (tools.cpp:422-424). Tree-wide grep: no `alprFlag == 1`
  survives anywhere.
- **X-3 G-D1 reach — already-built-verified (B2).** Scene
  creation binds in `CalloutFinishAccept` (callouts.cpp ~4548):
  every scene vehicle with a seated driver is ensure-generated
  and bound through the shipped `VehRecApplyDriverOwner`
  decision (records_computelink.cpp:769; refusal pins :875-891).
  Stolen protection stands three ways (post-plan ordering, the
  sweep's stolen skip, the decision's own refusal).
- **X-4 XD-SEEDGAP — already-built-verified (B1).**
  `PersonaEnsureGenerated` (core.h:1310; duty.cpp:540) ensures
  AND generates; the write paths use it — callout flee write
  (callouts.cpp:6996, with the X-4 comment), the stage-22 escape
  write (callouts.cpp:7630), DUI subjects (:4538, :5073),
  pursuit writers (backup_pursuit.cpp:8416), custody seed link
  (custody.cpp:464).
- **X-6 XD-CONTRABAND — already-built-verified (B1).**
  `contraband` is derived at generation from the seed
  (duty.cpp:490, `PersonaSeedContraband`); the Questions
  over-denial branch reads the field (ped_menus.cpp:4299-4309;
  carrier predicate :2712); vehicle search seeds from it (50%
  seeded vs 20% flat, ped_menus.cpp:2736); the frisk draw reads
  the same truth (pullover.cpp:4301-4303).
- **X-7 Pursuit — already-built-verified (B3).** (a) Each
  suspect slot carries its own latch origin
  (backup_pursuit.cpp:8164); the evading charge files from the
  suspect via `PursuitEvadingChargeName(s.origin)` (:7703, used
  :8431-8433). (b) Durable PursuitStats count per suspect at his
  own resolve (:8722-8734, via `PursuitStatsOutcomeFor` :7714) —
  no final-suspect verdict.
- **X-9 Vehicle search — already-built-verified (B4).**
  `VehSearchMemSeedStop` (ped_menus.cpp:2679) seeds the stop's
  fields from plate memory at StopBegin (pullover.cpp:769);
  coupled marks write through to the plate memory whole
  (ped_menus.cpp ~2641, "X-9 write-through"); the searched-bit
  gate answers "Already searched" before any roll (:2731).
- **X-10 XD-ALPRSTAMP — already-built-verified (B1).** One pure
  seam `ToolsAlprStampValues` (tools.cpp:304) feeds the durable
  stamp and the live-persona mirror (tools.cpp ~343-360, X-10
  comment at the site); mappings pinned (tools.cpp:434-438).
- **X-12 Backup crews — already-built-verified (B5), B-4
  excepted.** One loadout binds the unit (`BackupPickLoadout`
  backup_pursuit.cpp:821); crew size rolls inside the loadout's
  NumPeds (`BackupCrewSizeRoll` :834 over `numPedsMin/Max`,
  loadout_tables.h:14); every seat picks its own officer +
  inventory (`BackupPickCrewSeat` :875); arming takes the seat's
  bound inventory index (`BackupArmOfficer` :958) — B-1/B-2/B-3/
  B-5 closed. B-9: `dogModel` is a per-division table field
  (backup_tables.h:48), read at staffing (:1395). B-10/B-7: the
  partner's agency resolves through `BackupResolveAgency` (:603)
  with the HIGHWAY override restored in `BackupAgencyHighway`
  (:579). **B-4 (officer outfit strings) stands open — see the
  decision list.**
- **X-13 XD-PASSENGER — already-built-verified (B4).** Occupants
  (seats 0..2) latch once at arrival into the stop state
  (pullover.h:234-255), each resolving a persona slot; Info rows
  render per occupant behind the Request ID reveal (pure
  presentation predicate, pullover.h:559).
- **X-14 Callout readouts — already-built-verified (B2 + Delta
  10 residue fix).** Check ID reads the subject's resolved wanted
  flag; no ready persona → "ID check: no record available"
  (callouts.cpp:5853), no roll. Open Carry's verdict comes from
  the subject's own carry traits, and the residue half-line is
  closed: the hit clause is the pure predicate
  `CalloutOpenCarryHitClause(carries, licensed, wanted)`
  (callouts.cpp:4807, used :5810) — a non-wanted unlicensed
  carrier is told "No permit.", never a phantom records hit.
- **X-15 Custody seams — accounted for, no build.**
  C-P2-3 is X-4's territory and verified there (custody.cpp:464).
  C-P2-4 (transport commit — custody.cpp:3080, per-prisoner
  commit; the 30 m radius gates eligibility only) and C-P2-5
  (keeper release — the 120 m / 60 s keeper window,
  custody.cpp:2602, :2804, pure due rule :2813) stand as
  **shipped design**, the programme's recorded verdict (Delta
  9); the master specifies no fix shape for either, and none was
  built. C-P2-2 — see the decision note below.
- **X-16 Backup-officer personas — skipped, per the brief and
  the master.** Recorded for completeness; the records layer
  remains blind to backup officers by construction. Fix only if
  a future feature needs officer records — his call, listed
  below.
- **X-17 Store lifetime edges — already-built-verified (B6).**
  The computer's vehicle card re-validates its slot against the
  plate stored with the card (`CompVehSlotOk`
  records_computelink.cpp:264, pins :1090-1091) and fails closed
  to "Vehicle record unavailable" (:2222). Eviction is a pure
  chooser (:233-264): pending cases lock a record, live-held
  seeds are skipped, the LRU-anyway fallback is reported to the
  caller (`tookLiveHeld`) and logged. `RecMirrorStops` (:312)
  re-ensures from the live persona on a missing record and logs
  any store refusal ("rec mirror: stops dropped seed=…", :399) —
  silent loss is gone.
- **G-D picks X-5 / X-8 / X-11** — closed before this chain;
  verified this morning (GD-CHAIN-ALREADY-BUILT-VERIFICATION.md).
  Not re-done.

## Decisions — what the brief listed as owed vs what stands

Two relays landed during this chain; both matched decisions he
had already taken on 2026-11-14. Recorded here so the report
carries one true picture:

- **C-P2-2 (booking counts) — DECIDED, no change.** The tree's
  standing form is his 2026-11-14 Decision 1 (built in B7):
  in `CustodyBookRecord` (custody.cpp:1145) the durable
  arrests +1 lands only when `CustodyHasCharge(seed)` — a kind-1
  charge case in any state (gate at :1153-1163); booking, the
  ensure and the save proceed exactly as before either way. His
  2026-11-16 ruling, relayed to this chain ("Leave it — booking
  counts anyway"), instructed no build and no change; none was
  made. Recorded as decided-allow, standing form unchanged.
- **§3 frisk yield — DECIDED (twice, consistently), built.**
  His 2026-11-16 "adopt the PC shape" is his 2026-11-14
  Decision 4, built in B4. Verified seam-by-seam in this chain;
  its own report is XSCAN-S3-FRISK-REPORT.md. The old revoke
  spike (§3) was likewise closed by his Decision 6 in B7 —
  "(F) Hit and Run (Victim Injured)" now carries revokeChance
  100 (compulite_tables.h:259, last field). Contact resistance
  0% stands as deliberate doctrine (no order). The TP-alcohol /
  wanted-divisor / pax-effective figures stand as recorded
  information (PC values partly unverifiable; no order).
- **§2 missing concepts — decided by him and built in the
  programme, not owed.** Licence-consequence expiry (Decision
  2, B7: `kSuspMonthPlaySec` = 600 played seconds per month,
  records.h:179; terms stored as play-clock deadlines, the clock
  persisted in the LXP7 payload with in-place legacy
  conversion). Court memory (Decision 3 as amended, B7:
  `CourtConvictPct` / `CourtPunishMultPct`,
  records_computelink.cpp:625, :630). Fail-to-provide (his
  "Add it", B1: picker row "Fail to Provide Sample",
  ped_menus.cpp:2052, citation 45). Pursuit tactic derivation
  (Decision 5, B3: `PursuitTacticSelect`,
  backup_pursuit.cpp:2528, applied :2583, pinned :10634).
  Mimic catch-up (B6: `kMimicCatchupDist` = 45.0,
  pullover.cpp:140). Per-ped stop memory is X-1 itself.

## Still genuinely owed — his rulings, nothing silent

1. **X-12 B-4 — officer outfit strings.** `outfit=` data exists
   only on freemode entries (loadout_tables.h carries none) and
   backup candidacy excludes freemode models by his standing
   order (backup_pursuit.cpp:719-727). Closes via a doctrine
   ruling or authored NPC outfits — not code alone.
2. **X-16 — backup-officer personas.** No fix ordered; build
   only if a future feature needs officer records.
3. **Court publication scheduling + case identity.** Recorded
   PC diffs (scheduled +1–3 days / +2–9 min publication vs
   on-demand resolution; unbounded XML-string case keys vs the
   seed-keyed 48-slot array). No fix ordered for either.

Recorded residue, not a decision: G-D2 cross-session seed
equality now requires a genuine full-32-bit hash collision
(Delta 2) — the systematic co-location merge is dead.

## Save compatibility

This chain changed nothing, so nothing needed migrating. The
programme's own treatments stand as built: X-1/X-6's persona
fields ride the existing `PersonaRec` (core_types.h:45, 55) with
no store-format change (contraband is seed-derived; impairment
rolls once at generation); the licence-expiry play clock
persists inside the LXP7 payload (word 255, v2 marker) with
legacy saves converting in place; X-7b's stats stayed LXP12
byte-stable.

## Hardware rows (all ride on `f5fa285d`, which he already has)

The whole stack's verdicts remain his, per row: X-1 — the same
driver tests identically at two stops, and a DUI-callout driver
arrives impaired; X-2 — Run Plate on an expired car says expired,
on a stolen car says stolen; X-3 — an MVA driver's car shows him
as owner in the computer; X-4 — a first-contact flee is wanted
afterwards; X-6 — a carrier over-denies at the window and his car
searches hotter; X-7 — a joiner is filed "Evading Arrest", and a
2-arrests + 1-escape pursuit stores won 2 / lost 1; X-9 — search
a car in its stop, meet it later: "Already searched" holds;
X-10 — an ALPR-stamped driver reads the same at the window and
in the computer; X-12 — two-officer units arrive as two different
officers, NOOSE fields up to 4; X-13 — passengers show their own
ID/wanted on the Info page; X-14 — Check ID agrees across
presses; X-17 — an open vehicle card never flips to another car.
