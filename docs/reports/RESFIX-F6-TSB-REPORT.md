# RESFIX-F6 — #83 Traffic Stop Backup: the family fix + the C-3 ensure extension

**Programme:** LSPDNX resolution-fix programme, F-6 (rank 6).
**Base:** `abc81880682127212f273ec7e155b24ebe2f59870019f8dc526aaae6bf03aee5`
(RESFIX-F5).
**Candidate:** `ca8496976acab16dc9bd7d6c0e0e200bd22cf2ced5d91e1b4ddaf77b6b2600d2`
· 1,257,472 B · ModuleId `f62f750631b068c2361add97b83e498bd524b515`.
**Source ZIP:** `lspdnx-src-ca849697.zip`, SHA-256
`85579ccf746519a1fc03fd21d03c8008c51a25eec76a552d50458a684880a9ac`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,257,472 B
> is now a **six-way** collision (`bb8ede0a`, `bdc5a100`, `0b76362b`,
> `96e30849`, `abc81880`, this one). The hash is the only identity.

## Delta vs the `abc81880` ZIP — exactly 1 file

- `src/callouts.cpp` — every F-3 family gate widened to v18, plus
  the build's persona fx.

## The fix (audit F-6; machinery and PC spec as F-3; C-3 applies)

The family fix lands on #83 (A6 v18), with the C-3 extension F-3
flagged as part of the work for this descriptor:

- **Persona-ensure extended (C-3):** the seat step now carries
  `kCoFxPersonaF0` for v18 — the driver's persona slot lands in
  `f[0]` at build, exactly as v19/v21 — and the warrant guarantee's
  family term covers v18 (gated on the rolled warrant situation,
  owner-validated as shipped).
- **The situation roll runs at the arrival latch** for v18:
  warrant → guarantee + **Arrest Driver** (the handler's
  Driver-target fallback widened) + the threat sweep's Driver term
  and call; flee → `CalloutChaseFlee`; comply → officer concludes,
  driver drives off, drive-off completion.
- **Observe deleted** for v18: page branch widened, no `f[3]`
  dwell goal in the build, Speak With Officer no longer advances
  the stage (the guarantee's gate stays open), objective lines
  follow the situation.

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `ca849697…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held**.
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Accept **Traffic Stop Backup** (#83) several times: the three
   situations rotate (~40/20/40) as on #86/#84; no Observe row;
   standing at the stop ends nothing.
2. On the warrant draw, the driver's record carries the wanted
   flag after the latch (the guarantee's write) and **Arrest
   Driver** ends the call at outcome 1.
