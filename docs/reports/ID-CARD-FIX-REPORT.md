# ID-CARD FIX — Report

**Candidate:** `6f4d8d4c` — on base `7ee9e86e` (live box + pursuit panel
text-only probe tip). One file changed: `src/ped_menus.cpp`.

- **NRO:** `lspdnx-6f4d8d4c.nro` — 1,253,376 B, SHA-256
  `6f4d8d4cc76ba184a1bc08a91b83d0fb3c59a61ec85f8887540b4dd624ad0b9a`,
  ModuleId `f3d33bab2886b0592c7abafa67c5f2f33336b505`
- **Source ZIP:** `lspdnx-src-6f4d8d4c.zip` — 75 files, SHA-256
  `ae877271adead3212a3893b459f8da3cf33ab3b1ce5d8a21ade657088ff17c46`,
  byte-identical to the built tree
- ⚠️ **Size collision:** 1,253,376 B is now a **four-way** collision
  (`3c9814eb` / `185ce45f` / `7ee9e86e` / `6f4d8d4c`). SHA-256 is the
  only distinguisher — verify by hash before booting.

## The defect (his photo, 2026-11-15 15:27)

On Request ID, the subject's name showed twice: the Notify line
"Vinnie Lee - licence Valid" posted above the "STATE ISSUED
IDENTIFICATION" card, which carries the name itself (subtitle + blue
body line). The card's icon was the red 911 logo (CHAR_CALL911).

## The change (his spec, both parts)

1. **The top line is gone.** `StopRequestIdCore` no longer builds or
   posts the "name - licence \<state\>" Notify (the " - WANTED"
   suffix went with it — licence state and wanted status already
   live on the menu's Info readout and the computer's person page).
   The ID card is now the only Request ID display. Refusals
   ("step to the driver's window", "Driver ID unavailable") are
   unchanged — they were never the duplicated line.
2. **The card wears the person's face.** The card's two texture
   slots now carry the subject's own ped headshot instead of
   CHAR_CALL911, through the tree's existing, hardware-proven face
   path — the CompuTeLink person page's: `REGISTER_PEDHEADSHOT` →
   `IS_PEDHEADSHOT_READY` → `GET_PEDHEADSHOT_TXD_STRING`, the txd
   string passed in both slots, exactly as that page's
   `DRAW_SPRITE(txd, txd)` addresses it. A file-local holder in
   `ped_menus.cpp` mirrors the computer's discipline
   (`CompHeadshotWant` / `CompHeadshotRelease`):
   - `IdCardFaceTick()` runs every frame from `PulloverTick` and
     registers the **current subject's** headshot (stop driver or
     contact ped, via `SubjectPed()`) while his ID is still
     unrequested — so the shot is ready by the time the officer
     walks up and presses Request ID.
   - The handle is released the moment the subject changes,
     vanishes, or the ID is taken (headshot handles are a finite
     pool; one leak per stop would exhaust it).
   - All four natives are probe-gated on the file-local lazy
     `nativeIsAvailable` pattern, same as the card's own ender.
   - **Fallback:** if a press lands before the shot is ready (or
     the headshot family were missing), the card posts with the
     CHAR_CALL911 pair, exactly as before — the face is the path,
     the 911 pair is only the not-ready safety net.

Everything else about the card is untouched: same title, same name
subtitle, same two body lines (name; gender + born date from the
persona's own seed derivation), posted only at the genuine reveal.

## Not changed

All `7ee9e86e` items stand: both text-only panels (live box,
pursuit), the whole-mod draw census, the entity-watch distance fix,
the abandon snap-back fix, locker cycle, L3 hold, 5-tone cycle,
welcome, heartbeat/watchdog, pullover en-route block, v0.9.5 badge.
The stations probe ID line is unchanged —
`live box + pursuit panel text-only (bisect probe)` (verified in
the candidate binary).

## Gates

- Base `7ee9e86e` reproduced byte-for-byte before editing
  (`7ee9e86ea1effaa7d0dc90273a2e6cf6e7c8cfe594882ebea46b39e54f1908e1`)
- Fingerprint audit 5/5 · signature audit PASS · post-build checks PASS
- Clean == incremental **byte-identical** (cmp, both `6f4d8d4c`)
- Self-test census **129 held** (selftest sources untouched; PHASE
  string set identical to the base NRO) · host suite **182/0 held**

## Hardware rows for StarkillerVv

1. Boot this build; confirm stations.txt still carries
   `live box + pursuit panel text-only (bisect probe)`.
2. Pull over any driver (or walk up to any ped), press **Request
   ID**: **only the card shows** — no "name - licence …" line above
   it — and the card's icon is **the person's face**, not the red
   911 logo. The card still shows the name, gender and born date.
3. Repeat on a second subject: the face is that subject's own, and
   the first subject's face never lingers.
4. A Request ID pressed in the first instant of a fresh contact
   (before the walk-up) may still show the 911 logo once — that is
   the not-ready fallback, not the old build; every later press
   shows the face.
