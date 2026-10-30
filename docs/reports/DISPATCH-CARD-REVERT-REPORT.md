# Dispatch card revert — report (2026-10-30)

**Named change, in simple words: the dispatch card background is back to
the game's original. Nothing else changed.**

StarkillerVv's change order (main chat, 2026-10-30): the dark-blue
dispatch-card background built as candidate `04416291` does NOT ship —
the card goes back to the game's original background ahead of the
weekend look.

## Candidate

- **NRO:** `lspdnx-124924b6.nro` — SHA-256
  `124924b6c18cef8771e76841f9f409f2da8db125b09f9d077fe0bff0f85a1bc4`,
  974,848 B, ModuleId `b898261e2a2122a99645003c30b7a0d5fda1f8df`.
  ⚠️ Same byte size as the baseline `e968aaca` — verify SHA-256 before
  copying to SD; size cannot tell them apart.
- **Stacked on:** the DoorLock fixes candidate `e968aaca…` (974,848 B),
  verified as the tree's build output in both build dirs before editing.
- **Source ZIP:** `lspdnx-src-124924b6.zip` — SHA-256
  `96911c2a1d9f8e603791e0a8d4c20c5301e6a619c141b0d96f2ce6ec378c8cd4`,
  66 entries, integrity-tested.

## The removal (src/callouts.cpp only — 34 lines out, 0 in)

Two hunks, exactly the dispatch-card build's two additions:

1. **The file-local probe helper block** (was :568–593): the
   "Dispatch-card background" comment block,
   `kHashThefeedSetBgColor = 0xa5d2a61128a52bee`,
   `kCardBgColour = 63`, the `g_cardBgProbed` / `g_cardBgOk` latch, and
   `CalloutCardBgReady()`. A tree-wide grep before removal confirmed
   nothing outside `callouts.cpp` calls or shares any of it — the helper
   existed only for this call. (One bystander: a prose comment in
   `ped_menus.cpp` cites `CalloutCardBgReady` as the pattern the ID
   card's own probe mirrors. Comment text only, no machinery; left
   untouched — it is outside this build's one-file scope.)
2. **The call site** (was :647–654, immediately before the
   `if (g_co.hasMsgText)` branch in `CalloutPostCard`): the
   "Dark-blue background for this card only" comment and the
   probe-gated `HUD::THEFEED_SET_BACKGROUND_COLOR_FOR_NEXT_POST(
   kCardBgColour)` call.

Nothing else in the function moved: modes 0/1/2, the CHAR_CALL911 icon,
DISPATCH title, dept subtitle, body lines, text colours, the token
keybind line, the `hasMsgText` branch and the flattened `Notify()`
ticker fallback are all exactly as before. The offer card and both
Code 4 cards post with the game's default `HUD_COLOUR_INGAME_BG`
background again.

## Proof of exact revert

- After the edit, `src/callouts.cpp` is **byte-identical** to the
  `callouts.cpp` of the Tier 4 Build 1 candidate (`d80db97f`) — the
  state before the dispatch-card scope. Verified by extracting
  `src/callouts.cpp` from `lspdnx-src-d80db97f.zip` and diffing:
  **diff empty**; both files SHA-256
  `7e96760b0bb60ef25937a16e2c3fed524af90298f4327f103dd9aadbba70cd16`.
- The same empty diff was re-verified from the copy of `callouts.cpp`
  inside this candidate's own source zip.
- 48-file manifest against the baseline: a recursive diff of the
  current `src/` tree against the `src/` tree inside
  `lspdnx-src-e968aaca.zip` shows **callouts.cpp alone changed**, and
  its difference is exactly the two removal hunks above — no other
  file moved, no extra hunk exists.
- `DISPATCH-CARD-SEMANTICS.md` and `DISPATCH-CARD-REPORT.md` are
  untouched: the lever (`THEFEED_SET_BACKGROUND_COLOR_FOR_NEXT_POST`,
  index 63 = `HUD_COLOUR_MENU_BLUE_EXTRA_DARK`, one-shot) is proven
  and documented — it is simply no longer called.

## Gates

- Incremental `./build-inc.sh`: fingerprint audit **5/5**, signature
  audit **PASS**, post-checks **PASS**; exactly **1 unit recompiled
  (callouts.cpp)**, relink only otherwise.
- Clean `./build.sh`: same audits PASS, post-checks PASS; the clean
  NRO is **byte-identical** to the incremental NRO (`cmp` clean).
- Self-test census **175, unchanged** (Check 9 / Check1 10 /
  Check2 156, recounted with `.campaign/split/census.py`);
  passed=8 headline stands by construction.
- `TASK_ARREST_PED` census **0**.
- Binary sanity: the native hash `0xa5d2a61128a52bee` occurs **0**
  times in the callouts object and 0 times in the full NRO;
  `"v0.9.2"` present; `"v0.1 Preview"` absent.
- Tests NRO restored and verified `82d2bda5…`.
- Frozen `9a992f69`, the weekend sheet, FEATURES.md, the repo clone
  and all delivered artifacts untouched.

## Release note

The **released v0.9.2 still contains the blue** — its line includes
candidate `04416291`. This candidate diverges from that release by
design, per StarkillerVv's change order; no release action was taken.

## Hardware row

One look: Dispatch Available ON, let a natural callout offer come in —
the card is on the game's original background again, with the icon,
title, lines and A/B glyphs exactly as they were before the blue.
