# RESFIX-S3 — Choreo vanish: the Code 4 card posts

**Programme:** LSPDNX resolution-fix programme, Tier-4 rank 8 (S-3,
shared machinery).
**Base:** `e447b091df1e5ee352ead97eb54168d85cd46c7b23d495fb982baac56c3e4a30`
(RESFIX-T4H3).
**Candidate:** `e8e3c23caec46c9cd1d0567d02053cfb52cd905aafc67c4ab5f57279ae14bb81`
· 1,261,568 B · ModuleId `fdf30925eca477786d45f308e785fbe30b2be957`.
**Source ZIP:** `lspdnx-src-e8e3c23c.zip`, SHA-256
`8b8ebadb00a8379f0c604df3535634c24e98526da0525b85027ff049d0001f20`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,261,568 B
> is now a **nineteen-way** collision (every candidate since F-10).
> The hash is the only identity.

## Delta vs the `e447b091` ZIP — exactly 1 file

- `src/callouts.cpp` — one argument at the Director's vanish site.

## The fix (Tier-4 spec S-3)

A principal who got 300 m from the anchor ended the scene outcome
2 **with** the Code 4 card; a principal whose handle went invalid
ended it outcome 0 with **no** card. Same disappearance to the
player, opposite bookkeeping — one silently evaporated the
callout, the other reported it. The fix is the spec's one
argument:

```cpp
CalloutEndScene(0, true, kCoEndChoreoVanished);   // was: (0, false, …)
```

Outcome stays **0** on purpose: outcome 2 is the *fled* booking
and carries fled semantics the vanish — usually an engine cleanup
artifact, not a story event — has not earned. The card flag was
the only asymmetry the player sees, so the card flag is the whole
fix. The end line logs `reason=choreo-vanished` either way (Build
1's instrumentation).

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `e8e3c23c…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held**.
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Hard to stage deliberately (a vanish is an engine cleanup
   event): if a Tier-4 principal ever disappears mid-sheet, the
   Code 4 card now posts with `reason=choreo-vanished outcome 0`
   in stations.txt, instead of the callout silently evaporating.
