# SELECTOR BLOCK PROBE — diagnostic build report (2026-11-14)

**THIS IS A DIAGNOSTIC, NOT A FIX.** Its job is to convict, from a
hardware log, why the recording-prompt suppression write lands
(`replay prompts: suppression armed pre=0 post=1` in his
stations_14_m9eh.txt) yet the "A Start Recording / Y Turn On Action
Replay" pair still posts (his verdict on f43b0edd: car and on foot,
on and off duty). The production suppression write shipped in
f43b0edd is **unchanged** in this build. Do not stack this candidate
as a fix; it is the instrument for the next one.

- Candidate: `68a91241361cc9d74ee42c2d15a600f29938058ada4d06468b879eb05936b3a1`
  (1,126,400 B, ModuleId `d5687e6c42896b3572b89d5af7101a5a5fefbb35`)
- Base: `3fdc70a6504a1ba759ff89c6b09a9e6a2a88f3afdb1f92b077960215ef3880b2`
  (tow pass), clean-reproduced byte-for-byte before any edit.
- Badge: v0.9.4 (unchanged).
- Source diff vs base: exactly 3 files — `src/core.cpp` (one call
  site), `src/dls_mem.cpp` (the probe), `src/dls_mem.h` (one
  declaration). Source ZIP `2ec18787e5a1cdbae8171ae9542f3c0589a160e8a4710d0e699ec519c731cab9`,
  76 entries, verified byte-identical to the built tree.
- Size note: 1,126,400 B is a NEW size (no other delivered NRO at
  it) — verify by SHA-256 anyway, as always.

## Which shape shipped, and why

**The fallback shape shipped: block-identity log + readback sampler.
There is no second write — because the desk pass disproved the
premise that there is a second block to write.**

The brief's surviving conviction class was per-program global
blocks: `getGlobalPtr` resolving the HOST program's block while the
selector reads its own. The desk pass (citations below) proved the
opposite on all three legs:

1. **The host route is program-agnostic.** SHVNX
   `source/core/engine_api.cpp` `EngineApi::Global(index)` reads a
   banked table in the game image — blocks at main+0x3DD5BD8, sizes
   at main+0x3DD5DD8 (`targets/6e3e9b3af5746e74b615bd981080c9271bc226620/engine-api.json`:
   RVAs 64838616 / 64839128) — `bank = index>>18`,
   `slot = index & 0x3FFFF`, with an `IsWritable` check. Its
   `Context()` gate (TLS / active-thread checks) decides **when**
   the call works, never **which** memory it names. The plugin API
   chain is `sdk/plugin_api.cpp:31` → `extensions->global(...)`
   (`include/extensions.h:53`) → host `plugin_loader.cpp:180`.
2. **The VM uses the same table and the same formula.** The
   interpreter's GLOBAL_U24 load/store/push-address handlers
   (game binary RVAs 0x2634D34 / 0x2634D60 / 0x2634D90, capstone
   disassembly) resolve a bytecode global index through
   main+0x3DD5BD8 with bank `(idx>>18)&0x3F`, slot `idx&0x3FFFF`.
   One global address space; cell 23412 is one physical cell.
3. **The selector owns no block at all.** Programs register their
   globals into that space keyed by bank = header GlobalsCount>>18
   (allocator at RVA 0x2633710; callers 0x26332D0 and 0x2637A44,
   both guarded `count != 0`). The shipped `selector.nsc` header
   GlobalsCount (+0x28) is **0** — it allocates nothing. Its
   `g_sSelectorUI` tree (bytecode base 23192, bank 0) lives in the
   shared bank-0 allocation owned by whichever program carries the
   globals tree. There is no selector-private block; a "registry
   walk to the selector's block" has no target. (Program object
   fields used below, disasm-derived: +0x28 globals count, +0x58
   name hash.)

What the desk pass could **not** acquit — and what only hardware
can settle — is the runtime behaviour: whether the two routes
alias the same physical cell in the running game, whether the
selector program is registered in this session at all, and what
the cell actually does while the wheel is held. The shipped probe
measures exactly those three.

Frame phase, for the record, is acquitted a third way: selector.sc
`DO_CONTROLLER()` runs `MAINTAIN_AMBIENT_SELECTOR()` and
`MAINTAIN_SELECTOR_UI()` (the pair's gate — the flag is the first
term of `IS_REPLAY_RECORDING_UI_SAFE_TO_USE()`, selector.sc:844/854)
**before** `MAINTAIN_SELECTOR_RUNTIME_STATES()` copies the flag to
its LastFrame static and zeroes it (selector.sc:697–707; shipped
bytecode load 6063 / store 6072, the only store to the cell). A
per-frame write is therefore observed by the next check at the
latest, from any phase. If the log shows the cell pinned at 1 while
the pair posts, the gate in the running build does not read this
cell — that is a finding, not a timing bug.

## The instrument (dls_mem.cpp, `SelectorProbeTick`)

Called from `Run()` **immediately before** `ReplayPromptSuppress()`,
so every sample reads the cell as the previous frame left it, not
as our write just made it. Every dereference is gated; any gate
failure leaves the probe inert and the game untouched.

1. **Identity** (once; 5 s retry cadence until out). Reads the bank
   table directly, bypassing the host: `block = blocks[0]`,
   `size = sizes[0]`; compares with the host-resolved block
   (`getGlobalPtr(23412) − 23412×8`):
   `selector probe: block=<addr> size=<n> host-block=<addr> same=<0|1>`
   Gates: main base known (the tree's own `DlsPinMainBase()`), raw
   block non-null, raw size must cover 23412.
2. **Registry** (once). Scans the VM's program table
   (main+0x3DD5560 — the table `vm_tick` at RVA 0x2633E40 resolves
   a thread's program from: bucket byte at table+(hash&0x1F)+1,
   entry pointer at table+idx×8+0xD8, chain byte at
   table+idx+0x21, name hash at program+0x58) for
   joaat("selector") = 0x76F8DF52 — the interpreter's own chain
   walk, plus a linear scan of the same pointer slots. Every
   candidate is validated (8-aligned, vtable inside the main
   image) before its +0x58 is read; the hash match is the
   acceptance gate. Logs:
   `selector probe: selector program=<addr> gcount=<n>`
   (gcount = the program's header GlobalsCount at +0x28; **0 is
   expected** for selector and cross-checks the walk).
   A live-thread walk was **not** derivable — vm_tick is
   vtable-dispatched and has no static caller walking a thread
   array — so registration plus the witness cell below carry the
   "is the selector alive" evidence.
3. **Wheel sampler.** While INPUT_CHARACTER_WHEEL (19) is held
   (groups 0/2, pressed or disabled-pressed — the in-car D-pad
   Down block disables it), one line per 500 ms:
   `selector probe: sample host=<v> raw=<v> feed=<v> chg=<0|1>`
   - `host` = cell 23412 read via `getGlobalPtr`;
   - `raw` = cell 23412 read via the table block directly;
   - `feed` = cell 23413, `bFeedAddedForRecording` — the flag's
     struct neighbour, written **only** by selector code (shipped
     bytecode stores at 14530 / 17989);
   - `chg` = whether `raw` (or `host` before identity lands)
     differs from the previous sample of the same hold.
   Wait reasons, logged once per change:
   `selector probe: wait reason=<n>` — 1 no main base · 2 host
   pointer null · 3 bank 0 not allocated · 4 bank 0 too small ·
   5 selector program not registered.

### How to read the log

- `same=0` on the identity line → the routes do **not** alias; the
  block conviction lives after all, and the raw route is the one
  the selector reads. (Desk says this cannot happen; the line
  exists to prove it either way.)
- `same=1`, and samples show `raw` falling to 0 between our writes
  (chg=1 at raw=0) → the selector's own clear touched **this**
  cell: the cell is right, the write is seen, and the hunt moves
  to why the post path still fires (gate/build variant).
- `feed` moving 0→1 during a hold → the selector's record-feed
  lifecycle ran in this block; the running selector and this
  struct are the same one.
- `raw` pinned at 1 across a whole hold, `feed` still, pair still
  posts → in the running build the pair is not gated by this cell;
  next hunt is the poster itself, not the write.
- `wait reason=5` persisting → the selector program never
  registered in this session; whatever posts the pair is not
  selector.nsc.

## Gates

- Base reproduced byte-for-byte before editing (clean build of the
  untouched tree = `3fdc70a6…`).
- Fingerprint audit 5/5 · signature audit PASS · post-checks PASS
  (clean and incremental).
- Clean build == incremental build, byte-identical (`cmp` clean).
- Host suite: **162 passed, 0 failed** (unchanged — the probe
  touches no DLS decision function; it is not host-suite coverage).
- Boot self-test census: **115** (unchanged). Boot headline
  `passed=8` expected as usual.

## Hardware rows (diagnostic run)

1. Boot the candidate; let it sit ~15 s (the identity/registry
   lines land within the first seconds after the DLS memory scan
   finds the main base).
2. In a car: hold D-pad Down for ~3 s (the character wheel) —
   prompts may still show; that is expected on a diagnostic.
3. On foot: hold D-pad Down for ~3 s again.
4. Bring back **stations.txt**. The three `selector probe:` line
   families settle the block question either way; no other
   observation is needed from this run.
