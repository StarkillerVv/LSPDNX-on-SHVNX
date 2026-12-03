# RESFIX-T4H1-S1 — The corpse flee-abort: sheet says degrade, machine enforces it

**Programme:** LSPDNX resolution-fix programme, Tier-4 rank 5
(T4-H1 + S-1, built together per the ranked list).
**Base:** `526fd9cb73a2511fb7e4d3e6002b1c29442aa278eb6c00176e08361ca7498b8c`
(RESFIX-T4D3).
**Candidate:** `dbedbf3473d670c9b0275748f204a8b96ea4a94995588f2ebbde601ce9628dd7`
· 1,261,568 B · ModuleId `12bceaee6b9e9b363e273837743af953cee981ae`.
**Source ZIP:** `lspdnx-src-dbedbf34.zip`, SHA-256
`436f4fdb335c88ff12715d2692c5e0e85c0aac63bb8f9344161a3ac126dd39d4`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,261,568 B
> is now a **sixteen-way** collision (every candidate since F-10).
> The hash is the only identity.

## Delta vs the `526fd9cb` ZIP — exactly 1 file

- `src/callouts.cpp` — beat-3 sheet data, the `ChoreoAbortRun`
  flee case, the `CalloutFleePed` guard.

## The fix (Tier-4 specs T4-H1 + S-1, both layers as spec'd)

`onAbort` runs only when the principal is dead. Beat 3's answer was
`kAbortFlee` — which called `CalloutFleePed` on the taker's corpse;
the task cannot run on a dead ped, the call "succeeded" vacuously,
the slot retired, and **the release beat played out around the
body**, the sheet still able to "complete".

- **T4-H1 (data, the primary fix):** beat 3's `onAbort` →
  `kAbortDegrade` on all six rows that carried Flee — the scene
  rows of both runs (the answer that governs) and the slot rows
  for table hygiene, including the two flee rows T4-H2 added. The
  twin slot-1 row keeps its `kAbortFree` (a different field, not
  the identical one). When the taker dies mid-release the sheet
  now degrades to A2 stage 1: tasks clear on all unreleased
  actors (the hostage is freed in effect) and the threat sweep
  owns the ending — `kAbortDegrade` is the onAbort of every other
  Hostage beat.
- **S-1 layer 1 (the machine guard):** in `ChoreoAbortRun`'s
  `kAbortFlee` case, a dead or gone target can no longer "flee" —
  the case falls through to `ChoreoDegrade` and returns true, so
  a principal-death abort always resolves the sheet instead of
  animating a corpse's beat. No future sheet can author the same
  inert answer. (The guard also covers the timeout path, which
  routes flee answers through the same function.)
- **S-1 hygiene:** `CalloutFleePed` itself now refuses a dead or
  gone handle — safe for every caller, since fleeing a corpse is
  never intended anywhere in the tree. As the spec states, this
  alone would not have fixed the beat (it changes "task issued to
  a corpse" into "nothing issued"); it is hygiene under layer 1,
  not a substitute for it.

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `dbedbf34…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held**.
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. **Hostage Situation**: kill the taker during beat 3 (the
   release). The sheet must degrade on the spot (`choreo degrade
   sheet=… beat=3` in stations.txt) into the A2 scene — the
   release must NOT play out around his body, and the hostage
   comes free with tasks cleared.
