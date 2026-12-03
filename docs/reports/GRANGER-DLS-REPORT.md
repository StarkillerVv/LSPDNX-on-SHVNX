# GRANGER-DLS — pranger + fbi2 embedded defaults: VERIFICATION (already landed, no build)

Order (2026-11-16, via the Siren lamp map chat): replace the embedded DLS
default configs for pranger and fbi2 with two exact files —
`siren-lamp-map/ported/pranger.xml` and `siren-lamp-map/ported/fbi2.xml`.

**Verdict: the pair already landed. Both embedded defaults in the current
tree are byte-for-byte identical to the ordered files. Per the brief's
reconcile rule, nothing was built and no candidate was minted; the tree
tip remains `18fc33ad`.**

## Base gate (run before reconciling)

- `build.sh` on the untouched tree reproduced the base byte-for-byte:
  output SHA-256 `18fc33ad58d4ddac2976932ed16a30ef4e1333a816f3232906c61a59f789bd30`,
  1,318,912 B, ModuleId `83739b7fd2c43ab4b9ae24f60032716032e924f4` —
  identical to the delivered `lspdnx-18fc33ad.nro`.
- Fingerprint audit 5/5; signature audit PASS; post-build checks PASS.

## Reconcile result (per car)

Embed location (the only one): `src/dls_defaults.h` — raw-string
`R"XML(...)XML"` literals, registered in the defaults table at lines
1486/1489 (`{"fbi2", kDlsDefault_fbi2, …}`, `{"pranger", kDlsDefault_pranger, …}`).
The extraction below reads the literal's contents exactly as the compiler
sees them (between `R"XML(` and `)XML"`), so the comparison is against
the shipped bytes, not a re-typed copy.

| Car | Ordered file | Embedded (extracted from tree) | Result |
|---|---|---|---|
| pranger | 5,836 B, MD5 `7de068e61d03d2e3538c3b90a202c609` | `kDlsDefault_pranger` (dls_defaults.h:856), 5,836 B, MD5 `7de068e61d03d2e3538c3b90a202c609` | **byte-identical** |
| fbi2 | 5,893 B, MD5 `9811d5543799cfc78fbe8dca6461863d` | `kDlsDefault_fbi2` (dls_defaults.h:544), 5,893 B, MD5 `9811d5543799cfc78fbe8dca6461863d` | **byte-identical** |

(The ordered files' MD5s were re-verified on disk before reconciling and
match the brief's stated values exactly.)

## Shipped-bytes proof

The exact ordered byte sequences occur verbatim in the built base NRO
(`build/lspdnx.nro` = `18fc33ad`, 1,318,912 B):

- pranger config: file offset 1,040,864
- fbi2 config: file offset 1,058,480

So the NRO StarkillerVv already has carries these audited bytes — there
is nothing to re-ship.

## Content sanity (the audited features are in the bytes)

- fbi2 Stage 1: ids 11–14 all carry lit sequences in strict alternation
  (1010…/0101…/1010…/0101…), all `color="FF4800"` — lamp 11 authored
  amber and lit, the rear-top set alternating as fixed.
- fbi2 Stage 2: id 13 carries `color="000AFF"` (LED blue).
- fbi2 Stage 3: no authored colours — stock, untouched.
- pranger: byte-identical to the audited clean file (the sheriff2 twin
  apart from the binding, per the order).

## Gates

- Base reproduction: PASS (above). No new build, so no new fingerprint /
  signature / clean-vs-incremental run applies.
- Host suite (run against the current tree, which includes
  `dls_defaults.h`): **182 passed, 0 failed** — held.
- Self-test census: unchanged — nothing in the tree moved; the boot
  self-test's ParseDlsText pass over every embedded default stands as
  at the base.
- Tree state after this pass: `src/` unmodified (git status clean).

## Hardware rows (still owed — byte identity does not prove rendering)

- pranger Stage 1 and Stage 2 as audited.
- fbi2 Stage 1: rear top set — all four lamps (11–14) lit in strict
  alternation, including lamp 11 amber.
- fbi2 Stage 2: right-rear lamp (id 13) renders LED blue.
- Stage 3 stock on both cars.
- Standing open sub-question: whether the authored amber on fbi2's
  white-stock lamp 11 renders amber on hardware.
