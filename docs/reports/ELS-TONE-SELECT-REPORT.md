# ELS-WAY TONE SELECTION — tones through the game's own siren machine

**Order:** StarkillerVv — the 2026-11-09 22:23 GO (the ELS way,
probe first), after the siren-surface probe returned
**HOLD-OK** (sirenprobe `d1840591`) and his ear confirmation
the same evening: **"It worked!"** (P1 sounded priority, P2
sounded yelp — the counter leg is ear-proven, not just
state-proven).

**Candidate:** SHA-256
`f0a6c370fd374f01d5f3623cfb3a86ab5b99f6ae5ee4bdc44befc82aff84bba8`
· 1,085,440 B · ModuleId `97fff3179fef170a95582b5955b30f0b4ee57465`
⚠ **Size collision:** 1,085,440 B is exactly the size of
`3ae19147` (the closed takeover tone-cycle build) — the
SHA-256 is the only identity. Verify before copying to SD.
**Supersedes:** `912947d3` (the tone-layer strip). The strip
stays the fallback: this build is the strip plus this one
feature, nothing else.
**Base fidelity:** the untouched tree was clean-built first
and reproduced `912947d3…` byte-for-byte; then the feature
was applied (src manifest: exactly `src/dls_mem.cpp`,
`src/dls.h`, `src/core.cpp`, `src/core.h` changed, plus the
host suite's `extract.py` / `batteries.cpp.inc`).

## The model as built

LSPDNX plays **no sound** and **never mutes the game's
voice**. The Sapphire pack keeps feeding each car's own
siren set (hardware-proven), and the plugin selects the tone
by working the game's own siren state machine through its
real inputs — the audio entity's player-horn bit and the
vehicle's sequential-press counter:

- **Wail** (rest) — surface released; the machine sits at
  SLOW and the game plays the car's own wail.
- **Yelp** — press counter written **1** once, horn bit held:
  the FAST loop is created on the FAST (yelp) child.
- **Priority** — press counter written **0** once, horn bit
  held: the FAST loop is created on the WARNING (priority)
  child.

**Controls.** D-pad Down **tap** cycles Wail → Yelp →
Priority → Wail (the tap fires in the strip's restored
6821b2ed classifier — both the release-classified tap and
the drop-classified tap, mirroring D-pad Left's
one-action-per-press contract). D-pad Down **hold** is still
the mute toggle, byte-for-byte the 6821b2ed behaviour
(`DlsDleftFireHold` verified byte-identical to the strip
source, as are `DlsSirenStep`, `DlsSirenTick`,
`DlsDleftCycleTap` and `DlsDleftHoldOff`).

**Bursts.** Yelp reverts to Wail after **8000 ms**, Priority
after **4000 ms** (named data constants `kDlsToneYelpMs` /
`kDlsTonePriorityMs` in dls.h). Revert = release: the horn
bit is cleared once and the counter is written back to 0, so
vanilla L3 behaviour stays stock. Deadlines run on the game
clock — through mute gaps included: while a mute gap lasts
nothing is asserted, and a burst whose deadline passes
during the gap is already Wail when the sound returns.

**The re-entry sequence (shell mechanics).** The tone child
is picked at FAST loop *creation* only. Stepping Yelp →
Priority over a playing FAST loop therefore releases first,
waits for the state to fall out of FAST, then writes the new
counter and re-asserts — the entry is sequenced by
`DlsToneTick`, the decision is `DlsToneStep`'s. Entry from
SLOW writes the counter once, *before* the first assert, so
the loop the assert creates is born on the right child. If
he physically holds L3 during a re-entry, his own press
holds FAST up and the entry simply waits for his release —
the game and the burst assert the same bit, which is
harmless by design.

**Persist / reset rules.**

- Selection **persists across DLS stage changes** (the pure
  step has no stage input — nothing about a stage change can
  move it) and across **mute gaps** (above).
- Selection **returns to Wail**, with a release if a burst
  was live, on: siren disengaged (stage OFF or the native
  siren off), vehicle change, leaving the driver's seat, the
  DLS runtimes standing down (master setting Off / scene
  owns the sync), validation loss, or a rejected surface
  write. The vehicle-gone detach forgets the state with no
  writes (there is nothing to release to).
- A tap in a context where the feature cannot act (no
  validated binding yet, stage OFF, siren not engaged) is
  inert — no step, no feed line, no error.

**L3 is not touched.** No control-86 read, disable or sample
exists in this feature (grep-verified: the only "86" strings
in the tone section are its own comments). Physical L3 keeps
its full vanilla behaviour, including the horn with the
siren off.

## Surface, offsets, validation

All offsets are the probe's, binary-evidenced in
`SIREN-SURFACE-PROBE-2026-11-09.md` and hardware-proven by
its two 5-second holds (FAST entered in 2 ticks, 37/38
samples FAST, zero dropouts, clean release to SLOW, both
phases):

| Surface | Offset | Note |
|---|---|---|
| audio entity ptr | veh + 0x860 | reuses production's `kDlsPinVehAudioPtrOff` |
| `m_SirenState` (u32) | ent + 0xd70 | 0 OFF / 1 SLOW / 2 FAST / 3 WARNING |
| player-horn bit | bit 1 of u16 at ent + 0x838 | re-asserted every tick against StopHorn's per-frame clear |
| `m_HornSound` | ent + 0x648 | validation leg only |
| `m_Vehicle` back-pointer | ent + 0x6c8 | validation leg |
| press counter (u8) | veh + 0xb26 | written once at burst entry; restored to 0 at release |

Memory access reuses this tree's existing stack — the
guid-pool resolver (`DlsPinResolveVeh`) and the svc query
discipline (`DmReadable` / `DmQueryRange`); no second memory
stack was added. Every write sits behind its own writability
query and reports rejection.

**Validation** (the probe's chain, before the first write
for a vehicle): entity resolves through the pool, the
entity span (ent..ent+0xD80) is readable, the back-pointer
equals the vehicle, `m_SirenState` ≤ 3 (range only — a fresh
or muted siren legitimately reads 0; the probe v1/v2 lesson
is recorded in the code), and the horn-sound pointer is null
or plausible. It re-checks cheaply every tick while bound
(span + back-pointer + range). Failure at any point: the
feature is **inert for that vehicle** — the car keeps the
game's own wail, no writes, exactly one stations-log line
per vehicle, no error spam.

**Sounding gate.** Nothing is asserted while the siren is
off, muted or not sounding: the per-tick gate is the native
siren on, plus (audio native on OR state ∈ {SLOW, FAST}).

## Feedback and logging

- Exactly **one feed line per tone change** — tap steps and
  auto-reverts only — worded `Tone: Wail` / `Tone: Yelp` /
  `Tone: Priority`, posted through the new `NotifyTone` in
  core's feed family: bottom-left over the minimap, its own
  handle, each new line retiring the previous one (his
  single-helptext rule). Resets do not post (a disengage
  already posts its own "DLS: Off").
- **Stations log** at the DLS log's existing verbosity:
  `tone surface validated veh=… audio=…`, `tone select
  tone=Yelp counter=1 burst=8000`, `tone burst enter tone=…
  counter=…`, `tone revert (burst expired)`, `tone reset
  (<reason>)` with reasons `vehicle change` / `not driving`
  / `siren off` / `runtime off` / `validation lost` /
  `write rejected`, and the one-line `tone surface
  unvalidated: <reason>` when a vehicle fails the chain.

## Pure step + host coverage

`DlsToneStep(tone, event)` (dls.h / dls_mem.cpp) is pure in
the `DlsSirenStep` mould: tap / burst-expired / reset events
in, the new tone + the surface action (enter-burst with its
counter and duration, release) out. The host suite gained a
**"tone step (ELS-way selection)"** battery — cycle order
with counters and durations, burst-to-burst release +
re-entry, expiry from both tones and at rest, resets from
both tones and at rest, and persist-across-stage-change in
its pure form (an unlisted event never moves the selection,
from any tone). **Host suite: 141 passed / 0 failed** (the
standing 128 + 13 new). The live classifier / surface paths
are not host-covered, same honesty as before — their proof
is the hardware sheet below.

## Hard keeps, verified

- `DlsSirenStep`, `DlsSirenTick`, `DlsDleftFireHold`,
  `DlsDleftCycleTap`, `DlsDleftHoldOff` byte-identical to
  the strip source (mechanical comparison against the
  delivered `lspdnx-src-912947d3.zip`).
- Zero script-sound natives anywhere in `dls_mem.cpp` (grep:
  no `PLAY_SOUND_*` / `GET_SOUND_ID` / `STOP_SOUND` /
  `RELEASE_SOUND_ID` / `HAS_SOUND_FINISHED`); the feature
  writes no mute native and there is no hand-back concept —
  on any failure the car simply keeps the game's own wail,
  which was never taken away.
- Phase 4 stages, megaphone, icons, breathe forcer: untouched
  (the src manifest above is the whole change).
- Self-test census **112 — unchanged** (the feature adds no
  Check call sites; its coverage lives in the host suite).

## Gates

- Fingerprint audit **5/5** · signature audit **PASS** ·
  post-checks **PASS** (both builds)
- Clean build == incremental build **byte-identical**
  (`f0a6c370…`)
- Host suite **141 passed / 0 failed**
- Deliverables verified on disk; the source ZIP's 74 files
  are byte-identical to the built tree.

## Divergences from the brief, stated plainly

1. **The drop-classified Down tap also steps the tone.**
   The brief named the tap in the classifier generally; the
   strip's classifier classifies a press whose context drops
   mid-press (menu opens, etc.) at the drop, and D-pad Left's
   tap fires there. The Down tap now fires there too — same
   one-action-per-press contract, instead of the drop
   silently eating tone taps while stage taps survive.
2. **Leaving the driver's seat resets to Wail** (release +
   reset, logged `not driving`). The brief listed disengage /
   vehicle change / validation loss; the probe's context rule
   (writes only while he drives) makes an on-foot hold
   impossible anyway, so the burst ends cleanly instead of
   lingering asserted on a driverless car.
3. **The tone feature lives inside the DLS engagement**: the
   tap and the tick gate on the stage not being the OFF
   state, so a purely vanilla L3 engagement with the DLS
   stage off carries no tone selection (its resets keep the
   selection at Wail there). This matches the reset rule —
   stage OFF *is* the disengaged state in this scheme.

## Hardware sheet

Sapphire pack installed (subsdk6 module + patchday6ng),
siren.log LOADED as usual. Ear checks belong on a
**sounding stage** — the Stanier's Stage 1 is authored
muted, so use Stage 2 (or any unmuted stage) for the tone
rows:

1. Tap D-pad Left to engage → the Sapphire wail, game-played.
2. **Tap D-pad Down once** → feed "Tone: Yelp"; the yelp
   burst runs ~8 s, then the wail returns by itself and the
   feed shows "Tone: Wail".
3. **Tap Down twice** (from Wail) → "Tone: Priority"; the
   priority burst runs ~4 s, then back to wail by itself.
4. **Tap Down three times** → straight back to "Tone: Wail"
   at the third tap, no burst.
5. Mid-burst, **cycle stages with D-pad Left taps** → the
   tone keeps running (stage changes don't reset it); a
   stage change into a muted stage silences the burst while
   it lasts, and if its time runs out in the gap the car
   comes back on wail.
6. Mid-burst, **hold D-pad Down** → the mute toggle fires as
   always (it is a hold, not a tap — no tone step).
7. **Hold D-pad Left** (siren off) → next engagement starts
   on wail; the selection was reset.
8. **Physical L3 stays vanilla**: hold from the wail gives
   the game's fast behaviour, tap toggles, horn sounds with
   the siren off.
9. Bring `selftest.txt` (passed=8 expected) + `stations.txt`
   — the tone story should read in the log: validated →
   select → burst enter → revert/reset lines.

---

## Amendment (2026-11-09): state-observed re-entry — the yelp/priority-same-sound fix

**Candidate:** SHA-256
`2d7f62fa6ea173c572ae13d585c5e0e2ecfe3f6ab1e7cac78af65863ddd7d174`
· 1,085,440 B · ModuleId `3f74cb6bdd7e527706f8bc809765321ffbc8d039`
⚠ **Size collision — now FOUR builds share 1,085,440 B**
(`3ae19147`, `f0a6c370`, `bdd42cc7` and this one): the
SHA-256 is the only identity. Verify before copying to SD.
**Stack:** the strip → tone select (`f0a6c370`) → D-pad
Down block (`bdd42cc7`) → this fix. This build changes the
tone burst machinery only; the Down block is byte-identical
(mechanically compared against the `bdd42cc7` source ZIP:
`DlsDownBlockInput` and its call site unchanged).
**Base fidelity:** the untouched tree was clean-built first
and reproduced `bdd42cc7…` byte-for-byte; then the fix was
applied (src manifest: exactly `src/dls_mem.cpp` +
`src/dls.h`, plus the host suite's `extract.py` /
`batteries.cpp.inc`).

### The conviction

His `f0a6c370` boot report: **"yelp / priority sound the
same most of the time"** and **"Sometime it works.."** His
`stations_4_nkyg.txt` from that session is the conviction:
the ring is *perfect* — `tone select` / `tone burst enter`
alternate Yelp counter=1, Priority counter=0, on stage 2,
sounding, unmuted. The plugin asked for the right child
every time; the game's FAST loop was simply not being
recreated on the new counter. The shipped entry waited on
any non-FAST state read and wrote the counter **once**: a
state read of "not FAST" does not prove the audio update
tore the old loop down (its `StopAndForget` is
asynchronous), and a single counter write could be
disturbed before the creation pass read it. When the
timing happened to line up, it worked — his "sometimes".

### What changed (tone burst machinery only)

1. **State-observed re-entry.** A burst-to-burst step now
   performs a *step-release* — the horn bit is cleared
   once, the counter is deliberately **not** restored (the
   entry writes it next; the ordering stays provably
   entry-last) — and the entry waits until `m_SirenState`
   is **observed == SLOW (1)**: the machine itself
   confirming the FAST loop is gone. If SLOW is not
   observed within **1000 ms** (game clock), the entry
   proceeds anyway and logs `tone reentry timeout` — the
   pre-fix behaviour as a degrade, never a hang.
2. **Counter held through creation.** The entry writes
   the counter (probe order: counter first, then the
   horn-bit assert) and then **holds it written** —
   re-written every tick — until the state is observed
   == FAST (2), logging `tone burst active tone=…` at
   that moment. The creation pass reads the held pick
   whenever it runs; nothing in the window can disturb it.
3. **First entry from SLOW** takes the same entry path
   (counter write + hold) with no wait.
4. **The burst deadline starts at entry**, not at the
   step — a re-entry wait never eats the burst. A step
   taken mid-wait **retargets**: the wait continues, the
   newest tone wins at entry. A step to Wail mid-wait
   cancels the wait entirely (final release, stay
   released).
5. **Final-release semantics are unchanged** everywhere
   else: burst expiry / Wail step / disengage / vehicle
   change / validation loss still clear the bit once and
   restore the counter to 0. The step-release is the only
   non-restoring release, and it exists only between a
   step and its re-entry.

Logging additions (the existing `tone select` / `tone
burst enter` / `tone revert` / `tone reset` lines are
byte-identical): `tone reentry sawSlow ms=…` when a wait
completes on the observation, `tone reentry timeout` when
it degrades, `tone burst active tone=…` when FAST is
observed after an entry.

### Pure step + host coverage

The wait decision joins the pure family in the
`DlsToneStep` mould (`DlsToneReenterArm` /
`DlsToneReenterCancel` / `DlsToneReenterTick`, declared in
dls.h, defined in dls_mem.cpp, all three on the runtime
path): arm stores the entry's counter + burst and gates it
when asked, a re-arm retargets without dropping a wait in
progress, cancel drops the gate, and the tick enters on
observed SLOW — which beats the timeout when both land on
the same tick. New host battery **"tone re-entry
(state-observed wait)"**: 13 checks (arm with/without the
gate, retarget, wait-continues, FAST-still-up holds at 0
and 999 ms, SLOW completion, SLOW-beats-timeout, timeout
from OFF and from WARNING, OFF under the cap, cancel,
no-wait-no-opinion). `DlsToneStep`'s semantics and its
battery are untouched. **Host suite: 154 passed / 0
failed** (141 standing + 13 new).

### Gates for this candidate

- Fingerprint audit **5/5** · signature audit **PASS** ·
  post-checks **PASS** (both builds)
- Clean build == incremental build **byte-identical**
  (`2d7f62fa…`)
- Host suite **154 passed / 0 failed** · self-test census
  **112 — unchanged** (no Check sites added; the wait's
  coverage lives in the host suite)
- Hard keeps re-verified: Down block byte-identical (above);
  the mute model, `DlsSirenStep`, Phase 4 stages,
  megaphone and icons untouched — the manifest is the
  whole change.

### Hardware sheet — added rows (same setup as the sheet above)

10. On a sounding stage, mid-burst, **tap D-pad Down
    repeatedly — Yelp → Priority → Yelp → Priority —
    WITHOUT waiting for any burst to end.** Every step
    must change the sound: each tap starts the other
    tone, not the one already playing. This is the row
    `f0a6c370` failed.
11. Let one full burst run untouched: Yelp still reverts
    to the wail by itself at ~8 s (Priority ~4 s), the
    feed posting "Tone: Wail" — the deadline now runs
    from the burst's entry, so a stepped-to burst gets
    its full duration too.
12. Bring `stations.txt`: each burst-to-burst step should
    now read `tone select` → `tone reentry sawSlow ms=…`
    (typically a few tens of ms) → `tone burst enter` →
    `tone burst active`. A `tone reentry timeout` line
    instead of `sawSlow` is the named degrade — note it
    if it appears, with what L3 was doing at the time.

## Amendment 2 (2026-11-09): the counter address was wrong — one-address correction

**Candidate:** SHA-256
`8cacdeb71ae5bd53e84c54ee4016767c991d9deb7f6c16c03754558f430f892c`
· 1,085,440 B · ModuleId `8ea6f3b99fb6cb26fee8966d81e4bafb4a49459b`
⚠ **Size collision is now five-way:** 1,085,440 B is shared
with `3ae19147`, `f0a6c370`, `bdd42cc7` and `2d7f62fa` —
the SHA-256 is the only identity. Verify before copying
to SD.
**Supersedes:** `2d7f62fa`. **Base fidelity:** the
untouched tree was clean-built first and reproduced
`2d7f62fa…` byte-for-byte; then the correction was applied
(src manifest: exactly `src/dls_mem.cpp` changed).

### The wrong-address story, in three lines

- The probe derived the press counter as veh+0xB26 by
  reading the byte-access **immediate** at the game's two
  counter sites, without proving the base register.
- Both sites address the field as **chunk base veh+0x830
  plus immediate 0xB26** — the compiler materialises
  veh+0x830 because the true offset exceeds the ARM64
  byte-access immediate range (0xFFF).
- The true counter is **veh+0x1356** (pending byte:
  veh+0x1354). Full register-provenance proof — creation
  reader AND input-layer writer, independently, plus the
  source field order — in
  `~/workspace/siren-audio/COUNTER-OFFSET-REDERIVATION-2026-11-09.md`.

So the re-entry amendment's diagnosis above was wrong
about the cause: the counters in his `stations_7_aa12.txt`
ring were "perfect" only against a byte no siren code
reads. The leftover real counter — whatever his own L3
history had put there — decided every burst's child,
which is why yelp and priority sounded the same most of
the time and only sometimes (when the leftover happened
to match) worked. The re-entry sequencing itself is
kept, and is now load-bearing in exactly the way the
memo's §5 requires: with the real reset live, a pick must
be written after the previous creation and before its
own — during the observed-SLOW window, held written
until FAST is observed.

One epistemic correction, stated plainly: the header of
this report says the probe's counter leg was ear-proven.
Under the corrected address the probe never wrote the
counter at all, and its P2 (yelp) is not fully explained
by its own log (memo §4, post-mortem). HOLD-OK for the
horn bit and the state word stands — those are direct on
the audio entity and behaviour-proven in both probe and
feature. The counter leg's proof is THIS build's
readback fingerprint (below) plus his ears on the new
rows.

### What changed (tone machinery only, one file)

- `kDlsToneVehCounterOff`: **0xB26 → 0x1356**. One named
  constant; every use follows it — `DlsToneSetCounter`
  serves the entry write, the per-tick hold write and
  the release restore, and the new readback below reads
  through the same constant. No other offset changed;
  every other offset in the tone code was already
  binary- and behaviour-proven (audio ptr veh+0x860,
  state ent+0xd70, horn bit ent+0x838 bit 1,
  back-pointer ent+0x6c8, horn sound ent+0x648).
- **One log line gained evidence:** `tone burst active`
  now reads `tone burst active tone=Yelp cntNow=0`. The
  readback (`DlsToneReadCounter`) is taken on the
  FAST-observed tick BEFORE that tick's hold re-write, so
  it shows the value the game left: after a Yelp entry
  whose creation has run, the creation reset makes it 0
  — the fingerprint that 0x1356 is finally the live
  field. Priority reads 0 trivially (its pick IS 0).
  All other tone log lines are byte-identical.
- **Comments corrected:** the tone header's offsets note
  now gives 0x1356 with the chunk-base reason (so the
  next reader doesn't re-derive it wrong), and the old
  claim "the counter PERSISTS (the source's creation
  reset did not fire on this port)" is replaced: at the
  true address the reset DOES fire.
- **Behaviour note (verified in code):** at creation the
  game zeroes the counter right after reading it. The
  hold may rewrite the entry value for a tick or two
  after creation (the hold ends on the FAST observation,
  which can land after the creation pass) — that is
  intended and harmless: nothing reads the field again
  until the next creation, which is always preceded by
  our own entry write. The final release restore
  (counter → 0) still leaves the field stock when a
  burst ends.

### Hard keeps, verified

- Down block (`DlsDownBlockInput` + its `DlsTick` call
  site) **byte-identical** to the `2d7f62fa` source ZIP
  — mechanical span comparison, 2,971 B, equal.
- Mute model, `DlsSirenStep`, `DlsToneStep` and the
  re-entry semantics, Phase 4, megaphone, icons:
  untouched. The manifest is the whole change
  (`src/dls_mem.cpp`; the incremental build recompiled
  exactly that one unit).

### Gates for this candidate

- Fingerprint audit **5/5** · signature audit **PASS** ·
  post-checks **PASS** (both builds)
- Clean build == incremental build **byte-identical**
  (`8cacdeb7…`)
- Host suite **154 passed / 0 failed** (unchanged — the
  offset is not pinned in any battery; the tone step and
  re-entry batteries pass as they stood)
- Self-test census **112 — unchanged** (no Check sites
  added; the readback is a log read, not a Check)

### Hardware sheet — the deciding rows (same setup as the sheet above)

13. On a sounding stage, step **Yelp → Priority → Yelp**
    by tapping D-pad Down, WITHOUT waiting for bursts to
    end — the row `2d7f62fa` failed. **Every step must
    change the sound**: Yelp steps sound yelp, Priority
    steps sound priority, first try, every time.
14. Bring `stations.txt`: burst-active lines should now
    carry the readback — `tone burst active tone=Yelp
    cntNow=0` after Yelp steps is the fingerprint that
    the creation pass consumed the pick from the real
    address (it read 1, then zeroed the field; our log
    samples the field before that tick's hold re-write).
    Priority lines read `cntNow=0` trivially. A Yelp
    line showing `cntNow=1` once is the named race (our
    FAST observation landed before the creation pass
    ran) — the sound is then the arbiter; a Yelp line
    showing 1 *with the priority sound* is a fail, send
    the log.
