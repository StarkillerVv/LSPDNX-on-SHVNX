# CYCLE TONE — build report (2026-11-08)

**Candidate:** `00b9b0e4f1424a93ef6c2d2bf23c0db5aa98cb2b8c10b15b833bdfd6b1099d2d`
**Size:** 1,081,344 B — a new size; no collision with any earlier candidate
(the 1,077,248 B club keeps its three members). Still verify by SHA-256.
**ModuleId:** `349f3b4a90f294768177ecaffd6f1a6876b26885`
**Baseline:** `6821b2ed` (mute-toggle reliability fix — the tree was verified
byte-identical to `lspdnx-src-6821b2ed.zip` before editing). Joins no stack
until his verdict. Hardware NOT TESTED — this build exists for the retest
below.

## His order

Given in the siren-audio side chat (2026-11-08 09:53) and passed to this
chat with the G3 constraints attached: **add cycle_tone on D-pad Down
press** — a TAP of D-pad Down cycles the siren tone Wail → Yelp → Priority
→ Wail (ELS order), with plain-word feed feedback ("Tone: Wail" / "Tone:
Yelp" / "Tone: Priority"). Hold Down stays the mute toggle, built stacked
on the mute-reliability fix in the same Down classifier.

## What was built, in plain words

- The Down tap slot was reserved and inert; it is now wired into the
  existing measured-duration classifier, untouched in its discipline:
  a press shorter than 600 ms is a tap and cycles the tone; a press at
  or past 600 ms is the mute hold. **Every press still produces exactly
  one action, exactly once** — a tap never toggles mute, a hold never
  cycles the tone — including when the press's context drops mid-press
  (menu opens, seat left), where it is classified at the drop by its
  duration-so-far, exactly as the Left classifier has always done.
- The tone is a plugin-side stored state (a latent, like the mute
  latent): session-only, starts at Wail, and **persists across stage
  cycles and across siren engagements** — re-engaging the siren brings
  back the tone you left.
- The tap acts **only** while the DLS master setting is on, a stage is
  active (not Off), and the siren is engaged on the bound car. In every
  other state the tap is fully inert — no feed, no log, no state change.
- Actuation is a per-frame drive in DlsTick, in the same block and
  vehicle binding as the siren runtime: while the latent is Yelp or
  Priority **and the siren is sounding** (native siren on AND native
  siren audio on) with the player driving, it keeps the game's horn
  state raised (the lever below). It releases — stops issuing — the
  moment any of those stops holding: tone back at Wail, stage Off /
  hold-off disengage, siren off or muted, player out of the driver's
  seat, vehicle change (the drive rebinds, like the siren pins),
  DLS master Off, scene-owned window, bound vehicle gone. While the
  player holds the horn input himself (L3 — control 86, INPUT_VEH_HORN,
  read in pullover.cpp's proven StopHornDown shape) the drive stands
  aside: his own input already raises the state.

## The lever, verified before use

There is no tone-select native and no tone index (G3). The tone the
player hears is the UpdateSiren machine's: SLOW by default, FAST only
while its horn state reads on. The build's one lever is that state,
through `START_VEHICLE_HORN`:

- **dev_ng** `commands_vehicle.sch:2403`:
  `NATIVE PROC START_VEHICLE_HORN(VEHICLE_INDEX VehicleIndex, INT
  TimeToSoundHorn, INT HornTypeHash = 0, BOOL isMusicalHorn = FALSE)
  = "0x8024c4a99a470a8e"`
- **SDK** `natives.h:23372`: `VEHICLE::START_VEHICLE_HORN(Vehicle,
  int32_t, int32_t, bool)` invoking hash `0x8024c4a99a470a8e`.
- **Game source:** the native is `CommandSoundCarHorn`
  (commands_vehicle.cpp:8154, registered at :15784), which calls
  `audVehicleAudioEntity::PlayVehicleHorn(seconds, false, true)`.
  `audVehicleAudioEntity::IsHornOn()` (vehicleaudioentity.cpp:11043)
  is `m_HornSound != NULL || m_PlayerHornOn` — **the same function
  UpdateSiren reads** for SLOW↔FAST. And in PlayVehicleHorn, when the
  siren audio is on and a siren loop is playing, with the player as
  driver it sets `m_PlayerHornOn = true` and returns **before starting
  any horn sound**. So G3's "single most promising unproven lever" is
  in fact source-proven linkage: in the sounding state the call raises
  exactly the state the tone machine reads, with no horn recording
  mixed in. The drive's audio gate is what guarantees that branch:
  `IS_VEHICLE_SIREN_AUDIO_ON` returns the game's own
  `GetIsSirenAudioOn()` (commands_vehicle.cpp:2256) — the very gate
  PlayVehicleHorn branches on — so the call can only ever land in the
  sounding state, and a muted siren (pin or manual) takes no drive at
  all, which also means the siren set's HORN child can never be
  started through this path on a muted car.
- The game's own input processing clears `m_PlayerHornOn` via
  StopHorn on its own cadence, so the drive reissues **every frame**
  rather than trusting one call's duration; the 1000 ms duration only
  bounds what a call could sound if it ever landed outside the gate.
  There is no stop-horn native in the surface: release is stopping
  the reissue, and the state dies on the game's own cadence.
- **Probe rule honoured:** the native is probed with
  `nativeIsAvailable(0x8024c4a99a470a8e)` before any call, lazily at
  first tone use. If it is ever unavailable, the cycle still advances
  and feeds, the drive never issues (fail dark), and one log line —
  `tone horn native unavailable` — runs once. The probe is file-local
  in dls_mem.cpp rather than a new `g_p2n` field: that struct lives in
  core.h, and touching it was not strictly needed to keep this change
  to the one expected file (the lazy first-use probe follows the
  tree's own EMS probe pattern in backup_pursuit.cpp).

Log evidence in stations.txt: `tone cycle -> yelp` (etc.) per tap,
`tone horn on` when the drive starts on a binding, `tone horn off`
when it releases.

## Honest scope — read before judging steps 2 and 3

**Yelp and Priority actuate through the SAME single lever in this
build** — the horn state; the game exposes nothing else. Which
recording the FAST state actually plays is the game's own call: the
"FAST" child (yelp) only when its sequential-siren-press counter is
exactly 1, otherwise the "WARNING" child (priority) — and that counter
is driven solely by **his own L3 presses** (Vehicle.cpp
ProcessSirenAndHorn), in a path the plugin can neither read nor write.
So steps 2 and 3 may sound identical on the stock set, or differ
depending on his L3 history. His hardware run settles what the steps
really are; if the recordings don't match the labels, the labels get
corrected — the mechanism is identical either way. Also still
hardware-unproven (source says it should work; the port is the
judge): that the FAST state engages and holds audibly from script
calls against the game's StopHorn cadence — the every-frame reissue
is the design answer, and a tone that flickers back to Wail between
reissues is the failure shape to listen for.

Conservative choices, stated plainly (per the order's pass): the tap
acts only while the siren is engaged (cycling a latent while off was
the alternative — rejected, flagged here); the "Tone:" feed line
rides the plain Notify post rather than the stage/mute slots, so it
can neither retire a "DLS: N" / "Siren muted" line nor be retired by
one; duty end is not a separate release — the drive is bound to the
sounding siren on the bound car and dies with the stage/siren/seat/
vehicle context listed above, the same terms the stage itself lives
by. This build is independent of the patchday6ng siren DLC test pack:
SLOW/FAST/WARNING are different stock recordings, so the cycle already
means something on the stock set.

## The change (src/dls_mem.cpp only)

- New tone state (`DlsToneState g_dlsTone`: latent, probe flags,
  drive bookkeeping) beside the Down classifier state.
- `DlsToneCycleTap` (gates + advance + feed + log),
  `DlsToneTick` (the drive), `DlsToneStandDown` (release, also called
  from DlsTick's vehicle-gone detach and its scene/Off else branch),
  `DlsToneHornReady` (the probe), `DlsToneHornHeld` (the L3 stand-
  aside read).
- Classifier wiring: the Down release path and the context-drop path
  now classify a sub-600 ms press to `DlsToneCycleTap`; hold paths
  byte-for-byte the baseline's. Classifier header comments updated to
  name the tap's new action.
- Nothing else: the manifest vs `6821b2ed` is **src/dls_mem.cpp
  only**. No host-suite expectation changes (tone logic is
  classifier/tick-side; no battery covers it — the suite's honest
  scope is the pure DLS decision functions, and this feature's proof
  is the hardware retest below).

## Gates

- Incremental (1 unit: dls_mem.cpp) + clean `./build.sh`
  **byte-identical** (`cmp` direct), both `00b9b0e4…`.
- Fingerprint **5/5** + signature audit **PASS** + post-checks **PASS**
  on both builds.
- Self-test census **112 unchanged** (9 + 10 + 93). Host suite
  **128 passed, 0 failed**.
- Tests NRO `82d2bda5f719d035e1f467a94ddb9ad44f3e7c35017d5b7621f0102a40e9dcf3`
  preserved (canonical keep copy verified on disk). `TASK_ARREST_PED`
  **0** in source and binary.

## His retest, in simple words

On the Stanier, DLS On, in the police car, assets not needed for this:

1. Tap Left into a sounding stage (Stage 2 on the police config
   sounds). **Tap D-pad Down once** — feed says **"Tone: Yelp"**:
   the tone should change to the fast tone. **Tap Down again** —
   **"Tone: Priority"**: listen — it may sound the same as Yelp or
   different; **that is the question this build answers** (the game,
   not the mod, picks which recording plays, from your L3 use).
   **Tap Down again** — **"Tone: Wail"**: back to the normal tone,
   and it should stay there.
2. **Hold Down still toggles mute** exactly as the mute build: on
   Stage 2, hold = sound off, hold again = sound on — and a hold
   must never cycle the tone, a tap must never toggle mute. One
   press, one action.
3. **Tone survives stage cycles:** set Yelp, then tap Left through
   Stage 3 and around (Stage 1 is forced-muted — judge on the
   sounding stages): the chosen tone is still in charge when you
   come back around.
4. **Tone survives re-engagement:** hold Left (siren off), tap Left
   back in — the tone you left returns with the siren.
5. **A muted siren stays silent:** with the tone on Yelp, hold Down
   to mute — full silence, no horn or whoop leaking under it;
   unmute and the tone is back.

Carried rows still owed on this candidate: the mute-reliability
retest from `6821b2ed` (holds flip first try on Stage 2/3, including
right after tapping in; Stage 1's forced mute not overridden); and
from the builds below it: tap-Left engages the siren from cold +
hold-Left disengages it; ALPR green ("Clear") reads no longer
appear; DLS Off + hold Left switches the stock siren fully off; the
Breathe-Off hold survives stepping out of the car; the button icons
at correct aspect (welcome binds, corner hint glyph, menu L/R).
