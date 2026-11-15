# A6 scene blip face 49 → 58 — build report (2026-11-14)

**Candidate:** `c510560a4e051c304e9ea4c99171d86ee7b774436b3d6aea3bb82ca8bf2d3e08`
**Size:** 1,167,360 B · **ModuleId:** `50ae8fa2e1f1d14700a2bb43322523abc4ec6251`
**Base:** `a318a62be2c1d5d709606898588ccbd2eb0933f061143bb16162aff4af8073bb`
(duty-car blip 56 build), clean-reproduced byte-for-byte before editing.
**Badge:** v0.9.4.

> ⚠ **SIZE COLLISION — verify by hash.** 1,167,360 B is the same size as
> the base `a318a62b` AND the A/B box build `0209ead8`. The SHA-256 above
> is the only distinguisher; check it before copying to SD.

## Why

Investigation `CALLOUT-BLIP-INVESTIGATION-2026-11-14.md` (his session of
2026-11-14 ~15:17): the A6 archetype's scene blip wore sprite 49
(RADAR_TRACE_CRIM_ARREST). The blip lived — the orange route drew to it,
colour 51 rendered — but sprite 49's artwork is not in the port's HUD
dictionary, so the icon never showed. One mark explained both of his
reports: orange-route callouts with the path but no blip, and Stolen
Commercial Vehicle (an A6 skin whose only mark is the scene blip)
"never appeared on the map". His pick for the replacement face
(2026-11-14 15:24): **58, the wanted star**.

## What changed (exactly 2 files)

**`src/callouts.cpp` — two seams:**

1. `CalloutArchBlip`, A6 row: sprite **49 → 58**. Colour 51 (orange)
   unchanged; the row's steady disposition unchanged — the scene blip
   does not flash (the pursuit primary's flashing 58 is a different
   blip and is untouched). The swap is commented in place with the
   reason and the date.
2. `CalloutBlipKeep` keeper hardening (the investigation's fix shape
   2): once per scene, when the scene blip is alive, the keeper reads
   its sprite back through the existing `BlipVerifySprite` seam
   (pullover.cpp), resolving the expected sprite from the same
   `CalloutArchBlip` table creation uses. The log line keeps the
   family voice: `blip sprite <id> ok` / `blip sprite <id> MISMATCH
   read=<n>`. Composition with the seam, stated plainly: the seam
   keeps its per-session first-use rule — an id already proven this
   session stands down — so what the keeper adds is the guarantee
   that the readback runs against the settled, live scene blip
   during the scene itself (creation's readback runs in the set's
   own frame, and only if the set's probe path ran), beside the
   scene's own log lines instead of wherever the id was first
   applied. A future non-sticking scene sprite now names itself on
   its first callout.

**`src/callouts.h` — one field:** `CalloutScene::blipProven`, the
keeper's once-per-scene latch (plain field, no initializer; the
funnel's struct reset `CalloutScene{}` clears it with everything
else). Nothing else in either file moved — the manifest diff against
the base ZIP is exactly these two files, and the source diff is
exactly the hunks above.

## Gates

- Base `a318a62b` clean-built untouched, reproduced byte-for-byte
  before editing.
- Fingerprint audit 5/5 · signature audit PASS · post-checks PASS.
- Clean build == incremental build, byte-identical.
- Rebuild from the delivered source ZIP reproduces the delivered
  NRO byte-for-byte.
- Host suite: **162 passed, 0 failed** (unchanged — the suite covers
  the pure DLS decision functions; this build touches callouts only,
  so its proof is the hardware rows below, not the suite).
- Self-test census: **116** (Check 9 / Check1 10 / Check2 97), delta
  0 vs base — no Check call sites added or removed; boot headline
  `passed=8` untouched.

## Hardware rows

- (a) Accept an A6 callout — Stolen Commercial Vehicle, or any
  orange-route call (Suspicious * family, Warrant For Arrest, …):
  the **wanted-star blip is VISIBLE** at the end of the orange route,
  from accept, for the whole drive.
- (b) Stolen Commercial Vehicle specifically: the scene/star mark
  shows on the map from accept — the call that "never appeared"
  now appears. (If the game takes the blip mid-drive, the keeper
  still re-asserts it — now with a face that renders.)
