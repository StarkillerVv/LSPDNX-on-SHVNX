# RESFIX-F5 — #84 Traffic Stop Backup 2: the family fix, and the guarantee joins the roll

**Programme:** LSPDNX resolution-fix programme, F-5 (rank 5).
**Base:** `96e30849ac1dbe1572241acd61531da65f58473bd7bbc00570b9ad312855eec4`
(RESFIX-F4).
**Candidate:** `abc81880682127212f273ec7e155b24ebe2f59870019f8dc526aaae6bf03aee5`
· 1,257,472 B · ModuleId `3e08cd89b4b03c3ae4910b4a8f35bc92a78ef490`.
**Source ZIP:** `lspdnx-src-abc81880.zip`, SHA-256
`aae15887c471e4db4df431a53bc6d8b270b23ba1abdb5be5f18bc251e020a87e`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,257,472 B
> is now a **five-way** collision (`bb8ede0a`, `bdc5a100`, `0b76362b`,
> `96e30849`, this one). The hash is the only identity.

## Delta vs the `96e30849` ZIP — exactly 1 file

- `src/callouts.cpp` — every F-3 family gate widened from v21 to
  v19, plus the guarantee re-gate.

## The fix (audit F-5; machinery and PC spec as F-3)

#84 was the family's worst case, per the audit: the tick guarantee
**already wrote this driver wanted** — and no page row could arrest
him, so a known-wanted man resolved by standing nearby for 20 s.
F-5 applies the F-3 family fix to A6 v19 and converts the guarantee
from a fixture into the warrant situation's engine:

- **The guarantee is re-gated.** Its variant term for v19 changes
  from unconditional to `(v19 && situation == warrant)`. The wanted
  write now lands only on the warrant draw (40%), at the arrival
  latch's roll, owner-validated as shipped. Before F-5 the write
  could also be silently killed by speaking to the officer first
  (the Speak branch closed the stage-0 gate); the Speak stage-set
  now skips v19 as it already skipped v21.
- **The situation roll runs at the latch** for v19 (widened gate):
  warrant → guarantee + **Arrest Driver** + the threat sweep's
  Driver term; flee → `CalloutChaseFlee`; comply → the officer
  concludes, driver drives off, drive-off completion ends it.
- **Observe is deleted** for v19: the page branch widens, the build
  no longer sets the `f[3]` dwell goal for v19, and the Arrest
  handler's Driver-target fallback covers v19. (v19's PersonaF0
  seat fx — the C-3 ensure — already shipped, so no build-plan
  change was needed beyond the dwell goal.)
- Objective lines follow the situation, as v21.

Behaviour delta to name plainly: **#84's driver is no longer
always wanted.** That is the family fix as spec'd — the audit's
complaint was never that the write existed, but that it led
nowhere; it now leads to the arrest ending on the warrant draw,
and the other draws play the family's flee/comply endings instead
of a dwell.

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `abc81880…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held** (no new
  pins — the roll table was pinned by F-3).
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Accept **Traffic Stop Backup 2** several times: the three
   situations rotate as on #86 (~40/20/40). On the warrant draw the
   objective reads "Arrest the wanted driver" and **Arrest Driver**
   appears; on flee the driver runs at arrival; on comply the
   officer releases him and the drive-off ends the call.
2. Regression: #84 can no longer be ended by standing at the stop
   for 20 s, and its driver is wanted **only** on the warrant draw
   (check the CompuTeLink record after a comply/flee accept — no
   wanted flag).
