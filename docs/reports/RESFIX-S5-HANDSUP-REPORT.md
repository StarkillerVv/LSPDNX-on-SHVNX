# RESFIX-S5 — Final-beat hands-up: −1, not a 60 s race

**Programme:** LSPDNX resolution-fix programme, Tier-4 rank 9
(S-5 = T4-H4 + T4-D2, the family data pass).
**Base:** `e8e3c23caec46c9cd1d0567d02053cfb52cd905aafc67c4ab5f57279ae14bb81`
(RESFIX-S3).
**Candidate:** `aad6b2833c9c97ac11dfa13d1556d8fa4e73df5586195a0b24be032bad87ee62`
· 1,261,568 B · ModuleId `c9db8694a70d5013e5d8d3cff7548e68c2b46338`.
**Source ZIP:** `lspdnx-src-aad6b283.zip`, SHA-256
`3b983ace38bf50e3bfd4bf29e428da443802919d324e5505446837b1ed0a2ad0`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,261,568 B
> is now a **twenty-way** collision (every candidate since F-10).
> The hash is the only identity.

## Delta vs the `e8e3c23c` ZIP — exactly 1 file

- `src/callouts.cpp` — four data fields across the two sheets.

## The fix (Tier-4 specs T4-H4 + T4-D2, stated once as S-5)

Every final-beat `kGenHandsUp` row carried a 60,000 ms duration —
co-terminous with its own beat's 60,000 ms timeout, so the claim
and the expiry raced on the same clock (if the beat timed out, the
degrade cleared the posture anyway). The wrong idiom: both sheets'
own tables already ship **−1** (indefinite) hands-ups (Hostage
beat-0 twin), `TASK_HANDS_UP` accepts −1 through the same generic,
and the readable PC pack's counted surrender idiom is −1 in 9 of 9
sites. Changed to **−1**:

- Hostage beat 4, slot 0 (the taker) — T4-H4.
- Hostage beat 4, slot 2 (the accomplice row T4-H2 added at the
  taker's then-current 60,000 — the pass covers every final-beat
  row, as flagged in the T4-H2 report).
- Drug beat 3, slots 0 and 1 (dealer and buyer) — T4-D2.

The posture now ends with the claim (the final beat's
custody-claim advance) or the degrade's task clear — never with a
timer. **Explicitly not part of the pass**, per spec: Hostage
beat-3 twin's 3,000 ms hands-up, which is co-terminous with its own
3,000 ms advance and is not a defect standing alone.

Severity is honestly low (the spec's own words) — the hands-up
never stranded the player mid-beat; the value was simply the wrong
idiom on the sheet's most important beat.

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `aad6b283…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held**.
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Either Tier-4 callout, final beat: hands stay up indefinitely
   while you take your time — no 60 s posture drop racing the
   beat timeout; claim or degrade ends the posture.
