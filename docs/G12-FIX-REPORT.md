# G-12 Fix Report — Dead-cache removal: the capture record's stored model (2026-10-28)

**G-12 is implemented** under StarkillerVv's GO of 2026-10-28, with
the per-field rulings ruled (D-A: remove `ToolsCapture.model`; D-B:
remove `flagModel` together with it; D-C: the janitor's redundant
`flagBlip` clause is KEPT as defensive duplication —
`backup_pursuit.cpp` is not touched; D-D: the record's lifetime
boundaries are accepted unchanged, no new defect scope). No
replacement display, logging feature, or model-identity validation
was added; the capture card continues to use its sweep-local model
value. Separately attributable candidate stacked on the accepted
baseline `d120bd94`.

Candidate: **ee3366b3**
Stack: … + G-08 (2928172b) + G-11 (d120bd94) + G-12 =
**ee3366b3**. **The accepted cumulative baseline REMAINS
`d120bd94` until this candidate passes his source review**
(stack discipline). FEATURES.md NOT touched.

- NRO: `lspdnx-ee3366b3.nro`, 929,792 B, SHA-256
  `ee3366b37e44132cc844acc2bc6696d1d33d6df605dc7e354b17419d29a02754`,
  ModuleId `8f2bc9079c18f93ffb0ec4a4743e02d553d6616d`
  (size + hash verified on disk at the delivery path after
  copying).
- Source ZIP: `lspdnx-src-ee3366b3.zip` (66 entries,
  integrity-tested, no errors), SHA-256
  `0ee84cd8e74af7e7f0037663faecea86bcadd154bd22537641e122b3f3d25f1b`.
  Extracted in full: its `src/` tree hash-matches the working
  tree on all 48 files.
- Incremental build: fingerprint audit 5/5, signature audit
  PASS; recompiled 15 units (the `tools.h` fan-in — the header
  is broadly included; the *source* touch set is exactly the
  two authorized files, §5); post-checks PASS. Clean
  `./build.sh`: same audits, post-checks PASS. **`cmp` of the
  two NROs: byte-identical**, same ModuleId on both.
- Census: **169, unchanged** (Check 9 / Check1 10 / Check2 150,
  recounted with `.campaign/split/census.py`); `selftest.cpp` /
  `selftest.h` are byte-identical in the manifest (§5). No new
  test was added — none was authorized. TASK_ARREST_PED (ARR)
  recount: **0** in source, **0** in binary strings. Tests NRO
  restored (`82d2bda5…`).
- Touched files: exactly the two authorized — `src/tools.h`,
  `src/tools.cpp`. The other 46 of the 48 src files are
  byte-identical (§5 manifest), including `backup_pursuit.cpp`
  (D-C kept) and the self-test files.

---

## 1. What changed

**Field removals (D-A + D-B).** `ToolsCapture.model` is gone:
the declaration (tools.h), the store in `ToolsCaptureAdd`, and
the zeroings in `ToolsCapturePrune` and `ToolsClearFlag`.
`flagModel` is gone: the declaration, the copy in
`ToolsFlagMirrorNewest`, and the clears in `ToolsFlagMirrorNewest`
and `ToolsClearFlag`. The `model` parameter of
`ToolsCaptureAdd` — whose only use was the removed store — is
removed, and its single call site passes two arguments. One
structural note: `ToolsCapture` shrinks by one `uint32_t`;
nothing serializes `ToolsState`/`ToolsCapture` (the LXP9 pack
holds settings ints only — investigation §1) and no positional
aggregate initialization of `ToolsCapture` exists anywhere in
the tree (searched, §3), so the mid-struct removal has no
layout consumer.

**Comments — three touches, all disclosed.** His rule: update
only the comments that would otherwise incorrectly describe
the obsolete S-2 cache as active, with the history preserved
as history. (1) The declaration rationale (tools.h) no longer
describes an active cache; in its place a dated note records
that the model was cached in the entry + a `flagModel` mirror
under the CR-03 pre-audit S-2 fix, that its consumer (the
FLAGGED hint) was removed in the 2026-10-19 presentation
rework, that the cache had no reader after that, and that the
field pair was removed as dead under G-12 (2026-10-28). The
S-2 record is preserved, not vanished. (2) The capture-site
comment (tools.cpp) drops its "S-2: the model is cached in the
entry" sentence for the same truth, and states the surviving
fact: the card reads the sweep-local model. (3) One further
touch, flagged here for his review: the `ToolsFlagMirrorNewest`
header enumerates the mirror fields it points, and named
`flagModel` among them — left as-is it would have described a
removed field as a live mirror member, the same
incorrect-description class as (1)/(2); the enumeration now
lists the three surviving fields. No other comment was touched.

**Preserved exactly** (each visible in the §2 diff): the
sweep-local model lookup — `GET_ENTITY_MODEL(capVeh)` still
runs exactly once per capture, into the same local, and the
capture card is still called with it *before* `ToolsCaptureAdd`
(card text byte-identical); the 4-entry capacity; the 60 s
expiry (`now + 60000`); oldest-first eviction and its pre-overwrite
blip removal; every blip ownership/removal path; the pullover
nomination; all three live mirror fields (`flagVeh` /
`flagBlip` / `flagUntil`), their derivation, and their
consumers; and the mirror-as-projection symmetry for the
surviving fields (the mirror still copies the whole live
entry and still re-derives at the same three table-mutation
moments).

## 2. The exact diff

Produced mechanically: the pre-edit files were reconstructed
by reversing the ten edits and their SHA-256s match the
before-manifest values for both files exactly, so this diff
is byte-exact against the baseline tree, not a transcription.

```diff
--- a/src/tools.h
+++ b/src/tools.h
@@ -33,7 +33,6 @@
 struct ToolsCapture {
     Vehicle veh;
     Blip blip;
-    uint32_t model;
     int32_t at;    // capture time (newest = the flag mirror)
     int32_t until; // blip expiry (at + 60 s)
 };
@@ -62,12 +61,15 @@
     int32_t markUntil; // 0 = no marker standing
     Vehicle flagVeh; // preference mirror: the NEWEST live
                      // capture (the stop link's vehicle)
-    uint32_t flagModel; // the flagged car's model, cached when
-                        // the flag is set — no consumer ever
-                        // calls a native on the retained flag
-                        // handle (pre-audit S-2)
     Blip flagBlip;
     int32_t flagUntil;
+    // (No model mirror: the flagged car's model was cached in
+    // the entry + a flagModel mirror under the CR-03 pre-audit
+    // S-2 fix, so the FLAGGED hint never called a native on
+    // the retained flag handle. The hint was removed in the
+    // 2026-10-19 presentation rework, the cache had no reader
+    // after that, and the field pair was removed as dead
+    // under G-12, 2026-10-28.)
     // alpr
     int32_t silenceUntil; // hit-alert silence (INI: 30 s)
     int32_t lastScanAt;   // event-shaped scan schedule: the
--- a/src/tools.cpp
+++ b/src/tools.cpp
@@ -560,10 +560,10 @@
     if (!ENTITY::DOES_ENTITY_EXIST(g_tools.flagVeh)) return 0;
     return g_tools.flagVeh;
 }
-// Point the preference mirror (flagVeh/flagBlip/flagModel/
-// flagUntil — the fields ToolsFlaggedVehicle and the pullover
-// seam read) at the newest live capture, or clear it when no
-// capture stands.
+// Point the preference mirror (flagVeh/flagBlip/flagUntil —
+// the fields ToolsFlaggedVehicle and the pullover seam read)
+// at the newest live capture, or clear it when no capture
+// stands.
 void ToolsFlagMirrorNewest(int32_t now) {
     int32_t best = -1;
     for (int32_t i = 0; i < kToolsCaptureCap; ++i) {
@@ -574,14 +574,12 @@
     if (best < 0) {
         g_tools.flagVeh = 0;
         g_tools.flagBlip = 0;
-        g_tools.flagModel = 0;
         g_tools.flagUntil = 0;
         return;
     }
     const ToolsCapture& c = g_tools.captures[best];
     g_tools.flagVeh = c.veh;
     g_tools.flagBlip = c.blip;
-    g_tools.flagModel = c.model;
     g_tools.flagUntil = c.until;
 }
 // Expire captures whose blip window ended or whose vehicle is
@@ -596,7 +594,6 @@
             if (c.blip) StopRemoveBlip(c.blip);
             c.veh = 0;
             c.blip = 0;
-            c.model = 0;
             c.at = 0;
             c.until = 0;
             dropped = true;
@@ -614,7 +611,7 @@
 // Stand a new capture: its own 60 s blip (the INI's
 // BlipDuration), the table's oldest entry evicted at capacity,
 // and the preference mirror moves to it (it is the newest).
-void ToolsCaptureAdd(Vehicle veh, uint32_t model, int32_t now) {
+void ToolsCaptureAdd(Vehicle veh, int32_t now) {
     int32_t slot = -1, oldest = 0;
     for (int32_t i = 0; i < kToolsCaptureCap; ++i) {
         if (!g_tools.captures[i].veh) {
@@ -632,7 +629,6 @@
     ToolsCapture& c = g_tools.captures[slot];
     c.veh = veh;
     c.blip = ToolsAddBlip(veh);
-    c.model = model;
     c.at = now;
     c.until = now + 60000;
     ToolsFlagMirrorNewest(now);
@@ -650,7 +646,6 @@
                 if (c.blip) StopRemoveBlip(c.blip);
                 c.veh = 0;
                 c.blip = 0;
-                c.model = 0;
                 c.at = 0;
                 c.until = 0;
             }
@@ -658,7 +653,6 @@
     }
     g_tools.flagVeh = 0;
     g_tools.flagBlip = 0;
-    g_tools.flagModel = 0;
     g_tools.flagUntil = 0;
     ToolsFlagMirrorNewest(now);
 }
@@ -846,8 +840,11 @@
     // Capture (the pack's model — no lock): beep, the capture
     // card, the vehicle's own 60 s blip standing in the capture
     // table, and the preference flag moves to it as the newest
-    // capture. S-2: the model is cached in the entry, so no
-    // consumer ever calls a native on a retained handle.
+    // capture. The card reads the sweep-local model above; the
+    // model is not stored — it was cached in the entry under
+    // the CR-03 pre-audit S-2 fix for the FLAGGED hint, the
+    // hint was removed in the 2026-10-19 presentation rework,
+    // and the dead cache was removed under G-12 (2026-10-28).
     if (capVeh) {
         ToolsBeep(true);
         const uint32_t model = uint32_t(ENTITY::GET_ENTITY_MODEL(capVeh));
@@ -858,7 +855,7 @@
             colourName = ToolsColourName(c1);
         }
         ToolsPostCaptureCard(model, colourName, capSpeed);
-        ToolsCaptureAdd(capVeh, model, now);
+        ToolsCaptureAdd(capVeh, now);
         ++g_toolsLog.overspeeds;
         const Vector3 capPos =
             ENTITY::GET_ENTITY_COORDS(capVeh, false);
```

Ten hunks (two in tools.h, eight in tools.cpp). Nothing else
in either file moved — the manifest (§5) and the ZIP's
extracted-tree comparison both confirm it.

## 3. Exhaustive post-change reference check

The investigation's census claim — *no reader of either field
existed* — is re-verified in reverse: after removal, nothing
references what is gone. Searches run over the full `src/`
tree, with hit counts:

| # | Search | Hits | Classification |
|---|---|---|---|
| S1 | `flagModel` (whole tree) | **1** | tools.h:67 — inside the G-12 history comment (§1, touch 1). **Code references: 0** (S2). |
| S2 | `flagModel` excluding comment lines | **0** | — |
| S3 | `flagModel` under `src/parked/` | **0** | — |
| S4 | `\bc\.model\b` (the capture loops' member variable) in tools.h/tools.cpp | **0** | — |
| S5 | `.model` (any member access) in tools.h/tools.cpp | **0** | The tools files contain no `.model` access of any struct after the removal. |
| S6 | `captures` lines mentioning `model` (whole tree) | **0** | No access through the array, by name, in any form. |
| S7 | Broad substring sweep `c.model` / `captures[…].model` (whole tree) | **11, all unrelated** | dls.cpp:1286 — a DLS cache entry's own `model` member (different struct, byte-identical file); ped_menus.cpp ×10 — `g_svc.model`, the service-tow state field (byte-identical file). Zero on a `ToolsCapture`. Listed so the sweep is fully accounted, not silently filtered. |
| S8 | `ToolsCaptureAdd` (whole tree) | **2** | The definition (tools.cpp:614, new arity `(Vehicle, int32_t)`) and exactly one call site (tools.cpp:858, two arguments). No header prototype existed before or exists now. |
| S9 | `ToolsCapture{` positional aggregate initialization | **0** | The mid-struct field removal shifts no initializer (§1). |
| S10 | `model` identifiers remaining in tools.cpp | enumerated | All legitimate and untouched: the sweep-local capture model (defined :850, passed to the card :857); `ToolsPostCaptureCard`'s parameter (:718, used :730); unrelated locals in the emergency check (:508) and ALPR (:958–959); comments. None is the removed field. |

The clean compile under `-Werror` on both builds (§4) is the
necessary mechanical condition; the table above is the grep
evidence asked for on top of it.

## 4. Build identity + manifest

- Incremental (`./build-inc.sh`): fingerprint audit 5/5,
  signature audit PASS; post-checks PASS; NRO `ee3366b3…`,
  929,792 B.
- Clean (`./build.sh`): fingerprint audit 5/5, signature audit
  PASS; post-checks PASS; NRO `ee3366b3…`, 929,792 B. **`cmp`
  of the two NROs: byte-identical.** ModuleId
  `8f2bc9079c18f93ffb0ec4a4743e02d553d6616d` on both.
- 48-file `src/` manifest, before → after (the before-manifest
  file hashes to `61586c37…` — the same value the G-12
  investigation recorded for the baseline tree; the manifest
  was re-verified stable after building and zipping). Exactly
  two lines differ:

  | File | Before (d120bd94 tree) | After (ee3366b3 tree) |
  |---|---|---|
  | `src/tools.h` | `58ab2f379b604cce02af41ee16ec20b147cca82453f4753aec5d6f46330819fd` | `97fefd7a795adabdb763f6ae56747a96096c1ddc019570bde30937b15dac6983` |
  | `src/tools.cpp` | `b606626e780319de4f89f9b41a35a2ac1aa8aae81b772fba5b37b0a452271b5a` | `57b856fec2c06894f3eb8480d26eed0b2e94fbf0015966dad6a74dd95405572b` |

  The other **46 files are byte-identical**, including
  `backup_pursuit.cpp` (the D-C janitor clause kept verbatim)
  and `selftest.cpp`/`selftest.h` (census basis unchanged).
  Post-edit manifest file SHA-256: `598b2bee…`.

## 5. Behaviour invariance — the census-backed claim

The investigation (§2) established by exhaustive search that
neither removed field had any reader: the table field's sole
"read" fed the mirror field, and the mirror field had no read
at all. Removing a store that no consumer reads changes no
observable behaviour — the claim is exactly as strong as that
census, and §3 re-verifies its premise in reverse on the
post-change tree. The surviving behaviours, spot-checked
line-by-line in the §2 diff:

- **Capture card:** the sweep-local `model` is fetched once
  (`GET_ENTITY_MODEL`, :850) and passed to
  `ToolsPostCaptureCard` (:857) before the Add call, exactly
  as before; the card's text path is untouched.
- **Add:** slot selection (first free, else oldest by `at`),
  the eviction blip removal, the blip stand, `at`/`until`
  assignment and the mirror re-point are line-identical; only
  the dead store and the dead parameter left.
- **Prune / ClearFlag:** the zeroing blocks are otherwise
  identical, blip removal via `StopRemoveBlip` untouched, the
  mirror re-derivation calls in the same places.
- **Mirror:** `ToolsFlagMirrorNewest` still derives the whole
  live entry (veh/blip/until) and still runs at exactly the
  three table-mutation moments; the nomination
  (`ToolsFlaggedVehicle`) and the stop-link read only the
  surviving fields and are not in the diff.
- **D-C surface:** `BlipHandleIsLiveOther` in
  `backup_pursuit.cpp` — including its `flagBlip` clause — is
  byte-identical; `flagBlip` itself is a surviving field and
  its derivation is unchanged.

## 6. Census — no self-test added

No new test was added and none was proposed: his authorization
required separate approval for any test change, and none was
sought — the removal's guarantee is the §3 reference check plus
the §5 invariance argument, not a boot-time behaviour. Recount
with `.campaign/split/census.py`: **Check 9 / Check1 10 /
Check2 150 = 169**, composition identical to the baseline;
the `passed=8` boot headline basis is unchanged.
TASK_ARREST_PED recount: 0 in source, 0 in the candidate
binary's strings. Tests NRO restored (`82d2bda5…`).

## 7. Honesty statements + status

- **No hardware claim is needed or made.** The write-only
  claim is a static fact (investigation §8) and the removal's
  invariance rests on it; this candidate's hardware exposure
  is **nil beyond the cumulative stack's pending validation** —
  there is no G-12-specific hardware row. Nothing here is a
  runtime claim.
- Source-level status only: this candidate joins the accepted
  stack only on his source-review verdict. The accepted
  baseline remains **`d120bd94`**; FEATURES.md stays pinned
  to `71984a4b`.
- D-C and D-D stand as ruled: the janitor's `flagBlip` clause
  is kept as defensive duplication (`backup_pursuit.cpp`
  untouched), and the record's lifetime boundaries (no
  duty-boundary cleanup; prune-before-poll tick order) are
  accepted unchanged — neither was modified.
- **G-12 is the last numbered item of the G-series queue.**
  The custody-booking tracked defect and the G-14 register
  items were kept out of scope throughout.
