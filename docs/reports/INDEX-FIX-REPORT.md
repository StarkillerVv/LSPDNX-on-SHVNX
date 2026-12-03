# Index fix — the DLS engine keys its physical block by the vehicle's resolved model-info index

**Candidate `5f6c5fad`** — SHA-256
`5f6c5fad4364ba066a05a2a2a2a9bce94a6f949d7627d1318b49ce7e24c3b318`,
**1,306,624 B**, ModuleId `3ae08ba492f1add7d35741d6372cc0d543f1b970`.
Source ZIP `~/workspace/lspdnx-src-5f6c5fad.zip`
(SHA-256 `865c6d3c98792f106b9f0ca75dbea50b2dd53ba6679148f86cff43d17c8eebc1`),
contents diff-verified against the tree.

**Size collision, stated plainly:** 1,306,624 B is exactly the size of
`9937c53c` (the listen-only probe build). The SHA-256 above is the only
distinguisher — verify the hash, not the size, before booting.

## Base

**`495606bf`** (the bind-probe build), reproduced byte-for-byte from the
untouched tree before any edit (SHA-256 `495606bfb292…`, 1,310,720 B,
post_checks PASS). Gates on the candidate: fingerprint audit 5/5,
signature audit pass, incremental == clean byte-identical, post_checks
PASS. Exactly five files differ from the base: `src/dls_mem.cpp`,
`src/dls_mem.h`, `src/duty.cpp`, `tools/host-suite/batteries.cpp.inc`,
`tools/host-suite/extract.py` (diff-verified against the base ZIP;
`selftest.cpp` is byte-identical, so the self-test census stands at
**129**, untouched).

One tooling note, same as the 495606bf cycle: `candidate.sh` still
greps the host suite for the stale literal "182 passed" and aborted
after printing **304 passed, 0 failed**. Its remaining steps (NRO copy
+ on-disk SHA verify, source ZIP + contents diff) were completed
manually, exactly as the script's own tail performs them, and all
verified.

## The fix

`DlsMemSync` now resolves the binding for each apply through
`DlsResolveBinding(configId, veh, …)`: the bind probe's hardware-proven
read chain (vehicle object → model info at +0x20, name-hash anchor at
+0x18, stored siren index byte at +0x53B, with the model self-check)
feeds the pure mapping `DlsResolvePhysId(configId, storedIndex)`, and
`DlsMemApplyMode` receives the **physical id**. Config selection, the
menu/DLS-page identity and the (setting, stage) desire remain keyed by
the carcols id exactly as before.

### Id-use audit (every setting-id site, classified)

| Site | Keying | Note |
|---|---|---|
| `DlsMemSync` desire (`wantId`), `apId` / `apStage` / `apCfg` | **config** | Desire identity — which car's config and stage are applied. Unchanged. |
| Fail latch triple (`failId` / `failStage` / `failCfg`) | **config** | A known-bad *desire*; the physical guard underneath is the verify latch below. Unchanged. |
| `DlsMemApplyMode` id parameter → renamed `physId` | **physical** | Everything it drives follows: `DlsMemBlockFor`, the §6 verify, the snapshot slot, the verify latch, the white-lamp rule. |
| `DmCheckBlock` / `DlsMemVerifyBlock` call in ApplyMode | **physical** | Header id word + carcols colours of the **index's** setting — the physical block's own stock truth. |
| Snapshot slot (`g_dlsMemSnap`, `g_dlsMemSnapId`) | **physical** | Content is the physical block's stock bytes; slot keyed by physId. |
| Verify latch (`g_dlsMemIdState[]`) | **physical** | Indexed by physId: a failed physical block latches for every config id that resolves to it (a FIB verify failure on block 1 also fails sheriff applies fast, and vice versa). |
| White-lamp rule (`DlsColorRuleSkipsLamp` / `DlsMemIsWhiteLamp`) | **physical** | Whiteness is judged on the stock of the block being written — the only reading consistent with the snapshot and the verify, which are that block's bytes. Setting 1 has no white lamps, so on the FIB alias no lamp is skipped and the authored records land whole. |
| `DlsMemRestoreApplied` guard | **physical** | `g_dlsMemSnapId == m.apPhysId` (was `apId`); `apBlock` already held the physical block address ApplyMode wrote. |
| `DlsMemState.apPhysId` (**new field**) | **physical** | Set on every successful apply and on the default (stock) hold; cleared wherever `apId` is cleared. |
| `DlsMemActiveRate` (duty.cpp) | **physical** (changed) | Reads the rate word from `DlsMemBlockFor(apPhysId)` — the block actually written, not the config id's block. |
| Pin section cache key (`cacheSetting` vs `g_dlsMem.apId`) | **config** | A cache key compared against `apId` itself; the pin locates its per-vehicle buffer independently. Unchanged. |
| Self-test PHASE2 row (`apId`) | **config** | Display of the applied desire's id. Unchanged. |
| Config selection (`DlsSettingIdForModel`, instance + garage) | **config** | Model → carcols id. Unchanged. |
| Scan / `DmValidateTableAt` / `DlsMemBlockFor` / `DlsPickBlockIndex` | table geometry | Unchanged code; `DlsMemBlockFor(physId)` is now the apply path's lookup. |
| Bind rows | both | Keyed by config id; carry `index`, `phys`, `blk`, `fb` (below). |

### Alias discipline (ids 1 and 12 → one physical block)

Only one apply is ever live (the reconciler's standing discipline),
and the snapshot slot belongs to the physical block, so the alias
needs no new machinery — the two orders walk through it:

- **sheriff → FIB, release between:** sheriff applies phys 1
  (snapshot of block 1 taken under phys 1, verified against setting
  1). Release restores block 1 from that snapshot (guard
  `snapId 1 == apPhysId 1`). The FIB desire resolves to phys 1;
  ApplyMode finds `snapId == 1`, valid, and the snapshot *is* block
  1's stock (the restore just proved it byte-for-byte), so the FIB's
  composed words write straight in. Release restores from the same
  snapshot.
- **FIB → sheriff, release between:** symmetric — the same snapshot
  serves, because it was always block 1's stock, never a car's.
- **No release (vehicle change while a stage is held):**
  `DlsMemSync`'s standing restore trigger fires on the id/cfg change
  *before* the new apply, so the block returns to stock before the
  next car's words land. A stage change on the same car (same config
  id, same cfg) keeps the standing no-restore rule — ApplyMode
  rewrites every word it owns on the same physical block. A stock
  (default) stage interposed restores the physical block and holds,
  with `apPhysId` naming the held car's block throughout.

### Fallback

A refused read (any leg of the chain), a stored zero, or a stored
index naming a setting with no verifiable signature (e.g. 3 —
fbiold, a real `m_Sirens` entry the §6 gate has no carcols truth
for) all resolve to the carcols id: the apply proceeds exactly as
the pre-fix engine behaved, never blocked, and the bind row marks
it `fb=1`. Fallbacks are **not** cached — the next apply for the
id reads again, so a transient refusal cannot pin one. Clean
resolutions are cached per config id for the boot (the binding is
model-info data, fixed at load).

### Byte-identity for index == id cars

For every car whose stored index equals its carcols id,
`DlsMemApplyMode` receives the same number the base build passed,
so every downstream argument (`DlsMemBlockFor`, the verify, the
snapshot slot, the latch index, the white-rule setting) is
numerically identical and the compose inputs are untouched — the
writes are byte-identical to the base by construction. The host
suite pins the mapping layer this rests on (below).

## Probe removal (his order: "Remove unnecessary probes")

**Out** — the entire 9937c53c probe ring: the watched-word tables,
the 24×192 ring and its push/read accessors, the watch state and
pre-capture globals, `DlsProbeCapturePre` / `DlsProbeCommit` /
`DlsProbeRecheck`, all four call sites (ApplyMode capture, Sync
trans-recheck + commit, ReleaseAll release-recheck, Tick
delay-recheck), the `dls_mem.h` declarations, and duty.cpp's
`DLS probe:` print block in `LogDlsScan`. Verified in the shipped
binary: **zero** `probe apply` / `probe pre` / `probe post` /
`probe recheck` strings in the NRO. stations.txt loses the
`DLS probe:` section.

**Untouched (production, verified by the diff):** the probe's
rechecks shared no code with production checks —
`DlsProbeReadWords` was probe-only, and the production verify path
(`DmCheckBlock` into the snapshot buffer, `DlsMemWriteSnapshotBack`,
the latch semantics, the compose family, the scan/pick) is
byte-identical to the base apart from the `physId` argument at
ApplyMode's call sites.

**Slot hunt:** confirmed absent from this lineage — the
9937c53c → 495606bf line never contained it (it stacks on the
sibling branch); a grep for hunt machinery over `src/` returns
nothing. Nothing to remove.

**Kept:** the bind rows, now the fix's receipt (below).

## Host suite

**304 passed, 0 failed** (was 250). New battery *"render binding
(physical id resolution)"* — **54 checks** pinning
`DlsResolvePhysId` over the fleet: the identity diagonal for all
nine ids (with pairwise-distinct block addresses under pitch
arithmetic), the convicted alias (`12` under stored `1` → phys
`1`, the *same* block address as sheriff2's own resolution), the
fallback shapes (stored −1 / 0 / 3 / 200 → the carcols id), and
the reverse direction (config 1 under stored 12 → phys 12).

## What to look for in stations.txt

One row per car, in first-apply order (addresses are this boot's;
the *equality* in the third row is the receipt):

```
DLS bind:
  bind id=1 veh=sheriff2 index=1 phys=1 blk=0x...457C fb=0
  bind id=13 veh=police index=13 phys=13 blk=0x...8C5C fb=0
  bind id=12 veh=fbi2 index=1 phys=1 blk=0x...457C fb=0
```

The fbi2 row's `blk` must **equal** the sheriff2 row's `blk` —
same physical block — with `phys=1` and `fb=0`.

## The hardware check that settles it

1. **FIB (fbi or fbi2), Stage 1:** the authored look renders for
   the first time — rear lamps in the authored **amber**
   alternation, grille lamps dark. **Stage 2:** the authored
   blue stage renders.
2. **sheriff2 and Stanier:** unchanged — their stages render
   exactly as on 495606bf.
3. **Alias discipline live:** use the FIB, then take sheriff2
   (and back) — each car shows its own stages, and after release
   the shared block returns to stock (no FIB residue on the
   sheriff car, no sheriff residue on the FIB).
