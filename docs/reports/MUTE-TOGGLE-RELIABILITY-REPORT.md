# MUTE TOGGLE RELIABILITY — fix report (2026-11-08)

**Candidate:** `6821b2edbdcdd329f217d43a107e1f6e2ca1fa9f7d5f62c6db8a8ad0a41ade90`
**Size:** 1,077,248 B — ⚠ **same size as `57e7d6ed` and `2ff54f31`** (the
1,077,248 B club now has three members). SHA-256 is the only distinguisher.
**ModuleId:** `31dc9688725f078d665861790fd5eb12f998aad0`
**Baseline:** `2ff54f31` (button-icon aspect fix). Joins no stack until his
verdict. Hardware NOT TESTED — this build exists for the retest below.

## His report

"Atm, mute toggle doesnt work reliably.. shoud on/off on any stage that is
not forced." — the D-pad Down hold mute toggle (Phase 4) sometimes does
nothing, sometimes needs repeating, especially right after the siren is
engaged. His spec: the manual toggle governs on/off on ANY stage that is
not forced (`mute=` absent).

## The defect, in plain words

The toggle did not remember its own switch. It GUESSED the current mute
state from the live sound, in two places:

1. **The press-edge guess.** When the D-pad press started, the old
   `DlsCaptureMuteBase` read `IS_VEHICLE_SIREN_AUDIO_ON` and treated
   "sound off" as "muted". But the game's audio also reads OFF for a
   moment right after the siren engages — the game randomly delays siren
   audio (`bRandomlyDelaySiren`). So on a fresh, unmuted siren the
   capture concluded "muted", and when the hold fired, the flip wrote
   "unmuted" — which is where things already stood. No change, while the
   feed claimed otherwise. The toggle felt dead exactly in the window
   right after tapping into a stage.
2. **The runtime re-guess.** Every frame on an unpinned stage,
   `DlsSirenTick` overwrote the manual state with `!audioOn` again, so
   the stored state the toggle flips was corrupted between presses by
   the same misread. Worse, the capture function also ASSIGNED the
   stored latent from its live read — that assignment was the desync
   itself, and it is gone.
3. **Nothing re-asserted the manual state.** On an unforced stage the
   runtime only wrote the mute flag once — the frame a stage pin lifted.
   The game resets the flag to unmuted when a vehicle is created or
   populated (game source: `VehicleFactory.cpp`, `vehiclepopulation.cpp`),
   so a manual mute could silently evaporate under a running siren with
   nothing ever writing it back.

## Why the write itself is sound (game source)

`SET_VEHICLE_HAS_MUTED_SIRENS` sets `bSirenMutedByScript`, and the game's
audio gate reads it live — `GTAV Source/src/dev_ng/game/Vehicles/
VehicleFlags.h`:

```cpp
bool GetIsSirenAudioOn() const { return (!bSirenMutedByScript &&
    !bSirenMutedByCode && (bHasSiren && bSiren && !bRandomlyDelaySiren)); }
```

The flag takes effect on a running siren the moment it changes. Only the
plugin's state handling was wrong; the mechanism never was.

## The change (src/dls_mem.cpp only)

1. **The manual mute is a stored state.** `g_dlsMutedLatent` is the one
   truth, flipped ONLY by the toggle. `DlsDleftFireHold` now flips the
   latent directly (`!g_dlsMutedLatent`), stores it, writes
   `SET_VEHICLE_HAS_MUTED_SIRENS(veh, latent)` once, and posts the same
   feed wording as before ("Siren muted" / "Siren sound on", with the
   "(latent)" variants when the siren is off). `DlsCaptureMuteBase` and
   `g_dleftBaseMuted` are deleted, together with their two press-edge
   call sites (Left and Down rising edges) and `DlsSirenEffectiveAudioOn`,
   whose only reader was the capture. Grep confirms nothing else read
   any of them.
2. **Unforced stages assert the manual state every frame.**
   `DlsSirenStep` (the pure function): on an Auto mute leg (`mutePin < 0`,
   native available) the plan now always carries `setMuted = true` with
   `mutedValue = manualMuted` — the pin-lift restore is simply that same
   write on that frame, no longer a special case. `mutePinned` stays
   false for Auto, so pin bookkeeping, the effective-audio latch and the
   savedMuted provenance are unchanged. Forced legs (`mutePin >= 0`) are
   bit-for-bit as before; the declared yield leg and everything else in
   the function is untouched.
3. **`DlsSirenTick` takes the latent as-is.** The caller already passes
   `g_dlsMutedLatent` itself; the shell's `toggleMuted = !audioOn`
   overwrite is deleted. The rt/state lines keep their exact formats —
   the `toggle=` field now shows the stored latent, while `sirenOn=` /
   `audioOn=` keep reading the natives as evidence of the flag's effect.

One downstream consistency note: `DlsOffEnterInstance` (the DLS master-Off
teardown) calls the step with both legs Auto and writes the plan — with
the per-frame assertion it now also writes the manual latent there, which
is exactly what its own comment always described ("the manual toggle's
CURRENT latent back onto the vehicle").

## Host suite — expectation changes (deliberate)

The siren step battery's Auto-mute rows were updated to the new contract,
nothing else:

- "Auto / Auto, unpinned" (both manual states): was *no mute write*,
  now *setMuted write carrying the latent*.
- The declared yield=0 amendment row and the declared hold-lifting row:
  their `!sp.setMuted` terms became `sp.setMuted && !sp.mutedValue`
  (manual latent unmuted in both rows).
- The pin-lift mirror row and the "full Auto exit" rows already expected
  exactly this write and pass unchanged.

**Total is unchanged: 128 passed, 0 failed** (the siren step battery
still contributes 24) — the edits changed expectations inside existing
checks, not the number of checks. Scope note: the host suite covers the
pure step function's plan; the live classifier/flip path is not
host-covered, so this fix's proof is his hardware retest.

## Gates

- Incremental (`./build-inc.sh`, 1 unit: dls_mem.cpp) and clean
  (`./build.sh`) **byte-identical** (`cmp` direct), both `6821b2ed…`.
- Fingerprint **5/5** + signature audit **PASS** + post-checks **PASS**
  on both builds.
- Manifest vs `2ff54f31`: **only `src/dls_mem.cpp`** in the NRO inputs,
  plus `tools/host-suite/batteries.cpp.inc` (host-side expectations; it
  does not ship in the NRO). Nothing else differs.
- Self-test census **112 unchanged** (9 + 10 + 93).
- Tests NRO `82d2bda5…` preserved. `TASK_ARREST_PED` **0** in source and
  binary.
- Host suite re-run: **128 passed, 0 failed** (see above).

## His retest, in simple words

On the Stanier, DLS On, in a police car:

1. Tap Left to **Stage 2** (not forced), siren sounding. **Hold D-pad
   Down** — sound goes off. **Hold again** — sound back on. Repeat
   several times in a row: every hold must flip it, first try, every
   time — including a hold pressed **right after tapping into the
   stage**, which is where it used to feel dead.
2. Same on **Stage 3** (also unforced).
3. **Stage 1** is forced-muted by the config: the toggle must NOT
   override the stage there — holds on Stage 1 leave the stage's mute
   in charge, exactly as before.

Carried rows still owed on this candidate (from the builds it stacks):
tap-Left engages the siren from cold + hold-Left disengages it; ALPR
green ("Clear") reads no longer appear; DLS Off + hold Left switches the
stock siren fully off; the Breathe-Off hold survives stepping out of the
car; the button icons at correct aspect (welcome binds, corner hint,
menu L/R).
