# STAGE1-ALTERNATION — embedded DLS defaults replaced for four cars

**Order (StarkillerVv, 2026-11-16, via the Siren lamp map chat):** replace the
embedded DLS defaults for police3, police4, policet and policeold2 with the
corrected bytes from `~/workspace/siren-lamp-map/ported/` — proper working
Stage 1 DLS (Stage 1 re-alternation: adjacent lamps sharing a phase re-phased
strictly by x position), even though the cars already had embeds in the
latest build. Detail: `siren-lamp-map/ported/PORT-REPORT.md`, section
"Fleet Stage 1 alternation fix — 2026-11-16".

**Candidate:** `b6d6a7fb`
- SHA-256: `b6d6a7fb29cfb5c158952befcbeb7194bc8453f823a1953d337b52d41032738d`
- Size: 1,318,912 B — ⚠ **size collision**: identical size to the base
  `18fc33ad` and to CFIX-SCHED `5d9c8816`. SHA-256 is the only distinguisher;
  verify by hash before booting.
- ModuleId: `fcd58c57ebb390224d6cc17b884dfd24c563402f`
- NRO: `~/workspace/lspdnx-b6d6a7fb.nro`
- Source ZIP: `~/workspace/lspdnx-src-b6d6a7fb.zip` (SHA-256
  `5a40847bc6d5ba2c31ed4de01d461663a4e95f5b4575e74e1e432114e555b89f`) —
  proven byte-identical to the built tree: unzipped standalone and rebuilt,
  producing the identical NRO hash.

**Base:** `18fc33ad` (SHA-256
`18fc33ad58d4ddac2976932ed16a30ef4e1333a816f3232906c61a59f789bd30`,
1,318,912 B) — reproduced byte-for-byte with `build.sh` before editing.

## The change

One file: `src/dls_defaults.h`. The `R"XML(...)XML"` literals for the four
cars were replaced with the ordered files' bytes **verbatim** — no
reformatting, no normalising, no edits. All four replacements are
length-preserving (sequence-word swaps only), and a before/after diff of
each embed confirms the changes are confined to Stage 1 `sequence="…"`
words (1010… ↔ 0101… phase alternation); colours, attributes and Stages
2–3 are byte-identical to before — including policet Stage 2's zeroed
white centre lamp 4, which is part of the ordered bytes.

### Per-car embedded MD5s (before → after)

| Car | Before (in `18fc33ad`) | After (ordered bytes) |
|---|---|---|
| police3 | `a7465ab7a966af30c7dfefdb53c72abe` | `b990c570a2a64e37b186b71985fd79bd` |
| police4 | `27e6196539cdc6767f1e092bbcf10e77` | `195391a9169fdcfb1d5b93437417dbcf` |
| policet | `875e2a086c2b3c88e8f01b8ff473abb3` | `d0b48a735078f2b144ec9341f8484d4b` |
| policeold2 | `0cedb9c907f230dbc3a8484d16e01639` | `3981d0b5e217562dd12d0a7ce60a1e95` |

The four source files' MD5s were re-verified against the ordered values
before embedding — all matched.

## 14-car guard table (post-edit extraction from `src/dls_defaults.h`)

The other 10 embeds still MD5-match the 2026-11-14 verified set; the four
replaced cars match the NEW ordered MD5s. Guard: **PASS, no mismatches.**

| Car | Embedded MD5 (after) | Expected |
|---|---|---|
| police | `86b2067a4a60564e78b1b442f35877e8` | 2026-11-14 set ✓ |
| police2 | `385c842028c399950258b87618f177ef` | 2026-11-14 set ✓ |
| police3 | `b990c570a2a64e37b186b71985fd79bd` | NEW ordered ✓ |
| police4 | `195391a9169fdcfb1d5b93437417dbcf` | NEW ordered ✓ |
| policeb | `0c33b9245d8f571452c26244101add29` | 2026-11-14 set ✓ |
| policet | `d0b48a735078f2b144ec9341f8484d4b` | NEW ordered ✓ |
| policeold1 | `e7ade05f1e0156675a0d1d2729084d85` | 2026-11-14 set ✓ |
| policeold2 | `3981d0b5e217562dd12d0a7ce60a1e95` | NEW ordered ✓ |
| fbi | `9e28c41ff1f61200fb07d6ab93bc188b` | 2026-11-14 set ✓ |
| fbi2 | `9811d5543799cfc78fbe8dca6461863d` | 2026-11-14 set ✓ |
| sheriff | `59c50ebc9c081f689303987540e8db47` | 2026-11-14 set ✓ |
| sheriff2 | `48477dd37d8003bd902c56b90800ab3c` | 2026-11-14 set ✓ |
| pranger | `7de068e61d03d2e3538c3b90a202c609` | 2026-11-14 set ✓ |
| riot | `eab038a618d45a3408aee492f9c8e85b` | 2026-11-14 set ✓ |

## Shipped-bytes proof

Each replaced car's ordered byte sequence occurs **verbatim, exactly
once** in the built NRO; the old (pre-fix) byte sequences are absent.

| Car | NRO offset (hex) | NRO offset (dec) | Occurrences | Old bytes present |
|---|---|---|---|---|
| police3 | `0x106c30` | 1,076,272 | 1 | no |
| police4 | `0x105500` | 1,070,336 | 1 | no |
| policet | `0xf86b0` | 1,017,520 | 1 | no |
| policeold2 | `0xf9da0` | 1,023,392 | 1 | no |

## Gates

- Base `18fc33ad` reproduced byte-for-byte before editing ✓
- Fingerprint audit: **5/5** ✓
- Signature audit: **PASS** (9 settings × 20 colors unmask exactly to
  kDlsFleet; model→setting map consistent) ✓
- Post-build checks: **PASS** ✓
- Clean build == incremental build: byte-identical (both
  `b6d6a7fb29cf…`) ✓
- Host suite: **182 passed / 0 failed** — held; no embedded-defaults
  corpus expectation moved (the new bytes parse to the same corpus
  shape; only Stage 1 sequence words differ) ✓
- Self-test census: held — data-only change inside string literals, no
  self-test code touched; the boot self-test parses all 14 embeds
  through ParseDlsText as before ✓

## Hardware rows (his verdicts)

- **police3** — Stage 1 lightbar flashes in strict 1010/0101 alternation
  (no adjacent lamps sharing a phase).
- **police4** — Stage 1 visor strip and rear deck alternate strictly.
- **policet** — Stage 1 roof row alternates strictly; Stage 2 centre
  lamp 4 stays dark (authored zeroed white lamp, unchanged).
- **policeold2** — Stage 1 bar alternates strictly in x order.
- All other cars unchanged: spot-check any one (police / fbi2 / sheriff)
  — Stage 1 identical to the previous build.
- A per-car `dls-<model>.xml` override in the settings folder still wins
  over the embedded default, as before — remove any stale override for
  these four cars before judging the new embeds.
