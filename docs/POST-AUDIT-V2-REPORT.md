# POST-AUDIT V2 — the dc2eb6f0 delta, implemented properly on the current line

**Order (StarkillerVv, main chat 2026-10-30):** the post-audit v2 delta previously
existed only as the unreviewed uploaded-source build `dc2eb6f0`. Implement it
properly — own candidate, full audit discipline, source-reviewable — stacked on
the current tip. Scope = exactly the v2 delta, nothing more.

**Candidate:** SHA-256 `d4b65bd158c102a2e3c55817a827ab61959bfecd7698083f6c0100288a3b4b9a`,
**978,944 B**, ModuleId `67f5bb1374c7b0a5b75dc9e1d321796ad4f9b3f3`.
**Baseline:** `4ce790ceb43395929f1230f077cdc7b5eb558c87c47727e431d1fae87eb6275e`
(978,944 B, the flee package) — verified in both `build/` and `build-inc/`
before any edit. Delivered as `~/workspace/lspdnx-d4b65bd1.nro` +
`~/workspace/lspdnx-src-d4b65bd1.zip` (788,055 B, SHA-256
`f4c8bcb067a7b4badce0d9453c01fe83086d76ffd51d36e143ccc2433497c355`).

**⚠ SIZE COINCIDENCE — read before copying to SD:** this candidate is
978,944 B, *exactly the same size* as the `4ce790ce` baseline it stacks on.
Size and filename cannot tell them apart; verify the SHA-256
(`d4b65bd1…`) before booting. (`dc2eb6f0` was 937,984 B on the frozen tree —
a third distinct artifact at yet another size.)

---

## 1. The reference delta, reconstructed (not taken on trust)

Method: the uploaded v2 source
(`~/workspace/user/files/lspdnx-post-audit-v2-source_1_jj3a.zip`, SHA-256
`23b8a18b555a72907c168bf3c24a2e3c0db3ea97d5f06fc34dc3bb5df999050d`) and the
frozen source (`~/workspace/lspdnx-src-9a992f69.zip`) were extracted to
separate scratch trees and diffed recursively, all 62 files.

**Result: exactly 3 files differ** — `src/records_computelink.cpp`,
`src/core.h`, `src/backup_pursuit.cpp`. Everything else, including
`src/custody.cpp`, is byte-identical between the upload and frozen. The scope
premise holds. The delta is **4 hunks**, one class throughout: a persisted
integer word is narrowed to `int32_t` *before* its range check, so a high-bit
(corrupt) word reads as a negative and defeats or distorts the check — the
cast-before-check class P2 hardened elsewhere. Each hunk validates the raw
unsigned word first.

### Hunk R1 — `src/records_computelink.cpp`, frozen line 72 (`RecPersonsUnpack`, licence word `s[2]`)

```cpp
-        r.license = int32_t(s[2]) <= 5 ? int32_t(s[2]) : 3;
+        // Validate the raw persisted word before narrowing to signed.
+        // A high-bit value must not pass as a negative enum.
+        r.license = s[2] <= 5u ? int32_t(s[2]) : 3;
```

Defect in the frozen form: for `s[2] >= 0x80000000`, `int32_t(s[2])` is
negative, `<= 5` is true, and the negative value is stored as the licence
enum. The v2 form compares the raw word against `5u`; a high-bit word takes
the same fallback (3) as any out-of-range positive.

### Hunk R2 — `src/records_computelink.cpp`, frozen line 114 (`RecCasesUnpack`, case-state word `s[3]`)

```cpp
-        c.state = int32_t(s[3]) <= 5 ? int32_t(s[3]) : 0;
+        // Validate the raw persisted word before narrowing to signed.
+        // Reject high-bit/corrupt values rather than accepting negatives.
+        c.state = s[3] <= 5u ? int32_t(s[3]) : 0;
```

Same shape as R1: a high-bit word previously passed as a negative case state;
now it takes the out-of-range fallback (0).

### Hunk C1 — `src/core.h`, frozen lines 692–695 (`TmStore::Load`, one-based selectors `w[5]`, `w[6]`)

```cpp
-        const int32_t cat = int32_t(w[5]) - 1;
-        if (cat >= 0 && cat < kTmCatalogCount) g_tm.selCat = cat;
-        const int32_t chk = int32_t(w[6]) - 1;
-        if (chk >= 0 && chk < kDuiTemplateCount) g_tm.chkLayout = chk;
+        // Stored selectors are one-based; validate unsigned words before
+        // converting, so malformed high-bit values cannot wrap through.
+        if (w[5] >= 1u && w[5] <= uint32_t(kTmCatalogCount))
+            g_tm.selCat = int32_t(w[5] - 1u);
+        if (w[6] >= 1u && w[6] <= uint32_t(kDuiTemplateCount))
+            g_tm.chkLayout = int32_t(w[6] - 1u);
```

Defect in the frozen form: the subtraction happens on the narrowed value, so
validation depends on signed wrap behaviour (at `w = 0x80000000` the
`int32_t(w) - 1` step is signed-overflow UB). The v2 form validates the raw
one-based word in `[1, count]` and only then subtracts, in unsigned.

### Hunk B1 — `src/backup_pursuit.cpp`, frozen `BackupUnpack` (lines 110–115; function at 108)

```cpp
     if (n < 2) return false;
-    d.autoDispatch = int32_t(w[0]);
-    d.hardcore = int32_t(w[1]);
-    if (d.autoDispatch < 0 || d.autoDispatch > 1 ||
-        d.hardcore < 0 || d.hardcore > 1)
-        return false;
+    // Check raw persisted values before narrowing to signed integers.
+    if (w[0] > 1u || w[1] > 1u) return false;
+    d.autoDispatch = int32_t(w[0]);
+    d.hardcore = int32_t(w[1]);
```

The check moves onto the raw words, before any narrowing or any write into
the output struct.

---

## 2. Per-hunk verdicts on the current tip

Each hunk's target code **and its full diff context** (±3 lines) were
mechanically compared between the frozen tree and the tip before editing:
all four regions are byte-identical, at identical line numbers (72, 114,
692–695, and `BackupUnpack` at 108). The eight builds since frozen changed
these files elsewhere, but none of them touched any hunk's target lines.

| Hunk | File | Verdict |
|---|---|---|
| R1 | `src/records_computelink.cpp` | **APPLIED VERBATIM** |
| R2 | `src/records_computelink.cpp` | **APPLIED VERBATIM** |
| C1 | `src/core.h` | **APPLIED VERBATIM** |
| B1 | `src/backup_pursuit.cpp` | **APPLIED VERBATIM** |

**Totals: 4 hunks — 4 applied verbatim, 0 adapted, 0 already-safe/dropped,
0 target-gone.** After editing, each applied hunk was diffed against the v2
reference file: byte-identical at all four sites, comments included. No hunk
was skipped, merged, or approximated.

Post-edit locations in this tree: R1 at `records_computelink.cpp:72–74`
(code line 74), R2 at `:116–118` (code line 118, shifted +2 by R1's comment),
C1 at `core.h:692–697`, B1 at `backup_pursuit.cpp:110–113` (check at :111).

---

## 3. In-range behaviour is unchanged — the predicates

The delta is validation-only. For every word a well-formed save can contain,
the before and after predicates accept the same set and produce the same
value:

- **R1:** valid words are `s[2] ∈ [0,5]`. Before: `int32_t(s[2]) <= 5` true →
  `license = s[2]`. After: `s[2] <= 5u` true → `license = s[2]`. Words 6…5
  out-of-range positives took fallback 3 before and after. Only high-bit
  words change fate (previously stored as a negative enum; now fallback 3).
- **R2:** identical shape over `s[3] ∈ [0,5]`, fallback 0. Only high-bit
  words change fate.
- **C1:** stored selectors are one-based, `w ∈ [1, count]`. Before:
  `cat = w − 1 ∈ [0, count)` → `selCat = cat`. After: `1u <= w <= count` →
  `selCat = w − 1`. Same accepted set, same assigned value. `w = 0` was
  rejected before (cat = −1) and is rejected after; on rejection both forms
  leave `selCat`/`chkLayout` untouched. Only high-bit words change fate
  (previously dependent on signed wrap; now cleanly rejected).
- **B1:** the return value is identical for **every** input: `w[0], w[1] ∈
  {0,1}` → `true` both forms; any word `>= 2` or high-bit → `false` both
  forms (before: narrowed value `> 1` or `< 0`; after: raw word `> 1u`). On
  acceptance the written fields are identical. The one internal difference —
  on rejection the frozen form had already written narrowed garbage into
  `d`, the v2 form writes nothing — is unobservable: every caller gates on
  the return (`core.h` BackupStore::Load `if (BackupUnpack(w, 4, d))`, and
  the three self-test sites short-circuit on `!BackupUnpack(...)`).

No hunk's tip application changes any in-range behaviour; no stop point was
hit.

---

## 4. Files changed, gates, census

**Files changed: exactly 3 of the 48-file `src/` manifest** —
`src/records_computelink.cpp`, `src/core.h`, `src/backup_pursuit.cpp` —
the delta's own set, proven by before/after SHA-256 manifests of all 48
files. `src/custody.cpp` is untouched (the v2 delta contains no custody
change, and the separately prepared custody comment correction is **not**
folded in — it is not part of this order).

**Build gates (both runs):**
- Incremental `./build-inc.sh`: fingerprint audit **5/5**, signature audit
  **PASS**, post-checks **PASS**; **15 units recompiled** — the `core.h`
  fan-out (core.h is included across the tree) covering the two edited .cpp
  units within it.
- Clean `./build.sh`: same audits PASS; resulting NRO **byte-identical** to
  the incremental build (`cmp` clean).
- Self-test census: **179, unchanged** from the `4ce790ce` baseline
  (Check 9 / Check1 10 / Check2 160, recounted with
  `.campaign/split/census.py`). No counted check added, removed, or altered —
  the original P2 hardening carried no census change and neither does this;
  no self-test expectation was edited.
- `TASK_ARREST_PED` census: **0**.
- Tests NRO restored after the clean build and verified
  `82d2bda5…` (`build/tests/lspdnx-drawsoff-cr03.nro`).
- Prior artifacts verified intact after the build: frozen `9a992f69…`,
  baseline `4ce790ce…`, ID-card `b851d675…` NROs unchanged on disk.
- Source ZIP integrity-tested (`unzip -t` clean, 66 entries); the 3 changed
  files inside are byte-identical to the tree.

---

## 5. Observations — sibling sites NOT in the delta (named, not fixed)

Per the order, sites outside the delta's 4 hunks were not touched. For the
record:

- `src/core.cpp:282` — `d.loadoutIdx = int32_t(w[6]);` narrows a persisted
  word with no range predicate at the load site at all. Not a defeated check
  (there is no check), and not in the v2 delta; noted only.
- Plain counter narrowings with no predicate to defeat — backup stats
  (`backup_pursuit.cpp:5091–5094`), callout stats (`callouts.cpp:145–148`),
  the civilian snapshot (`core.cpp:214–226`), `suspMonths` / `timesStopped` /
  `fine` in the records unpackers. A corrupt word yields a corrupt counter,
  not a bypassed validation; outside this delta's class.
- Sites already safe by construction: the records `count` words
  (`records_computelink.cpp:60, 99`) narrow then clamp both ends; the case
  `kind`/`idx` (lines 106–107) derive from shift/mask-bounded values
  (≤ 0xFFFF, never negative) before their range checks; `TmStore`'s `w[4]`
  was already compared unsigned.
- Sites already in the v2 form (the P2 originals): `core.cpp:276–286`
  (agency / station / selAgency / snapshotState, unsigned-first
  comparisons) and `core.h:362–363`.

---

## 6. Closing note on dc2eb6f0

`dc2eb6f0` itself remains what it was: an unreviewed artifact built from an
uploaded source tree at the frozen state — it was never source-reviewed and
never stacked. **This candidate (`d4b65bd1…`) is the reviewed implementation
of its delta on the current line**: the delta was reconstructed from the two
source trees by diff, every hunk was verdict-checked against the tip's
current code, and the build ran under the full gate set above. Nothing from
the dc2eb6f0 binary was reused. The candidate does not join the accepted
stack on delivery; it awaits StarkillerVv's source review like every build
before it. The weekend acceptance gate is unaffected — it still runs on
frozen `9a992f69`, and FEATURES.md remains pinned to `71984a4b…`.
