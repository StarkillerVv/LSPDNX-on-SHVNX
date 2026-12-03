# RESFIX-F11 — #45 Road Repair Assistance: the F-10 shape, second crew

**Programme:** LSPDNX resolution-fix programme, F-11 (rank 11).
**Base:** `57f60cee7348dbf307ee3e36e893867eecce3fcd3d19eeb59302f401a72dc1f8`
(RESFIX-F10).
**Candidate:** `6058bc3cd255fe7461b7b06c4df61cb7385d6ca6af3dada0b93f69b3a2a65e22`
· 1,261,568 B · ModuleId `14ffef0cc982a55bffa9df0d17ad97006150aeb0`.
**Source ZIP:** `lspdnx-src-6058bc3c.zip`, SHA-256
`53dc36c6b14754cca9efd95226dffbd60b21cd49ba4f9f9486c0b4b57da5caff`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,261,568 B
> is shared with F-10 (`57f60cee`). The hash is the only identity.

## Delta vs the `57f60cee` ZIP — exactly 1 file

- `src/callouts.cpp` — the crew-work block widened to v2, the dwell
  block's A5 term removed, the EndDuty outcome widened, the
  objective lines widened.

## The fix (audit F-11 + correction C-4)

#45 is #44's twin (same build shape: two workers, no vehicle) and
takes the identical fix, as the audit spec'd — without ini cover;
it stands on the assist-completion idiom alone:

- A5 v2 joins the **crew-work block**: the 45 s runs from arrival
  as the crew's clock (presence-independent); on expiry the crew
  packs up (unblock + clear + wander-area task down the road) and
  the scene ends on their **departure** (ped-distance poll,
  outcome 0, `driveoff-complete`).
- **End Traffic Duty** exits at outcome 3 for v2 (the outcome-3
  set in the handler is now the whole A5 duty family, v0/v1/v2).
- The shared dwell block loses its A5 term entirely — what remains
  there is only the stage-9 Observe dwell (A1 v6's and the TSB
  family's are already deleted; the remaining stage-9 users are
  the not-yet-fixed Observe scenes, e.g. A6 v6's family neighbours
  and #19/#37's kin, in ranked order below).
- Objective lines mirror v1 ("Crew at work: N s" / "Crew packing
  up - departing").

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `6058bc3c…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held**.
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Accept **Road Repair Assistance**: same sheet as Lane Closure —
   crew clock from arrival, pack-up at ~45 s, walk-off, callout
   ends on their departure; standing nearby is no longer the
   mechanism, and **End Traffic Duty** closes at outcome 3.
