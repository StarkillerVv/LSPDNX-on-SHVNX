# SLOT-HUNT-PROBE — which slot do the FIB cars actually render from?

**Candidate `6bb6726b`** (diagnostic probe — no production behaviour change outside the hunt)
SHA-256 `6bb6726b61b27ad881c7b4791ecace8efad9f35068e74d8fb63824fd60db7c4e` · 1,314,816 B (new size — no collision; the base's 1,306,624 B is `9937c53c` only) · ModuleId `47d6cf912ec193d56233685aae639920da4638fd`
Base: `9937c53c`, reproduced byte-for-byte before any edit.
Source diff vs base: `src/dls_mem.cpp` only (the hunt block + four hooks). The `9937c53c` listen-only probe is untouched and logs exactly as before.

## Why this probe exists

The `9937c53c` probe proved setting 12's picked block (0xA9B7786D4 in his session) takes the authored writes and **keeps** them — every recheck `rev=0`, `via=trans` and `via=delay`, post words decoding as the authored configs brightness-scaled (Stage 1 amber, Stage 2 LED blue) — while the car renders stock. Both code seams (within-run addressing, snapshot clobber) were already killed from the source (SETTING12-TRACE.md). Conclusion: the game does not render the FIB cars from the block we write. This probe finds **which slot the FIB cars actually render from**, in a single stage press, by painting every populated slot a different solid colour and letting the car name its source.

## The hunt as built

**Trigger.** The FIRST successful apply for setting 12 after boot — the hook sits inside `DlsMemApplyMode`, after the §6 verify gate has passed (so the apply would have landed), for `id == 12` while the hunt is armed. That apply's authored write is replaced by the hunt; the apply still returns 1, so the reconciler, the stage log and the `9937` probe watch all treat it as the successful apply it is. The hunt arms once per boot and never re-arms after it has fired and been restored. (The trigger is the apply, wherever it occurs — the intended one is the in-car stage press; a garage audition apply for an FIB car would fire it too, and the restore rule below covers that case identically.)

**Paint.** For each populated slot — the set is iterated from the tree's own `kSigIds` (`{1, 2, 4, 5, 6, 7, 8, 12, 13}`), each block resolved through `DlsMemBlockFor`, the production pick — the hunt writes, for **all 20 lamps**: the sequence word = `0xFFFFFFFF` (the all-on pattern; a bit-reversal fixed point, so the table word is the pattern word) and the colour word = the slot's palette colour. Nothing else is written: phase/f18/speed/tail/corona and the header stay stock. The palette (distinct and nameable):

| Slot id | Colour | Hex |
|---|---|---|
| 1 | white | FFFFFF |
| 2 | red | FF0300 |
| 4 | green | 00FF00 |
| 5 | blue | 000AFF |
| 6 | amber | FF4800 |
| 7 | magenta | FF00FF |
| 8 | cyan | 00FFFF |
| 12 | yellow | FFFF00 |
| 13 | orange | FF7F00 |

**Colours are written RAW** — colour word `0xFF000000 | RGB` through `DmWriteWord32`, the same validated write path (with per-word readback) as a normal apply. The compose path is bypassed entirely, so **no brightness scaling touches the palette**: the rendered colour is the named colour.

**Snapshot discipline (mandatory, as built).**

- A slot is painted only after `DmCheckBlock` has read its full stock block into the hunt's own per-slot snapshot buffer **and** verified it byte-exact against carcols truth — the production §6 gate, into a private buffer; the reconciler's single-slot snapshot is never borrowed or disturbed. A slot that does not verify as stock (or has no block, or no palette entry) is **skipped and logged, never painted** — its bytes could not be restored with certainty.
- The **next desire transition** `DlsMemSync` acts on — any car, any stage, including stage-off and the stock stage — first restores every painted slot from its hunt snapshot (full-block write-back, word-verified by readback, `DlsMemWriteSnapshotBack`'s shape), then proceeds as the normal transition it was. The hook sits past Sync's already-exactly-there early return, so merely sitting in the car with the hunt up does **not** restore it — he has all the time he needs to look. A **release** (vehicle gone / instance shutdown; duty end funnels through `DlsMemReleaseAll`) restores too.
- After the restore the hunt is **done for the boot** — it cannot fire again.
- If any paint write fails its readback, the hunt logs the failure, restores everything it painted (including the failed slot — its snapshot is held) immediately, and the apply **falls through to the normal authored write**: a failed hunt costs the session nothing.

**Logging** (the probe ring — the `DLS probe:` section of stations.txt, alongside the `9937` probe's lines, which are unchanged):

- `hunt apply id=12 stg=<stage> (slot hunt replaces this apply)` — the header, marking the hunt apply.
- `hunt slot id=<id> blk=<address> color=<name> <hex>` — one per painted slot.
- `hunt skip id=<id> (no block)` / `(not stock)` — a slot that was not painted, and why.
- `hunt fail id=<id> (write readback; restoring all)` — a paint fault; the restore line follows.
- `hunt restore slots=<n> ok=<1|0>` — the restore, on the next transition or release; a per-slot `hunt restore FAIL id=<id> blk=<address>` precedes it if any write-back failed.

## Gates

| Gate | Result |
|---|---|
| Base `9937c53c` reproduced byte-for-byte pre-edit | PASS (SHA-256 `9937c53c…`, 1,306,624 B, ModuleId `f7092c8a…`) |
| Fingerprint audit | 5/5 |
| Signature audit | PASS (9 settings × 20 colours; model→setting map consistent) |
| Post-build checks | PASS |
| Clean == incremental | PASS — `build.sh` and `build-inc.sh` both produce `6bb6726b…` |
| Source ZIP standalone rebuild | PASS — ZIP extracted into a fresh tree rebuilds to the identical NRO |
| Host suite | 250 passed, 0 failed (held at baseline; no battery covers the hunt's runtime-memory seams) |
| Self-test census | Held — `selftest.cpp` is byte-identical to base; the hunt adds no self-test lines |

## Hardware protocol — simple steps

1. **Boot this build. Control first: take the sheriff2** and press a stage. It renders authored, exactly as on `9937c53c`; the probe lines log as before. (This also proves the hunt did not disturb slot 1 before it fires.)
2. **Switch to an FIB car** (fbi or fbi2). **Press any stage once.** That first press fires the hunt instead of the authored stage: all nine slots are painted.
3. **Look at the FIB car.** All its lamps are steady in **one solid colour** — note which colour. (While the hunt is up, other fleet cars in the world show their own slots' colours too — expected, and it ends at step 4.)
4. **Press any stage again** (or change stage, or switch car). Before that press applies, every slot is restored to stock; from then on the build behaves exactly like `9937c53c` for the rest of the boot.
5. **Send back stations.txt** — the `DLS probe:` section. The hunt lines sit among the probe lines, starting with `hunt apply id=12 …`.

## Reading the result — what each outcome proves, and what it makes the fix

| What the FIB car renders at step 3 | Verdict | The fix it makes |
|---|---|---|
| **yellow** (FFFF00) | It renders from slot 12 after all — the very block we write, holding authored words the whole time. The block is right; the game must sample or copy it at a moment our writes miss. | The hunt leaves addressing for timing: when the game reads the block (spawn-instant copy? per-vehicle instance built once?) — the fix writes at that moment, or writes the copy. |
| **white / red / green / blue / amber / magenta / cyan / orange** | It renders from that slot (1 / 2 / 4 / 5 / 6 / 7 / 8 / 13 respectively). The model→setting resolution for fbi/fbi2 points at the wrong slot. | Re-point the FIB cars' writes to the true slot: fix the model→setting resolution (`DlsMemBlockFor`'s pick for these models) so authored stages land where the cars read. |
| **Its stock pattern, unchanged** | Its render source is **outside the nine populated slots** — a tenth copy, or per-vehicle private siren data the settings table never feeds. Also decisive. | The hunt leaves the settings table entirely: the fix goes at the per-vehicle siren data for these cars. |
| `hunt skip` / `hunt fail` lines in the log | The hunt itself could not paint (a slot not stock, or a write fault) — the log says which slot and why; the session continued on the normal authored write. | Re-run the protocol on a fresh boot and send the log lines; the paint picture is incomplete until every slot paints. |
| `hunt restore … ok=0` (or a `hunt restore FAIL` line) | A restore write-back failed — a painted slot may still hold its colour. | Send the lines verbatim before anything else; do not judge renders from that boot. |
