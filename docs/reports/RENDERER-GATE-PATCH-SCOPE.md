# RENDERER-GATE PATCH — SCOPING

StarkillerVv's idea (2026-11-15 15:30): the siren module already runs as subsdk6
inside the game's process — use that vehicle to carry a PATCH that fixes the
game's own renderer bug instead of working around it draw by draw in the mod.
Read-only scoping. No tree edited, nothing built, nothing patched. Binary:
`~/workspace/game_nx/elf_main.elf`, base `0x7100000000`.

## VERDICT — PATCH FEASIBLE, with two gating verifications before the first boot

The patch is fully specified below (exact bytes, capstone-verified). The guard,
the cave, and the delivery route all check out on binary evidence. Two things
must be verified before an IPS file is built and booted — both are cheap,
both are flagged in §3/§5:

1. **IPS offset base** — VA-offsets (`0x22e9be0` / `0x22eab54`) are the scene
   standard for Switch IPS patches; the file-offset variant is given as the
   fallback. Confirm against Atmosphere's IPS docs/source before building.
2. **IPS32 support** — our offsets (~36 MB) exceed classic 3-byte IPS
   (16 MB max), so the file must be IPS32 (4-byte offsets, magic `IPS32`).
   IPS32 is the scene standard for Switch game patches; confirm his
   Atmosphere build reads it (it should — IPS32 exists precisely for this).

If either verification fails, the verdict becomes NOT FEASIBLE and the patch
is not built. If both pass, build it.

---

## §1 — EXACT GUARD: the faulting function, byte for byte

### The function

`SlotUpdate(container x0, class w1, slot w2, object x3)` at **game+0x22e9bd0**
(`0x71022e9bd0`). A virtual method of `rage::sga::CommandBufferNVN`
(vtable slot **+0x98** — the October CR-03 analysis already proved the RTTI
name `N4rage3sga16CommandBufferNVNE`). It caches `(id, pointer, kind)` for one
draw-list item in a 5-class × 64-slot registry. It returns **void**.

Full disassembly (capstone, from `elf_main.elf`):

```
0x71022e9bd0: cmp  w2, #0x3f                  ; slot > 63 -> return
0x71022e9bd4: b.hi #0x71022e9cf0
0x71022e9bd8: ldrb w8, [x0, #0xb1]            ; container flag byte
0x71022e9bdc: cbz  w8, #0x71022e9cf0           ; flag == 0 -> return
0x71022e9be0: cbz  x3, #0x71022e9c0c           ; x3 == NULL -> skip magic check
0x71022e9be4: ldr  w8, [x3, #0x11c]           ; *** FAULT HERE when x3 == 1 ***
0x71022e9be8: mov  w9, #0x4e54
0x71022e9bec: movk w9, #0x4e56, lsl #16       ; w9 = 0x4e564e54 "NVNT"
0x71022e9bf0: cmp  w8, w9
0x71022e9bf4: b.eq #0x71022e9c0c               ; magic matches -> proceed with x3
0x71022e9bf8: adrp x8, #0x7103c1b000
0x71022e9bfc: mov  x3, xzr                    ; magic mismatch -> x3 = NULL
0x71022e9c00: ldr  w9, [x8, #0xa60]            ; wrong-type counter
0x71022e9c04: add  w9, w9, #1
0x71022e9c08: str  w9, [x8, #0xa60]
0x71022e9c0c: sub  w9, w1, #2                 ; class index = w1 - 2
0x71022e9c10: mov  x8, xzr
0x71022e9c14: cmp  w9, #0x1e
0x71022e9c18: b.hi #0x71022e9c5c
0x71022e9c1c: adrp x10, #0x7102a96000
0x71022e9c20: add  x10, x10, #0x588
0x71022e9c24: adr  x11, #0x71022e9c34
0x71022e9c28: ldrb w12, [x10, x9]             ; jump table
0x71022e9c2c: add  x11, x11, x12, lsl #2
0x71022e9c30: br   x11                        ; switch (w1 - 2) -> kind 1/2/3/4/5
0x71022e9c34: mov  w8, #1
0x71022e9c38: cbnz x3, #0x71022e9c60           ; x3 != NULL -> load id
0x71022e9c3c: b    #0x71022e9c70               ; x3 == NULL -> id 0xffff
...
0x71022e9c60: ldr  w10, [x3, #0x120]          ; id from object +0x120
0x71022e9c70: mov  w10, #0xffff
0x71022e9c74: ...                             ; store id + pointer + type byte
0x71022e9cb0: cbz  x3, #0x71022e9cd8
0x71022e9cb4: ldr  w10, [x3, #0x20]           ; type field at +0x20
...
0x71022e9ce8: mov  w8, #1
0x71022e9cec: strb w8, [x0, #0xc9c]           ; container dirty flag = 1
0x71022e9cf0: ret
```

### The guard, exactly

- **`0x22e9be0: cbz x3, #0x71022e9c0c`** — bytes `63 01 00 b4`. The ONLY
  null check. It catches `x3 == 0` and nothing else.
- **`0x22e9be4: ldr w8, [x3, #0x11c]`** — bytes `68 1c 41 b9`. Reads the
  "NVNT" magic at object+0x11c (284). When `x3 == 1` this reads address
  `0x1 + 0x11c = 0x11d` — the Data Abort in all nine crash logs.
- The magic check itself is sound: a wrong-type object is nulled (`mov x3,
  xzr` at `0x22e9bfc`) and a global counter is incremented. The hole is
  only that the guard tests `== 0` instead of "too small to be a pointer".

### What the function does when the guard trips (skip path)

When `x3 == 0` the code jumps to `0x22e9c0c`, where `x3` stays `0` and the
slot is cached as **empty**: id `0xffff`, pointer `NULL`, type byte `0`,
dirty flag set. That is the designed "no object for this slot" behaviour —
safe, and the same outcome the wrong-type path produces after zeroing `x3`.

### Why "just skip the magic check" is WRONG (read before anyone tries it)

Skipping the load for small `x3` without zeroing it would **not** fix the
crash — it would move it. Downstream the function dereferences `x3` again:

- `0x22e9c38/44/50/6c: cbnz x3, #0x71022e9c60` → `0x22e9c60: ldr w10,
  [x3, #0x120]` — reads `[1 + 0x120] = 0x121`, another Data Abort.
- `0x22e9cac: str x3, [x10, #0x12e0]` — would cache the bad pointer `1`.
- `0x22e9cb4: ldr w10, [x3, #0x20]` — reads `[1 + 0x20] = 0x21`, another
  Data Abort.

So the patch must route small `x3` to the **wrong-type path at
`0x22e9bfc`** (`mov x3, xzr` + counter + fall through to `0x22e9c0c`),
which zeroes `x3` before any downstream use. That path is the function's
own designed handling for "this is not a valid NVNT object" — the patch
does not invent a behaviour, it extends an existing one to small pointers.

### Where x3 == 1 comes from (caller, confirmed)

The caller is `FUN_7102316040` (game+0x2316040, render-list recording).
The faulting call site is `0x7102316e70: blr x8` where `x8` is loaded from
`[vtable + 0x98]` — the slot-update is called **indirectly through the
vtable**, which is why a static `bl` scan finds zero direct callers.
At that call site the caller sets `x0` (container), `w1 = 2` (class),
`w2 = w26` (slot) — and **never sets `x3`**. `x3` holds a leftover `1`
(a field value loaded earlier at `0x2316e10: ldr x3, [x8]`). All nine
crash logs (5 October + 4 November) show `X3 = 1`. Patching the callee
(the guard) covers every caller at once; patching this one call site
would not.

---

## §2 — PATCH SHAPE: a trampoline, exact bytes

### Why a single in-place instruction cannot do it (rejected options, on record)

- **`tbnz x3, #0, #0x71022e9bfc`** (branch if bit 0 set — catches `x3 == 1`):
  **REJECTED — it breaks the NULL case.** For `x3 == 0`, bit 0 is clear,
  so `tbnz` does not branch and execution falls through to the load
  `ldr w8, [x3, #0x11c]` with `x3 == 0` → reads address `0x11c` → Data
  Abort. Every legitimate NULL call would crash. No single bit-test
  expresses "`x3 == 0` or `x3` is odd" while falling through for valid
  pointers. Do not ship this.
- **Two-instruction in-place rewrite** (`cmp` + `b.lo` in the two slots
  `0x22e9be0`/`0x22e9be4`): impossible — the second slot is the load itself,
  which valid pointers still need. There is no spare slot adjacent to the
  guard (the preceding `cbz w8` and `cmp w2` are both live).
- **Always skipping the magic check** (`b #0x71022e9c0c` at `0x22e9be0`):
  **REJECTED** — wrong-type objects would be cached as valid, and the
  renderer would later read their fields (`+0x120`, `+0x20`) as NVNT
  fields. The magic check exists for a reason; do not remove it.

### The patch: one branch + a 12-byte cave

**Patch site** — game+0x22e9be0 (`0x71022e9be0`, ELF file offset `0x22eabe0`):

| | bytes | instruction |
|---|---|---|
| before | `63 01 00 b4` | `cbz x3, #0x71022e9c0c` |
| after  | `dd 03 00 14` | `b #0x71022eab54` (branch to cave) |

**Cave** — game+0x22eab54 (`0x71022eab54`, ELF file offset `0x22ebb54`),
12 bytes, replacing three `udf #0` words:

| address | bytes | instruction |
|---|---|---|
| `0x71022eab54` | `7f 04 40 f1` | `cmp x3, #0x1000` |
| `0x71022eab58` | `23 85 ff 54` | `b.lo #0x71022e9bfc` |
| `0x71022eab5c` | `22 fc ff 17` | `b #0x71022e9be4` |

All four instructions were hand-encoded and **verified by disassembling
the encoded bytes with capstone** — each decodes to exactly the intended
instruction and target:

```
0x71022e9be0: b #0x71022eab54
0x71022eab54: cmp x3, #1, lsl #12        ; == cmp x3, #0x1000
0x71022eab58: b.lo #0x71022e9bfc
0x71022eab5c: b #0x71022e9be4
```

### How it runs

- `x3 == 0` → `cmp` sets borrow → `b.lo` taken → `0x22e9bfc`: `mov x3,
  xzr` (already 0) + wrong-type counter++ → fall to `0x22e9c0c`. Slot
  cached as empty, exactly as the original `cbz` path did — except the
  counter increments (see §4, harmless).
- `0 < x3 < 0x1000` (including the observed `1`) → `b.lo` taken →
  `0x22e9bfc`: `x3` zeroed + counter++ → `0x22e9c0c`. Slot cached as
  empty. **Crash avoided.** This is the fix.
- `x3 >= 0x1000` → `b.lo` not taken → `b #0x71022e9be4` → the original
  load and magic check run unchanged. Valid pointers are unaffected.

### The cave (provenance)

`0x71022eab54` is 12 bytes of `00 00 00 00` (three `udf #0`), sitting
between a `ret` at `0x71022eab50` (end of a tiny getter function) and the
next function's prologue (`sub sp, sp, #0x90` at `0x71022eab60`, which is
16-byte aligned). It is function-alignment padding: execution can never
fall through past a `ret` into it, and nothing can branch into it in
normal operation — it decodes as `udf`, which would fault. Overwriting it
is safe; the only code that ever reaches it is the patch's own branch.
Distance from the patch site: `0xF74` bytes (the cave is ~4 KB after the
patch site, well within the ±128 MB branch range). Cave hunt result:
**no run of NOP/ZERO ≥ 16 bytes exists anywhere in the 43 MB .text**
(and no mixed NOP/ZERO run ≥ 16 bytes either) — a 4-instruction cave
does not exist, which is why the patch is 3 instructions and accepts the
counter note below. The 5-tone hook's cave hunt (needing ~104 B) died for
the same reason; this patch needs only 12 B, so that verdict does not
transfer.

### Threshold note

`0x1000` (first page — never a valid pointer on this system; real
pointers are `>= 0x7100000000` or high heap addresses) covers the
observed bad value `1` with 4096× margin. If a larger small value ever
appears, the threshold is a single immediate in the cave (`cmp x3, #imm,
lsl #12` supports up to `0xFFF000`) — the shape does not change.

---

## §3 — DELIVERY ROUTE: Atmosphere IPS, not the module

### In-process .text patching is DEAD — verified, stands

(From the subsdk6 chat's ledger, confirmed against the workspace record.)

- `svcSetMemoryPermission` (`0x02`) → **`0xD401`** on main `.text`:
  the text is `MemType_CodeStatic` (RX) with no `PermChangeAllowed` bit,
  so the permission can never be changed. (v8.6 boot log.)
- `svcSetProcessMemoryPermission` (`0x73`) → **"Undefined System Call"
  crash** (creport `01794741757`, PC `siren6+0x8c`): GTA 5's `main.npdm`
  does **not** whitelist svc `0x73`; the kernel kills the process for
  calling it. v8.6.1 **MUST NOT BE BOOTED**. (v8.6.1 boot.)
- ScriptHookV-NX never patches `.text`; it hooks through **data**
  (function pointers in `.data`, which is RW). The siren module cannot
  carry this patch — it has no way to write `.text`, and no module-side
  route exists. **The subsdk6 module is the wrong vehicle for the patch
  bytes themselves.** (His "we are already using subsdk6" gets him the
  install familiarity and the zip, not the patch mechanism.)

### The route: load-time Atmosphere IPS patch

Atmosphere applies IPS patches to the main NSO while loading it — before
the game runs, before `.text` is locked RX. That is the only route that
can change `.text` bytes on this title. The subsdk6 chat already named
it for the 5-tone hook ("load-time Atmosphere IPS patch + a code cave");
that route died for the 5-tone hook only because it needed a ~104 B cave
and none exists. This patch needs 12 B and the cave exists, so the route
is open for **this** patch.

### Install shape (precise)

- **Location:** `atmosphere/exefs_patches/<patch-name>/` on the SD card.
  Suggested name: `cr03-render-gate-fix`.
- **File:** `0100b00b51230000.ips` (title ID; **IPS32** format — see below).
- **Separate from the siren module.** The module installs to
  `atmosphere/contents/0100b00b51230000/exefs/`; the IPS goes to
  `atmosphere/exefs_patches/`. Atmosphere reads the two folders
  independently — the patch **cannot** ride inside the module's folder.
  It CAN ship in the same distribution zip as the module (one copy
  operation, two folders on the card).
- **Build-specific.** The patch targets fixed addresses in build 2699
  (build ID `6e3e9b3af5746e74b615bd981080c9271bc22662`, verified from the
  NSO header at `~/workspace/game_nx/deliver/main`). If the game is ever
  updated, the patch must be removed — applied to a different build it
  would patch the wrong addresses.

### IPS file content

IPS32 format (magic `IPS32`, 4-byte big-endian offsets — required because
our offsets, ~36 MB, exceed classic 3-byte IPS's 16 MB max). Records are
`[4-byte BE offset][2-byte BE size][data]`; file ends with `EOF`.

**Primary — VA offsets** (the scene standard for Switch IPS patches;
offsets = address − main base):

| record | offset | size | data (hex) | meaning |
|---|---|---|---|---|
| 1 | `0x22E9BE0` | 4 | `dd 03 00 14` | patch site: `b #cave` |
| 2 | `0x22EAB54` | 12 | `7f 04 40 f1 23 85 ff 54 22 fc ff 17` | cave: cmp / b.lo / b |

**Fallback — NSO file offsets** (if the primary does not take effect):
text segment file offset in this NSO is `0x10f` (verified from the NSO
header: `0x10f + 0x1928eaa = 0x1928fb9` = rodata file offset, and
`0x1928fb9 + 0x2c4a87 = 0x1beda40` = data file offset — the chain is
exact). Patch site `0x22E9CEF`, cave `0x22EAC63`, same data bytes.

**Gating verification (do this before building the IPS):** confirm the
offset base against Atmosphere's IPS documentation/source. A wrong base
patches the wrong address and corrupts code — it must not be guessed on
a live boot. The safe close-out is a docs/source check, or a marker
patch on a harmless byte first.

---

## §4 — SAFETY CASE: blast radius if the patch is wrong

### What the patch does, in one line

It routes `x3 < 0x1000` into the function's **own** wrong-type path
(zero `x3`, increment counter, cache the slot as empty). It introduces
no new behaviour — every outcome already exists in the shipped code
for NULL and for wrong-type objects.

### If the threshold were too strict

It cannot be. No legitimate object pointer on this system is below
`0x1000` (first page unmapped; game pointers `>= 0x7100000000`; heap
high). A threshold of `0x1000` cannot catch a real pointer. (Raising it
to `0x100000` would still be safe; there is no reason to.)

### If the patch bytes were wrong

- **Wrong branch target** (patch or cave): the slot-update jumps
  somewhere unintended. Most likely an immediate, obvious crash on the
  first boot (bad branch → fault, or a loop → hang). Detectable before
  any gameplay: the game would fail to reach the menu. Mitigation: the
  bytes are capstone-verified above; re-verify by disassembling the IPS
  before shipping.
- **Wrong IPS offset base**: the 4/12 bytes land at the wrong address
  and corrupt a different instruction. Consequence is unpredictable
  (anything from nothing to a new crash signature). Mitigation: the
  gating verification in §3 — do not boot a live patch on a guessed
  base.
- **Cave not actually dead**: the cave is 12 zero bytes after a `ret`
  that decode as `udf`. If any code branched into them, the game would
  already crash on its own. Overwriting them is safe; only the patch's
  own branch reaches the cave.

### Rendering impact of the fix itself

When the patch fires (small `x3`), the slot is cached as **empty** —
the renderer treats that draw-list item as having no object. The
alternative is the crash. The October draws-off test already proved the
game renders fine with those draws absent (622 sweeps, no crash, full
session). The patch fires rarely (9 crashes in weeks of play) and only
on the already-broken calls.

### The counter note (honest blemish)

The 12-byte cave cannot separate `x3 == 0` from `0 < x3 < 0x1000`
(that needs a 4th instruction, and no 16-byte cave exists). So a NULL
call now also increments the wrong-type counter at `0x7103c1ba60`
(the `mov x3, xzr` is a no-op for `x3 == 0`; the slot outcome is
identical to the original `cbz` path). The counter is a diagnostic:
no reader was found in the decompiled output (grep for the address
returned nothing). Worst case is an inflated diagnostic number — no
functional impact. If a reader is ever found, the fix is a 16-byte
cave (none exists) or accepting the inflation.

### What he would see if the patch is bad

- **Bad bytes / bad branch:** game crashes or hangs on boot, before
  the menu — immediately obvious, remove the IPS folder and it is gone
  (IPS patches are load-time only; removing the file restores stock).
- **Wrong offset base:** a new, different crash signature (not
  `PC 0x22e9be4 / X3 = 1`) or graphical corruption. Remove the IPS
  folder to restore stock.
- **Patch correct but ineffective:** the crash still fires with the
  **identical** signature (`PC game+0x22e9be4`, `LR +0x2316e74`,
  fault `0x11d`, `X3 = 1`) — that means the patch did not take effect
  (wrong offset base), not that the patch logic is wrong.

Revert in all cases: delete `atmosphere/exefs_patches/cr03-render-gate-fix/`
from the SD card. Nothing is written to the game or the save.

---

## §5 — HARDWARE PROOF ROWS (what a test session must show)

Run on the patched build (IPS installed). All rows are needed; the
first two are the proof, the rest are the safety check.

1. **Boot + render check.** Game boots to the menu, world renders,
   no graphical corruption, menus open. (Proves the patch bytes and
   the cave do not break rendering.)
2. **CR-03 acceptance profile (October).** Radar + ALPR on, DLS
   stage 3, sustained downtown drive, 622+ sweeps. This profile fired
   5 times in October and was clean once with draws off. **Clean run
   = the patch works.**
3. **Callout profile (November).** Accept callouts, drive to scenes,
   4+ callouts in one session. This profile fired 4 times on 2026-11-15.
   **Clean run = the patch works on the current trigger.**
4. **Crash-log check (if it still fires).** Send the Atmosphere log.
   Identical signature (`PC +0x22e9be4`, `X3 = 1`) = patch did not
   take effect (offset base) — report it, do not re-diagnose the game.
   A *different* signature = the patch corrupted something — remove
   the IPS folder immediately and report it.
5. **Siren + DLS sanity.** Tones cycle (5-tone ladder), stages change,
   L3 hold works. (Proves the renderer patch did not touch the siren
   path — it should not, but the profile covers it.)

## LEAN — build it (after the two gating verifications)

The patch is exact, minimal (16 bytes total), routes into the game's
own error path, and fixes the root cause for **every** system at once —
which is exactly his "every system" ruling. The mod-side work (bisect
probe, draw diet, ID-card fix) stays valuable as defence in depth, but
none of it fixes the game's bug; this does. The two gating verifications
(IPS offset base, IPS32 support) are cheap and must happen before the
IPS is built — they are the only things standing between this scope and
a build order. My lean: **verify, then build.**
