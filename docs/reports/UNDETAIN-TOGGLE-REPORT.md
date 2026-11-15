# UNDETAIN TOGGLE — the Detain row's reverse press (2026-11-14)

**Order (his, from his photo of the Custody page — subject
"Hailey Rodriguez - Detained", the Detain row selected showing
"Detained"): "Should be able to undetain suspect."** The row
displayed the state but the press was a dead notify ("Ped is
already detained"); Release was the only way out of a detain.
The row is now a working toggle.

**Candidate:** SHA-256
`5364d04c879f9ee72bae80437f25b826527b5ea51efadfab810155355d55c7cb`
· 1,118,208 B · ModuleId `d73a294dc68c5d9531c6bc198f3dcf1acf28b79f`
⚠ **Size collision:** 1,118,208 B is a **three-way** collision
on disk (`5913222d`, `7d9dc034`, and this build) — the hash is
the only identity. Verify SHA-256 before copying to SD.
**Badge:** v0.9.4, unchanged.
**Source ZIP:** `lspdnx-src-5364d04c.zip`, SHA-256
`a8560b50c765b0b1eae0a31480f121f7cf201c4554fad203e857e8f22798ee76`,
908,116 B, same 82-entry manifest as the `54ed17c9` ZIP, every
member verified byte-identical to the built tree.
**Manifest diff vs the `54ed17c9` ZIP: exactly ONE file —
`src/custody.cpp`** (`ped_menus.cpp` / `custody.h` untouched:
the Custody page's rows live in custody.cpp, and the new verb
needs no header surface — it is forward-declared in-file, the
tree's own line-960 precedent).

## Base discipline

The untouched tree clean-built first and reproduced the base
`54ed17c968ded49b98d8a83154b6bc7deafde171c66ca3b33eed5adcba2a59f5`
byte-for-byte (fingerprint 5/5, signature PASS, post-checks
PASS) before any edit.

## The change (all in `src/custody.cpp`)

1. **`CustodyDetain`'s existing-entry branch is the toggle.**
   Base == arrested → the standing refusal, verbatim ("Ped is
   already arrested") — arrested subjects are OUT of this row;
   they leave through Release as before. Base == detained →
   `CustodyUndetain(idx, subject)`. A free ped's press is
   today's detain, unchanged.
2. **`CustodyUndetain`** (new, beside `CustodyRelease`, whose
   on-foot unwind it mirrors step for step):
   - **Posture clears first** — `CustodyPostureClear(e)`, the
     Prep 7 discipline Release also follows: the pose and any
     cuffed-kneel layer die with the clear, so no posture
     supervision is stranded on a freed ped (proof row c).
   - **Then the entry ends through the tree's full free** —
     `CustodyClearEntry(idx, true)`: blip off, the cuff
     package stripped on the tree's own path
     (`CustodyUnpresent` → `CustodyStripCuffs`: prop deleted,
     `SET_ENABLE_HANDCUFFS` off when cuffed — spec point 2: a
     ped leaving custody keeps no LSPDNX cuff state, because
     no entry remains to manage it), grab detached, captured
     relationship group restored, `CLEAR_PED_TASKS`,
     `SET_PED_KEEP_TASK(false)`,
     `SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(false)`,
     `SET_PED_AS_NO_LONGER_NEEDED`, entry reset whole.
   - **Writes NOTHING** (spec point 3): no record, no charge,
     no docket — detain never wrote any and the reverse does
     not either. No event is pushed (Release pushes none; this
     matches). The only traces are the feed line
     **"Undetained \<name\>"** and the stations line
     `custody undetain name=… seed=…`, the tree's existing
     custody-log idiom.
   - **State guards** (spec point 5 — the verb guards' own
     refusal lines, no mid-machine teardown). REFUSED:
     `kCustTransport` → "Transport already pending";
     `kCustSeated` / `kCustEntering` → "Remove ped from
     vehicle" (Take Out and Release own the in-car faces);
     `kCustTackled` / `kCustReleasing` / `kCustExiting` →
     "Ped unavailable". FREED AT ONCE: `kCustDetained`
     (standing), `kCustHeld` (grabbed — the clear detaches
     the grab, as Release does) and `kCustFollow` — the
     officer-driven states Release already frees without
     ceremony. The transport machine's escort bookkeeping
     rides `kCustTransport`, so it is covered by that refusal.
3. **Presentation** (spec point 4 — the choice, stated): the
   label now names both faces, **"Detain / Undetain"** (the
   Cuff / Uncuff row's pattern), and the value names the
   action the press performs (the Grab row's action-value
   pattern): free ped → **"Detain"**, detained → **"Undetain"**,
   arrested → **"Arrested"** (state, as before — his press is
   the refusal). The subject's state still shows on the
   Subject row ("\<name\> - Detained"), so no information is
   lost from the page.

## Gates

Fingerprint **5/5** · signature **PASS** · post-checks **PASS**
· clean == incremental **byte-identical** · host suite
**162 passed / 0 failed** (unchanged — it covers the pure DLS
functions, not this live menu path) · census **115, unchanged**
(delta 0: no boot battery added; the undetain path is a live
Custody-page path, graded by the hardware rows below).
**Source-implemented only — not hardware-proven.**

## Hardware proof rows

- **(a)** Detain a ped → open the Custody page: row 1 reads
  **Detain / Undetain** with value **Undetain**. Press it →
  feed "Undetained \<name\>", the ped walks free, and the
  page's Subject row shows him out of custody (no entry
  remains — Detain offers "Detain" again).
- **(b)** Detain → Cuff / Uncuff (cuff him: prop on, flag on)
  → press Detain / Undetain → cuffs come OFF (prop gone,
  uncuffed stance), ped free. Nobody stays cuffed with no
  custody entry.
- **(c)** Detain → Kneel Down (he kneels) → press Detain /
  Undetain → posture cleared first, then freed STANDING; he
  walks off normally, no kneel supervision lingers.
- **(d)** Arrest a subject → press the Detain / Undetain row
  → "Ped is already arrested", nothing changes; Release
  Suspect remains the arrested exit, exactly as before.
- **(e)** Guards (same run, any order): a detained ped seated
  in a car → row press answers "Remove ped from vehicle"; a
  detained ped with transport pending → "Transport already
  pending"; a detained ped grabbed (escort) or following →
  the press frees him on the spot, grab released.
