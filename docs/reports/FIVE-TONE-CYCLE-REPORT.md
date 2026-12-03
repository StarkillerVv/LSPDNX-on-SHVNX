# Five-tone siren cycle — build report

Candidate **`50ce64b9`**, 1,216,512 B, SHA-256
`50ce64b971e16a8ffeb99db04c6bcb75be66bcccbf5ea196186cbe0c5d4dddb5`,
ModuleId `ceaeef48…`. ⚠ **Same size as base `72f0354f` — verify by
hash before booting.**

Base `72f0354f` reproduced byte-for-byte (clean build) before
editing. Clean build fingerprint 5/5, signature PASS,
post-checks PASS; incremental byte-identical; census **129 held**;
host suite **177/0** (was 164 — +13 checks: step battery 14→22,
muted-tap battery 6→10, one new battery "tone FAST-slot value";
nothing removed or weakened).

## What was built

D-pad Down tap now cycles all five tones, in order:

**Wail → Wail 2 → Yelp → Yelp 2 → Priority → Wail**

- Wail and Wail 2 are rest tones — they stay until the next tap.
- Yelp and Yelp 2 are ~8 s bursts, Priority ~4 s, all
  auto-reverting to Wail on the game clock.
- The feed shows the friendly names in today's style:
  `Tone: Wail 2`, `Tone: Yelp 2`.
- Down HOLD = mute toggle, unchanged. The muted tap still
  unmutes and resets to Wail, from any of the five tones.
- L3 release still resets to Wail. The L3 hold's counter pick
  follows the corrected table (below).
- Welcome-screen rows stay as built — the "Siren tones" row
  already says tap: next tone, hold: mute. No horn / mute-dip
  change — Leg 2 stands as-is. No pack or module work.

## The verified re-point mechanism (game source + hardware-proven module walk)

Read before building — the mechanism was verified, not taken on
faith from the subsdk6 chat's description:

1. **The stock FAST mux has exactly two children**
   (`audVehicleAudioEntity::UpdateSiren`, vehicleaudioentity.cpp
   FAST case; binary main+0x21C0C8): counter 1 → the FAST entry
   (SIREN_2 = Wail B), counter 0 or anything else → the WARNING
   entry (POLICE_WARNING = Priority). The counter is reset by
   the game at FAST creation.
2. **The yelps ride the FAST child by re-pointing the set's
   FAST slot in memory.** The SoundSet lives at ent+0xB0
   (`audSoundSet` = `{ const SoundSet* m_Data; u32 m_NameHash }`);
   the SoundSet holds `numSounds` (u32) at +8 and `Sounds[]` at
   +12, each entry `{ Name u32, Sound u32 }` (8 bytes), sorted by
   Name. Yelp writes the set's own EXTRA1 value into the FAST
   slot's Sound field, Yelp 2 the EXTRA2 value (HORN_FAST /
   HORN_SLOW on a v3.4 RPF, which has no EXTRA items) — before
   the FAST loop is created — and the slot is restored to its
   loaded value on every final release. The values are COPIED
   from the same set's own slots, so no sound hash is ever
   hardcoded; only the item NAMES are constants (the game
   source's own hashes: FAST 0x64B8047E, EXTRA1 0xEFCC1783,
   EXTRA2 0x22C37D71, HORN_FAST 0xCB4A8157, HORN_SLOW
   0xD91C6C0F). The playing loop resolved its sound at
   creation, so a write while a loop plays is safe. This is
   module-v89's walk (`ResolveToneTarget` / `ToneFastValue` /
   `WriteFastValue`), which StarkillerVv hardware-verified
   ("Good it works").
3. **Timing:** the re-point is written at the tap, before the
   ENTER phase settles (observed-SLOW wait) — the DRIVE creation
   then reads the right value. The module writes at the same
   point (tone advance, before ENTER).
4. **Restore coverage:** the restore lives in `DlsToneRelease`,
   the one funnel every final release passes through (burst
   expiry, reset, Wail-step, muted tap, vehicle change,
   stand-down). Burst-to-burst step-releases deliberately do
   NOT restore — the next tone's re-point overwrites the slot
   at its tap. A vehicle-gone detach restores first too (the
   set is shared game data, not the car) under the writability
   query. A restore that fails to stick leaves the flag set,
   so the next release retries it.
5. **Shared-set side effect, stated:** the set metadata is per
   set-name (shared across same-model cars), so a re-point is
   visible to any car on that set until restored. The window is
   one burst (~8 s), bounded by restore-on-release. In practice
   the player is the only siren-sounding car on the set in that
   window.

## CORRECTION — the pinned "Yelp 2, Yelp B 3" counters were wrong

The dls.h comment that read "Wail B 1, Yelp 2, Yelp B 3,
Priority 0" as press-counter values was **wrong**. It was
transcribed from the .text-patch stub design (counters 2/3 →
HORN_FAST/HORN_SLOW hashes), which is DEAD for this title.
The stock mux sends counters 2/3 to the WARNING child — a
Yelp entered on counter 2 would have played POLICE_WARNING.
The true counters are **1 / 1 / 1 / 0** (Wail B / Yelp /
Yelp B / Priority); the re-point, not the counter, is what
distinguishes the three FAST-child tones. The comment is
corrected in the tree, and the host battery pins the step's
entry counters and the hold pick agree on the corrected
table.

## Files changed (exactly 4, verified by tree-vs-base-ZIP diff)

- `src/dls.h` — five tone constants (Wail 0, Wail 2 1, Yelp 2,
  Yelp 2 3, Priority 4), `kDlsToneYelp2Ms = 8000`,
  `DlsTonePlan.noDeadline`, `DlsToneFastValue` declaration,
  corrected mechanism comment.
- `src/dls_mem.cpp` — 5-tone `DlsToneStep` (Wail 2 entry has no
  deadline); `DlsToneCounterForTone` 1/1/1/1/0; `DlsToneName`
  ("Wail 2", "Yelp 2"); set resolve/write/apply
  (`DlsToneResolveSet`, `DlsToneSetFastValue`,
  `DlsToneApplyFastForTone`); restore in `DlsToneRelease`;
  re-point applied at the tap; `deadlineLive` gating on the
  burst expiry; set fields in the runtime struct, reset on
  vehicle change, guarded restore in `DlsToneForget`,
  set-header check in `DlsToneSurfaceAlive`.
- `tools/host-suite/extract.py` — `DlsToneFastValue` added to
  the extracted pures.
- `tools/host-suite/batteries.cpp.inc` — step battery rewritten
  for the 5-tone cycle (22 checks), new "tone FAST-slot value"
  battery, muted-tap battery extended to all five tones.

## What did NOT change

Down-hold mute, muted-tap-unmutes-at-Wail, burst auto-revert
durations (8000 / 8000 / 4000), L3 release-reset to Wail, the
re-entry SLOW-observation wait, the siren-off reset gate, DLS
stages, the megaphone, the policeb self-test pins, the locker
fix, the v0.9.5 badge, the welcome-screen rows. No new native.

## Degradation (no pack, old pack, wrong set)

- On a v3.6 RPF the yelps come from EXTRA1/EXTRA2.
- On a v3.4 RPF they come from the HORN_FAST/HORN_SLOW
  fallback — same quicks, no code change.
- On a set with no yelp items at all, or a FAST field that is
  not writable, the yelps fall back to the stock FAST child
  (today's Yelp sound) — the cycle, feed and timings are
  unchanged, and the fallback is logged once per vehicle
  ("tone set: no yelp items — yelps fall back to stock FAST").
  The tone surface only goes inert when the set itself is
  missing, the wrong size (not 9/11), or missing FAST.
- A FAST write that does not stick is logged once
  ("tone set: FAST write did not stick") and the entry
  continues on the stock FAST child.

## Hardware rows

1. Siren on, tap Down through all five — each sounds, in
   order: Wail, Wail 2, Yelp, Yelp 2, Priority; feed shows
   `Tone: Wail`, `Tone: Wail 2`, `Tone: Yelp`, `Tone: Yelp 2`,
   `Tone: Priority` in order. The heard waves follow the
   v3.6 pack's own assignment (the build plays whatever wave
   the pack put under EXTRA1/EXTRA2 — his v3.6 picks were
   Wail PA20A, Wail 2 SIREN_2, Yelp SIREN_WAIL_01, Yelp 2
   SIREN_QUICK_04, Priority POLICE_WARNING; the v3.5 module
   walk had EXTRA1 as SIREN_QUICK_03, so if Yelp sounds
   like the quick rather than the wail, the pack's EXTRA1
   still holds the quick — the set's own values are the
   authority, and the `tone set resolved` line names them).
2. Wail 2 holds — leave it sounding; it stays until the next
   tap (no ~8 s revert).
3. Yelp reverts to Wail after ~8 s; Yelp 2 reverts to Wail
   after ~8 s; Priority reverts to Wail after ~4 s. Feed
   shows `Tone: Wail` on each revert; stations has
   `tone revert (burst expired)`.
4. L3 hold at each tone — the horn sounds at that tone through
   the hold; release → Wail (`tone reset (l3 release)`).
5. Hold Down mutes; tap Down while muted unmutes at Wail.
6. Stations lines to confirm: `tone set resolved numSounds=11
   FAST=0x… EXTRA1=0x… EXTRA2=0x…` once per vehicle, and
   `tone select tone=Yelp 2 counter=1 burst=8000` on entry.
   `selftest.txt` still `passed=8`, `census=129`.
