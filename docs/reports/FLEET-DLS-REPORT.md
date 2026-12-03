# FLEET DLS DEFAULTS — ORDERED SET VERIFICATION — 2026-11-16

**Verdict: ALREADY-LANDED, ALL 14. Nothing built.** Every embedded
default in the current tree is byte-identical to the ordered corrected
set (`~/workspace/siren-lamp-map/ported/*.xml`). No candidate, no tree
edit — the tip stays `18fc33ad`, the build StarkillerVv already has.

## How this was verified (no step taken on trust)

1. **Ordered files on disk.** All 14 files in
   `siren-lamp-map/ported/` MD5-match the ordered list exactly; the
   contents of `final-defaults-2026-11-14.zip` were extracted and
   MD5-match the folder, file for file.
2. **Embeds extracted as the compiler sees them.** Each
   `R"XML(...)XML"` literal in `src/dls_defaults.h` was extracted
   mechanically (bytes between the delimiters, nothing interpreted),
   MD5'd, and byte-compared against its ordered file: **14/14
   byte-identical**, lengths equal.
3. **Shipped bytes.** Each ordered file's full byte sequence occurs
   verbatim in the delivered base NRO `lspdnx-18fc33ad.nro`
   (offsets in the table) — the set is not just in the source, it is
   in the binary he is booting.
4. **Tree invariant.** The staged copies under
   `docs/new-dls-defaults-2026-11-07/` also MD5-match the ordered
   set, all 14 — embedded == staged == ordered.
5. **Base reproduction.** The untouched tree clean-built with
   `build.sh` reproduces the base byte-for-byte: SHA-256
   `18fc33ad58d4ddac2976932ed16a30ef4e1333a816f3232906c61a59f789bd30`,
   1,318,912 B, ModuleId `83739b7fd2c43ab4b9ae24f60032716032e924f4`;
   fingerprint audit 5/5, signature audit PASS, post-build checks
   PASS.
6. **Host suite: 182 passed, 0 failed** — including the
   `[corpus: 14 embedded defaults]` battery, 29/0, run against the
   tree's current sources. Self-test census: nothing built, nothing
   moved (the boot self-test parses all 14 defaults as shipped).

Provenance: this set was embedded on 2026-11-14 as candidate
`c5b93184` (see `FINAL-DEFAULTS-2026-11-14-REPORT.md`) and has ridden
every stack since, through the records-cap and audit-fix chains to
tip `18fc33ad`. This run re-verified it end to end rather than
assuming the ride.

## Per-car table

| Car | Ordered MD5 | Embedded MD5 (unchanged) | Verdict | Bytes | Verbatim in `18fc33ad` NRO at |
|---|---|---|---|---|---|
| police | `86b2067a4a60564e78b1b442f35877e8` | `86b2067a4a60564e78b1b442f35877e8` | already-landed | 5940 | 0x1099f0 |
| police2 | `385c842028c399950258b87618f177ef` | `385c842028c399950258b87618f177ef` | already-landed | 5835 | 0x108320 |
| police3 | `a7465ab7a966af30c7dfefdb53c72abe` | `a7465ab7a966af30c7dfefdb53c72abe` | already-landed | 5859 | 0x106c30 |
| police4 | `27e6196539cdc6767f1e092bbcf10e77` | `27e6196539cdc6767f1e092bbcf10e77` | already-landed | 5921 | 0x105500 |
| policeb | `0c33b9245d8f571452c26244101add29` | `0c33b9245d8f571452c26244101add29` | already-landed | 5772 | 0xf7020 |
| policeold1 | `e7ade05f1e0156675a0d1d2729084d85` | `e7ade05f1e0156675a0d1d2729084d85` | already-landed | 5846 | 0xfb430 |
| policeold2 | `0cedb9c907f230dbc3a8484d16e01639` | `0cedb9c907f230dbc3a8484d16e01639` | already-landed | 5760 | 0xf9da0 |
| policet | `875e2a086c2b3c88e8f01b8ff473abb3` | `875e2a086c2b3c88e8f01b8ff473abb3` | already-landed | 5868 | 0xf86b0 |
| fbi | `9e28c41ff1f61200fb07d6ab93bc188b` | `9e28c41ff1f61200fb07d6ab93bc188b` | already-landed | 5936 | 0x103dc0 |
| fbi2 | `9811d5543799cfc78fbe8dca6461863d` | `9811d5543799cfc78fbe8dca6461863d` | already-landed | 5893 | 0x1026b0 |
| sheriff | `59c50ebc9c081f689303987540e8db47` | `59c50ebc9c081f689303987540e8db47` | already-landed | 5927 | 0x100f80 |
| sheriff2 | `48477dd37d8003bd902c56b90800ab3c` | `48477dd37d8003bd902c56b90800ab3c` | already-landed | 5838 | 0xff8b0 |
| pranger | `7de068e61d03d2e3538c3b90a202c609` | `7de068e61d03d2e3538c3b90a202c609` | already-landed | 5836 | 0xfe1e0 |
| riot | `eab038a618d45a3408aee492f9c8e85b` | `eab038a618d45a3408aee492f9c8e85b` | already-landed | 5825 | 0xfcb10 |

Embed locations (all in `src/dls_defaults.h`, untouched): literals
`kDlsDefault_police` L24, `police2` L128, `police3` L232, `police4`
L336, `fbi` L440, `fbi2` L544, `sheriff` L648, `sheriff2` L752,
`pranger` L856, `riot` L960, `policeold1` L1064, `policeold2` L1168,
`policet` L1272, `policeb` L1376; index table `kDlsDefaults` L1480.

Ambulance / firetruk: no embedded config — plain stock, per his
standing pick. Nothing to embed, nothing embedded.

## What the set carries (per the PORT-REPORT)

Unmarked colour fixes (fbi/fbi2 rear id 13 uniformly blue, fbi id 15
red), fbi Stage 1 deck strict alternation, white-stock lamps
explicitly authored (fbi/fbi2 id 11, police3 ids 10/11), police3
Stage 2 id 12 authored blue, and the fleet-wide LED pass on the
config-defined Stages 1–2 (every lit lamp resolves to FF0300 /
000AFF / FF4800 / FFFFFF; amber stays amber). **Stage 3 is
byte-identical stock on all 14** — verified as part of the byte
equality above; in game Stage 3 restores the game's own table, so
the halogen stock colours of settings 5/8 (policet/policeold1,
policeold2) showing in Stage 3 is by design ("Good if stock dont
touch"), not a miss.

## Hardware rows — standing rendering questions only

No car was replaced, so no new rows arise from this order. The rows
already owed on this set, on tip `18fc33ad`:

- **fbi2 (setting 12), Stage 1:** rear-top lamp 11 is white-stock
  and now authored amber — does the authored amber render, with all
  four rear lamps in strict alternation and lamp 11 lit?
- **fbi (setting 12), Stage 1 + 2:** deck lamp 11 authored amber on
  white-stock (Stage 1, strict alternation, no stutter); Stage 2
  rear group uniformly blue (id 13) and id 15 red on the left.
- **police3 (setting 2), Stage 1 + 2:** rear fascia whites 10/11
  authored amber — do they render amber? Stage 2 id 12 renders blue
  on the right end.

The other 11 cars carry no open rendering question from this set;
their bytes are the same ones already booting in `18fc33ad`.
