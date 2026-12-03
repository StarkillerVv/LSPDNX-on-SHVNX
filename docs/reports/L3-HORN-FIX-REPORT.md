# L3 Horn Fix — siren-off double-honk fixed, siren-on horn NOT buildable

Candidate **`c2647329`** — 1,216,512 B, SHA-256
`c2647329ecca81b4b4c63921e1b271032824a7906b5217e59c942beb03fb8142`,
ModuleId `580a7f69…`. ⚠ **Same size as base `c9e03a4f` — verify by hash
before booting.**

Base `c9e03a4f` reproduced byte-for-byte before editing. Clean build
fingerprint 5/5, signature PASS, post-checks PASS; incremental
byte-identical; self-test census **129 held**; host suite **164/0**
(was 163 — one new battery, "tone siren-off reset gate", nothing
removed or weakened). Source ZIP `lspdnx-src-c2647329.zip`, SHA-256
`c0a9b88cc5e3ac40596d43f981d8b29e23b2981bb884d4065d42b825bcb3f4f5`,
76 files, same layout as the base ZIP.

Bug report (StarkillerVv, 2026-11-15 05:43): "When siren off, horn is
glitchy, kinda played twice.. thats not good set it as before. And
when siren is on, the sound played when pressing horn should be horn,
not yelp." Two legs. Leg 1 is built. Leg 2 is NOT buildable — the
gap is named below, no fake horn shipped.

## Files changed (4)

- `src/dls_mem.cpp` — the gate at the siren-off early return and in
  `DlsToneStandDown`; the pure `DlsToneOffResetStep` definition;
  header-comment record of the conviction.
- `src/dls.h` — declaration of `DlsToneOffResetStep`.
- `tools/host-suite/extract.py` — `DlsToneOffResetStep` added to
  WANTED.
- `tools/host-suite/batteries.cpp.inc` — one new battery, "tone
  siren-off reset gate" (all four input combinations pinned).

## Leg 1 — the convicted double-play mechanism

Read from the code and the build 2699 source tree
(`src/dev_ng/game/audio/vehicleaudioentity.cpp`,
`src/dev_ng/game/Vehicles/Vehicle.cpp`), not assumed.

The police horn sound lives in the siren loop slot. For a
law-enforcement vehicle, `PlayVehicleHorn`'s player branch stores
the horn sound in `m_SirenLoop` (siren bank `HORN` entry) and sets
`m_PlayerHornOn = true`. `UpdateSiren`'s OFF case runs every audio
update:

```cpp
if (m_SirenLoop && !IsHornOn())
    m_SirenLoop->StopAndForget(true);   // IsHornOn() =
                                        // m_HornSound != NULL ||
                                        // m_PlayerHornOn
```

`DlsToneTick`'s siren-off early return called `DlsToneReset("siren
off")` on **every tick**, and `DlsToneRelease` clears the horn bit
(`DlsToneSetBit(false)`, audio entity +0x838 bit 1) and zeroes the
press counter. So while he held L3 with the siren off, the game
re-created the horn sound every frame (input layer: hold ≥ 200 ms
→ `PlayVehicleHorn()`) and the mod cleared the bit every tick —
each clear made `UpdateSiren`'s OFF case kill the horn sound, and
the next frame re-created it from the start. The horn restarted
over and over: glitchy, played twice. That is the whole defect —
one write (the bit clear) fighting the game's own horn handling.

Honest correction to the report's premise: the siren-off reset
predates the L3 build **byte-for-byte**. The diff of
`lspdnx-src-e8c56d0e.zip` against the tree shows the siren-off
early return untouched by the L3 build (same line, shifted only by
the L3 additions). The L3 order is what put the horn under test
and exposed the defect, not what introduced it. It was live in the
tone runtime since the ELS-way build — it only bites once the
surface has been validated (the release writes nothing while
`rt.audio` is unset, i.e. before the siren has ever been on in
that car), which is why it went unnoticed through the tone testing.

## Leg 1 — the fix

The per-tick release is now gated by the pure
`DlsToneOffResetStep(live, hornHeld)` — `live && !hornHeld` — at
both per-tick release sites:

- Siren-off early return (`DlsToneTick`): resets only when the mod
  owns live tone state (`tone != Wail || asserting || pending` — a
  counter hold implies asserting, a re-entry wait implies pending)
  and the horn is not held (`l3Now`, the tick's own edge read). The
  release fires exactly once, on the transition tick (live state
  goes idle in the reset, so later ticks skip). With the siren off
  and the tone state idle, the mod writes **nothing** on the horn
  path — pure vanilla horn.
- Runtime stand-down (`DlsToneStandDown`, DLS Off / scene owns the
  sync): the same gate, with a fresh `StopHornDown()` read (this
  path runs instead of the tone tick, so the tick's edge read is
  stale). Same class, same fight, fixed the same way.

Deliberately NOT gated: the `!driving` and vehicle-change
releases. There the mod is detaching from a car it may have
asserted on, and the bit must be left clean — a stuck bit on a
driverless car would hold a FAST loop live (the FAST case leaves
the loop up while `IsHornOn()` is true). A skipped reset is not
lost state: a live burst self-cleans on the release edge (the
deferred expiry fires) or on the next live tick.

## Leg 2 — siren on: the press plays Yelp, must play the horn — NOT BUILDABLE

What the press did, from the code:

- **Before the L3 build** (`e8c56d0e` source): holding L3 at Wail
  also played a siren tone, never the horn. Vanilla: the hold
  calls `PlayVehicleHorn()` (bit set, no horn sound — see below),
  `UpdateSiren` switches SLOW → FAST, and the FAST loop is born
  on the stale press counter — 0 in the mod's flow (the final
  release zeroes it) → the WARNING child = **Priority**.
- **After the L3 build** (`21a5425d`): the hold block writes the
  counter pick for the current tone every tick — at Wail that is
  1 → the FAST child = **Yelp**, deterministically. At Yelp and
  Priority the hold changes nothing audible (the live loop stays).
- So the L3 build changed the Wail hold from Priority to Yelp. In
  **neither** build did the press play the plain horn. Leg 2 is
  not a regression the L3 build introduced — it is a request
  against the game's own design.

Why no mechanism produces the plain horn while the siren sounds
(all read from the 2699 source, not assumed):

1. `PlayVehicleHorn` is the ONLY horn-playing function. With the
   siren audio on, its first act for the player driver is
   `m_PlayerHornOn = true`, and then, **if the siren loop is
   live (or the state is FAST), it returns without creating any
   horn sound** (`vehicleaudioentity.cpp`, `PlayVehicleHorn`).
   The horn button with the siren on IS the siren's FAST switch
   (`UpdateSiren`, SLOW + `IsHornOn()` → FAST). That is the
   vanilla design: the horn button is the siren tone control on
   emergency vehicles.
2. `START_VEHICLE_HORN` (native `0x8024c4a99a470a8e`, dev_ng
   `commands_vehicle.sch:2403`, SDK `natives.h`, host index
   `registered=true`) is the **same function** via
   `CommandSoundCarHorn` (`commands_vehicle.cpp:8174`) — same
   early return while the siren loop is live. Calling it changes
   nothing.
3. The police horn sound and the siren loop share one slot
   (`m_SirenLoop`) for law-enforcement vehicles — they cannot
   sound together.
4. The other horn routes all return siren sounds while the loop
   is live: `SET_HORN_PERMANENTLY_ON` → `PlayHeldDownHorn` →
   `GetHornLoopRef` returns **BLIP** when `m_SirenLoop` is live;
   `USE_SIREN_AS_HORN` gives **HORN_FAST / HORN_SLOW** (20%
   roll). Both are siren sounds, not the car horn — not shipped
   as a substitute.
5. No script sound exists for the vehicle horn: script sounds
   resolve only real SOUND names, and the horn is a
   vehicle-audio-entity sound, not a script sound.

The release-reset to Wail from the previous order STANDS and is
untouched — the hold block and the release edge are unchanged.

The only known route to a real horn while the siren is engaged
is a mute-dip, NOT built: mute the siren for the hold (a second
mute source in the siren runtime, so the manual mute is not
corrupted), `START_VEHICLE_HORN` while the loop is down, then
`StopHorn` + counter 0 **before** unmuting or the siren resumes
as Yelp (OFF case: `IsHornOn()` → FAST), plus the ~350 ms
re-engage gate before the wail returns. The siren goes silent
for the honk — it does not keep sounding underneath — so it does
not meet "horn while the siren sounds", and it needs its own
probe. Left for his call; not built here.

## What did NOT change

Down-tap cycle, burst timings (8000/4000 ms), Down-hold mute,
muted-tap-unmutes-at-Wail, DLS stages, the L3 hold block, the
release-reset to Wail, the megaphone, the policeb self-test pins,
the v0.9.5 badge. No new native (none was needed for Leg 1;
`START_VEHICLE_HORN` was verified and rejected for Leg 2 on the
source evidence above). The `!driving` and vehicle-change
releases are byte-identical in behaviour.

## Hardware rows

- Siren off, DLS on, after the siren has been on in the car:
  hold L3 — one clean honk, held as long as the button, no
  stutter, no second honk; release — silence, siren stays off.
  (This is the exact flow that double-played: siren on, then
  off, then honk.)
- Siren off, DLS off: same — one clean honk.
- Siren on, Wail: hold L3 — **still Yelp while held** (Leg 2
  unchanged, see above); release — tone resets to Wail,
  `tone reset (l3 release)` in stations.
- Siren on, Yelp / Priority: hold L3 — tone unchanged through
  the hold; release — Wail.
- Regression watch: turn the siren on, tap Down to Yelp, turn
  the siren off mid-burst — the burst ends cleanly, no stuck
  tone, `tone reset (siren off)` once in stations.
