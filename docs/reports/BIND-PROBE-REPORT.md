# Bind probe — delivered 2026-11-16

**Candidate `495606bf`** — SHA-256
`495606bfb292dec0df53094600eff5e458b957720b4916b512b12420ee29b940`,
**1,310,720 B** (a new size — no collision with any earlier build),
ModuleId `63cfde0cf0d17ece470cfe5eba0e2c2dcf94c3bb`.
Source ZIP `~/workspace/lspdnx-src-495606bf.zip`
(SHA-256 `6ff9f8d57be01fbc18cad7131fbaaeb01d2866c9ad476d0cbcbfaa6d18159a91`),
contents diff-verified against the tree.

## Base

**`9937c53c`** — the listen-only probe build, chosen per the brief's
preference. No slot-hunt excision was needed: the hunt stacks on top
of 9937, so the base predates the paint code entirely. The tree was
at the 6bb6726b state; its `src/dls_mem.cpp` was restored from
`lspdnx-src-9937c53c.zip` (the only file that differs between the
two states) and the base then **reproduced byte-for-byte**
(SHA-256 `9937c53c415cc2b32962222c814e2b6ab7ef9fd9026a87adc2b067ca84dbeae1`,
1,306,624 B, post_checks PASS) before any edit. Gates: incremental
== clean byte-identical, post_checks PASS.

One tooling note: `candidate.sh` still greps the host suite for the
stale literal "182 passed" and aborted at that step after printing
**250 passed, 0 failed**. The remaining steps (NRO copy + on-disk
SHA verify, source ZIP + contents diff) were completed manually,
exactly as the script's own tail performs them, and all verified.

## What the probe does (reads only — no new writes anywhere)

On the **first successful `DlsMemApplyMode` for each setting id**
per boot, for the vehicle being applied, it reads the vehicle's
**model-info stored siren index** — the byte `OnPostLoad` stored
from the id→index map — and records one persistent row. The apply
path is untouched; the 9937 apply/recheck probe logging is kept
as-is.

Read chain (every leg guarded by the tree's `DmReadable`; no
unresolved pointer is ever dereferenced — a failed leg records
`na`, never a guess):

1. vehicle handle → object pointer via `DlsPinResolveVeh` (the
   pin section's guid-pool resolver);
2. object **+0x20** → the model info (DLS-MEMORY.md §5k: the
   veh+0x20 target, `tgt-0020` in the run 3–5 captures);
3. model info **+0x18** must equal the vehicle's model hash
   (fwArchetype's name hash — the anchor that identified
   tgt-0020), else the chain is refused;
4. model info **+0x53B** → `m_sirenSettings`, the stored index.

Self-check: the vehicle's own model must resolve (via
`VehicleModelKey` → `DlsSettingIdForModel`) to the id being
applied, else the row records `index=na` — a stale or foreign
vehicle can never produce a wrong index.

**The +0x53B offset** is computed from the dev_ng layout and the
computation validates at every anchor: fwArchetype's header
offset comments put the name hash at +0x18; the CBaseModelInfo
walk reproduces its `CompileTimeAssertSize(..., 176)` exactly
(0xB0); the CVehicleModelInfo walk then lands `m_gameName` at
+0x298 and `m_sirenSettings` at +0x53B. It is **proven on real
captures**: the run 3/4/5 model-info dumps
(`routeb-diff/run{3,4,5}/routeb-diff-tgt-siren1-0020.bin`, the
police Stanier) read `POLICE` at +0x298 and the pair
light=1 / **siren=13** at +0x53A/+0x53B — police's true values —
in three independent boots. The rival layout hypothesis reads
garbage (167/55) and is killed.

Two fields are honestly weaker, by design:

- **`idmap=na` always.** `m_SirensIdMap`'s static address could
  not be located in the port binary to the same standard (a
  Ghidra census of byte-accessed data addresses produced no
  conviction-grade candidate). Per the brief, an unlocatable map
  reports na rather than an invented address.
- **`mi_blk` uses the scan's recorded anchor origin**
  (`anchorBlock − anchorId × 0x5E8`, the picked cluster's origin
  when no anchor stands) `+ index × 0x5E8` — the address the
  source renderer's `&m_Sirens[index]` names under the scan's
  own origin. The game's own var-global pointer
  (`ms_VehicleColours`) could not be located to standard either,
  so `match` tests index-vs-cluster consistency, not an
  independent second origin. In the single-run boots seen so
  far, `match` and `idxeq` carry the same information; `match`
  gains independent meaning in a multi-cluster boot where the
  anchor run and the picked cluster disagree. The census
  evidence against a second instance already stands from the
  8317f2cf session (one run in walked space).

## Logging — persistent, not the ring

Rows live in per-id globals, formatted once at record time, and
print as a **`DLS bind:`** section in stations.txt (inside
`LogDlsScan`, right after the `DLS probe:` section), **reprinted
on every stations write**. The 24-line ring that scrolled the
slot hunt's paint lines away is not used. Recording a row marks
the station log dirty, so the next save carries it.

## Diff summary (vs the 9937c53c base — three files)

- `src/dls_mem.cpp`: the bind block after `DlsProbeRecheck`
  (constants, per-id row store, `DlsBindProbeRun`,
  `DlsBindLogCount`/`DlsBindLogLine`); `DlsMemSync` gains a
  `Vehicle veh` parameter and calls `DlsBindProbeRun` after
  `DlsProbeCommit` on a successful apply; the instance tick
  passes its vehicle.
- `src/dls_mem.h`: bind accessors + the new `DlsMemSync`
  declaration.
- `src/duty.cpp`: the `DLS bind:` print section in `LogDlsScan`;
  the garage scene passes its preview vehicle; the two release
  calls pass 0.

No other file differs. Host suite **250 passed, 0 failed** (held
at the 9937 base — no new battery; the seam is read-only logging,
the 9937/slot-hunt precedent). Self-test census **129**, untouched.

## What to look for in stations.txt

After using a car, a section like:

```
DLS bind:
  bind id=1 veh=sheriff2 index=1 idxeq=1 idmap=na mi_blk=0x... our_blk=0x... match=1
  bind id=13 veh=police index=13 idxeq=1 idmap=na mi_blk=0x... our_blk=0x... match=1
  bind id=12 veh=fbi index=? idxeq=? idmap=na mi_blk=0x... our_blk=0x... match=?
```

(one row per id, in first-apply order; `veh=` shows the model
key, or the model hash when the model has no key).

**Hardware protocol:** use **sheriff2 first** (control, id 1),
then **police** (control, id 13), then the **FIB**. The controls
validate the read path by contrast: if they read `index == id`
and `match=1`, the chain (object → model info → stored byte) is
proven on cars that render correctly, and the FIB row's reading
is then meaningful.

## Outcome table (from the investigation, §6)

| FIB row (id=12) | Verdict | Next step |
|---|---|---|
| `index != 12` | **Seam (a) convicted**: the port's model info stores a different index for fbi/fbi2 than the id our engine keys on. | Fix (described, not built): key the engine's write block by the vehicle's resolved index read from its model info; keep the id for config selection only. |
| `index == 12` and `match=1` | **No addressing fix exists on our side**: the stored index, the scan origin and the picked block all agree — the divergence is inside the port's render code. | Hunt moves to the game_nx decompile of the port's `DoSirenLightsEffect` / render path. |
| `index == 12` and `match=0` | **Our scan origin is not the renderer's array base** (second instance / wrong origin) — only reachable when the anchor run and the picked cluster disagree. | Census of the second instance; the var-global pointer hunt (`ms_VehicleColours`) becomes the gating step. |
| `index=na` on the FIB row while controls read fine | The read chain failed only for the FIB vehicle (object/model-info resolution) — a new fact about the FIB cars' objects, not about the binding. | Report the row as-is; the chain failure itself is the lead. |
| Controls also read `na` or wrong | The read path itself is broken; FIB rows carry no verdict. | Do not conclude anything from this build's bind rows. |
