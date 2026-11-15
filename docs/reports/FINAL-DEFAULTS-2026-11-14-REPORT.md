# FINAL DEFAULT DLS SET — 2026-11-14

The embedded DLS defaults are replaced with the lamp-map line's final
14 files (`~/workspace/siren-lamp-map/ported/*.xml`). Data only: no
parser, compose, or engine code changed. The staged copies under
`docs/new-dls-defaults-2026-11-07/` were updated to the same bytes, so
the tree invariant (embedded string == staged file, byte-for-byte)
holds on the new set exactly as it did on the old.

## Candidate

- **NRO:** `lspdnx-c5b93184.nro` — 1,167,360 B
  SHA-256 `c5b93184664e717e9bf2fb843079f4ed014be01a339b1a300cea2c87b9301d41`
  ModuleId `9b8f866aaabf208a6d3c100073570fa9147ffa2e`
- **Source ZIP:** `lspdnx-src-c5b93184.zip`
  SHA-256 `1dd19c218927ab5c3f36960655ea17c4983527e4ae7f0983df186165c2ed2248`
  — byte-identical to the built tree (all 76 files cmp-verified), and
  a rebuild from the extracted ZIP alone reproduces the NRO
  byte-for-byte.
- **Base:** `c510560a4e051c304e9ea4c99171d86ee7b774436b3d6aea3bb82ca8bf2d3e08`
  — clean-built untouched and reproduced byte-for-byte (cmp against
  the delivered base NRO) before any edit. Badge v0.9.4.
- ⚠ **SIZE COLLISION:** 1,167,360 B is now shared FOUR ways —
  `0209ead8`, `a318a62b`, the base `c510560a`, and this `c5b93184`.
  Verify by SHA-256 before copying to SD; size proves nothing.

## Manifest diff vs the c510560a ZIP

- `src/dls_defaults.h` — the 14 embedded texts + a 5-line provenance
  note in the header comment.
- `tools/host-suite/batteries.cpp.inc` — host-suite fixture pins
  updated to the new defaults (see "Host suite" below). Test tooling
  only; proven not an NRO input (the clean rebuild after the fixture
  edit produced the identical NRO hash).
- Tree-only (not in the ZIP manifest, same as base):
  `docs/new-dls-defaults-2026-11-07/*.xml` ×14 updated to the ported
  bytes.

Nothing else in the tree differs from the base.

## Source-of-truth verification

Each ported file's MD5 was computed and the folder files were
cmp-verified byte-identical against `final-defaults-2026-11-14.zip`
(all 14 XMLs + PORT-REPORT.md identical). The embedded strings were
then extracted from the regenerated header mechanically and compared:
**embedded == staged == ported, byte-for-byte, all 14.**

| model | bytes | MD5 (embedded == ported file) |
|---|---|---|
| police | 5940 | `86b2067a4a60564e78b1b442f35877e8` |
| police2 | 5835 | `385c842028c399950258b87618f177ef` |
| police3 | 5859 | `a7465ab7a966af30c7dfefdb53c72abe` |
| police4 | 5921 | `27e6196539cdc6767f1e092bbcf10e77` |
| policeb | 5772 | `0c33b9245d8f571452c26244101add29` |
| policeold1 | 5846 | `e7ade05f1e0156675a0d1d2729084d85` |
| policeold2 | 5760 | `0cedb9c907f230dbc3a8484d16e01639` |
| policet | 5868 | `875e2a086c2b3c88e8f01b8ff473abb3` |
| fbi | 5936 | `9e28c41ff1f61200fb07d6ab93bc188b` |
| fbi2 | 5893 | `9811d5543799cfc78fbe8dca6461863d` |
| sheriff | 5927 | `59c50ebc9c081f689303987540e8db47` |
| sheriff2 | 5838 | `48477dd37d8003bd902c56b90800ab3c` |
| pranger | 5836 | `7de068e61d03d2e3538c3b90a202c609` |
| riot | 5825 | `eab038a618d45a3408aee492f9c8e85b` |

policeb is byte-identical to its previous default (unchanged by the
lamp-map line); the other 13 differ.

## Stage 3 — stock untouched, verified mechanically

Per car, the Stage 3 section — the `<Stage index="3" stock="1"/>`
declaration line plus the full `<Mode name="Stage 3">…</Mode>` block
(1,345 B each) — was extracted from the OLD embedded defaults and the
NEW embedded defaults and compared byte-for-byte:

| model | Stage 3 block MD5 (old == new) | result |
|---|---|---|
| police | `362a92bf6dfc…` | identical |
| police2 | `a4ad89c18fa7…` | identical |
| police3 | `8fcd3233b4fa…` | identical |
| police4 | `0a2766a769e2…` | identical |
| policeb | `38726f7bbfb6…` | identical |
| policeold1 | `de9597551ef6…` | identical |
| policeold2 | `cb7e784bf24e…` | identical |
| policet | `48314ef7c39d…` | identical |
| fbi | `537d4dd98ec9…` | identical |
| fbi2 | `79f87ba580fc…` | identical |
| sheriff | `b34728d3c2aa…` | identical |
| sheriff2 | `2967b57f9f14…` | identical |
| pranger | `2967b57f9f14…` | identical |
| riot | `f0934d9aa705…` | identical |

**14/14 identical** — the claim holds; no Stage 3 block moved.

## What the new set changes (per PORT-REPORT.md)

- **fbi / fbi2 Stage 2:** id 13 authors `000AFF` — the right-rear group
  is uniformly blue now (stock table had it red among blue neighbours);
  fbi Stage 2 id 15 authors `FF0300` (was light blue among reds).
- **fbi Stage 1:** deck alternation is strict position alternation (the
  rank-duplication stutter is gone); the white deck lamp id 11 is
  explicitly authored amber. Same white-lamp authoring on fbi2 id 11
  and police3's rear fascia whites (ids 10/11, Stage 1 amber);
  police3 Stage 2 id 12 authors blue.
- **LED pass on the config stages (1–2):** lit lamps author the LED
  colours (`FF0300` / `000AFF` / `FF4800`) — e.g. police Stage 2 id 1
  authors `FF0300`, and the policet/policeold1 bars burn LED red/blue
  in Stage 2 instead of the halogen shades.
- White-lamp disposition (already verified, stated for the record):
  the Phase 4 compose's §6.5 exception (`DlsModeAuthorsColor`) writes
  an authored colour word on white-stock lamps, so the Stage 1
  white-lamp authoring above (fbi id 11, fbi2 id 11, police3
  ids 10/11) takes effect in game.

## Gates

- Base reproduced byte-for-byte before editing ✓
- Fingerprint audit 5/5 ✓ · signature audit PASS ✓ · post-checks PASS ✓
- Clean == incremental byte-identical (both `c5b93184…`) ✓
- Rebuild from the source ZIP reproduces the NRO byte-for-byte ✓
- Census 116 (9 Check / 10 Check1 / 97 Check2) — unchanged from base ✓
- **Host suite 162 passed, 0 failed** ✓ — with one disclosure: the
  first run on the new defaults was 158/4. All four failures were the
  suite's own pins of the OLD defaults' authored-colour facts, each
  one an intended change in the new set: the corpus battery's Stage 1
  colour counts (police3 10→12, fbi 13→14, fbi2 11→12 — exactly the
  white-lamp authoring) and the compose battery's negative pin that
  police Stage 2 id 1 authors no colour (it now authors LED red; the
  negative control moved to id 2, which authors nothing, and id 1
  became a positive pin). The fixture values were updated to the new
  facts — no check was removed or weakened, no parser/compose/engine
  code was touched, and the NRO hash is proven identical before and
  after the fixture edit.

## Hardware rows

- **fbi / fbi2, Stage 2:** right-rear lamp is BLUE now; on fbi the
  left-rear lamp is RED.
- **fbi, Stage 1:** the rear deck alternates cleanly (no two adjacent
  lamps on the same phase); lamp 11 burns amber, not white.
- **policet / policeold1, Stage 2:** LED red/blue — the deeper LED
  colours, not the halogen shades.
- **police3, Stage 1:** the rear fascia whites burn amber.
