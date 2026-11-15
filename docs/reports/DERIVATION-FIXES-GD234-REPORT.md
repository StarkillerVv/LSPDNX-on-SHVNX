# DERIVATION FIXES G-D2 + G-D3 + G-D4 — Report (2026-11-14)

Order: StarkillerVv, 2026-11-14 — "Fix G-D2 to G-D4" (the three
derivation defects from the compare line's DERIVATION-BINDINGS.md /
DERIVATION-SWEEP-1.md).

**Candidate:** `da6f39cf0f1167c97cd1afc89d58892383427ef6b0619e56a1bf815eedd34009`
**Size:** 1,138,688 B · **ModuleId:** `8715f11a1d4c5b35ec85608906c6545741df8e48`
**Base:** production tip `34647a61` (the untouched tree was clean-built
first and reproduced `34647a61` byte-for-byte before any edit).
**Badge:** v0.9.4 (unchanged).
**Size-collision check:** 1,138,688 B matches NO previously delivered
NRO in `~/workspace` — this build is the only one at its size. Verify
by SHA-256 anyway, as always.

## Gates

- Fingerprint audit 5/5 · signature audit PASS · post-checks PASS
- Clean build == incremental build, byte-identical (same SHA-256)
- Host suite: **162 passed, 0 failed** (unchanged — the fixes touch no
  DLS decision function)
- Self-test census: **116** call sites (was 115). Delta +1 Check2 =
  the new G-D3 pin (`StopOffencesSelfTest`). The G-D2 and G-D4 pins
  live inside `RecordsSelfTest`'s body (the G-D1 pattern), so they
  add no call sites. Boot headline stays `passed=8`.

## Manifest diff vs the 34647a61 source ZIP (9 files)

`src/compulite_tables.h`, `src/core.h`, `src/duty.cpp`,
`src/ped_menus.cpp`, `src/pullover.h`, `src/records.h`,
`src/records_computelink.cpp`, `src/selftest.cpp`, `src/tools.cpp`.
Nothing else. `callouts.cpp` needed no edit (its three consults are
SlotFor-only and pass the vehicle's real model).

---

## G-D2 — Persona identity is per-person now, not per-place

**Was:** `GeneratePersona` (duty.cpp) seeded every ped from
`|round(x) + round(y)|` of where he stood when first ensured.
Occupants of one car got equal/adjacent seeds — same surname ~98% of
pairs (surname reads `(seed/100)%100`), near-identical DOBs — and an
exact collision MERGED two peds into one seed-keyed records identity
(`RecLivePersona` returns the first match; court outcomes landed on
the wrong twin).

**Fix:** the seed is now
`PersonaSeedMix(posSum, modelHash, generationCounter)` (pure, in
records_computelink.cpp beside `PersonaSeedCarries`, declared in
core.h):

```
x = posSum ^ (model * 0x9E3779B1) ^ (counter * 0x85EBCA6B)
x ^= x >> 16;  x *= 0x85EBCA6B;  x ^= x >> 13;
x *= 0xC2B2AE35;  x ^= x >> 16;   (zero result remapped to 0x9E3779B9)
```

- **Collision behaviour:** the counter (a duty.cpp session counter,
  incremented once per generation, never reused) alone guarantees
  separation: distinct counters give distinct pre-finalizer values
  (multiplication by an odd constant is a bijection on uint32), and
  the finalizer is a bijection (xorshift + odd multipliers are each
  invertible), so two peds of the SAME model at the SAME spot can
  never share a seed. The model hash additionally separates
  different people standing together even before the counter term.
- **Constraint (a) — keep-seed-forever:** verified in the ensure
  path. `PersonaEnsureSlot` finds by handle first and only reserves;
  generation is deferred to the core tick, which generates only
  `!ready` records; reclamation (`PersonaReclaimPick`) only takes
  slots whose ped no longer exists. A slotted ped's seed is never
  re-derived. (Standing caveat, unchanged: the pool is handle-keyed,
  so the explicitly-unresolved recycled-handle risk stands as
  recorded — out of this fix's scope.)
- **Constraint (b) — durable stores:** LXP7/LXP8 records are keyed
  by seed and are only ever READ BACK by seed, never re-derived, so
  **no migration is needed and none was made**: every existing saved
  record stays reachable under its original seed. One honest
  consequence: a ped re-met after this change mints a NEW seed (his
  identity was positional, so there is no stable old identity to
  map from) and starts a fresh record; his old-seed record is
  orphaned, not corrupted, and LRU-evicts normally. Cross-session
  identity was already position-dependent before this change.
- **Constraint (c) — consumers / domain:** every derivation reads
  the seed through residues — name `%100` / `/100%100`, DOB
  `%50` / `%12` / `%28`, owner-gender bit 9, licence `%5` / `%9`,
  wanted `%11`, firearm traits `%8` / `%11`. The mixed seed is
  ~uniform over uint32, so **every shipped rate is preserved**
  (suspended 1-in-5, expired, wanted 1-in-11, carries 1-in-8, …).
  No formula anywhere assumes the old ~19,901-value positional
  domain; the ALPR plate-hash owner seeds already lived in the same
  stores at full uint32 range. `firstIdx`/`lastIdx` are now read
  off the seed exactly as `RecPersonName` reads them, so pool and
  durable records cannot disagree about a seed's name.
- **Constraint (d) — session stability:** same ped, same pool slot,
  same seed across ensure/release cycles, per the pool rules above.

**Self-test pins** (inside `RecordsSelfTest`): determinism;
counter separation; model separation; position separation; the
all-zero corner never yields seed 0; and 32 consecutive generations
at one fixed spot+model produce 32 distinct nonzero seeds.

## G-D3 — Licence state 5 (Revoked) is chargeable

**Was:** the court writes licence state 5 (`RecProcessCase`,
records_computelink.cpp) and the readout renders "Revoked", but the
offence picker's detection set knew only {0,1} / {2} / {4} — a
revoked driver could never be charged.

**Dataset census (in-tree Lucianboi pack):** Revoked exists as
(a) the felony CHARGE `chg[188] "(F)Driving While License Revoked"`
— already reachable via CompuTeLink's File Charge, untouched — and
(b) inside the CITATION `cit[44] "DWLS/R With Knowlege
(VEH § 14610)"`, the pack's single suspended/**revoked** citation
(arrestable), which the picker's Suspended row already files under.
The neighbouring states' split is: picker rows file CITATIONS via
`kClOffenceCitation` (closest by name/tier); charges are the
separate File Charge flow. The fix follows that split exactly.

**Fix:**
- New picker row **"Driving While Revoked"** (log name `revoked`,
  $750 — above Suspended's $500, the picker's top tier with the DUI
  rows, matching Revoked as the heaviest licence state), inserted
  with the licence rows (index 13; No Insurance / Expired
  Registration shift to 14 / 15 — offence ids are session journal
  values only; durable cases store citation indices, unaffected).
- `kClOffenceCitation` grows 15 → 16; the new row maps to **44**
  (DWLS/R), inserted at the aligned index.
- The licence-match leg of `StopOffenceDetected` is factored into
  the pure `OffenceLicenceMatch` (behaviour identical) so the boot
  battery can pin the state space.

**0/1 reachability verdict (as ordered):** generation still writes
only {2,3,4} for real drivers and the court's write is untouched.
States 0/1 reach a stopped driver through the G-D1 world: ALPR
owner-flag stamps write licence 1 onto owner records, and the
stop binding's migration lands that state on the driver (durable
record AND live persona). The Unlicensed row's {0,1} entries
therefore stay — they are reachable, not dead.

**Self-test pins:** new `Check2(StopOffencesSelfTest())` (+1 census)
— a kOffLicence row with licenseA 5 exists, detects 5 and not 4,
files citation 44; no other licence row claims 5; the Unlicensed
row still matches exactly {0,1}. The existing citation-map check
now iterates the full 16-entry mapping.

## G-D4 — Vehicle records keyed by plate AND model

**Was:** `VehRecSlotFor` matched the plate alone and silently
overwrote the stored model on a repeat consult; a recycled plate
made a different car inherit owner / stolen / ALPR state.

**Fix:** the find is plate **AND** model, through the pure scan
`VehRecFindIn(arr, cap, plate, model)` (records.h; boot-pinnable):

- same plate + same model → the existing record, byte-stable;
- plate match with a DIFFERENT real model → **not** that car:
  `VehRecSlotFor` falls through and creates a fresh record with
  its own deterministic fill for that plate+model; the old record
  is neither inherited nor overwritten;
- a stored model of 0 (created before the model was known) is
  *completed* with the caller's model — filling a blank, never
  overwriting a known model; a query model of 0 degrades to the
  plate-only question.

Stated plainly: the deterministic fill derives from the plate
alone, so two same-plate records share the plate-rolled owner /
stolen / insurance / registration VALUES by construction — what
the fix separates is the record itself: slot, model, driver
binding, ALPR stamp/dedupe, publish state, ticketed state. It is
session-state inheritance that is killed. (Cache-full recycle
still reuses slot 0 with a whole reset — the shipped policy,
unchanged.)

**Caller audit (every find/slot site):**
- Model-aware (`VehRecFindFor`): `RecVehicleAdoptFor` (adopts THIS
  car's ins/reg, not its plate-twin's), `VehRecInsRegFor`,
  CompuTeLink vehicle lookup, the ALPR consult (tools.cpp), the
  parking-ticket flow, both stop bind sites in
  `StopRollVehRecord`, and `VehBoundTicketed` (the bound car's own
  ticketed state). At every creation-binding site, "existed" is
  now judged on plate+model, so a record `VehRecSlotFor` creates
  for a different-model same-plate car still takes its G-D1
  creation binding — previously it would have been skipped.
- SlotFor-only sites (callouts.cpp ×3, `RecVehiclePublishFor`,
  `StopQuestionVehicleOwner`): unchanged code — they already pass
  the vehicle's real model and inherit the new semantics.
- Deliberately plate-only: the ALPR dedupe (`ToolsPlateRecentlyRead`)
  — it answers "was this PLATE read recently", a plate-level
  question by design.
- **Owner-binding seam:** a bound record is only ever returned to
  consults for its own model, and `VehRecApplyDriverOwner` refuses
  rebinds besides — no model-mismatch path can move a bound owner.

**Self-test pins** (inside `RecordsSelfTest`, over a synthetic
array): same plate+model hits; the twin model hits its own slot;
an unknown model on a known plate misses; stored-model-0
completion; model-0 query = first plate match; unused records
never match.

## Not changed

Generation's licence residues and the court's state-5 write (per
the G-D3 order); the G-D1 binding decisions and their pins (all
still passing inside `RecordsSelfTest`); every DLS decision
function (host suite bit-stable at 162/0).

## Hardware rows (his run)

- (a) Stop a car with driver + passenger; computer-check BOTH —
  unrelated names and DOBs now (no shared surname, no near-identical
  birthdays).
- (b) Two peds at the same spot (e.g. two occupants, or a ped met
  where another was met) no longer share an identity — court
  outcomes land on the person they were filed on.
- (c) Revoke a licence in court, stop the same driver again,
  Request ID, open the offence picker — "Driving While Revoked"
  shows detected (!) and can be added to the ticket (files as the
  DWLS/R citation).
- (d) Find two cars sharing a plate text with different models
  (or re-check a plate after meeting a different model on it) —
  the computer's vehicle card shows THAT car's own record (its own
  owner / flags), not the first car's inherited one.
- Boot: selftest.txt should still read `passed=8 failed=0`.
