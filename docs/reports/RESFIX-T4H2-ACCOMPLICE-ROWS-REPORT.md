# RESFIX-T4H2 — Hostage Situation: the accomplice lives past beat 0

**Programme:** LSPDNX resolution-fix programme, Tier-4 rank 2 (T4-H2).
**Base:** `141cae53116d5e0cfe083b25ad74cab260bd72a5b5efcffd6037892c063f3456`
(RESFIX-T4D1).
**Candidate:** `b552efce8de7889092bee62107612432a2b968f40d36f6a1c68b4d8b87746c1c`
· 1,261,568 B · ModuleId `486aaaed543a2d51413ad850d2dc5f5a931856b0`.
**Source ZIP:** `lspdnx-src-b552efce.zip`, SHA-256
`87db50bb696d91081bb0f62c3254755024f4d7df2e56016b613feb3c2c27a8`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,261,568 B
> is now a **thirteen-way** collision (every candidate since F-10).
> The hash is the only identity.

## Delta vs the `141cae53` ZIP — exactly 1 file

- `src/callouts.cpp` — six rows added to `kChoreoBeatsHostage`, all
  through existing `ChoreoIssueRow` generics. No code, no natives.

## The fix (Tier-4 spec T4-H2)

Beats 1–4 had no slot-2 row in either run: the accomplice's only
task was beat 0's 60 s stand-still, and because `ChoreoEnterBeat`
never clears tasks he stood frozen at his spawn offset for the whole
sheet — an armed Robber beside a live hostage scene. Beat 2 likewise
gave the hostage no row, so her posture was whatever beat 1 left
running. Added, per spec:

- **Beat 1, slot 2 — `kGenAimAtPlayer`**: he covers the officer
  alongside the taker (the taker's own beat-1 generic).
- **Beat 2, slot 1 — her beat-1 `idle_loop_femalehostage` anim row
  repeated**, so the beat re-issues her held posture.
- **Beat 2, slot 2 — `kGenAimAtSlot` → slot 1**: while the taker
  negotiates, the accomplice holds the hostage.
- **Beat 3, slot 2 — `kGenFlee`, in both runs**: when the taker
  releases her / gives up, the accomplice runs. (Spec names the
  beat; both its runs are the release moment, so both carry the
  row. If he was retired earlier the row is skipped by issuance,
  as spec'd.) A fled accomplice is priced by machinery that
  already exists: > 300 m retires him, and after completion he is
  a Robber-role threat in the A2 sweep (fled → outcome 2).
- **Beat 4, slot 2 — `kGenHandsUp`, 60,000**: if he didn't run, the
  surrender spreads. Duration matches the taker's beat-4 row **as
  it stands**; the S-5 pass (later in this programme) moves every
  final-beat hands-up in both sheets to −1, this row included —
  noted here so the later change is expected, not a surprise.

Honest residue (the spec's own): `kGenFlee` rides `CalloutFleePed`,
probe-gated with no fallback — if the smart-flee probe is missing
he stands, the same degradation every flee in the tree has
(Batch-1 X-13), not a new one.

All rows repeat their beat's timeout and answers per the sheet
invariant the choreo self-test validates.

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `b552efce…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held**.
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Accept **Hostage Situation**: through beats 1–2 the accomplice
   is visibly part of the scene (covers you, then holds the
   hostage) instead of standing frozen at his spawn point; at the
   release beat he runs; if he somehow stays, beat 4 has his hands
   up with the taker's.
