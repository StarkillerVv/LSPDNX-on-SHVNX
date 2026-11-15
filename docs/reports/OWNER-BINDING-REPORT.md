# OWNER BINDING (G-D1) — driver is the owner, except stolen… and except borrowed

**Candidate:** `87682c21ed1b860d1389a98203aea7251a2f0e341da0a68b5d6f767aae983346`
**Base:** `3fdc70a6504a1ba759ff89c6b09a9e6a2a88f3afdb1f92b077960215ef3880b2` (reproduced byte-for-byte from the untouched tree before any edit)
**Badge:** v0.9.4 · **Size:** 1,126,400 B · **ModuleId:** `888ee1b14a0e00117d767ad6c2963e9ec4fee12d`
⚠ **Size collision:** 1,126,400 B is also the size of the selector-probe diagnostic `68a91241…`. The two NROs are not interchangeable — verify the SHA-256 above before copying to SD.

## What was wrong

`VehRecFillDeterministic` rolled every vehicle's registered owner from the plate hash alone. The "owner" was a stranger the driver had never met: the whose-vehicle dialogue answered *"It belongs to \<stranger\> — I'm just borrowing it"* on every normal stop, ALPR owner flags were stamped onto a durable record for a person no ped can ever be, and a stolen car was indistinguishable from a normal one. PC LSPDFR binds the two: with a driver, the advisory record's owner **is** the driver's persona; only the stolen branch keeps a stranger.

## The model now — three ownership states (his pick + his amendment)

1. **Normal (the large majority):** owner = driver. When a vehicle record is created for a car with a driver, or when a driverless record meets its driver at the stop binding, `ownerSeed` becomes the driver's persona seed. Name and DOB follow automatically (one seed formula everywhere).
2. **Stolen (unchanged roll):** `((h / 10000u) % 25u) == 0u` on the plate hash — owner stays the plate-hash stranger, `stolen` set. Owner ≠ driver plus the flag is the tell; the dialogue's stolen branch fires.
3. **Borrowed (NEW, his amendment 2026-11-14):** "It can happen sometimes that the driver isn't the registered owner without the car being stolen.. but it should be rare." A second 1-in-25 roll on a different slice of the same hash — `((h / 1000000u) % 25u) == 0u`, the quotient two digits above the stolen slice (because 100 % 25 == 0, the stolen residue is fixed by the hash's lower digit groups and this one by the higher quotient, so the rolls land independently). Stolen wins a double hit. A borrowed record carries `borrowed=true`, `stolen` clear, owner = the plate-hash stranger — who is the **true** owner. It never binds to the driver, and the CompuTeLink card shows the stranger with **no** stolen flag, which is correct and intended.

## The binding seams (audit of every VehRec creation site)

The live binding is `VehRecBindSlotPersona` / `VehRecBindSlotVehicleDriver` (records_computelink.cpp), over the pure decision `VehRecApplyDriverOwner` (refuses: stolen, borrowed, already-bound, seedless). The vehicle form reads the seated driver through his **existing ready persona only** — it never reserves a persona, so wide scans cannot drain the 16-record pool; a driver with no persona yet binds later, at the stop.

| Site | Driver passed? | Behaviour |
|---|---|---|
| ALPR scan (tools.cpp) | Yes — creation only | A record first created by a read of a driven car binds to its driver **before** the flag roll, so owner flags stamp onto a person who can be met. An existing record is not rebound here. |
| `VehRecInsRegFor` (Vehicle page / standalone services) | Yes — creation only | Same creation binding. Existing record untouched. |
| CompuTeLink vehicle list → card | Yes — creation; plus the stop binding for the stop's own car | A first-created record for a driven car binds at selection; if the selected car is the live stop's car, the stop binding (with migration) runs too, so the card's owner row and driver row agree on the spot. |
| Stop flow — `StopRollVehRecord` (Request ID) | Yes — adopt **and** publish paths | The rebind point the sweep named: an adopted (pre-existing) record moves onto the subject driver with migration; a just-published (fresh) record binds the same way. Paperwork adopt/publish values are byte-stable. |
| `StopQuestionVehicleOwner` (q6) | Yes | The binding runs at the ownership question itself, so the answer is right even before a Request ID. |
| Callout `CalloutFlagStolen` | No — deliberately | Creates plate-only, forces `stolen`, and now **reasserts** the plate-hash owner (+ clears bound/borrowed): a callout-stolen car keeps the stranger even if an earlier consult of the same plate had bound the record. |
| Callout ticket / run-plate actions | Yes — consult binding | A driven scene car binds to its seated driver before the ticket files on the owner / the plate is read. |
| Parking ticket (Vehicle page) | Creation only | A first-created record for a car with a seated driver files on the driver-as-owner; an existing record keeps its owner (the stop binding is the only rebind point). |

## Trap 1 — owner gender

`VehOwnerName` took the owner's gender from `(ownerSeed >> 9) & 1` — a coin flip that would have mismatched ~half of all bound owners against the driver in the seat. Gender now resolves at one seam, `VehOwnerGender`: the **live persona's** gender when the owner seed is a live persona seed, else the **durable record's** gender (generation wrote it from the same live gender), else the seed bit — which now applies only to the unbound plate-hash stranger, who has no persona. Every consumer (dialogue, CompuTeLink card, the ALPR's `RecEnsure` in tools.cpp, which also used the seed bit and now calls the same seam) agrees. No format change: `VehRec` is a session cache and gained only two session bools (`ownerDriverBound`, `borrowed`); LXP7/LXP8 are untouched.

## Trap 2 — ALPR orphan, and the migration rule

ALPR flags 6–10 stamp a durable person record keyed by `ownerSeed`, and records are usually created before any driver binds. Fold, both halves as briefed:

- **(a) Bind at creation** wherever a driver is seated (table above), so most flags are stamped on the driver from the start.
- **(b) Migrate at the stop binding:** when a driverless-created record meets its driver and the car is not stolen, the ALPR-stamped state moves onto the driver's durable record **and** live persona before the owner pointer moves. The record's own `alprFlag >= 6` is the stamp's proof; the pure transfer (`VehOwnerApplyAlprState`) moves exactly the stamped field — wanted for flag 6, the licence (with suspension months for Suspended, cleared otherwise) for flags 7–10 — because the old record's other field is a `RecEnsure` default, not evidence. If the driver's record cannot be ensured, the binding **refuses** rather than orphan the flag. The migration logs once: `owner bind: migrated flags plate=<plate> flag=<n> wanted=<w>` / `license=<l>`.

**Amendment rule, stated plainly:** migration runs **only when the binding actually changes the owner** — the normal case, where the stranger was a phantom. On **stolen** and **borrowed** cars there is no binding and no migration: the stranger's record keeps his ALPR owner flags untouched — on a borrowed car he is the true owner, so that is arguably the correct home for them anyway.

## The dialogue — three honest answers

The whose-vehicle question (ped_menus.cpp, q6) already carried three distinct branches; the defect was that the mismatch branch fired for everyone. Verified, no wording change needed:

- owner == driver → *"It's mine, officer."*
- stolen → *"I borrowed it. From a friend - he won't mind."* (evasive, names no owner)
- borrowed (owner ≠ driver, not stolen) → *"It belongs to \<owner\> - I'm just borrowing it."* — now reachable for exactly the borrowed cars, and readably different from the stolen line.

## Acquitted — untouched, by the sweep's verdict

Parking tickets file against `rec.ownerSeed` · stop citations against the driver's own seed · custody bookings against the arrested person's seed. All three keep working and become *more* correct, because `ownerSeed` now means the driver on normal cars.

## G-D4 interaction (not fixed here, not worsened)

`VehRecSlotFor` still matches by plate alone and overwrites the stored model on a repeat consult. A recycled plate therefore still inherits the first car's record — now including its bound owner, since a bound record refuses to rebind. That is the same carry-over class as before this build, neither fixed nor widened; G-D4's plate+model match remains a separate listed gap.

## Verification

- **Base reproduced byte-for-byte** before editing (`3fdc70a6…` from the untouched tree).
- **Self-test:** the pure decisions are pinned inside the existing `RecordsSelfTest` battery (bind-on-create, never-rebind, stolen keeps stranger, borrowed keeps stranger, migration moves exactly the stamped field incl. suspension months). No new Check call sites — **census 115, unchanged**; boot headline `passed=8` stands for hardware to confirm.
- **Gates:** fingerprint audit **5/5** · signature audit **PASS** · post-checks **PASS** · clean build == incremental build **byte-identical** (`87682c21…` both ways) · host suite **162 passed / 0 failed** (unchanged — it covers the pure DLS functions, not this live records path; the proof for this build is the hardware rows below).
- **Source ZIP:** `lspdnx-src-87682c21.zip`, sha256 `898474592e62731f9675d1660810186c25c823eaa98b22ef9a9cbc2af43b77f6` — manifest identical to the base ZIP (76 entries); contents differ in exactly **5 files**: `src/records.h`, `src/records_computelink.cpp`, `src/ped_menus.cpp`, `src/tools.cpp`, `src/callouts.cpp`. All 76 entries verified byte-identical to the built tree. The selector-probe diagnostic's changes are **not** in this build (base is the production `3fdc70a6`).

## Hardware rows

- **(a)** Normal stop → ask whose vehicle → *"It's mine, officer."*
- **(b)** CompuTeLink vehicle card during a stop: **Registered owner == Driver (this stop)**.
- **(c)** A stolen car (owner ≠ driver): the stolen dialogue branch fires (*"I borrowed it. From a friend…"*) and the card shows the stranger with **REPORTED STOLEN**.
- **(d)** ALPR-flag a driven car (owner wanted / licence flag), then stop it → the flag survives on the driver; stations.txt carries `owner bind: migrated flags …` when the record had been created before the driver bound.
- **(e)** A borrowed car (rare — same 1-in-25 class as stolen): *"It belongs to \<owner\> - I'm just borrowing it."*, card shows the stranger as owner with **Stolen: No**.
