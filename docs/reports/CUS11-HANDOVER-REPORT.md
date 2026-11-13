# CUS-11 — prison-guard handover fix (weekend fix #2)

Built 2026-11-13 on the PUR-14 candidate. Prep:
`~/workspace/lspdnx-parity-audit/WEEKEND-FIX-PREP-2-CUS11.md`
(audit seam A5 — the stop→custody→booking→court chain's one
broken hand-off; hardware-diagnosed 2026-11-01: the booked pair
stood face to face at the dropoff indefinitely).

## Candidate

- **SHA-256:** `91c3f12a42effe122b489dba449809438a379403a3826a378a41eedff0306ea4`
- **Size:** 1,089,536 B · **ModuleId:** `8c0414f0cd49d56f59babc0de7e653bf99c35949`
- **File:** `~/workspace/lspdnx-91c3f12a.nro`
- **Source ZIP:** `~/workspace/lspdnx-src-91c3f12a.zip` —
  SHA-256 `cfd89098ba9568991b530a4b051e8770a9245457de3385e30c7a59a61934b762`,
  863,380 B, 74 files, list identical to the base ZIP, every
  entry byte-identical to the built tree.
- ⚠ **Size collision:** 1,089,536 B is now **six-way** among
  delivered NROs in `~/workspace` — `114ef1bf`, `c597a358`
  (closed takeover-era), `32d63cf0`, `666acac1` (v0.9.4),
  `03aff3dd` (PUR-14), and this `91c3f12a`. The SHA-256 is
  the only identity — verify it before copying to SD.

## Base discipline

The untouched tree clean-built first and reproduced the
PUR-14 candidate
`03aff3dd16100c1ee4beb46302dc325849254baf01c292e5000b3dcb6148000d`
byte-for-byte before any edit. The PUR-14 guard is untouched
(re-grepped: `PursuitEndFromCallout` still origin-gated in
`src/backup_pursuit.cpp`). Manifest diff vs the `03aff3dd`
source ZIP: exactly one file — **`src/custody.cpp`**.

## Part 1 — full release sequence at both booking release sites

Both booking release sites released with
`SET_PED_AS_NO_LONGER_NEEDED` only, while placement had set
`SET_PED_KEEP_TASK(guard, true)` and
`SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(guard, true)` — so the
face-each-other task and both latches survived the hand-back.

Both sites now go through one shared helper,
`CustodyBookReleasePed` (custody.cpp:1798), applying the
tree's own release sequence to each ped:

```cpp
if (g_sn.clearTasks) TASK::CLEAR_PED_TASKS(ped);
if (g_sn.keepTask)   PED::SET_PED_KEEP_TASK(ped, false);
if (g_sn.blockEvents)
    PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(ped, false);
if (g_sn.pedDone)    ENTITY::SET_PED_AS_NO_LONGER_NEEDED(&p);
```

Sites: the `CustodyBookTick` idle cleanup (120 m / `cleanAt`
60 s — timing unchanged) and `CustodyBookTeardown`
(duty-off; the guard always, the prisoner when the pair owns
him — the teardown's stage ownership split is unchanged).

"Used everywhere else" verified by grep — the same
four-step sequence (probe-gated on the same `g_sn` flags) is
the release at `CustodyClearEntry` (custody.cpp:652-658) and
both transport legs (the `PtxFail` unit release,
custody.cpp:2199-2213, and `CustodyTransportCancel`,
custody.cpp:2312-2323 area). The booking pair was the only
release in the file skipping the first three steps. No new
native, no new probe — all three natives were already probed
via `ProbeStopNatives`.

## Part 2 — the walk-away leg

At `CustodyBookTick`'s `kBookHold` expiry — the fade-in
moment — the new `CustodyBookWalkAway` (custody.cpp:1824)
walks the pair apart, PC Arrest Manager `Jailer.cs`
`suspectOutOfCar` pattern: prisoner to the vehicle's
`RelativeBack*8` at 1.4 m/s, guard to `RelativeBack*9` at
1.5 m/s. Targets are captured from `g_book.veh` while it is
still the booking vehicle, via
`GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(veh, MakeVec(0,-8,0))`
/ `MakeVec(0,-9,0)` (probe `g_sn.offset`, pullover.cpp:171;
in-file precedents custody.cpp:2351, :2713). The face tasks
are cleared first, then exactly one
`TASK_GO_TO_COORD_ANY_MEANS(ped, target, speed, 0, false, 0, -1.0f)`
per ped (probe `g_cun.goToCoord`, custody.cpp:132; verbatim
precedent the transport escort's walk-back, custody.cpp:2817;
the clear-then-issue-on-one-ped shape is also in-tree at
custody.cpp:385). The guard keeps his mission-entity +
keep-task latches through the walk so the game cannot steal
the task; Part 1's release drops them at cleanup.

Fallback, per prep: guard-mode only (`mode != 0` returns);
if `g_book.veh` no longer exists at Hold expiry, or either
probe flag (`g_sn.offset`, `g_cun.goToCoord`) is down, the
walk is skipped for that booking — Part 1 still fixes the
stranding on its own. Keeper-window design, the 120 m / 60 s
release timing, the second-booking refusal, the record write
and the cells flow are all unchanged. No per-station walk
targets invented. **CUS-12 (the walk-IN leg) is not in this
build.**

## Gates

- Fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** (both builds)
- Clean == incremental **byte-identical** (incremental
  recompiled exactly one unit: custody.cpp)
- Host suite **160 passed / 0 failed** — unchanged total, as
  expected: the suite covers the pure DLS decision functions,
  not the live custody paths; this fix's proof is the
  hardware rows below.
- Census **112, unchanged** (Check 9 / Check1 10 /
  Check2 93; selftest.cpp untouched, as expected — no
  self-test change in scope).

Desk re-verification after the build: both booking release
sites call the full-sequence helper for guard and prisoner;
the walk is issued only from the Hold-expiry branch, gated
on veh existence + both probes.

## Hardware proof rows (from the prep, verbatim)

1. Book at MRPD, stay in the yard: after fade-in the pair walks
   away behind the car instead of facing each other; nobody is
   left standing at the dropoff when you return after 60 s /
   driving off and back.
2. Book, drive 120 m+ immediately: cleanup fires mid-walk,
   pair released cleanly, no stuck guard on return.
3. Duty off during the hold: teardown releases the guard with
   tasks cleared (J-02 leg) — no stranded prisguard at the
   dropoff next duty.
4. Second booking while a pair is live still refuses cleanly;
   after their cleanup it books normally.

Source-implemented; none of the four rows is hardware-proven
until his boot.
