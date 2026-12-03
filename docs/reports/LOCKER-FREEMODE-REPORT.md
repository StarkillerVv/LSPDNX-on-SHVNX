# Locker freemode — fix report

**Candidate:** `5b102f46` — 1,216,512 B, SHA-256
`5b102f46502e6f5c299b0449da7f2428ca84938850e1ae1a7a42511a00f7da47`,
ModuleId `57baeb51…`. ⚠ **Same size as base `c2647329` — verify by hash
before booting.**
**Base:** `c2647329` (L3 horn-fix tip), reproduced byte-for-byte before
editing. **Source ZIP:** `lspdnx-src-5b102f46.zip`, SHA-256
`cf81ccba560c36c2b41835cca35034bc2a753ecdfeb33c0e10f1cdf9580399e3`
(76 files, same list as the base ZIP; the 3 changed files verified
byte-identical to the tree).
**Gates:** fingerprint audit 5/5, signature audit PASS, post-checks PASS,
clean == incremental byte-identical (`5b102f46` both), self-test census
**129 held**, host suite **164/0**.

## The report (StarkillerVv, 2026-11-15 05:48, with photo)

"When i open the outfit selection menu, my character become in
freemode.. thats not good." The photo shows the default freemode
male: bald, blue T-shirt, jeans, checkered slip-on shoes, standing
in the locker room.

## Convicted cause — the PRIMARY path returns freemode, not the fallback

`LockerOpen` (duty.cpp) captures the civilian snapshot, poses the
player ped, sets `shownModel = g_civ.model` (his story character)
and `previewDirty = true`. `LockerSceneTick` then runs
`LockerPreviewSync`, which called `LockerWantModel()` and, when
`want != shownModel`, staged a `SET_PLAYER_MODEL` swap of the
PLAYER ped to `want`.

On a fresh session the selection is Outfit = Default
(`g_charLook.uniform = -1`) and Inventory = the standing agency's
loadout 0. `LockerWantModel()`'s Default branch returns that
loadout's first ped — and the LSPDFR loadout tables carry
**freemode peds by construction**: `kPed_lspd_0[0]` is
`{0x705E61F2u, 0, 60}` — `mp_m_freemode_01`
(src/loadout_tables.h:49). The same holds across the agencies
(LSSD, SAHP, FIB, … — every `kPed_*` first entry is freemode).
So on open, `want` = freemode ≠ his story character, and the
preview swapped him to it. The landing then did
`SET_PED_DEFAULT_COMPONENT_VARIATION` + `ApplyCharLook`, and
`ApplyCharLook` with an untouched selection applies only the
Top (JBIB) slot at its default 0 — i.e. the bald default-freemode
look in the photo.

The `0x705E61F2u` **fallback** in `LockerWantModel()` (fired only
when `LockerInvAt` fails or `pedCount == 0`) is **innocent** —
it never fires here. The rewrite's own comment on that branch
("a sane cop model by construction: every loadout's first ped is
its agency's duty ped") is wrong on the data: the loadout peds
are LSPDFR agency.xml peds, which are freemode because LSPDFR
dresses them with EUP — which this port does not apply.

Cross-check against the original: the SanScript locker never had
freemode anywhere. `LSPDNX_CHAR_MODEL()` (duty.sc:464) maps
agency + gender to a cop NPC model (`S_M_Y_COP_01` etc.), and
`LSPDNX_CHAR_APPLY()` (duty.sc:528) swaps to that uniform model.
The freemode duty/preview model entered the rewrite with the
LSPDFR loadout tables.

## Mechanism built (3 files)

The swap belongs only on Confirm. Browsing the locker no longer
swaps the player model at all.

- `src/duty.cpp` — `LockerPreviewSync`: the `stageModel` staging
  is deleted. When `want != shownModel` the preview now dresses
  the posed ped as he stands via the new `ApplyCharLookBrowse`
  and clears `previewDirty`. The same-model branch is unchanged
  (an already-matching ped still re-dresses from its default
  variation + `ApplyCharLook`). `LockerSceneTick`'s `stageModel`
  landing block is kept as the landing shape only, with a comment
  that staging no longer occurs from the preview — `stageModel`
  is now only ever cleared, never set, from the locker.
- `src/core.cpp` / `src/core.h` — new `ApplyCharLookBrowse(ped)`:
  the creator sliders only (slots 1..6, once touched), on the ped
  as he stands. It applies **neither** the Top slot **nor** the
  default-variation reset: the Top (JBIB) is the duty model's
  shirt (the original duty path's own variation) and would change
  his shirt while he browses; the default reset would wipe his
  civilian clothes. So browsing leaves him as himself — his story
  character, his look as walked in — with only the sliders he
  nudges layering live on top.

Stated plainly: a uniform is a MODEL, so it cannot be previewed
on him without a swap. Browsing shows the slider adjustments on
himself; the uniform appears when he confirms and goes on duty,
through `BeginDutyOn`'s shipped duty-stage machine (duty model =
the uniform model when a uniform is picked, else the loadout ped
as today — duty-on model resolution unchanged, per the order).

## What did NOT change

- Civilian snapshot + abort restore (`LockerAbort` /
  `LockerFinishRestore`): untouched. B out without confirming
  still restores the civilian exactly — and it now also undoes
  any slider preview layered on him during browsing, since the
  restore re-applies every snapshot component, prop, face,
  health, armour and weapon.
- Confirm-shift behaviour (`LockerConfirm`): untouched — the
  locker's one commit point; agency-follows-outfit, presetModel,
  loadoutAgency/loadoutIdx all commit there as before.
- Duty-on model resolution (`BeginDutyOn` / `FinishDutyOn`):
  untouched. `LockerWantModel()` itself is unchanged (it still
  returns the loadout ped for Default — it now only feeds the
  same-model comparison, never a staged swap).
- Horn/tone code, policeb self-test pins, v0.9.5 badge: untouched.
- No new native. No census change (129 held): no self-test pin
  covers the preview swap — the locker pins are frame/desc only
  and hold — so the proof for this fix is the hardware rows
  below, not a new pin.

## Hardware rows

1. Open the locker (off duty, any station) → still himself:
   story character, his own clothes. No freemode, no bald head.
2. Browse the locker — cycle Outfit through Default and every
   uniform, move Inventory across agencies, nudge Head / Arms /
   Accessories / Gear / Insignia / Props → still himself
   throughout; slider nudges show live on him.
3. B out without confirming → civilian restored exactly (look,
   clothes, weapons as walked in).
4. Confirm an outfit → duty model as today (uniform model when a
   uniform is picked; loadout ped for Default). Go on duty after
   confirming → correct uniform, agency follows the outfit.
5. `selftest.txt`: `passed=8`, `census=129`.
