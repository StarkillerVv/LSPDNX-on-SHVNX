# RESFIX-S4 — Sheet completion logs its line

**Programme:** LSPDNX resolution-fix programme, Tier-4 rank 10
(S-4 — the ranked list's last entry; the programme is complete
with this candidate).
**Base:** `aad6b2833c9c97ac11dfa13d1556d8fa4e73df5586195a0b24be032bad87ee62`
(RESFIX-S5).
**Candidate:** `ae0a584b60bdaa379e8bc45a2e45713ea951359f91d621059fbe2354069c0e79`
· 1,261,568 B · ModuleId `13bc46e35301886645a3c12f74e6bd00df43ddfa`.
**Source ZIP:** `lspdnx-src-ae0a584b.zip`, SHA-256
`38206b7049c1d2a9443de134c20596d1e63a2f9bf86b9c7aba9d1d493b6d99cc`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,261,568 B
> is now a **twenty-one-way** collision (every candidate since
> F-10). The hash is the only identity.

## Delta vs the `aad6b283` ZIP — exactly 1 file

- `src/callouts.cpp` — one log call at each of the two completion
  sites in `CalloutChoreoTick500`.

## The fix (Tier-4 spec S-4)

A sheet that completed handed over via `ChoreoDegrade(now, false)`
— the `false` suppressing the log line by design — so a
*successful* Hostage or Drug Transaction left **no** `choreo` line
in stations.txt at all: beats and fallbacks logged, the ending
didn't, and a session log could not distinguish "sheet completed"
from "sheet vanished". Both silent completion sites now write the
existing helper's line first:

```cpp
ChoreoLogLine("complete", sh, s.beatIdx);
```

— at the advance-fired-on-the-last-beat site, and at the
timeout-skip-past-the-last-beat site (the spec's two named sites;
`ChoreoLogLine`'s kinds are now beat / fallback / degrade /
complete). One deliberate scope note: a third silent-degrade site
exists in the timeout switch's flee/free fall-through (the beat
timed out on a flee/free answer with no next beat). It is **not**
a completion — the sheet ran out of beats on a timeout answer —
and the spec names two sites, so it stays silent rather than
logging a "complete" that didn't happen.

Pairs with Build 1's end-reason instrumentation; neither replaces
the other. It is also what lets future session logs prove the
other nine Tier-4 fixes landed.

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `ae0a584b…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held**.
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Complete either Tier-4 callout normally: stations.txt now
   carries a `choreo complete sheet=… beat=…` line at the
   hand-over, where before there was silence.
