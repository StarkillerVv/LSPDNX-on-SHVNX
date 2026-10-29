# Dispatch card — dark-blue background (build report, 2026-10-29)

**StarkillerVv's order (main chat, 2026-10-29): the callout offer card's
background goes dark blue; everything else identical.** One call added,
one file touched, own candidate stacked on the Tier 4 Build 1 candidate.
This candidate does not join the accepted stack on delivery; FEATURES.md,
the weekend sheet and the frozen `9a992f69` are untouched.

---

## Candidate

- **NRO:** `lspdnx-04416291.nro` — **962,560 B**, SHA-256
  `044162914fce40c2630cac530ff6eb7b678627c00fee8ba2f849b6e10f52b334`,
  ModuleId `bb8afb7af372321ac14c02251ad8eb6061f7701a`.
- **Baseline:** Tier 4 Build 1 candidate `d80db97f…` (962,560 B),
  verified before editing — the on-disk `build/` and `build-inc/`
  artifacts both hashed to `d80db97f734d64ac478ea5a40dbfc5c7faa65ab5f36122ea822c29a5dce3ff98`
  and a no-change incremental run reported 0 units compiled, audits
  PASS, NRO up to date.
- **Source ZIP:** `lspdnx-src-04416291.zip` — 765,085 B, SHA-256
  `09681f93a345cd6af34bec7318dce2d80f70a03802558dcf3d3fbeb8c856616a`,
  66 entries (src/ + tools/ + build.sh + build-inc.sh + build-inc.py),
  integrity-tested; the changed file inside is byte-identical to disk.

**Same-size warning, as standard:** this candidate is again exactly
962,560 B, the same size as `d80db97f` — size and filename cannot tell
them apart. Verify the SHA-256 before copying to SD.

## The change — one call, one file

`src/callouts.cpp` is the only file changed (48-file manifest diff:
exactly this one file; new SHA `ab99fab8…`).

1. **Probe block** (callouts.cpp:568–592, directly after
   `ProbeCalloutNatives`): a file-local lazy probe mirroring
   `ThefeedRemoveReady()` in core.cpp — the tree's standing pattern
   for the feed family. `kHashThefeedSetBgColor =
   0xa5d2a61128a52beeULL`, `g_cardBgProbed` / `g_cardBgOk`,
   `CalloutCardBgReady()` latching `nativeIsAvailable(hash)` on
   first use. Kept file-local (no header change, no fan-out)
   because `CalloutPostCard` is the family's only consumer.
   Beside it, the colour as a named constant:
   `kCardBgColour = 63` — **63 = HUD_COLOUR_MENU_BLUE_EXTRA_DARK**
   (the value passed is the eHUD_COLOURS table index; Scaleform
   resolves it at render).
2. **The call** (callouts.cpp:647–654, inside `CalloutPostCard`,
   immediately **before** the `if (g_co.hasMsgText)` branch,
   before `BEGIN_TEXT_COMMAND_THEFEED_POST`):

```cpp
    if (CalloutCardBgReady())
        HUD::THEFEED_SET_BACKGROUND_COLOR_FOR_NEXT_POST(
            kCardBgColour);
```

Nothing else in the function — or anywhere else — changed. No other
feed post in the mod gains a colour call.

**Which card forms receive the background — stated plainly:**
`CalloutPostCard` posts **all three** of its modes through the one
shared branch the verdict's placement targets, so the blue lands on
**the offer card (mode 0) and both Code 4 conclusion cards (mode 1
clear, mode 2 false alarm)**, in **both** post forms — the
MESSAGETEXT card and, if the messagetext native were ever
unavailable, the flattened `Notify()` ticker fallback. That is the
semantics verdict's placement followed as written (before the shared
branch, not inside the mode-0 arm); the function was not
restructured to narrow it. Icon, title, subtitle, body lines, text
colours, the token keybind line, lifetime and stacking are untouched
by construction.

## Semantics in one line

Index **63 / HUD_COLOUR_MENU_BLUE_EXTRA_DARK**; the setter parks the
index on `CGameStream` and the next post's `AllocPost` →
`SetPostChangeBgColor` consumes it — **one-shot**, cleared at
consumption, nothing allocated by the setter — per
`DISPATCH-CARD-SEMANTICS.md` (the desk pass that preceded this
build; SDK wrapper at natives.h:5637, hash `0xa5d2a61128a52bee`,
SECURE-registered in 2699). Because set and post are straight-line
inside one `CalloutPostCard` invocation, no other LSPDNX post can
intervene and take the colour. `THEFEED_FREEZE_NEXT_POST` is **not**
in this build.

## Gates

- **Incremental `./build-inc.sh`:** fingerprint audit **5/5**,
  signature audit **PASS**, post-checks **PASS**; **exactly 1 unit
  recompiled (callouts.cpp)**, relink yes.
- **Clean `./build.sh`:** same audits PASS, post-checks PASS; NRO
  **byte-identical** to the incremental build (`cmp` clean).
- **Manifest:** 48-file `src/` SHA-256 manifest before/after —
  exactly one file differs: `src/callouts.cpp`.
- **Self-test census:** **172, unchanged** (Check 9 / Check1 10 /
  Check2 153, recounted with `.campaign/split/census.py`); boot
  headline **passed=8** expected, as standing. No counted check was
  added for this change — there is no pure seam a boot check could
  exercise (the effect is a render-time Scaleform parameter), so
  none was invented.
- **`TASK_ARREST_PED` census: 0** occurrences in `src/`.
- **Binary sanity:** in the compiled callouts object, the probe
  site materializes the full hash `0xa5d2a61128a52bee` into the
  `nativeIsAvailable` call, and the post site materializes the same
  hash followed by `mov w1, #0x3f` — the literal **63** riding as
  the invoke's colour argument. `"v0.9.1"` present in the NRO,
  `"v0.1 Preview"` absent, `CHAR_CALL911` present.
- **Tests NRO** backed up before the clean build, restored after,
  verified `82d2bda5…`.
- **Frozen/prior artifacts verified intact on disk:** `9a992f69`,
  `2a8411bb`, `e1fa2c6a`, `47f55301`, `d80db97f`.

## The named change, in simple words

**The dispatch card's background goes dark blue; everything else
identical.**

## Hardware row (one)

Turn **Dispatch Available ON**, wait for a natural callout offer,
and screenshot the card: the background is dark blue, and the 911
icon, the DISPATCH title, the dept line, the blue Call line, the
yellow zone line and the A/B keybind glyphs look exactly as before.
(The Code 4 card at a callout's end carries the same blue — same
one screenshot pass can catch it, but the offer card is the row.)

**Follow-up note, not part of this candidate:** if index 63 reads
too near-black on the Switch screen, the runner-up is index **11
(`HUD_COLOUR_BLUEDARK`)** — a later one-line change to
`kCardBgColour`, only on StarkillerVv's word after he sees 63.
