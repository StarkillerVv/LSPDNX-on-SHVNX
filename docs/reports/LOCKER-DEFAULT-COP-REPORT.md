# Locker — default cop on open

Candidate **`900563dd`**, 1,216,512 B,
SHA-256 `900563dda14342cdd3513014793e4bf79f8869a46d735e015d7bf88b27b44f3f`,
ModuleId `719769ad…`. Base `8ab1b040` reproduced byte-for-byte
before editing. ⚠ Same size as the base — verify by hash before
booting.

Order (StarkillerVv, 2026-11-15 09:18): "When i open the menu,
show the default police guy instead of the story catachter or
freemode." The menu is the locker / outfit selection menu. His
photos showed Franklin standing in the locker room — the
freemode part of the earlier fix works, he is still himself; the
remaining problem was the preview showing the story character.

## The model

**S_M_Y_COP_01 — `0x5E3DA4A4u`** — "Cop Male", the LSPD
standard patrol officer. Resolved from the tree's own default,
not a literal hash: `LockerDefaultCopModel()` returns
`kUniforms[kCharMap[0][0]].model` — default agency LSPD (row 0
of the creator map), male (column 0), index 0. Cross-checked by
the boot self-test pin `kWantModels[0] = 0x5E3DA4A4u`
(`src/selftest.cpp:723`).

## Mechanism (one file: `src/duty.cpp`)

- `LockerOpen`, after the civilian snapshot is captured + saved
  and the ped is posed: stages the default cop —
  `g_locker.stageModel = LockerDefaultCopModel()`,
  `STREAMING::REQUEST_MODEL(stageModel)`, 5 s deadline. This is
  the one staging site for the locker preview.
- `LockerSceneTick`'s shipped landing block does the swap when
  the model loads: `SET_PLAYER_MODEL`, re-fetch the ped,
  `SET_PED_DEFAULT_COMPONENT_VARIATION` + `ApplyCharLook`,
  re-pose on the LSPDFR heading, re-freeze, `shownModel = cop`.
  The block is the duty machine's own async shape; it was
  already there, inert since `5b102f46`, and is live again.
- Browsing dresses the cop ped exactly as the current preview
  code does: `LockerPreviewSync` re-dresses on a same-model
  hop (`SET_PED_DEFAULT_COMPONENT_VARIATION` + `ApplyCharLook`)
  and layers the creator sliders live on the cop otherwise
  (`ApplyCharLookBrowse` — no Top slot, no default-variation
  reset). Picking another uniform does not swap the preview
  ped — the uniform appears at Confirm, as the duty contract
  has always had it.
- Abort (B / LB+Up / lapse) is unchanged: the held snapshot
  restores the civilian exactly (`LockerFinishRestore` —
  model, components, props, face, health, armour), as today.
- Confirm is unchanged: `LockerConfirm` → `BeginDutyOn`, which
  skips its capture when the locker holds the snapshot and its
  own stage machine swaps to the duty model (loadout ped /
  presetModel) regardless of the current model.

## Superseded premise — stated explicitly

`5b102f46` (locker freemode fix) removed the player-model swap
from browsing entirely: opening the locker never swapped the
player, which fixed freemode but left the story character
standing in the locker. That no-swap premise is SUPERSEDED:
the swap is back, but to the cop model ONLY. The
loadout-ped path in `LockerWantModel` is never staged anywhere
in the locker — the LSPDFR loadout tables carry freemode peds
by construction (`kPed_lspd_0[0]` is `mp_m_freemode_01`), and
staging one would put freemode back in the locker. Both
do-not-re-stage comments (in `LockerPreviewSync` and in the
`LockerSceneTick` landing block) were rewritten to say exactly
that, so a future read does not re-litigate it.

## What did NOT change

- Welcome screen, tone cycle, v0.9.5 badge, DLS.
- Duty-model resolution (`BeginDutyOn` / `presetModel` /
  loadout precedence) and the agency-follows-outfit rule.
- The civilian snapshot / restore contract, the dress helpers
  (`ApplyCharLook`, `ApplyCharLookBrowse`), `LockerWantModel`,
  the loadout and uniform tables.
- The on-duty locker (status readout only — no scene, no swap).
- No new native.

## Gates

- Clean build: fingerprint audit 5/5, signature audit PASS,
  post-checks PASS.
- Incremental build byte-identical to clean
  (`900563dd…` both).
- Self-test census **129 held** (locker pins are structural —
  row count, descriptions, uniform-table integrity — untouched
  by this change).
- Host suite **177/0** (nothing removed/weakened).

## Hardware rows (StarkillerVv)

1. Open the locker at MRPD → the default cop (LSPD male,
   standard uniform) is standing at the duty point — never
   Franklin, never freemode.
2. Browse outfits / nudge the six sliders → still the cop,
   sliders layering live.
3. B out of the locker → civilian restored exactly (same
   clothes, same face, same health).
4. Confirm an outfit → on duty as today, correct uniform on
   the shift.

## Note

- The 5 s load deadline is the shipped duty-machine shape: if
  `S_M_Y_COP_01` had not loaded in 5 s the landing block
  clears the stage and keeps the current preview. The model is
  a base-game ped streamed constantly around MRPD, so in
  practice it lands on the first tick after open.
- Source ZIP `lspdnx-src-900563dd.zip` (SHA-256
  `d803878493c33282aa62498d24d3e2914c32a616622584d0e654f0e5fa35888f`),
  76 files, same list as the base ZIP; tree matches.
