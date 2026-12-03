# DLS WHITE-LAMP FULL-RECORD FIX — REPORT

Order: StarkillerVv, 2026-11-16 (via the Siren lamp map chat).
Hardware verdict behind it: in the latest build both FIB cars
still have a bad Stage 1; the sheriff Granger (sheriff2,
setting 1) is good.

Base: `b6d6a7fb` (SHA-256
`b6d6a7fb29cfb5c158952befcbeb7194bc8453f823a1953d337b52d41032738d`,
1,318,912 B), reproduced byte-for-byte with build.sh before
editing.

Candidate: **`d0398ad1`**
- SHA-256: `d0398ad1f69c425f6578aca0ccc6a6b1e199a8c812c4bd636dd5f015331c279c`
- Size: 1,318,912 B — ⚠ same size as the base `b6d6a7fb`,
  `18fc33ad` and `5d9c8816`. SHA-256 is the only distinguisher.
- ModuleId: `cfcdac562cb65c46aaada578e1e6afdbff7a09dc`
- NRO: `~/workspace/lspdnx-d0398ad1.nro`
- Source ZIP: `~/workspace/lspdnx-src-d0398ad1.zip`
  (SHA-256 `79ea64c8c6c7dc3cac3b8afe26cfbc6b5031d138e01a2eef07916f6165115255`;
  extracted and diffed — byte-identical to the built tree)

## Mechanism, as convicted

In `src/dls_mem.cpp`, `DlsMemApplyMode`, the §6.5 white-lamp
carve-out: for a lamp whose stock colour is white (FFFFFF in
the sig tables), a declared stage that authors a colour for it
wrote **only the colour word** — flash, phase, f18, speed,
tail and corona all stayed stock. On fbi/fbi2 Stage 1 (setting
12; white lamps 10/11), rear lamp 11 is authored amber as part
of the lit rear group 11/12/13/14: it turned amber but kept
the stock setting-12 flash pattern while lamps 12/13/14 ran
the config's alternation — one lamp out of sync in the group.
sheriff2 (setting 1) has no white lamps, so every lamp took
the full config record and its Stage 1 is clean — matching
hardware exactly. The same trap sat on police3 fascia 10/11
(setting 2) and policet centre 4 (setting 5).

## The fix, as built

One seam — the lamp loop of `DlsMemApplyMode`. The disposition
is factored into a pure predicate beside it:

```cpp
bool DlsColorRuleSkipsLamp(int32_t settingId, const DlsMode& mode,
                           int32_t light, bool newFormat) {
    return DlsMemIsWhiteLamp(settingId, light) &&
           !(newFormat && DlsModeAuthorsColor(mode, light));
}
```

The loop now skips a lamp only when the predicate says so;
otherwise the lamp flows into the branches below **unchanged**.
A white lamp with an authored colour in a declared stage
therefore takes the normal declared-stage write — the full
composed record from `DlsComposeLightWordsV2` (flash, phase,
f18, speed, tail, corona, colour), written by the same write
chain with the same readback checks and the same
snapshot-back-on-fault handling as any other lamp. There is
no second, white-specific write path left to drift.

**Supersession, stated plainly:** this supersedes the
2026-11-14 standing behaviour — "the engine writes an
explicitly authored colour on a white-stock lamp, pattern
words stay stock" — for exactly that case (authored colour on
a white lamp in a declared stage). The in-tree comments at
the colour rule, at the new predicate and at `DlsMemApplyMode`
all say so.

## Scope proof

Two independent passes, same answer.

1. **Census over the shipped data** (fleet stock colours from
   `kDlsFleet` in `src/dls.cpp` × `color=` attributes in the
   embedded defaults in `src/dls_defaults.h`): white lamps
   exist only in settings 2 (lamps 10/11), 5 (4, 9–20), 6
   (15–20), 8 (9–20) and 12 (10/11); settings 1/4/7/13 have
   none. Authored colours on white lamps exist **only in
   Stage 1**: police3 lamps 10/11, fbi lamp 11, fbi2 lamp 11,
   policet lamp 4 — every one authored as part of a lit amber
   group. No Stage 2 or Stage 3 anywhere authors a colour on
   a white lamp.
2. **Host battery over the shipped code** (new battery
   "white-lamp full-record rule (§6.5)", 56 checks): the
   extracted `DlsColorRuleSkipsLamp` / `DlsMemIsWhiteLamp`
   (the tree's current source, pulled by extract.py) are
   evaluated for all 14 embedded defaults × stages 1–2 × 20
   lamps. The declared-arm skip set is exactly *white lamps
   minus the authored set above*; the legacy arm
   (`newFormat = false`) skips every white lamp whole on both
   stages. So on the current default set the widened write
   fires **only** for fbi/fbi2 lamp 11, police3 lamps 10/11
   and policet lamp 4, in Stage 1 only.

## What did NOT change

- **Unauthored white lamps: still zero writes.** The original
  white rule's headlight protection stands untouched — e.g.
  fbi lamp 10 (white, unauthored in every stage) is never
  written, and the settings 2/12 low-beam pair keeps its
  protection wherever a stage does not author the lamp.
- **Stage 2/3 of every car**: no authored colours on white
  lamps exist there (census), and the battery pins the skip
  sets stage by stage.
- **Cars without white lamps** (settings 1/4/7/13 — sheriff2
  included): the predicate never fires; their apply path is
  byte-for-byte the old flow.
- **Legacy (undeclared) configs**: an authored colour never
  widens; white lamps skip whole, exactly as shipped.
- Header words (clock + head/tail sequencers), the rotation
  word, the snapshot/restore discipline, and every non-white
  lamp's compose: untouched.

## Files changed

- `src/dls_mem.cpp` — the fix (predicate + loop guard), plus
  dated amendments to the colour-rule and apply comments.
- `tools/host-suite/extract.py` — `DlsMemIsWhiteLamp` +
  `DlsColorRuleSkipsLamp` added to the extraction list; the
  file-scope-constant pattern widened to multi-dimension
  arrays (it could not see `kSigMasked[9][20]` before — the
  reason no sig-table reader was host-testable until now).
- `tools/host-suite/batteries.cpp.inc` — the new 56-check
  battery above.

## Gates

- Base `b6d6a7fb` reproduced byte-for-byte before editing.
- Fingerprint audit: **5/5**. Signature audit: **PASS**.
  Post-build checks: **PASS**.
- Clean build == incremental build: **byte-identical**
  (both `d0398ad1…`; the incremental run recompiled only
  `dls_mem.cpp`).
- Boot self-test census: **held at 129** (`src/selftest.cpp`
  untouched).
- Host suite: **238 passed / 0 failed** (was 182/0; +56, all
  in the new white-lamp battery — the count moved because the
  rule is now pinned, and every pre-existing battery is
  unchanged and green).

## Hardware rows (his verdicts)

1. **fbi, Stage 1**: rear group 11/12/13/14 in strict
   alternation, lamp 11 amber **and in sync** with the group
   (was: amber, stock pattern, out of sync).
2. **fbi2, Stage 1**: same row.
3. **police3, Stage 1**: fascia lamps 10/11 in sync with
   their group.
4. **policet, Stage 1**: centre lamp 4 in sync with its
   group.
5. **sheriff2, Stage 1** (control): unchanged — still good.
6. **Headlight regression check**: fbi/police3 low beam
   behaves exactly as before (unauthored white lamp 10 never
   written); Stage 2 and Stage 3 on fbi/fbi2/police3/policet
   unchanged from the previous build.
