# Red-Square Blip Replacement — Report

**Candidate:** `af11d9a0`
**SHA-256:** `af11d9a0a79310c02e6d0d57fd11af67719d801f0358d6587690d0777dab5d7f`
**Size:** 1,224,704 B (same size as base `ee5d2430` — verify by SHA-256 before booting)
**ModuleId:** `c862efb5…`
**Base:** `ee5d2430` (A/B box lift), reproduced byte-for-byte before editing
**Date:** 2026-11-15

## What changed

StarkillerVv's pick (2026-11-15 11:57): sprite 1, the red dot, to replace the big
red square blip used for cars. Both sprite-54 sites changed; nothing else about
the marks changed — same colour (1 red), same steadiness, same scale (no scale
is set on either blip, so both run at the default 1.0).

| Site | File | Before | After |
|---|---|---|---|
| Fleeing callout car, pre-latch (`CalloutFleeBlipKeep`) | `src/callouts.cpp:6743` | sprite 54 `RADAR_TRACE_CRIM_PLAYER`, colour 1, steady | sprite **1** (proven dot), colour 1, steady |
| Pursuit secondary suspects (`PursuitSuspectBlipFace`) | `src/backup_pursuit.cpp:8082` | `primary ? 58 : 54` | `primary ? 58 : 1` |

The comments at both sites were updated to record the change (the 54 face was
the big red square he disliked). No other sprite-54 blip remains in the tree:
the only other `54` hits are the new "(was 54)" comments, and the unrelated
uses of 139 (stopped-car face, pullover.cpp) and 58 (wanted star, tools.cpp)
are untouched.

## What did NOT change

- Primary suspect's flashing 58 wanted star — untouched (flash still reserved
  for "act on this now").
- Duty-car 56 blip, A1/A8 sprite-1 scene dots and their colours, and every
  other blip — untouched.
- A/B box lift, 5-tone cycle, L3 hold, locker, welcome screen,
  heartbeat/watchdog instrumentation, v0.9.5 badge — untouched.

## Gates

- Base `ee5d2430` reproduced byte-for-byte first (SHA-256 match).
- Clean build: fingerprint audit 5/5, signature audit PASS, post-checks PASS.
- Incremental build byte-identical to clean (same SHA-256 `af11d9a0…`; 2 units
  recompiled: callouts.cpp, backup_pursuit.cpp).
- Self-test census **129 held** (no pins added or changed — no self-test pin
  references sprite 54).
- Host suite **182/0** (nothing removed or weakened).

## Hardware rows

1. Start a chase callout (e.g. Aggressive Driver / High Speed Pursuit) with a
   fleeing car: the moving car carries a **small red dot**, not a big red
   square.
2. Run a pursuit with secondary suspects: the secondaries carry **red dots**;
   the primary still carries the **flashing wanted star**.
3. No other blip changes: duty-car mark, scene dots, station blips all as
   before.
