# ID CARD ICON FIX — REPORT

**Date:** 2026-11-01 · **Order:** StarkillerVv's GO, after his hardware
photo of a live traffic stop proved the ID card's `char_multiplayer`
icon renders as corrupted rainbow blocks on the Switch port while the
card's text and layout pass.
**Scope:** ONE file — `src/ped_menus.cpp`. The card's texture pair
swaps to the port-proven `CHAR_CALL911`; two comments in the same
block are corrected (one is the disclosed I-F2 rider from the ID
audit). Nothing else.

## Candidate

- SHA-256 `df1874da626d831364808d73ef98635e1381e3deae21c67163b195e42dfb05d7`
- Size 991,232 B — **⚠ SIZE COLLISION: identical size to `091c777a`
  (DLS on/off) and `369e7af9` (backup diagnostic). SHA-256 is the only
  distinguisher — verify the hash before copying to SD.**
- ModuleId `2ebc099dbe4e194f6979e3f4271f84709aa634f1`
- Stacked on `091c777a` (DLS on/off candidate). Baseline verified on
  disk before the edit: the tree's `src/` was byte-identical to the
  `lspdnx-src-091c777a.zip` snapshot, and both build dirs held
  `091c777a…`.

## The diff (complete — 3 hunks, all in src/ped_menus.cpp)

### Hunk 1 — the icon swap (the fix)

```diff
     HUD::END_TEXT_COMMAND_THEFEED_POST_MESSAGETEXT(
-        "char_multiplayer", "char_multiplayer", true, 0,
+        "CHAR_CALL911", "CHAR_CALL911", true, 0,
         "STATE ISSUED IDENTIFICATION", name);
```

Only the two texture strings change. Every other argument is exactly
as shipped (`true`, `0`, the title, the persona name) — the post
mechanics were source-verified arg-for-arg in the ID audit and the
text/layout PASSED on hardware; only the texture was broken.
`CHAR_CALL911` is the pair the dispatch offer card
(`callouts.cpp`, `CalloutPostCard`) and the Speed Radar post
(`tools.cpp`) pass to the same ender on this port.

### Hunk 2 — the design comment tells the truth about the swap

```diff
-// call), char_multiplayer in both texture slots (the
-// freemode silhouette — FIRST USE on this port; his
-// screenshot verdict settles the icon), IsImportant true,
-// icon 0, the persona's name as subtitle AND as the blue
+// call), CHAR_CALL911 in both texture slots — swapped
+// 2026-11-01 from the original char_multiplayer (the
+// freemode silhouette, first use on this port) after his
+// hardware photo showed that texture rendering as
+// corrupted blocks on this port, while the card's text
+// and layout passed; CHAR_CALL911 is the pair the
+// dispatch card (callouts.cpp) and the Speed Radar post
+// (tools.cpp) already render with on this port.
+// IsImportant true, icon 0, the persona's name as
+// subtitle AND as the blue
```

### Hunk 3 — DISCLOSED RIDER: the stale I-F2 comment

The ID audit (I-F2, MINOR, retained open) recorded that this block's
comment still cited the reverted `CalloutCardBgReady` — the dispatch
card background probe removed by the `124924b6` revert. The audit's
disposition was "documentation correction ELIGIBLE, rides the next
ped_menus.cpp touch". This is that touch; the comment now names the
card's actual probe:

```diff
-// file-local lazy availability check — the CalloutCardBgReady
-// pattern (callouts.cpp), itself the ThefeedRemoveReady
-// pattern (core.cpp). Without the ender there is NO post at
+// file-local lazy availability check (IdCardEnderReady,
+// below) — the ThefeedRemoveReady pattern (core.cpp).
+// Without the ender there is NO post at
```

Comment text only; no code path is touched by hunks 2–3.

## Gates

| Gate | Result |
|---|---|
| Incremental build (`build-inc.sh`) | Recompiled exactly 1 unit (`ped_menus.cpp`), relinked; fingerprint audit **5/5**, signature audit **PASS**, post-checks **PASS** |
| Clean build (`build.sh`) | Fingerprint **5/5**, signature **PASS**, post-checks **PASS** |
| Incremental vs clean | **Byte-identical** (`cmp` direct, both `df1874da…`) |
| 48-file manifest vs `091c777a` snapshot | Exactly ONE file differs: `src/ped_menus.cpp`; `tools/` and the build scripts byte-identical |
| Self-test census | **181 UNCHANGED** (Check 9 / Check1 10 / Check2 162); no new checks; boot headline passed=8 expected |
| Tests NRO | `82d2bda5…` preserved (`.campaign/lspdnx-drawsoff-cr03.nro`) |
| `TASK_ARREST_PED` census | 0 in source, 0 in the binary |
| Binary strings | `CHAR_CALL911` present, `STATE ISSUED IDENTIFICATION` present, `char_multiplayer` absent from the binary (the word survives only in the hunk-2 history comment) |

## Deliverables

- NRO: `~/workspace/lspdnx-df1874da.nro` (hash verified on disk)
- Source ZIP: `~/workspace/lspdnx-src-df1874da.zip` — SHA-256
  `eabc0ab756f5033efd80420beeba6c87b1719ad3f3e5b0fb837f4ae2a4d8580a`,
  66 entries, integrity PASS, `src/`+`tools/` inside == tree
- This report: `docs/IDCARD-ICON-FIX-REPORT.md` (+ workspace-root copy)

## Hardware row (simple words)

Request ID at a traffic stop like before: the card pops up with the
same name, licence line and layout — but the picture on the left is
now the blue 911 icon instead of the broken rainbow blocks. Nothing
else about the card, the stop, or the game changes. If the 911 icon
also fails to draw on the port, the card still posts its text exactly
as it did in the photo — only the picture slot is in question.

**Status: delivered for StarkillerVv's source review. Hardware NOT
TESTED. Joins no stack on delivery.**
