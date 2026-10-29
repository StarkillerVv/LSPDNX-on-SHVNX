# Custody-Booking Fix Report — Truthfulness correction: the success surface is gated on `wrote` (2026-10-29)

**The custody-booking defect is corrected** under StarkillerVv's GO
of 2026-10-29 (investigation accepted; decisions D1–D7 ruled:
Option A ADOPTED, book-at-start REJECTED (D5), records-store
policy accepted unchanged (D6), census 169 with no new test
(D7)). The change is confined to one function —
`CustodyBookRecord` in `src/custody.cpp` — and does exactly what
Option A priced: `EV_BOOKED` and the `"<name> booked"` feed now
fire only when the booking's durable step landed (`wrote ==
true`); on failure the player sees exactly one line,
`"Booking not recorded."`; the charges prompt is preserved on
both branches; and the stations log entry gains an explicit
`wrote=` marker. No caller was modified, no disposition sequence
changed, `CustodyClearEntry` stays unconditional in its existing
position. Separately attributable candidate stacked on the
accepted baseline `ee3366b3`.

Candidate: **32b18a73**
Stack: … + G-11 (d120bd94) + G-12 (ee3366b3) + custody-booking =
**32b18a73**. **The accepted cumulative baseline REMAINS
`ee3366b3` until this candidate passes his source review**
(stack discipline). FEATURES.md NOT touched. G-14 remains HOLD.

- NRO: `lspdnx-32b18a73.nro`, 933,888 B, SHA-256
  `32b18a73af46a148ea19a74ea30dccc0856c8915d166df6756055b8634da6ae1`,
  ModuleId `82dbbf926b8cf83bda15e8acda24f629d0bcf001`
  (size + hash verified on disk at the delivery path after
  copying). The +4,096 B over the baseline's 929,792 B is one
  page: the added strings and branch code crossed a segment
  page-alignment boundary; both builds agree byte-for-byte, so
  the size is a property of the candidate, not a build variance.
- Source ZIP: `lspdnx-src-32b18a73.zip` (66 entries,
  integrity-tested, no errors), SHA-256
  `487f5bf772cbc46128bef23830025a8752f87ceb8a97f4e728bf54db0cb4e8ac`.
  Extracted in full: its `src/` tree hash-matches the working
  tree on all 48 files.
- Incremental build: fingerprint audit 5/5, signature audit
  PASS; recompiled exactly **1 unit** (`custody.cpp`);
  post-checks PASS. Clean `./build.sh`: same audits, post-checks
  PASS. **`cmp` of the two NROs: byte-identical**, same
  ModuleId on both.
- Census: **169, unchanged** (Check 9 / Check1 10 / Check2 150,
  recounted with `.campaign/split/census.py`); `selftest.cpp` /
  `selftest.h` are byte-identical in the manifest (§4). No new
  test was added (D7 — none authorized, none proposed: the gate
  reads live store state inside a store-driven function and
  factors no pure seam, the justification the investigation's
  D7 recorded). TASK_ARREST_PED (ARR) recount: **0** in source,
  **0** in binary strings. Tests NRO restored (`82d2bda5…`).
- Touched files: exactly the one authorized —
  `src/custody.cpp`, and within it `CustodyBookRecord` only
  (three hunks, §2). The other 47 of the 48 src files are
  byte-identical (§4 manifest). The four callers (custody.cpp:
  1666, 1702, 2650, 2683 — bare calls, returns discarded) are
  not in the diff and needed no change: the truth now lives
  where the write lives.

---

## 1. What changed — the five items, as ruled

All line numbers are the post-change tree.

1. **`EV_BOOKED` gated (custody.cpp:836).** The single push
   site now reads `if (wrote) PushEvent(LxApi::EV_BOOKED,
   int32_t(seed), mode);` — same payload (seed, mode), same
   position relative to the write on the success path; on
   failure the journal records nothing. A four-line comment
   above the gate records the rule (the journal entry and the
   booked feed are gated on `wrote` — slot obtained + save
   invoked).
2. **Success feed gated (custody.cpp:852–857).** The
   `"<name> booked"` Notify fires only inside `if (wrote)`,
   its construction byte-identical to before.
3. **Failure feed (custody.cpp:858–860).** The `else` posts
   exactly one message, `Notify("Booking not recorded.")` —
   his D2 wording — in the position the booked line occupied
   (after the clear, as the primary feed line). Grep-verified:
   the string occurs exactly once in the tree, and no other
   failure text was added anywhere.
4. **Charges prompt preserved (custody.cpp:861–867).** The
   `if (!charges && seed != 0)` block is byte-identical and
   sits after the branch, so it posts on **both** branches
   under exactly its pre-existing condition — on failure it
   follows "Booking not recorded.", as it follows the booked
   line on success. Per D3 it remains what it always was:
   true, and the remediation path (filing charges from the
   computer ensures the record itself).
5. **Stations log marker (custody.cpp:848).** One LogCat term
   added between the arrests value and the charges term:
   `wrote ? " wrote=1" : " wrote=0"`. Before/after formats:
   - Before: `custody booked name=<name> mode=<guard|cells|transport> arrests=<n> charges=<0|1>`
   - After: `custody booked name=<name> mode=<guard|cells|transport> arrests=<n> wrote=<0|1> charges=<0|1>`

   All pre-existing fields and their order are preserved; the
   line was already truthful (it prints the actual `arrests=`
   value) and now carries the greppable status his D4 asked
   for.

**Byte-preserved, deliberately:** the silent early-return
guards (idx range, `kCustFree` — both return before any
surface); `CustodyEntryLink`; the name resolution; the
seed/slot/increment/save block that computes `wrote` (the
`RecFind` → `RecEnsure` → increment → `RecPersonsSave`
sequence is not in the diff); `CustodyHasCharge` and the
`charges` computation; `CustodyClearEntry(idx, false)` —
**unconditional, in its existing position** (after the log
block, before the feed pair), because the ped has been
placed/delivered by the choreography in every mode and
withholding the clear would strand a live custody entry
pointing at a disposed-of ped; `RecSyncLog()`; and the
`return wrote;` the callers discard.

## 2. The exact diff

Produced mechanically against the pre-edit file, whose SHA-256
matches the before-manifest value for `src/custody.cpp`
exactly (§4), so this diff is byte-exact against the baseline
tree, not a transcription. Three hunks, all inside
`CustodyBookRecord`:

```diff
--- a/src/custody.cpp
+++ b/src/custody.cpp
@@ -829,7 +829,11 @@
         }
     }
     const bool charges = CustodyHasCharge(seed);
-    PushEvent(LxApi::EV_BOOKED, int32_t(seed), mode);
+    // The journal entry and the "booked" feed below are gated
+    // on wrote (slot obtained + save invoked): a booking the
+    // record store refused is reported as not recorded, never
+    // as booked.
+    if (wrote) PushEvent(LxApi::EV_BOOKED, int32_t(seed), mode);
     {
         char line[128];
         int len = 0;
@@ -841,14 +845,19 @@
                                            : " mode=transport");
         LogCat(line, len, 128, " arrests=");
         LogNum(line, len, 128, arrests);
+        LogCat(line, len, 128, wrote ? " wrote=1" : " wrote=0");
         LogCat(line, len, 128, charges ? " charges=1" : " charges=0");
         StopLogCp(line);
     }
     CustodyClearEntry(idx, false);
-    StrBuf feed;
-    feed.Add(name.buf);
-    feed.Add(" booked");
-    Notify(feed.buf);
+    if (wrote) {
+        StrBuf feed;
+        feed.Add(name.buf);
+        feed.Add(" booked");
+        Notify(feed.buf);
+    } else {
+        Notify("Booking not recorded.");
+    }
     if (!charges && seed != 0) {
         StrBuf f2;
         f2.Add("No charges on file for ");
```

## 3. Both branches — source control-flow demonstration

`wrote` is fully determined before any surface fires: it is
set true at exactly one point (slot obtained, increment
applied or saturated, `RecPersonsSave()` invoked) and is
otherwise the initialized false. Every emission below the
write block reads that one boolean; there is no other path
from the write block to the surfaces (the two silent guards
return above it).

**Branch 1 — `wrote == true`** (seed ≠ 0, record found or
ensured): `EV_BOOKED(seed, mode)` is pushed (custody.cpp:836);
the stations line prints the true post-increment `arrests=`
with `wrote=1`; `CustodyClearEntry` runs; the feed posts
`"<name> booked"`; the charges prompt posts iff
`!charges && seed != 0` (seed ≠ 0 is given on this branch, so
the operative term is `!charges` — a prisoner with no charge
case is prompted, exactly as before); `RecSyncLog()` runs;
the function returns true. **This branch is the pre-fix
behaviour plus the `wrote=1` log term — nothing else moved.**

**Branch 2 — `wrote == false`** (seed ≠ 0, `RecFind` missed
and `RecEnsure` refused — the investigation §3 failure
predicate): the gated push is skipped — **no `EV_BOOKED`
reaches the journal ring or the persisted `evTotal`**; the
stations line prints `arrests=0` with `wrote=0`;
`CustodyClearEntry` **still runs, unconditionally** — the
entry retires and the handed-over prisoner's disposition is
identical to Branch 1, per the investigation §4 finding that
disposition precedes the write in every mode and cannot be
recovered at Book time; the feed posts exactly
`"Booking not recorded."` and no booked line; the charges
prompt posts iff `!charges && seed != 0` — on this branch it
follows the failure line, remains true (the prisoner does
have no charge case, if that is the state), and points at
the remediation path; `RecSyncLog()` runs; the function
returns false. The false surface of the pre-fix code — a
booked line and a journal event for a booking that did not
persist — no longer exists on this branch; the durable
store, the feed, and the journal now agree.

**Corner — `seed == 0`:** `wrote` is false by composition
(the write block is skipped wholesale; `arrests` stays 0,
`charges` is false by `CustodyHasCharge`'s own seed-0
guard). The gate's behaviour there: no `EV_BOOKED`; the
stations line prints `wrote=0`; the entry still clears; the
feed posts `"Booking not recorded."`; the charges prompt
does **not** post (its `seed != 0` term — unchanged). Per
investigation §3.4 this corner is unreachable through the
shipped flows (all three booking flows are Ready-gated, and
Ready requires a landed nonzero seed; the entry link is
monotonic), so the stated behaviour is the gate's defined
fallback, not an observed path.

**Corner — saturated success (`arrests == 255`):** the slot
is obtained, the increment is skipped at the cap, the save
is invoked, `wrote` is true. The gate is unaffected:
`EV_BOOKED` fires, the booked line posts, the log prints
`arrests=255 wrote=1`. A saturated record is a landed
booking whose count cannot move (investigation §1) — the
surface is true, and stays true.

**Claim strength (his caveat, applied throughout):**
`RecPersonsSave()` returns no status, so `wrote` proves the
slot was obtained and the save was **invoked** — not that
storage independently succeeded. The gate keys on slot
acquisition + save invocation; storage success is not
independently verifiable at this layer, and nothing in this
report claims otherwise. The failure sequence itself is
source-established (investigation §§2–3: tick-separated
windows, named interleaving writers, the eviction +
saturation conjunction) and **hardware-undemonstrated** — no
hardware failure was reproduced, and none is claimed.

## 4. Build identity + manifest

- Incremental (`./build-inc.sh`): fingerprint audit 5/5,
  signature audit PASS; recompiled exactly `custody.cpp`;
  post-checks PASS; NRO `32b18a73…`, 933,888 B.
- Clean (`./build.sh`): fingerprint audit 5/5, signature
  audit PASS; post-checks PASS; NRO `32b18a73…`, 933,888 B.
  **`cmp` of the two NROs: byte-identical.** ModuleId
  `82dbbf926b8cf83bda15e8acda24f629d0bcf001` on both.
- 48-file `src/` manifest, before → after (re-verified
  stable after building and zipping). Exactly one line
  differs:

  | File | Before (ee3366b3 tree) | After (32b18a73 tree) |
  |---|---|---|
  | `src/custody.cpp` | `9dd2768665165c100c2a4986ef714f8d48b6618d2f6bf597f6956f52572ce2c4` | `71ac73614a2b33a68812d4d4eb0da746cff6d8f168a956e102dd576e5c641292` |

  The other **47 files are byte-identical**, including
  `records_computelink.cpp` (no records-layer change, D6)
  and `selftest.cpp`/`selftest.h` (census basis unchanged,
  D7).

## 5. Honesty statements + hardware acceptance (pending)

- **No hardware failure was reproduced** — see §3's claim
  statement. The correction's guarantee is a control-flow
  fact about the shipped function: the two success emissions
  are dominated by the `wrote` test, and the failure branch's
  surface is exactly the one ruled line plus the preserved
  prompt.
- **Hardware acceptance for this candidate:** no
  candidate-specific row beyond the cumulative stack's
  pending validation. The **success branch is exercised by
  every ordinary booking** on the weekend sheet's custody
  rows (guard hand-over, cells, transport delivery — booked
  line, journal event, log with `wrote=1`). The **failure
  branch** requires the investigation §3.3 conjunction (the
  subject's cold record evicted inside the window and all 40
  person records pending-holding at the Book instant) and is
  recorded here in advance as **expected untested /
  NOT FORCED** on the sheet — never to be scored as passed
  without staging it.
- Source-level status only: this candidate joins the
  accepted stack only on his source-review verdict. The
  accepted baseline remains **`ee3366b3`**; FEATURES.md
  stays pinned to `71984a4b`. D5 and D6 stand as ruled (no
  early booking; records-store policy — Ready's early create
  and the ensure leg's eviction semantics — untouched); the
  G-14 minors inventory remains on **HOLD**, unstarted.
