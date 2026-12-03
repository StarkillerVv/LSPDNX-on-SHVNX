# RESFIX-F12 — #58 Citizens Arrest: the guarantee stops pre-opening the holder gate

**Programme:** LSPDNX resolution-fix programme, F-12 (rank 12).
**Base:** `6058bc3cd255fe7461b7b06c4df61cb7385d6ca6af3dada0b93f69b3a2a65e22`
(RESFIX-F11).
**Candidate:** `6e32a1cea65e9492c0824e9fd52e8544cb3a197c1cb0038f8bf153d3f51527a9`
· 1,261,568 B · ModuleId `414465a15bb9ffa4180a94f7abe51f56b28c672e`.
**Source ZIP:** `lspdnx-src-6e32a1ce.zip`, SHA-256
`1f7260a9eeb5bc428c7cd3fa52ef75cc42499bcbda410f35a1f7fd25329b3561`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,261,568 B
> is now a **three-way** collision (`57f60cee`, `6058bc3c`, this one).
> The hash is the only identity.

## Delta vs the `6058bc3c` ZIP — exactly 1 file

- `src/callouts.cpp` — the Speak With Holder latch + the guarantee's
  held condition and re-fire guard.

## The fix (audit F-12; machinery: the Manhunt v16 held guarantee)

#58's page was built as a gate: **Speak With Holder** unlocks
**Arrest Suspect** / **Release Suspect** (stage ≥ 1). But the
warrant guarantee — which fires at stage 0 the moment the subject's
persona is ready — *also* sets stage 1 as its completion marker, so
the gate stood open before the officer ever spoke: the disposition
rows were available on arrival, unearned. (Batch 1 X-19's complaint
for this row.)

The guarantee now takes the **held form** for A6 v7, keyed on its
own gate instead of arrival (the v16 idiom, `(variant != 16 ||
arrived)`):

- **Speak With Holder** sets the spoken latch (`f[1]`, free
  scratch for v7) alongside its shipped stage set.
- The guarantee's condition gains `(variant != 7 || f[1] > 0)` —
  for v7 it cannot fire before the speak. Its stage term opens for
  v7-with-latch (`stage == 0 || (v7 && spoken)`) because the speak
  itself sets stage 1 before the guarantee gets its tick.
- The write is guarded `!ps.wanted` for v7: the held form's block
  stays reachable after firing (the stage no longer closes it), so
  the guard is what stops the record save re-firing every tick. If
  the subject's persona is already wanted from a prior encounter,
  the write is a no-op by construction — he's wanted, the record
  carries it, and the speak has already opened the gate.

The spawn tableau is untouched (subject hands-up under the holder —
the callout's premise, per the audit). What changed is only that
the officer must work the gate before either disposition exists.

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `6e32a1ce…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held**.
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Accept **Citizens Arrest**, arrive, open the page immediately:
   only **Speak With Holder** (and Leave-class rows) — **no**
   Arrest Suspect / Release Suspect yet, however long you wait.
2. Speak With Holder → both disposition rows appear; the subject's
   wanted flag lands in the same beat (check his record).
3. Regression on the neighbours: #49/#50 (A6 v0) and Manhunt
   (v16) guarantees behave exactly as before.
