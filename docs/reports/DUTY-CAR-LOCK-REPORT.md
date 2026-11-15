# DUTY CAR LOCK REPORT — 2026-11-14

Candidate: `5f83d7bb452950f78e78f30c26ac66a764720cc045d87f65b63c49edb30ca6df`
· 1,118,208 B · ModuleId `67961ea8a60e1ad3400a991e2bd7e7f285935355`
Base: `3d0b02e4d8c4766ee323f1e0eb443648e5881c5a340c4d5824561f742cc5adec`
(clean-built and reproduced byte-for-byte before any edit; badge stays
v0.9.4.)

⚠ **Size collision:** 1,118,208 B is shared with other delivered builds
(the undetain tip's size class) — the SHA-256 above is the only identity.

## The order

StarkillerVv: "Can you stop npcs to break in emergency cars? Because
mine got stolen on a traffic stop." Amendment, verbatim: "Just make
sure its unlocked for the arrested person to get in."

## The brief's named mechanism cannot do the job — convicted in source

The brief named the per-player lock, `SET_VEHICLE_DOORS_LOCKED_FOR_PLAYER`.
Verified three ways (dev_ng `commands_vehicle.sch:1703`, hash
`0xceefce6c0d7566c9`; SDK `natives.h:22985`; game source
`commands_vehicle.cpp` `CommandSetVehicleDoorsLockedForPlayer` →
`CNetObjVehicle::LockForPlayer`, a per-player bitmask) — and then its
only entry gate was read: `CTaskVehicleFSM::IsVehicleLockedForPlayer`
(`TaskVehicleBase.cpp:4007`) returns true **only when the entering ped
`IsAPlayerPed()`**. An NPC is never a player ped, so the per-player bit
is invisible to a thief. It locks *players* out, one index at a time;
it cannot stop an NPC taking the car. The corrected mechanism below
implements the same intent with the lock the entry code actually
enforces on NPCs.

## The mechanism that works

The vehicle's own door lock state (`eCarLockState`,
`VehicleDefines.h:102ff`), written by the plain native the tree
already uses in the garage: `SET_VEHICLE_DOORS_LOCKED`
(`0x3b2646b62e7bbe11` — dev_ng `commands_vehicle.sch:1693`, SDK
`natives.h:22979`, game `commands_vehicle.cpp:15402`
SCR_REGISTER_SECURE, impl `:836` → `CVehicle::SetCarDoorLocks`;
values VEHICLELOCK_UNLOCKED = 1 / VEHICLELOCK_LOCKED = 2).

What the entry code does with it, per flow:

- **NPC entry (theft):** a tasked entry into a `CARLOCK_LOCKED` car
  dies — seat/warp refusal (`TaskEnterVehicle.cpp:3283`), warp/wait
  refusal (`:3500`), and the walk-up door path ends at TryLockedDoor
  with the door still shut. The handle rattles; nobody gets in.
  `CARLOCK_LOCKED_INITIALLY` was rejected as the lock value: the
  entry code flips it to UNLOCKED for any entrant (`:15271` player
  branch, `:15335` — "AI unlock initially locked cars to get in").
- **The officer's own entry:** the plain lock blocks him too, so the
  lock is *managed* (below) — his approach is his key.
- **Place in Vehicle (the amendment):** the prisoner's tasked
  `TASK_ENTER_VEHICLE` refuses a locked car by the same checks, and
  the custody supervision's warp fallback is also refused —
  `WarpIfPossible` returns false when `GetCarDoorLocks() ==
  CARLOCK_LOCKED` (`TaskEnterVehicle.cpp:9183`). Place therefore
  rides an unlock term (below), not a hope.
- **Exits — Take Out, Release-from-seat, transport collection:**
  `TaskExitVehicle.cpp` contains **zero** lock references. Leaving a
  locked car is never checked, so all three flows work with the lock
  on and need no window. The transport escort's collection exit
  (`TASK_LEAVE_VEHICLE(prisoner, g_custody[idx].veh, 0)`) is the same
  call. Proven per flow from source, not assumed.

## What was built

`DutyCarLockTick()` (menu.cpp, beside `DutyPhoneTick` /
`DutyTaxiHailTick`; declared in duty.h; called from core.cpp's Run
loop on the same cadence). Diff vs the base ZIP = exactly three
files: `src/menu.cpp`, `src/duty.h`, `src/core.cpp`.

**Which car** — one tracked slot fed by the tree's own tracking:

- The vehicle he is currently driving on duty (`OfficerVehicle`
  transitions). Taking any car on duty moves the protection to it
  and releases the old one to stock (`why=switch`) — a mid-shift
  swap protects the new car, not the abandoned one.
- Adopted from `g_garage.vehicle` when a selector car has been
  claimed but not yet entered, so the claimed car is covered from
  the claim, not from first entry. (`g_garage` itself is never
  written by this tick.)
- Scope is "the car he is driving on duty", emergency or not: the
  order names emergency cars, but the tree's duty-vehicle unit is
  the ride itself — a commandeered civilian car is protected while
  it is his ride, and stops being protected when he takes another.

**The managed lock** — desired state, evaluated every frame:

| Situation | Lock |
|---|---|
| Officer in the car | unlocked (`why=inside`) |
| Custody entry in `kCustEntering` into this car | unlocked (`why=place`) |
| Officer on foot within 3.5 m of the car | unlocked (`why=near`) |
| Otherwise (on foot, away) | **LOCKED** (`why=away`) |
| Off duty | released to unlocked, slot dropped (`why=offduty`) |

The placing term is state-based, not timed: it holds for exactly
the span the custody entry is walking to the car (the supervision
settles it seated or fails it at its own hard deadline), so the
window is as tight as the flow itself. Once seated, the prisoner is
inside a car that re-locks when the officer walks away — exits
ignore locks, so nothing is trapped.

**Hygiene** — both natives probe-gated via `nativeIsAvailable`
(the write `0x3b2646b62e7bbe11` and the readback
`GET_VEHICLE_DOOR_LOCK_STATUS 0xa09765d2ade13cae`, dev_ng
`commands_vehicle.sch:1774`, SDK `natives.h:23027`); a probe miss
retires the whole feature — stock lock behaviour, no partial
locks. Writes only on a desired-state change, plus a 500 ms
readback re-assert (the game can move the state itself — an entry
flips LOCKED_INITIALLY, the garage writes its preview/claim pair);
a re-assert writes only when the readback actually disagrees
(`why=reassert`). One stations line per actual write:
`duty car lock=<1|2> veh=<handle> why=<tag>`. No per-frame lines.

**Residual, stated honestly:** the approach term is a radius, not
an identity check — a thief already standing at the door in the
same seconds the officer walks up to his own car shares the
unlocked moment. The window exists only while the officer is
within 3.5 m of the car, i.e. standing right there; the theft the
order reports (car taken while he works a stop metres away) is
the locked case.

## Gates

- Fingerprint 5/5 · signature PASS · post-checks PASS (both builds)
- Clean == incremental **byte-identical**
- Host suite **162 passed / 0 failed** (unchanged — it covers the
  pure DLS functions, not this live path)
- Census **115, unchanged** (delta 0 — no boot battery touched;
  headline `passed=8` expectations unaffected)
- Source ZIP: 82 entries, manifest identical to the base ZIP,
  contents differ in exactly `src/core.cpp`, `src/duty.h`,
  `src/menu.cpp`; every member verified byte-identical to the
  built tree. Source-implemented only — the rows below are the
  hardware proof.

## Hardware rows

(a) **Theft bait:** on duty, take a car, leave it at a stop, walk
away and bait the suspect or a bystander into taking it — handle
rattles, no entry, no theft. Walk back to the car yourself: you
get in freely. (Stations should show `duty car lock=2 … why=away`
then `lock=1 … why=near`.)
(b) **Place under lock:** with the car locked (you're away from
it), walk a prisoner to it and Place in Vehicle — he gets in.
(c) **Take Out under lock:** prisoner seated, car locked — Take
Out of Vehicle: he gets out normally.
(d) **Transport collection under lock:** prisoner seated in your
locked car — Request Transport and let the escort collect him end
to end (exit, walk to the van, delivery) with you standing away.
(e) **Off duty = stock:** go off duty, then let an NPC take the
same car — vanilla behaviour, no protection.
(f) **Mid-shift swap:** take car A, then take car B instead —
B is protected when you leave it; A is back to stock (stations:
`lock=1 … why=switch` for A).
