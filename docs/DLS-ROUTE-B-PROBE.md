# Route B probe — Stage A (reach half) SOLVED on paper, probe spec ready

Prepared 2026-10-17 ~17:57 EDT (proactive research, after StarkillerVv's
Route B decision 21:41 UTC). This closes the "how could a plugin obtain the
main module base" half of Stage A with byte-verified evidence. The
CVehicle siren-data offset half is still open (see §4).

## 1. The host's main-base discovery is not a privileged API — it's svc 0x06

`~/workspace/shvnx-build-src/source/core/memory.cpp` (`Memory::Initialize`):

- Iterates the address space with `sh_query_memory` (≤512 regions).
- A region is main's text iff `(type & 0xff) == 3 && permission == 5 &&
  size == binding::main_text_pages`, then byte-matches
  `binding::main_fingerprints` at `base + offset`.
- `sh_query_memory` is a 6-instruction stub in
  `~/workspace/shvnx-build-src/source/core/start.s`: `svc 0x6`
  (svcQueryMemory) — ordinary user-mode code in the host module, not an
  nn:: call and not mediated by anything a plugin lacks in principle.

Constants (`targets/6e3e9b3af5746e74b615bd981080c9271bc22662/bindings.hpp`):
`main_text_pages = 0x29f0000`, five fingerprints at offsets 0x2633e40,
0x2635d08, 0x2634444, 0x26332dc, 0x1020480.

## 2. Byte-verified against our own decompiled ELF (2026-10-17, this run)

`~/workspace/game_nx/elf_main.elf`:

- Text LOAD segment: vaddr `0x7100000000`, filesz `0x29efe50`, flags 5 (RX)
  — page-rounded size is exactly `0x29f0000` = `main_text_pages`. ✓
- **All five main fingerprints MATCH byte-exact** at `base + offset` in the
  ELF. The host's scan criteria therefore identify this exact binary, and a
  plugin-side replica of the scan would find the same base the host finds.

## 3. The plugin SDK exposes none of this — the probe must carry its own stub

- `~/workspace/ScriptHookV-NX/include/plugin.h` (`ShvNxApi`): invoke /
  native_status / register_native / write_file / read_file / raw_* —
  **no query-memory, no main-base entry**.
- `~/workspace/ScriptHookV-NX/sdk/plugin_start.s`: module-start + MOD0 only,
  **no svc stub**. `sdk/plugin_api.cpp`: no memory helpers.
- So the open question is precisely: **does a plugin NRO's own `svc 0x6`
  execute when called from plugin code in-process?** Supporting evidence it
  should be allowed at kernel level: the stock `main.npdm` SVC whitelist
  (50 SVCs) includes svcQueryMemory, and the earlier subsdk8 diagnostic
  probe shipped svc 0x06 among its six whitelisted SVCs and runs under the
  stock npdm (memory, 2026-10-16/17). Not proof for the plugin context —
  that is what the probe is for.

## 4. Probe NRO spec (Stage B, read-only first pass)

Build exactly like `LSPDNX-on-SHVNX/build.sh` (same flags, ModuleId stamp),
units = `plugin_api.cpp` + `plugin_start.s` + one new stub unit + probe main:

1. Stub unit: copy the host's `sh_query_memory` sequence verbatim from
   `shvnx-build-src/source/core/start.s` (str/svc 0x6/ldr/str/ret).
2. On first ScriptMain tick: run the `Memory::Initialize` scan replica
   (type 3, perm 5, size 0x29f0000, 5 fingerprints above).
3. If a base is found: read 16 bytes at `base + 0x2633e40` and compare to
   fingerprint #1 (proves dereference, not just the query).
4. Verdict via `scriptSaveFile` → `settings/dls-probe.txt`, using the
   already-dispatched tag set: `NO_MAIN_BASE` (svc failed or no region
   matched), `READ_FAULT` (base found, read mismatch/fault), plus the
   found base value on success of this pass. **No writes in pass 1** —
   `NO_HANDLE_RESOLUTION` / `WRITE_NOEFFECT` belong to pass 2, once §5 lands.

## 5. Still open (Stage A, second half)

- **CVehicle siren-data offset / layout in the Switch build — NOT located.**
  Decompilation string census (`out_main/strings.txt`): `CVehicle` RTTI
  present, siren bone names `siren1..siren20` / `siren_glass*` present, but
  no `EmergencyLighting` / siren-data symbol names — the offset must be
  derived structurally, not by name.
- Next hunt lead: the native registry. `bindings.hpp` gives
  `native_registry = 0x3dd6220`, `native_register = 0x2635d08` (main-relative,
  RW segment). Tracing the registered handler for SET_VEHICLE_SIREN /
  IS_VEHICLE_SIREN_ON in `out_main/` should land in the vehicle
  siren-state code, one hop from the siren-data block DLS overwrites.
- Handle→entity-pointer resolution path: also still to derive (needed for
  pass 2 regardless of the offset).
