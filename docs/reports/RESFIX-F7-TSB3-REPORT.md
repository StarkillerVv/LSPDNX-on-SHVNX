# RESFIX-F7 — #85 Traffic Stop Backup 3: the family fix completes the set

**Programme:** LSPDNX resolution-fix programme, F-7 (rank 7).
**Base:** `ca8496976acab16dc9bd7d6c0e0e200bd22cf2ced5d91e1b4ddaf77b6b2600d2`
(RESFIX-F6).
**Candidate:** `a9433865d21b041ac68e5fdf76f4cea48e2514f460bc338d4b50fb550f976f61`
· 1,257,472 B · ModuleId `9bac6e5bc7326e989a6b4ca3f5ad1e4f02050e87`.
**Source ZIP:** `lspdnx-src-a9433865.zip`, SHA-256
`2d619704a8fe48f8556c1f4d1f8e1fba262530cc3959ba7d3a361fb221d87f1d`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,257,472 B
> is now a **seven-way** collision (`bb8ede0a`, `bdc5a100`, `0b76362b`,
> `96e30849`, `abc81880`, `ca849697`, this one). The hash is the only
> identity.

## Delta vs the `ca849697` ZIP — exactly 1 file

- `src/callouts.cpp` — every F-3 family gate widened to v20, plus
  the build's persona fx.

## The fix (audit F-7; machinery and PC spec as F-3; C-3 applies)

The family fix lands on #85 (A6 v20), the last unconverted member:

- **Persona-ensure extended (C-3):** `kCoFxPersonaF0` on the seat
  step for v20; the guarantee's family term covers v20 (warrant
  draw only, owner-validated).
- **Situation roll at the latch** (warrant / flee / comply),
  **Arrest Driver** with the Driver-target fallback, the threat
  sweep's Driver term + call, Speak's stage-set skipped, objective
  lines per situation.
- **Observe deleted** for v20 (page branch widened; no `f[3]`
  dwell goal in the build).

With F-7 the whole Traffic Stop Backup family (#83/#84/#85/#86)
plays the situation system; in the shared build branch only A6 v8
(the supervisor stop — F-8's subject, a different shape) still
carries the dwell goal.

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `a9433865…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held**.
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Accept **Traffic Stop Backup 3** (#85) several times: the three
   situations rotate (~40/20/40); no Observe row; standing at the
   stop ends nothing — same sheet as #83/#84/#86.
