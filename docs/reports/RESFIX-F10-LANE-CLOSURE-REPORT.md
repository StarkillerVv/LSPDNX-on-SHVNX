# RESFIX-F10 — #44 Lane Closure: the timer is the crew's; the departure ends it

**Programme:** LSPDNX resolution-fix programme, F-10 (rank 10).
**Base:** `8eeaec5f6fd2dfc714631e2ee9e4ae14d5546c78a01533546411a4a37845aa33`
(RESFIX-F9).
**Candidate:** `57f60cee7348dbf307ee3e36e893867eecce3fcd3d19eeb59302f401a72dc1f8`
· 1,261,568 B · ModuleId `593695b7e8f317dc8e68c0d675c8a736556b1ac3`.
**Source ZIP:** `lspdnx-src-57f60cee.zip`, SHA-256
`be65a91ffdb5a993761dd3c8f17cbc157f18fc3f3863db6af88279e4ed9b86c2`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

Size note: 1,261,568 B is a **new size** — the nine-way 1,257,472 B
collision family is behind us (still verify by SHA-256 as always).

## Delta vs the `8eeaec5f` ZIP — exactly 1 file

- `src/callouts.cpp` — the crew-work tick block, the dwell term, the
  EndDuty outcome, the objective lines.

## The fix (audit F-10 + correction C-4)

#44's 45 s dwell measured the **officer's presence** — stand inside
30 m and the closure "completes" itself. Re-pointed, per the audit:

- **The 45 s is the crew's work timer.** `f[3]`/`dwellMs` now run
  from arrival in a dedicated tick block, presence-independent: the
  crew works while the officer does the closure's own work (props,
  cover — which can take him down the road, outside the old 30 m
  ring). The objective line names it: "Crew at work: N s".
- **On expiry the crew packs up and departs.** Each worker is
  released the EndScene way (events unblocked, work anim cleared)
  and given the tree's wander-area task toward his own point ~55 m
  down the road — they walk off, they do not vanish.
- **The scene ends on their departure** — the ped-distance shape
  (C-4: #44 has **no vehicle**, so the drive-off block's vehicle
  read could never be its ending): when every worker is dead, gone,
  or beyond 40 m of the anchor, the scene ends outcome 0 with the
  departure-completion entry (`driveoff-complete` — the A4 v2
  assist's ending class, on foot; disclosed as a reason-name reuse,
  the §7 enum being spec-fixed).
- **End Traffic Duty exits at outcome 3** for v1 (the F-9
  widening), and v1 leaves the shared presence-dwell block (only
  v2 remains there, until F-11).

The ini cover is as the audit recorded it (`LaneClosureFireDurationSeconds=60`
supports a duration for the *work*) — the 45 s value itself is the
shipped `f[3]`, unchanged; what changed is whose clock it is.

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `57f60cee…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held**.
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Accept **Lane Closure**, arrive, then step well back (> 30 m):
   the crew's clock keeps running (objective counts down) — the
   old presence ring no longer gates it.
2. At ~45 s: "Crew's finished - they're heading off." — both
   workers walk away down the road; when they're clear the callout
   ends (`reason=driveoff-complete outcome 0`).
3. **End Traffic Duty** mid-work closes at outcome 3.
