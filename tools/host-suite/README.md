# Host suite — the PC side of the build

StarkillerVv's call (2026-11-08): the boot self-test had grown
deterministic batteries that don't belong in the game's startup
path — "theres a lot we dont need to test.. like the 14 dls
configs" — and his clarification of where they belong: "Pc
pipeline is you building the mod." This directory is that
pipeline. The batteries now run here, on the host, as part of
the build; a failure fails the build and never reaches the
Switch. The boot test keeps only its light init-safety content
plus a minimal DLS presence (embedded default exists, one
parser smoke, the sheriff resolve).

## Run it

```
tools/host-suite/run.sh
```

Exit code 0 = every battery passed. Run it after any change to
`src/dls.cpp`, `src/dls_mem.cpp`, `src/dls_defaults.h` or the
parser/compose/forcer logic, before calling a build done.

## What it covers

Eleven batteries, 128 checks at the 2026-11-08 port:

| Battery | Checks | Covers |
| --- | --- | --- |
| embedded + parser fixtures | 29 | embedded police readings; fixtures 1–5: stage model, cycle derivation/walk, Stage 3 ignore rule, single-stage files |
| final configs (Livelights v22 finals) | 5 | the two ~9 KB final configs: parse, authored phases field-for-field, steady totals |
| legacy compose | 17 | compose against a stock table image (finals + fixtures), zero residue across switches, rate precedence, malformed values, head/tail words |
| siren step + demand | 23 | DlsSirenStep plans per leg, the yield-correction declared fence, DlsSirenDemand resolution (mute= leg overrides bundle; yield demand bundle-only since the yield= leg's 2026-11-13 retirement), apply latch, state lines |
| attach + initial stage | 6 | fresh-instance defaults, DlsAttach landings (legacy Stage 3 / declared OFF), DlsInitialStage |
| corpus: 14 embedded defaults | 29 | every embedded default's declared structure + Stage 1/2 steady sets, phase and colour counts |
| pullover legacy attribute | 1 | pullover= parses whole as inert data (stock-stage carry included) since the per-stage permission's 2026-11-13 removal |
| yield legacy attribute | 3 | A file carrying yield= parses as the same file with it deleted (2026-11-13 retirement): nothing stored, no presence from it, demand Auto from the absent bundle |
| declaration edge forms | 5 | gapped/duplicate/unordered/oversized `<Stages>` declarations, refused whole or read as declared |
| declared compose V2 | 4 | DlsComposeLightWordsV2 on declared modes (steady recipe, authored colour/phase) |
| Stanier shared corpus (V2 bit-exact) | 3 | the real stock setting-13 snapshot: six lamp peak words bit-exact, light 2 = 0x3CF7EA04 |
| forcer decisions | 5 | DlsForceDecide drive masks/stamps, DlsForceLocStep forms, cache hit + header plausibility |

## How it works

- `run.sh` assembles a scratch `build/` dir (deleted and
  recreated each run; never committed) from the tree's CURRENT
  sources: `src/dls.cpp`, `src/dls.h`, `src/dls_defaults.h`,
  `src/dls_mem.h`, `src/core_types.h`.
- `extract.py` pulls the pure decision/compose functions out of
  the tree's current `src/dls_mem.cpp` (the compose family,
  DlsSirenStep, the forcer pures, DlsAttach, DlsStageStep and
  their call closure) into `build/dls_mem_pure.inc`. The suite
  therefore always tests the shipped source, never a snapshot.
- `shim/` carries the minimal `core.h`/`script.h` the compiled
  units need on a host (foundation types via the tree's own
  `core_types.h`; two constants and FloatBits verbatim from
  `src/core.h`). `main.cpp` stubs the SHVNX entry points: no SD
  card (every `scriptReadFile` misses, so `DlsResolve` lands on
  the embedded defaults) and no natives.
- `batteries.cpp.inc` is the ported assertion code — the boot
  test's own blocks from `6be8ac43`'s `src/selftest.cpp`
  (lines 397–2388, minus the three lag-fix blocks that stayed
  at boot), with `Check2(` → `HS_CHECK(` and battery markers at
  the section boundaries. Edit it like test code.

## Known correction carried in the port

The corpus battery's expectation table was wrong as baked into
the boot test (eleven `colors` cells read 16, sheriff2's Stage 2
steady set read 0x2421, policeold2's phases read 6). The shipped
parser's readings and a direct count over the authored XML in
`docs/new-dls-defaults-2026-11-07/` agree with each other on all
14 × 4 cells; the table in `batteries.cpp.inc` carries the
XML-counted values with a provenance comment. The boot original
would have reported that check FAILED on any completed boot.
