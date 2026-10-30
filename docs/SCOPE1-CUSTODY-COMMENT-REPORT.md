# Scope 1 — custody.cpp comment fold-in (comment-only)

**Authorization:** StarkillerVv, 2026-10-30, combined-audit (ID card Part I +
Part II sweep) dispositions, Item 1: T1–T5 approved as the record wording and
the prepared `custody.cpp` comment correction approved as the remedy for the
custody source pass's sixth note (docs/CUSTODY-SOURCE-PASS.md §6.2 note;
verified clean against the tip by the combined audit, IDCARD-AUDIT.md Item 1
§A6). Documentation/comment changes **only** — no custody gameplay changes.
Required outcome: the resulting NRO remains **byte-identical** to the
baseline; StarkillerVv's condition — preserve the original wording and
produce a text diff — is met by the hunk quotations below and the manifest
evidence.

**Baseline:** candidate `58fe44da`, SHA-256
`58fe44da9c8bad31a724496760df1c51bdf7ace906603676168f5ce69d10fdee`,
987,136 B, ModuleId `3556d13bd5474ed74de67549b5e1772c51a58277`. Baseline hash
verified on disk before the first edit (build/lspdnx.nro ==
~/workspace/lspdnx-58fe44da.nro).

**Result: BYTE-IDENTICAL.** Both the incremental and the clean build produce
SHA-256 `58fe44da…` (full hash above), `cmp`-identical to the baseline NRO.
There is therefore **no new candidate** for Scope 1: the accepted candidate
`58fe44da` stands unchanged, and no hardware row arises (nothing executable
changed).

## The edit — src/custody.cpp only, comment text only

One comment block: the "presentation owner (S3)" block above
`CustodyDetachGrab` (src/custody.cpp:390–405). Two sentence-level
replacements, exactly the prepared hunks; the block was reflowed at a
slightly wider wrap so its line count is **unchanged (16 lines → 16
lines)** and the file's total line count is unchanged. A unified diff of the
snapshot baseline against the edited file shows exactly this one hunk and
nothing else.

### Hunk 1 (block lines 392–393 area)

Before:

> SET_ENABLE_HANDCUFFS is a ragdoll-only flag (dev_ng
> commands_ped.sch:4144 — "whether hands should be cuffed when
> ragdolling"), so the old arrest never posed anyone

After:

> SET_ENABLE_HANDCUFFS is the game's own cuffed state — a
> persistent flag (the IsHandCuffed config flag, the same flag
> IS_PED_CUFFED reads) carrying the ragdoll wrist constraint and
> cuffed movement encumbrance — but it POSES no one, so the old
> arrest never posed anyone

### Hunk 2 (block line 398 area)

Before:

> (kept, for ragdoll correctness)

After:

> (kept — it is the game's own cuffed state, and it carries the
> encumbrance)

Both replacement sentences were verified verbatim (character-for-character)
in the edited file, and both superseded phrases ("ragdoll-only",
"ragdoll correctness") are absent from the block.

## Evidence

**Manifest (48 files under src/, recursive, before/after):** exactly one
file changed —

| File | Before | After |
| --- | --- | --- |
| src/custody.cpp | `aa8f89ea7d180597aa6df8062a58f5a706caceced0307a6792ccc852e22119c0` | `423937551510cc70086d2832d65105e183cfbd0a0b0f98ffa35cf984eac05bd3` |

The other 47 files are byte-identical. (The before-hash also matches the
custody.cpp inside `lspdnx-src-58fe44da.zip`, the baseline snapshot.)

**Builds:**

| Run | Recompiled | Fingerprint | Signature | Post-checks | NRO SHA-256 | vs baseline |
| --- | --- | --- | --- | --- | --- | --- |
| `./build-inc.sh` | 1 unit (custody.cpp) | 5/5 | PASS | PASS | `58fe44da…` (full: above) | `cmp` identical |
| `./build.sh` (clean) | full | 5/5 | PASS | PASS | `58fe44da…` (full: above) | `cmp` identical |

NRO size 987,136 B and ModuleId `3556d13bd5474ed74de67549b5e1772c51a58277`
on both runs — the comment-only → byte-identical build fact (standing since
the repo scrub proof) holds again.

**Census** (`.campaign/split/census.py`): **180, unchanged** —
Check 9 / Check1 10 / Check2 161. No check added, removed, or altered.

**Tests NRO:** build.sh wipes `build/`; `build/tests/lspdnx-drawsoff-cr03.nro`
was backed up before the builds and restored after — SHA-256
`82d2bda5f719d035e1f467a94ddb9ad44f3e7c35017d5b7621f0102a40e9dcf3`, as
required.

**Post-edit source snapshot:** `~/workspace/lspdnx-src-58fe44da-s1.zip`
(standard composition: src/ + tools/ + build.sh + build-inc.sh +
build-inc.py; 66 entries, integrity test PASS), SHA-256
`acc2dbbd8ac3fa7b4f595e56212cc821bb78c90ca80088269520c7d89eaeb416`.
The custody.cpp inside carries the new comment (its SHA-256 equals the
manifest-after hash, `42393755…`).

## Companion record application

The AGENTS.md record texts T1–T5 (the documentation half of Item 1) were
executed separately from this source edit; the preserved before/after text
diff is at `~/workspace/S1-AGENTS-TEXT-DIFF.txt`. This report covers only
the custody.cpp comment fold-in.

## Hardware

None. The shipped artifact is bit-for-bit the accepted `58fe44da`
candidate; there is nothing new to execute on the Switch.
