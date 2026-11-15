# EXTENDED-SCAN FIXES, BUILD 4 OF 7 — Searches remember, occupants exist (X-9 + X-13 + DECISION 4)

Extended-scan fixes, Build 4 of the programme. StarkillerVv's order:
fix G-D2→G-D4 (done, `da6f39cf`), then everything from the extended
scan. This build closes master rows **X-9** (vehicle search's two
memories never meet, P4 F-2) and **X-13** (passengers have no persona
join), and implements **DECISION 4** (his pick 2026-11-14: the frisk
goes PC shape — 2–5 items, tier weights Red 15 / Yellow 30 /
Green 55).

## Candidate

- **SHA-256: `e81b9f55be945ee8cb592f460d17e82ff1806263f1cdb0101e7ac5321ad54dde`**
- Size: 1,142,784 B · ModuleId `1c5fda50ca34ad7b1df8301a6e17bb318bf29a33`
  · badge v0.9.4.
- Base: `1b14f680943146790b06dca69910db323f88892dc038602ff68fdc4865f9ae8e`
  — the untouched tree was clean-built first and reproduced the base
  byte-for-byte before any edit.
- **Size collision: NONE.** 1,142,784 B matches no previously
  delivered NRO (the base line sat at 1,138,688 B). The hash is
  still the identity — verify SHA-256 before copying to the SD card.
- Source ZIP: `lspdnx-src-e81b9f55.zip`, SHA-256
  `e0a4adcd5048886b70367897fdbfba3e3d43011fc0274f16106f5a17ddc29755`
  — 76 entries, same membership as the base ZIP, every entry
  verified byte-identical to the built tree.
- **Manifest diff vs the base ZIP — exactly 6 files:** src/api.h,
  src/core.h, src/ped_menus.cpp, src/pullover.cpp, src/pullover.h,
  src/selftest.cpp.

## Gates

- Fingerprint audit 5/5 · signature audit PASS · post-checks PASS.
- Clean build == incremental build (identical SHA-256 above).
- Self-test census **116 — delta 0.** Every new pin is folded into
  the existing frisk Check2 (the B1/B2 pattern): the tier band
  edges at both weight sets, the haul-count range, the table
  partition check, the occupant presentation gate's table, and
  the occupant-row gate's closed side at boot. No new call sites.
- Host suite **162 passed / 0 failed** — reported plainly: the
  suite covers the pure DLS decision functions only; nothing in
  this build touches them.

## X-9 · Vehicle search has one memory now

- **Write-through (coupled marks).** `VehSearchMark`'s coupled
  branch no longer returns before the memory write: after the
  stop's fields update, the mark also lands in the plate-keyed
  session memory — whole (both masks + all five area items),
  keyed on the stop car's plate. Writing whole is lossless
  because of the read half below: the stop's state IS the
  memory's state plus this stop's marks.
- **Seeding (stop binds).** `VehSearchMemSeedStop()` runs at
  StopBegin, right after the search fields are zeroed: if the
  car's plate has a memory entry, the stop's
  vehSearchedMask / vehFoundMask / vehAreaItem start from it.
  A pure read — no allocation, no usedAt touch.
- **One allocation path.** The find-or-allocate logic both mark
  branches share is extracted as `VehSearchMemSlotFor` (a known
  plate keeps its slot; a new plate takes an empty slot or
  recycles the oldest, zeroed and stamped). Allocation still
  happens only inside `VehSearchMark` — the construction the
  reverse pass verified (a stored index is never written under
  a different plate: a binding's memSlot resets at every bind,
  and a mark only ever runs under its own binding) stays intact.
- **Rates preserved per compartment actually rolled.** B1's X-6
  seeded rates (contraband carrier 50% / compartment, clean 20%)
  apply exactly as before — to compartments that roll. A
  compartment remembered as searched answers "Already searched"
  and is never re-rolled, in either direction across the
  boundary. The Questions page's found-mask reader now agrees
  with the stop's copy by construction (it already read the
  memory for contacts; the stop side was the missing half).

## X-13 · Passengers join the stop

- **The join.** `Pullover` gains an occupant set (3 slots): at
  the stop's FIRST arrival at Stopped — beside `StopCountStopped`
  at both arrival entries (`StopArrived`, `StopHardStop`) —
  `StopLatchOccupants` freezes the set as it stands: the peds in
  passenger seats 0..2 (front passenger + the two rear seats,
  the search page's own compartment model) each resolve a
  persona slot through the driver's own ensure path
  (`PersonaEnsureSlot`). The set is frozen for the stop: a man
  who climbs in later is not joined. A full pool leaves a slot
  at -1 and that passenger has no join — the driver's unlinked
  discipline. The join rides the seat native's existing probe
  (`g_p2n.seatPed`), like the search's driver-contraband read.
- **The read (v1 scope, as briefed).** The two Info pages
  (Traffic Stop Info, Ped Info) append one row per latched
  occupant below the seven driver readouts — `StopReadoutRow`
  rows 7+, counts via `StopOccupantRowCount()` (a contact
  subject carries none). Each row sits behind the stop's own
  Request ID reveal ("Not requested" until then), re-validates
  the join on every render through the pure gate
  `StopOccupantRevealable` (slot linked ∧ record used ∧ ready ∧
  the record's ped still the latched ped — Gate D), and reads
  in the Request ID reveal's own format: `<name> - licence
  <state> - WANTED`. A join that can no longer validate reads
  "Unavailable". A wanted passenger therefore shows as wanted
  at the window before anyone is ordered out.
- **History — what I found (brief asked me to state it).**
  Nothing in this build writes an occupant's history from the
  stop: `StopCountStopped` / TimesStopped remain the driver's
  alone, byte-untouched. An occupant ordered out and dealt with
  individually accrues through the shipped per-ped flows (the
  contact bind ensures by ped handle, so it finds the SAME
  persona the join resolved — one record, two doors). Occupants
  are not mission-entity dressed by the latch (v1 reads only);
  the stop car's own dressing is unchanged.

## DECISION 4 · The frisk yields PC's haul

- **Shape.** A frisk press now yields Stop The Ped's declared
  haul: **2–5 items**, each drawn by tier at **Red 15 / Yellow
  30 / Green 55** — most of what a frisk turns out is legal.
  Replaces the shipped 25% single roll / max-one-item /
  contraband-only frisk whole.
- **Tier mapping — the table's own class field.** No mapping
  had to be derived: the adopted pat-down table carries its
  class as `ClItemDef.sev`, documented in the header itself
  (0 Red, 1 Yellow, 2 Green), and the 63 items partition
  contiguously — Red [0,19), Yellow [19,35), Green [35,63)
  (kClPatDrawCount = 35 is the Red+Yellow boundary the shipped
  draw used). The boot battery pins the partition against the
  table itself (`FriskTablePartitionOk`), so a future table
  edit that moves a boundary fails loudly instead of skewing
  the tiers. A tier draw folds its top value back inside the
  tier, so an item can never cross a tier boundary or run off
  the table whatever the range native's end semantics are.
- **Carrier bias (implemented weights, disclosed).** A persona
  carrying contraband (B1's X-6 field) draws his haul at
  **Red 40 / Yellow 35 / Green 25** — contraband's share of
  items rises from 45% to 75%.
- **Reconciliation with B1 — stated as ordered.** The flat
  find roll no longer gates "a find": a frisk always turns
  out a haul, so B1's "frisk 25% → 60% find rate" wording is
  SUPERSEDED by this decision. The two rates survive in
  exactly one place — the illegal-carry discovery draw:
  `FriskFirearmFind`'s contract and its boot pin are unchanged
  (carries ∧ ¬licensed ∧ the draw succeeds, at 25% clean /
  60% contraband-seeded), and a successful draw puts the
  subject's firearm (item 0) at the head of the haul in place
  of one tier draw, with the log's `firearm=unlicensed` marker
  riding only that branch, as shipped.
- **Press discipline unchanged.** Each press rolls a fresh
  haul until one holds contraband (any Red/Yellow item; the
  firearm is Red, so a discovery always latches): that haul
  becomes the stop's find state (`friskFound` +
  `friskCount`/`friskItems[5]` replace `friskItem` on the stop
  record and its contact mirror alike). A legal-only haul is
  reported and forgotten; a repeat press re-reports the
  latched haul. The feed line lists the haul ("Frisk: found
  a wallet, keys, a baggie of meth"); the log's found line
  carries the joined haul under `item=` (a legal-only haul
  logs "clean", as before — its items were on the feed at
  press time); EV_FRISK's code now speaks of contraband in
  the press's haul (api.h comment updated). The Questions
  page's "You found it on me" answer reads `friskFound` as
  before — its meaning (contraband found on him) is preserved.
- **Vehicle compartment searches are not frisks** and keep
  B1's model untouched (per-compartment rolls, X-6 seeded).

## Hardware rows

Boot: selftest.txt should still read passed=8 failed=0.

(a) Search a car during its stop, end the stop, then meet the
    same car again (Vehicle page, standalone) — compartments
    already searched show as searched with their finds; the
    unsearched ones still roll.
(b) Reverse order: search a car standalone first, then stop
    it — the stop's search page opens with those compartments
    already searched.
(c) Stop a car with a wanted passenger: open the Traffic Stop
    Info page (or Ped Info after ordering the driver out) —
    before the ID, the passenger row says "Not requested";
    after Request ID, the passenger shows by name with his
    licence state and "- WANTED".
(d) Frisk several peds: every frisk turns out 2–5 items,
    mostly legal stuff (wallet, keys, phone…), contraband the
    minority; a legal-only haul doesn't latch (the row still
    offers "Frisk"). Frisk a known carrier (a driver whose
    questions over-deny): his haul tilts visibly toward
    contraband, and an unlicensed carrier can turn out his
    handgun as the haul's first item.
