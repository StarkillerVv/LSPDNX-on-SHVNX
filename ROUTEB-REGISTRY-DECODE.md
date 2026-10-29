# Route B follow-up (i) — runtime native-registry decode spec

**Status: PREPARED, GATED.** Written 2026-10-17 (proactive pass) while the
Route B probe awaits its hardware run. This is follow-up (i) from
`ROUTEB-PROBE.md` §A2 — the registry walk that recovers the
`VEHICLE::SET_VEHICLE_SIREN` / `IS_VEHICLE_SIREN_ON` handler addresses,
whose field writes give the visual siren sequencer base. **No code is
built from this until the probe verdict is SUCCESS** (per the standing
route decision: no DLS build work and no promises until the verdict is
reported). If the verdict is a failure tag, this doc is shelved with the
route.

**What is new here:** `ROUTEB-PROBE.md` said the registry at
`main + 0x3dd6220` is "XOR/LCG-obfuscated" and would need the
deobfuscation replayed. The replay is now fully derived statically —
both the registrar and the game's own lookup were read side by side and
their formulas agree exactly. A dump probe built after SUCCESS does not
need to guess anything below.

## Sources (all from our decompiled main NSO, base 0x7100000000)

- **Registrar (writer):** `FUN_7102635d08`, `decompiled_0068.c` in
  `~/workspace/game_nx/out_main/` — allocates each node, obfuscates
  count / next-pointer / hashes, maintains the global LCG state at
  `main + 0x308e3a0` (`DAT_710308e3a0`, step `x * 0x343fd + 0x269ec3`,
  32-bit).
- **Lookup (reader):** inside `FUN_7102632d40` (same file, registry loop
  at ~line 26478) — this is the script-load native resolution: for each
  hash in a script's native table it walks the registry and replaces the
  hash with the handler pointer. Its decode expressions are the ground
  truth the formulas below were checked against.
- Registry bucket array: `main + 0x3dd6220` (`DAT_7103dd6220`), 256
  buckets × u64 head pointer (obfuscated, see below). Bucket index =
  `hash & 0xff`.

## Node layout (node size 0x100, allocated 0x100/0x10-aligned)

| Offset | Size | Contents |
|-------:|-----:|----------|
| +0x00 | u64 | Next-node pointer, XOR-obfuscated (decode below) |
| +0x08 | u32 | Node seed `S` (the LCG output current when this node was created; stored in clear) |
| +0x0c | u32 | Unused by registrar/lookup paths read |
| +0x10 | 7 × u64 | Handler pointers, in clear, entry `i` at +0x10 + 8·i |
| +0x48 | u32 | Count word A |
| +0x4c | u32 | Count word B |
| +0x50 | u32 | Unused (gap before first hash triple) |
| +0x54 + 16·i | u32 | Entry i hash low word, obfuscated |
| +0x58 + 16·i | u32 | Entry i hash high word, obfuscated |
| +0x5c + 16·i | u32 | Entry i hash seed `E_i` (in clear) |
| +0x60 + 16·i | u32 | Unused by registrar/lookup paths read |

Capacity is **7 entries per node** — proven by the registrar's full-node
check: it only allocates a new node when the decoded count equals 7
(`(B ^ (u32)(node + 0x48) ^ A) != 7` gates reuse of the head node).

## Decode formulas (u32 arithmetic throughout)

Let `N` = node address, `A` = u32@N+0x48, `B` = u32@N+0x4c,
`S` = u32@N+0x08.

- **Entry count:** `count = B ^ A ^ (u32)(N + 0x48)`
  (lookup: `node[0x12] ^ (uint)(node + 0x12) ^ node[0x13]` in u32 units.)
- **Next node:** `key = S ^ (u32)N`;
  `next = (u64)(u32@N+4 ^ key) << 32 | (u32@N+0 ^ key)`;
  `next == 0` ends the bucket chain.
  (Registrar side: it stored the old head XORed with the 32-bit mask
  `LCG ^ (u32)new_node` repeated in both halves — the same key, since
  the stored seed `S` is that LCG output.)
- **Entry i hash:** let `T` = address of the hash triple = `N + 0x54 + 16·i`,
  `E` = u32@T+8 (the entry seed).
  `hash_low  = u32@T+0 ^ E ^ (u32)T`
  `hash_high = u32@T+4 ^ E ^ (u32)T`
  `hash = (u64)hash_high << 32 | hash_low`
  (Registrar stored `E ^ hash_low ^ (u32)T` and `E ^ hash_high ^ (u32)T`
  plus `E` itself at T+8 — lookup's `CONCAT44` expression reduces to
  exactly this.)
- **Entry i handler:** u64@N+0x10+8·i, in clear.

No global state is needed to decode: the LCG chain lives in the
registrar's writes, but every value needed for decoding is stored
in-node (node seed at +0x08, per-entry seeds at T+8). A passive reader
never touches `main + 0x308e3a0`.

## Dump-probe design (build only after SUCCESS)

1. Same base-walk + svcQueryMemory validation discipline as
   `routeb-probe/` — validate every node pointer before dereferencing,
   cap chain length per bucket (e.g. 64 nodes) and total entries.
2. Walk all 256 buckets; for each entry emit `(hash, handler - main_base)`
   as handler RVA (stable across runs; raw pointers are not).
3. Output sizing: the registry holds every registered native (thousands
   of entries). At 16 B/entry binary that can exceed the 64 KiB
   `scriptSaveFile` cap noted for plugin settings files — so write
   **multiple chunked files** (e.g. one per 32 buckets) or a compact
   binary packing; do not assume one file suffices. Verify the actual
   write cap on the first chunk before trusting later chunks.
4. Identification of the targets once the dump lands — two independent
   routes, use both:
   - **Hash match:** get the exact 64-bit hashes for
     `VEHICLE::SET_VEHICLE_SIREN`, `IS_VEHICLE_SIREN_ON` (and neighbours
     `SET_VEHICLE_SIREN_ON_TIME` / `SET_VEHICLE_HAS_SIREN` if present in
     this build) from a reference original compiled with our own pipeline
     that calls only those natives, and extract its native-hash table —
     in-house 2699 hashes, no PC data. (Verify the table extraction on a
     known native first, e.g. one whose handler we already know.)
   - **Behavioural fingerprint:** the correct handler resolves a vehicle
     handle through the GUID pool at `main + 0x3e62f10` and writes/reads
     a small field on the vehicle or a sub-object — disassemble
     candidates in the dump's VEHICLE-hash neighbourhood and look for
     that shape.
5. Once a handler is identified, its field writes are read in the
   decompilation the same way the audio handlers were in Stage A — that
   offset becomes the visual sequencer base, and only then does any DLS
   implementation discussion reopen.

## Risks / honesty

- Formulas are proven against the registrar and lookup **code**, not
  against live memory — the same static-vs-hardware gap as the probe
  itself, one level down. The dump probe's first sanity check is
  therefore structural: decoded counts must be 1–7, next-pointers must
  land in plausible mapped regions, and at least one known handler
  (e.g. an AUDIO siren native whose address range we know) must appear.
  If the structure check fails, stop — do not iterate guesses on
  hardware.
- Offsets are married to this exact build (main + 0x3dd6220 bucket
  array, node layout above); the port is frozen, so this is acceptable,
  but the doc must not be reused against any other binary.
