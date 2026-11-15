# FOUR-FIX BUILD — 2026-11-14 (taxi hail / tow gate / seated menu / booking walk-away)

Candidate: `8381fb02459f43686459d7a1da6f74ffffb9bc7b1f4b4beb8b110ef96ccc867f`
1,114,112 B · ModuleId `c9e35b2002b18181ea090b7b1bffc5a289c609c8` · badge v0.9.4
⚠ **Size collision: 1,114,112 B is now a THIRTEEN-way collision** at this size
(incl. `55b3ad46`, `e14a5b1e`, `fee4328d`, the diagnostic `c9f2ae3c`, the kneel
adoption `14730501`). The SHA-256 is the only identity — verify before copying to SD.

Base discipline: the untouched tree first clean-built and reproduced
`14730501cd3e4b09cea98bacc1552ab1a10b6c285153187d90a935386f8f1ef3` byte-for-byte;
all four fixes stack on it. Diff vs the `14730501` source ZIP = exactly 10 files:
`src/core.cpp`, `src/core.h`, `src/custody.cpp`, `src/custody.h`, `src/dls_mem.cpp`,
`src/duty.h`, `src/menu.cpp`, `src/ped_menus.cpp`, `src/pullover.cpp`, `src/pullover.h`.

Gates: fingerprint **5/5** · signature **PASS** · post-checks **PASS** ·
clean == incremental **byte-identical** · host suite **162 passed / 0 failed**
(unchanged — no DLS decision function was touched) · census **115, unchanged**
(no boot battery added; all four fixes are live-path only). Source-implemented
below; every verdict is his hardware run.

His run behind this build: subject Brandon Williams, seed 281
(stations log `stations_16_we4e.txt`): stop → order out → arrest → cuff →
kneel (layer on/off logged) → grab → place → seated → vehicle search 5/5 →
tow refusal → stop end (sirenoff) → guard booking at MRPD → the pair in the lot.

---

## FIX 1 — No taxi hailing on duty

**Mechanism found (2699 game source).** The hail is not an engine task and not
a native. It is the single-player script `taxiLauncher.sc`'s **context
intention**: when its hail state machine finds a target it registers
*"Press ~INPUT_CONTEXT~ to hail a Taxi"* (help label `TXM_H01`) and fires the
hail on `HAS_CONTEXT_BUTTON_TRIGGERED` (`HAIL_STATE_DETECT_HAIL`,
taxiLauncher.sc, read at :2706–2744), which plays the scripted anim
`TAXI_HAIL`/`HAIL_TAXI` (`PLAY_HAIL_ANIMS_AND_DIALOGUE`,
taxi_functions.sch:1095) and the ped speech `TAXI_HAIL`
(pedaudioentity.cpp:866, `PlayerWhistleForCabHandler`). The gate is
`IS_PLAYER_ALLOWED_TO_HAIL_A_TAXI()` (taxiLauncher.sc:1062), whose master veto
is the taxi-script global `g_bTaxiHailingIsDisabled` — Taxi_globals.sch:407:
*"set by scripts to temporarily block player being allowed to hail or enter
taxis as a passenger"* — written by the script proc `DISABLE_TAXI_HAILING`
(taxi_functions.sch:3601). **There is no native for that veto**; a plugin could
only use it by owning the taxi script's global index, which this build does not
take on.

**The fix (phone-pattern, scoped to the hailing context).** New
`DutyTaxiHailTick()` in menu.cpp beside `DutyPhoneTick`, called from the same
Run-loop spot (core.cpp, immediately after `DutyPhoneTick()`): on duty, while
the `TXM_H01` help is on screen — the hail intention's only visible state, and
the press it invites is the hail itself — `INPUT_CONTEXT` (51; counted in the
game's control_mapping.psc from the `INPUT_TALK`=46 anchor this tree already
carries, cross-checked at `INPUT_VEH_HORN`=86) is disabled in groups 0 and 2,
per frame, exactly the phone suppression's shape. Off duty nothing runs and the
hail is stock.

- The help read uses the text-command pair the scripts themselves use:
  `BEGIN_TEXT_COMMAND_IS_THIS_HELP_MESSAGE_BEING_DISPLAYED` `0xb65782d82090bb33`
  + `END_...` `0x73cb3406a86a3a02` with `HELP_TEXT_SLOT_STANDARD` = 0
  (commands_hud.sch:3162's wrapper composition; both SCR_REGISTER_SECURE,
  commands_hud.cpp:7986–7987). The one-shot `IS_THIS_HELP_MESSAGE_BEING_DISPLAYED`
  (`0x9c07a1673146c156`) is **SCR_REGISTER_UNUSED** (commands_hud.cpp:8199) and
  is deliberately NOT used — it could never have reported true.
- Both hashes are probed once (`nativeIsAvailable`); a probe miss retires the
  suppression silently and the hail stays stock.
- Scope held: other context intentions keep their button (the gate is the
  taxi-only help text, not the control's whole duty life); riding in a taxi as
  a passenger is a different flow and is untouched.
- **Residual, named:** the disable engages while the help is displayed; a
  context press in the exact frame the intention registers, before the help's
  first drawn frame, is not covered. In practice the help is the invitation
  and precedes any deliberate press by many frames. If his hardware row shows
  a hail landing anyway, the fallback route is the script-global veto (the
  selector-index derivation method) — a separate order, not folded in here.

## FIX 2 — Tow gate tests the wrong car

**The blocker.** The Vehicle menu's Tow/Insurance call the coupled gate in
`StopServiceRequestFor` (ped_menus.cpp), which asked `StopDriverOut()`
(pullover.cpp:2808): the stop's driver *"not in ANY vehicle"*
(`!IS_PED_IN_ANY_VEHICLE(s.driver, false)`). Brandon Williams was arrested and
**placed in the back of the patrol car** — in a vehicle, therefore "not out"
forever — and the tow of HIS car refused with *"Tow - order the driver out
first"* while he sat in custody behind the officer. The log shows the coupled
path firing (the stop was still live; the searches precede the stop-end lines).

**The fix.** The gate now asks its own question — is the man still inside
**the car being taken**? New `StopServiceDriverOutOf(target)` (ped_menus.cpp,
beside `VehDriverSeated`): resolves the subject (contact ped or stop driver)
and returns `!IS_PED_IN_VEHICLE(man, target, false)`. The native is verified
three ways: dev_ng commands_ped.sch:3248 (`0xf6f5d18ef8eab859`), SDK
natives.h:15432, game commands_ped.cpp:464 with registration at :13618 — a
per-vehicle read, never the port's sticky `GET_VEHICLE_PED_IS_IN`. New probe
`g_p2n.inVeh` (core.h / dls_mem.cpp probe table). A probe miss falls back to
the shipped `StopDriverOut()` test — the conservative reading, byte-identical
to today's behaviour on a broken-probe port.

- A driver genuinely sitting in his own car still refuses, same texts.
- Notify/log text unchanged everywhere. `StopDriverOut()` itself is NOT
  changed — its other consumers (the standoff exit, the ped context, the
  menu rising edge) genuinely mean "standing on the road".
- The standalone gate (`VehDriverSeated(target)`) was already target-based
  and is untouched.

## FIX 3 — Custody / ped menu won't open beside the patrol car

**The blockers (three, all in the stop-side geometry of his run).**
1. The ped page's opener `StopPedTick` gates on `StopPedContext`, whose
   driver-out leg is the same any-vehicle test as Fix 2: driver seated in the
   patrol car → context false → no prompt, no open. The Custody page (14) is
   only reachable *through* the ped page (its row 5) or the family cycle the
   ped opener enters — so both menus died at the one door Take Out exists for.
   Audit CUS-O5's any-state resolution covered the **contact** binding
   (`ContactCustodyContext`, 2026-10-21); the **stop-side** gate was never
   given the same treatment — that is the gap hardware refuted.
2. The standalone vehicle arm (`StopVehicleSoloTick`) did NOT stand down for
   this geometry, so the same press armed the Right+A vehicle combo instead
   (which is how his vehicle menu opened for the searches).
3. DoorLock's yield (`StopPedHolds`) read only the standing context, so the
   press was not custody's at the patrol car's own door.

**The fix** — the stop-side mirror of the contact side's shipped pattern:
- New `StopSeatedCustodyContext(ped, ready)` (pullover.cpp, declared in
  pullover.h): stop Stopped (phase 2), officer on foot, the stop's driver
  under a custody entry in `kCustSeated` with a live vehicle (new custody
  export `CustodySeatedVehicle`), and the officer within `kPedRange` (3.0 m)
  of **that vehicle** — the vehicle measure the solo zone already uses. The
  seat state is the entry's business, exactly as `ContactCustodyContext`
  ruled it in 2026-10-21.
- `StopPedTick`'s opener fires on the standing context OR the seated-custody
  context (its combo-arm lapse in `StopVehicleTick` accepts the same pair).
  The ped page's standing-only ACTIONS (Request ID, frisk, tests…) keep their
  own `StopPedContext` gates, unchanged — what opens is the page, and its
  Custody row.
- `StopVehicleSoloTick` stands down for the seated-custody context (the
  shipped stand-down pattern: the ped tick fires later the same frame and
  must see the press untouched). The vehicle menu at a car with **no**
  custody occupant is byte-identical.
- `StopPedHolds()` (DoorLock's yield + the dropoff handler's guard) now reads
  standing OR seated-custody. The dropoff hand-over leg is unaffected: it is
  an in-vehicle press and the seated context requires the officer on foot.
- The custody side's own range reads follow the same rule: new
  `CustodyEntryPos(e)` (custody.cpp) — a `kCustSeated` entry is measured at
  **his vehicle**, every other state at the ped (byte-identical) — used by
  `CustodySubjectPed`'s entry scan and `CustodyVerbContext`, so once the
  page is open the verbs (Take Out above all) measure to the car the officer
  is standing at, not to a seat position inside it. `ContactCustodyContext`
  additionally accepts the custody resolver's own verdict for its bound
  subject, so the post-stop (phase 0) door geometry resolves identically.

## FIX 4 — Booking walk-away mills around the lot

**As built (CUS-11).** `CustodyBookWalkAway` targeted
`GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(g_book.veh, <<0,-8,0>>)` for the
prisoner and `<<0,-9,0>>` for the guard (PC Arrest Manager's *8/*9 pattern):
8–9 m behind the booking car. On his MRPD run the pair arrived in seconds —
the guard's point already stood at the gate — and then stood/wandered the lot
for the rest of the 60 s keeper window, separated, exactly as his photo shows.
The frame was right; the distance was wrong.

**The fix.** Same frame, same axis, real distance: prisoner
`<<-1.2,-45,0>>`, guard `<<1.2,-49,0>>` in the booking vehicle's frame.
Behind the car is the way out — the car arrived through the gate and stopped
nose-in at the marker (his run proves the direction: the guard's 9 m point
was already at the gate) — so -45/-49 m runs out of the lot, through the
gate, onto the street. The derivation is **per-booking geometry** (the
vehicle's own arrival axis), serving all five dropoffs with no station table.
The 1.2 m lateral split (prisoner left, guard right) keeps them side by side
instead of queueing on one line; the guard's target stays the farther one, as
CUS-11 ordered it. Speeds unchanged (1.4 / 1.5 m/s — the walk now takes most
of the keeper window instead of ~6 s of it).

- Keeper/cleanup **unchanged**: release at officer >120 m from the dropoff
  or 60 s, through the full `CustodyBookReleasePed` sequence. If the officer
  leaves first, the release fires mid-walk — no visible pop
  (`SET_PED_AS_NO_LONGER_NEEDED` never despawns on the spot). **No early
  despawn was added.**
- Named assumption: the targets follow the car's arrival axis, so the
  expected arrival is nose-in (the marker's own shape — the transport and
  the officer both drive in forward). A car reversed into the marker would
  walk the pair the other way; the keeper release still bounds the scene.
- Probe-miss / dead-vehicle behaviour unchanged (the walk is skipped, the
  keeper window stands).

---

## Hardware rows

1. **Taxi hail:** on duty, on foot beside a passing taxi until the
   *"Press … to hail a Taxi"* help shows — press the context button: **no
   wave, no whistle, the taxi drives on**. Go off duty, same spot: **the
   hail works as stock**.
2. **Tow:** driver arrested and placed in your back seat → open his car's
   Vehicle menu → Tow Service: **the service calls**. Second car, driver
   still sitting in his own driver seat → Tow: **the refusal stands**
   ("order the driver out first").
3. **Seated menu:** suspect seated in the back of the patrol car, stand at
   the rear door, D-pad Right: **the ped page opens**; its Custody row opens
   the Custody page on him — **Take Out of Vehicle is reachable and works**
   from the door. At a plain car with no custody occupant: **Right+A still
   opens the Vehicle menu**, unchanged.
4. **Walk-away:** guard booking at MRPD — after the fade-in the pair
   **walks out of the lot, through the gate, toward the street**, side by
   side, and is gone from the lot: no wandering around the parking, no
   separation stall. (If you drive off instead of watching, the release
   fires mid-walk — also a pass.)

Deliverables: `lspdnx-8381fb02.nro` (SHA-256 above) ·
`lspdnx-src-8381fb02.zip` (`08910fb2d9cf35dc88d28fea4da7be3960d5edc92e2251b272cf8da0bdd2b1ab`,
906,301 B, 82 entries — entry list identical to the `14730501` ZIP, every
member verified byte-identical to the built tree).
