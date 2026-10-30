# DLS-MEMORY — the visual sequencer hunt (Phase 1 of the Route B DLS build)

Written 2026-10-17 (late session, after StarkillerVv lifted the gate at
23:11). Companion docs: `ROUTEB-PROBE.md` (the proven reach mechanism),
`PARKED-ROUTE-A.md` (the parked natives/DRAW_LIGHT build — its parser
and carcols tables remain the input side), `docs/DLS-TRANSITION.md`.

## Phase 1 outcome (read this first)

**The visual sequencer state was NOT located offline.** Five distinct
offline routes were worked to a conclusion this session (log in §3);
each failed for a stated, evidenced reason. Per the build plan, Phase 1
therefore delivers the **hardware-diff probe** (§4) plus run
instructions and the offline diffing plan (§5). That is a complete
Phase 1 outcome: **no DLS engine is built on an unproven write
point, and Phase 2 has not started.**

What IS proven (unchanged, hardware, 2026-10-17 23:09): a plugin can
find main (svc 0x6 fingerprint walk, audited table), resolve
GUID→CVehicle* exactly (descriptor at `P = *(u64*)(main+0x3e62f10)`;
slots +0x00, tags +0x08, stride +0x14 = 16), and read/write the AUDIO
siren flags (`CVehicle+0x860` → audio entity `+0xa0`, bit 11 flipped,
read back, restored). CVehicle vtable RVA = `main+0x140d50`.

## 1. What we are looking for (semantic model, PC-derived)

PC research (SSLA's `RageStructs.h`, cpast/SirenSetting_Limit_Remover;
DLS v2's own symbol census in `docs/DLS-TRANSITION.md`) defines the
shape of the system. These layouts are from the PC b2699 lineage — the
Switch port is the same lineage, so field ORDER is expected to match,
but **no offset in this section is Switch-proven yet**:

- **`CSirenSettings`** (0x5E8 B, shared read-only config from carcols):
  `+0x00` Id (u32), `+0x04` TimeMultiplier, `+0x20` Bpm (u32),
  `+0x24..0x30` head/tail light sequencers, `+0x40` Lights
  (`EmergencyLight*`), `+0x48` lightCount (u16), `+0x5E0` NumSirens,
  `+0x5E4` Name (char*).
- **`EmergencyLight`** (0x48 B per light, 20 per setting):
  `+0x0C` **RotationSeq** (u32), `+0x20` **FlashSeq** (u32 — the
  flashiness sequencer; bit per beat, step 1 = MSB), `+0x38` Color
  (u32), plus rotation/flash delta/start/speed/mult fields and corona
  fields. One bit per beat at the setting's Bpm; flashing lights read
  FlashSeq, rotators read RotationSeq.
- **`SirenBuffer`** (per-vehicle runtime state, vanilla 20-light
  layout, 0x190 B): `+0x00` Seed, `+0x04` AdjustedTime, `+0x08`
  BeatNumber, then per-light s32 arrays RotatorLastBeatMask/Time
  (+0x0C/+0x5C), FlasherLastBeatMask/Time (+0xAC/+0xFC), headlight
  arrays, `+0x17C` HeadlightStatus, `+0x180` RotatorStatus (u64
  bitmask), `+0x188` FlasherStatus (u64 bitmask).
- PC DLS's model: a per-vehicle "SirensData" block hangs off CVehicle
  (`CVehicle_SirensDataOffset`); the engine function
  `ApplySirenSettingsToEmergencyLighting` binds a `CSirenSettings` to
  the vehicle's emergency-lighting state; **DLS overwrites the per-light
  sequencer state in that per-vehicle block each beat** and re-syncs
  (`SirenApply`/`SyncSirens`) when the game re-applies defaults.

So the Switch write contract, when proven, will be one of:
(a) a settings-pointer swap inside the per-vehicle block (point it at
a plugin-built `CSirenSettings` clone), or (b) direct writes of
FlashSeq/RotationSeq words in a per-vehicle copy of the lights array,
or (c) both, plus whatever re-apply step the engine needs. The diff
probe (§4) is designed to discriminate exactly these cases: the
settings POINTER and the sequence WORDS are both inside its snapshot
windows if they live anywhere in/near the vehicle.

## 2. Recognition fingerprints for the diff (Stanier = `police`, setting 13)

From the port's own decoded carcols (fleet table in `src/main.cpp`).
A `CSirenSettings` for the Stanier is recognized by: `+0x00 == 13`,
`+0x48` low u16 == 20, `+0x40` pointing at a 20-entry array of 0x48
structs whose `+0x38` color words match, in siren-id order (stored
0xRRGGBB in the table; in memory expect an alpha byte attached, match
on the RGB triple):

```
id:  1       2       3       4       5       6       7       8
     FF0A0A  FF0300  FF0300  000AFF  000AFF  000AFF  FF0300  000AFF
id:  9       10      11      12      13      14      15      16
     FF0300  000AFF  FF0300  FF0300  000AFF  000AFF  FF0300  FF0300
id:  17      18      19      20
     FF0300  000AFF  000AFF  000AFF
```

## 3. Offline hunt log (this session — all routes closed)

1. **String xrefs.** Siren bone names (`siren1..20`, `siren_glass1..20`)
   and tuneables (`car.sirenlight.*.emissive.*`, `car.sirens.*Fade`)
   exist as strings but have ZERO code xrefs in the decompilation and
   zero pointer-table references in the ELF (verified by full-ELF
   qword scan): names/hashes are resolved at runtime through tables,
   not baked references. The joaat hashes of the tuneable names also
   appear nowhere as constants. The settings-instance class has no
   RTTI name string at all.
2. **Bulk native registry.** The registrar `FUN_7102635d08` has
   exactly 636 static call refs in 10 functions — the plain
   registrations the Route B work already censused (AUDIO siren
   handlers among them). The VEHICLE library is NOT among them, and
   the VEHICLE siren hashes (`SET_VEHICLE_SIREN` 0xbf0ddddacd98c554,
   `IS_VEHICLE_SIREN_ON` 0xe3f9ed416083bae0, `IS_VEHICLE_SIREN_AUDIO_ON`
   0xfd37e16f7768e05a, `GET_VEHICLE_SIREN_HEALTH` 0x1043281456646348,
   `SET_VEHICLE_HAS_MUTED_SIRENS` 0xaf026bfb427d2c6f,
   `SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON` 0xa0525d286052cdd0) appear
   nowhere as static data either. The bulk registration path is not
   statically visible (indirect or in un-decompiled code), so the
   registry-decode route cannot recover the VEHICLE handler addresses
   from the binary alone. (The decode spec in
   `ROUTEB-REGISTRY-DECODE.md` remains valid for a LIVE bucket dump —
   a possible future probe payload, not needed for the diff plan.)
3. **SirenBuffer offset scans (Ghidra, all 37,607 functions).** A
   strict scan (memory accesses at +0x180/+0x188 pairs, +0x17C/+0x16C,
   +8-embedded variants +0x184/+0x190/+0x198, 32-light variants
   +0x22C/+0x23C/+0x240/+0x248, plus 0x48-stride multiplies) found
   **zero** functions matching the status-pair signature; a wide-net
   rescan (any instruction carrying any of those offsets) returned
   297 undifferentiated candidates — the offsets are too common, and
   this compiler does not emit the PC access shapes (no MUL-by-0x48
   anywhere in the top candidates; stride math is shift/add based).
   The top candidate by offset coverage (`FUN_7101f97e30`) was read
   by hand: it is a network-object bitstream serializer, not the
   siren draw.
4. **VEHICLE handler discriminator hunt.** Filtering the ~1,960
   non-plain resolve-pattern functions (tag check + 0xf820aaa9 type
   check + arg[2] read + short body) leaves a 336-function cluster in
   `decompiled_0031/0032` — evidently the VEHICLE handler TU — but no
   further mechanical discriminator separated the six siren handlers
   from ~330 sibling vehicle setters/getters without reading each
   body against candidate field offsets the hunt itself is trying to
   discover.
5. **`DISTANT_COP_CAR_SIRENS` (`FUN_7100f81308`, plain-registered,
   read in full).** A global per-profile audio toggle (bit 0x4000 in
   a 0xa8-stride table at `DAT_7103ab2540`), not a vehicle iterator —
   it does not touch per-vehicle siren state.

Conclusion: the identification step needs runtime data. That is the
diff probe's job.

## 4. The diff probe (delivered, built, awaiting a hardware run)

- Source: `routeb-diff/src/main.cpp` (+ `svc.s`), build:
  `routeb-diff/build.sh` (fingerprint audit 5/5 PASS, ModuleId stamp,
  post-checks PASS incl. no-DT_INIT_ARRAY).
- NRO: `routeb-diff/build/routeb_diff.nro` — **65,536 B,
  SHA256 `e7024f601e237722f7823e5bd4e41043e9586bad1e793ef221be0aae4f59203d`,
  ModuleId `fa0bd38c879dccd7bd5b5c94c4bb2c3a73ea3393`**.
- It is a fork of probe v5: SAME audited base walk, SAME corrected
  pool resolution (exact tag compare; structural corroboration), and
  the write test is REMOVED — **this probe never writes game
  memory.** All snapshot reads are svcQueryMemory-validated in
  0x100 chunks (unreadable chunks zero-filled so offsets stay
  comparable).

### Protocol (what StarkillerVv does)

1. Install `routeb_diff.nro` as the ONLY routeb probe (remove
   `routeb_probe_v5.nro` from the plugins folder; lspdnx may stay).
   Boot the game on stock v1.1 as usual.
2. Get into the driver seat of a **stock Stanier** (`police`), engine
   on. The probe resolves the vehicle and feed-posts
   "off1 captured - turn siren ON".
3. Turn the **stock siren ON** (normal siren control) and leave it
   on. Feed posts confirm "on1 captured", then "on2 captured - turn
   siren OFF" (~4 s later).
4. Turn the siren **OFF**, wait for "SNAP COMPLETE".
   (Each wait times out after 120 s with verdict SNAP_TIMEOUT in
   `routeb-diff-snap.txt`; partial snapshots are still useful.)
5. Send back the whole `routeb-diff-*` file set from
   `switch/gtav-scripthook/settings/`.

### Files per state S ∈ {off1, on1, on2, off2}

- `routeb-diff-veh-S.bin` — CVehicle body, bytes [0, 0x1200).
- `routeb-diff-aud-S.bin` — audio entity, bytes [0, 0xE00).
- `routeb-diff-tgt-S-<off>.bin` — first 0x800 B of each distinct heap
  object the vehicle body points at (level-1 chain; <off> = the
  body offset of the first pointer to it; vtable-less
  (settings-shaped) objects prioritized, cap 24).
- `routeb-diff-idx-S.txt` — model hash, native siren state, audio
  flags, the full pointer-row table (offset → pointer → region
  size/perm → target file), and each target's first 8 qwords.
- `routeb-diff-snap.txt` — protocol log + per-state summaries;
  `routeb-diff-verdict.txt` — the v5-format verdict (base, pool,
  resolution mode, structural evidence).

Expected total ≈ 60 files, ≤ ~250 KB.

**Status (2026-10-18): v1 RAN — see §5a. It is superseded by diff
probe v2** (`routeb-diff/src2/main.cpp`, `build-v2.sh`,
`build2/routeb_diff_v2.nro`), built alongside the intact v1. The
run instructions for v2 are in §5a; the §5 diffing plan carries
over with the state-name mapping given there.

**Status update (2026-10-18, later): diff probe v3 —
SELF-DRIVING — is built and supersedes v2 as the probe to run;
see §5b.**

## 5. Diffing plan (offline, when the snapshots land)

1. **off1 vs on1** (veh + aud + all tgt): every byte that changes is
   the siren-on footprint — the state word/bit the native flips, any
   settings-pointer swap, and the beat-state block waking up.
2. **on1 vs on2** (same state, +2.5 s): bytes that KEEP changing are
   pure timers. A 0x190-ish block whose +0x04/+0x08 advance and whose
   tail carries two churning u64 bitmasks is the SirenBuffer — its
   base (vehicle offset or target file) fixes the buffer location,
   and its status masks (bits set per lit light) confirm which lights
   the stock pattern drives at the captured beats.
3. **off2 vs off1**: near-identity expected; differences isolate
   state that latches (and confirm off is a clean baseline).
4. **Settings recognition**: scan every tgt file for the §2
   fingerprint (Id 13 / count 20 / lights array whose +0x38 colors
   match setting 13 in order). Hits identify: the CSirenSettings
   instance, whether the vehicle reaches it in one hop
   (veh+off → settings) or two (veh+off → SirensData → +off2 →
   settings), and whether the per-vehicle block holds its OWN lights
   copy (a second array matching the colors inside the SirensData
   target = the EmergencyLighting working copy — the (b) write
   target).
5. **Consumer verification**: with concrete offsets in hand, return
   to the decompiled binary and find the per-frame reader of the
   identified fields (the offsets become exact grep targets in the
   instruction stream — the search that failed blind in §3.3 becomes
   a lookup). The write contract is only declared proven when the
   consumer's read path matches the fields the diff implicates.
6. **Phase 2 gate**: contract proven → build the engine per the
   Phase 2 spec (parser-driven sequences written to the per-vehicle
   block, ControlGroups stage cycling, apply_default_siren_settings
   stages handed to the native system, DRAW_LIGHT path removed, menu
   DLS page reporting the memory backend). Anything less → iterate
   the probe (level-2 chain) instead of guessing.

## 5a. Diff run 1 (2026-10-18 04:56) — SNAP_TIMEOUT, diagnosed; probe v2

**What v1 captured (the working half).** Base attempt 1 (quorum5,
fingerprints byte-exact, `host_would_match=yes`), pool resolution
exact for ped + vehicle, tags 0x02/0x02, and **off1 completed
fully**: 51/51 pointer rows, 15 distinct targets, 0 skipped, 18
files. The machinery is not in question — everything downstream
of off1 is.

**Why it timed out — two independent causes, either sufficient.**

1. **Wrong car — USER-CONFIRMED** (StarkillerVv, 2026-10-18: "Had
   a normal car, no siren"). The snap log's `model_hash=0x2bec3cbe`
   is joaat(**buffalo2**) — the Bravado Buffalo Mk II, a civilian
   sports sedan. It has no siren, in any state, ever: there was
   nothing for the probe to wait *for*. (Joaat sweep over the
   fleet + common civilian names; sanity anchors police=0x79fbb0c5,
   sheriff=0x9baa707c, stanier=0xa7ede74d — the well-known values.
   A quick 26-name check misses buffalo2; the wider sweep lands
   it.) Vehicle guid 0xb902, ptr 0x2bf5d77f30, audio flags
   0x220087620001 — all healthy readings of a car that simply has
   no siren fitted.
2. **The protocol's core flaw (would bite in the right car too).**
   v1 *gated* the ON snapshots on `IS_VEHICLE_SIREN_ON` — the
   AUDIO siren native. Lights-on/sound-off reads 0 on it, so the
   intermediate state the diff most cares about (visual sequencer
   running, audio idle) can never satisfy the gate; a missed feed
   prompt dead-ends the run the same way. The timers show the
   burn: off1 snapped at game_timer 170085, the verdict file's
   final stamp is 308900 — ~120 s of waiting on a state that
   could not occur.

**off1 inventory (the free head start — attempted, none available).**
The 15 captured targets, by first vehicle offset: +0x08/+0x30/+0x48
component objects (main-image vtables); +0x10 the model-info block
(its head qwords carry "CARMODS…"/ASCII name data; the +0x20
target holds the model hash 0x2bec3cbe itself at +0x18, and the
+0x828 target — the vehicle-info/damage block — at +0x08); +0x150
an embedded sub-object at vehicle+0x160 (float matrix data);
+0x1D0 a near-empty block (0xffff tag); +0x860 the audio entity;
+0xAC0 a pointer-table object; +0xAE0/+0xAF8 arrays (entity
pointers at 0x230 stride / float pairs — bone/physics shaped);
+0xB58 the **driver ped** (also at +0xC68/+0xC70); +0xC78 the
self-referential attachment array (same target repeated at 0x40
stride from +0xC78 past +0x1150). A scan of all 18 off1 files for
the §2 setting-13 fingerprint — both the contiguous 20-word form
and the 0x48-stride EmergencyLight form (color at +0x38) — found
**zero hits, longest prefix 0**. Expected in hindsight: a buffalo2
binds no siren setting, so there is no settings instance to
recognize in its chain. The value of run 1 is the pointer-row
template itself — the Stanier run's chain will be read against
exactly this table shape.

**Probe v2 (built 2026-10-18).** Source `routeb-diff/src2/`,
build `routeb-diff/build-v2.sh` → **`build2/routeb_diff_v2.nro`:
65,536 B, SHA256
`bd2c07e8b9db5160bc9b51c08237d41bb3c2bb7002200d1931817002768d7d37`,
ModuleId `38f7b48286d05a3d8b6d2b33cb76a87d0f4e8923`** (fingerprint
audit 5/5, post-checks PASS; v1's source and NRO untouched —
v1 NRO SHA still `e7024f60…`). Changes, all in the protocol layer:

- **Time-driven, unconditional.** States: off1 → lights1 →
  lights2 (+2.5 s) → siren1 → off2, snapshotted on a fixed
  schedule regardless of detection. There is no state gate left
  to dead-end; the only mid-run failure is losing the vehicle.
- **Detection is recorded, not trusted.** Every snapshot's idx
  header + the snap log carry `siren_native`
  (IS_VEHICLE_SIREN_ON), `siren_audio`
  (IS_VEHICLE_SIREN_AUDIO_ON), the audio flags word, and the game
  timer — a mislabeled state is visible in the data itself.
- **Unmissable prompts.** Each transition re-posts its feed
  prompt every ~3 s across a ~30 s window (off1 settle 10 s);
  lights2's hold is 2.5 s.
- **The car names itself.** Built-in joaat→name table (the 19
  emergency-fleet models + buffalo2/stanier/taxi); `model_name`
  is logged in the verdict, snap log, and every idx header. A
  non-emergency model raises a repeated feed warning — "NOT an
  emergency vehicle — siren states unavailable" — but the
  schedule still runs (nothing-changing is still a footprint,
  and the warning tells the user to swap cars next run).
- Unchanged from v1: audited fingerprint table + build-time
  audit + ModuleId stamp; snapshot coverage (veh [0,0x1200),
  aud [0,0xE00), ≤24 level-1 targets × 0x800, idx row table per
  state); **read-only** (source-audited: no game-memory writes;
  output only via scriptSaveFile).

**Diffing-plan mapping (§5 under v2 names).** off1↔lights1 = the
VISUAL footprint alone (lights running, sound off — the delta v1
could never capture); lights1↔lights2 = the churn pair (§5 step
2's SirenBuffer signature hunt); off1↔siren1 = the full
audio+visual footprint; siren1↔off2 and off2↔off1 = the
latch/baseline checks of §5 step 3. §5 steps 4–6 unchanged.

**Run script (v2).** Stock v1.1; install ONLY
`routeb_diff_v2.nro` among the routeb probes (remove v1's NRO;
lspdnx may stay). Get into a **marked police car (Stanier)**,
driver's seat, engine on. The probe resolves the car, then runs
on the clock — follow the repeating feed prompts: (1) lights +
siren OFF, stay in the car → off1; (2) LIGHTS ON only, siren
sound OFF → lights1, then leave them on → lights2; (3) siren
SOUND ON too → siren1; (4) EVERYTHING OFF → off2; "SNAP COMPLETE"
ends it. Send back the whole `routeb-diff-*` set from
`switch/gtav-scripthook/settings/`.

## 5b. Diff probe v3 — SELF-DRIVING (built 2026-10-18)

**Why v3 exists.** §5a fixed v1's protocol flaw, but one input
fact then landed (StarkillerVv, 2026-10-18 05:06): **on this
port the player cannot separate siren sound from the lightbar**
— no lights-only state is reachable by input, so v2's lights1
prompt asked for a state the console cannot produce. The sound
CAN be switched by native, though, so StarkillerVv picked the
self-driving option (05:11): **the probe drives the states
itself.** v2 was never run; v3 supersedes it as the run
candidate. v1/v2 sources and NROs are untouched.

- Source: `routeb-diff/src3/main.cpp` (+ `svc.s`), build:
  `routeb-diff/build-v3.sh` (fingerprint audit 5/5 PASS,
  ModuleId stamp, post-checks PASS).
- NRO: `routeb-diff/build3/routeb_diff_v3.nro` — **65,536 B,
  SHA256 `32cbe15dbf840658e49e578d77c8ae2531c60afd500185883e750848692027dc`,
  ModuleId `8e715c19b81edddc97c70b172d98048df1ac2fb2`**.

**The one change from v2: who produces the states.** The vehicle
is resolved via the same proven pool path; its script handle
then drives the siren through natives (hashes from the SDK
table, verified in `include/natives.h`):

- `VEHICLE::SET_VEHICLE_SIREN` — `0xbf0ddddacd98c554`
- `VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS` — `0xaf026bfb427d2c6f`
- readings: `IS_VEHICLE_SIREN_ON` — `0xe3f9ed416083bae0`,
  `IS_VEHICLE_SIREN_AUDIO_ON` — `0xfd37e16f7768e05a`

State machine (state names unchanged from v1/v2):

1. **Arming settle ~10 s** (feed: "arming — stay in the car,
   hands off"). Then the **baseline drive** —
   `SET_VEHICLE_SIREN(false)` + `SET_VEHICLE_HAS_MUTED_SIRENS(false)`
   — establishes a known-clean off state regardless of how the
   car was found → **off1**.
2. **Lights-only drive** — `SET_VEHICLE_SIREN(true)` +
   `SET_VEHICLE_HAS_MUTED_SIRENS(true)`; settle ~3 s →
   **lights1**; +2.5 s → **lights2** (churn pair). The lightbar
   runs with the audio siren muted: the state no input on this
   port can produce.
3. **Full drive** — `SET_VEHICLE_HAS_MUTED_SIRENS(false)`;
   settle ~3 s → **siren1**.
4. **Cleanup drive** — siren off + unmuted; settle ~3 s →
   **off2**; feed "SNAP COMPLETE". On ANY abort path (vehicle
   lost mid-schedule) the cleanup drives are attempted again
   before the probe idles, so the car is never left in a
   probe-driven state.

**Verification honesty (kept from v2, sharpened).** After each
drive + settle, the observed readings (both siren natives + the
audio flags word) are polled for up to ~2 s, until they match
the driven expectation — off (0,0), lights (1,0), full (1,1) —
or the poll expires. Expiry is NOT an error: the schedule
continues, the snapshot records whatever actually engaged, and
the verdict carries a per-state line (`drive_<state>_engaged=
yes/no` + the observed readings; the snap log mirrors it). If
muted-sirens does not take effect on this port, lights1/2 will
read (1,1) and the data says so plainly — the states then
degrade to v2's on-trio semantics and stay interpretable.
**Memory remains READ-ONLY** (source-audited: the only memory
accessors are the v5 read helpers): state changes happen only
through native calls; the audio-flags write test stays out.

Everything else is v2: audited fingerprint base walk, corrected
pool resolution, snapshot coverage (veh [0,0x1200), aud
[0,0xE00), ≤24 level-1 targets × 0x800, idx row table per
state), model name table + repeated non-emergency feed warning
(schedule still runs; the readings will show the driven states
not engaging on a car with no siren to drive), feed posts per
state — now informational only; the user does nothing.

**How §5's diff reads under v3.** State names are unchanged,
so §5 steps 1–6 carry over; the driven states sharpen three of
the deltas:

- **off1↔lights1 = the pure visual footprint.** The audio
  siren is muted, so the audio entity should sit at its off
  state while the visual sequencer runs — the cleanest
  visual-only delta this setup can produce (v2 could only have
  captured it if the port had a lights-only input; it doesn't).
- **lights1↔lights2 = sequencer churn with zero audio churn.**
  Same driven state, +2.5 s, audio muted throughout: §5 step
  2's SirenBuffer signature hunt (advancing beat/time fields +
  churning status masks) runs against a background where the
  audio entity contributes no churn of its own.
- **lights2↔siren1 = the pure audio delta.** The visual state
  is held constant (siren on in both) while only the mute
  flips — the exact complement of off1↔lights1. Between the
  two, audio-attributable and visual-attributable changes are
  separable without ambiguity.
- **off1↔siren1 = the full footprint** (§5 step 1), and
  **off2↔off1 = the baseline check** (§5 step 3), now stronger:
  off2 is a DRIVEN off after a full on-cycle, so any byte that
  differs from off1 latched during the cycle rather than being
  a user-input artifact.

**Run script (v3).** Stock v1.1. Install **only**
`routeb_diff_v3.nro` among the routeb probes (remove the v1
and v2 NROs; lspdnx may stay). Get into a **marked police car
(Stanier)**, driver's seat, engine on — then **hands off**:
the probe resolves the car, arms for ~10 s, and drives the
whole off → lights-only → full → off sequence itself,
feed-posting each state as it goes. Wait for **"SNAP
COMPLETE"**, then send back the whole `routeb-diff-*` set from
`switch/gtav-scripthook/settings/`.

## 5c. Diff run 3 (2026-10-18) — SNAP_COMPLETE; the sequencer block is found, the settings instance is not (yet)

Run 3 executed the §5b v3 protocol end-to-end on a marked Stanier.
All 93 files were fetched from StarkillerVv's Drive share into
`routeb-diff/run3/` and analyzed offline. **Verdict:
`SNAP_COMPLETE`** — and the self-driving protocol worked exactly
as designed, including the muted lights-only states no input on
this port can produce.

### Run integrity (verbatim from verdict + snap log)

- `model_hash=0x79fbb0c5`, `model_name=police`,
  `model_emergency=yes`; vehicle guid `0x1ad03`, ptr
  `0x552318fde0`, resolution exact (tags ped 0x02 / veh 0x03);
  main base `0x4f78805000`, attempt 1, quorum5, fingerprints
  byte-exact, `host_would_match=yes`.
- All five states `done=yes`, each 49/49 pointer rows, 15
  targets, 0 skipped, 18 files. Timers (game ms): off1 40757,
  lights1 43972, lights2 46655, siren1 49829, off2 53022.
- **Drive engagement — every state engaged as driven:**

  | state   | siren_obs | audio_obs | engaged |
  |---------|-----------|-----------|---------|
  | off1    | 0         | 0         | yes     |
  | lights1 | 1         | 0         | yes     |
  | lights2 | 1         | 0         | yes     |
  | siren1  | 1         | 1         | yes     |
  | off2    | 0         | 0         | yes     |

  The MUTED lights-only states engaged as (1,0) —
  `SET_VEHICLE_HAS_MUTED_SIRENS` takes effect on this port. The
  on-trio fallback reading is NOT needed; the four §5 diffs have
  exactly their designed semantics. The audio flags word
  (`CVehicle+0x860` → `+0xa0`) read `0x220087620001` in all five
  states (the mute does not live in that word).

### Pointer stability

Every level-1 pointer in the vehicle body is **identical across
all five states** — no settings-pointer swap happens at level 1
when the siren turns on. The single exception is `veh+0x08`,
whose target changes every snapshot (a per-frame rebuilt object;
its tgt-0008 windows are therefore not cross-comparable and are
excluded from all content diffs below).

### The four diffs

**off1↔lights1 (pure visual footprint).** The vehicle body
changes by 20 bytes, of which exactly one word is siren state:
**`veh+0x84c`: `0x00000000 → 0x00104000`** (bits 12 and 20).
Everything else in veh is identified noise (the +0x08 churn
pointer, frame counters at +0x2a4/+0x99c advancing +99/+83/+98
per interval ≈ 31 fps, audio-position words at +0x8c8..). In the
audio entity, the footprint is the game-time stamp
(timer−33 ms) written at 12 offsets, position floats, and the
trigger-flag byte **`aud+0xdd3`: 0x8a → 0xca** (bit 6,
"siren system active" — set in every on-state, muted or not).
In tgt-0048 (below), the ONLY change outside the sequencer
block is the +0x18 timestamp qword.

**lights1↔lights2 (churn pair).** The money diff — see the
block decode below. Outside it: veh churns 21 bytes (same noise
set, plus a lone byte at +0xad4 flipping 0→1 — parity-shaped,
unassigned); aud churns only its time stamps and two
cumulative counters (+0xcdc, +0xd10 — audio bookkeeping that
also keeps accumulating into off2, i.e. totals, not state).
Physics/bone targets (tgt-0030, tgt-0050, tgt-0ae0, tgt-0af8),
the driver ped (tgt-0b58) and tgt-0010 churn as background.
**tgt-01d0 is identified and dismissed**: its +0x280/+0x380
regions hold the probe's own feed text ("ONLY - probe is
driving, hands off") — a UI string buffer, not vehicle state.
tgt-0020 (model info), tgt-0040, tgt-0828 (vehicle info) are
byte-identical in every state.

**lights2↔siren1 (pure audio delta).** Only the mute flipped,
and the data proves the separation worked: **`veh+0x84c`:
`0x00104000 → 0x00004000`** — bit 20 clears, bit 12 stays.
Combined with the footprint: **veh+0x84c bit 12 (0x4000) =
siren engaged; bit 20 (0x100000) = siren muted.** In aud, the
siren voice wakes (+0x5e0 voice data appears, gain floats at
+0xb60.. settle to 1.0, +0xd70 0→1). In the sequencer block,
nothing changes except the beat clock advancing on schedule —
the mute flip does not disturb the visual state. (One tail word
of the block, +0x794, moves 4→12 on unmute; noted below.)

**off2↔off1 (baseline).** Clean. veh differs only in the noise
set (+0x84c is 0 in both); tgt-0048 differs in exactly 3 words
(the +0x18 timestamp qword and the +0x610 run constant — the
block's arrays are zeroed, its beat is back at the −1 sentinel,
its clock at 0.0). Nothing latches anywhere in the siren path.

### The sequencer block (tgt-0048 + 0x600, size 0x190)

The object at `veh+0x48` (vtable `main+0x2EB3500`; its
destructor is `FUN_7100d11158`) carries — embedded at +0x600,
or as a same-address neighbor allocation; the window cannot
distinguish, and it does not matter for addressing — a
0x190-byte block that is the port's SirenBuffer equivalent. It
**begins with a self-pointer** (+0x600 → itself), then
constants +0x604=0x190, +0x608=0xA0, +0x60C=0x08000001. On the
run-1 buffalo2 the same veh+0x48 object's +0x600 region is
uninitialized zeros — the block is populated for siren-equipped
vehicles. Layout (offsets from the block base B = tgt+0x48
object + 0x600; file offsets in tgt-0048 are B+0x600):

| B+off | file | field | evidence |
|-------|------|-------|----------|
| +0x14 | 0x614 | elapsed clock (f32, ms) | 0.0 off; 3182.0 / 5866.0 / 9040.0 — each ≈ (state timer − off1 timer) − 32..33 ms, i.e. ms since the siren-on drive |
| +0x18 | 0x618 | **BeatNumber** (s32) | −1 off (sentinel); 11 / 21 / 33 on. `beat = floor(clock × 220 / 60000)` fits all three snapshots exactly → **Bpm ≈ 220** |
| +0x54 | 0x654 | last-beat mask array A1, 20 × u32 | 6 live entries for setting 13; each = `1 << (31 − beat mod 32)`, all on the current beat |
| +0xA4 | 0x6a4 | last-beat time array T1, 20 × u32 | 6 live; uniform per snapshot; monotonic timestamp (unit unassigned, ≈1.01–1.04 per game-ms), 0 when off |
| +0xBC | 0x6bc | last-beat mask array A2, 20 × u32 | 14 live entries; two cohorts — current beat and beat−1 (the wig-wag split) |
| +0x10C | 0x70c | last-beat time array T2, 20 × u32 | 14 live; two time cohorts matching A2's beat cohorts (Δ263 units) |
| +0x164 | 0x764 | mask pair A3, 2 × u32 | headlight-sequencer pair shape (L/R) |
| +0x174 | 0x774 | time pair T3, 2 × u32 | matches A3 |
| +0x17C | 0x77c | 1.0f ×2 (constant) | unassigned |
| +0x184 | 0x784 | two f32 phase/fade values | 1.0 off; drift while on |
| +0x18C | 0x78c | 0x000FC000 (on states only) | constant per setting; unassigned |
| +0x190* | 0x790 | ≈0x2655 (on states only) | near-constant; unassigned (*at the block's edge) |
| +0x194* | 0x794 | 4 (lights) / 12 (full) / 0 (off) | the one tail word the unmute moves |

The one-hot identity is exact in all three on-states and both
cohorts (beat 11→bit 20, beat 21→bit 10, beat 33→bit 30, lag
cohort one beat behind). **Family split: A1 has 6 live lights,
A2 has 14, and 6+14 = 20** — every light of setting 13 belongs
to exactly one family (the rotator/flasher split of the PC
model, with per-light last-beat mask+time maintained by the
game). This block is live sequencer state, written by the game
every beat — not a diagnostic copy: it zeroes on off, holds a
−1 sentinel at rest, and its contents are a pure function of
(beat, per-light family) across independent snapshots.

### Recognition: the settings instance is NOT in the level-1 windows

The §2 scan was run over all 85 snapshot files (5 states × 17):
**zero occurrences** of any setting-13 color word (0xFF0A0A,
0xFF0300, 0x000AFF) as a masked u32 — in RGB form, in
byte-swapped BGR form, in contiguous runs, and in
EmergencyLight-strided progressions; and no CSirenSettings
header (Id=13 with count 20 at +0x48) anywhere. The sequence
words (FlashSeq/RotationSeq patterns) likewise appear nowhere
in the windows: the block above holds only *derived* state
(beat, last-beat), never the patterns themselves.

So the settings instance hangs at level ≥2. The chain is named
up to the unresolved hop: `CVehicle+0x48` → the component
object → its outbound heap pointers, of which the off1 values
are: +0x20 → 0x553b72e090, +0x30 → 0x553b8e2890, +0x470/+0x598/
+0x7F0 → 0x5519ecdb78, +0x478/+0x4F8/+0x7F8 → 0x5539cf63a0,
+0x570 → 0x553b8dc080, +0x578 → 0x553b8e27e0, +0x5A0/+0x5C0/
+0x5E8 → 0x553b89e940, +0x5D0 → 0x5588413800. One of these (or
an object beyond the 0x800 window of the component itself) is
or holds the settings binding. The block contains no settings
pointer (its only pointer is the self-pointer at +0x00), so the
PC-style settings-pointer swap, if it exists on this port,
lives in the component body or the level-2 objects — not in
the SirenBuffer equivalent.

### Consumer check (§5 step 5): attempted, not isolated

The component's vtable (`main+0x2EB3500`) yields ctor/dtor
grade methods only (dtor `FUN_7100d11158`); the block is
embedded, so its consumer almost certainly receives the block
(or component) pointer and works at small offsets (+0x14,
+0x18, +0x54…) that collide across the 37,607-function
decompilation — the §3.3 problem persists even with exact
offsets, and the two highest-scoring multi-offset functions
inspected by hand were false leads (a 0x50-stride array reset;
a network serializer). The consumer is therefore NOT shown
this round. What the diff proves without it: the block is the
game's own live state (above), and the renderer-side inputs
that remain unlocated are the sequence words themselves —
which is criterion 2's gap, not a separate mystery.

### §6 gate evaluation (run 3)

1. **Block offset, stable across states — MET.** `veh+0x48` →
   component (pointer stable in all five states) → sequencer
   block at +0x600, size 0x190, layout decoded above including
   BeatNumber and the per-light last-beat arrays. (The
   settings-pointer variant of this criterion is subsumed by
   criterion 2's open hop.)
2. **Settings instance recognized byte-exactly — NOT MET.**
   Zero color/header hits in all level-1 windows (RGB, BGR,
   contiguous, strided). Chain named to the component; the
   final hop is level ≥2.
3. **Consumer shown reading the sequence words / settings
   pointer — NOT MET.** The words and pointer are unlocated
   (criterion 2), and the block's own consumer could not be
   isolated from offset collisions in the decompilation.
4. **Exact per-step write stated — NOT MET.** The beat clock
   fields are known, but writing them would not change
   patterns: the pattern source (sequence words / settings
   binding) is the unlocated piece. No honest write contract
   exists yet.

**Gate: 1 of 4. Phase 2 does not start.**

**Smallest next experiment (one hardware run, probe v4):**
identical self-driving v3 protocol and state machine; change
ONLY the snapshot set —
(a) extend the tgt-0048 window from 0x800 to 0x2000 (the
settings copy may sit past +0x800 in the same object);
(b) add level-2 targets: the distinct objects referenced by
the component's outbound pointers (+0x20, +0x30, +0x470,
+0x478, +0x570, +0x578, +0x5A0, +0x5D0), first 0x800 each.
Then re-run the §2 fingerprint scan (colors RGB/BGR,
contiguous + strided, CSirenSettings header) over the new
windows. A hit names the settings instance and its chain
(criteria 2, and 4 by construction); a clean miss over level 2
as well would redirect the hunt to the settings being reached
from the model-info side (tgt-0020's chain) instead.

## 5d. Probe v4 — the level-2 hunt (built 2026-10-18, awaiting run 4)

v4 executes the §5c next experiment exactly as specified. It is
a fork of v3 (`routeb-diff/src4/`, `build-v4.sh`,
`build4/routeb_diff_v4.nro`) with **only the snapshot set
changed** — the self-driving state machine, the PollEngaged
honesty machinery, the per-state engaged verdict lines, the
model table, the logging format, and the memory-read-only
discipline are v3's, byte-identical outside the snapshot engine
and the version strings (probe id `diff4`).

**Spec.**

- **(a) Component window 0x800 → 0x2000.** The `veh+0x48`
  component is captured over 0x2000 bytes into the SAME file
  name as before (`tgt-<state>-0048.bin`; the big window
  replaces the 0x800 one, it is not an extra file). A settings
  copy past +0x800 inside the same object is covered, and the
  sequencer block at +0x600 remains fully inside. The per-state
  idx and snap log record `component_ptr` / `component_window`
  so the wider capture is visible in the data.
- **(b) Level-2 targets.** At snapshot time the probe reads the
  component's outbound pointers at **+0x20, +0x30, +0x470,
  +0x478, +0x570, +0x578, +0x5A0, +0x5D0** (out of the captured
  0x2000 window), svcQueryMemory-validates each exactly like a
  level-1 row (readable, outside the main image), dedupes by
  address, and snapshots the first 0x800 of each distinct
  target, **cap 12**. Files are named
  `tgt2-<state>-<compOff>-<n>.bin` (compOff = the FIRST
  component offset that referenced the target, n = level-2
  index); the idx carries one `tgt2` line per capture with the
  full `from=` list of component offsets that pointed at it,
  plus `t2head` rows mirroring `thead`. A component pointer
  that aliases an already-captured level-1 object is not
  re-saved — the idx carries a `tgt2dup` line naming the
  level-1 file instead, so the whole chain is readable from
  the idx alone. The snap log gains `targets2` / `skipped2`
  per state.
- Everything else is v3: same five driven states (baseline
  off → off1 → muted lights → lights1/lights2 → unmuted →
  siren1 → cleanup → off2), same level-1 coverage (veh
  [0,0x1200), aud [0,0xE00), ≤24 targets × 0x800).
- Size discipline: the largest single file is the component's
  0x2000 = 8 KiB, far under the 64 KiB scriptSaveFile cap;
  expected run total ≈ 120 files / ~430 KB (run 3 was 93 /
  ~250 KB). Run-3 pre-read: the eight offsets held eight
  DISTINCT targets in off1 (0x553b72e090, 0x553b8e2890,
  0x5519ecdb78, 0x5539cf63a0, 0x553b8dc080, 0x553b8e27e0,
  0x553b89e940, 0x5588413800), so a Stanier run should yield
  the full eight level-2 captures per state.

**Decision tree (offline scan, §2 rules, over the new windows).**

- **Fingerprint HIT at level 2** — any of: a setting-13 color
  word (0xFF0A0A / 0xFF0300 / 0x000AFF) as a masked u32, RGB or
  byte-swapped BGR, in a contiguous run or in an
  EmergencyLight-strided progression (color slot +0x38 on the
  0x48 stride), or a CSirenSettings header (Id=13 at +0x00,
  count 20 at +0x48) — in any `tgt2-*` file, or in the extended
  component window past +0x800. → **§6 criterion 2 closes**
  (settings instance recognized byte-exactly, chain named:
  CVehicle+0x48 → component → component+0xNN → instance), and
  **criterion 4 closes by construction**: the Phase 2 write
  contract is stated against that instance — write/replace the
  sequence words (FlashSeq/RotationSeq) and colors in the
  instance the chain binds, at the cadence the §5c beat clock
  implies; criterion 3's consumer check then has a concrete
  address to verify against the decompilation. Phase 2 can be
  proposed on that evidence.
- **Clean level-2 MISS** — no color word and no header in any
  level-2 window or the extended component window, in any
  state. → The settings instance is NOT reached from the
  component at all, and the hunt redirects to the **model-info
  chain**: `tgt-0020` (veh+0x20, the CModelInfo — byte-identical
  across all states in run 3) and the veh+0x828 object (§5c's
  "vehicle info"), whose outbound pointers a probe v5 would
  follow the same way. The standing alternative that outcome
  would support: the settings binding is per-MODEL, not
  per-vehicle (a shared instance keyed off model info, or
  reached from the carcols data side), so no pointer chain
  starting at the vehicle body ever lands on it.

**Run script (v4).** Same as v3: stock v1.1, install **only**
`routeb_diff_v4.nro` among the routeb probes (remove the v1,
v2 and v3 NROs; lspdnx may stay), marked **Stanier**, driver's
seat, engine on, **hands off** until **"SNAP COMPLETE"**, then
send back the whole `routeb-diff-*` set from
`switch/gtav-scripthook/settings/`.

## 5e. Diff run 4 (2026-10-18) — SNAP_COMPLETE; sequencer decode reproduces exactly, settings instance is a clean level-2 MISS

Run 4 executed the §5d v4 protocol end-to-end on a marked
Stanier. All 113 files were fetched from StarkillerVv's Drive
share into `routeb-diff/run4/` (embeddedfolderview listing;
the plain folder page again truncated at 50 rows) and analyzed
offline. **Verdict: `SNAP_COMPLETE`** — and the level-2 hunt
came back **clean**: the settings instance is not reached from
the vehicle component at all. The §5d decision tree's second
branch is the outcome; the hunt redirects to the model-info
chain (§5e gate evaluation, bottom).

### Run integrity (verbatim from verdict + snap log)

- `model_hash=0x79fbb0c5`, `model_name=police`,
  `model_emergency=yes`; vehicle guid `0xa303`, ptr
  `0x5b09585740`, resolution exact (tags ped 0x02 / veh 0x03);
  main base `0x4de8605000`, attempt 1, quorum5, fingerprints
  byte-exact, `host_would_match=yes`.
- All five states `done=yes`, each 49/49 pointer rows, 15
  level-1 targets, 0 skipped, **component window 0x2000**,
  22 files per state. Timers (game ms): off1 32117,
  lights1 35313, lights2 38011, siren1 41239, off2 44429.
- **Level-2 captures: 4 distinct targets per state,
  `targets2=4 skipped2=0` in every state** — from component
  offsets **+0x20, +0x30, +0x570, +0x578** (see "the chain
  narrows" below for the other four offsets). Audio flags word
  read `0x220087620001` in all five states, as in run 3.
- **Drive engagement — every state engaged as driven,
  identical to run 3:**

  | state   | siren_obs | audio_obs | engaged |
  |---------|-----------|-----------|---------|
  | off1    | 0         | 0         | yes     |
  | lights1 | 1         | 0         | yes     |
  | lights2 | 1         | 0         | yes     |
  | siren1  | 1         | 1         | yes     |
  | off2    | 0         | 0         | yes     |

  The MUTED lights-only states engaged as (1,0) again —
  `SET_VEHICLE_HAS_MUTED_SIRENS` behavior is reproducible,
  not a one-boot accident.

### Sequencer confirmation — run 3's decode reproduces, at a shifted base

**`veh+0x84c`** reads exactly as decoded in §5c, all five
states: off1 `0x00000000`, lights1/lights2 `0x00104000`,
siren1 `0x00004000`, off2 `0x00000000` (bit 12 = engaged,
bit 20 = muted). The component pointer `veh+0x48`
(`0x5b21d01650`) and the audio pointer `veh+0x860` are
stable across all states.

**The sequencer block is at component +0x5A0 in this boot —
not +0x600 as in run 3.** It is identified beyond doubt by
its self-describing header (self-pointer at +0x00 =
component+0x5A0 = `0x5b21d01bf0`, size word 0x190 at +0x04,
`0x08000001` at +0x0C — identical in all five states) and by
the full decode reproducing **exactly**:

- Elapsed clock (f32, +0x14): 0.0 off; **3163.0 / 5861.0 /
  9089.0** ms on (run 3: 3182 / 5866 / 9040 — the driven
  protocol is deterministic to ~30 ms across boots).
- **BeatNumber (+0x18): −1 off (sentinel); 11 / 21 / 33 on.**
  `floor(clock × 220 / 60000)` fits all three exactly —
  **Bpm ≈ 220 confirmed a second time**, now 6-for-6
  on-snapshots across two independent boots.
- Mask array A1 (+0x54): **6 live**, slots 0–5, every entry
  the current beat's one-hot `1 << (31 − beat mod 32)`.
- Mask array A2 (+0xBC): **14 live**, slots 0–13, split
  7 current-beat + 7 previous-beat (the wig-wag cohorts) —
  same one-hot identity in both cohorts.
- Headlight pair A3 (+0x164): both entries one-hot, current
  and lag beat respectively. Tail words reproduce: +0x18C =
  `0x000FC000` on, +0x190 ≈ 0x2655 on, **+0x194 = 4 (lights)
  / 12 (full) / 0 (off)** — the unmute word again.
- off1/off2: arrays zeroed, beat back at −1, clock 0.0.
  Nothing latches; baseline clean a second time.

Two honest amendments to §5c's picture:

1. **The block's offset inside the component window is
   boot-dependent** (+0x600 run 3, +0x5A0 run 4). Combined
   with the next point, the block behaves as a separate
   allocation adjacent to the component, not a fixed-offset
   embedded field. What IS stable: it sits inside the
   component's first 0x800 in both boots, and its header is
   self-locating (self-pointer + 0x190 + `0x08000001` + the
   −1 beat sentinel at rest). Any future write/read of the
   block must DISCOVER the offset by that header, never
   hardcode it.
2. **Nothing points at the block.** A search for the
   block's absolute address over every same-state file
   (veh body, component window, audio entity, all level-1
   and level-2 targets — both runs) finds **zero
   references**. The game reaches the block through a path
   outside every captured window (a registry/list anchored
   elsewhere, or a computed address). One unassigned header
   word also varies between boots (+0x08: 0xA0 in run 3,
   0x180 in run 4); the identifying fields do not.

### The chain narrows: only four of the eight component hops are stable

Run 4's component holds pointers at only four of the eight
§5d offsets, identical in all five states: +0x20 →
`0x5b21bc1db0`, +0x30 → `0x5b21d01a80`, +0x570 →
`0x3771410430`, +0x578 → `0x3771410790` — these are the four
level-2 captures. The other four run-3 hops do not exist in
this boot: +0x470/+0x478 hold a float pair (`0x3e99999a` =
0.3f), +0x5A0 is the sequencer block's own header field,
+0x5D0 is null. The pointers §5c read at those offsets in
run 3 were boot-variable window content (neighbor
allocation data), not component fields. The component's
reliable outbound chain is exactly the four followed hops.

What the four level-2 objects are (off1 windows; none is
siren data):

- **comp+0x20 and comp+0x30** — a matched pair sharing
  vtable `main+0x2ED37E8`, float-parameter tables with
  small id words (`0x8c6`, `0x797` in their heads). They
  churn slightly between states (a handful of counter/
  timestamp words; the +0x30 object has a ~51-word region
  at +0x184 that updates per snapshot) — live parameter
  objects, not static config.
- **comp+0x570 and comp+0x578** — a matched pair sharing
  vtable `main+0x32E5C0`, in a small `0x30000` region at
  `0x3771410430`/`0x3771410790`, **byte-identical across
  all five states**. Static structures — but with no
  color, sequence, or header content (below).

### Recognition: clean level-2 MISS

The §2 scan was run over **all 106 binary files** of run 4
(every state: veh, aud, 15 level-1 targets, the component
at its full 0x2000, 4 level-2 targets):

- **Zero** occurrences of any setting-13 color word
  (0xFF0A0A, 0xFF0300, 0x000AFF) as a masked u32 — RGB
  orientation, byte-swapped BGR orientation, contiguous
  runs (longest match: none, not even a single word), and
  EmergencyLight-strided progressions (stride 0x48, color
  slot +0x38, longest prefix 0).
- **No** CSirenSettings header (Id 13 at +0x00 with light
  count 20 at +0x48) anywhere.
- A supplementary float-representation scan (normalized
  RGB triples matching the three colors) found only two
  constant-across-all-states coincidences — an audio
  parameter triple in `aud+0x9f4` and a ped direction
  vector in tgt-0b58 — neither state-dependent, neither a
  color. Dismissed with evidence.

Combined with run 3, that is **zero color words in 191
snapshot files across two boots and two levels of the
vehicle's pointer graph**. The settings instance is not
"deeper in the component" — it is not in the vehicle's
graph at all, at any depth reached. Per §1's model this is
consistent with what a `CSirenSettings` IS: **shared,
read-only, per-model config** (one instance serves every
Stanier). The per-vehicle side holds only what run 3/4
found: derived sequencer state (the block) and the state
word (`veh+0x84c`). The binding to the shared instance
plausibly runs through the model side — `veh+0x20` (the
CModelInfo, tgt-0020: byte-identical across states in both
runs, model hash at its +0x18) or the veh+0x828 object
(tgt-0828) — or through a global carcols table that no
vehicle-anchored chain touches.

### Consumer check: not attemptable this round

Criterion 3 needs an instance address to verify against
the decompilation; there is none. The block's own consumer
remains unisolated for the §5c reason (small-offset
collisions across 37,607 functions), unchanged.

### §6 gate evaluation (run 4)

1. **Block locatable, stable across states — MET, as
   amended.** The decoded block reproduced byte-for-byte
   in meaning across two boots and all five states per
   boot (BPM fit 6/6, one-hot identity in all arrays and
   cohorts, tail words identical). The amendment: the
   within-window offset is boot-dependent (+0x600 → +0x5A0)
   and no captured pointer references the block, so the
   proven locator is the block's self-describing header
   inside the `veh+0x48` component window — a discovery
   procedure, not a fixed CVehicle-relative offset.
2. **Settings instance recognized byte-exactly — NOT
   MET.** Clean miss at level 2 as well as level 1 (zero
   hits, all §2 forms, plus float form). The component
   chain is exhausted: 4 stable hops followed and clean,
   4 run-3 hops proven boot-variable.
3. **Consumer shown reading the sequence words / settings
   pointer — NOT MET.** Unattemptable without the
   instance; block consumer still not isolable.
4. **Exact per-step write stated — NOT MET.** The pattern
   source remains unlocated; the known block is output
   state only, and writing it changes no pattern (§5c).

**Gate: 1 of 4 (criterion 1 as amended). Phase 2 does not
start.**

**Smallest next experiment (one hardware run, probe v5 —
spec only, not built):** identical self-driving protocol
and state machine; change ONLY the snapshot set —
(a) keep v4's set intact (component 0x2000 + its 4 level-2
hops; the sequencer confirmation needs no new coverage);
(b) add **model-chain level-2 targets**: the distinct
heap objects referenced by the tgt-0020 (model info)
window and the tgt-0828 (vehicle info) window, validated
and deduped exactly like v4's level-2 pass, cap 16,
0x800 each. Run 4's off1 windows name the candidate hops:
tgt-0020 holds heap pointers at +0x058, +0x070, +0x078,
+0x0B0, +0x0B8, +0x140, +0x2B0, +0x2C0, +0x2D0, +0x300,
+0x330, +0x440, +0x4F8, +0x500, +0x510, +0x518, +0x520,
+0x5F8, +0x610, +0x618, +0x650 (22 slots, several likely
aliases); tgt-0828 at +0x150, +0x158, +0x7B0, +0x7B8.
Then re-run the §2 scan over the new windows. Settings
data is static, so recognition in any single state plus
byte-identity across states is the proof standard. A hit
names the instance and its model-side chain (criteria 2,
and 4 by construction, as in §5d's tree); a clean miss
there too would leave only the global-carcols-table
theory — reached from no vehicle pointer at all — and
Phase 1 would need a different instrument (a targeted
scan of the game's data regions for the §2 fingerprint,
using the probe's proven process-map walk) rather than
another pointer-follow probe.

## 5f. Probe v5 — the model-chain hop (built 2026-10-18; run 5 analyzed in §5g)

v5 executes the §5e next experiment exactly as specified. It
is a fork of v4 (`routeb-diff/src5/`, `build-v5.sh`,
`build5/routeb_diff_v5.nro` — **77,824 B, SHA256
`773a1add0cf4c7e7554436700a1d626b31dec56b6b259c96462d3c03320ee253`,
ModuleId `91e648ab1a932ab38b26c96e3ec18317688d2811`**;
fingerprint audit 5/5, post-checks PASS) with **only the
snapshot set changed** — the self-driving state machine, the
PollEngaged honesty machinery, the per-state engaged verdict
lines, the model table, the logging format, and the
memory-read-only discipline are v4's (the src4→src5 diff is
confined to the snapshot engine, its idx/snap-log writers,
and the version strings, probe id `diff5`). v1–v4 NROs are
untouched (hashes re-verified after the build).

**Spec.**

- **v4's set is intact**: veh [0,0x1200), aud [0,0xE00),
  ≤24 level-1 targets × 0x800, the veh+0x48 component over
  its 0x2000 window, and its level-2 follow (cap 12).
- **Model-chain level-2 targets (level 3 of the chain,
  `tgt3-` files).** At snapshot time the probe reads
  pointers out of the CAPTURED level-1 windows — the bytes
  as saved, stashed during the level-1 pass, never a
  re-read — so the follow set is provably what the model
  objects referenced at snapshot time:
  - from **tgt-0020** (veh+0x20, the CModelInfo): the 21
    pointer slots run 4's windows hold — +0x058, +0x070,
    +0x078, +0x0B0, +0x0B8, +0x140, +0x2B0, +0x2C0, +0x2D0,
    +0x300, +0x330, +0x440, +0x4F8, +0x500, +0x510, +0x518,
    +0x520, +0x5F8, +0x610, +0x618, +0x650. (Verified
    offline against run 4's off1 AND lights1 windows before
    the build: the slot set is identical in both, all 21
    holding heap pointers. §5e's "(22 slots)" counts one
    too many — the windows hold 21, and the built table is
    those 21. The pointer-shaped qword at tgt-0020+0x698,
    0x22074b0200, is IDENTICAL in both states and equals
    the audio entity's flags word, not an address — data,
    not a pointer; deliberately not followed.)
  - from **tgt-0828** (veh+0x828): +0x150, +0x158, +0x7B0,
    +0x7B8 (exactly the heap pointers that window holds).
- Validation and dedupe are v4's level-2 mechanics exactly
  (svcQueryMemory: readable, outside the main image),
  extended across BOTH new sources and the existing target
  sets: a follow that aliases a captured level-1 or level-2
  object is not re-saved — the idx carries a `tgt3dup` line
  naming the source window + offset and the existing file.
  **Cap 16 NEW targets per state**, first 0x800 each, saved
  as `tgt3-<state>-<srcwin>-<off>-<n>.bin` (srcwin = 0020
  or 0828, the source window of the FIRST reference); the
  idx carries one `tgt3` line per capture with the full
  `from=` list (every `srcwin:+off` reference), plus
  `t3head` rows mirroring `thead`. The snap log gains
  `targets3` / `skipped3` per state. Run 4's windows hold
  25 model-chain references per state (21 + 4) collapsing
  to at most ~25 distinct targets before cross-set dedupe,
  so the cap can bind; worst-case run total ≈ 190 files /
  ~690 KB, each file far under the 64 KiB scriptSaveFile
  cap.

**Decision tree (offline scan, §2 rules, over the new
windows).**

- **Fingerprint HIT in the model chain** — any §2 form
  (setting-13 color word contiguous or EmergencyLight-
  strided, RGB or BGR, or a CSirenSettings header) in any
  `tgt3-*` file, in any state (settings data is static:
  recognition in one state plus byte-identity across
  states is the proof standard). → **§6 criterion 2
  closes** (settings instance recognized byte-exactly,
  chain named: CVehicle → +0x20 CModelInfo or +0x828 →
  model object +slot → instance) and **criterion 4 closes
  by construction**, as in §5d's tree: the Phase 2 write
  contract is stated against that instance — write/replace
  the sequence words (FlashSeq/RotationSeq) and colors in
  the instance the chain binds, at the cadence the §5c/§5e
  beat clock implies; criterion 3's consumer check then
  has a concrete address to verify against the
  decompilation. Phase 2 can be proposed on that evidence.
- **Clean model-chain MISS** — no color word and no header
  in any tgt3 window, in any state. → Pointer-following is
  EXHAUSTED: the settings instance is reached from neither
  the vehicle's component chain (levels 1–2, runs 3–4) nor
  its model-side chain (level 3, this run). What remains is
  the **global-carcols-table theory**: the settings live in
  a static/global table (the in-memory form of the decoded
  `carcols.nmt` data) that no vehicle-anchored pointer
  references, with the per-model binding done by INDEX
  (the sirenSettings id) rather than by pointer. That
  theory's instrument is not another follow probe but a
  **process-map fingerprint scan**: a probe variant that
  reuses the proven svc 0x6 map walk and fingerprint
  machinery to scan the game's readable data regions
  (outside the main image, the heap ranges the walks
  already enumerate) for the §2 fingerprint — the 20
  setting-13 color words in order, or the CSirenSettings
  header pattern (Id 13 / count 20) repeated across the
  14-setting table — reporting candidate ADDRESSES (region
  base + offset) rather than snapshots; a hit is then
  confirmed by the table's other settings' color words
  sitting at the same stride, and the write contract is
  stated against the table base once the binding index
  (per §1, the model's sirenSettings id) is cross-checked
  against two models' instances. (Sketch only — not built;
  it is a different instrument class and gets its own spec
  if run 5 comes back clean.)

**Run script (v5).** Same as v3/v4: stock v1.1, install
**only** `routeb_diff_v5.nro` among the routeb probes
(remove the v1, v2, v3 and v4 NROs; lspdnx may stay),
marked **Stanier**, driver's seat, engine on, **hands off**
until **"SNAP COMPLETE"**, then send back the whole
`routeb-diff-*` set from `switch/gtav-scripthook/settings/`.

## 5g. Diff run 5 (2026-10-18) — SNAP_COMPLETE; the sequencer locator is refined to the comp+0x30 host chain, the settings instance is a clean level-3 MISS; pointer-following is exhausted, the process-map scan is specced

Run 5 landed via Google Drive (183 files: the 178 routeb
files plus 5 `lspdnx-*` files from the same settings folder,
not probe output and not analyzed). The routeb set is
complete: 171 binaries (34/state + `initialized`) + 5 idx +
snap + verdict, sizes exact, no HTML error pages.

### Run integrity (verbatim from verdict + snap log)

- `verdict=SNAP_COMPLETE`, probe `diff5`; base found attempt
  1, quorum5 (all five fingerprints byte-exact,
  host_would_match=yes); main_base=0x2b15c05000.
- Pool resolution exact for ped + vehicle; tags 0x02/0x02;
  descriptor stable (fields_changed=no).
- Model: `police` (0x79fbb0c5), model_emergency=yes.
- **All five states completed and every drive engaged**,
  observed readings verbatim:

  | state | siren_obs | audio_obs | engaged |
  |---|---|---|---|
  | off1 | 0 | 0 | yes |
  | lights1 | 1 | **0** | yes |
  | lights2 | 1 | **0** | yes |
  | siren1 | 1 | 1 | yes |
  | off2 | 0 | 0 | yes |

  The muted lights-only states engaged as (1,0) a **third
  consecutive boot** — the v3 protocol is now routine.
- Per state: rows 48/48, level-1 targets 14 (skipped 0),
  component level-2 targets 2 (skipped2 0), **tgt3 16
  captured, skipped3 4**, component window 0x2000, 35
  files/state. State timers: 14254 / 17504 / 20193 / 23381 /
  26570 ms.
- Audio flags word: 0x220007620001 at off1,
  0x220087620001 in the other four states (runs 3–4 read
  0x220087620001 throughout; the off1 difference is one bit
  at baseline-snapshot time, unassigned — the mute still
  never moves this word).

**tgt3 accounting (the §5f caveat made concrete).** All 16
tgt3 captures per state come from **tgt-0020**, in
slot-table order: +0x058, +0x070, +0x078, +0x0B0, +0x0B8,
+0x2B0, +0x2C0, +0x2D0, +0x300, +0x330, +0x440, +0x4F8,
+0x500, +0x510, +0x518, +0x520. The cap of 16 bound there:
the remaining four 0020 slots (+0x5F8, +0x610, +0x618,
+0x650) are the skipped3=4, and **tgt-0828's four slots were
never attempted** — no tgt3 lines, no tgt3dup lines, in any
state. Their off1 values (identical in all five states) are
+0x150 → 0x2b4e11db60, +0x158 → 0x2b4e606ee0,
+0x7B0 → 0x2b4e11db90, +0x7B8 → 0x2b4e606f00; none of the
four was captured under any other name. The miss below is
therefore scoped: complete over everything captured, with
**9 of the 25 model-chain references (the 0020 tail four +
0828's four) uncaptured** because the probe consumed its
cap on the 0020 table first. §5f's own warning ("the cap
can bind") is what happened.

### Sequencer re-confirmation (third boot) — and a locator correction

- **veh+0x84c**: 0 → 0x00104000 (lights1, lights2) →
  0x00004000 (siren1) → 0. Bit 12 engaged / bit 20 muted,
  third confirmation.
- **The block is NOT in the component window this boot.**
  No beat signature exists anywhere in tgt-0048. The block
  sits in **tgt2-0030-1** — the component's level-2 target
  from **comp+0x30** — at **host+0x170**. The chain pointer
  is stable: comp+0x30 = 0x2b50cc7760 in all five states
  (host vtable main+0x2ED37E8, the same vtable as the
  comp+0x20 sibling); block absolute address 0x2b50cc78d0.
- This **corrects the §5c/§5e framing** ("block in the
  component at a boot-varying offset"). The stable anatomy,
  proven byte-exact in runs 4–5, is: `veh+0x48` → component
  → `*(comp+0x30)` → host → **block at host+0x170**. Run 4
  reconciles exactly: its host sat at comp+0x430 (allocated
  inside the component window's span), so host+0x170 =
  comp+0x5A0 — the run-4 "in-window" sighting and the
  tgt2-0030-1 sighting are the same bytes (the beat
  signature is present in run 4's tgt2-0030-1 at 0x188 as
  well). Run 3's host was never captured (v3 had no
  level-2 pass), but its in-window block at comp+0x600 is
  header-identical (below), i.e. the same block seen
  through the window with the host in-span or the block
  embedded in the component's own allocation that boot —
  run 3's data cannot distinguish, and no longer needs to.
- **Header format settled** (identical in all three
  boots): +0x00 u32 = low 32 bits of the block's own
  address (self), +0x04 u32 = **0x190**, +0x08 u32 = 0xA0
  (run 3) / 0x180 (runs 4–5), +0x0C u32 = **0x08000001**,
  +0x10 unassigned, boot-varying (0x8ca0 this run, 0xb047
  at off2). The earlier "self-pointer" reading was this
  field pair seen as one qword. The engine locator is
  therefore: follow the chain, then **verify the header**
  (self addr-low + 0x190 + 0x08000001). A
  header-pattern scan over all 171 run-5 binaries finds
  exactly **one** 0x190 block instance — this one, in all
  five states. (The comp+0x20 sibling host carries a
  distinct **0x100-byte** block of the same header family
  at its own +0x170 — same +0x08/+0x0C shape, size 0x100,
  no beat fields; not the sequencer, unassigned.)
- **Decode, third boot**: clocks 3216.0 / 5907.0 / 9092.0
  (= Δtimer −34/−32/−35 ms, the usual offset); beats
  **11 / 21 / 33**; `floor(clock × 220 / 60000)` fits all
  three exactly — **BPM ≈ 220 is now 9-for-9 across three
  boots**. A1: 6 live (slots 0–5), every entry
  one-hot(beat) in all on-states. A2: 14 live (slots
  0–13), 7 current-beat + 7 lag-beat, zero others. A3 =
  [one-hot(beat), one-hot(beat−1)]. Tail +0x18C =
  0x000FC000 in on-states, +0x190 ≈ 0x2655 on / 0 off —
  both as before. Two honest variances in unassigned
  fields: tail +0x194 reads **4 in all three on-states**
  this run (runs 3–4 read 12 at full siren), and T1 holds
  **20 nonzero entries** in on-states in all three runs
  (slots 0–5 share the current cohort timestamp; §5c's
  "6 live" was the current-cohort count, corrected here).
  Neither word is load-bearing for the decode. Off states:
  clock 0.0, beat −1, all arrays empty, tails 0 — the
  block zeroes and sentinels exactly as decoded.

### Recognition: clean level-3 MISS

The §2 scan was run over **all 171 run-5 binaries**, for
**all nine unique fleet settings** (ids 1, 2, 4, 5, 6, 7,
8, 12, 13), in every form: contiguous masked-u32 runs,
EmergencyLight-strided (0x48 stride, color at +0x38, all
phases), RGB and byte-swapped BGR, plus the CSirenSettings
header form (u32 Id ∈ fleet ids with u16 count 20 at
+0x48) for every id.

- **Zero setting-13 color words anywhere** — 0xFF0A0A,
  0xFF0300, 0x000AFF are entirely absent from the run, as
  in runs 3–4.
- **Best contiguous prefix: 0. Best strided prefix: 0.**
  Not even a two-word in-order run of any fleet setting
  exists in any captured window, in any form.
- **Zero CSirenSettings header candidates** for any id.
- The single distinctive-word occurrence in the whole run:
  0x007FFF ×2 in each state's tgt3-0020-0078-2 — an
  interior-name object (its head carries "lr_cs_di…"
  string fragments), state-invariant, unaccompanied by
  any setting-8 neighbour (0xFF1405 / 0x0011C9 / 0xFF1421
  / 0x2130FF) in any form → coincidence, dismissed.

Cumulative: **zero fingerprint hits in 362 snapshot
binaries across three boots, at chain levels 1, 2 and 3.**
The settings instance is not in the vehicle's component
chain, not in its model chain (over the 16/25 hops
captured), and not in the sequencer block's host. What the
three runs have established positively is the derived side
only: a per-vehicle sequencer that consumes patterns from
somewhere the pointer graph does not reach. Per §1's
model, the remaining explanation is the **global carcols
table**: shared per-model read-only config, bound by the
model's sirenSettings **index**, resident somewhere in the
process's data regions rather than in any vehicle's graph.

### §6 gate evaluation (run 5)

1. **Block locator — MET, strengthened.** The locator is
   now a chain + header verification (veh+0x48 →
   *(comp+0x30) → host+0x170, header self/0x190/
   0x08000001), reproduced across three boots with the
   decode exact (BPM 9/9, one-hot identity, family split
   6+14, off-state zeroing). The §5c "component + fixed
   offset" formulation is superseded.
2. **Settings instance recognized byte-exactly — NOT
   MET.** Clean level-3 miss (above), with the scoped
   coverage caveat: 9 of 25 model-chain hops uncaptured
   (cap). Pointer-following over the captured graph is
   exhausted — three boots, three levels, 362 files,
   zero hits — and the residual 9 hops are 0x800 windows
   of the same character as the 16 that were captured.
3. **Consumer shown reading the sequence words / settings
   — NOT MET.** Still unattemptable by the instance route
   (no address). The block's writer remains the offline
   target; it now has an exact handle (the comp+0x48 →
   +0x30 chain, host vtable main+0x2ED37E8, block field
   offsets), but that attempt has not been made.
4. **Exact per-step write stated — NOT MET.** The pattern
   source is still unlocated; writing the (now precisely
   located) derived block would change no pattern.

**Gate: 1 of 4. Phase 2 does not start.**

**Next experiment: probe v6 — the process-map fingerprint
scan** (spec below; design only, not built — it is a
different instrument class from the follow probes and gets
StarkillerVv's go before it is built). A v5b re-run to
cover the 9 residual hops was considered and rejected as
the inferior instrument: one more hardware run buys
9 × 0x800 more pointer-followed bytes, while v6 scans the
whole address space in a single pass and makes hop
coverage irrelevant.

### Probe v6 spec — process-map fingerprint scan (design only)

- **Identity/class.** A scanner, not a differ: fork of the
  probe line (`routeb-diff/src6/`, probe id `scan1`),
  strictly read-only, no state driving, no game-memory
  writes anywhere in the design. It runs in a normal
  session (StarkillerVv parked in the Stanier so setting
  13 is certainly resident) and answers one question:
  **where, in the whole process address space, do the
  decoded siren settings live?**
- **Machinery reused** (all hardware-proven): the svc 0x6
  stub + process-map walk and the audited fingerprint-led
  main-base location from the probe line; svcQueryMemory
  validation before reads; the pool-descriptor resolution
  (only to log the current vehicle's model + sirenSettings
  id in the report header — the scan does not depend on
  it); staged verdict files via scriptSaveFile overwritten
  as the scan progresses; unique non-zero ModuleId;
  build-time fingerprint audit.
- **Scan set.** Every region the walk enumerates with a
  readable permission bit, scanned in full — heap regions,
  data regions, and the main image region alike (if the
  table was loaded from carcols.nmt into a static pool it
  may sit in main's data span; the fingerprint plus
  multi-setting validation controls false positives).
  Excluded: perm-0/guard regions; the host/plugin images
  (the plugin loader's regions — their bases are known to
  the host environment; excluding them also removes any
  chance of the scanner matching its own signature data);
  and the scanner's own stack/heap scratch. As a second,
  independent guard against self-hits, the signature
  tables are stored XOR-masked in the NRO and unmasked
  into stack buffers only at scan time.
- **Method.** Regions in walk order; each read in 0x10000
  chunks with svcQueryMemory re-validated immediately
  before the chunk read (a region that shrinks or unmaps
  mid-scan is abandoned at that chunk and logged, never
  chased). Chunks overlap by 0x48×20 bytes so a strided
  array straddling a boundary cannot be missed. Work is
  sliced to the scheduler budget (yield via scriptWait
  between slices, as every plugin must). Three signature
  forms, for **all 14 settings decoded from carcols.nmt**
  (the nine fleet-unique tables among them):
  - **F1 — contiguous**: the setting's 20 color words as
    consecutive masked u32s (top byte wildcard), RGB and
    BGR byte orders.
  - **F2 — EmergencyLight-strided**: 20 entries at 0x48
    stride with the color word at entry+0x38, all four
    byte phases, RGB and BGR.
  - **F3 — CSirenSettings header**: u32 Id equal to a
    decoded setting id, u16 at +0x48 == 20, and the +0x40
    qword landing in a readable region.
- **Candidate handling.** On any hit: append to the
  staged verdict immediately (absolute address, walk
  index, region base/size/perm, form, setting id, phase),
  and capture the surrounding 0x2000 (candidate−0x800 …
  +0x1800, clamped to the region) via scriptSaveFile as
  `routeb-scan-cand-<n>.bin` for offline chain analysis.
  Cap 32 candidates (further hits counted, not captured).
  The verdict header records regions_scanned/total,
  bytes_scanned, and scan_complete=yes/no at every stage —
  **a partial scan is never reportable as a clean one.**
  Expected volume is the title's readable set (low
  single-digit GB); expected wall time is minutes, and
  the staged verdict makes an interrupted scan still
  return its partial results.
- **Confirmation standard (offline, on the returned
  candidates).** A hit is CONFIRMED when any of: (a) the
  same region shows ≥3 different settings' arrays at a
  constant stride (a table geometry); (b) an F3 header's
  +0x40 array decodes strided with colors matching that
  id's table (self-validating); (c) F1/F2 arrays for ≥3
  ids sit at offsets consistent with the carcols.nmt
  decode order. A lone single-setting hit stays a
  candidate. Confirmation also fixes the **runtime
  address strategy**: the Phase 2 plugin re-runs this
  scan at boot (or anchors on the containing region +
  recorded offset, if the region proves to be a stable
  allocation across boots — decided on two boots' data).
- **Binding cross-check (part of the experiment).** A
  second, identical scan with StarkillerVv parked in a
  vehicle of a *different* known setting (sheriff2 =
  setting 1, or firetruk = setting 7). The confirmed
  table geometry must be identical and the id→address
  mapping consistent with the decode order; this is what
  distinguishes "the table" from "a copy of one setting"
  and pins the per-model binding to the index.
- **Decision tree on v6's outcome.**
  - **Confirmed table** → criterion 2 closes (instance
    recognized byte-exactly; the address strategy is the
    scan itself). Criterion 4's contract can then be
    stated: the engine writes DLS-derived sequence/color
    words into the id's instance in the global table.
    One consequence must be weighed explicitly in the
    Phase 2 proposal: a shared table means an edit
    applies to *every* vehicle using that setting (on
    PC, DLS holds a per-vehicle copy via
    ApplySirenSettingsToEmergencyLighting; whether this
    port's sequencer reads the table live per beat or
    copies it per vehicle is exactly what criterion 3
    must then settle, with the table's address family
    and the block-writer chain as its two handles).
  - **Complete scan, no confirmed hit** → the settings
    are not resident as plain data anywhere in the
    address space (transformed storage, or re-decoded
    from carcols.nmt pages on demand). Phase 1 then
    redirects to the consumer-first route: locate the
    block's writer in the decompilation via the chain
    handle (veh+0x48 → +0x30 → host+0x170 field offsets,
    host vtable main+0x2ED37E8) and read its inputs.
    That outcome, with this evidence, goes back to
    StarkillerVv before any further instrument is built.

## 5h. Probe v6 — the process-map fingerprint scanner (built 2026-10-18; awaiting run 6)

**Built.** `routeb-diff/src6/main.cpp` + `build-v6.sh` +
`build6/routeb_scan_v6.nro` — **61,440 B, SHA256
`ffe7df7c673af76acc7f6e63309d9e76708957325f1fa13a325cd55fd3003137`,
ModuleId `55027be74afc44a681a63fb8fde793b4bb264178`**. Probe id
`scan1`; plugin id stays `routeb-diff` (its files keep the
`routeb-diff-` prefix). Fingerprint audit 5/5 (the line's
standing audit: table == bindings.hpp == game ELF), **signature
audit PASS** (new: the XOR-masked table unmasks to exactly
`kDlsFleet`, all 9 settings × 20 colors, with the model→setting
map cross-checked against the carcols provenance comment),
NRO post-checks PASS. v1–v5 sources and NROs untouched (hashes
re-verified after the build). The audit earned its keep during
the build: the first generated masked table had words 5–19 of
every row masked with the wrong indices (a slicing bug in the
generator, not the data) and the audit failed the build before
any bad NRO shipped; the shipped table is the corrected one.

The instrument, in one paragraph: no state driving, no pointer-
following, no game-memory writes (no write helpers exist in the
source). After the proven front half (base walk, pool read —
the pool is used ONLY to log the player's vehicle model + its
sirenSettings id in the header), it enumerates the process map
and scans every readable, non-module region for the decoded
siren settings in the three §5g forms (F1 contiguous, F2
EmergencyLight-strided, F3 CSirenSettings header with inline
array verification), RGB and BGR, for the nine fleet settings.
Reads are 0x10000 chunks, svcQueryMemory-validated immediately
before each read (a chunk that fails validation is abandoned,
counted in `chunks_abandoned`, never chased); the worker yields
via `scriptWait(0)` whenever ~6 ms of game time has elapsed;
progress is staged to the verdict every ~2 s and on every
strong candidate; `scan_complete=yes` / `verdict=SCAN_COMPLETE`
are written only after the walk's last region is disposed.

### As-built notes — where v6 differs from the §5g spec, and why

1. **Signature set = the nine fleet-unique settings, not "all
   14".** §5g says "all 14 settings decoded from carcols.nmt",
   but only the nine fleet tables (ids 1, 2, 4, 5, 6, 7, 8,
   12, 13) were ever tabulated anywhere in this workspace —
   they are the whole of `kDlsFleet` in the plugin's
   `src/main.cpp`, and the remaining five carcols settings
   have no fleet consumer and no recorded color tables. The
   F3 Id set is the same nine. This cannot hide the table: a
   real settings table holds all settings side by side, the
   nine include the Stanier's 13, and the §5g confirmation
   standard needs only ≥3 settings' geometry. Enforced by
   build audit 2 (above).
2. **Chunk overlap replaced by stream continuity.** §5g asked
   for 0x10000 chunks overlapping by 0x48×20 so nothing
   straddles a boundary unseen. As built, the matcher is a
   stream consumer: F1 run automata and an address-tagged
   0x800-byte ring buffer carry across chunk boundaries AND
   across exactly-adjacent regions, and reset on any gap,
   exclusion, or abandoned chunk. F2's 0x578 backreach and
   F3's 0x48 lookahead both live inside the ring. The
   overlap's guarantee is met by construction, more strongly
   (VMA splits are covered too, not just chunk seams).
3. **Module exclusion is structural, not list-based.** §5g
   excludes "the host/plugin images (the plugin loader's
   regions — their bases are known to the host environment)".
   No API exposes those bases to a plugin: `plugin.h`'s
   `ShvNxApi` and `plugin_manager.h` carry ids, filenames,
   states and memoryKiB — no addresses (verified in the SDK
   headers). As built: main's span `[base, base+0x3f00000)` is
   ALLOWLISTED and always scanned (the table may live in
   main's data); any other region group led by an RX type-3
   region carrying a valid **MOD0** header — the s32 at
   text+4 points at the `"MOD0"` magic, the standard loaded-
   module layout, verified against this line's own NRO
   (text+4 = 0xe000 lands exactly on the magic) — or of
   module shape (RX, type 3, ≤ 32 MiB) is excluded as a
   module image, chaining over its adjacent segment/gap
   regions. This covers the host core and every plugin NRO,
   **including lspdnx** (which embeds the same fleet tables
   in plaintext — the exact self-hit this exclusion exists
   to prevent). Every excluded region is itemized in the
   scan log (`excl` lines: base, size, perm, type, reason),
   and our own image is additionally bracketed by anchors —
   the regions holding the masked table (rodata) and the
   probe state (bss) are logged as `own_code_region` /
   `own_data_region` / `own_span` in the verdict.
4. **Signatures never exist in plaintext at runtime.** §5g
   asked for XOR-masked storage unmasked into stack buffers
   at scan time. As built, stronger: `SigColor()` unmasks
   ONE word at a time into a register at compare time; no
   plaintext buffer exists anywhere, stack included.
   Verified offline post-build: the longest in-order run of
   any fleet signature (either byte order) inside the built
   NRO's own bytes is **2 words** — below the ≥4 weak floor —
   so even a hypothetical scan of the scanner's own image
   could produce no candidate.
5. **Partial-match semantics, pinned.** F1 weak = a maximal
   run of ≥4 consecutive words of a setting starting at ANY
   index k (`startk` recorded; full 20 from k=0 is STRONG).
   F2 weak = ≥4 strided words ending at any index e≥3
   (`startk` = implied first index, `aux` = implied array
   base). F3 = header shape hit; STRONG iff its own pointed
   array verifies ≥4 strided colors (`selfval=1`,
   `aux` = the Lights pointer). Two flood controls that do
   not touch the confirmation standard: an F1 strong run
   starting exactly where the previous strong of the same
   (setting, order) ended is counted (`f1_chained_suppressed`),
   not recorded — a uniform noise field is one candidate,
   and its capture window covers the bytes; F2 reports of
   the same implied array within +0x10000 stream bytes are
   throttled (`f2_throttle_suppressed`). Captures: 32 files
   max (`scan-cand-<n>.bin`, candidate at file offset 0x800,
   clamped to the containing region, zero-filled outside);
   weak captures are capped at 24 so late strongs always
   have slots; records capped at 384 with `cand_overflow`
   counting the excess (counts are never lost).
   **Analysis caveat:** setting 4 is twenty identical
   0xFF0A00 words — a flat orange-red texture field can
   produce a full-20 F1 "strong" for it. It confirms only
   via §5g (a)/(c) company (other settings' geometry),
   never alone; the same caution applies at the weak level
   to the white tails of settings 5/6/8.
6. **Vehicle resolution is soft.** §5g makes the pool
   log-only; as built it polls for ~60 s and the scan
   proceeds either way (`vehicle_resolved=no` in the header
   if it timed out). The scan can never dead-end on the
   header step. No siren natives are called anywhere in v6.
7. **Progress denominators.** `regions_total` / `bytes_total`
   come from a pre-walk enumeration; the scan walk
   re-enumerates the live map, so if the map changed between
   the walks, `regions_done` can drift past `regions_total`.
   `scan_complete=yes` — not the ratio — is the completeness
   proof. `bytes_processed` counts every disposed region
   (scanned or skipped); `bytes_scanned` counts only bytes
   actually fed to the matcher.

### Run protocol (StarkillerVv)

- Stock v1.1. Install **only** `routeb_scan_v6.nro` among the
  routeb probes (remove the v1–v5 NROs; lspdnx may stay — its
  image is excluded as a module image, see note 3).
- Marked **Stanier** (`police`), driver's seat, engine on,
  **hands off**. Siren state is IRRELEVANT — v6 drives
  nothing; do not touch the siren.
- The probe finds main, logs the vehicle, pre-walks, then
  scans. Feed narration: `Scan v6: scanning... N%` roughly
  every 10 s. The readable set is low-single-digit GB;
  expect minutes. Wait for
  `Scan v6: SCAN COMPLETE - K candidates (S strong)`.
- Send back from `switch/gtav-scripthook/settings/`:
  `routeb-diff-verdict.txt`, `routeb-diff-scanlog.txt`, and
  every `routeb-diff-scan-cand-<n>.bin`. If the game has to
  be closed mid-scan, send the verdict anyway: it is staged,
  shows `scan_complete=no` with the progress counters and
  any strong candidates already recorded — usable, but it
  will NOT be read as a clean scan.
- **Optional second run (the §5g binding cross-check):**
  the identical protocol parked in a vehicle of a DIFFERENT
  known setting (sheriff2 = setting 1, or firetruk =
  setting 7), files kept separate from run 6's. The
  confirmed table geometry must be identical and the
  id→address mapping consistent with the carcols decode
  order; this is what distinguishes "the table" from "a
  copy of one setting" and pins the per-model binding to
  the index. It also decides the runtime address strategy
  (re-scan at boot vs region+offset anchor) on two boots'
  data.

### Analysis protocol (offline, on the returned files)

1. **Integrity.** `verdict=SCAN_COMPLETE` and
   `scan_complete=yes` (else partial — analyze what's there,
   conclude nothing about absence). Check the accounting:
   regions scanned/skipped sum to done; review every `excl`
   line in the scan log — each is a region the scan
   deliberately never read, and each must be a module-led
   group or the probe's own span, never game-shaped data.
2. **Candidate triage** under the §5g confirmation standard:
   a hit is CONFIRMED when (a) ≥3 different settings' arrays
   appear in one region at a constant stride (table
   geometry), or (b) an F3 header is self-validating
   (`selfval=1`), or (c) F1/F2 arrays for ≥3 ids sit at
   offsets consistent with the carcols.nmt decode order.
   Lone hits stay candidates. Setting-4 F1 strongs carry
   the texture caveat (note 5).
3. **If a table is CONFIRMED → §6 criterion 2 closes.** The
   settings instance is recognized byte-exactly, and the
   runtime address strategy is the scan itself: the Phase 2
   plugin re-runs this scan at boot (or anchors on the
   containing region + recorded offset, if the two-run
   cross-check proves the allocation stable). Criterion 4's
   contract then becomes statable: the engine writes
   DLS-derived sequence/color words into the id's instance
   in the global table. The shared-table consequence must
   be weighed explicitly in the Phase 2 proposal: an edit
   applies to EVERY vehicle using that setting (on PC, DLS
   holds a per-vehicle copy via
   ApplySirenSettingsToEmergencyLighting; whether this
   port's sequencer reads the table live per beat or copies
   it per vehicle is exactly what **criterion 3** must then
   settle, with its two handles: the table's address family
   from this scan, and the block-writer chain
   veh+0x48 → *(comp+0x30) → host+0x170, host vtable
   main+0x2ED37E8). Criterion 3 remains the gate for any
   write.
4. **If the scan completes with ZERO confirmed candidates**
   (and no unexplained strongs), the settings are not
   resident as plain data anywhere in the address space —
   transformed storage, or re-decoded from carcols.nmt
   pages on demand. Phase 1 then redirects to the
   **consumer-first route** via the block-writer handle:
   veh+0x48 → comp+0x30 → host → block (the writer of the
   §5c/§5e/§5g block, located in the decompilation from the
   chain, the host vtable, and the block's field offsets)
   and read ITS inputs. Per the §5g decision tree, that
   outcome — with this evidence — goes back to
   StarkillerVv before any further instrument is built.

## 5i. Scan run 6 (2026-10-18) — SCAN_COMPLETE by the probe's flags, but the module exclusion ran away: 2.7% material coverage, zero credible candidates, residency question NOT settled

**Fetch.** All 27 files in `routeb-diff/run6/` (verdict,
scanlog, initialized, 24 candidate captures; no lspdnx
extras this time). Vehicle: `police` / Stanier,
`model_setting_id=13`, resolution exact, base attempt 1
quorum5. The scan ran to its own completion flag — and was
fast (the verdict's only timer, `game_timer=3691` ms at the
final staged write, is consistent with how little it
actually read; there are no separate wall-clock fields).

### 1. Integrity — the completion flag is nominal; the coverage is not there

The probe's region accounting sums exactly:
`regions_done=2169` = 16 scanned + 2143 skipped-module +
2 skipped-own + 8 skipped-unreadable (pre-walk
`regions_total=2167`; the +2 drift is §5h note 7's live-map
effect). **But `regions_scanned=16`, and
`bytes_scanned=79,413,248` of `bytes_readable=2,921,611,264`
— 2.7% of the readable address space was ever fed to the
matcher.** The cause is in the scan log's own `excl`
itemization (256 lines, then `excluded_overflow=1889`;
256+1889 = 2145 = the module+own skip total): only
`module_groups=2` exist. Group A is main's four ELF header
segments at 0x249b800000..0x249b805000 (20 KB, harmless).
Group B starts at the genuine host image family
(0x24a030b000..0x24a60fb000) — and its chaining never
stops: the next itemized line is a perm-0 type-0 gap of
0x40c305000 (~260 GiB), after which **every** remaining
region is logged `module`, including the entire
0x290…–0x292… range (the alternating RW type-5 / perm-0
pattern of the game's heap alias mappings, ~230 regions in
the itemized head alone) and, in the unitemized overflow,
everything else — among it the address families every
prior run's objects live in (pool 0x48f28…, vehicle
0x48e29…, the ranges of runs 3–5's heap). Per §5h note 3
the group mechanism "chains over adjacent segment/gap
regions"; with a non-monotonic walk (`walk_end=
non_monotonic`) that chaining latched after group B and
disposed of 2143 of 2167 regions
(`module_group_skips_overflow=1889`). **The §5h analysis
protocol's step-1 test — every exclusion must be a
module-led group or the probe's own span, never
game-shaped data — FAILS on this run's own log.** The
exclusion also breached in the other direction: scanned
region 4 (base 0x249b619000) is SaltyNX core's data (ASCII
`saltynx_core`, `SaltySDCore_*` in the capture) — a module
image the MOD0/shape detector did not claim; harmless
here (it holds no fleet tables), but noted.

Secondary accounting defects (they do not change the
material numbers, but the verdict's completeness proof
rests only on region counts): `bytes_total=0` and
`bytes_processed=0` despite the pre-walk, and
`bytes_skipped=18446744073630138368` is a wrapped u64 —
signed value exactly −79,413,248 = −bytes_scanned (i.e.
computed as processed−scanned with processed=0).
`chunks_abandoned=0`; the 16 scanned regions read cleanly.

**Consequence: this run cannot be declared a materially
complete scan, so the §5h branch-4 precondition ("scan
completes clean") is NOT met and the absence conclusion —
settings not resident as plain data — is NOT available.**
The global-carcols-table theory stands untested over
97.3% of the address space. Criteria 2/3/4 are unchanged;
the gate remains 1 of 4.

### 2. Candidates — 203,008 weaks, zero strongs, every captured one a white-tail artifact

`cand_strong=0`, `cand_weak=203008`, records capped at
384, `cand_overflow=202624`, 24 captures. The 384 records
contain **no F3 header hits at all** and no len above 12;
every record is F1/F2 weak for settings **5, 6, or 8
only**, every `startk` ≥ 8 — i.e. exclusively the shared
white tails §5h note 5 warned about. All 24 captures
cross-verified against `kDlsFleet` at their recorded
offsets (capture byte 0x800): the 12 RGB records match
byte-exactly — and the matched segments are runs of
0x00FFFFFF words (setting 6 words 14–19; setting 8 words
8–15 are all-white); the 12 BGR twins match trivially
(0xFFFFFF is R↔B swap-invariant). Capture contents
identify both hit areas:

- **Region 4** (cand-0..3, around 0x249b619078): SaltyNX
  core bitmask tables — 0xFFFFFFFF runs amid
  fff00001/fff7ffff/77777777-style fields. Not game data.
- **Region 13** (cand-4..23 and all 380 further records,
  0x249e222758–0x249e2244dc; region base 0x249e1f5000 is
  *exactly* the main image end, main_base+0x29f0000): a
  dense bitfield buffer — 0xdb6db6db/0xb6db6db6 dither
  patterns, small record words (0x402, counters), white
  words scattered at **every** 0x48 phase (~uniform
  13–24/phase), no pointers, no structure. The F2
  "arrays" (aux bases clustered 0x249e223a4c–0x249e224024)
  are phantom alignments in that sea; the violent weak
  flood (203k) is this class of data, not signal.

No candidate meets any arm of the §5g confirmation
standard (no ≥3-setting geometry, no self-validating F3,
no decode-order arrays), and there are **no unexplained
strongs** — the triage is unambiguous: nothing found,
in the little that was looked at.

### 3. What settles it — corrected rescan first (spec), consumer-first as the standing fallback

**v6.1 rescan spec (the smallest next experiment; the
settings question is still a scan question).** Fix the
exclusion, change nothing else about the instrument:
(a) module-group chaining bounded by *address* adjacency
(next region base == group end exactly — enumeration
adjacency under a non-monotonic walk is what bridged a
260 GiB gap); (b) hard group-span cap — no module group
may exceed the detector's own ≤32 MiB shape bound;
(c) a group may never absorb a readable type-5 (alias) or
type-3 region, and terminates at the first region that is
not a perm-0 gap or a same-image segment; (d) SaltyNX's
core span gets the same structural treatment (or an
explicit logged skip) so module memory is never scanned.
And the run is reportable as complete only with coverage
proof in the verdict: `bytes_scanned` ≥ 99% of
`bytes_readable`, an itemized *scanned*-region list (not
just exclusions), and the bytes counters un-wrapped
(bytes_total/processed populated). If that rescan
completes with zero credible candidates, branch 4 below
triggers for real.

**Consumer-first route (Phase 1 continuation spec —
trigger: a materially complete clean rescan, or
StarkillerVv's direction). Do not execute on this run's
evidence alone.** Everything needed is already held:
- *Handle.* Host object = `*(component+0x30)` where
  component = `*(veh+0x48)`; host vtable
  main+0x2ED37E8; sequencer block at host+0x170 (0x190 B).
  Block-relative fields (runs 3–5): header +0x00/+0x04/
  +0x08/+0x0C; clock +0x14; BeatNumber +0x18; A1 masks
  +0x54, T1 +0xA4; A2 masks +0xBC, T2 +0x10C; A3 pair
  +0x164/+0x174; tail word +0x194.
- *Step 1 — find the writer.* From the vtable
  (main+0x2ED37E8) enumerate the host class's methods in
  the decompilation; the writer is the per-frame method
  storing to host+0x184 (clock), host+0x188 (beat), or
  the mask offsets host+0x1C4/+0x22C/+0x27C/+0x2D4.
  Corroborating signature: the one-hot computation
  `1<<(31−(beat mod 32))` and the 220 BPM timebase
  (272.727 ms/beat; f32 ≈0.0036667 beats/ms or its
  reciprocal in nearby .rodata).
- *Step 2 — read the writer's inputs.* The masks are
  derived per light from sequence words; trace what the
  writer dereferences: (a) fields inside host/component
  → the settings are copied per vehicle at apply time —
  find the copy/apply function and ITS source; (b) an
  external pointer followed per beat → that target is
  the settings instance (or its live copy) — criterion 2
  names itself; (c) a compact/immediate form → find that
  form's layout and loader.
- *Step 3 — find the apply path.* The function writing
  veh+0x84c bit 12 (siren engaged) sits on the engage
  path; the ApplySirenSettings-equivalent it calls takes
  the setting (from the model side, veh+0x20 / veh+0x828
  sirenSettings index) and binds a source — that source
  argument is the global table or its per-model entry.
- *Proof that closes the gate by this route:* criterion
  2 = the pattern-source structure identified, its
  id-13 instance's fields matching the carcols decode
  (colors and/or sequence words) byte-for-byte in a live
  capture; criterion 3 = the writer shown in the
  decompilation reading those exact offsets; criterion 4
  = the write contract stated against the source (words,
  cadence) plus whatever re-trigger (re-apply / +0x84c
  toggle) adoption requires.

## 5j. Probe v6.1 — the corrected rescan (built 2026-10-18; awaiting run 7)

**Built.** `routeb-diff/src61/main.cpp` + `svc.s` (unchanged)
+ `build-v61.sh` + `build61/routeb_scan_v61.nro` — **69,632 B,
SHA256
`626308d92d779ff91cf3be25dbf99b28f827839d00ff849850ec4d8a06db392d`,
ModuleId `bb3cec35e5561da9d6c3659de4e23ac44b25c710`**. Probe id
`scan61`; plugin id stays `routeb-diff`. Fingerprint audit 5/5,
signature audit PASS (both inherited from build-v6.sh,
retargeted), NRO post-checks PASS. ELF BSS 614,400 B (the
region table + one more 64 KiB text buffer) — far under the
2 MiB plugin budget. v1–v6 sources and NROs untouched (hashes
re-verified after the build: v6 still `ffe7df7c…`).

**What v6.1 is.** A fork of v6 changing ONLY the exclusion
logic and the accounting — the two things run 6 (§5i) proved
broken. Verified by construction: the signature table, the
base walk, the pool code, the matcher core (F1/F2/F3,
captures, stream continuity) and `IsModuleStart` are
byte-identical to src6 (mechanical segment diff, all five
segments equal). No siren driving, memory read-only, as
before.

### As-built notes — the fixes, and deviations with reasons

1. **One table, one source of truth.** The map is enumerated
   once into a region table (cap 8192), insertion-sorted by
   base address, and overlap-guarded (a fully covered region
   is dropped and counted; a partially covered one is clamped
   to its uncovered tail — run 6's map shows no overlaps, but
   the guarantee is now structural). `bytes_total`,
   `bytes_readable` and `regions_total` are computed ONLY
   from the kept table; dispositions are DECIDED in a
   separate pass over the table (accumulating the per-category
   byte sums and the exclusion audit records), then EXECUTED
   in a second pass (accumulating processed / fed / abandoned
   bytes). Run 6's counter defects (total/processed = 0,
   skipped = −scanned as a wrapped u64 — behavior its own
   source text does not reproduce) cannot recur in this
   shape, and the completion block cross-checks the two sets
   of books: `accounting_check=yes` requires
   processed == total, done == total, the four decided
   category sums == total, and fed + abandoned ==
   scan-region bytes. Any failure forces SCAN_PARTIAL.
2. **Grouping bounded three ways (the §5i spec, implemented
   literally).** A group LEADER must still pass the proven
   MOD0/shape test (`IsModuleStart`, unchanged). A FOLLOWER
   joins only if (a) its base == the group's current end
   EXACTLY (address adjacency — enumeration order is now
   irrelevant by construction, since decisions run over the
   sorted table), (b) the group's total span stays ≤ 32 MiB,
   and (c) it is gap-shaped (perm 0, type 0) or
   segment-shaped (type 3/4 — the segment types in run 6's
   itemized module families — with perm 0/1/3/5). A type-5
   region (the game's heap/alias mappings) can NEVER be
   absorbed, readable or not. A follower failing any test
   closes the group and is evaluated fresh — scanned if it
   comes to that, and the scanregions itemization shows it.
   The rule was exercised offline before shipping: the
   lifted `CollectRegions` / `FollowerShape` /
   `DecideDispositions` code, run over run 6's verbatim
   region sequence (host family + the 0x40c305000 gap + the
   heap-alias pattern), fragments the family into
   cap-respecting groups (spans 0x5000 / 0x1cd6000 /
   0x1d6c000 / 0xd97000 on that subset), lands the giant
   perm-0 gap as an unreadable skip — NOT module — scans
   every type-5 heap region, and satisfies the byte identity.
   (The harness stubbed the leader test's shape arm; the
   MOD0 arm needs live memory and is unchanged code.)
   Consequence to expect in run 7's log: MORE, smaller
   groups than v6's 2, and a mid-chain non-leader segment
   that outruns its group's span cap is scanned rather than
   excluded — the accepted cost of the cap (§5i (b)); such
   bytes are module rodata/text of small images in practice,
   and every one is itemized.
3. **Coverage denominator — a deliberate deviation from
   §5i's literal formula, with the arithmetic.** §5i asked
   for `bytes_scanned` ≥ 99% of `bytes_readable`. Run 6's
   own itemization sums the one genuine module family's
   readable segments to 0x5DF6000 ≈ 98.5 MB ≈ **3.4% of all
   readable bytes** — bytes excluded BY DESIGN (module
   images are never scanned; that is what prevents self-hits
   on plugin-embedded tables). A ≥99%-of-ALL-readable rule
   therefore caps any correct scan at ≈96.6% and could never
   read complete. The verdict instead gates the completion
   line on coverage over the **scannable** set —
   `bytes_scanned / (bytes_readable − bytes_module_readable
   − bytes_own_readable)` ≥ 99% — and publishes BOTH figures
   (`coverage_x100`, `coverage_raw_x100`, hundredths,
   integer-exact) plus every component, so the shortfall is
   itemized either way: `verdict=SCAN_COMPLETE` +
   `scan_complete=yes` iff the walk finished
   (`walk_complete=yes`), the accounting identity holds, the
   table did not overflow, and scannable coverage ≥ 99%;
   otherwise `verdict=SCAN_PARTIAL`, `scan_complete=no`.
4. **Output set grew by two files** (each output stays under
   the 64 KiB `scriptSaveFile` cap): candidate records moved
   from the scan log to `routeb-diff-scanlog-cand.txt` (same
   format), and the scanned-region itemization lives in
   `routeb-diff-scanregions.txt` (+ `scanregions2.txt`, …,
   ≤ 8 files, one `scan` line per region: idx, base, size,
   perm, type). The scan log keeps the header, per-group
   summaries (`group` lines: start, end, span, regions,
   readable bytes, via), the exclusion itemization (now with
   group id + region idx per line; cap raised 256 → 1024
   records, overflow still counted), and the accounting
   mirror. The verdict gains the same group summaries, the
   category byte sums, both coverages, `accounting_check`,
   `scan_elapsed_ms`, and the scanregion file/line counts.
   `region_idx` everywhere = index into the sorted table.
5. **SaltyNX.** No special case and no hardcoded address:
   the uniform structural rule applies. Its MOD0/shape-led
   images are excluded as groups; an orphan data region that
   neither leads nor follows (run 6's region 4 was one — its
   bitmask tables flooded the weak list) is scanned,
   deliberately, and now VISIBLY: it appears as a `scan`
   line in scanregions, not buried in a candidate flood.
   Its false positives were triaged offline without
   ambiguity in run 6 and remain distinguishable the same
   way (SaltyNX bitmask fields, not fleet geometry).
6. **Duration, honestly.** Run 6 fed 79 MB and finished in
   ~3.7 s of game timer — because it read 2.7% of the map.
   Run 7 must feed ≈2.83 GB of scannable bytes (~36×), in
   validated 64 KiB chunks under the same yield discipline;
   the true wall time is unknown until it runs (the feed %
   gives the rate inside the first minute, and the verdict
   records `scan_elapsed_ms`). If the game must close
   mid-scan, send the verdict anyway: it is staged, will
   read SCAN_PARTIAL-grade (scan_complete=no) with the
   progress counters and any strong candidates — usable,
   never clean.

### Run protocol (StarkillerVv)

- Stock v1.1. Install **only** `routeb_scan_v61.nro` among
  the routeb probes (remove v1–v6 NROs, **including
  routeb_scan_v6.nro**; lspdnx may stay — its image is
  excluded as a module image).
- Marked **Stanier** (`police`), driver's seat, engine on,
  **hands off**. Siren state is IRRELEVANT — v6.1 drives
  nothing; do not touch the siren.
- Feed narration: `Scan v6.1: scanning... N%` roughly every
  10 s. This time the scan covers the full ~2.9 GB readable
  map for real — expect it to take a while; judge the rate
  by the first minute's %. Wait for
  `Scan v6.1: SCAN COMPLETE - K candidates (S strong)`
  (or `SCAN PARTIAL - ...`, which is also a finished run —
  send the files either way).
- Send back from `switch/gtav-scripthook/settings/`:
  `routeb-diff-verdict.txt`, `routeb-diff-scanlog.txt`,
  `routeb-diff-scanlog-cand.txt`, every
  `routeb-diff-scanregions*.txt`, and every
  `routeb-diff-scan-cand-<n>.bin`.

### Analysis protocol (offline, on the returned files)

1. **Coverage proof first** (before any candidate work):
   `verdict=SCAN_COMPLETE`, `scan_complete=yes`,
   `walk_complete=yes`, `accounting_check=yes`,
   `coverage_x100` ≥ 9900. Cross-check from the files
   alone: group spans in the scan log all ≤ 32 MiB except a
   single-region leader; every `excl` line's group id
   resolves to a stored group or the own span; the
   scanregions line sizes sum to `bytes_regions_scanned`;
   `bytes_scanned + bytes_abandoned` equals it. If the
   proof fails, the run is partial — analyze what's there,
   conclude nothing about absence.
2. **Candidate triage** — unchanged §5h step 2 / §5g
   confirmation standard (≥3-setting geometry,
   self-validating F3, or decode-order arrays; setting-4
   texture caveat; white-tail weaks of settings 5/6/8 are
   the known noise class, now also checkable against the
   scanregions itemization for SaltyNX-shaped spans).
3. **Outcomes** — unchanged §5h steps 3–4: a CONFIRMED
   table closes §6 criterion 2 and makes the write contract
   statable (the shared-table question routes to criterion
   3, per §5h). A materially complete scan (step 1 proof
   green) with ZERO confirmed candidates triggers the
   consumer-first route (§5i) FOR REAL this time — that
   outcome, with this evidence, goes back to StarkillerVv
   before any further instrument is built.

## 5k. Scan run 6.1 (2026-10-18) — coverage proof GREEN; the global siren-settings table is FOUND, byte-exact, in live captures; gate 2 of 4

**Fetch.** All 38 files in `routeb-diff/run61/` (verdict,
scanlog, scanlog-cand, scanregions ×2, initialized, 32
candidate captures). Vehicle: `police` / Stanier,
`model_setting_id=13`, base attempt 1 quorum5, resolution
exact (vehicle 0x4a79b7ff30, pool descriptor 0x4a89aad300).

### 1. Coverage proof — verified from the files alone (the §5j protocol, step 1)

Every check the §5j analysis protocol demands was re-run
against the returned files, not the probe's say-so:

- `verdict=SCAN_COMPLETE`, `scan_complete=yes`,
  `walk_complete=yes`, `accounting_check=yes`,
  `coverage_x100=10000` (≥ 9900 required).
- Region accounting closes exactly: 1477 scanned + 20
  module + 2 own + 566 unreadable = 2065 = `regions_total`
  = `regions_done`.
- Byte accounting closes exactly:
  `bytes_readable` 2,890,792,960 − `bytes_module_readable`
  75,358,208 − `bytes_own_readable` 12,288 =
  `bytes_scannable` 2,815,422,464 = `bytes_scanned` =
  `bytes_regions_scanned`; `bytes_scanned +
  bytes_abandoned` (0) = `bytes_regions_scanned`.
  Coverage = 100.00% of the scannable set; raw coverage
  over all readable bytes = 97.39% (`coverage_raw_x100=
  9739`), the shortfall being exactly the excluded module
  images + own span, as §5j note 3 predicted.
- The scanregions itemization independently sums to the
  same number: 1,477 `scan` lines, sizes summing to
  exactly 2,815,422,464.
- Exclusions are sane and bounded: 4 groups, spans
  0x5000 / 0x1cd6000 / 0x1d6c000 / 0xd97000 — all ≤ 32 MiB,
  the largest a single-region `shape` leader; group region
  counts 4+5+1+10 = 20 = `regions_skipped_module`; all 22
  `excl` lines resolve to a stored group or the own span
  (0x1a57e6e000…, the probe's own image).
- **Decisive (the run-6 failure, inverted): the game's
  heap IS in the scanned set.** 1,391 type-5 regions,
  2,703,409,152 bytes — including this boot's pool
  descriptor (region 140), pool slots/tags (region 156),
  the vehicle itself (region 122, the 0xfd92000 alias
  mega-region), and the main image (region 15,
  0x2811605000 + 0x29f0000, perm 5) scanned in full.
  `chunks_abandoned=0`.

Two print warts, flagged so no future reader mistakes
them for the accounting: the v6-inherited verdict/scanlog
lines `bytes_total=0`, `bytes_processed=0` and
`bytes_skipped` / `bytes_unreadable` (wrapped u64s,
= −`bytes_scanned` / −`bytes_readable`) are dead fields
v6.1's writer still emits but its accounting does not
maintain; every check above runs on the v6.1 fields,
which are populated and mutually consistent.
`scan_elapsed_ms=0` is likewise a dead field — the scan's
duration is not instrumented in the returned files; the
only bound is the final verdict's `game_timer=98,220` ms
for the whole session.

**Verdict on the run: materially complete. Conclusions
about absence and presence are both available this time.**

### 2. Candidates — the weak flood is the known noise; the 26 strongs are real but their records were eaten by the record store

`cand_weak=7,854,988`, `cand_strong=26`, records capped
at 384, `cand_overflow=7,854,630`, captures 32.

**The 384 records** are all weak, all settings **5/6/8**,
max len 12, forms F1 150 / F2 234 — the white-tail class
again. The 24 captured weaks (records 0–23) were
re-verified byte-exactly against their captures at offset
0x800 (24/24): region 7 (0x2811419078 — the SaltyNX-class
span just below main, same low bits as run 6's region-4
hits) and region 16 (0x2813ff5000, the main image's data
segment — the 0xdb6db6db bitfield buffer of run 6, at the
same offsets). Both run-6 noise classes, identified as
such; nothing unexplained among the weaks.

**The 26 strongs have NO records.** Root cause, read out
of `src61/main.cpp` (`AddCandidate`): records are stored
strictly chronologically into the 384-slot store; once it
fills — and 7.85M weaks fill it early — every later
candidate, strong or weak, is only *counted*
(`++g.candOverflow`). Strongs still trigger an immediate
staged-verdict rework and still capture while slots
remain, and the capture policy reserves slots 24–31 for
them (`kWeakCaptureSlots=24`) — so **the first 8 strongs
survive as captures cand-24…cand-31, with no address,
region, or setting recorded anywhere in the returned
files.** The remaining 18 strongs have neither records
nor captures. This is a probe bookkeeping defect (a
future scanner must reserve *record* slots for strongs,
not just capture slots); its consequence is scoped
precisely below — the captures carry the content proof,
the lost records carry only the addresses, and the
§5g address strategy (boot re-scan) never depended on
this run's addresses.

### 3. The table — confirmed under §5g arms (a) and (c)

Cross-verification of captures cand-24…cand-31 (the
candidate word sits at file offset 0x800; matches are
masked-u32 comparisons against `kDlsFleet`, top byte
included where the raw word carries it — the stored
colors carry alpha 0xFF exactly):

**Every one of the 8 strong captures contains complete
siren-setting blocks.** The storage form — the port's
own, and it is the PC EmergencyLight layout after all:

- A setting block = **21 records of 0x48 bytes (pitch
  0x5E8)**: one header record, then 20 EmergencyLight
  records.
- EmergencyLight fields (sampled byte-exactly): color at
  **+0x38** (0xFF-prefixed RGB, matching `kDlsFleet`
  word-for-word over all 20 lights), per-light sequence
  word at **+0x20** (setting 13: light 0 = 0x55555555,
  light 1 = 0xAAAD552A, light 2 = 0x5555552B, light 3 =
  0xAAAAAAB5 — near-alternating patterns with per-light
  variation, i.e. the FlashSeq slot of the §3 PC layout),
  **+0x0C** = 0xFFFFFFFF in every sampled record (the
  RotationSeq slot), float parameters at +0x28 (50.0),
  +0x2C (1.5 / 1.1), +0x30 (0.18 / 0.2), +0x3C (1.0 /
  0.5).
- The header record (0x48, immediately before light 0)
  carries, in the one fully dumped instance (setting
  13's block, cand-31): +0x00 = 20 (the light count),
  +0x0C = 13 (**the setting's own id**), +0x2C = 220
  (the BPM the sequencer decode measured in runs 3–5),
  and sequence-pattern words at +0x38/+0x3C (0x55555555 /
  0xAAAAAAAA). Field semantics beyond the three numbered
  coincidences are not claimed; there is no separate
  CSirenSettings header object — **the F3 form's absence
  across all runs is now explained: this header record is
  the only header there is.**
- Blocks sit in **ascending id order at the constant
  0x5E8 pitch**, non-fleet ids occupying their own
  pitches (id 3's pitch is present between 2 and 4 in
  cand-24/25). Full-20 blocks verified in the captures:
  **1, 2, 4, 5, 6, 7, 8, 12, and 13** — cand-27 alone
  holds five consecutive blocks (4,5,6,7,8); cand-31
  holds 12 and **13, the Stanier's own setting**, exactly
  one pitch apart (12's color 0 at capture 0x800, 13's
  at 0xDE8). Two captures (cand-24/25) show setting-1
  blocks whose records differ in one hash-like field
  (+0x30 of a header-adjacent record) — the table may
  exist in more than one copy or section; the geometry
  is identical either way, and the point does not affect
  the contract below.

**Confirmation (§5g):** arm (a) — *satisfied, exceeded*:
multiple distinct settings' arrays at a constant stride
inside single contiguous capture windows (up to five).
Arm (c) — *satisfied*: block offsets are consistent
with ascending decode/id order across eight independent
windows. Arm (b) — not applicable (no F3 object exists).
The §5g binding cross-check's purpose (distinguish "the
table" from "a copy of one setting") is discharged by
the intra-table geometry itself; address stability
across boots is untested and moot under the re-scan
strategy. **The global carcols table the runs 3–5
pointer-follows could not reach is real, resident, and
byte-exact against the port's own carcols decode.**

### 4. §6 gate evaluation (run 6.1) — 2 of 4

1. **Block offset stable — MET** (unchanged, §5g).
2. **Settings instance recognized + chain named — MET.**
   Recognized byte-exactly in live captures (nine
   settings, full 20-light blocks, §3 above). The
   reachability chain is an *index* binding, not a
   pointer chain — which is why 362 snapshot files of
   pointer-following found nothing: CVehicle → model
   info (veh+0x20 / veh+0x828) carries the sirenSettings
   **id**; the instance is block `id` of the global
   table at pitch 0x5E8. Runtime address strategy, per
   §5g: **the Phase 2 plugin re-runs this scan at boot**
   (XOR-masked signatures, full-20 F2 validation, ≥3
   neighboring blocks checked at the derived pitch) and
   derives every block address from the one it finds.
   Caveat of record: this run's own table addresses were
   lost with the strong records (§2) — content and
   geometry are proven, this boot's addresses are not
   recoverable from the files, and no future run needs
   them.
3. **Consumer — NOT MET.** Attempt yield, stated
   honestly: the runs 3–5 pointer check cannot be
   executed (no address family was recorded), and the
   table's absence from all 362 vehicle-graph files is
   already established — nothing in the captured vehicle
   graph points at or contains it. The open question is
   unchanged and is now the only blocker class left:
   **does the sequencer read the global table live per
   beat, or copy a block per vehicle at apply time?**
   The §5i block-writer trace remains one route; §5
   below names a sharper empirical one the confirmed
   layout now makes possible.
4. **Exact write — NOT MET, but the contract is now
   statable** (per §5g's decision tree): the engine
   writes DLS-derived words into the target id's block
   in the global table — per light record: FlashSeq at
   +0x20 (the DLS mode's 32-step sequence for that light
   id), RotationSeq at +0x0C, color at +0x38 — located
   at runtime by the boot re-scan (block address =
   found block + (target id − found id) × 0x5E8), after
   snapshotting the block's original 0x5E8 bytes for
   restore on stage change / exit. **The shared-table
   consequence must be weighed in the Phase 2 proposal,
   concretely: the write is global to the setting id —
   setting 13 is shared by `police` and `sheriff`,
   setting 1 by five fleet models — so an in-place write
   re-patterns every vehicle on that id, AI included,
   for as long as it stands.** No per-vehicle settings
   pointer exists anywhere in the evidence (none in 362
   snapshot files), so a build-and-repoint contract has
   no known hook today. The one unstated element is
   adoption: whether a write is picked up live, only by
   vehicles that engage afterwards, or needs a re-apply
   / veh+0x84c toggle — that *is* criterion 3's
   question, and it is why this criterion stays unmet
   with the contract on the table.

### 5. What remains — one question, two routes (nothing built)

Phase 2 still does not start (gate 2 of 4), but the
hunt's shape has changed: the settings are found, the
contract is written; only the consumer semantics block
the gate. Two routes, in recommended order:

- **Empirical write-test (recommended; the confirmed
  layout makes it a one-run experiment).** A micro-probe
  in the v6.1 fork's clothes: re-scan at boot to locate
  the table, resolve the player's Stanier, engage the
  siren (muted) via the proven native drives, then flip
  ONE word — setting 13, light 0's FlashSeq (+0x20) to a
  distinct pattern — *while the siren is already running*,
  and snapshot the sequencer block (veh+0x48 → +0x30
  host → +0x170) before/after. Outcomes decide
  everything: masks change to follow the new word →
  **live-read** (criteria 3+4 close; adoption = none);
  masks unchanged until a re-engage, then changed →
  **copy-at-apply** (criteria close; adoption = the
  re-engage/re-apply step becomes part of the contract);
  masks never change → the block's writer reads a
  further copy, and the trace route below is forced.
  The write is one word, restored in-probe, on the
  player's own setting — the smallest memory write this
  project has ever proposed, and the first one aimed at
  the pattern source instead of derived state.
- **Block-writer trace (§5i, standing).** Unchanged
  spec; now better aimed — the binary search can key on
  the confirmed EmergencyLight offsets (+0x0C/+0x20/
  +0x38) and the header layout (id at header+0x0C) when
  hunting the apply function's table access.

Either outcome goes back to StarkillerVv before Phase 2
is proposed. Also recorded for any future scanner
revision: reserve record slots for strong candidates
(the §2 defect), and populate or drop the dead verdict
fields (§1).

## 5l. Probe v7 — the write-test (built 2026-10-18; awaiting run 8)

StarkillerVv approved the §5k recommendation by
delegation ("Your call", 2026-10-18). v7 is the §5k
empirical write-test, built in the v6.1 fork's clothes:
`routeb-diff/src7/` + `build-v7.sh` →
`build7/routeb_wt_v7.nro` — **94,208 B, SHA256
`4e997ff0e94f5196af2f324dabb111956f164e37e13848f293d672c0cafcd11e`,
ModuleId `bba69d624226057a5247182c5e60df4d01406fae`;
fingerprint audit 5/5 PASS, signature audit 9 settings
× 20 colors PASS, post-checks PASS, zero warnings,
byte-identical across rebuilds.** All prior probe
versions untouched. Verdict tag `wt7`, banner "routeb
wt v7"; files keep the `routeb-diff-` prefix.

This is the first probe in the line that WRITES game
memory at the pattern source: exactly one word — the
current car's setting block, light 0's FlashSeq
(block + 1×0x48 + 0x20) — flipped to 0x00000000 and
restored in-probe. (The only earlier game-memory write
in the line was the v5 audio-flags bit, at derived
state.) The question it answers is §6 criteria 3+4:
does the sequencer read the global table live per beat,
or copy a block per vehicle at siren-apply time?

> **Convention warning (added after run 9 — see the
> standing note in §5o before reusing ANY "main+0x…"
> value from this doc in code):** the host vtable quoted
> in §5l's sources as `main+0x2ED37E8` is
> IMAGE-base-relative. Probe constants compare against
> the FINGERPRINT base, which sits 0x5000 above the
> image base. Baking the doc value in verbatim cost
> runs 8–9 (WT_CHAIN_FAIL, hop 3); v7.2 corrects it to
> fingerprint+0x2ECE7E8.

### As-built — what v7 is

- **v6.1, complete.** Base walk, descriptor read,
  exclusion, sorted region table, accounting, coverage
  proof — unchanged, except completion no longer claims
  the final verdict: the coverage proof lands in
  `wt_scan_proven` (+ `scan_complete=` in verdict/scanlog);
  the run's verdict is the write-test's outcome. The
  scanner's only job here is locating the table.
- **The §5k record-store defect is FIXED.** Strong
  records get a dedicated store (`g_strongRecs`, 512)
  that weaks can never evict; every F2-strong block also
  lands in a found-blocks list (`g_blocks`, 512:
  setting id, block address, color 0, form order,
  region). The verdict carries `blocks_found`,
  `block_00…` (every found block) and `cand_sNNN` for
  every strong — the table base and per-setting block
  addresses are recorded properly this time. Overflows
  are counted, never silent (`cand_strong_overflow`,
  `blocks_overflow`).
- **The strict resolver (v3 graft) replaces v6.1's soft
  poll** — the write-test is load-bearing on resolution
  (car identity → setting id → CVehicle chain). Fresh
  descriptor reads per attempt, tag check (exact, then
  generation-masked), structural validation captured
  every attempt and usable as the fallback resolver,
  decisive failure after 120 attempts per guid;
  verdict/wtlog carry the full evidence (mode, tag
  bytes, struct step, slot windows, vtable). While no
  vehicle exists it waits, nagging the feed every 5 s.
- **Target selection.** From the found-blocks list for
  the car's own setting id (from the model→setting map;
  Stanier = 13 expected), RGB order preferred. If the
  scan saw the table but not this id's block, the block
  is derived by the 0x5E8 pitch from the nearest found
  block (`wt_block_source=derived`, source id recorded)
  — safe only because the verification gate below runs
  on whatever address is chosen. A found setting whose
  id appears at 2+ distinct block addresses is flagged
  `wt_multi_copy` (two table copies would make an
  in-place write ambiguous; the run proceeds on the
  first, the flag is the record).
- **Feed-warn + clean abort** if the car has no siren
  setting (or is not an emergency model): three feed
  posts, verdict `NO_SIREN_SETTING`, nothing driven,
  nothing written.

### The safety discipline (the write's terms)

1. **Verify before any write.** The chosen block is
   read (0x5E8) and must pass ALL of: header +0x00 ==
   20, header +0x0C == the car's setting id, header
   +0x2C == 220, and all 20 color words at record+0x38
   == `0xFF000000 | kDlsFleet` for that setting,
   byte-exact. Any mismatch → verdict
   `NO_WRITE_UNVERIFIED` naming the failing check
   (`header_count` / `header_id` / `header_bpm` /
   `color_mismatch` + light index / `block_unreadable`
   / `w0_zero`) — no write, no drives. The wtlog dumps
   stored-vs-expected for all 20 lights.
2. **Snapshot before write.** The verified block is
   saved to `wt-setting.bin` (full 0x5E8 — the restore
   source and the offline evidence) and W0 (light 0's
   original FlashSeq) is recorded in verdict + wtlog.
3. **The chain must resolve before anything is
   driven.** veh+0x48 → comp → *(comp+0x30) → host
   (vtable main+0x2ED37E8) → block host+0x170,
   header-verified. Failure → `WT_CHAIN_FAIL`, nothing
   driven, nothing written. If the outcome cannot be
   read, the experiment is blind and does not run.
4. **The write is one validated store.** Target range
   re-validated writable (`svcQueryMemory`) immediately
   before; non-writable → `WT_NOT_WRITABLE` (cleanup
   drives only). The store is a single volatile 32-bit
   write of 0x00000000, read back at once
   (`write_readback`); a readback ≠ 0 is `WRITE_FAULT`
   territory — the protocol still completes (AFTER /
   REENGAGED are the evidence) and the restore is still
   attempted.
5. **Restore on EVERY exit path, restore first.** Any
   post-write failure (vehicle lost at any wait/poll —
   verdict `WT_VEHICLE_LOST`, phase named in
   `wt_phase_lost`) runs `AttemptRestore()` — write W0
   back, read back, `restored=yes/no` — BEFORE the
   cleanup drives (siren off + unmute). A failed
   restore outranks everything: verdict
   `RESTORE_FAILED`. Verdict precedence:
   RESTORE_FAILED > WT_VEHICLE_LOST > WRITE_FAULT >
   WT_COMPLETE.
6. **Identity re-check at WT start.** The scan takes
   minutes; before arming, the probe confirms the
   player is still in the resolved vehicle (guid +
   pointer + vtable + audio chain). On a swap it
   re-resolves (30 s bound) and, if the setting id
   changed, re-runs select + verify + snapshot against
   the same found-blocks list. No path reaches a drive
   with a stale target.

### Protocol (as built)

Scan → select + verify + snapshot → identity re-check
→ chain arm → siren ON muted (native drives), 3 s
settle → **BEFORE** sequencer snapshot → **THE WRITE**
→ 3 s hold (≥10 beats at 220 BPM) → **AFTER** → siren
OFF, engage-poll (0,0), 2 s settle → ON muted again,
engage-poll (1,0), 3 s → **REENGAGED** (the flipped
word is still in place) → restore W0 + readback →
cleanup drives (off + unmuted) + confirm poll. Each
snapshot saves the full 0x190 block
(`wt-block-<phase>.bin`) + 0x400 of host context
(`wt-host-<phase>.bin`) and records observed
(siren, audio), the audio flags word, veh+0x84c, the
beat number/clock, light-0's mask + time words in both
families (A1 +0x54/+0xA4, A2 +0xBC/+0x10C) and both
families' live-entry counts; the wtlog carries all 20
words of all four arrays per snapshot. Stage posts
keep the feed narrated throughout; hands off until
the completion post.

### Interpretation (offline — the three-way table)

Light 0 is a member of exactly one mask family per
snapshot in runs 3–5's decode; "reflects the zero
word" means: in that family, light 0's mask entry is
0 at every beat where the family's other live entries
keep one-hotting (equivalently, the live count drops
by one / entry 0 stays dark), while BEFORE showed it
live.

| BEFORE | AFTER | REENGAGED | Reading | §6 consequence |
|---|---|---|---|---|
| L0 live | **L0 dark, others live** | (either) | **LIVE-READ** — the sequencer reads the global table per beat | Criteria 3+4 CLOSE; adoption step = none; the §5k contract stands as written |
| L0 live | L0 live (unchanged) | **L0 dark, others live** | **COPY-AT-APPLY** — the block is copied per vehicle at siren-apply; the re-engage picked the flipped word up | Criteria 3+4 close with the contract amended: a re-engage / re-apply step is part of every adoption |
| L0 live | L0 live | L0 live | **NEITHER** — the consumer reads a further copy (or the written block is not the consumer's block) | Criteria stay open; the §5i block-writer trace is forced, now keyed on +0x0C/+0x20/+0x38 against the verified block address |
| — | snapshot missing / chain broke mid-run | — | Inconclusive run | Verdict + wtlog say where; re-run, do not interpret |

Shared-table caveat for the reading (unchanged from
§5k): while the word stands flipped, EVERY vehicle on
setting 13 (police + sheriff, AI included) shares the
table — the flip is restored in-probe within ~10 s,
but a PASS still proves a global write, not a
per-vehicle one. That is criterion 4's Phase 2 design
question, not a run-8 defect.

### Run protocol (StarkillerVv)

Stock SHVNX v1.1. Install ONLY `routeb_wt_v7.nro`
among routeb probes. Marked **Stanier**, driver's
seat, engine on, hands off from the first WT v7 post
until the completion feed post (the scan takes minutes;
the probe nags if no vehicle is found, and re-checks
identity itself before arming). Then send back:
`routeb-diff-verdict.txt`, `routeb-diff-wtlog.txt`,
`routeb-diff-scanlog.txt`, `routeb-diff-scanlog-cand.txt`,
`scanregions*.txt`, `wt-setting.bin`,
`wt-block-before/after/reengaged.bin`,
`wt-host-before/after/reengaged.bin`.

### Analysis protocol (offline, on the returned files)

1. Verdict first: final WT verdict, `wt_scan_proven`,
   `blocks_found` (table located this boot), verify
   fields (all 20 colors matched, W0 sane), write
   readback == 0, `restored=yes` — a run whose restore
   failed is triaged before any interpretation.
2. Per snapshot: light 0's family membership from
   BEFORE; entry-0 words + live counts across
   BEFORE → AFTER → REENGAGED; score against the
   three-way table above.
3. Cross-check the sequencer snapshots against
   `wt-setting.bin` (the block as verified) and the
   beat clocks (≥10 beats between BEFORE and AFTER).
4. Report the outcome to StarkillerVv; only then is
   Phase 2 proposed (or the §5i trace, if forced).

## 5m. Run 8 (probe v7) — WT_CHAIN_FAIL: the experiment never
ran; nothing written, nothing driven; criteria 3+4 UNSCORED

Files in `routeb-diff/run8/` (40 files, Drive folder
`1pzX94WDAgUusGm5VxyVso4YRTZ1yjRRP`). StarkillerVv
reported two things about this run: (a) "run did finish
but no lights or anything" and (b) "since a couple of
version, i dont have text feedback telling me whats
happening with the probe". Both reports are borne out
by the evidence; see items 3 and 5.

### 1. Integrity — and the restore question, first

**Nothing was written, so nothing needed restoring.**
`write_done=no`, `restore_attempted=no`, verdict
`WT_CHAIN_FAIL`. The single target word (setting 13,
light 0 FlashSeq at 0x72e04ecd24) was never stored to —
the run's only contact with it was reads. `restored=no`
in this verdict means "no restore was performed", NOT
`RESTORE_FAILED` (a distinct verdict, not this one).
Run 8 left the console's memory exactly as it found it.

Everything up to the failure was green:

- Base attempt 1, quorum5, `host_would_match=yes`.
  Resolution **exact, attempt 1, wait 0 ms** (he was
  already in the car when the fiber reached resolution);
  tags 0x02/0x02; model `police`, setting 13.
- **Scan proven.** Recomputed by hand from the
  populated fields: readable 2,869,202,944 − module
  75,358,208 − own 16,384 = scannable 2,793,828,352 =
  bytes_scanned = bytes_regions_scanned; **100.00% of
  scannable, 97.37% raw**; regions 1465 scanned + 20
  module + 2 own + 556 unreadable = 2043;
  `chunks_abandoned=0`, `accounting_check=yes`. Same
  dead-field warts as run 6.1 (`bytes_total` /
  `bytes_processed` = 0; `bytes_skipped` /
  `bytes_unreadable` are modular plug values) — every
  check runs on the populated fields.
- **The §5k record-store defect is FIXED, confirmed in
  the data:** `cand_strong_records=26` of 26,
  `cand_strong_overflow=0`; the found-blocks list is
  complete, with addresses.
- **Table located — second boot, addresses recorded.**
  The F2 table sits in region 1137: nine blocks at
  0x5E8 pitch from id 1 @ 0x72e04e85dc to **id 13 @
  0x72e04eccbc** (id 12 → 13 is exactly one pitch; the
  id-3 pitch between ids 2 and 4 shows as a two-pitch
  gap, matching §5k's geometry). Setting 13 selected
  from the found list (`wt_block_source=found`,
  `wt_multi_copy=no`). A second structure was noted,
  not chased: an F1 contiguous cluster in region 939 —
  16 color arrays at 0x60 pitch, ids with repeats
  (1×5, 13×2, 12×2) — not the settings table's
  geometry; identity unknown, no conclusion drawn.
- **Verify gate PASSED end-to-end** — the §5k
  contract's front half, exercised in full for the
  first time: header count 20 / id 13 / BPM 220; colors
  **20/20 byte-exact** (wtlog lists stored vs expected
  for every light); W0 = 0x55555555 recorded;
  `wt_write_addr = block + 0x68 = 0x72e04ecd24`;
  block snapshot saved (`wt-setting.bin`, 1512 B) and
  independently re-verified offline in this analysis:
  header 20/13/220, light-0 FlashSeq 0x55555555,
  lights 1–3 = 0xAAAD552A / 0x5555552B / 0xAAAAAAB5,
  exactly §5k's decode.
- **Chain arm FAILED.** `chain_comp = chain_host =
  chain_block = 0x0`, `chain_ok=no` → `WT_CHAIN_FAIL`,
  before any drive, per §5l discipline 3. By code, the
  caller records `chain_*` **only on success**, so the
  failing hop is not localizable from the run's files
  (item 4).
- Timeline: the wtlog was generated at **game_timer
  4051** (the chain fail); the verdict's 93,306 is
  IdleForever's 5 s refresh after the fact. The whole
  active protocol — base, instant resolution, the full
  2.79 GB scan, select + verify, ONE chain-arm attempt
  — completed within ~4 s of game timer. No settle, no
  retry (see item 4, suspect S1).

### 2. Interpretation — inconclusive by §5l's own table

No sequencer snapshots exist: `seq before/after/
reengaged done=no`, and no `wt-block-*` / `wt-host-*`
files were produced. The flipped word was never
written, so BEFORE / AFTER / REENGAGED carry no signal.
This is §5l's fourth row (chain broke → do not
interpret). **Criteria 3 and 4 are UNSCORED — not
"neither".** They stand exactly where §5k left them:
criterion 3's question (live-read vs copy-at-apply)
untouched; criterion 4's contract stated but its
adoption element still open. **Gate remains 2 of 4.**
The FINAL Phase 2 write contract is therefore not
restated here — §5k's stated contract remains the
draft, pending a scored run.

### 3. The "no lights" report — he is exactly right

Code order in `Run()`: the chain arm precedes every
drive; on failure the probe posts `WT_CHAIN_FAIL` and
idles. `SET_VEHICLE_SIREN` was never called in run 8 —
no drive polls ever ran, `cleanup_engaged=na`. No
lightbar activity could have occurred at any point in
the run. This is not a muted-semantics subtlety and
not a perception gap: his observation is the chain
fail's human-visible signature, and §5l's safety
discipline ("if the outcome cannot be read, the
experiment is blind and does not run") worked exactly
as designed — at the cost of the run.

### 4. Why the chain failed — ranked suspects

The failing hop is unrecorded (see the recording gap
below), so these are ranked, not proven:

- **S1 (leading) — arm attempted exactly once, ~4 s
  (game timer) after the fiber started, immediately
  post-scan.** In runs 3–5 the chain was first read at
  the off1 snapshot — after the ~10 s arming settle and
  the baseline drives, tens of seconds after
  resolution, in a settled car. Run 8 armed in a
  session where resolution succeeded on attempt 1 with
  the player already seated (the vehicle plausibly
  still initializing). If `veh+0x48`'s component or the
  `*(comp+0x30)` host is populated during vehicle
  initialization, a single early attempt fails at hop
  1 — consistent with `chain_comp = 0x0` (a hop-1
  failure leaves even comp unrecorded), though the
  recording cannot prove the hop.
- **S2 — the +0x30 hop landed on the sibling host.**
  Run 5 proved a sibling host hangs off the component
  (+0x20) carrying a distinct 0x100-byte block of the
  same family. If the two hosts' allocation order
  varies per boot, v7's +0x30-only walk could read the
  sibling and fail the vtable check
  (main+0x2ED37E8). Speculative; presents identically
  (all-zero chain fields).
- **S3 (weakest) — a checked header field varied.**
  The checked fields (size 0x190 at +0x04, flags
  0x08000001 at +0x0C, self low bits at +0x00) were
  stable across runs 3–5; only the unchecked +0x08
  varied (0xA0 vs 0x180). No evidence this boot was
  different.

**Recording gap (independent defect):**
`LocateSeqBlock` collapses eight checks into one bool
and the caller stores `chain_*` only on success — a
chain fail carries zero localization. Any successor
must record the failing hop and the observed words.

### 5. Feed narration audit (his report b) — a design
regression in the v6 line, not a native regression

- **The post path is byte-identical.** `Notify()` in
  src3 / src5 / src6 / src61 / src7 is the same three
  calls (`BEGIN_TEXT_COMMAND_THEFEED_POST("STRING")`,
  `ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME`,
  `END_TEXT_COMMAND_THEFEED_POST_TICKER(false,
  true)`), built against the same `$SHVNX/include`.
  No other FEED native appears in any probe source —
  there is no `THEFEED_REMOVE_ITEM` in the line, so
  the lspdnx NotifyDoor collision theory is dead
  (lspdnx retires only its own door handle, and v3–v5
  narrated fine alongside the same lspdnx build).
  Text construction, hashes, ticker flags: unchanged.
- **What changed is cadence and gating.** v3–v5's
  `PromptWait` re-posts its stage line **every 3 s**
  through every wait, and the waits are long (arming
  settle, per-state holds, the 5 s vehicle-wait nag) —
  across a run the feed is re-posted continuously; at
  almost any glance a live ticker is on screen. The
  v6 line replaced that with **one-shot stage posts**
  plus a scan-progress post every **10 s of game
  time**; the 3 s re-post survives only inside v7's
  `WtWait`, which run 8 never reached.
- **Run 8's actual post inventory** (the code path
  taken): exactly five one-shot posts — "starting",
  "vehicle resolved - scanning next", "scanning for
  the settings table - hands off", "setting block
  VERIFIED - write-test arming", "WT_CHAIN_FAIL -
  nothing driven, nothing written". The first three
  fired back-to-back in the opening moments (base
  attempt 1, resolution attempt 1) — during world
  load/fade, before the feed HUD can be assumed up;
  posts spent there are simply lost. **Zero** progress
  posts fired: the scan's whole game-time span ended
  by timer 4051 and the 10 s progress gap was never
  crossed. The 5 s vehicle-wait nag never fired (he was
  already in the car). The terminal post fired once.
  His "no text feedback" is the accurate description
  of what this design puts on a screen.
- The same shape explains run 6 ("no message appears",
  then posts caught late) and run 6.1: the scanner
  line's narration is sparse by construction, and its
  one repeating post is cadenced at 10 s of game time
  against scans that take ~4 s of it.
- What the files cannot do: prove any single post
  rendered. They prove attempts (stage progression);
  display is the console's side of the contract.

**Fix spec — feed (future instruments, spec only):**

1. Every stage line re-posts every ≤3 s for as long as
   the stage lasts (the v3 `PromptWait` pattern),
   including a standing "current stage" banner on a
   3–5 s cadence from `Run()` start to terminal state.
2. The terminal verdict line re-posts every 3 s for
   ≥30 s before `IdleForever`.
3. No posts are spent during load: the first banner
   waits until the player ped exists / resolution has
   begun, and repeats.
4. Progress posts cadence ≤5 s of accumulated WAIT
   (wall) time, with the first one fired immediately
   at scan start.
5. Every `Notify` attempt is logged (game_timer +
   text) into the run log, so "attempted" is auditable
   against "seen" next time.

**Fix spec — chain arm (future instruments, spec
only):**

1. Retry `LocateSeqBlock` every 500 ms for up to 60 s
   (banner re-posting meanwhile) before declaring
   `WT_CHAIN_FAIL` — matching the runs 3–5 timing in
   which the chain was always found.
2. Record per-hop observations on failure (the
   veh+0x48 word, comp+0x30 word, host vtable word,
   block header words) in verdict + wtlog.
3. Accept the sibling host as a fallback hop (try
   comp+0x20 as well as comp+0x30); the header
   verification is the real gate, not the slot.
4. Otherwise re-run this experiment unchanged: the
   scan / verify / write / restore discipline was
   validated end-to-end by this run's front half.

Nothing was built in this round.

## 5n. Probe v7.1 — the write-test, re-armed (built 2026-10-18; awaiting run 9)

v7.1 is v7 with exactly the two §5m defects fixed — the
experiment itself is unchanged: scan → verify gate →
snapshot block + W0 → chain arm → siren on muted → BEFORE →
one-word write (0x00000000 at block +0x48+0x20) → AFTER →
re-engage → REENGAGED → restore FIRST on every exit path →
cleanup. Fork: `routeb-diff/src71/` + `build-v71.sh` →
`build71/routeb_wt_v71.nro` — **98,304 B, SHA256
`e58c194358bec033f991b9d46c8bfbfed609b3a8e9105261974c7fb24b1b8c73`,
ModuleId `b58f522b10759c6cad2d55e631875132355eec8c`;
fingerprint audit 5/5 PASS, signature audit 9 settings × 20
colors PASS, post-checks PASS, byte-identical across
rebuilds.** v1–v7 untouched (v7's NRO still hashes
`4e997ff0…`). Probe id `wt71`; verdict/banner strings
"routeb wt v7.1" / "WT v7.1:"; output files keep the
`routeb-diff-` prefix.

### Delta 1 — the chain arm (retry + record + sibling fallback)

- **The arm polls.** Run()'s single `LocateSeqBlock` call
  is now a poll: one attempt every 500 ms, up to 120
  attempts (~60 s), under a standing "write-test arming"
  banner. Run 8's leading suspect (S1: the single attempt
  fired ~4 s after fiber start, before the component/host
  had populated — runs 3–5 always read the chain after a
  ~10 s settle) is answered by patience, not by a longer
  fixed delay: the first attempt still fires immediately,
  so a chain that IS ready arms exactly as fast as v7's.
- **Every attempt is recorded.** `LocateSeqBlock` is now a
  two-hop walk (`TryChainHop`) that writes each observed
  word into `g_wt` as it goes — on failure as well as
  success (run 8's recording gap is closed). Verdict +
  wtlog carry: `chain_via` (comp+0x30 / comp+0x20 / none),
  `chain_attempts`, `chain_wait_ms`, `chain_fail_hop`
  (0 none, 1 veh+0x48 unreadable/zero, 2 host pointer
  unreadable/zero, 3 vtable mismatch, 4 block header
  mismatch/unreadable — on total failure, the DEEPER of
  the two hops' stages), `chain_veh48`, `chain_host30`,
  `chain_vt30`, `chain_host20`, `chain_vt20`, and the
  candidate block header words `chain_hdr0/4/8/c`. The
  wtlog additionally embeds a per-attempt journal
  (`chain attempt N t=… OK via=… / fail_hop=…` + the same
  words), so the arm's whole 60 s is reconstructible.
- **Sibling fallback.** If the comp+0x30 hop fails,
  `TryChainHop` tries comp+0x20 (run 5's same-family
  sibling host; §5m suspect S2) under the SAME checks —
  the host vtable (main+0x2ED37E8) and then the block
  header verification (0x190 at +0x04, 0x08000001 at
  +0x0C, self-pointer low bits at +0x00) remain the real
  gate for whichever host is used; a sibling carrying the
  0x100-byte family block fails the header check and the
  fallback honestly fails with it. `chain_via` records
  the winning hop. `SnapshotSeq` uses the same
  `LocateSeqBlock`, so per-phase snapshots gain the same
  fallback + recording (their observed words land in the
  same evidence fields; `chain_attempts`/`chain_wait_ms`
  are arm-only).

### Delta 2 — feed narration (the standing banner)

Implements §5m's five-point fix spec; `Notify()`'s native
path is byte-identical to v7's (the same three calls,
proven since v1) — cadence and audit only:

1. **Standing banner.** Stage lines are set via `Banner()`
   and re-posted every ≤3 s for the stage's duration
   (`BannerTick()` inside the base-search loop and the
   chain-arm wait; `WtWait`'s existing 3 s re-post covers
   the drive phases; the resolver's no-vehicle nag drops
   from 5 s to the same 3 s cadence). Terminal lines are
   banners too (fix 2): `IdleForever` re-posts the banner
   every 3 s for the first 30 s, then flushes the wtlog
   once more and falls back to v7's 5 s verdict refresh.
2. **No posts during load (fix 3).** Run()'s first banner
   waits until `PLAYER_PED_ID()` exists (500 ms poll,
   120 s bound, then proceeds regardless).
3. **Progress (fix 4).** Scan progress cadence 10 s →
   ≤5 s, and the FIRST progress post fires immediately at
   scan start (`g_scanFeedPrimed`, reset by
   `ExecuteScan`). All cadences read the game timer, the
   line's only clock.
4. **Every attempt journaled (fix 5).** `Notify()` logs
   `feed t=<game_timer> "<text>"` into `g_feedlog` before
   posting; the wtlog embeds the journal (appending stops,
   flagged `feed_log_truncated`, before 40 KB so the
   wtlog stays under its 64 KiB save cap), and verdict +
   wtlog carry `feed_posts` (total attempts). Attempted
   vs seen is now auditable from the returned files.

### Unchanged, deliberately

The scanner / exclusion / accounting / coverage proof,
the record-store fix, the strict resolver, target
selection, the verify gate (header 20/id/220 + 20 colors
byte-exact → `NO_WRITE_UNVERIFIED`), the one-word write +
readback, restore FIRST on every post-write exit path,
and the verdict precedence (RESTORE_FAILED >
WT_VEHICLE_LOST > WRITE_FAULT > WT_COMPLETE) are v7's,
byte-for-byte in behavior. §5l's interpretation table
scores run 9 exactly as it would have scored run 8.

### Run protocol (StarkillerVv)

Stock SHVNX v1.1. Install ONLY `routeb_wt_v71.nro` among
routeb probes. Marked **Stanier**, driver's seat, engine
on, hands off. He should now SEE a standing banner the
whole run: "starting" → "vehicle resolved" → "scanning…"
(progress posts from 0%) → "setting block VERIFIED" →
"write-test arming" (up to 60 s while the chain poll
retries) → the drive-phase lines (siren ON muted → BEFORE
→ flip → AFTER → re-engage → REENGAGED) → the terminal
line, which keeps re-posting for 30 s. Then send back:
`routeb-diff-verdict.txt`, `routeb-diff-wtlog.txt`,
`routeb-diff-scanlog.txt`, `routeb-diff-scanlog-cand.txt`,
`scanregions*.txt`, `wt-setting.bin`,
`wt-block-before/after/reengaged.bin`,
`wt-host-before/after/reengaged.bin`.

### Analysis protocol (offline, on the returned files)

1. §5l's protocol, unchanged (verdict → restore check →
   per-snapshot light-0 scoring against the three-way
   table).
2. Chain evidence, new in v7.1: `chain_attempts` /
   `chain_wait_ms` say how long the arm actually took;
   `chain_via` names the winning hop (a comp+0x20 win
   confirms suspect S2's boot variance; a comp+0x30 win
   after many attempts confirms S1's settle theory). On
   a repeat `WT_CHAIN_FAIL`, `chain_fail_hop` + the
   recorded words + the per-attempt journal localize
   the hop — the §5i block-writer trace then starts
   from evidence, not suspects.
3. Feed audit, new in v7.1: the wtlog's `feed` journal
   is the attempted list (with game timers); compare
   against what was seen on screen. A post attempted at
   a sane timer but never seen is the console/HUD side
   of the contract, no longer the probe's cadence.

## 5o. Run 9 (probe v7.1) — WT_CHAIN_FAIL again, but localized to one constant: the base-convention collision (2026-10-18)

Run 9's files arrived in the same Drive folder as run
8's, contents swapped in place under identical names —
the verdict in the folder is run 9's own (`probe=wt71`,
fresh boot, `main_base=0x798c805000`, vehicle_guid
0xdd02). Headline: **the experiment still has never
run** — but for the first time the failure is localized
to a single constant with exact arithmetic, and §5m's
suspect list is fully disposed. Nothing was written,
again (`write_done=no`, `restore_attempted=no`;
`restored=no` = no restore performed, not a failed
one). The console's memory is untouched.

### 1. Integrity — the front half passes a third time

- Base attempt 1, quorum5; resolution exact on attempt
  1 (police / setting 13, tags 0x02/0x02).
- Scan materially complete: `coverage_x100=9999`
  (99.99% of the scannable set; one chunk abandoned,
  24,576 B), `accounting_check=yes`; regions
  1478 scanned + 20 module + 2 own + 571 unreadable
  = 2071. The §5k record-store fix holds under the
  scanner's full flood: `cand_strong=34`,
  `cand_strong_records=34`, overflow 0.
- The table was located WITH addresses
  (`wt_scan_proven=yes`, `blocks_found=17`): the nine
  canonical blocks in region 110 — setting 13's block
  at **0x25e66a9aec**, source=found — plus secondary
  copies the found list recorded in two other regions
  (not needed by the experiment).
- The verify gate passed in full: header count
  0x14 = 20, id 0xd = 13, BPM 0xdc = 220, colors
  20/20 byte-exact. **W0 = 0x55555555** recorded;
  `wt_write_addr=0x25e66a9b54` = block + 0x48 + 0x20
  (re-added offline: exact). Setting block snapshot
  saved (`wt_setting_saved=yes`).
- `feed_posts=33` — the banner fired and journaled
  (the attempted-vs-seen audit runs off the wtlog at
  analysis time, per §5n).

### 2. The failure — hop 3, both hops, 120 times

`verdict=WT_CHAIN_FAIL`, `chain_ok=no`,
`chain_via=none`. The v7.1 evidence fields v7 lacked
did their whole job:

- `chain_attempts=120`, `chain_wait_ms=68007` — the
  arm polled for the full ~68 s and failed identically
  every time. **§5m suspect S1 (single early attempt,
  unsettled car) is DEAD.**
- `chain_fail_hop=3` — the vtable check.
- `chain_veh48=0x25e83c1e50` — the component pointer
  read fine. `chain_host30=0x25e7f78350` with
  `chain_vt30=0x798f6d37e8`; `chain_host20=0x25e7f91350`
  with `chain_vt20=0x798f6d37e8` — **BOTH hosts
  present, both carrying the SAME vtable.** §5m
  suspect S2 (the +0x30 hop landed on the wrong
  sibling) is dead in its original form: the sibling
  WAS tried, IS the same class, and fails the same
  check.
- `chain_hdr0/4/8/c` all `0x0` — the block header was
  never read. The walk aborts at hop 3, so S3 (header
  variance) is moot: the header gate was never
  reached in either failed run.

### 3. Root cause — the arithmetic

- Probe `main_base` (the fingerprint base, the matched
  type-3 region's base) = `0x798c805000`.
- Recorded host vtable − fingerprint base:
  0x798f6d37e8 − 0x798c805000 = **0x2ECE7E8**.
- The probe demanded `mainBase + 0x2ED37E8`
  (`kSeqVtableOffset`, taken from this doc's
  "host vtable main+0x2ED37E8", §5e/§5g).
- Delta: **exactly 0x5000**.
- Run 9's own scan groups pin the geometry: group 0 =
  0x798c800000..0x798c805000 — the ELF image (first
  LOAD segment) starts 0x5000 BELOW the fingerprint
  base. And 0x798f6d37e8 − 0x798c800000 =
  **0x2ED37E8**: the doc's value is exact — against
  the IMAGE base.

**The doc's capture-derived RVAs are ELF-image-base-
relative; every probe-native constant is fingerprint-
base-relative.** The analyst-side "main" (§5c–§5k: the
host vtable 0x2ED37E8, the component vtable
0x2EB3500) names the image base; the probes' `mainBase`
names the fingerprint base 0x5000 above it. v7 baked
the doc value verbatim into a fingerprint-relative
equality check (§5l build note: the three missing
constants were "defined from §5k values"), and the
check could never pass — **the hosts in runs 8 AND 9
were the right objects all along.** Run 8 almost
certainly died of the same constant (its chain was
unrecorded, so this is inference for run 8, proof
for run 9).

### 4. Interpretation — unscored, a second time

By §5l's own table this is NOT the "neither" arm:
no write was attempted, no snapshot was taken, the
live-read vs copy-at-apply question is untouched.
**Criteria 3 and 4 remain UNSCORED; the gate stands
at 2 of 4; Phase 2 does not start.** What run 9
bought is the end of the chain-arm unknown: every
element of the locator is now verified on hardware
except the equality constant itself, and that is a
one-line fix.

### Standing note — TWO BASE CONVENTIONS (read before reusing any RVA from this doc)

- **IMAGE base** = the ELF's first LOAD segment =
  the start of the scanners' module group 0.
  **FINGERPRINT base** = the probes' `mainBase` = the
  base of the matched 0x29f0000 type-3 region =
  **image base + 0x5000** on this binary.
- Analyst/capture "main+0x…" values in this doc are
  IMAGE-relative. Probe source constants are
  FINGERPRINT-relative. **Convert image → fingerprint
  by subtracting 0x5000** (and fingerprint → image by
  adding it).
- The convention attaches to WHO computed the number,
  not to the number: values the probes printed
  themselves are fingerprint-relative (e.g. the diff
  line's snap-log `vehicle_vtable_rva` =
  vehVtable − mainBase: run 3's 0x2F3BD50 is
  fingerprint-relative; its image-relative twin is
  0x2F40D50). When in doubt, recompute from an
  absolute address recorded in the same file.
- **Audit of every other base-relative value the
  probe line relies on** (src71, done with this fix):
  `kGuidPoolOffset` 0x3e62f10 — fingerprint-relative,
  hardware-proven since probe v5's SUCCESS (exact
  resolution in every run since) — CHECKED, no
  conversion. The five fingerprint sites (0x2633e40,
  0x2635d08, 0x2634444, 0x26332dc, 0x1020480) —
  fingerprint-relative by construction; the build
  audit triple-checks source == profile == ELF bytes
  — CHECKED. `kMainImageSpan` 0x3f00000 — a span bound
  for range checks, not an address — CHECKED,
  convention-free in effect. The CVehicle vtable has
  NO equality constant in the probe (the resolver
  range-checks it against the image span) — no
  collision possible. Every remaining offset in the
  chain and the write path (veh+0x48, comp+0x30,
  comp+0x20, host+0x170, veh+0x860, audio+0xa0, table
  pitch 0x5E8, record words +0x20/+0x0C/+0x38) is
  object-relative — convention-free. **Conclusion:
  `kSeqVtableOffset` was the only doc-derived
  absolute RVA baked into the probe as an equality
  constant, and §5p's v7.2 corrects it.**

## 5p. Probe v7.2 — the write-test with the vtable constant corrected (built 2026-10-18; awaiting run 10)

Fork of v7.1: `routeb-diff/src72/` + `build-v72.sh` →
`build72/routeb_wt_v72.nro` — **98,304 B, SHA256
`32b2bd78886cddf91b376288957a75eb6fe96a04d44f45f561fd1c7d61373d53`,
ModuleId `13cd5490f4ff7bacfb9790f830ee01743bd477a7`;
fingerprint audit 5/5 PASS, signature audit PASS,
post-checks PASS, byte-identical across rebuilds.**
Probe id `wt72`. All prior versions untouched
(v7.1's NRO still hashes `e58c1943…`).

The complete delta vs v7.1 (mechanical diff): ONE
constant — `kSeqVtableOffset` 0x2ED37E8 →
**0x2ECE7E8** — plus its derivation comment (both
conventions, the run-9 arithmetic, the standing rule),
the chain-anatomy comment restated in the corrected
convention, and the version strings (probe id, file
headers, banner texts). `svc.s` is identical; the
experiment and all other machinery are v7.1's,
byte-identical in behavior. **The block-header
verification (0x190 / 0x08000001 / self-pointer at
host+0x170) is unchanged and remains the second,
independent gate** — a wrong host that somehow matched
the vtable still cannot arm without the sequencer
block's own header.

Compiled-code spot check: v7.2's ELF contains the
u32 0x2ECE7E8 and NOT 0x2ED37E8 (v7.1's ELF: the
exact reverse), and the compare site materializes
`mainBase + 0x2ECE7E8` (mov/movk + add) — the shipped
binary compares against the corrected value, not
merely the source.

Run protocol: unchanged from run 9's (stock v1.1,
ONLY v7.2 among routeb probes, marked Stanier,
driver's seat, engine on, hands off; same file set
back). The expected difference is at the arm: both
hops' vtables now match the check, so the arm should
succeed within the first attempts — `chain_via`
records which hop (comp+0x30 / comp+0x20) won — and
the driven phases finally run: siren ON **muted** —
lightbar flashing, no sound — through BEFORE /
AFTER / REENGAGED, one word flipped and restored
in between.

## 5q. Run 10 (probe v7.2) — WT_COMPLETE: the write ran, the
restore landed, and the sequencer reads the table LIVE;
criteria 3+4 CLOSE — gate 4 of 4 (2026-10-18)

### 1. Integrity — and the restore question, first

- verdict=**WT_COMPLETE**, detail=none, wt_phase_lost=none.
- **Restore: restore_attempted=yes, restored=yes,
  restore_readback=0x55555555** — the flipped word
  (setting 13, light 0's FlashSeq, at 0x41c8253784)
  stood only between the write (game timer ≈6869,
  immediately after the BEFORE capture) and the restore
  that follows the REENGAGED snapshot (timer 15272) —
  roughly eight seconds of game time — and was then
  written back and read back as the exact original W0.
  cleanup_engaged=yes. The console is left exactly as
  found; nothing else was written at any point (one
  word, one address, per the §5l discipline).
- All three states engaged muted as designed
  (siren=1, audio=0, veh+0x84c=0x104000, audio flags
  0x220087620001 throughout).
- Front half, fourth consecutive pass: base attempt 1
  (quorum5, fps byte-exact); vehicle resolved attempt 1
  (guid 0xc102, `police`, setting 13); chain armed
  **attempt 1** (chain_attempts=1, wait 0 ms) —
  vt30 = 0x72c8ed37e8 = fingerprint base 0x72c6005000
  + **0x2ECE7E8**, the §5p-corrected constant confirmed
  live; chain_block = host+0x170 = 0x41c920e900,
  header verified (self-low 0xc920e900, 0x190, 0x180,
  0x08000001). One recording wart, immaterial: the
  wtlog's attempt journal labels the win
  "via=comp+0x20" while the verdict's final fields say
  comp+0x30 — this boot both component slots held the
  SAME host pointer (chain_host20 == chain_host30 ==
  0x41c920e790); one host, one block, either way.
- File-shape note: `wt-block-<phase>.bin` are the
  **sequencer** block captures (0x190 B; verified
  byte-identical to `wt-host-<phase>.bin`[+0x170 …
  +0x400] in all three states), per §5l's as-built
  protocol. The settings block has no per-state file
  captures; its state across the run is attested by
  wt-setting.bin (the pre-write 0x5E8) + the verdict's
  write/restore readbacks + the REENGAGED sequencer
  behavior (§3), which is itself a readout of the
  flipped word still standing at fresh apply.

### 2. Scan + selection (this boot's table)

- Scan materially complete: scan_complete=yes,
  coverage **100.00%** of the scannable set
  (2,801,999,872 B scanned; raw 97.38%),
  accounting_check=yes, chunks_abandoned=0,
  regions_done 2095/2095.
- blocks_found=9, all in region 245, ascending ids
  1, 2, 4, 5, 6, 7, 8, 12, 13 at **0x5E8 pitch**
  (id2−id1 = 0x5E8; id4−id2 = 0xBD0 = two pitches,
  non-fleet id 3 between them; id13−id12 = 0x5E8) —
  the §5k geometry reproduced on a third boot. The
  verdict's F2 candidate records corroborate: each
  block's aux pointer = block + 0x48.
- Selected: id 13 (the car's model_setting_id),
  block **0x41c825371c**, source=found,
  multi_copy=no. Verify gate passed: header count
  20 / id 13 / BPM 220, colors **20/20** byte-exact.
  W0 = 0x55555555; wt_write_addr 0x41c8253784 =
  block + 0x68 = block + 0x48 (first light record)
  + 0x20 (FlashSeq) — re-added offline, exact.
- wt-setting.bin parses as the §5k layout end to
  end: header record (20 / 13 / 220; pattern words
  +0x38 = 0x55555555, +0x3C = 0xAAAAAAAA), then 20
  records of 0x48 — RotationSeq 0xFFFFFFFF
  throughout, FlashSeq at +0x20, color at +0x38.
  Lights 0–13 carry the varied FlashSeq patterns;
  lights 14–19 carry 0xFFFFFFFF.

### 3. Sequencer decode — the three snapshots

Decoded offline from the wt-host windows (block at
+0x170) and cross-checked word-for-word against the
probe's own wtlog arrays and the verdict's seq
fields — full agreement everywhere. Clocks 3113 /
6290 / 2970 ms; beats **11 / 23 / 10**, each exactly
floor(clock × 220 / 60000) — the BPM fit is now
12-for-12 across four boots. BEFORE→AFTER share one
continuous clock (one engagement); REENGAGED's
clock restarted (fresh engagement). A3 headlight
pair = one-hot(beat) / one-hot(beat−1) as in §5g;
+0x18C = 0x000FC000 in all three states.

The identification the interpretation stands on —
a full-array phase fit, not entry-0 spot values.
Predicting each mask entry as the one-hot of its
record's most recent ON beat (step = engagement-
relative beat; ON iff bit (31 − step mod 32) of the
record's FlashSeq in wt-setting.bin is set), with
A2 slots in record order over lights 0–13 and A1
slots over lights 14–19 (the six all-ones records —
A1 shows one-hot(current beat) in every state, as
an all-ones sequence must):

- **BEFORE** (beat 11): A2 **14/14** exact, A1
  **6/6** exact, time cohorts joint (stamp 0x6115
  for lastON=11, 0x6012 for lastON=10). Light 0 ↔
  A2 slot 0: mask one-hot(11) = 0x100000, stamp
  0x6115.
- **AFTER** (beat 23, SAME engagement, flip
  standing since ≈beat 11): slots 1–13 fit the
  original words **13/13** (masks one-hot(23) /
  one-hot(22); stamps 0x6deb / 0x6cea). **Slot 0
  is the unique exception in either array: mask
  0x100000, stamp 0x6115 — byte-identical to
  BEFORE.** Every other live entry advanced;
  entry 0 did not move for twelve beats.
- **REENGAGED** (beat 10, fresh engagement, flip
  still standing): slots 1–13 fit the original
  words **13/13** on the restarted clock. **Slot
  0 = 0 / 0; a2_live 14 → 13** — the entry was
  never initialized. A1 6/6, untouched throughout:
  the write's effect is confined to exactly one
  channel of exactly one light.

### 4. Interpretation — LIVE-READ (§5l table, row 1)

- **COPY-AT-APPLY is falsified by AFTER alone.**
  Playing a per-vehicle copy taken at engagement,
  light 0 (pattern 0x55555555 — ON at every odd
  beat) would have refreshed at beats 13, 15, …,
  23 and read one-hot(23) = 0x100 with the current
  stamp at AFTER. That is precisely what slots 6,
  9 and 13 do — the three OTHER lights carrying
  the identical word 0x55555555, an internal
  control group the table happened to ship: same
  pattern, unwritten records, normal tracking.
  Slot 0 froze at the flip instead. The freeze is
  tied to the written record, not the pattern.
- **The freeze IS the zero, in this writer's
  grammar.** §5l's row-1 gloss said "L0 dark";
  §5c's proven semantics are that an entry holds
  its last ON beat's mask+stamp and off-steps
  never clear it (the lag cohorts are exactly
  that). A zeroed sequence yields no ON step ever
  again, so mid-engagement the entry can only
  freeze at its last pre-flip state — observed,
  byte-exact — and at the next fresh apply it is
  never written at all: REENGAGED shows it dark
  (0/0, live 13), the form the gloss pictured.
  Both snapshots reflect the flipped word; neither
  is producible by a copy. (Recorded so the gloss
  is never re-read as requiring a literal 0
  mid-engagement: "reflects the zero" manifests
  as freeze-then-dark under this writer.)
- **NEITHER is excluded by REENGAGED:** a fresh
  engagement initialized 19 of 20 channels from
  this table and left dark exactly the one
  channel whose word stood flipped in it. The
  written block is the consumer's block.
- Conclusion: **the sequencer reads the global
  settings table live.** A write lands inside a
  standing engagement — no re-apply, no
  re-engage, no veh+0x84c toggle. Adoption =
  none. The §5i block-writer trace is not forced
  and stands down.

### 5. §6 gate evaluation (run 10) — 4 of 4

3. **Consumer — MET** (empirically, the §5k/§5l-
   sanctioned close). The consumer's read
   semantics are demonstrated by controlled
   experiment: one word flipped mid-engagement
   changed exactly one channel's behavior within
   that engagement (freeze), spared three
   same-word controls, and governed the next
   fresh engagement (dark). The sequencer reads
   the sequence words from the global table per
   beat; no per-vehicle copy sits in the
   playback path.
4. **Exact write — MET.** The §5k contract stands
   as written, plus the adoption clause the
   experiment existed to settle: **none**. The
   final contract is stated in §6.

**Gate: 4 of 4. Phase 1 of the Route B DLS build
is COMPLETE.** What remains is StarkillerVv's go:
Phase 2 — the DLS engine on this contract, reusing
the parked build's parser and carcols tables — is
proposed, not started.

## 6. Criteria for "proven write contract" (Phase 2 gate)

- [x] CVehicle offset of the siren-data block (or settings pointer),
      from snapshot pointer rows, stable across all four states.
      **Run 3 (§5c): MET for the block — `veh+0x48` → component →
      sequencer block at +0x600 (0x190 B), stable in all five
      states, layout decoded (BeatNumber, last-beat arrays).**
      **Run 4 (§5e): MET as amended — decode reproduced exactly
      (BPM fit 6/6 across boots, one-hot identity, tail words),
      but the within-window offset is boot-dependent (+0x600 →
      +0x5A0) and no captured pointer references the block; the
      proven locator is the block's self-describing header
      (self-pointer + 0x190 + 0x08000001) inside the component
      window — discovery, not a fixed offset.**
      **Run 5 (§5g): MET, strengthened and corrected — the
      block's home is the comp+0x30 host object (vtable
      main+0x2ED37E8) at host+0x170; the locator is the chain
      veh+0x48 → *(comp+0x30) → +0x170 plus header
      verification (addr-low self + 0x190 + 0x08000001).
      Run 4's in-window sighting was the host allocated
      in-span (host = comp+0x430). Decode exact a third boot
      (BPM 9/9).**
- [x] The settings instance recognized byte-exactly (§2) in a target
      snapshot, and its reachability chain named.
      **Run 3: NOT MET — zero hits in all level-1 windows; chain
      named to the component, final hop is level ≥2 (§5c).**
      **Run 4 (§5e): NOT MET — clean level-2 miss: zero hits in
      106 files (component at 0x2000 + 4 stable level-2 hops);
      component chain exhausted. Redirect: model-info chain
      (tgt-0020 / tgt-0828 outbound), probe v5 spec in §5e.**
      **Run 5 (§5g): NOT MET — clean level-3 miss: zero hits
      in 171 files (best prefix 0 in every form, all nine
      fleet settings, no header candidates); cumulative 362
      files / three boots / three levels. Scoped caveat: 9 of
      25 model-chain hops uncaptured (the v5 cap bound on
      tgt-0020's table; tgt-0828's four slots never
      attempted). Pointer-following over the captured graph
      is exhausted; the remaining theory is the global
      carcols table, whose instrument is probe v6 (process-
      map fingerprint scan, specced in §5g, not built).**
      **Probe v6: BUILT 2026-10-18 (see §5h); awaiting
      run 6.**
      **Run 6 (§5i): NOT MET — and the absence is NOT
      established either. The scan's module exclusion ran
      away (2 module groups chained over 2143 of 2167
      regions): only 16 regions / 79.4 MB of 2.92 GB
      readable (2.7%) were ever scanned. Zero strongs,
      zero F3, all 24 captures verified white-tail
      artifacts (SaltyNX core bitmasks; a bitfield buffer
      at the main image end) — nothing credible in what
      was covered, but the global table remains untested
      over 97.3% of the map, incl. the whole heap alias
      range. Next: v6.1 rescan with bounded chaining +
      coverage proof (§5i); a materially complete clean
      rescan — not this one — is what triggers the
      consumer-first route.**
      **Run 6.1 (§5k): MET — the v6.1 rescan was materially
      complete (coverage proof verified from the files:
      100.00% of the 2,815,422,464-byte scannable set, heap
      and main image included) and its strong captures
      contain the global table byte-exactly: nine settings
      (1, 2, 4, 5, 6, 7, 8, 12, 13) as full 20-light
      EmergencyLight blocks (0x48 records, color +0x38,
      sequence +0x20), ascending id order at 0x5E8 pitch,
      confirmed under §5g arms (a) and (c). The chain is
      an index binding — model sirenSettings id → block —
      which is why pointer-following never reached it.
      Address strategy per §5g: the plugin re-scans at
      boot. Caveat: the 26 strongs' records were lost to
      the 384-slot record store (content proven from the
      8 surviving captures; this boot's addresses not
      recoverable, and not needed).**
- [x] The per-frame consumer in the decompiled binary shown to read
      the sequence words (or the settings pointer) at those offsets.
      **(Closed empirically by the write-test, per the §5k/§5l
      terms — see the Run 10 annotation at the end of this
      criterion's list.)**
      **Run 3: NOT MET — words/pointer unlocated; block consumer
      not isolable from offset collisions (§5c).**
      **Run 4 (§5e): NOT MET — unattemptable without an instance
      address; unchanged.**
      **Run 5 (§5g): NOT MET — unchanged by the instance
      route. The block-writer route now has an exact handle
      (comp+0x48 → +0x30 chain, host vtable main+0x2ED37E8,
      block field offsets) but the attempt has not been made;
      it is the designated fallback if v6's complete scan
      comes back clean (§5g decision tree).**
      **Run 6.1 (§5k): NOT MET — the instance is now
      located, but the runs 3–5 pointer check cannot be
      executed (no address family recorded; the table's
      absence from the vehicle graph stands). The open
      question is precise: live per-beat read of the
      global table vs per-vehicle copy at apply time.
      Two continuations named in §5k: the empirical
      write-test (recommended — one flipped sequence word
      in setting 13 while the siren runs, block snapshots
      as the readout) and the §5i block-writer trace.**
      **Probe v7 (§5l): BUILT 2026-10-18 — the write-test
      itself (94,208 B, audits PASS). It answers this
      criterion empirically instead of by trace: AFTER
      reflecting the flipped word closes it as live-read;
      only REENGAGED reflecting it closes it as
      copy-at-apply; neither forces the §5i trace.
      Awaiting run 8.**
      **Run 8 (§5m): NOT MET — UNSCORED. The run died at
      the chain arm (`WT_CHAIN_FAIL`) before any drive;
      the flipped word was never written and no snapshot
      was taken, so the live-read vs copy-at-apply
      question is untouched — not answered "neither".
      The failure is unlocalized (the probe records the
      chain only on success); leading suspect is the
      single, immediate arm attempt (~4 s of game timer,
      no settle/retry, vs runs 3–5's settled reads).
      Successor fix spec in §5m (arm retry + per-hop
      recording + sibling-host fallback).**
      **Probe v7.1 (§5n): BUILT 2026-10-18 — v7 re-armed
      with that fix spec executed (60 s arm poll, per-hop
      recording, comp+0x20 sibling fallback) plus the
      standing-banner feed. Awaiting run 9, which scores
      this criterion by §5l's three-way table.**
      **Run 9 (§5o): NOT MET — UNSCORED, again. The arm
      polled 120× over 68 s and failed at hop 3 on BOTH
      hops, with the per-hop evidence recorded: both
      hosts present, both vtables =
      fingerprint+0x2ECE7E8, while the probe demanded
      fingerprint+0x2ED37E8 — the base-convention
      collision (doc analyst RVAs are image-relative;
      probe constants are fingerprint-relative;
      Δ = 0x5000 exactly; standing note in §5o). §5m's
      S1 and S2 are dead; the hosts were the right
      objects in runs 8–9 all along. Nothing written,
      nothing driven. Probe v7.2 (§5p) corrects the one
      constant; run 10 is the scoring run.**
      **Run 10 (§5q): MET — SCORED: LIVE-READ. The
      experiment ran end-to-end (WT_COMPLETE; restore
      readback exact). In AFTER (same engagement, the
      flipped word standing ~12 beats), light 0's A2
      entry froze byte-identical at its pre-flip state
      while the three other lights carrying the
      identical word 0x55555555 — and every other live
      entry — kept tracking it; in REENGAGED the
      channel initialized dark (0/0, a2_live 13).
      Copy-at-apply is falsified by AFTER; a further
      copy is excluded by REENGAGED. The sequencer
      reads the global table live per beat; criterion
      closed empirically, and the §5i block-writer
      trace stands down.**
- [x] The exact per-step write stated: which words, at which
      addresses relative to CVehicle, with what values, and what
      (if anything) must be re-triggered for the engine to adopt
      them.
      **Run 3: NOT MET — blocked on the two items above. Next
      experiment specified in §5c (probe v4: level-2 follow +
      0x2000 window on the component) — probe v4 built, see
      §5d; awaiting run 4.**
      **Run 4 (§5e): NOT MET — pattern source still unlocated.
      Gate stands at 1 of 4; Phase 2 does not start. Next
      experiment: probe v5 (model-info chain follow), spec in
      §5e — BUILT, see §5f; awaiting run 5.**
      **Run 5 (§5g): NOT MET — pattern source still unlocated;
      the derived block's location is now exact but writing
      it changes no pattern. Gate stands at 1 of 4; Phase 2
      does not start. Next experiment: probe v6 (process-map
      fingerprint scan), full spec in §5g — DESIGN ONLY,
      awaiting StarkillerVv's go; no build in this round.**
      **Run 6 pending: probe v6 was BUILT on
      StarkillerVv's go (see §5h) — 61,440 B, audits and
      post-checks PASS; awaiting the hardware scan. Gate
      remains 1 of 4 until the scan's candidates are
      triaged under the §5g confirmation standard.**
      **Run 6 (§5i): NOT MET — triage done: no candidate
      is credible (all white-tail weaks), but the scan's
      material coverage was 2.7%, so no write contract can
      be stated and the pattern source remains unlocated
      by default, not by evidence of absence. Gate stands
      at 1 of 4; Phase 2 does not start. Next experiment:
      v6.1 corrected rescan (§5i spec); consumer-first
      trace (§5i) is the standing fallback if that rescan
      completes materially clean.**
      **Probe v6.1: BUILT 2026-10-18 (see §5j) — sorted-
      table accounting, address-adjacency grouping with the
      32 MiB span cap and type-5 hard rule, mandatory
      coverage proof (scannable denominator, §5j note 3);
      awaiting run 7.**
      **Run 6.1 (§5k): NOT MET, contract now stated —
      DLS-derived sequence/color words written in place
      into the target id's global-table block (FlashSeq
      +0x20, RotationSeq +0x0C, color +0x38 per light
      record; block located by boot re-scan, addressed by
      id at 0x5E8 pitch; original 0x5E8 snapshotted for
      restore). Two open elements keep it unmet: the
      adoption/re-trigger step (= criterion 3's question)
      and the shared-table consequence to be weighed in
      the Phase 2 proposal (a write re-patterns every
      vehicle on the id — setting 13 covers `police` +
      `sheriff`, setting 1 five models; no per-vehicle
      repoint hook exists in the evidence). Gate stands
      at 2 of 4; Phase 2 does not start.**
      **Probe v7 (§5l): BUILT 2026-10-18, awaiting run 8 —
      the stated contract is now executable end-to-end
      under the verify-before-write + restore-first
      discipline; run 8 settles the one open element
      (adoption/re-trigger) empirically. Gate remains
      2 of 4 until the run is scored.**
      **Run 8 (§5m): NOT MET — UNSCORED; the run died at
      the chain arm before the write. Probe v7.1 (§5n)
      BUILT with the arm + feed fixes; run 9 is the
      scoring run. Gate remains 2 of 4.**
      **Run 8 (§5m): NOT MET — the contract's front half
      was exercised end-to-end for the first time and
      passed (boot re-scan located the table with
      addresses recorded; the verify gate — header
      20/13/220 + 20/20 colors byte-exact — passed;
      W0 = 0x55555555 recorded; the block snapshot was
      saved and independently re-verified offline).
      The write itself was never attempted (chain arm
      failed first, §5m item 4), so the adoption element
      remains the one open clause. Nothing was written,
      so nothing needed restoring — `restored=no` in
      this verdict means no restore was performed, not
      a failed one. Gate remains 2 of 4; Phase 2 does
      not start.**
      **Run 9 (§5o): NOT MET — UNSCORED. The front
      half passed a third time (scan 99.99% of the
      scannable set with addresses recorded; verify
      gate 20/13/220 + 20/20 colors; W0 = 0x55555555;
      write address 0x25e66a9b54 re-verified as
      block + 0x48 + 0x20). The write was never
      attempted: the chain arm failed at the vtable
      hop, root-caused in §5o to the base-convention
      collision (the probe's one doc-derived equality
      constant was image-relative; the audit in §5o
      clears every other base-relative value the
      probe relies on). Probe v7.2 (§5p) BUILT with
      the corrected constant
      (kSeqVtableOffset = fingerprint+0x2ECE7E8);
      gate remains 2 of 4 until run 10 is scored.**
      **Run 10 (§5q): MET — the contract is final.
      Locate: the plugin re-scans memory at boot
      (XOR-masked signatures, F2 full-20 validation)
      to find one settings block; every id's block =
      found block + (id − found id) × 0x5E8; the
      target block's header (count 20 / its id /
      BPM 220) and all 20 colors are verified before
      the first write to it. Write: in-place u32
      words per light record (record address =
      block + 0x48 + light × 0x48) — FlashSeq at
      record +0x20, RotationSeq at record +0x0C,
      color at record +0x38 — carrying the DLS
      mode's derived values. Snapshot/restore: the
      id's original 0x5E8 is saved before its first
      write; restore writes it back (run 10 proof:
      restore readback 0x55555555, byte-exact).
      Adoption: NONE — run 10 proves a write is
      read live per beat by vehicles already
      running the siren (mid-engagement freeze of
      the flipped channel) and by fresh engagements
      at apply (dark initialization); no re-apply,
      re-engage, or veh+0x84c re-trigger is part of
      the contract. Scope property, carried into
      Phase 2 as a design constraint rather than a
      defect: a write is global to the setting id —
      setting 13 covers `police` + `sheriff`,
      setting 1 five fleet models, AI vehicles
      included — for as long as it stands, and no
      per-vehicle repoint exists in the evidence.
      Gate 4 of 4: Phase 1 is COMPLETE; Phase 2
      awaits StarkillerVv's go.**

## 7. The optimized locate (2026-10-18) — one walk, biased order, early exit

StarkillerVv's approval (2026-10-18 16:58): "optimize dls loading
as best as you can to eliminate the performance drop/stutter at
boot." This section is the record. It changes ONLY the locate
path (`DlsMemTick` phases 0–2 in src/main.cpp). The §6 write
contract is untouched — snapshot + full verify (header count 20
+ setting id + all 20 colors) before the first write to any id,
derived blocks included; restore semantics, adoption = none,
stage behavior: unchanged. The audit's fixes (AUDIT-2026-10-18)
are intact.

### 7.1 What was slow

The probe's locate made three passes over the memory map before
DLS could light anything: a base-search walk (FindMainBase), a
region-collect walk (CollectRegions), then the scan itself. The
scan is the expensive one — run 6.1's itemization
(routeb-diff/run61): 1,477 scanned regions, 2,815,422,464 bytes,
each byte copied in 64 KB svcQueryMemory-validated chunks and
fed word-by-word through the XOR-masked F2 matcher, time-boxed
at ~2 ms per tick. In address order the walk reaches the heap
arena late, and inside it the table sat wherever the allocator
put it. Total observed cost: the game hitches for roughly the
first minute after boot; zero cost after `scan=found`.

The composition matters: type-5 (heap) regions are 1,391 of the
regions and 2,703,409,152 of the bytes — 96% of everything the
scan reads. Everything else (main image 44 MB, type 4, the small
types) is a rounding error next to the arena.

### 7.2 The four changes

1. **One walk instead of two.** The base search and the region
   collect are the same walk — every region the base search
   inspects is a region the collect records. `DmWalkStep` now
   feeds each MemInfo to both logics verbatim (fingerprint
   masks, candidate table, found/quorum bookkeeping; region
   records), and the two finishes run in the old order at walk
   end. What each walk proves is unchanged; base and region
   table now describe the same map snapshot, where the two
   walks could straddle a remap. One trade, stated plainly: the
   base search's found-early-out (a full 5/5 fingerprint match
   ended walk one on the spot) is gone, because the walk must
   complete for the region table anyway. The price is bounded
   by the remainder of one walk (~4 ticks at 512 iterations per
   tick) against a whole second walk saved.

2. **Scan-order bias.** After dispositions, the region table is
   stable-partitioned into classes (address order preserved
   within each class; coverage identical — every Scan region is
   still scanned before the scan may end not-found):
   - class 0: type-5 heap regions. Every table copy in every
     capture lives in one (run 6.1 §5k: the canonical nine and
     both secondary copies; runs 3–5 and run 9 agree — run 9's
     canonical blocks were in region ~110 of 1,478, early in
     the arena).
   - class 1: the main image's Scan regions. Game data, but run
     6.1's data segment produced only the known 0xdb6db6db weak
     family, never a strong; the table is allocated at carcols
     load, not stored in the image.
   - class 2: all other Scan regions.
   - class 3: non-Scan (skipped by the executor, as before).
   Within-class address order keeps the matcher's stream
   semantics intact exactly where they matter: a signature
   straddling two adjacent heap VMAs still streams, because
   the heap class is contiguous and ordered. Only cross-class
   adjacency is given up — a settings block straddling the
   image/heap boundary is not a physical possibility (different
   mapping families; §5k places every block wholly in the
   heap). The arena's absolute base moves per boot (0x48e… in
   runs 3–5, 0x4a… in run 6.1), so the bias is by class and
   walk order, never by address.

3. **Early exit on a full-table proof.** The first order-0
   full-20 strong of the biased walk may end the scan — but
   only by proving the whole fleet table, not just itself:
   `DmValidateTableAt` derives every fleet id's block from the
   candidate by the 0x5E8 pitch (the design's own locator
   math, §5q/§6) and runs the §6 check on each, read directly
   into the readback scratch (never the snapshot buffer —
   snapshot semantics belong to the apply path). The check is
   literally the pre-write gate's code, factored into
   `DmCheckBlock(id, block, buf)`; `DlsMemVerifyBlock` is its
   snapshot-buffer form. Nine blocks × 0x5E8 ≈ 14 KB of proof
   reads against gigabytes of scanning. On success the nine
   blocks are committed as the found list and the scan
   finishes (phase 3, `early=1`).

4. **Matcher pre-filter.** `DmFeedWord` already gated the full
   matcher behind `ColorKnownAny`; it now also requires the
   three strided predecessors (at −0x48, −0x90, −0xD8) to be
   fleet colors before `DmEvalF2` runs. That is a pure
   necessary condition — a reportable run (≥ 4 to evaluate,
   20 to report, and the mute bookkeeping lives only in the
   full-20 branch) always has fleet colors at those positions —
   so no true match can be suppressed; an isolated color word
   (a pointer, a pixel, a bitfield fragment) now costs three
   ring reads instead of the 9-setting × 2-order search. The
   XOR-masked signature discipline is untouched. Honest
   accounting: this trims matcher cost per byte, but the win
   is change 3 on top of change 2 — the scan stops after a
   small fraction of the bytes it used to read.

The per-tick time box (~2 ms, 4-chunk minimum, 64-chunk cap) is
unchanged on purpose: the win comes from scanning less, not
from slicing the same 2.8 GB thinner.

### 7.3 The traded certainty, argued honestly

The full-map pass was motivated by the run-9 duplicate-table
caveat (PHASE2-DLS-MEMORY decision 7): duplicate table-like
copies exist in memory. What did the full scan actually buy
against them? Less than it appeared to:

- The shipped selection was never "the live copy, arbitrated":
  it was the first order-0 blocks in address order
  (`blocks[0]` anchor + nearest-block derivation), and its
  liveness rests on run 10's write test — one word flipped in
  the table the full scan selected, read back, sequencer
  visibly followed. The full census of copies was diagnostic,
  not selective.
- The duplicates in evidence are PARTIAL copies: run 6.1's
  cand-24/25 was a setting-1 block differing in one hash-like
  field — a staging/fragment copy. Such a fragment cannot pass
  the §7.2(3) proof: its pitch-neighbors are not the other
  eight fleet blocks with exact headers and colors. The class
  of copy the caveat actually documented is the class the
  proof excludes.
- The residual exposure is a SECOND COMPLETE table (all nine
  fleet blocks, exact, at the right pitches) that is not the
  live one. Against that hypothetical the early exit behaves
  exactly as the old code did: first in address order wins,
  run 10 says the first is live. Nothing in the old full pass
  distinguished that case either.

What is genuinely given up: the diagnostic census. On the
early path `blocks=` reads 9 — the validated fleet run — not a
count of every copy in the map. And one asymmetry to know: if
the first candidate fails the proof, the scan resumes and the
census behavior returns for the rest of the walk.

A rejected candidate is **not recorded** in the found list.
That is load-bearing: `DlsMemBlockFor`'s exact-id pick takes
the first recorded block for an id, so a recorded fragment
could shadow the live table for that id later (its own block
passes the §6 check — the fragment's flaw is its neighbors,
not itself). Rejection leaves no trace in selection state;
only the `rej=` counter remembers it.

### 7.4 Fallback guarantee

If a candidate fails the inline proof, the scan resumes past
it — the matcher, the biased order and the coverage are all
still running, and the scan ends the old way (full map,
`early=0`) if no candidate ever proves out. Worst case is
exactly the probe's shipped scan, never fail-dark from a
rejected candidate. A transient read failure during a proof
(zero-filled unreadable sub-chunks fail the check) rejects the
candidate the same way; the table's later blocks re-trigger
the proof from a different anchor as the walk crosses them.

### 7.5 New log fields

- stations.txt gains a line, overwritten with the file:
  `DLS table: scan=found ms=<n> early=<0|1> blocks=<n> tbl=<anchor id> rej=<n>`
  (`scan=running` / `scan=notfound` forms otherwise). `ms=` is
  time-to-found on the game timer, first `DlsMemTick` to
  finish — tonight's boots carry their own numbers.
- The self-test's PHASE2 dlsmem line gains the same fields:
  `ms=` / `early=` once finished, `rej=` always.
- A rejected candidate increments `rej=` in both surfaces and
  marks stations.txt dirty immediately, so the reject + resume
  path is visible in the returned file if it ever runs.

Expected typical case: heap-first order + the table's early
arena position (§5k, run 9) puts the proof within the first
seconds; the remaining hitch is the merged walk (~2,065
queries, a handful of ticks) and the heap bytes before the
table.

### 7.6 Not ported

The standalone dls-mapping tool still ships the probe's
original locate (two walks, address order, full scan). The
same locate path can be ported to it later; it is out of scope
here, and its lamp-mapping verdicts do not depend on locate
speed.
