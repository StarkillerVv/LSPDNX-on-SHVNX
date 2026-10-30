# Phase 4 — Incremental Build Integration Plan (2026-10-26)

Narrow by design. The Phase 3 v4 candidate (accepted within its
tested scope — see `.campaign/phase3/CLOSEOUT.md`) enters the real
project as **additions only**. This plan is written before the
integration is executed; the acceptance run and its raw logs live
under `.campaign/phase4/`.

## What gets added

Exactly two files at the project root, beside `build.sh`:

- `build-inc.sh` — incremental build entry point (audits +
  stamp/validate + driver invocation).
- `build-inc.py` — the incremental driver (staleness, recipe key,
  dual-hash provenance).

And one output directory, created by the driver on first run:

- `build-inc/` — object cache (`obj/`), `plugin.elf`,
  `lspdnx.nro`, `recipe.key`, `.nro-state`, `.needs-stamp`.
  Fully separate from `build/`; the two build paths never share
  outputs.

## What does not change

- `build.sh` — untouched (SHA-256 `cde8bde8…`). It remains the
  clean-build reference and fallback.
- `src/` — untouched and frozen (Phase 2 manifest,
  `.campaign/phase2/src-tree-manifest.sha256`, 48 files). The
  acceptance run may refresh file *mtimes* only (touch); content
  never changes.
- `FEATURES.md` — untouched (the shipped binary does not change).

## Why no code adaptation is needed (path analysis)

The candidate was written location-independently; the scratch
campaign ran it against a copied `src/` only because the prototype
was not allowed to live in the real tree yet. Reading the actual
sources:

- `build-inc.sh` computes `ROOT` from its own path
  (`cd "$(dirname "$0")" && pwd`) — the same construction as
  `build.sh`. Every source reference is `$ROOT/src/…`, so moving
  the script from the scratch directory to the project root makes
  it read the real `src/` with no edit.
- `OUT="$ROOT/build-inc"` resolves to the project-root `build-inc/`
  automatically.
- Toolchain resolution is identical to `build.sh`:
  `DEVKITPRO` defaults to
  `$HOME/workspace/tools/dkp-20240827/root/opt/devkitpro`,
  `SHVNX` to `$HOME/workspace/ScriptHookV-NX`. The two pre-build
  Python audits read the same inputs as `build.sh`'s (the SDK
  `bindings.hpp` and `$HOME/workspace/game_nx/elf_main.elf`).
- The shell invokes `python3 "$ROOT/build-inc.py"`, so the driver
  must sit beside the shell script — satisfied by installing both
  at the root.
- `build-inc.py` takes `ROOT`, `SHVNX`, `CXX`, `ELF2NRO`, `OUT`
  from the environment the shell exports. Its `UNITS`, `FLAGS`,
  and `LINK_ARGS` are derived only from `SHVNX`/`ROOT` and are
  byte-identical copies of `build.sh`'s recipe. No scratch path
  appears anywhere in either file.
- `CXX`/`ELF2NRO` remain environment-overridable with defaults
  equal to `build.sh`'s tools. This is part of the candidate as
  gated (the acceptance harnesses point them at logging/failing
  shims); it is not an integration change.

## Adaptation list

**None.** The install is a byte-identical copy of the two
candidate files, preserving their modes (`build-inc.sh`
executable). Installed SHA-256 must equal the candidate's:

- `build-inc.sh` → `40c05ea294647429ec79b2c2ccc9ae65516ba574acb76ca53c9bb587fa920f2e`
- `build-inc.py` → `14e5547d4be527d4b2596ed52f0da4a01a2636d089a02d9c044b02b91e50411e`

Deliberately **not** adapted: the prototype-era header comments
(including the words "SCRATCH ONLY" in `build-inc.sh`). Any edit —
even a comment — would make the installed bytes differ from the
bytes that passed the Phase 3 gate suites, forking the validated
candidate. The integrated driver is the gated candidate, byte for
byte. A comment refresh, if ever wanted, is a separate change with
its own note; it is not smuggled into this integration.

If the acceptance run reveals that a real adaptation is required,
integration stops, the files are removed, and the plan is amended
in the open — no silent edits.

## Reversibility

Delete `build-inc.sh`, `build-inc.py`, and `build-inc/` and the
project is exactly the status quo ante. No existing file is
modified at any point, so there is nothing to restore.

## Everyday workflow after integration

- `./build.sh` — clean reference build (full rebuild into
  `build/`); the fallback and the release path.
- `./build-inc.sh` — dev-loop build (incremental into
  `build-inc/`); `./build-inc.sh clean` wipes the incremental
  cache for a from-empty build.

## Acceptance (executed in the real tree; logs in `.campaign/phase4/logs/`)

Reference point first: run the untouched `./build.sh`, confirm
`build/lspdnx.nro` hashes to the baseline
`71984a4bb6e444b034ef85d4d8c990c89fb38b8e15c6911caa3817134c1aa45c`,
then restore the tests NRO into `build/tests/` per discipline.

Then, both gates per scenario (observed rebuild set via the
compiler wrapper + final stamped NRO hash):

1. Integrated clean + full build reproduces the baseline NRO.
2. No-op run: 0 compiles, 0 links.
3. Header invalidation by mtime touch only: `custody.h` →
   exactly 15 units; `compulite_tables.h` → exactly 7 units;
   baseline hash after each; final no-op 0.
4. Failure recovery: the fix-run-3 failing-compiler shim on one
   stale unit → run fails, no reusable cache entry, no
   link/stamp; real-compiler recovery recompiles exactly that
   unit → baseline → clean no-op.
5. Provenance: from a pending conversion, substitute the previous
   stamped NRO → next run detects the output-binding mismatch,
   reconverts without compiling, stamps to baseline → clean
   no-op.

Freeze verification closes the run: `src/` 48/48 against the
manifest, `build.sh` and `FEATURES.md` hashes unchanged, and the
project root shows only the two driver files as additions.

**Stop rule:** if any acceptance gate fails, the integrated files
are removed, the status quo is restored, and the failure is
reported with its logs. A failed integration leaves the project
exactly as it was.
