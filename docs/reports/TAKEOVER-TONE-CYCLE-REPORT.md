# Takeover tone cycle — ELS takeover, Sapphire tones, the ladder (2026-11-09)

Build order: StarkillerVv, main chat 2026-11-09 11:54, plus the
same-order amendment ("Make it logical siren use"), folded in
before delivery. **Amendment 2** (2026-11-09 12:51, "I want more
than 3 tones for police/fib cars"), **Amendment 3** (13:18,
"Sheriff and Park Ranger too") and **Amendment 4** (13:20, the
stock-primary ladder) built the ladder line through
`c597a358`. `a27d32c2` was the FIX BUILD for his
hardware verdict on `c597a358` (2026-11-09 20:04 + his
stations.txt): the wave-name addressing is convicted and
replaced by terminal-name addressing with a runtime
fallback and a fail-dark voice (see "The fix" below), and
the tone text moves to the feed family, over the minimap.
**THIS candidate is the CONTROL-MODEL REWORK** for his
verdict on `a27d32c2` (2026-11-09 20:40–20:53: the stock
wailing kept playing past the wreck — "i think you made
a mess here"): the fail-dark hand-back is REMOVED (no
stock siren system, ever), D-pad Down becomes a sound
switch, mute gaps stop resetting the ladder, and L3 is
implemented by us with on/off memory and the vanilla
hold logic on our ladder (see "The control-model rework"
below). **THIS candidate is the TABLE-DATA FIX** for his
verdict on `d1bfc9c8` (2026-11-09 21:25: "Only wail and
priority works"): the three dead rungs (Wail B, Yelp,
Yelp B) had empty terminal cells and fell back to wave
names; the fix fills their cloned terminal names —
extracted from the production Sapphire sounds rel — in
both 5-step tables (see "The terminal fill" below).
Data only: no control-model, addressing-form or logic
edits; the wave names stay as the rows' fallback column.

## Candidate

- **SHA-256 `68973ffb6fb6461811dc9d5ee723db1c8b45f6165124a5fc135468e44cd67022`**
- **1,101,824 B** — ⚠ **SIZE COLLISION with `d1bfc9c8`**:
  the build it supersedes is exactly the same size. The
  hash is the ONLY identity — verify it before copying.
- ModuleId `39b31a9e11844d8f77b257fc9f6df361297ea61f`
- **Supersession chain:** `3ae19147` (takeover build) →
  `114ef1bf` (Amendment 2, per-car ladders) → `b81ca2e6`
  (Amendment 3, sheriff family + pranger on the extended
  ladder; an UNBOOTED intermediate) → `c597a358`
  (Amendment 4, stock-primary ladder; BOOTED 2026-11-09 —
  the boot that convicted wave-name addressing) →
  `a27d32c2` (the addressing fix; BOOTED 2026-11-09 — the
  boot that convicted the fail-dark hand-back) →
  `d1bfc9c8` (the control-model rework; BOOTED 2026-11-09
  — the boot that convicted the empty terminal cells) →
  **`68973ffb` (the terminal fill — THIS candidate, the
  only one to boot)**.
- Base: candidate `d1bfc9c8`. Fidelity first: the
  untouched tree clean-built to `d1bfc9c8…` byte-for-byte
  before any change.
- **Files changed vs `d1bfc9c8`: exactly one —
  `src/dls_mem.cpp`** (the three terminal pairs filled
  in `kDlsToneTableExtended` and `kDlsToneTableStock`,
  plus the extraction-record comments) (verified by diff
  against the delivered `d1bfc9c8` source zip; build
  scripts, tools and every other source are
  byte-identical). Source zip SHA-256
  `c7d9a700d2dce8ceb7dbf2e6324ca6c81be47cd0ecf1a375431ee5f91caa4e37`
  (865,631 B, 74 files, contents verified byte-identical
  to the built tree).

## Gates

- Fingerprint audit **5/5**; signature audit **PASS**;
  post-checks **PASS** (all inside build.sh).
- Clean build == incremental build **byte-identical** (cmp):
  both produced `68973ffb…`. The incremental recompiled
  only `dls_mem.cpp` and relinked to the same hash.
- Host suite **128 passed / 0 failed**. Plain scope statement:
  the suite covers the pure DLS decision functions — the tone
  tables are DATA and the tone playback path is **NOT
  host-covered**; their proof is the hardware boot below.
- Self-test census **112, unchanged** (Check 9 + Check1 10 +
  Check2 93, re-counted with the census tool on this tree).
  `selftest.cpp` was not modified; no census change was
  needed and none was made.

## The fix (2026-11-09 — hardware verdict on `c597a358`)

### The conviction
His report (20:04): *"When i first enter the car theres
sound, but as soon as i switch dls stage to 1, ther sounds
never come back."* His stations.txt (`stations_7_nm4q.txt`)
convicts the addressing, and acquits the mute gate: stage
3, `sirenOn=1 audioOn=1 muted=0` — the plan's gate was OPEN
and the plays WERE issued (`tone play SIREN_WAIL_01 id=…`),
but every play finished instantly (`tone replay (finished)`
lines; `takeover off replays=10`). **A wave name does not
resolve as a script sound** — gate-zero Phase A's negative
outcome. The sound he heard on entering was the game-driven
Sapphire siren (the log's `audioOn=1` before the takeover's
forced mute landed); once the takeover owned the voice,
there was nothing behind our plays to come back. Nothing
else in the build was implicated: the latch suspect (the
mute gate sticking after a muted stage) is acquitted by
the same log lines.

### Fix 1 — terminal-name addressing, session fallback, fail-dark voice
- **The session addressing form.** The tone engine now
  carries a SESSION form, initialised from the table data
  value `kDlsToneAddressing` — whose shipped value is now
  **2 (wrapper)** and whose meaning is "initial form". Per
  row, the play name resolves through the session form's
  cell; if that cell is empty for the row, the row's first
  non-empty form in the order **wrapper → simple → wave**
  is used. The stock-primary step 1 has no wrapper cell,
  so it plays its simple name **`VEHICLES_HORNS_SIREN_1`**
  — the toneprobe-proven name — exactly as designed. The
  script-only rows (no terminals at all) still resolve to
  their wave name under every form.
- **Instant-finish detection.** A finish processed within
  **1500 ms** of its play is an INSTANT finish — the name
  did not resolve. (The watchdog's standing 1 s throttle
  governs finish processing; the window leaves ~500 ms of
  headroom over it.) A play still sounding at 1500 ms
  **settles** the form — logged once per session:
  `tone addressing settled: wrapper` (or `simple`).
- **Fallback.** 3 instant finishes on the session form
  kill it: wrapper falls back to simple —
  `tone addressing fallback -> simple` — the strike and
  replay counters reset, the live id is stopped and the
  current rung replays under the new form, inside the
  SAME engagement. No boot, no intervention.
- **Runtime fail-dark (a silent car is impossible).**
  **SUPERSEDED by the control-model rework below** — kept
  here as the record of what `a27d32c2` shipped. If
  the last form (simple) also takes 3 instant finishes,
  the voice is declared DEAD for this engagement:
  `tone voice dead — vanilla restored` is logged, the
  takeover stands down, and `DlsToneTakeoverOwns` returns
  false while the dead flag stands — so `DlsSirenTick`
  stops forcing the vanilla mute and the game's own siren
  (Sapphire-voiced through the pack) sounds again for the
  rest of the engagement. Once dead, no further plays are
  issued and the tap is inert (it stores nothing, exactly
  as under a mute). The dead flag and the form state
  reset when the engagement ends — siren disengaged,
  stage off, DLS off, or the bound vehicle gone — so the
  next engagement retries the wrapper form first.
- The wave form (0) is OUT of the runtime fallback chain
  (convicted) but remains a valid data value for the
  initial form; a data-chosen wave initial meets the same
  3-strike dead check. Stop/replay log lines now name the
  literal name each sound was actually issued under (the
  state keeps it), so stations.txt always names the form
  in play even after a fallback.

### Fix 2 — the tone text moves to the feed family
His words: the tone help text should be *"over the minimap
like the dls stage"*. The game STANDARD help slot the
first build posted to is the top-left surface — replaced.
`DlsToneHelpShow` no longer touches the help-slot natives
(its probe state is deleted); tone lines post through
**`NotifyTone`** (new in `src/core.cpp`, declared in
`src/core.h`), a sibling of `NotifyStage` / `NotifyMute`
in the single-instance TheFeed family with its own handle:
each post retires the previous tone line first, so one
tone line is ever up, bottom-left over the minimap in the
same band as the stage lines. Text unchanged — `Tone:
<label>`, posted on tap and on auto-revert, naming the
ladder's actual rung. Feedback stays fail-dark: the feed
family degrades to a plain post if its removal native is
unregistered, so a feed failure costs the text, never the
tone.

Everything else is unchanged: the three ladders and their
tables, the mute model, the classifier, the takeover
terms, the burst/interruption rules, and the logging style
otherwise. (The rework below then replaced the
burst/interruption rule and the hand-back half of Fix 1.)

## The control-model rework (2026-11-09 — his verdict on `a27d32c2`)

His report (20:40): *"the stock wailing continued to play
even when car exploded.. and its the only soud that
played.. i think you made a mess here.."* — the fail-dark
hand-back is the named cause: the voice was handed to the
game's own siren, which then ran unmanaged (the game's
machine does not stop for a wreck the way our tick does),
and it was the only sound because the takeover's plays
still were not landing. His orders 20:40–20:53 replace
the control rules wholesale. What ships:

### Rule 1 — no stock siren system, ever
The runtime fail-dark hand-back is REMOVED.
`DlsToneTakeoverOwns` no longer drops on the voice-dead
flag, so `DlsSirenTick`'s forced vanilla mute stands for
the whole engagement, dead voice or not. The watchdog's
dead branch stops the live sound in place and logs
`tone voice dead — silence (no vanilla hand-back)`; the
tick's voice-dead leg issues no plays and stops anything
live. A dead tone is SILENCE. On vehicle death the tone
stops (the detach stand-down, unchanged) and nothing of
ours un-mutes the wreck — there is no un-mute path left
in the tone engine at all.

### Rule 2 — resets
The tone position resets to ladder STEP 1 when the
SESSION ends: siren off via the DLS paths (hold-Left
disengage / stage OFF), duty end (the engagement's own
end paths), boot, car change. Step 1 is each ladder's
current first tone — the tables do not change. The one
exception is the L3 memory restore (rule 5).

### Rule 3 — stage cycling never resets the tone
The tick's interruption block is replaced by a GAP
block: an effectively-muted decision (a config `mute=`
pin, the sound-off state, pullover quieting — the
composition is the standing one: the stage pin's value
while pinned, the manual latent otherwise) stops the
sound and keeps the position (`tone gap (muted) —
position kept`). When the gap lifts, the CURRENT rung
resumes. Burst timers run on the game clock through the
gap — the expiry check runs on the first un-gapped
frame, so a burst whose time elapsed behind a muted
stage has reverted when sound returns, and one with time
left resumes with its remaining time. Cycling stages —
including onto the muted Stage 1 — never touches the
position.

### Rule 4 — D-pad Down is the sound switch
The manual-mute TOGGLE is removed (`DlsDleftFireHold`
deleted). HOLD Down now SETS the sound off
(`DlsSoundHoldOff`): it writes the same stored latent
(`g_dlsMutedLatent`) the mute model has always consumed,
so the composition is unchanged — effective silence =
config pin OR sound-off OR pullover quiet (the last two
legs are the pin and the latent; there is no separate
pullover flag in this tree, quieting composes through
the same decision) — only the latent's DRIVER changed.
A hold while already off does nothing new. While the
sound is off, a Down TAP is the WAKE (`DlsDownTap`): the
latent clears and the ladder resets to step 1, which the
tick then plays (or holds behind a config pin until it
lifts). While the sound is on, a Down TAP is the tone
cycle, exactly as before.

### Rule 5 — L3, implemented by us
**Ownership.** While the DLS driving gate is live (driver
in the bound vehicle, menu closed, DLS On), control 86
is disabled for the game in groups 0+2 on every frame
and sampled disabled-aware — `IS_CONTROL_PRESSED(0, 86)
|| IS_DISABLED_CONTROL_PRESSED(0, 86)`, the headlight
handler's proven shape for id 74. The game's
`ProcessSirenAndHorn` therefore never sees the press:
**it cannot flip the siren flag, arm its own pending
switch, or sound its horn/FAST states**, and every
`SET_VEHICLE_SIREN` edge in the L3 paths is written by
this plugin — one owner, by construction. Outside the
gate (menu open, on foot, DLS Off) control 86 belongs to
the game, as before.

**Desk step — the vanilla machine** (game source,
`src/dev_ng/game/Vehicles/Vehicle.cpp`
`CVehicle::ProcessSirenAndHorn`;
`audio/vehicleaudioentity.cpp` `UpdateSiren` /
`PlayVehicleHorn`):
- A RELEASE whose press began < 500 ms ago is a "switch
  press": siren ON → the sequential counter
  (`m_uNumSequentialSirenPresses`) goes to counter+1 (or
  1 if none pending) and a switch is ARMED
  (`m_bSirenSwitchPending`); siren OFF → the counter is
  zeroed and the switch is armed.
- Held ≥ 200 ms (`HistoryHeldDown(200)`):
  `PlayVehicleHorn` runs every frame — siren sounding →
  the audio entity's player-horn flag (the FAST state);
  siren off → the literal horn — AND the armed switch is
  CANCELLED. A hold is never a toggle.
- The armed switch fires once the button has been UP
  200 ms (`HistoryHeldUp(200)`) — instantly when engaging
  (the delay term is waived while off): tap from ON =
  off at release+200 ms; tap from OFF = on at release. A
  hold from OFF ≥ 500 ms is horn only, never a toggle; a
  200–500 ms press from OFF still counts as a switch
  press at release (horn blip + toggle).
- `UpdateSiren`: SLOW → FAST while the horn flag stands;
  OFF → FAST directly if the flag is up at engagement.
  The FAST loop, at creation, plays the **"FAST" (yelp)
  child iff the sequential counter == 1** at that
  moment, else the **"WARNING" (priority) child** — and
  the counter is CONSUMED (reset) by the creation. FAST
  exits the first frame the flag drops, back to SLOW.

**The mapping (vanilla event → our action):**

| Vanilla | Ours |
|---|---|
| press edge | nothing (bookkeeping) |
| held ≥ 200 ms, sounding | armed off CANCELLED; burst OVERRIDE engages: counter == 1 → the ladder's Yelp rung (the active table's first burst rung), else the Priority rung (the table's last); counter consumed at entry |
| release after the override | ladder returns to STEP 1 (his rule; the override never leaves the ladder mid-burst) |
| release < 200 ms, sounding | tap: the off is ARMED (counter: pending ? +1 : 1) and fires after 200 ms of continuous up |
| the armed off fires | snapshot {stage, tone}; stage OFF; engage flag off; `NotifyStage "DLS: Off"` |
| release < 500 ms, stage OFF | on tap, immediate at release: memory restore if the snapshot stands for this vehicle, else the fresh engagement (= the Left tap's path); counter zeroes |
| hold, stage OFF | nothing (the vanilla horn sound is not reproduced — no horn rung was ordered) |

**Memory.** The off snapshots {last stage, last tone,
vehicle}. The on restores the stage (the instance stage +
the engage write, patterns follow through the sync) and
the tone: the rung rides `restoreTone` in the tone
state and the session start consumes it — a restored
burst re-arms its timer FRESH (the timer never
snapshots). The snapshot applies only while the stage
is still OFF: `DlsL3Forget` runs at every other stage
action (Left tap fire, Left hold-off fire, duty-start
OFF edge, detach, attach, master-off edge) and kills
both the snapshot and any armed deferred off. An L3-off
whose stage is then changed by anything else is just an
off; the next L3-on takes the fresh path (stage 1 + tone
step 1). Yelp B is never an L3 rung (his rule).

**Named divergences from vanilla.** (1) A 200–500 ms
press FROM ON is a pure override here; vanilla also arms
its toggle on such a release (its switch-press test is
< 500 ms). His rule — release returns the ladder to step
1 — makes the press an override, not an off. (2) The
horn sound from OFF is not reproduced (no horn rung was
ordered; a ≥ 500 ms hold from OFF is simply nothing).
(3) The deferred off's 200 ms is measured on
GET_GAME_TIMER from the release sample (the classifier
clock); any re-press holds it and its release re-arms
with a fresh timestamp, so the up-time is continuous, as
the game's history window requires. (4) A press whose
context drops mid-press classifies at the drop by its
duration-so-far, the D-pad contract: engaged override →
hold release; ≥ 200 ms on an active stage → hold
release; < 200 ms → the tap fired at once (no deferral);
the welcome/placement classes clear silently, except an
engaged override is ended (it must not outlive its
release).

### Replaced rules — the enumeration
- **Manual-mute toggle → sound switch** (rule 4): the
  Down hold SETS off; the Down tap wakes at step 1. The
  toggle function is deleted; the latent, the step and
  the composition are unchanged.
- **Stage-interruption reset → position kept** (rule 3):
  the tick's interruption block (stop + drop to Wail +
  clear timer) is now the gap block (stop only).
  Amendment 1's "any interruption resets to Wail" is
  superseded for mute gaps; session-end resets stand.
- **Fail-dark hand-back → never un-mute** (rule 1): the
  `!voiceDead` term is out of `DlsToneTakeoverOwns`; the
  dead branch stops in place; the log line is renamed.
- **L3 new** (rule 5): no prior L3 behaviour existed —
  the button belonged to the game outright, which is
  also why the takeover builds suffered the game's own
  flag flips racing ours. It is plugin-owned in the
  driving gate now.

## The terminal fill (2026-11-09 — hardware verdict on `d1bfc9c8`)

### The diagnosis
His report (21:25): *"Only wail and priority works."*
The two sounding rungs are exactly the rows whose
tone-table entries carry cloned TERMINAL names (Wail =
the standard set's SLOW pair, Priority = its WARNING
pair); the three dead rungs — Wail B (`SIREN_2`), Yelp
(`SIREN_QUICK_03`), Yelp B (`SIREN_QUICK_04`) — had
empty terminal cells (`nullptr`) and fell back through
the per-row resolution to WAVE names, which do not
resolve as script sounds (the `c597a358` conviction).
Wrapper-form terminal addressing is therefore
hardware-proven by the `d1bfc9c8` boot itself.

### The extraction (from the built rel — never guessed)
All three waves already have cloned sound objects in
the production Sapphire sounds rel. The extraction ran
on `~/workspace/siren-audio/patchday6ng-bikefix/build/`
`dlcpatchday6ng_sounds.dat54.rel` (SHA-256
`ca0a47f56b5e…`) with the project's `rel_parse.py`:
field maps rebuilt from the rel's own hash/pack tables,
each set walked over its hash-field references to the
terminal SimpleSound whose pack field carries the wave.
Every walked chain is TWO objects (set child = wrapper
→ terminal = simple), and every terminal's pack field
reads ContainerName `f8b1696b` =
`joaat('dlc_patchday6ng/lspdnx_sapphire')` — the waves
play from our bank. The pairs (clone naming
`lspdnx_sapphire_x<stock hash>`):

- **Wail B — `SIREN_2`:** standard set item 4 (FAST),
  child clone `7a291fc3` (stock `5af9cdda`) → terminal
  clone `aa25ffce` (stock `c9d79e42`, FileName
  `fdcb1748` = `joaat(SIREN_2)`).
  **Simple `lspdnx_sapphire_xc9d79e42` / wrapper
  `lspdnx_sapphire_x5af9cdda`** — the standard set's FAST
  pair, the same clone objects the default table's Yelp
  row already carries (and whose SIREN_2 recording the
  game-driven FAST state plays).
- **Yelp — `SIREN_QUICK_03`:** the bike set's SLOW
  chain, root clone `020cb08a` (stock `40c3d354`) →
  terminal clone `79623562` (stock `5b09a220`, FileName
  `613f5fe7` = `joaat(SIREN_QUICK_03)`); the ONLY
  QUICK_03 terminal in the rel.
  **Simple `lspdnx_sapphire_x5b09a220` / wrapper
  `lspdnx_sapphire_x40c3d354`.** Note: the bikefix
  re-pointed the CLONED bike set's SLOW item to the
  standard set's SLOW child, so this chain is not
  reachable from the cloned bike set — both clone
  objects remain in the rel (that is how the walk found
  them), and the terminal keeps the Sapphire container.
- **Yelp B — `SIREN_QUICK_04`:** sheriff set item 4
  (FAST), child clone `e4787330` (stock `fb1fc835`) →
  terminal clone `e74c5f91` (stock `2dc3c795`, FileName
  `96e74b3e` = `joaat(SIREN_QUICK_04)`); the ONLY
  QUICK_04 terminal in the rel.
  **Simple `lspdnx_sapphire_x2dc3c795` / wrapper
  `lspdnx_sapphire_xfb1fc835`.**

Each chain HAS a distinct wrapper object, so both cells
are filled for all three rows — no row needed the
simple-only fallback.

### The change
Data only, one file (`src/dls_mem.cpp`): rows 2, 3, 4
of `kDlsToneTableExtended` AND `kDlsToneTableStock`
gain the pairs above (the extraction record also lands
in the tables' header comment, superseding the "no
cloned terminals" note). Nothing else changes: the
control model, the session addressing forms, the
fallback machinery and the default table are untouched,
and the wave names stay as the rows' form-0 fallback
column.

## What changed

### 1. The horn lever is gone
`DlsToneTick`'s `START_VEHICLE_HORN` drive, `DlsToneHornHeld`,
`DlsToneHornReady` and the tone section's horn bookkeeping are
deleted. The native no longer appears in the build except in a
comment recording why. (Hardware-disproved 2026-11-08: the
game's own input processing clears the flag the drive raised.)

### 2. Full takeover — LSPDNX owns the voice
While the takeover owns the engagement — playback stack
standing + DLS master on + a stage active + the siren engaged
on the bound vehicle (the order's self-gating terms) — the
vanilla siren voice is muted for the WHOLE engagement. The
mechanism is one conditional at the existing write site in
`DlsSirenTick`: the value written becomes
`plan.mutedValue || DlsToneTakeoverOwns(in, sirenOn)`. The plan
and the mute model (stored manual latent + per-stage `mute=`
tri-state, the 6821b2ed model) are **not** redesigned — the
decision instead gates OUR tone: effectively unmuted ⇒ the
current tone plays; effectively muted ⇒ the tone is stopped
(position kept — the rework's gap rule, rule 3 above).
The first frame ownership falls, the write is the decision
again — the flag is handed back by the same per-frame
machinery that always owned it, and siren OFF (hold Left)
stops the sound, releases the id, and restores exactly as
before. Outside ownership (DLS off, no stage, siren off,
scene-owned sync) behaviour is bit-for-bit today's.

### 3. Playback — verified natives, fail dark
`GET_SOUND_ID` `0xa9adcc8d104aa552`, `PLAY_SOUND_FROM_ENTITY`
`0x979fc7400a5d0cd2`, `STOP_SOUND` `0xf889bdfcc181ba9f`,
`RELEASE_SOUND_ID` `0xcdbcc1bc1184b002`, `HAS_SOUND_FINISHED`
`0x78d9add511fead8b` — each verified in all three sources
(dev_ng `commands_audio.sch`, SDK `natives.h`, host
native-index.json: all agree, all `registered: true`) and
probed once via `nativeIsAvailable` before first use.
**Fail-dark rule:** if any is missing there is NO takeover at
all — vanilla is never muted, the tap is inert, one log line
ever (`tone playback native unavailable — takeover dark`).
Never mute a voice we cannot replace. Playback follows
toneprobe v1's proven shape: fresh sound id,
`PLAY_SOUND_FROM_ENTITY(id, name, veh, nullptr, false, 0)`.

### 4. The ladder (the amendment + Amendment 2)
- **Wail is the resting tone.** A session (ownership edge, or
  a fresh vehicle binding) always starts at Wail — step 1 of
  the car's table.
- **The ladder is PER-CAR** (Amendments 2–4): the table is
  chosen by the bound vehicle's model, in three variants.
  The **extended ladder** (5 steps, Sapphire-primary) covers
  TEN models: the police family + FIB (Amendment 2) plus the
  sheriff family and pranger (Amendment 3) — police,
  police2, police3, police4, policeb, fbi, fbi2, sheriff,
  sheriff2, pranger. The **stock-primary ladder** (5 steps,
  Amendment 4) covers riot, policeold1, policeold2, policet:
  the same five steps, but step 1 is the car's own STOCK
  wail (extracted from the stock sounds data, §5) instead of
  the Sapphire WAIL_01. The **default ladder** (3 steps)
  remains in code as the fallback for any unlisted model —
  after Amendment 4 no fleet model sits on it. All three
  tables are printed in full in §5.
- **Tap D-pad Down climbs one rung;** a tap at the last rung
  (Priority) wraps back DOWN to step 1 (Wail) — de-escalation,
  never sideways. The classifier is untouched: a tap is a
  sub-600 ms press, a hold is the sound switch — one press
  still classifies exactly once, so tap and hold never both
  fire. (Rework: while the sound is OFF, the tap is the wake
  at step 1 instead of a climb — rule 4 above.)
- **Bursts auto-revert on table data — to STEP 1.** A burst
  rung (class data on the row) falls back to step 1 (Wail)
  after its `revertMs`: Yelp and Yelp B after 8,000 ms,
  Priority after 4,000 ms, in both tables. The target is
  step 1 even when the burst was climbed from the extended
  ladder's Wail B cruise — never back to Wail B. Rest rungs
  never revert: cruising on either wail is logical. The
  revert switches the playing sound and updates the helptext
  to the rung the ladder is actually on.
- **Interruptions: SUPERSEDED by the rework's gap rule**
  (rule 3 above). The original amendment text read: any
  interruption drops the ladder to Wail, timer cleared.
  What ships now: a mute gap (sound switch, a stage `mute=`
  pin, pullover quieting through this same effective-audio
  decision) silences playback and KEEPS the position; the
  burst timer runs through the gap on the game clock.
  Session ends (DLS disengage, siren off) still drop the
  ladder to Wail — that is the session boundary, not an
  interruption. A tap pressed while effectively muted is
  inert (it stores nothing), so no burst can be armed
  behind a gap.
- A tap during a burst escalates from the ladder's current
  position with a fresh burst timer (tap during Yelp →
  Priority with a fresh 4 s; tap during Priority → Wail at
  once). A table switch (a different car family) restarts
  the ladder at step 1 — rungs do not carry across tables.

### 5. The tone tables — data, per-car, with the extracted terminal names
The tables live in `src/dls_mem.cpp` and are selected by the
bound vehicle's model key — `VehicleModelKey` over
`kVehicleNames`, the identity the DLS side binds configs by.
Each row carries: label (what the tone text names) + log name +
wave name (addressing form 0) + the cloned set-terminal
names (form 1 = SimpleSound, form 2 = wrapper) + class
(REST / BURST, a data field on the row) + `revertMs`.
Extending a car's list, or giving a car its own list, is a
data edit — the engine and the input code never change.

**Extended ladder** (`kDlsToneTableExtended`) —
Sapphire-primary, TEN models: police, police2, police3,
police4, policeb, fbi, fbi2, sheriff, sheriff2, pranger:

| Step | Label | Wave name (form 0) | SimpleSound (form 1) | Wrapper (form 2) | Class | revertMs |
|---|---|---|---|---|---|---|
| 1 | Wail | `SIREN_WAIL_01` | `lspdnx_sapphire_xf351f136` | `lspdnx_sapphire_x6edbcde8` | REST | 0 (never) |
| 2 | Wail B | `SIREN_2` | `lspdnx_sapphire_xc9d79e42` | `lspdnx_sapphire_x5af9cdda` | REST | 0 (never) |
| 3 | Yelp | `SIREN_QUICK_03` | `lspdnx_sapphire_x5b09a220` | `lspdnx_sapphire_x40c3d354` | BURST | 8000 |
| 4 | Yelp B | `SIREN_QUICK_04` | `lspdnx_sapphire_x2dc3c795` | `lspdnx_sapphire_xfb1fc835` | BURST | 8000 |
| 5 | Priority | `POLICE_WARNING` | `lspdnx_sapphire_xd5329820` | `lspdnx_sapphire_xe6ea1f70` | BURST | 4000 |

**Stock-primary ladder** (`kDlsToneTableStock`) —
Amendment 4: riot, policeold1, policeold2, policet. Steps
2–5 are the extended ladder's; step 1 is the car's own
stock wail:

| Step | Label | Wave name (form 0) | SimpleSound (form 1) | Wrapper (form 2) | Class | revertMs |
|---|---|---|---|---|---|---|
| 1 | Wail | `SIREN_PA20A_WAIL` (stock, RESIDENT) | `VEHICLES_HORNS_SIREN_1` (stock) | — (none recovered) | REST | 0 (never) |
| 2 | Wail B | `SIREN_2` | `lspdnx_sapphire_xc9d79e42` | `lspdnx_sapphire_x5af9cdda` | REST | 0 (never) |
| 3 | Yelp | `SIREN_QUICK_03` | `lspdnx_sapphire_x5b09a220` | `lspdnx_sapphire_x40c3d354` | BURST | 8000 |
| 4 | Yelp B | `SIREN_QUICK_04` | `lspdnx_sapphire_x2dc3c795` | `lspdnx_sapphire_xfb1fc835` | BURST | 8000 |
| 5 | Priority | `POLICE_WARNING` | `lspdnx_sapphire_xd5329820` | `lspdnx_sapphire_xe6ea1f70` | BURST | 4000 |

**Extraction evidence for the stock primary** (desk step,
from the stock data on disk — `~/workspace/siren-audio/work/`
`game.dat151.rel` + `sounds.dat54.rel` — never guessed):

- All four models' `CarAudioSettings` (game rel field
  @168 = `SirenSounds`) point at the **standard siren set
  `49df3cf8`**: riot obj `b822a1aa`, policeold1 `a46462f7`,
  policeold2 `95f4c618`, policet `1b38e955`. One set → one
  extraction covers all four models.
- The set's SLOW chain in the stock sounds rel walks:
  set child `6edbcde8` → `6c2dbe62` → `fa48faeb` →
  `3a96b19b` → `fdb1e7a1` → `0758b3e0` → `30320e52` →
  **terminal SimpleSound `f351f136`**, whose pack field
  reads ContainerName `f205b596` (= `RESIDENT/VEHICLES` —
  the stock RESIDENT bank) and FileName `6d329446`.
- The name strings resolve **exactly** under the engine's
  own joaat fold: `joaat("VEHICLES_HORNS_SIREN_1") =
  f351f136` — the terminal's own name (and the same name
  toneprobe v1 script-played on hardware in 2026-11-08 and
  heard the stock wail through) — and
  `joaat("SIREN_PA20A_WAIL") = 6d329446` — the wave's name.
  Its AWC object is hash29 `0d329446`, the very object the
  mirror test swapped as the stock SLOW wave.
- **The shipped step-1 play is the SIMPLE name.** Under
  the shipped initial form (wrapper, `kDlsToneAddressing`
  = 2) this row's wrapper cell is empty — the set-child
  wrapper's name string (`6edbcde8`) is not recovered
  anywhere in the stock data — so the per-row resolution
  (wrapper → simple → wave) lands on the terminal's own
  sound name, **`VEHICLES_HORNS_SIREN_1`**: the
  toneprobe-proven name, by design. Its wave name
  (`SIREN_PA20A_WAIL`) remains the row's form-0 cell.

**Default ladder** (`kDlsToneTableDefault`) — kept in code
as the fallback for any UNLISTED model; after Amendment 4
no fleet model sits on it:

| Step | Label | Wave name (form 0) | SimpleSound (form 1) | Wrapper (form 2) | Class | revertMs |
|---|---|---|---|---|---|---|
| 1 | Wail | `SIREN_WAIL_01` | `lspdnx_sapphire_xf351f136` | `lspdnx_sapphire_x6edbcde8` | REST | 0 (never) |
| 2 | Yelp | `SIREN_QUICK_01` | `lspdnx_sapphire_xc9d79e42` | `lspdnx_sapphire_x5af9cdda` | BURST | 8000 |
| 3 | Priority | `POLICE_WARNING` | `lspdnx_sapphire_xd5329820` | `lspdnx_sapphire_xe6ea1f70` | BURST | 4000 |

The three Sapphire-only rows of the 5-step ladders (Wail B,
Yelp, Yelp B) **now carry cloned terminals too** — the
2026-11-09 fill (see "The terminal fill" above): Wail B
takes the standard set's FAST pair (`xc9d79e42` /
`x5af9cdda`), Yelp takes the bike set's SLOW-chain pair
(`x5b09a220` / `x40c3d354`), Yelp B takes the sheriff set's
FAST-chain pair (`x2dc3c795` / `xfb1fc835`), all extracted
from the bikefix build of the production sounds rel
(SHA-256 `ca0a47f5…`) by walking each chain to its
terminal. Every rung of both 5-step ladders is therefore
terminal-addressed; the only remaining empty cell in the
fleet tables is the stock-primary step 1's wrapper (not
recovered in the stock data), and the per-row resolution
(`DlsToneRowName`) still falls back through wrapper →
simple → wave for a row whose session-form cell is empty,
so that row plays its toneprobe-proven simple name and
every form stays safe.

The wave picks are his, from the Sapphire census: `WAIL_02`
and `WAIL_04` are the SAME recording (never both in one
ladder), and `QUICK_01` / `QUICK_02` are byte-identical to
stock — `QUICK_03` / `QUICK_04` are the distinct Sapphire
yelps the extended ladder climbs. (The default ladder keeps
the original order's `QUICK_01` yelp.) One observation, on
record, not a blocker: the production rel's standard-set
FAST clone also points at wave `SIREN_2`, so the game-driven
FAST state and extended ladder step 2 (Wail B) are the same
recording — his deliberate pick per the census.

The terminal names were **extracted from the production
sounds rel** (`patchday6ng-prod/build/dlcpatchday6ng_sounds.dat54.rel`
+ `build_rels_prod.py`'s rename map; clone scheme
`lspdnx_sapphire_x<stock hash>`), never guessed, and verified
against the built rel itself: the standard set
`lspdnx_sapphire_sirens` (new hash `41308893`) was walked
child-by-child to its terminal SimpleSounds — SLOW anchor
stock `f351f136` → clone `f5753bb1` (its wave in the clone is
`SIREN_PA20A_WAIL`), FAST anchor stock `c9d79e42` → clone
`aa25ffce` (wave `SIREN_2`), WARNING anchor stock `d5329820`
→ clone `31fc32d7` (wave `POLICE_WARNING`); the wrappers are
the set's direct children for SLOW / FAST / WARNING (stock
`6edbcde8` / `5af9cdda` / `e6ea1f70`). The engine plays
through the session form seeded by the one data value
`kDlsToneAddressing` — now the INITIAL form, shipped **2
(wrapper)** since the `c597a358` boot condemned the wave
form (see "The fix"): the runtime fallback walks wrapper
→ simple on instant finishes and, if both die, the voice
is dead and the car is SILENT for the engagement (the
rework removed the vanilla restore — rule 1 above), and
every play/stop log line names the literal name
actually issued. The bank
carries more tones than any ladder climbs (4 wails, 4
quicks, `SIREN_2`, `AMBULANCE_WARNING`, `AIRHORN_EQD`) — new
rungs are new rows.

### 6. One tone line at a time — the feed family
*(Supersedes the first build's design: it posted to the
game's STANDARD help slot — single-instance, but the
top-left surface. StarkillerVv's correction, 2026-11-09:
the tone text belongs "over the minimap like the dls
stage".)* Tone feedback now posts through the tree's
single-instance TheFeed family as **`NotifyTone`**
(`src/core.cpp`, declared in `src/core.h`) — a sibling of
`NotifyStage` / `NotifyDoor` / `NotifyMute` with the tone
feed's OWN handle: each post retires the previous tone
line (`THEFEED_REMOVE_ITEM` on the kept handle) before
posting, so exactly one tone line is ever up and it sits
**bottom-left over the minimap**, in the same band as the
stage lines. The post happens on a tap and on an
auto-revert, always naming the ladder's actual rung
(`Tone: Wail`, `Tone: Wail B`, `Tone: Yelp B` etc.). The
help-slot natives and the tone engine's help-probe state
are gone entirely. Feedback-only fail-dark: if the
removal native is unregistered the family degrades to a
plain stacking post, so a feed failure costs the text,
never the tone.

### 7. Watchdog + logging
The watchdog reads `HAS_SOUND_FINISHED` on the live id
(finish processing throttled to one a second). A finish
at/after the 1500 ms window is a real play: the sound is
replayed on a fresh id — the first three replays logged,
the session total on the `takeover off` line; a looping
sound never reports finished and never sees this path. A
finish INSIDE the window is the addressing evidence the
fix runs on (instant-finish strikes → fallback → voice
dead, §"The fix"). stations.txt (rt log) lines, house
style: `tone playback natives ok (takeover live)`,
`takeover on veh=N tone=wail steps=N` (the step count
names the bound car's ladder — 5 on the extended and
stock-primary sets, 3 only for an unlisted model),
`takeover off replays=N`, `tone play <name> id=N veh=N`,
`tone stop <name> id=N`, `tone cycle -> <rung>`, `tone
gap (muted) — position kept` (the rework's replacement
for the old `tone interrupted (muted) -> wail`), `tone
burst expired -> wail`, `tone replay (finished) <name>`,
the fix's three — `tone addressing settled: <form>`,
`tone addressing fallback -> simple`, `tone voice dead —
silence (no vanilla hand-back)` (renamed by the rework)
— and the rework's own: `sound off (down hold)`, `sound
on (down tap) -> wail`, `tone restore -> <rung> (l3
memory)`, `l3 tap — off armed seq=N`, `l3 off — snapshot
stage=N tone=<rung>`, `siren disengage (l3 off)`, `l3 on
— restore stage=N tone=<rung>`, `siren engage (l3 on)`,
`l3 hold -> <rung> (seq=N)`, `l3 hold release -> wail`,
`l3 hold cancelled (context)`, `l3 tap — re-engage (flag
was off)`.

### Evidence-reading note
Under takeover, the periodic `siren state:` line reads
`sirenOn=1 audioOn=0` for the whole engagement — the vanilla
voice is muted by design. Its `muted=` field still prints the
effective decision (pin value or manual latent), which is now
the value gating OUR tone.

### Not in this build
Dispatch audio; megaphone changes (560c1005's subsystem
stands); any mute-MODEL change (the rework remapped the
latent's driver only — the step, plan and composition are
the shipped model); a DLS-Off-mode takeover; an L3 horn
sound (rule 5's named divergence);
**ambulance + firetruk: NO ladder, no takeover changes,
stock behaviour** (Amendment 4, explicit — they have no DLS
configs, and the Sapphire pack re-voicing their vanilla
sets is a pack-side fact, not this build); a `REQUEST_SCRIPT_AUDIO_BANK`
leg (the subsdk6 module loads the bank; the gate-zero
fallback route is a later probe if the boot verdict demands
it).

## Hardware sheet

**Preconditions.**
1. Sapphire pack v1 installed: subsdk6 module v7
   (`3d4f28a1…`) + patchday6ng `dlc.rpf` (`e13f8927…`).
2. Remove `toneprobe` / `toneprobe2` NROs from plugins if
   present — they arm on the siren and fight over the mute.
3. Boot and read `siren.log`: the bank must show **LOADED**.
   If it shows FAILED, that is the pack's named ~3 MB
   split-bank risk — not this build's fault — and the tone
   verdicts below cannot be read until the bank is in.

**Test (Stanier — a police-family car, extended ladder; on
duty).**
1. Engage the siren (tap D-pad Left through the stages). On a
   stage whose `mute=` forces mute, expect silence with the
   lights burning — that is the gate working (vanilla muted,
   our tone held). On a sounding stage, expect the **Sapphire
   Wail** from the car — the vanilla voice replaced, this
   time addressed by its cloned wrapper name. Bring back
   stations.txt: expect `tone playback natives ok (takeover
   live)`, `takeover on veh=… tone=wail steps=5`, `tone play
   lspdnx_sapphire_x6edbcde8 id=…` (the Wail wrapper), then
   `tone addressing settled: wrapper` within ~2 s — that
   line + the Sapphire wail in your ear is the form's PASS.
2. Tap D-pad Down and walk the whole ladder — ONE tone line
   per tap, **bottom-left over the minimap like the stage
   lines**, each replacing the last: `Tone: Wail B` → `Tone:
   Yelp` → `Tone: Yelp B` → `Tone: Priority` → tap once more
   wraps back DOWN to `Tone: Wail`. **The voice now follows
   EVERY step** — the terminal fill gave the three dead
   rungs their cloned names, so stations.txt should show
   `tone play lspdnx_sapphire_x5af9cdda` (Wail B, the
   `SIREN_2` wrapper), `tone play
   lspdnx_sapphire_x40c3d354` (Yelp, the `SIREN_QUICK_03`
   wrapper), `tone play lspdnx_sapphire_xfb1fc835` (Yelp B,
   the `SIREN_QUICK_04` wrapper) and all five rungs should
   SOUND. (On `d1bfc9c8` exactly Wail B / Yelp / Yelp B were
   silent — if any rung is still silent now, the log's play
   line names the exact name issued; send the log.)
3. Bursts fall back to STEP 1 by themselves: tap up to
   Priority and wait ~4 s → back to Wail, helptext updates to
   `Tone: Wail`. Tap to Yelp, wait ~8 s → Wail. Tap to Yelp B,
   wait ~8 s → Wail. And the step-1 rule: cruise on **Wail
   B**, tap once to Yelp, wait ~8 s → it falls back to
   **Wail (step 1), NOT back to Wail B**.
4. **Sound switch (rework).** Sounding on any rung: HOLD
   D-pad Down → the sound switches OFF (`Siren sound off`
   feed line; log `sound off (down hold)`), lights and
   stage untouched. HOLD Down again → nothing new (no
   toggle back on). TAP Down → the sound wakes at **step
   1** (`Tone: Wail`; log `sound on (down tap) -> wail`) —
   even if you switched off mid-Yelp, the wake is Wail,
   not the rung you left. Then taps cycle normally again.
5. **Gap rule (rework).** Cruise on **Wail B**, then cycle
   the STAGE (tap Left) onto the config-muted Stage 1 →
   silence while on it (log `tone gap (muted) — position
   kept`). Cycle back to a sounding stage → **Wail B
   resumes** — the position survived the muted stage.
   (Old behaviour was a reset to Wail; that is the change
   being tested.) Burst variant: tap to Yelp, cycle onto
   the muted stage, wait past ~8 s behind it, cycle back
   → **Wail**, not Yelp: the burst's time ran out behind
   the gap. Cycle back BEFORE ~8 s → Yelp resumes with
   its remaining time.
6. Hold D-pad Left (siren off) → the tone stops. Re-engage →
   the session starts at Wail again.
7. **Sheriff-family car (Amendment 3 — sheriff now climbs
   the 5-step Sapphire-primary ladder):** engage and check
   stations.txt for `takeover on veh=… steps=5`; tap Down
   walks the same five steps as the Stanier (Wail → Wail B →
   Yelp → Yelp B → Priority → wrap to Wail), bursts falling
   back to step 1 on the same ~8 s / ~4 s timers. (A pranger
   behaves identically.)
8. **Stock-primary car (Amendment 4 — policet or
   policeold1):** engage and check stations.txt for
   `steps=5`. **Step 1 must sound STOCK** — and it is now
   addressed by its simple cell: expect `tone play
   VEHICLES_HORNS_SIREN_1 id=…` in the log (the
   toneprobe-proven terminal name), playing the vanilla
   wail from the RESIDENT bank, NOT the Sapphire WAIL_01:
   that stock sound at step 1 is the proof the extracted
   primary is right. Steps 2–5 are the Sapphire tones
   (Wail B → Yelp → Yelp B → Priority) — **and since the
   terminal fill they are terminal-addressed like the
   extended ladder's**: walk rows 2–4 and expect all three
   to SOUND over the stock step 1, with `tone play
   lspdnx_sapphire_x5af9cdda` / `…x40c3d354` /
   `…xfb1fc835` in the log. A burst falls
   back to step 1 = the STOCK wail. (riot and policeold2
   share the same set and table.)
   No hardware row remains for the default 3-step ladder:
   after Amendment 4 every fleet model is on a 5-step
   ladder, and the default table stands in code as the
   unlisted-model fallback only.
9. **The fallback is automatic — you do not have to do
   anything.** If the wrapper form were dead, the same
   engagement would convict it in ~3 s (three instant
   finishes), log `tone addressing fallback -> simple`,
   and continue on the simple names — just report what
   you heard and send stations.txt; the log names which
   form settled.
10. **L3 memory (rework).** Sounding on Stage 2 or 3,
    climbed to Yelp: TAP L3 (a short click of the left
    stick) → about 200 ms after you let go, the siren
    disengages — lights off, sound off (`DLS: Off`; log
    `l3 tap — off armed seq=1` then `l3 off — snapshot
    stage=N tone=yelp`). TAP L3 again → the SAME stage
    returns AND the tone comes back at **Yelp** (log
    `l3 on — restore stage=N tone=yelp`, `tone restore ->
    yelp (l3 memory)`). Intervening-action check: L3 off,
    then tap D-pad Left (fresh engagement at Stage 1),
    hold Left off, then tap L3 → Stage 1 + Wail (the
    memory was killed by the Left actions — the normal
    path, not the snapshot).
11. **L3 hold (rework).** Sounding at Wail: HOLD L3 → the
    **Yelp** burst sounds while held (log `l3 hold ->
    yelp (seq=0)`) — since the terminal fill this is rung
    3's `SIREN_QUICK_03` wrapper and should be AUDIBLE
    (on `d1bfc9c8` this hold was silent: same dead rung
    as the Down-cycle's Yelp); release → back to **Wail** (step 1).
    Then TAP L3 (off armed), and DURING the ~200 ms
    window press L3 again and HOLD → the off is CANCELLED
    and the **Priority** burst sounds (the sequential
    counter at work: `l3 hold -> priority (seq=1)`);
    release → Wail, siren still engaged. A plain second
    hold with no tap between → Yelp again.
12. **Explode the car (rework).** With the siren sounding,
    blow the car up → the tone stops and **nothing wails
    from the wreck** — no stock siren, ever (the
    `a27d32c2` defect). Silence from a dead car is the
    PASS.
13. **Fail-dark row (reworked — silence by design).** If
    BOTH forms were dead, the log shows `tone voice dead
    — silence (no vanilla hand-back)` and the car stays
    SILENT for the rest of the engagement, lights burning
    — no game siren takes over, by his order. **The open
    risk, named honestly:** if the terminal names also
    fail to resolve, the car is silent by design now —
    there is no fallback voice — and the next step is the
    gate-zero bank-request probe (a
    `REQUEST_SCRIPT_AUDIO_BANK` leg for the Sapphire
    bank). The `tone addressing settled: <form>` /
    `tone addressing fallback -> simple` / dead lines in
    stations.txt say exactly which forms were tried — send
    the log either way.

**Reading the verdict.** The addressing answer now reads
itself (gate-zero protocol): the **`tone addressing
settled: <form>`** line in stations.txt names the form
that speaks — wrapper expected — and your ear confirms
Sapphire recordings on the rungs. If a form falls back,
the fallback line names it; if both die, the dead line
names it — and the car is silent (row 13), never
vanilla-voiced. If a tone plays wrong
or suspiciously short (rather than not at all), the named
diagnostic remains the gate-zero spec's
**AMBULANCE_WARNING discriminator** — Sapphire's is a real
5.57 s warning tone where stock holds a 52 ms stub, so one
play of that name separates "resolved to our bank" from
"resolved to stock" from "resolved to nothing". That name
is not on the ladder; if the ladder verdict needs it, it
rides the follow-up probe/variant.
