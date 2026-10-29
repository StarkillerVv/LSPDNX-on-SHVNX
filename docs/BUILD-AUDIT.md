# LSPDNX build-system audit (Phase 3, Part B — 2026-10-25)

Read-only audit of `build.sh` plus execution measurements on the
frozen Phase 2 tree (baseline NRO 921,600 B, SHA-256
`71984a4bb6e444b034ef85d4d8c990c89fb38b8e15c6911caa3817134c1aa45c`).
StarkillerVv's static findings verified by execution where marked.

## The recipe — build.sh is five stages, not compile+link

1. **Audit 1 — fingerprint (Python, pre-build).** Parses the
   fingerprint table in `src/dls_mem.cpp`, Bap's profile
   (`$SHVNX/targets/6e3e9b3af5746e74b615bd981080c9271bc226620/bindings.hpp`)
   and the game binary (`$HOME/workspace/game_nx/elf_main.elf`,
   read directly); asserts the 5 shared sites are byte-equal in all
   three. Fails the build on any mismatch.
2. **Audit 2 — signature/fleet (Python, pre-build).** Asserts the
   XOR-masked signature table in `src/dls_mem.cpp` unmasks exactly to
   the `kDlsFleet` colour tables in `src/dls.cpp`, and that the
   model→setting map agrees across the provenance comment,
   `kDlsModelSettings`, and the masked table's id order.
3. **Clean + compile.** `rm -rf "$OUT"` (build/) and `mkdir -p`,
   then a serial bash loop compiles the fixed UNITS list in order.
   Objects are named by list index (`build/0.o` … `build/17.o`).
4. **Link + convert.** One link via
   `$SHVNX/sdk/plugin_link.ld` with `-Bsymbolic -z defs
   --hash-style=both`, `-nostdlib -nostartfiles -shared`, then
   `elf2nro` → `build/lspdnx.nro`. The `--build-id=sha1` flag from
   Bap's reference builder is **deliberately omitted** (documented in
   the script header: the orphan build-id section collapses the data
   LOAD segment on this binutils and elf2nro emits a bad NRO).
5. **Stamp + validate (Python, post-build).** Stamps the NRO
   ModuleId at header offset 0x40 with the SHA-1 of the file
   (elf2nro leaves it zero; nn::ro keys modules by ModuleId), then
   asserts NRO0 magic, size field == file size and 4096-aligned, the
   stamp landed, and no dynamic ctor/dtor tags; prints a JSON line
   with byte count, full SHA-256, ModuleId, `post_checks: PASS`.

Any incremental design must preserve all five stages unchanged, in
this order, and the gate target is the **final stamped NRO** against
the full baseline SHA-256 — never plugin.elf or a prefix.

## Toolchain and flags

- Compiler: `$DKP/devkitA64/bin/aarch64-none-elf-g++` —
  devkitA64 release 26.1, GCC 14.1.0. The same driver assembles the
  two `.s` units and links.
- One shared FLAGS array for every unit and the link:
  `-march=armv8-a+crc -mtune=cortex-a57 -mtp=soft -fPIC -O2 -g
  -ffreestanding -fno-builtin -fno-stack-protector -fno-exceptions
  -fno-rtti -fno-threadsafe-statics -fvisibility=hidden
  -mno-outline-atomics -std=c++17 -Wall -Wextra -Werror
  -I$SHVNX/include`. Link adds `-nostdlib -nostartfiles -shared
  -Wl,-T,plugin_link.ld -Wl,-Bsymbolic,-z,defs,--hash-style=both`.
- Static finding verified: **18 units** — 16 C++ + 2 assembly
  (`$SHVNX/sdk/plugin_start.s`, `src/svc.s`) — in fixed order:
  plugin_api.cpp, plugin_start.s, svc.s, then the 15 project TUs
  core, selftest, doorlock, tools, records_computelink,
  traffic_manager, custody, callouts, backup_pursuit, dls, dls_mem,
  duty, pullover, ped_menus, menu. Unit order is link order.

## Environment dependencies (complete list)

- devkitPro tree (default `~/workspace/tools/dkp-20240827/root/opt/devkitpro`,
  `DEVKITPRO` env override) — compiler, elf2nro.
- ScriptHookV-NX clone (default `~/workspace/ScriptHookV-NX`,
  `SHVNX` env override) — SDK headers, plugin_api.cpp,
  plugin_start.s, plugin_link.ld, audit-1 profile bindings.hpp.
- `~/workspace/game_nx/elf_main.elf` — audit 1's third input.
- python3 (both audits + the stamp/validate step), bash.
- Nothing else: no network, no make, no ccache. A build on a machine
  missing any one of the four fails before or during stage 1–3.

## Caching / dependency behaviour (static findings verified)

- **Zero caching, zero dependency tracking.** No `.d` files, no
  object reuse, no parallelism (serial loop, one core).
- **`rm -rf "$OUT"` every run** — `build/` (objects, plugin.elf,
  the NRO, and `build/tests/`) is wiped unconditionally. The tests
  NRO (`build/tests/lspdnx-drawsoff-cr03.nro`, SHA-256
  `82d2bda5…`) is not a build product; it is restored from
  `.campaign/` after every build by discipline, not by the script.
- Consequence: **every** invocation pays the full recipe, even for
  a one-line change — the cost Phase 3's prototype measures against.

## Measured timings (this machine, frozen tree, 2026-10-25)

Full `./build.sh` wall clock: **58.6 s**, output SHA-256 ==
baseline, post-checks PASS.

| Stage | Time | Share |
|---|---|---|
| Audit 1 (fingerprint) | 0.06 s | ~0.1% |
| Audit 2 (signature) | 0.04 s | ~0.1% |
| Compile, 18 units serial | 58.4 s | 99.6% |
| Link | 0.05 s | ~0.1% |
| elf2nro | 0.01 s | — |
| Stamp + validate | milliseconds | — |

Per-TU compile times (same flags, measured individually):

| Unit | s | | Unit | s |
|---|---|---|---|---|
| backup_pursuit.cpp | 7.41 | | pullover.cpp | 3.12 |
| selftest.cpp | 5.75 | | core.cpp | 2.70 |
| duty.cpp | 5.52 | | tools.cpp | 2.30 |
| callouts.cpp | 5.05 | | dls.cpp | 1.83 |
| dls_mem.cpp | 4.67 | | doorlock.cpp | 1.66 |
| traffic_manager.cpp | 4.42 | | menu.cpp | 1.61 |
| custody.cpp | 4.30 | | plugin_api.cpp | 0.25 |
| ped_menus.cpp | 3.99 | | plugin_start.s | 0.01 |
| records_computelink.cpp | 3.79 | | svc.s | 0.01 |

- The top five TUs are 48% of all compile time. The heavy TUs are
  the table-header consumers (backup_pursuit, callouts, selftest,
  duty, dls_mem all parse large table/domain headers through
  core.h); the two assembly units and the SDK unit are noise.
- Link determinism spot-check: re-linking the same 18 objects
  reproduces `build/plugin.elf` byte-identically (53 ms). Object
  identity, not link behaviour, is the only real byte-identity risk
  in an incremental design.
- Include-graph ground truth (grep, frozen tree): all 15 project
  TUs include `core.h`; `compulite_tables.h` is included directly
  by exactly 7 TUs (core, selftest, records_computelink, callouts,
  backup_pursuit, pullover, ped_menus); `custody.h` is included
  only by core.h, so it reaches all 15 project TUs transitively.

## Where the ~60 s goes

Serial C++ compilation, full stop: 99.6% of the wall clock, with no
reuse of the ~58 s of object work the previous run already produced.
Audits, link, conversion and stamping together are ~0.2 s — an
incremental design that preserves them on every run costs nothing
measurable, and any design that parallelised instead would change
nothing about *which* files rebuild. The recoverable cost is
exactly the set of TUs whose inputs did not change.
