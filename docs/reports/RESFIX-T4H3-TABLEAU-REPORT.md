# RESFIX-T4H3 — Hostage beat 0: the tableau plays a full loop pass

**Programme:** LSPDNX resolution-fix programme, Tier-4 rank 7 (T4-H3).
**Base:** `306c0ff221fe26b5a84053bd42e3cd50bb4d0a680efe0a3213289c927021f78f`
(RESFIX-T4H5).
**Candidate:** `e447b091df1e5ee352ead97eb54168d85cd46c7b23d495fb982baac56c3e4a30`
· 1,261,568 B · ModuleId `547d27a56d1c81cd03049abe9d4db3b43050e41b`.
**Source ZIP:** `lspdnx-src-e447b091.zip`, SHA-256
`9cb55720e72f358aa793394eb3709570de108fe2e99fe814457673afb5e77083`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,261,568 B
> is now an **eighteen-way** collision (every candidate since F-10).
> The hash is the only identity.

## Delta vs the `306c0ff2` ZIP — exactly 1 file

- `src/callouts.cpp` — beat-0 data in `kChoreoBeatsHostage` only.

## The fix (Tier-4 spec T4-H3)

Beat 0's primary run advanced at sync phase ≥ **0.05** of a looped
scene — seconds into the first pass — so the posture the officer
actually approached for most of the scene was beat 1 (taker aiming
at the officer), not the synchronized held-hostage tableau the
sheet advertises; the twin advanced on a flat 3 s. Data changes,
all spec'd:

- Primary scene row: phase threshold `0.05` → **`0.98`** — the
  threshold beat 3's own release action already uses, so the
  tableau plays one full loop pass before the sheet moves on.
- Twin scene row: time advance `3,000` → **`10,000`**.
- Beat-0 timeout `6,000` → **`12,000`** in both runs — applied to
  **every** beat-0 row, because the sheet invariant (asserted row
  by row in the choreo self-test) requires issuance rows to repeat
  the beat's timeout; the scene row's timeout is the one that
  governs, and 12,000 keeps the Skip from cutting the tableau
  before the advance can fire. 12,000 is inside the [1000, 60000]
  invariant.

Residual, the spec's own: the `missprologueig_1` loop-pass length
is not readable from source — if a pass runs longer than 12 s on
hardware, the timeout still skips early; that is data tuning on
the same two numbers, not new machinery.

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `e447b091…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held**.
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Accept **Hostage Situation** and approach: the held-hostage
   tableau (taker holding her in the synced loop) should now hold
   for a full loop pass — visibly longer than the old few seconds
   — before the taker turns his gun on you at beat 1. Note how
   long the tableau actually lasts; if it still cuts early, the
   loop pass is longer than 12 s and the timeout number is the
   one to tune.
