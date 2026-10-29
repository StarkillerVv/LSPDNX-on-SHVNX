# Route B probe — can a plugin write a vehicle's siren data in memory?

**Question (StarkillerVv, 2026-10-17):** real DLS on PC works by writing a
vehicle's siren data in memory (per-vehicle sequencer state), not by
rendering proxy lights. Can an SHVNX plugin NRO on this port do the same?

**Short answer:** statically, every link of the chain exists and is proven
from the binary or from Bap's host source — except one: whether a raw
`svc 0x6` executes cleanly from inside a plugin's cooperative script
context. That single unknown is what the probe NRO in `routeb-probe/`
answers on hardware. No DLS implementation work starts until it reports.

---

## Stage A — findings from OUR binary

All offsets below are derived from the decompiled Switch main NSO
(`~/workspace/game_nx/out_main/`, base `0x7100000000`) or from the
ScriptHookV-NX source — never from PC research.

### A1. Script handle → CVehicle* — SOLVED, exact algorithm

Native handlers receive the script handle (GUID) and resolve it inline.
The AUDIO library's siren handlers show the full idiom verbatim, e.g.
`FUN_7100f7eec4` (AUDIO::SET_SIREN_WITH_NO_DRIVER), `FUN_7100f7f028`
(AUDIO::TRIGGER_SIREN_AUDIO), `FUN_7100f813f8`
(AUDIO::SET_SIREN_CAN_BE_CONTROLLED_BY_AUDIO), all in
`decompiled_0022.c`:

- The **fwScriptGuid pool** is a static struct in main at
  **`main + 0x3e62f10`** (referenced 6,488 times across the export):
  - `+0x00` u64 `slotsBase`
  - `+0x08` u64 `generationTags`
  - `+0x14` i32 `slotStride`
- Resolution: `index = guid >> 8`, `generation = guid & 0xff`. The handle
  is valid iff `generationTags[index] == generation`. The entity pointer
  is `*(u64*)(slotsBase + slotStride * index + 8)`.
- Handlers then type-check through the vtable slot at `+0x10` with a type
  hash (`0xf820aaa9` = CVehicle in these handlers; `0x94821659` = CPed in
  the ped handlers — the hashes differ per class, as expected).

A plugin that knows the main base can replicate this exactly; the probe
does, adding svcQueryMemory validation before every dereference (the game
itself doesn't bother).

### A2. Siren data reachable from CVehicle — the audio-entity siren state is PROVEN; the visual sequencer state is NOT yet located

**Proven (handler-level evidence):** every vehicle siren AUDIO native
resolves the vehicle, then dereferences **`CVehicle + 0x860`**
(`plVar[0x10c]` in the handlers) — the vehicle's audio entity
(`audVehicleAudioEntity`) — and read-modify-writes a flags word at
**audio entity + 0xa0**:

| Bit | Meaning | Proven by |
|----:|---------|-----------|
| 11 | siren with no driver | `FUN_7100f7eec4` (SET_SIREN_WITH_NO_DRIVER): `flags = (flags & ~0xfff mask surgery) \| (value << 0xb)` |
| 12 | bypass MP driver check | `FUN_7100f7ef70` (SET_SIREN_BYPASS_MP_DRIVER_CHECK): `<< 0xc`, gated on a vehicle-class field `< 0xb` |
| 17 | siren can be controlled by audio | `FUN_7100f813f8` (SET_SIREN_CAN_BE_CONTROLLED_BY_AUDIO): `<< 0x11`; also pokes trigger bits at `+0xdd3` and resets floats at `+0xcc4` (=1.0f) and `+0xb60` — i.e. the audio engine consumes this state |

A second siren field on the same entity: **trigger flags at
audio entity + 0xdd3** — `FUN_7100f7f028` (TRIGGER_SIREN_AUDIO) does
`*(u32*)(audio + 0xdd3) |= 0x300`.

**Not located in this pass:** the *visual* sequencer state — the per-light
pattern step / lit-mask the stock light show runs from, and the handler
bodies of `VEHICLE::SET_VEHICLE_SIREN` / `IS_VEHICLE_SIREN_ON`. Why the
trail goes cold, concretely:

- Bulk native registration on this port is **runtime-built and
  obfuscated**. The registrar `FUN_7102635d08` (decompiled_0068.c) stores
  hashes and handler pointers XOR-obfuscated with an LCG
  (`0x343fd`/`0x269ec3`) into buckets at `main + 0x3dd6220`. Only ~636
  plain registrar calls exist in the whole export — the per-library init
  functions for APPS/AUDIO/CLOCK, DATAFILE/DECORATOR, LOBBY, SECURITY,
  STREAMING, WATER/WEAPON. The VEHICLE library's registrations are not
  among them and no hash→handler pair for it is recoverable statically
  (the hashes appear neither as immediates, nor as data, nor as relative
  pointers anywhere in the image — all verified by scan).
- The siren tuning strings (`car.sirenlight.*`, `car.sirens.*`,
  `UpdateLightsOnFlagsForAllVehicles`) have **zero code xrefs** (checked
  in Ghidra; a control string, `vehicle_track_siren`, resolves correctly,
  so the xref machinery works). They are asset-side material variable
  names, not code anchors.
- The registry *can* be walked at runtime once the base is known — that
  becomes follow-up (i) below, and the probe is what unlocks it.

**Consequence for the probe design:** the write target is the
handler-proven siren flags word (`audio + 0xa0`, bit 11) — the same field
a stock siren native writes. If the probe's write lands there, the memory
route is proven end-to-end (base → handle → CVehicle → siren data →
write + read-back); what remains for a real DLS is locating the visual
sequencer fields, with two concrete follow-ups:

1. **Runtime registry walk:** with base + memory access proven, read the
   obfuscated registry at `main + 0x3dd6220`, replay the registrar's LCG
   deobfuscation offline, and recover `SET_VEHICLE_SIREN`'s handler
   address → its field writes give the visual siren flag/sequencer base.
2. **CVehicle window snapshot:** a probe variant that dumps a window of
   CVehicle/component memory (siren on vs off) for offline field diffing.

### A3. Who consumes the state

For the audio-entity flags: the audio engine's per-vehicle update —
evidenced by the natives' read-modify-write semantics and by
SET_SIREN_CAN_BE_CONTROLLED_BY_AUDIO resetting consumption-side floats
(`+0xcc4`, `+0xb60`) alongside the flags; the consumer function itself was
not isolated in this pass. For the visual sequencer: **not identified** —
the per-frame function that reads per-vehicle siren state to drive the
`siren_glass1..20` emissives was not pinned down, for the reasons in A2.
This is stated plainly because it is the one Stage A item the probe does
not depend on but a full DLS will.

### A4. Plugin → main base — path PROVEN from the host's own source

The plugin API (`ShvNxApi` in `include/plugin.h`) exposes **no** base
address and **no** memory query. But the host itself is in-process code,
and its mechanism is fully visible in
`~/workspace/ScriptHookV-NX/source/core/`:

- `memory.cpp` `Memory::Initialize()`: walks the process map from
  address 0 with `sh_query_memory`, looking for a region with
  `(type & 0xff) == 3`, permission `5` (R+X), size exactly
  `binding::main_text_pages` (**0x29f0000**), whose bytes match the
  target profile's **fingerprints** (`targets/6e3e9b3a…/bindings.hpp`:
  5 fingerprints at main offsets 0x2633e40, 0x2635d08, 0x2634444,
  0x26332dc, 0x1020480).
- `start.s`: `sh_query_memory` is a 4-instruction raw **`svc 0x6`**
  (svcQueryMemory) stub. No nn::os, no TLS, no host symbol needed.
- Nothing in the plugin loader sandboxes plugin code: a plugin is a
  normal NRO mapped into the game process and may carry the identical
  stub. The game's NPDM permits svcQueryMemory process-wide (the game
  and nnSdk use it constantly).

So a plugin replicates the host's walk byte-for-byte. The **only**
statically-unprovable link: plugins run on a borrowed game script thread
in a cooperative fiber context, and whether `svc 0x6` behaves identically
from that context (it should — it is a raw syscall with no TLS
dependency, unlike the nn::os calls that killed the 2026-10-16 DIY
probes from raw threads) is an empirical question. The probe is built to
isolate exactly this: its verdict file records `svc_first_result` and
`regions_walked` before anything else is attempted.

---

## Stage B — the probe NRO

- Source: `routeb-probe/src/main.cpp` (+ `src/svc.s`), build:
  `routeb-probe/build.sh` (same flags/ModuleId-stamp as the LSPDNX build).
- Artifact: **`routeb-probe/build/routeb_probe.nro`** — 24,576 B,
  SHA256 `8efd9c146cc888fad8f6f41d08e9d4518fe38e5a36752e2acc2d5f318ed8f399`,
  ModuleId `dd2c2e104353dd12820f519b354c5f659c87fb70` (non-zero, unique —
  coexists with lspdnx.nro and hello.nro).
- Plugin id `routeb-probe`; registers no custom natives, hooks nothing,
  writes one settings file. Safe to run alongside LSPDNX.

### What it does, in order

1. Writes `verdict.txt` again at **every** stage (so a fault leaves the last
   completed stage on SD).
2. Resolves the main base with the host's algorithm (retries for ~1 min).
3. Reads the GUID pool struct at `main + 0x3e62f10`; sanity-checks
   slots/tags/stride.
4. Waits until the player is in a vehicle; resolves the ped handle (log
   only) and the vehicle handle through the pool.
5. Reads `IS_VEHICLE_SIREN_ON` via the normal native API (context line),
   reads the audio entity pointer (`vehicle + 0x860`) and the siren flags
   word (`audio + 0xa0`).
6. Flips bit 11 of the flags word (the exact field
   SET_SIREN_WITH_NO_DRIVER writes), reads it back, **restores the
   original value**, reads back the restore.
7. Writes the final verdict and idles, re-writing the verdict every 5 s
   (insurance against an early SD-mount race).

### Install & run

1. Copy `routeb_probe.nro` into the plugins folder on SD, next to
   `lspdnx.nro` (same place the other `.nro` plugins live).
2. Boot GTA V with the (mount-fixed) ScriptHookV-NX host as usual.
3. Watch the feed: `RouteB probe: running` → `main base found` →
   `get in a car`. Sit in **any** car (driver or passenger; a police car
   is ideal but not required). Within a second or two the feed shows the
   verdict tag.
4. Send back **`switch/gtav-scripthook/settings/routeb-probe-verdict.txt`**.
   If the game crashes at any point, send the verdict file anyway — its
   last `stage=` line localises the fault — plus the Atmosphère crash
   report if one was written.

### Reading the verdict file

| Tag | Meaning | Decisive fields |
|-----|---------|-----------------|
| `SUCCESS` | Base found, handle resolved, siren flags read, bit flipped, read-back matched, original restored. **The memory route is open.** | `flags_before` vs `flags_written` vs `flags_readback` differ exactly in bit 11 (`0x800`); `restored=yes` |
| `NO_MAIN_BASE` | The map walk found no fingerprint-matching main text region. | `detail=svc_failed` → the svc itself failed from plugin context (`svc_first_result` ≠ 0, `regions_walked=0`) — Route B is dead for plugins as-is. `detail=no_region_match` → svc worked but no region matched — the profile constants would be wrong for this build (they are the host's own, so this would be surprising) |
| `NO_HANDLE_RESOLUTION` | Base fine, but the pool/handle path failed. | `detail`: `pool_unreadable` / `pool_implausible` (pool struct not where the decompilation puts it), `tag_mismatch` / `null_entity` (pool model wrong for live handles) |
| `READ_FAULT` | Handle resolved, but the siren data wasn't readable. | `detail=no_audio_entity` (`vehicle+0x860` null/unreadable), `flags_unreadable` |
| `WRITE_NOEFFECT` | Read fine, write didn't stick. | `detail=not_writable` (region perms), `readback_mismatch` (`flags_readback` ≠ `flags_written` — memory is shadowed/mirrored) |

`main_base`, `pool_slots`, `pool_tags`, `pool_stride`, `vehicle_ptr`,
`audio_ptr` in the file let the next iteration be aimed without another
exploratory run.

---

## Verdict (as far as it is knowable without hardware)

- **Not "cannot":** every static link checks out — the host's base walk
  is replicable from public SDK constants, the handle→pointer algorithm
  and the siren flags offsets are proven from the game's own native
  handlers in the decompiled binary, and plugins are unsandboxed
  in-process code.
- **Needs StarkillerVv's console run** to settle the one empirical link
  (raw svc from the plugin fiber context) and to confirm the pool model
  against live handles. His run proves, per the table above, either that
  the memory route is open end-to-end (SUCCESS) or exactly which link
  breaks — each failure tag has a distinct next step, and none of them is
  "guess again".
- **Scope honesty:** SUCCESS proves *reachability of siren data*, using
  the audio-entity flags (the only siren state with handler-level proof
  today). It does **not** by itself deliver the visual sequencer fields a
  shipping DLS needs; follow-ups (i)/(ii) in A2 are the path, and both
  become possible the moment the probe reports SUCCESS. Nobody should
  promise a DLS build off this probe alone — it gates the route, not the
  feature.

---

## Round 2 — v1 hardware verdict and re-derivation (2026-10-17 19:58)

**v1 verdict: `NO_HANDLE_RESOLUTION / tag_mismatch`.** The reach half
**passed on hardware**: `svc_first_result=0x0`, `regions_walked=512`,
`main_base=0x2e15e05000` found on attempt 1 — svc 0x6 from the plugin
fiber context is proven, closing Stage A's one open link. The descriptor
read back structured values (`pool_slots=0x60bbead300` heap,
`pool_tags=0x2e18dab608` = main+0x38FA608, `pool_stride=41`), then the tag
check failed for BOTH live handles (ped guid 0x2 → idx 0; vehicle guid
0x8002 → idx 0x80), both entity pointers 0, no write attempted.

### The algorithm was NOT wrong — cleared field by field

Re-interrogated against the handlers verbatim (`FUN_7100f7eec4`,
`FUN_7100f7ef70`, `FUN_7100f7f028`, `FUN_7100f813f8` in
`decompiled_0022.c`; `FUN_7100fa8ab0`, `FUN_7100fa8ba0`, `FUN_7100fac340`
in `decompiled_0023.c` — census: 2,160 sites use field +0x08 as the tag
array, 2,163 use the i32 at +0x14 as the slot multiplier):

| Assumption | Verdict | Evidence |
|---|---|---|
| Tag element width u8 | **Correct** | `*(byte *)(DAT[1] + (guid>>8))` in every consumer |
| Tags via pointer at +0x08 | **Correct** | `DAT_7103e62f10[1] + idx`, never inline |
| Split idx = guid>>8, gen = guid&0xff | **Correct** | `(int)guid >> 8` / `guid & 0xff` at all sites; producer side `FUN_7100ee3dc0`-family composes `(idx << 8) \| tagByte` |
| Stride = i32 at +0x14, feeds the slots multiply | **Correct** | `*DAT + *(int *)(DAT+0x14) * idx`, entity at slot+8 |
| Handle space: natives' return values are pool GUIDs | **Unproven** | Still the only input-side assumption; v2's calibration bytes test it |
| Descriptor fields are stable once read | **BROKEN (lead suspect)** | See below |
| v1 failure reporting | **BROKEN** | `tag_mismatch` covered two different failures (see below) |

**Tag byte semantics (new, from `FUN_7102733320` in `decompiled_0070.c`,
the slot alloc/recycle path):** a tag byte is **bit 7 = a flag preserved
across generation bumps | bits 0–6 = generation, cycling 1..127, never
0**. Handlers compare the **full byte** against `guid & 0xff`, so a valid
handle's low byte equals the stored byte exactly, flag bit included.
Full descriptor layout now: `+0x00` slots\*, `+0x08` tags\*, `+0x14` i32
stride, `+0x18` i32 **free-list head index**, `+0x20` u32 allocation
counter; slot `+0x00` = free-list link when free, `+0x08` = entity\*.

**What actually broke in v1 — the static-snapshot assumption.** The
descriptor (main+0x3e62f10) and the tags array are both **BSS** in main's
RW segment (segment 0x7102e74000, filesz 0x21df09; descriptor at segment
offset 0xDFBF10, tags VA at 0xA86608 — both past filesz, i.e. zero-init,
runtime-written). No function in the export ever stores to the
descriptor's fields through its address: they are written by a runtime
constructor through a pointer. v1 sampled those fields **once**, seconds
after the base walk (`base_attempts=1`, total elapsed `game_timer=22637`
ms — plausibly before the session/world finished constructing the live
pool), cached them, and resolved against the fossil minutes later. If the
pool is (re)constructed at session start, v1 validated live handles
against a dead pool instance. (Calibration anchor check: the snapshot's
tags value, main+0x38FA608, sits ~5.7 MB below the descriptor inside the
same BSS — consistent with a statically-allocated BSS array whose
*contents* belong to whichever pool generation is live.)

**v1's second bug — conflated detail.** `ResolveGuid` reported
`tag_mismatch` both when the tag address failed the svcQueryMemory
readability check and when the byte genuinely differed. The v1 verdict
cannot distinguish "never read the tags" from "read them and they
differ" — v2 separates these (`tag_unreadable` vs `tag_mismatch`) and
logs the query result + permission for the tags address.

### Probe v2 — what changed

- Artifact: **`routeb-probe/v2/build/routeb_probe_v2.nro`** — 36,864 B,
  SHA256 `3bf8f0f0b18861f80c2d1cbe6942cc9a34197e5e7c19534d4eca586ee13d2d6d`,
  ModuleId `e162872046983008a4b3f8be63055a08092df29c` (unique, non-zero;
  replaces v1 in the plugins folder; same plugin id `routeb-probe`, same
  verdict path `settings/routeb-probe-verdict.txt`, file self-identifies
  with `probe=v2`).
- Re-reads the descriptor **fresh at every resolution attempt**; polls
  for ~60 s per vehicle instead of failing on the first mismatch; tracks
  boot snapshot vs fresh fields (`fields_changed`).
- Tries the handler-exact tag compare first; a generation-masked compare
  (`(tag & 0x7f) == (guid & 0x7f)`) is the diagnostic second mode
  (`resolve_mode=exact|masked7f`) — it discriminates the bit-7/handle-
  space question without weakening the write test's gating (resolution +
  flags read must still succeed before any write; the flip is still
  bit 11 at audio+0xa0, read back and restored).
- Calibration block in every outcome: raw descriptor hex (boot + fresh),
  i32 views (+0x10, stride, free head, counter), tags query rc/perm/
  readable, the actual tag bytes seen for both handles, 32-byte tag
  windows at idx 0 and around the vehicle index, and both slots' raw
  qword pairs.

### What v2's verdict proves

| v2 outcome | Reading |
|---|---|
| `SUCCESS` + `resolve_mode=exact` | v1's fossil snapshot was the whole fault. Memory route open end-to-end with handler-exact semantics. |
| `SUCCESS` + `resolve_mode=masked7f` | Route open, but handles delivered to plugins differ from handler-validated GUIDs in bit 7 — the corrected model is: validate on bits 0–6, take the entity from the slot. |
| `SUCCESS` + `fields_changed=yes` | Direct proof the pool was (re)constructed after the boot snapshot — the round-2 lead hypothesis confirmed in the same run. |
| `NO_HANDLE_RESOLUTION / tag_unreadable` | The tags region is not readable from the plugin context (see `tags_perm`) — a permissions wall, not a model error. |
| `NO_HANDLE_RESOLUTION / tag_mismatch` (fresh fields, sane, readable) | The calibration block is decisive offline: tag windows + slot entries show what the pool actually contains at those indices, settling element width/generation encoding without another exploratory run. |
| `READ_FAULT` / `WRITE_NOEFFECT` | Same meanings as v1 — resolution fixed, the chain broke further down. |

## Round 3 — v2's base-match failure: diff, explanation, self-diagnosing matcher (2026-10-17 20:15)

### The v2 verdict

`NO_MAIN_BASE / no_region_match` — `base_attempts=120`, `regions_walked=512`,
`svc_first_result=0x0`, `main_base=0x0`, everything downstream zero,
`game_timer=65763`. Same session: **lspdnx loaded, self-tested 8/8
(PHASE1+PHASE2 PASS) and wrote its files** — the host's own base resolution
and the SD mount both worked in that boot. StarkillerVv confirmed (20:19)
that **both probe runs were on Bap's stock v1.1 subsdk5** — there is no host
swap in the v1↔v2 delta.

### The diff — v2 did NOT regress the matcher

Checked at source level (extract + diff) and compiled level (both
`plugin.elf`s):

- **Byte-identical**: `FindMainBase`, `FingerprintsMatch`, the fingerprint
  table and `kMainTextSize=0x29f0000`, the `MemInfo` layout, `svc.s`
  (whole-file identical), and the retry loop (120 attempts × `WAIT(500)`).
  `build.sh` differs only in the output filename.
- **Semantically identical**: v2's `QueryRange` only factors the svc call
  through a `QueryInfo` wrapper; the verdict/marker/notify strings and the
  whole step-2 (resolution) machinery are the only other deltas — and step 2
  was never reached in v2's run.
- **Compiled-equivalent**: in both ELFs the matcher is inlined into `Run`
  with the same predicate chain and constants — attempt counter 120
  (`w25`), walk budget 512 (`w19`/`w21` = `0x200`), size immediate
  `0x29f0000` (`x23`), type byte `cmp #0x3`, perm `cmp #0x5` with a `ccmp`
  on size, then the 5-fingerprint `QueryRange` + byte-compare loop,
  last-match-wins. v1 matcher at `Run+0x60…`, v2 at `Run+0x68…`, same shape.

### Reconciliation with the host's matcher

The probe's algorithm is a faithful copy of `Memory::Initialize` in
`source/core/memory.cpp` — **including the exact-size gate**: the host also
requires `info.size == binding::main_text_pages`, and `bindings.hpp` sets
`main_text_pages = 0x29f0000` (a byte size despite the name). The brittleness
is inherited, not introduced. The differences that matter are not in the
predicates:

1. **Timing.** The host walks once, at subsdk initialization, into a young
   process map: main is among the first VMAs, its text VMA pristine, the
   512-region budget nowhere near exhausted. The plugin walks from a
   cooperative script fiber after the world, the host's own allocations and
   two plugins exist. Host success in the same boot certifies the map at
   init time, not at plugin time — no contradiction with the probe missing.
2. **One-shot state.** Nothing upstream ever re-walks; a late-map failure of
   this algorithm is a case the host simply never exercises.
3. v1.1's host binary is newer than the clone source and ships no source in
   the SDK zip; its log strings match the same matcher family, but its walk
   cannot be diffed line-by-line from here. (Stated for completeness — the
   explanation above does not depend on it.)

### Best-supported explanation for the v2 miss (ranked)

1. **Exact-size gate vs the grown map (primary).** Every other predicate is
   a loader constant (type 3, perm 5) or byte-verified data (the same
   fingerprint table matched on hardware in v1's boot, same game, same
   host). Size is the one predicate whose truth depends on how the kernel
   reports main's text VMA: if that VMA is reported **split** (two VMAs) or
   **merged** with a contiguous RX neighbour, `size == 0x29f0000` is false
   while base and fingerprints remain valid. 120/120 misses across ~60 s of
   game time indicate a stable property of that boot's map, not a transient.
2. **The 512-region horizon (co-primary).** Both verdicts report
   `regions_walked=512`: every walk in both boots exhausted the budget
   without meeting a terminator, so the map has more than 512 VMAs and
   neither probe recorded *where* in the enumeration the match sat. If ASLR
   placed enough VMAs below main in the v2 boot, main's VMA was simply
   never evaluated. The host's init-time walk is immune to this; the
   probe's late walk is not.
3. **v2's changed footprint/timing (secondary).** The v2 image is 12,288 B
   larger (36,864 vs 24,576) and its verdict writes are heavier; that can
   shift VMA count/placement marginally and move the first walk slightly —
   it cannot flip a predicate on main's own VMA, so it matters only if the
   walk was already at the horizon edge.

Excluded by the evidence: a v2 matcher regression (diff above), svc failure
(`svc_first_result=0x0`, 512 regions walked on every attempt), and bad
fingerprint data (byte-identical table, hardware-matched in v1's boot).

### Probe v3 — what changed (step 1 only)

- Artifact: **`routeb-probe/v3/build/routeb_probe_v3.nro`** — 36,864 B,
  SHA256 `b01446a5a963d13d15b57661baa11ca8beb0de23843c0a0a70b910b6129896c7`,
  ModuleId `9b7b640d3f644037f8856c4cdd7217638b044e52` (unique, non-zero;
  replaces v2 in the plugins folder; same plugin id `routeb-probe`, same
  verdict path, file self-identifies with `probe=v3`, init marker 3).
  v1 (`8efd9c14…`) and v2 (`3bf8f0f0…`) NROs verified byte-untouched.
- **Walk**: the whole map (8,192-region cap; compiled check: counter
  compared against `0x2, lsl #12`), with the termination reason recorded
  (`walk_end=svc_error|zero_size|non_monotonic|cap`).
- **Match — fingerprint-led, size-tolerant**: any region (type 3, or any
  RX region) whose size spans the fingerprint range (≥ `0x2635d18`) and
  whose five fingerprints all match at `base+offset` is main
  (`match_via=type3_base|rx_base`). Size is recorded
  (`match_region_size`, `match_size_exact`), never gated. Fallback: an
  **anchor scan** (fingerprint #4's pattern, 4-aligned) inside recorded
  candidates recovers the merged-VMA case (`match_via=anchor_scan`,
  `scan_off` in the candidate row).
- **Self-diagnosing verdict**: under `NO_MAIN_BASE` the detail is now
  `match_diagnostic` and the file adds `walk_regions_total` (can exceed
  512), `type3_regions`, `host_would_match` / `host_match_index` (would
  the v1/host predicate set have matched anything *in this same walk*),
  `match_index`, `best_fp_hits` / `best_fp_index`, and up to 24 candidate
  rows (`cand_format=idx,base,size,perm,fp01234,hits,size_exact,scan_off`;
  type-3 regions, top 24 by size, plus any region with a fingerprint hit).
- Everything downstream of the base — fresh descriptor reads, exact +
  masked resolution, calibration dumps, write discipline, verdict tags —
  is v2's code unchanged.

### What v3's verdict proves

| v3 outcome | Reading |
|---|---|
| `SUCCESS`, `match_via=type3_base`, `match_size_exact=yes`, `host_match_index > 511` | The v2 miss was the **horizon**: all predicates were satisfiable late; main just sat past region 512 in that boot. |
| `SUCCESS`, `match_via=type3_base`, `match_size_exact=no`, `host_would_match=no` | **Exact-size brittleness confirmed**: main's text VMA was reported split/merged (`match_region_size` is the reported size) — and the old algorithm, walked late, would have missed in this boot too. |
| `SUCCESS`, `match_via=anchor_scan` | Merged VMA with a leading neighbour: main's base is not a region base in this boot; the candidate row's `scan_off` + size give the containing region's shape. |
| `NO_MAIN_BASE / match_diagnostic` | The candidate table is the evidence: a type-3 row with 4/5 fingerprint hits localises the broken assumption; a full-size type-3 row with 0/5 indicts the read path; no large type-3 row at all says main's text is not mapped as type 3 in that boot. `host_would_match=no` certifies no late walk of the old algorithm could have worked. |
| Downstream tags (`NO_HANDLE_RESOLUTION`, `READ_FAULT`, …) | Round-2 readings unchanged — reachable again once the base is found. |


## Round 4 — the "per-boot unstable fingerprint" was a typo in our own table (2026-10-17 22:43)

### The v3 verdict

`NO_MAIN_BASE / match_diagnostic` — but v3's candidate table did its
job. Full walk: 2,687 regions, 18 type-3 candidates, and the best
candidate at **enumeration index 10: base `0x2a90005000`, size EXACTLY
`0x29f0000`, perm `0x5`, fingerprints `10111` (4/5)**, only fp #1
(offset `0x2635d08`) missing, `host_would_match=no` in the same walk.
Main was early, exact-sized and correctly permissioned in this boot —
so round 3's exact-size and 512-horizon hypotheses are **dead**: the
size gate and the budget were never what failed. (By extension the v2
boot, same host, almost certainly failed the same way: fp #1 could
not match, so no boot variance needs explaining.)

### Byte-level identification (offline ground truth)

Expected at fp #1 (host profile `bindings.hpp` `main_fingerprints`,
and probe v1's table) vs the pristine game binary at
`main+0x2635d08` vs what probes v2/v3 expected:

| Source | bytes at `0x2635d08` |
|---|---|
| Game binary (`elf_main.elf`) | `fe 67 bc a9 **f8** 5f 01 a9 f6 57 02 a9 f4 4f 03 a9` |
| Host profile `bindings.hpp` (all copies) | identical to the binary |
| Probe v1 table | identical to the binary |
| Probes v2 / v3 tables | `fe 67 bc a9 **0f** 5f 01 a9 …` — **byte 4 differs** |

A mechanical audit compared all five fingerprints across game ELF,
profile, and every probe source: fp #0/#2/#3/#4 agree everywhere;
fp #1 differs in **exactly one byte** (index 4: `0xf8` vs `0x0f` — a
nibble-pair transcription slip). The two candidate words decode as:

- `0xa9015ff8` (binary/profile/v1): `stp x24, x23, [sp, #16]` — a
  normal function prologue.
- `0xa9015f0f` (v2/v3's expectation): `stp x15, x23, [x24, #16]` —
  a store pair through `x24` at function entry; not a plausible
  prologue, and not bytes any runtime patch would produce.

And the got-vs-expected on hardware is already settled by the v1
boot: with the correct table the site matched 5/5 at attempt 1 — the
console's bytes are the binary's bytes. Nothing at that site changes
between boots; what changed between boots was **which probe version
(and therefore which expected bytes) did the comparing**.

### Correlation with host patch sites — negative, and it doesn't matter

fp #1's offset `0x2635d08` is `binding::native_register` — the game's
native-registration function, which the host **calls** (to register
plugin custom natives); the profile lists no detour there, and a call
does not modify the callee's prologue. The one fingerprint that does
sit on a named host mechanism site, fp #0 = `binding::vm_tick`
(`0x2633e40`), matched in **every** boot — the host's hook state does
not rework its first 16 bytes either. No detour, no trampoline, no
patched pointer field: the got bytes contain no branch pattern at
all, just the shipped prologue. The "per-boot code writer" hypothesis
is excluded by the bytes, not merely outranked.

### Correction to round 3

Round 3's headline — "v2 did NOT regress the matcher; its matcher is
byte-identical to v1's" — was **wrong**. The diff covered the matcher
*logic* (`FindMainBase`, `FingerprintsMatch`, the predicate chain,
`svc.s`) and stopped there; the fingerprint **data table** was never
diffed, and it is exactly where the one-byte difference lived. v2
*source* is where the typo entered; v3 inherited it verbatim. The
size-gate/horizon brittleness analysis also stands corrected in
status: those predicates are genuinely brittle *in principle* (the
host shares them and only walks a young map), but they are **not**
what failed in any observed boot — main was at index 10 with exact
size in the v3 boot, and v3's own `host_would_match=no` was computed
with the corrupted table, so it certified nothing about the host
predicate set. v3's fingerprint-led walk and candidate table remain
the right instruments — they are what localised this.

### Probe v4 — what changed (step 1 only)

- Artifact: **`routeb-probe/v4/build/routeb_probe_v4.nro`** —
  36,864 B, SHA256
  `c7d862e9f571809a4fc129f0251fde723c2e09b9852f9b35e9c68dd4e3d288ce`,
  ModuleId `9af0f332578040fb7fa6d9f7ea218c70fec30efd` (unique,
  non-zero; replaces v3 in the plugins folder; same plugin id
  `routeb-probe`, same verdict path, file self-identifies with
  `probe=v4`, init marker 4). v1 (`8efd9c14…`), v2 (`3bf8f0f0…`),
  v3 (`b01446a5…`) and the parked Route A build (`48156702…`) NROs
  verified byte-untouched.
- **fp #1 fixed, not dropped**: byte 4 restored to `0xf8`, the
  binary-verified value. The site is provably stable (shipped image
  bytes; matched on hardware in v1's boot), so there is nothing to
  replace it *for* — the correct repair is the correct byte. Quorum
  (below) is the safety net for any future surprise, not the plan.
- **Build-time audit**: `v4/build.sh` refuses to compile unless the
  source table equals `bindings.hpp` **and** the game ELF at all
  five offsets (prints `fingerprint audit: 5/5 sites equal in source,
  profile and game binary`). A transcription slip can no longer ship.
- **Quorum matcher**: during the full walk, a code region (type 3 or
  RX) with perm `== 5`, span covering the fingerprint range, and
  **≥ 4 of 5 fingerprints** is a quorum candidate (the first is
  remembered); a genuine 5/5 anywhere in the walk still wins
  (`match_accept=quorum5`). Otherwise the quorum candidate is
  accepted (`match_accept=quorum4`, `match_missed_fp` = the missed
  index). Anchor scan remains the last fallback
  (`match_accept=anchor`). False positives are not a practical
  quantity: four independent 16-byte sequences at four fixed offsets
  inside one perm-5 region is a ~2^-512 coincidence before region
  shape is even counted.
- **Byte dumps in the verdict**: `dump_base` (the accepted base, or
  the best candidate on failure) plus, for each fingerprint,
  `fp<i>_off`, `fp<i>_exp`, `fp<i>_got` (16 bytes hex, or
  `unreadable`). Any future single-site question is answered by the
  hardware bytes in the same run — no fifth inference round.
- Everything downstream of the base — fresh descriptor reads,
  exact + masked resolution, calibration dumps, write discipline,
  verdict tags — is v3's code unchanged.

### What v4's verdict proves

| v4 outcome | Reading |
|---|---|
| `SUCCESS`, `match_accept=quorum5` | Expected path: correct table finds main 5/5, round-2 descriptor machinery gets its first real run — the Route B question (descriptor → handle → audio siren flags read/write) is answered end-to-end on stock v1.1. |
| `SUCCESS`, `match_accept=quorum4`, `match_missed_fp=k` | Base found via quorum; `fp<k>_got` in the same file shows what the site actually holds — a genuinely patched site would finally be *seen*, byte for byte. |
| `NO_MAIN_BASE` with best candidate < 4 hits | Something categorically different from all three previous rounds; the candidate table + fp dumps carry the evidence. |
| Downstream tags (`NO_HANDLE_RESOLUTION`, …) | Round-2 readings — reachable again now that the base search is honest. |

## Round 5 — step 1 solved; the descriptor was behind a pointer all along (2026-10-17 22:56)

### The v4 verdict

**NO_HANDLE_RESOLUTION / tag_mismatch** — but step 1 closed clean:
`base_attempts=1`, `main_base=0x1656405000`, `match_index=10`,
`match_accept=quorum5`, all five fingerprint sites `got==exp`
byte-for-byte on hardware (`fp1_got=fe67bca9f85f01a9…`),
`host_would_match=yes`. The fingerprint saga is over.

Step 2's calibration then contradicted the Stage A model on every
axis at once:

- Descriptor "stable all run" (`fields_changed=no`), `slots=0x6e808b1300`,
  `tags=0x16593ab608` (= main+0x38FA608), `stride=41`, `f10=1`,
  `free_head=41`.
- **The [+0x08] array contains pointers, not tag bytes.**
  `tags_win_lo` (32 B at tags+0) = four qwords: `0x1656aab9d0`,
  `0x1658b37e00`, `0x165ae166c0`, `0x1658f50cb8`.
  `ped_tag_byte=0xd0` is literally the low byte of the first
  pointer (`0x…b9d0`); `veh_tag_byte=0x0c` likewise.
- Slots half-worked: slot_ped (idx 0) `q0=0x6e80d85520`,
  `q1=0x6e80dcf8e0` (credible heap pointers); slot_veh (idx 0x99,
  guid 0x9902) read `q0=0x6f00000000000000` + ASCII-like bytes.
- `struct_hex` bytes from +0x1c onward spell ASCII:
  `qTF0KXhpAY`.
- `resolve_attempts=120` over 60,608 ms, `tags_readable=yes`,
  no write attempted.

### The re-derivation — Ghidra's DAT was a pointer, not the struct

Stage A read the decompiler's `DAT_7103e62f10[1]` as "qword at
BSS+0x08". Ghidra types that global as a **pointer**, so the
expression is `P[1]` — the descriptor's second field. Raw
disassembly of the handler settles it (FUN_7100f7eec4, AUDIO
siren-with-no-driver, elf_main.elf):

```
7100f7eedc  adrp x9, 0x7103e62000
7100f7eee4  ldr  x9, [x9, #3856]        ; P = *(u64*)0x7103e62f10
7100f7eee8  ldr  x12, [x9, #8]          ; tags  = P[1]
7100f7eeec  ldrb w12, [x12, w11, uxtw]  ; tag = *(u8*)(tags + (guid>>8))
7100f7eef0  cmp  w12, w10, uxtb         ; vs (guid & 0xff), full byte
7100f7eef8  ldr  x10, [x9]              ; slots = P[0]
7100f7eefc  ldr  w9, [x9, #20]          ; stride = *(i32*)(P + 0x14)
7100f7ef04  adds x9, x10, x9            ; slot = slots + stride*idx
7100f7ef0c  ldr  x19, [x9, #8]          ; entity = *(u64*)(slot + 8)
7100f7ef4c  ldr  x9, [x19, #2144]       ; audio = *(entity + 0x860)
7100f7ef58  ldr  x10, [x9, #160]        ; flags at audio + 0xa0, bit 11
```

The **write side is the ground truth** (allocator/recycler
FUN_7102733320, disassembly):

```
710273336c  ldr   x8, [x21, #3856]      ; P = *(u64*)0x7103e62f10
7102733370  ldrsw x9, [x8, #24]         ; idx = free head = *(i32*)(P+0x18)
710273337c  ldr   x10, [x8]             ; slots = P[0]
7102733380  ldrsw x11, [x8, #20]        ; stride = *(i32*)(P+0x14)
7102733384  smaddl x1, w11, w9, x10     ; slot = slots + stride*idx
7102733388  ldr   w10, [x1]             ; next = free-link i32 at slot+0
7102733390  str   w10, [x8, #24]        ; P+0x18 = next
7102733398  str   w10, [x8, #28]        ; (on exhaustion) P+0x1c = -1 too
710273339c  ldr   x10, [x8, #8]         ; tags = P[1]
71027333a0  ldrb  w11, [x10, x9]        ; ┐ generation bump:
71027333a8  strb  w11, [x10, x9]        ; │ *(u8*)(tags + idx) —
71027333cc  strb  w11, [x10, x9]        ; ┘ DIRECT byte store
71027333d0  ldr   w9, [x8, #32]         ; alloc counter at P+0x20
710273348c  ldp   x9, x10, [x8]         ; return: slots, tags
7102733498  sdiv  x8, x9, x8            ; idx = (entity - slots)/stride
710273349c  ldrb  w9, [x10, w8, sxtw]   ; tag = *(u8*)(tags + idx)
71027334a0  orr   w0, w9, w8, lsl #8    ; guid = tag | idx << 8
```

No page/block indirection anywhere: **the generation tags are a
plain byte array at `*(u64*)(P + 8)`, indexed directly by
`guid >> 8`** — exactly the expression Stage A wrote down, but
with P dereferenced. Breadth check: 2,160 decompiled sites read
`DAT_7103e62f10[1]`; the only `[3]` use is the allocator's
free-head. The handler DAT address recomputed from the adrp/ldr
arithmetic is 0x7103e62f10 for the *pointer variable* — Stage A's
error was stopping one dereference early.

**Corrected descriptor layout** (at P, heap, runtime-constructed):

| Offset | Field | Evidence |
|---|---|---|
| +0x00 | slots base (u64) | handler `ldr x10, [x9]`; allocator `ldr x10, [x8]` |
| +0x08 | tags base (u64), byte array | `ldrb`/`strb [tags + idx]` both sides |
| +0x10 | i32 — no reader in handler/allocator | dumped uninterpreted |
| +0x14 | stride (i32) | `ldr w9, [x9, #20]`; `ldrsw x11, [x8, #20]` |
| +0x18 | free-list head (i32) | `ldrsw [x8, #24]`, stored back |
| +0x1c | free-list tail (i32) | set to −1 alongside +0x18 on exhaustion |
| +0x20 | alloc counter (u32, low 30 bits increment, top 2 preserved) | `bfxil w9, w10, #0, #30` |

Tag byte semantics from round 2 stand (bit 7 flag preserved,
bits 0–6 generation cycling 1..127) — they came from this same
allocator's `strb` sequence.

### What the struct at main+0x3e62f10 actually is

It isn't a struct. `main+0x3e62f10` is a **lone BSS pointer
variable** holding P. Everything else in v4's `struct_hex` was
neighboring BSS globals, which is why the dump was a chimera —
real pointer (P itself, misread as "slots"), then:

- **+0x08**: a pointer to `main+0x38FA608`, a runtime-populated
  pointer table in main's BSS whose first entries decode
  (against v4's main base) to main+0x6A69D0 (text),
  main+0x2732E00 (text, 0x120 before the allocator),
  main+0x4A116C0 (outside main's image — another module),
  main+0x2B4BCB8 (rodata). Mixed text/rodata/external entries:
  vtable-like, some neighboring singleton's table. Definitively
  not a byte array — this was the false "tags".
- **+0x10 / +0x14**: dwords `1` and `41`. The 41 is
  `DAT_7103e62f24`, the **allocator's type-id global**
  (`ldr w23, [x22, #3876]` — compared against virtual
  type queries throughout FUN_7102733320). The wrong model's
  "stride" was this dword: a numerical coincidence that made
  v1–v4's misread look self-consistent, because 41 is also a
  plausible stride.
- **+0x18**: dword `41` (another small registration-cluster int).
- **+0x1c**: the 10-byte ASCII token `qTF0KXhpAY` + NULs —
  presumably an obfuscated name string in the neighboring
  registration data. It was never descriptor content.

### Why idx 0 looked right and idx 0x99 read as text

v4 computed slots with **base = P's value** (0x6e808b1300) and
stride 41 (the type-id dword). At idx 0 the address is P itself:
`q0 = *(P+0)` = the **real slots base** (0x6e80d85520) and
`q1 = *(P+8)` = the **real tags base** (0x6e80dcf8e0) — two
credible heap pointers, so idx 0 "validated" the wrong model.
(What the calibration called a credible entity candidate at
ped q1 was in fact the real generation-tags array.) At idx
0x99 the address is `P + 41·153 = P + 0x1881` — ~6 KB past the
small heap descriptor, inside unrelated neighboring heap
allocations, which is where the `0x6f00000000000000` qword and
ASCII-like bytes came from. Not a capacity limit, not a second
index space: wrong base, and idx 0 is the one index where a
wrong base in a pointer-shaped struct hides. A testable
prediction for v5's first run: with the corrected base, the
descriptor at P should show a plausible stride at +0x14, and the
tag bytes at `tags+0` (ped guid 0x2, idx 0) and `tags+0x99`
(vehicle guid 0x9902, idx 0x99) should both read `0x02`.

### Probe v5 — what changed (step 2 only)

- Artifact: **`routeb-probe/v5/build/routeb_probe_v5.nro`** —
  36,864 B, SHA256
  `866788aceeb48db0fcd03f935b7ef7411b43180ce82788b747caaf89a11bf2f7`,
  ModuleId `83fb25897c7f3fa40662f35bb39a010bd72ce6fe` (unique,
  non-zero; same plugin id `routeb-probe`, same verdict path,
  self-identifies `probe=v5`, init marker 5). Step 1 is v4's
  verbatim (audited fingerprint table, quorum matcher — the
  build audit ran and passed). v1 (`8efd9c14…`), v2 (`3bf8f0f0…`),
  v3 (`b01446a5…`), v4 (`c7d862e9…`) and the parked Route A build
  (`48156702…`) verified byte-untouched.
- **ReadPool dereferences**: `ReadPool(ptrAddr)` loads
  `P = *(u64*)ptrAddr`, refuses null/unreadable, and reads all
  fields at P (boot snapshot + fresh-per-attempt polling and
  `fields_changed` comparison — now including `desc` — carry
  over from round 2). New verdict keys: `pool_desc`,
  `pool_boot_desc`, `pool_free_tail`. The primary tag check is
  the corrected handler expression; masked7f remains the
  logged diagnostic mode.
- **Structural corroboration** (`resolve_mode=structural`):
  when the tag check fails, the slot+8 candidate is validated
  structurally — slot readable, entity non-null, entity header
  readable through +0x860, **vtable inside main's image span**
  (`main_base .. main_base + 0x3F00000`), audio pointer at
  +0x860 non-null, siren flags at +0xa0 readable (value
  captured). Pass = resolution. Evidence in the verdict:
  `veh_struct_ok`, `veh_struct_step` (first failed check:
  1 slot, 2 null entity, 3 header, 4 vtable range, 5 audio
  null, 6 flags), `veh_vtable`, `veh_audio`,
  `veh_struct_flags`, `ped_struct_ok`. The write test still
  requires resolution + flags read, whichever mode resolved.
- **Dumps**: `struct_hex` is now the real descriptor at P;
  `bss_hex` preserves the v1–v4 BSS-cluster view (its first
  qword should equal `pool_desc` — the pointer interpretation
  is itself checkable in the verdict); `slot_ped_win` /
  `slot_veh_win` carry 64 raw bytes of each slot;
  `tags_win_lo/hi` now read from the real tags array.

### What v5's verdict proves

| v5 outcome | Reading |
|---|---|
| `SUCCESS`, `resolve_mode=exact` | Expected path: corrected base makes the handler's own tag check pass; the flip/read-back/restore on the audio flags answers the Route B question end-to-end — a plugin **can** reach main, resolve a handle, and read/write the siren-data offset at runtime. |
| `SUCCESS`, `resolve_mode=structural` (tag fields still mismatching) | Memory route proven by the structural chain; the tag array has one more surprise in it, and `ped_tag_byte`/`veh_tag_byte` + `tags_win_*` (now read from the *real* array) show its actual bytes. |
| `NO_HANDLE_RESOLUTION` with sane descriptor (`pool_desc` non-null, plausible stride, full calibration) | The corrected model is seen but resolution still fails — `slot_*_win` + `veh_struct_step` localize which link (slot layout vs tag vs chain) disagrees. |
| `pool_desc=0x0` / `pool_unreadable` persisting | The pool pointer is genuinely late/null in this boot context — the fossil question returns, now asked about the right variable. |
