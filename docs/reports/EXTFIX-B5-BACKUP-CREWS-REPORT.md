# EXTFIX-B5 — Backup crews are individuals (EXTENDED-SCAN X-12)

Build 5 of 7 of the extended-scan fix programme. One theme: a backup unit is
crewed by individuals picked per seat from one coherent loadout entry, the
way PC crews them.

## Deliverable

- NRO: `lspdnx-6ad273fc.nro`
  - SHA-256: `6ad273fcaccb092743160c97725d6880003c779c116296805fad581495774bb6`
  - Size: 1,146,880 B — **no size collision** with any earlier delivered
    candidate (unique in the stack; still verify by hash before copying
    to SD, as always).
  - ModuleId: `35c33202d98c4f5177dbe4761d72208e612dc44b`
- Source ZIP: `lspdnx-src-6ad273fc.zip`
  - SHA-256: `c1a05b5c165414368fcfadccad268f7add71aad9f04682a3a45e6c6f50cef806`
  - Membership identical to the B4 ZIP (76 files); rebuilding from the ZIP
    alone reproduces the delivered NRO byte-for-byte (verified).
- Base: `e81b9f55` (B4). Both table generators were verified to regenerate
  the shipped headers byte-for-byte before being extended.

## Manifest diff vs the e81b9f55 ZIP (5 files)

| File | Change |
|---|---|
| `src/backup_pursuit.cpp` | All B5 logic (below) |
| `src/loadout_tables.h` | Regenerated: ped entries gain `chance`; loadouts gain `chance`, `numPedsMin/Max` |
| `src/backup_tables.h` | Regenerated: divisions gain `dogModel` |
| `tools/gen_loadout_tables.py` | Reads entry chance / loadout chance / NumPeds from agency.xml |
| `tools/gen_backup_tables.py` | Reads PR `k9_model` per K9 division |

## What changed, per sub-row

**B-1 — Twin crews (fixed).** The ped pick used to run once per request and
the passenger spawned as the driver's identical twin. Now every seat rolls
its own pick (`BackupPickCrewSeat`, called per seat at request): each
officer gets his own model roll from the same resolved pool, and the shipped
default-variation dress call is applied per officer, independently. Where
the pool/loadout holds variety (e.g. LSSD's male/female sheriff entries),
driver and passenger now differ; where only one model exists (SWAT), a pair
can still match — that is the PC shape too (per-occupant re-pick from one
pool), not a forced twin.

**B-2 — Crew size (fixed).** Crew size no longer comes from the per-vehicle
pax Bernoulli capped at 2. It rolls uniformly inside the picked loadout's
agency.xml `NumPeds` [min, max] (new table fields), clamped to the 4
officers the unit record holds, and capped again at spawn by the vehicle's
real seats (`GET_VEHICLE_MAX_NUMBER_OF_PASSENGERS` + driver; if that native
fails its probe, the pre-B5 cap of 2 stands). NOOSE SWAT and FIB SWAT crews
now field 4; LSPD Patrol fields 2; SAHP Motor fields 1. Two disclosed
exceptions, both following the data that owns the type: K9 keeps the PR
division `pax_chance` rule (handler-solo in every PR K9 set), and Bike is
hard-capped at 1 (no second seat; PC Motor Unit is 1–1 anyway). Air units
take NumPeds too and ride (capped by seats) — NOOSE air can now carry its
4-man loadout in the buzzard. The 4-slot PURSUIT suspect cap is untouched.

**B-3/B-5 — Loadout coherence (fixed).** One loadout entry is now picked
per unit (`BackupPickLoadout`) and binds vehicle + peds + inventory +
crew size. The pick preserves the shipped resolution order: the unit's
vehicle — already picked from the region division pool exactly as before —
selects the FIRST loadout in agency order whose vehicle list holds it (the
same scan the shipped vehicle fallback runs); loadout 0, the shipped
ped/inventory fallback home, answers when no loadout holds the vehicle.
Per seat, the pick prefers the loadout's own entries that the region pool
also fields, weighted by the entries' agency.xml chances (an all-chanceless
loadout weighs equal shares); when the loadout can't staff the seat, the
shipped staffing pick (`BackupPickPed` — division pool, loadout-0 fallback,
the 2026-11-14 NPC-roster waiver untouched) supplies the model and the
inventory binds back into the picked loadout: the entry for his model,
chance-weighted when a loadout splits one model across inventories
(patrol vs patrol_stun), else the loadout's resolution. Armament is given
from the officer's resolved inventory index at spawn — **the model-match
scan across all loadouts (last match wins) and the independent 50% /
67–33 long-gun dice are deleted**. Fallbacks, plainly: an entry with no
inventory data (`inventory = -1`) resolves through the picked loadout
(`ResolveInventory`), then the agency default, then "default" — the same
ladder the duty side uses. The loadout `chance` attribute is carried in
the table but the pick is vehicle-bound as described; it is not a second
weighted roll.

**B-9 — K9 breed (fixed).** The dog model now comes from the unit set's
own data: `kBackupDivs` carries `dogModel`, generated from PR
DefaultRegions' `k9_model` per K9 division (generator fallback chain
mirrors the existing division chain; UB/PR's documented SHEPHERD is the
final default). City = shepherd `0x431FC24C`, County/Blaine/Chiliad =
rottweiler `0x9563221D`, NY/Cayo = shepherd (their PR divisions name no
dog). Request, load supervision, deploy creation and release all use the
unit's own `dogModel` — the fixed shepherd hash survives only as the
fallback constant.

**B-10 — Partner agency (fixed).** The partner no longer inherits the
player's agency. He resolves through the region matrix at his spawn point
via the same `BackupResolveAgency` seam as registry units, and is picked
as a one-man crew seat from the resolved agency's loadout, inventory bound
to his entry. A partner requested downtown while the officer wears a
sheriff outfit now arrives as LSPD. Partner guard (#3) semantics are
unchanged.

**B-7 — Highway override (fixed).** backup.xml's StatePatrol
`<HIGHWAY><Agency>sahp</Agency></HIGHWAY>` override is restored inside the
one resolution path: `BackupResolveAgency` = matrix answer, then the
override — for StatePatrol only, when the request point is on a highway.
The road-class input is the closest vehicle node's property flags
(`GET_VEHICLE_NODE_PROPERTIES`, `VNP_HIGHWAY = 64` per dev_ng
commands_path.sch; both natives hash-verified in dev_ng and probe-gated —
no probe, no override, matrix answer stands). The probe runs at the
anchor point for anchored requests, at the officer for plain ones.

**B-4 — Outfit strings (RESIDUAL — not built, by the brief's own rule).**
The outfit data exists on disk, but not in usable form for the crews this
mod fields: in agency.xml, `outfit=` attributes exist **only on freemode
ped entries** (verified by census: 0 non-freemode entries carry one), and
outfits.xml's definitions are freemode component sets (drawables for the
mp_m/mp_f models). Backup candidacy excludes the freemode pair by
StarkillerVv's standing 2026-10-19 order (backup officers dress as vanilla
cops), and the NPC officers who do spawn carry no outfit attribute at all.
Wiring the strings would bind data no spawned officer can wear, so the
generator deliberately does not carry them. What closes B-4: either a
doctrine change allowing freemode backup officers (dressed via the
outfits.xml component sets, mirroring the locker), or outfit attributes
authored for the NPC-model entries in agency.xml. Officers still dress by
the shipped per-ped default-variation call.

**Crew coverage.** Every crew-wide site now walks officers by ordinal
(driver, pax, two extra seats in `xcrew`): ownership/contact exclusion,
unit release (+ per-distinct-model release pairing), deploy leave-vehicle,
on-scene guard posts (extra officers step out along the anchor axis,
alternating sides) and targeted assist, dismissal boarding (each officer
boards his own seat; warp fallback per officer), the whole-crew-down
check, felony-stop box positions, EMS medic collection, EMS crew
exclusion, the crew-shooting check, and the pursuit officer-down watch
(arrays widened 12 → 24 for 5 units × 4 crew + partner).

## Gates

- Base reproduced byte-for-byte before editing (programme gate); both
  table generators regenerate the shipped headers byte-identically before
  extension (verified again this build).
- Fingerprint audit 5/5, signature audit PASS.
- Clean build == incremental build byte-identical (same SHA-256).
- Post-checks PASS. One gate incident worth recording: the first attempt
  tripped the build's ctor/dtor gate (DT_INIT_ARRAY) because the new
  `BackupUnit` fields carried member initializers, making the static unit
  array need a runtime initializer; fixed by following the struct's
  no-initializer rule (value-initialization zeroes the record) — the gate
  caught a real defect class before delivery.
- Host suite: 162 passed, 0 failed (unchanged; it covers the DLS pure
  functions).
- Self-test census: 116, delta 0 — the B5 pins were added as in-body
  checks inside the existing `BackupPickSelfTest` battery: loadout-pick
  pins, crew-size pins (NOOSE 4 / LSPD 2 / SAHP Motor 1 / LSSD both ends
  of 1..2), per-seat separation pins (county seats produce both sheriff
  models AND both inventories across rolls), waiver-agency seat pin,
  highway-override pins, dog-table pins. The battery's full 11×6 staffing
  grid (66/66 cells) stands — `BackupPickVehicle`/`BackupPickPed` are
  untouched, so the 2026-11-14 staffing fix is preserved by construction.
- Mechanics #1–#12 behaviours are unchanged except where a sub-row above
  explicitly changes crew composition. X-16 (backup-officer personas) is
  out of scope per the master and was not touched.

## Hardware rows (his run)

a. Call several two-officer units (county patrol is the clearest): driver
   and passenger are different officers now, not twins — different models
   and, across calls, different kit (patrol vs patrol_stun).
b. Request SWAT / NOOSE SWAT: crews can field up to 4 officers; LSPD
   patrol arrives with 2, a bike with 1.
c. Watch a unit's weapons: they match its loadout class — no random
   carbine/shotgun appearing on officers whose entry carries none.
d. Wear a sheriff outfit, go downtown, request the partner: he arrives
   as LSPD.
e. Request State Patrol while standing on a freeway: the unit resolves
   SAHP (feed line shows SAHP) whatever the zone's region says.
f. Request K9 in the county/Blaine: the dog is a rottweiler now; in the
   city it stays a shepherd.
