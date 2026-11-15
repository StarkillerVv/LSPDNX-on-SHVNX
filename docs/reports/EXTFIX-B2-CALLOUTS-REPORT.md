# EXTFIX B2 — Callout truth (extended scan X-2, X-3, X-14)

Build 2 of 7 in the extended-scan fix programme (StarkillerVv's
order: fix everything from the extended scan). One theme:
callout verbs and scene setup tell the truth from the records
layer. Three rows, all P5-CONFIRMED in
`~/workspace/lspdnx-parity-audit/extended/EXTENDED-MASTER.md`
(§1 X-2 / X-3 / X-14; detail in p2-callouts.md B-3 / B-4 /
B-1+B-2, verified in p5-bindings.md).

## Deliverable

- NRO: `lspdnx-b0ff2f51.nro` — SHA-256
  `b0ff2f51a282241ff6ec43f59275653a944bbae7a2abc9b407528e9953c602ac`,
  1,138,688 B, ModuleId `810f7c021fb3420970a7a3c60619facfea0d723c`,
  badge v0.9.4.
- Source ZIP: `lspdnx-src-b0ff2f51.zip` — SHA-256
  `a9eb95a3fefa94a5ae47f08b29b5d730ac28f1242d567f1201add102e10d2763`,
  76 entries, same membership as the base ZIP, every file
  verified byte-identical to the built tree.
- ⚠ **Size collision:** 1,138,688 B is shared with the base
  `60024d5b` AND with `da6f39cf` — three builds, one size.
  Verify the SHA-256 before copying to SD; the size proves
  nothing.

## Base discipline and gates

- Base `60024d5b4cf8c6c7ff9ccbd8a9e642cab534b3ed2fd66d1c6a6a0c7bd942fb27`
  (EXTFIX B1): untouched tree clean-built first and reproduced
  byte-for-byte before any edit.
- Fingerprint audit 5/5 · signature audit PASS · post-checks
  PASS · clean build == incremental build byte-identical (cmp).
- Manifest diff vs the 60024d5b ZIP: **exactly 4 files** —
  `src/callouts.cpp`, `src/records_computelink.cpp`,
  `src/tools.cpp`, `src/tools.h`. Nothing else moved a byte.
- Self-test census **116 — unchanged.** Both new pins extend
  existing batteries in their `return false` style
  (ToolsAlprSelfTest, RecordsSelfTest), adding no Check sites.
- Host suite **162/0 — unchanged**, stated plainly: it covers
  the pure DLS decision functions only; none of the three rows
  touches them. These rows' proof is the boot battery pins
  below plus the hardware rows — not the host suite.
- Boot headline stays passed=8 expected (battery contents grew;
  the stage count did not).

## X-2 — Run Plate contradicts itself in one press (callouts B-3)

Two stacked defects in `kCoActRunPlate` (callouts.cpp):

1. **The flag was read, never consulted.** The action created /
   adopted the vehicle record and read `rec.alprFlag` directly.
   The one consult that populates the flag from the record's
   standing truth — `ToolsAlprFlagFor` (tools.cpp) — was never
   called, so a record first consulted by this press always had
   `alprFlag == 0` and the press always answered "no flags /
   Registration checks out", whatever the record's own
   stolen / insValid / regValid fields said.
2. **The stolen test used the wrong code.** Where a flag had
   been populated earlier, the test was `alprFlag == 1` — but in
   the flag's own code space (`ToolsAlprFlagText`) **1 =
   "Registration expired" and 5 = "Stolen vehicle"** (the stolen
   family's own writer uses 5). An expired-registration car was
   announced "Vehicle reported STOLEN", moved A6 v3 to its tow
   stage and unlocked Arrest (Stolen) on A6 v2; a truly stolen
   car printed "Stolen vehicle" in the flag line while the
   verdict said "checks out" and withheld the stolen handling.

Fix, the master's smallest shape:
- Run Plate now probes "existed" the G-D4 way
  (`VehRecFindFor(plate, model)` before the slot call), keeps
  its shipped G-D1 bind, then **calls `ToolsAlprFlagFor`**
  (consult first, as every other reader does — and after the
  bind, the ALPR sweep's order, so an owner flag stamps the
  bound driver), and reads the flag the consult returns.
  `ToolsAlprFlagFor` gained its tools.h declaration (it was
  tools.cpp-internal; the sweep was its only caller).
- Both stolen tests (A6 v3's stage fork, A6 v2's `f[1]` unlock)
  now go through a new pure predicate in the flag space's home:
  `ToolsAlprFlagIsStolen(flag) { return flag == 5; }`, pinned in
  ToolsAlprSelfTest (5 stolen; 0 / 1 / 2 / 10 not stolen). A
  tree-wide sweep confirms no `alprFlag == 1` comparison
  survives anywhere.
- The expired path presents as expired — the flag line reads
  "Registration expired" and the car takes the non-stolen
  branch. The verb's surface, tones and gating are otherwise
  identical (A6 v3 keeps its stolen / not-stolen two-stage
  shape; the readout line carries the expiry fact).

## X-3 — the G-D1 owner fix does not reach callout scenes (B-4)

G-D1's binding reached callouts only through two consult verbs
(Ticket Vehicle, Run Plate), and every scene offering those
verbs is driverless, so the bind no-ops there; the scene
planner bound nothing at creation. Seated-driver scenes (MVA
drivers, A3 v2's unresponsive driver, the seated warrant
subject of A6 v0 desc 50, stop-tableau drivers) kept the
plate-hash stranger as owner through the normal callout flow.

Fix, the master's smallest shape — **one bind at scene
creation**, in `CalloutFinishAccept()` beside B1's DUI forcing
block: for each registered scene vehicle (the scene registry
holds at most two) with a driver actually in the seat, the
sweep ensure-GENERATES the driver's persona
(`PersonaEnsureGenerated` — creation is a write path under
B1's rule; the consult form could never bind here because a
fresh scene driver's persona is never ready yet), resolves the
vehicle's record, and calls the shipped
`VehRecBindSlotVehicleDriver`, which applies the shipped pure
decision `VehRecApplyDriverOwner` — **no new binding logic**,
and the two verb sites are untouched. No ALPR migration at
creation: a record created by this consult starts unstamped
(`alprSet` false), so there is no phantom flag to rescue; the
stop-time bind still migrates, as shipped. A failed ensure
(pool exhausted) leaves the previous consult-time binding
behaviour in place — a soft degradation, never a scene failure.

**Ordering — why the stolen family keeps its stranger:**
1. `CalloutFinishAccept` runs strictly AFTER the whole build
   plan has executed (`CalloutDriveBuild` calls it only when
   the plan is exhausted), so every `kCoFxFlagStolen` effect
   has already created its record, marked it stolen and
   re-asserted the plate-hash owner (`CalloutFlagStolen`).
2. The sweep skips a vehicle whose existing record is stolen
   (`VehRecFindFor` + the record's `stolen` field) *before* it
   ensures a persona or creates anything — the stolen path is
   not merely refused, it is never entered.
3. Even without (2), the shipped decision refuses stolen
   records (`VehRecBindSlotPersona`'s stolen term, and
   `VehRecApplyDriverOwner` itself) — defense in depth.
The stranger survives on stolen scenes three times over.
Boundary, stated plainly: the bind sees who is seated when the
build finishes; a ped seated later by a choreography beat is
covered by the shipped stop / consult binds, not by this one.

## X-14 — two callout readouts assert facts with nothing behind them (B-1 / B-2)

Both sites are in `kCoActCheckId` (callouts.cpp).

**Generic Check ID (B-1).** The verdict was a fresh
`CalloutRand(0,99) < 20` roll, latched in scene scratch; the
subject's persona wanted state was neither read nor written —
the same subject checked clean, then wanted, then clean across
three presses, and a genuinely wanted man read clean 80% of
the time. Now the verb reads the subject's resolved persona
wanted flag through the shipped seam (`FindPersona`, the live
record — generation overlays the durable record onto it, B1's
writers write both, X-10 mirrors the ALPR stamp, so the live
flag is the maintained truth). Read paths stay lazy (B1's
rule): if no ready persona can be resolved, the verb says
"ID check: no record available for this subject." plainly
instead of rolling. `f[1]` latches only on a real wanted;
`f[2]` still latches (the check was performed). The A6 v0
warrant branch above it is authored dispatch fiction and is
untouched, as is its compliance roll.

**Open Carry (B-2, A2 desc 26).** The verdict was an 80/20
roll; the "records hit" half asserted a record that did not
exist, and the tree's own bound carry/licence derivation was
never consulted. The verb now resolves the subject's seed
through the shipped lazy seam (`CalloutPedSeed`) and reads the
pair `PersonaSeedCarries` / `PersonaSeedFirearmLicensed`
(seed % 8 == 5 carries; a carrier is unlicensed exactly on the
% 11 == 0 wanted residue — the shipped model, unchanged):
- licensed carrier → "Permit in order - the carry is lawful."
  → stage 1 (release rows), as before;
- unlicensed carrier → "No permit - and the ID flags a
  records hit." → stage 2, `f[1]` latched, Arrest opens. Both
  halves of the line are now records facts: no permit (his
  unlicensed trait) and a hit (that same trait is his record —
  and the unlicensed population *is* the wanted-residue
  population by construction);
- no carry trait → "No permit on record - the carry is
  unpermitted." → stage 2, `f[1]` latched. The plain
  observation: the officer sees the firearm, the man's record
  holds no permit for it; **no records hit is claimed**;
- no resolvable persona → "No record available to check
  against." and the scene waits at stage 0 — no verdict is
  invented. (In practice the lazy reserve generates on the
  core tick, so a re-press moments later resolves.)

There is no roll left anywhere in this verb — the class sweep
confirms it. Population consequence, stated for his verdict
rather than hidden: verdicts are now per-persona facts, so the
lawful outcome occurs exactly for licensed-carrier personas
(≈ 1 persona in 9) instead of a flat 80% of presses, and the
records-hit outcome for ≈ 1 in 88. The scene's balance follows
the persona population wherever the pair is the dice — the
same trade G-D1/B1 already made for owners and impairment.
Flagged here so the hardware rows below are read with it in
mind.

## Self-test pins

- **Pinned** (inside the existing batteries — census 116
  unchanged): `ToolsAlprFlagIsStolen` in ToolsAlprSelfTest
  (stolen iff 5 across 0/1/2/5/10); the Open Carry trait
  gate's truth table in RecordsSelfTest — seed 5 carries +
  licensed, seed 77 carries + unlicensed (77 % 8 == 5,
  77 % 11 == 0), seed 6 no carry, seed 0 no traits.
- **Unpinnable, stated plainly:** X-2's consult-first ordering
  and X-3's creation bind are entity-bound (live vehicles,
  seats, the scene build); the Check ID / Open Carry verdict
  *mapping* (stage forks, Notify lines) is scene-state bound.
  Their proof is the hardware rows below, not the battery.

## Hardware rows

Boot: selftest.txt should read passed=8, failed=0.

(a) Run Plate on a stolen scene car — the verdict says STOLEN
    on the FIRST press (flag line and verdict agree).
(b) Run Plate on an expired-registration car — the flag line
    says "Registration expired"; the car is never announced
    stolen and does not unlock Arrest (Stolen).
(c) A seated-driver callout scene (an MVA) — afterwards, the
    computer's owner for that car is its driver, not a
    stranger; a stolen-family scene still shows the stranger
    as owner.
(d) Check ID the same subject three times — the same answer
    every time, and it matches his real wanted state.
(e) Open Carry on an unarmed-by-record subject — no records
    claim is made (the line is the plain observation); on a
    licensed carrier the permit reads in order.
