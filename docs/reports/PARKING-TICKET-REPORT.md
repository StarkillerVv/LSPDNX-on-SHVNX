# VST-09 Parking Ticket — fix #3, option A (auto-pick)

Built 2026-11-13 on the Mimic candidate, per
`~/workspace/lspdnx-parity-audit/WEEKEND-FIX-PREP-3-PARKING-TICKET.md`
(option A picked by StarkillerVv in the main chat).

## Candidate

- **SHA-256:** `427b7e0705660fd25c9910f5712a88994f53e56ed480ca0002676ffa3d102568`
- **Size:** 1,093,632 B · **ModuleId:** `a2c656424e8e338e9197add2c113756309f88916`
- ⚠ **Size collision:** 1,093,632 B is shared with one other
  delivered NRO in `~/workspace` — `a27d32c2` (closed
  takeover-era). The SHA-256 is the only identity.
- Source ZIP: `lspdnx-src-427b7e07.zip`, SHA-256
  `1be559482df064068035ff26ae413e46950845df4d782635324047976d6a22a4`,
  74 files, extraction-verified byte-identical to the built tree.

## Base discipline

The untouched tree clean-built first and reproduced the Mimic
candidate `70fdb63501525fcd0418b59007abed742524198e2a69ca238f998d6654f489d2`
byte-for-byte before any edit. Manifest diff vs the `70fdb635`
source ZIP: exactly three files — `src/ped_menus.cpp`,
`src/records.h`, `src/callouts.h`. PUR-14's origin guard
(`src/backup_pursuit.cpp`), CUS-11's handover (`src/custody.cpp`)
and the Mimic re-wire (`src/pullover.cpp` / `src/pullover.h`)
are untouched.

## What changed

- **Row:** Vehicle menu page 5 gains row 3 (the fourth row),
  "Parking Ticket" — `kVehicleMenuRows` 3 → 4 in
  `src/ped_menus.cpp`; `VehicleMenuActivateRow` gains the
  row-3 case. The page is the target-agnostic D-pad Right + A
  menu beside ANY vehicle on duty; no stop is required. The
  value column shows "Issue" before, "Filed" once the bound
  car is ticketed this session (the TrafficStopQuestionsRow
  "Ask"/"Asked" pattern).
- **Filing (identical-code reuse of the callout precedent):**
  `VehParkingTicket()` resolves the bound car's plate record
  (`VehPlateOf` → `g_vehRecs[VehRecSlotFor(plate, model)]`),
  takes `CalloutFindCitation("Parking", "Parked")` and files
  with `RecFileCitation(rec.ownerSeed, idx, -1)` — the
  `kCoActTicketVeh` block from `callouts.cpp` lifted onto the
  page, fallbacks word for word: filed → "Ticket filed on the
  vehicle owner."; durable filing refused → "Citation not
  filed." (the car stays unticketed, the row can be retried);
  no owner seed → "Ticket written on the windshield."
  `CalloutFindCitation` was a callouts.cpp-local definition;
  it is now also declared in `src/callouts.h` (one line,
  beside `CalloutNameHas`). Its current call sites: the
  callout action dispatcher (`callouts.cpp` :3452–:3458,
  :3511) and this row. `RecFileCitation` is defined in
  `records_computelink.cpp:277`, declared in `records.h:49`;
  existing callers at `callouts.cpp:3460/:3513`,
  `ped_menus.cpp` (Issue Ticket picker) and
  `records_computelink.cpp:1464`.
- **Session flag:** `VehRec.vehTicketed` (`src/records.h`,
  beside `alprReadAt`) — session-only, reset with the record
  in `VehRecSlotFor` (`r = VehRec{}`). A filed or windshield
  ticket sets it; the row then refuses with PC's line "You
  have already given that vehicle a parking ticket". The row
  value reads it lookup-only (`VehRecFind`) — rendering never
  creates a record.
- **Guards (PC translated, checked before the filing):** no
  bound/existing vehicle → "Ticket unavailable"; the bound
  car is the live stop's car (`VehBindCoupled()`) → "Use
  Issue Ticket on the stop for this car"; emergency models
  exempt via `VehicleModelKey(model) != nullptr` — the fleet
  table test `ToolsEmergencyVehicle` (tools.cpp) gates on,
  declared at `core.h:1135`. No plate resolvable → the
  windshield line (no record exists to mark, so that one
  cannot be remembered — stated in the code comment).
- **Stations log:** `ticket=parking filed` /
  `ticket=parking refused` / `ticket=parking windshield`
  (+ `noplate`) via `StopLogCp`, the page's own convention.

## One prep correction (checkable)

The prep names compulite group 6 as "indices 83–97". In the
shipped `compulite_tables.h` the 15 Parking Violations
entries span indices **68–82** (same 15 names, same fines
$65–$825). This changes nothing mechanically — the row calls
the identical `CalloutFindCitation("Parking", "Parked")` the
callout files through, whose first substring match is index
69, "Parking in Fire Lane (VEH § 22500.1)", $80 — so the
filed citation is the callout surface's own, by construction.

## Explicitly out of v1 (per the prep)

The notepad prop and the `issue_ticket_cop` animation (zero
precedent in `src/`, unproven on this port), dispatch/scanner
audio (parked), and option B (the 15-offence picker) — not
built in any part; the filing path's shape is unchanged, so B
can layer on later.

## Gates

Fingerprint **5/5** · signature **PASS** · post-checks
**PASS** · clean == incremental **byte-identical** (same
SHA-256 from both builds) · host suite **160 passed /
0 failed** (unchanged — it covers the pure DLS functions,
not the live menu path; the ticket's proof is the hardware
rows below) · census **112, unchanged** (Check 9 / Check1 10
/ Check2 93 — the row adds no self-test call sites).

## Hardware proof rows (from the prep, verbatim)

1. Parked civ car, no driver: Vehicle menu (Right+A) → Parking
   Ticket → "Ticket filed on the vehicle owner."; CompuTeLink
   shows the parking citation case against the owner.
2. Same car again: row refuses / shows Filed — no second case.
3. Police vehicle: row refuses as exempt, no case filed.
4. Live stop car bound in the Vehicle menu: row refuses; the
   stop's own Issue Ticket still works.
5. Car with no owner record: "Ticket written on the windshield."
   and no phantom case in CompuTeLink.
