# Five-tone cycle fix — the packed SoundSet layout

Candidate `8ab1b040` — 1,216,512 B, SHA-256
`8ab1b040c167c3715a83213e7d43ec8ece21e64484a2815849573bdba22ade62`,
ModuleId `4dbe31a0…`. Base `50ce64b9` reproduced byte-for-byte before
editing. Same size as the base — verify by hash before booting.

## The report

StarkillerVv, 2026-11-15 08:50: "Unable to cycle tones with this last
build.." Down tap did nothing on `50ce64b9`.

## The convicted defect

`DlsToneResolveSet` read the SoundSet as the **unpacked** C++ struct
layout — numSounds at +8, Sounds[] at +12. The loaded SoundSet
metadata on this title is stored **packed** (the REL blob layout):
numSounds at +5, Sounds[] at +9.

The +8 read on a packed set returns the low 3 bytes of
Sounds[0].Name over the count's zero byte — `0xC37D7100` on the v3.7
ladder sets — which fails the `num != 9 && num != 11` check, so
validation fails, the tone surface goes inert, and every Down tap
dies in `DlsToneTap` before the step. No cycling at all. That is the
whole symptom, from one wrong offset.

## The evidence (three independent proofs, no guessing)

1. **Byte-exact fingerprint.** The v3.7 ladder sets hold 11 items
   (the v3.7 builder asserts `cnt == 11`). Packed: numSounds = 11
   sits at +5..+8 as bytes `0B 00 00 00`, and Sounds[] is sorted by
   Name, so Sounds[0] is EXTRA2 (`0x22C37D71`, the smallest Name
   hash in the set) at +9..+12 as bytes `71 7D C3 22`. A u32 read at
   +8 therefore returns bytes `00 71 7D C3` = `0xC37D7100` =
   3279778048. That is exactly the value in the module's hardware
   log. It cannot be a coincidence.
2. **The module's own hardware logs, both sides.** The siren-module
   logs on disk show the +8 read failing with exactly
   `tone: set numSounds=3279778048 (expected 9 or 11)` (siren_1_59be),
   and the packed read succeeding with `tone: target resolved ...
   numSounds=11 (packed layout)`, `FAST=0x170008a8
   EXTRA1=0x1700133f EXTRA2=0x17002305` (siren_2/3/4).
3. **The module source already holds the fix.** `module-v893`
   reads both counts and lets 9/11 decide (packed first, unpacked
   fallback), with the comment: the struct is packed in the REL blob
   but SPU_ONLY means the packed attribute does NOT apply on Switch,
   so the runtime layout may be either. The 5-tone LSPDNX build
   copied the older module-v89 walk (unpacked only) — it predates
   the v893 packed discovery. The v3.7 builder's `parse_items`
   (count at 5, items at 9) and the game source struct
   (`sounddefs.h` SoundSet, `SPU_ONLY(__attribute__((packed)))`)
   agree: the blob is the in-memory representation.

## What was acquitted (checked, not assumed)

- **Item-name hashes** — lowercase joaat reproduces the game's own
  ATSTRINGHASH values exactly (FAST `0x64b8047e`, EXTRA1
  `0xefcc1783`, EXTRA2 `0x22c37d71`, HORN_FAST `0xcb4a8157`,
  HORN_SLOW `0xd91c6c0f`). Not the defect.
- **numSounds = 12** — dead. The v3.7 builder only re-points the
  EXTRA1/EXTRA2 *values*; it asserts all 4 ladder sets have 11
  items. The pack did not grow.
- **The tap classifier and the step/entry machine** — read in full.
  The Down classifier, `DlsToneTap`, `DlsToneStep`, the re-entry
  wait (observed SLOW, 1000 ms timeout) and the burst/deadline
  logic are unchanged from the hardware-accepted 3-tone build in
  every path except the new resolve gate. No defect found there.
- **PHASE1 menu rows=4 FAIL** — a known stale self-test, documented
  in the source comment at selftest.cpp:339-342: it pins the
  ON-duty frame's row count while boot always runs off duty ("the
  outfit build's hardware self-test shows PHASE1 menu rows=4
  FAIL"). It covers static menu page/row counts and family
  mappings; it shares NO input path with the tone Down-tap
  classifier, which reads `CtrlDown(kCtrlDown)` directly in
  DlsTick. Not a lead, not fixed here.
- **"rows=7" in selftest.txt** — a hardcoded literal
  (selftest.cpp:2557), never updated when the row count went to 8.
  The welcome check itself requires `kWelcomeRowCount == 8` and
  printed OK, so the booted build does have 8 welcome rows.
  Ignored, as instructed.
- **stations_7_voug.txt** — confirms the siren WAS on and unmuted
  when he tapped (stage=2, sirenOn=1, audioOn=1, muted=0,
  actAsIf=1), so the taps should have cycled. It carries no tone
  lines, but that proves nothing: the 32-line ring was flooded by
  ~25 identical `siren state:` lines, so any tone lines were
  evicted. The absence was not read as "validate never ran".

## The mechanism built

`DlsToneResolveSet` now reads **both** counts and lets 9/11 decide
(module-v893's shape, packed first):

- `nPacked` at +5, `nUnpacked` at +8. Packed 9/11 wins (Sounds at
  +9); else unpacked 9/11 wins (Sounds at +12). Neither → the
  failure reason names both values, so the next diagnosis is one
  line.
- The FAST / EXTRA1 / EXTRA2 / HORN scan, the writability check,
  the value snapshots and the restore discipline are unchanged —
  they all run off the winning offset.
- The `tone set resolved` log line now carries the layout
  (`numSounds=11 (packed)`), mirroring the module, so a boot's
  stations file settles which layout the car resolved under.

## Files changed

Exactly 2, verified by tree-vs-base-ZIP diff:

- `src/dls_mem.cpp` — packed constants, the dual-layout resolve,
  the layout in the resolve log line, the resolve doc comment.
- `src/dls.h` — the header comment now states the dual layout
  instead of +8/+12 as fact.

## Gates

- Base `50ce64b9` reproduced byte-for-byte before editing.
- Clean build: fingerprint 5/5, signature PASS, post-checks PASS.
- Incremental build byte-identical to clean (`cmp`).
- Self-test census 129 held (Check 9 + Check1 10 + Check2 110).
- Host suite 177/0 (no battery removed or weakened; the resolve
  is runtime memory, not host-coverable — the step/hold tables
  it feeds are already pinned).

## What did NOT change

Burst rules (Wail 2 rest, Yelp/Yelp 2 ~8 s, Priority ~4 s,
auto-revert to Wail), mute behaviour, muted-tap-unmutes-at-Wail,
the L3 release-reset to Wail, the L3 hold pick, the welcome rows,
the v0.9.5 badge, the pack (v3.7) and the module (v9.0). No new
native.

## Hardware rows (v3.7 pack + v9.0 minimal module)

1. Boot, siren on in the car: stations shows
   `tone set resolved numSounds=11 (packed)` (and
   `tone surface validated`), NOT `tone surface unvalidated`.
2. Tap D-pad Down through all five — Wail → Wail 2 → Yelp →
   Yelp 2 → Priority → Wail — each sounds, feed shows
   `Tone: Wail 2` / `Tone: Yelp 2`.
3. Wail 2 holds until the next tap; Yelp / Yelp 2 revert after
   ~8 s, Priority after ~4 s, all back to Wail.
4. Hold L3 at a tone, release → Wail (`tone reset (l3 release)`).
5. Down hold still mutes; a tap while muted still unmutes at Wail.

## Notes for the next diagnosis

- The tone lines still cannot survive the `siren state:` flood in
  the 32-line stations ring (25 identical lines in the submitted
  file evicted every tone line). The resolve line above is the one
  line that settles this defect; a logging pass that dedupes the
  siren-state lines is a separate job, not built here.
- If the resolve ever fails on another car, the stations line is
  now `tone surface unvalidated: siren set size not 9/11
  (packed/unpacked)` — that reason names the defect class
  directly.
