# EUP Locker + Freemode Character — Prep (2026-10-20)

> **PARKED 2026-10-21 (StarkillerVv's order: "only keep the original one we have")** — the EUP locker built from this prep is out of the shipped build; the original Police Locker is the only locker. Code parked at `src/parked/eup_parked.h`, catalog at `src/parked/eup_tables_parked.h`, generator at `tools/parked/gen_eup_tables.py`; the LXP14 store stays on disk unread. The LXP15 civilian face pairing (§14.1's snapshot half) is shared infrastructure and STAYS shipped. See FEATURES.md's parked note.

His decisions (main chat, 2026-10-20 19:19 EDT):
- He will add the 3 EUP DLCs to start with (Law & Order, Serve & Rescue, LSPD Mega Pack).
- The locker menu gains LSPDFR's outfit options — he wants access to ALL of these outfits.
- A new page customizes the freemode character: face, hair, skin, etc. (LSPDFR's officer
  is a freemode ped — outfits dress on top of a customizable character).
- EVERYTHING on NEW pages. The current locker/character pages stay untouched as fallback.

## How LSPDFR manages so many DLC outfits (decomp-verified, 2026-10-20)

Outfits are DATA, never code. Every LSPDFR data type loads as base file + a custom-folder
glob merge into ONE list (loader `IExCTETcIaglfkmapdYwJlRdCDCbA`):

- outfits: `lspdfr/data/outfits.xml` + `lspdfr/data/custom/outfits_*.xml`
  (YBbTxYrRSiaFSOmzsYylfwZCFsHW.cs:49)
- cop preset outfits: `cop_presets_outfits.xml` + `cop_presets_outfits_*.xml` (same file, :71)
- the same pattern for agency, backup, regions, inventory, duty_selection, stations.

That glob is the whole trick: EUP ships 18 `outfits_*_eup.xml` files (lspd, lssd, sahp,
bcso, fib, doa, iaa, noose, nysp, saspa, sasp, medics, fire, army, lsia, lspp, dppd, rhpd)
and LSPDFR simply merges them into the catalog. An outfit = name + gendered variations,
each variation = (component id, drawable, texture) rows + props, applied to the freemode
ped. Locker navigation is Agency → Outfit → Variation; the last selection is remembered
(ForceDuty). NO per-outfit code exists anywhere.

Catalog size we will carry: LSPDFR default 65 entries (outfits.xml 10 + presets 55)
+ Law & Order custom 134 + Serve & Rescue medic/fire entries (inside its RPFs, extracted
at conversion) ≈ 200 outfits.

Freemode confirmed in the decomp: `Engine/Scripting/Entities/FreemodeSkinData.cs` is a
first-class stored structure — head blend / overlays / hair are data on the character,
and SET_PED_HEAD_BLEND_DATA is in the SHVNX SDK (natives.h:16899). The customization
page is native-supported on this stack.

## Our equivalent (build spec)

1. **Catalog bake.** The XMLs (defaults + the packs' custom files) are converted at
   build time into baked tables — the same treatment as the penal code. No runtime XML.
2. **New locker outfit pages** (additive; existing pages untouched):
   Agency/File → Outfit → Variation, live re-dress in the locker scene exactly as the
   current pages preview. Selection remembered across shifts.
3. **Missing-content discipline.** A variation whose components are not installed
   (DLC absent) must log and skip gracefully — first-use-verify like other unproven
   content paths, never a crash. The menu ships before/with the DLCs safely.
4. **Freemode duty character (the architecture note).** Today, duty dresses via agency
   ped-model loadouts (story peds). The LSPDFR way: the on-duty ped becomes
   mp_m_freemode_01 / mp_f_freemode_01 carrying (a) the stored skin data and (b) the
   chosen outfit. The current model-loadout page remains the fallback, per his order.
5. **Snapshot extension (required).** The civilian snapshot (outfit comps/props,
   weapons, health/armour) must also store head blend + head overlays + hair, or the
   off-duty restore loses the custom face. Duty start applies stored skin data first,
   then the outfit.
6. **New Character page (freemode customization).** Rows: Gender · Face (parent blend
   + shape/skin mix) · Skin tone · Hair style · Hair colour · Facial hair · Eyebrows ·
   Eye colour — each applied live in the locker scene via the head-blend/overlay
   natives, persisted in the snapshot store (step 5).

## Build order

1. Catalog bake + outfit pages (testable as soon as his DLCs register).
   **BUILT 2026-10-20 (Stage 1)** — generator
   `tools/gen_eup_tables.py` → `src/eup_tables.h` (20 files,
   199 outfits, 760 variations; defaults 65/144, L&O
   134/616, S&R 0 — no outfit XML in its .oiv), pages
   25/26/27 in family 4, CharStore LXP14, live apply under
   the missing-content discipline. Build: **958,464 B,
   SHA256
   `b4811f1073e0747dd77ba8ae14eb7de26be46c90d5ca16c6350ff51a715ac296`,
   ModuleId `2d0a168d8cb371fcc383aee54947b96541726b6a`** —
   all gates pass (fingerprint 5/5, signature PASS,
   post-checks PASS, byte-identical double build, zero
   warnings, TASK_ARREST_PED 0, computelink strings 8).
   Detail: PHASE4-DUTYFLOW.md §14. Awaiting hardware retest.
2. Freemode apply path + snapshot extension.
   **BUILT 2026-10-20 (Stage 2)** — EUP precedence in
   BeginDutyOn (mode EUP + valid pick outranks presetModel),
   FinishDutyOn EUP dress (ApplySkin → EupApplyVariation →
   hair tint; default variation + ApplyCharLook skipped),
   CharStore skin section frozen in w5..w47, CivSnapshot
   faceToken at word 121 + FaceStore LXP15 paired capture /
   restore / invalidate at every snapshot site. Build:
   **966,656 B, SHA256
   `897184151e93387c91c7c543184417f4dde15093c65385202ffca8fcd6b1c2c1`,
   ModuleId `d6f35c6aa4eb1f7694f46eb7b564c9e074f80316`** —
   all gates pass (fingerprint 5/5, signature PASS,
   post-checks PASS, byte-identical double build, zero
   warnings, TASK_ARREST_PED 0, computelink strings 8).
   Detail: PHASE4-DUTYFLOW.md §14.1. Awaiting hardware retest.
3. Character customization page.
   **BUILT 2026-10-20 (Stage 3)** — page 28 "Character"
   (family 4, 13 slider rows: Gender with the paired-
   variation rule, Shape/Skin Parents + Mixes, Hair Style /
   Colour, Facial Hair, Eyebrows + Eyebrow Colour, Eye
   Colour 0..31 fixed-clamped — GET_NUM_EYE_COLORS is
   registered:false on the host and is never called),
   working-copy editing over the CharStore skin with
   per-field live applies shared with ApplySkin, and a
   CharSceneTick freemode preview alongside
   LockerSceneTick. Build: **983,040 B, SHA256
   `06b06a799cd39058f29fc6a9f92bb085196c269631cfed705cc19c30dcabb13c`,
   ModuleId `32d1ff3646f1b997c944247f76f58e5d42d1237c`** —
   all gates pass (fingerprint 5/5, signature PASS,
   post-checks PASS, byte-identical double build, zero
   warnings, TASK_ARREST_PED 0, computelink strings 8).
   Detail: PHASE4-DUTYFLOW.md §14.2. Awaiting hardware
   retest. **This completes the build order above.**

## Dependencies / open items

- DLC install/registration is his track (3 packs, patchday17ng per the earlier slot
  decision; the fake-DLC probe thread is the alternative container if it proves out).
- S&R outfit entries live inside its RPFs — extraction is part of the conversion pass.
- Drawable-level audit of the default 65 against the packs runs at conversion time
  (EUP version drift check) — flagged 2026-10-20, not assumed.
