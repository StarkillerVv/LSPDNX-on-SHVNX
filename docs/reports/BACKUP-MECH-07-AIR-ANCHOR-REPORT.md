# BACKUP MECHANICS #7 — Air anchor follows the scene, not the player

**Candidate:** SHA-256 `6d409d4a5f15828e4877cc21121ed9ad48a81a6ac2f3a12e06123a33f3008b49` · 1,110,016 B · ModuleId `fde56df1ad9269860f137be8cbf31a9de910b5e3`
⚠ **Size collision:** 1,110,016 B is **two-way** — the base `1a8e5708` (item #6) and this candidate share the size. The hash is the only identity; verify the SHA-256 before copying to SD.

**Base discipline:** the untouched tree clean-built first and reproduced `1a8e5708bb4a5000995306ddd4215f6d2bca8dc670e2aae775931c5e4b48bc79` byte-for-byte before any edit. Badge stays v0.9.4 (`src/core.cpp:1655`). Items #1–#6 exactly as built — the packaged diff against the `1a8e5708` ZIP is exactly **one file, `src/backup_pursuit.cpp`** (76-entry manifest compared file by file), and inside it two regions: the file-header seam comment and the `kBkAirborne` supervision block.

## The proposal (BACKUP-MECHANICS.md #7, quoted)

> **[small] Air anchor follows the scene, not the player.** For scene-anchored air requests, hold the dispatch anchor (re-task on scene/suspect movement) instead of re-tasking when the *player* strays >60 m (PC anchor model, LSPDFR-HELI:122, :555).

PC's model (mechanics-pc.md, LSPDFR-HELI): the heli's orbit target is placed repeatedly around **the position passed at dispatch**; when the task is created with a **target ped** instead, the anchor follows that ped (alternate ctor, LSPDFR-HELI:122; orbit placement :555). PC never anchors on the player.

## Before (precise)

The air unit's orbit anchor is the unit's stored anchor `u.ax/ay/az` — set once at request by `BackupRequestUnitImpl` (the explicit scene point for an anchored request, the player's position + heading otherwise) and used for the spawn (300 m behind the anchor heading, anchor Z + 120 m) and the initial `TASK_HELI_MISSION` MISSION_CIRCLE issue (speed 40, radius 55, max-h 45 / min-h 30). But in `kBkAirborne` supervision (250 ms cadence, `BackupSuperviseUnit`) the anchor did not hold: **every beat compared the PLAYER's live position against the stored anchor, and past 60 m the anchor — x, y and z — was overwritten with the player's position and the identical CIRCLE mission re-issued.** The old comment said it plainly: "The orbit follows the scene (= the player)". So a heli called to a scene abandoned the scene the moment the officer walked or drove 60 m away — including for anchored requests, whose scene point was silently replaced by the officer.

## The change (anchor source only)

The player is removed from the anchor entirely. Per context:

- **Scene / anchored requests — hold the dispatch anchor.** The supervision no longer re-bases a non-pursuit air unit at all: `u.ax..az` stays the value stored at request — the same stored anchor the ground pipeline already uses (no parallel value introduced). Anchored-request census, stated plainly: **no current caller requests an air type through `BackupRequestUnitAt`** (its callers are the EMS fire / ambulance / coroner / package paths — all ground), so today this leg is the manual-request behaviour below; the hold applies to an anchored air request by construction the moment one exists, because the anchor is simply never overwritten again.
- **Pursuits — the anchor follows the suspect.** A pursuit-flagged air unit (the escalation auto-join, `BackupRequestUnit(kBkLocalAir, 3, true)`) anchors on the seam's suspect vehicle `g_bk.pursuitVeh` — the exact handle and guard shape the ground hunt branch reads (`u.pursuit && g_bk.pursuitActive && g_bk.pursuitVeh && DOES_ENTITY_EXIST(...)`). When the suspect has moved **> 60 m** (the established re-task threshold; only *what* is measured changed) from the stored anchor, the anchor is re-set to the suspect vehicle's current position (x/y/z; `u.ah` unchanged — the old re-task never copied a heading either) and the identical CIRCLE mission (9, 40.0f, 55.0f, ah, 45, 30, −1.0f) is re-issued. In the multi-suspect model (PUR-02) `g_bk.pursuitVeh` is the seam's primary suspect vehicle, so the heli orbits the primary — the same target the ground seams steer by. When the pursuit ends, the branch stops firing and the anchor holds its last suspect position; there is no air handover (ground units re-anchor to the player at pursuit end to *park* — an airborne unit has no park point, and re-basing it to the player would reintroduce exactly what this item removes).
- **Manual / roaming requests — hold the dispatch anchor (flagged reading).** The Pursuit-page air row requests with `pursuit=false`, anchor = the officer's position at request. The proposal names no roaming fallback; PC's model has no player-following mode at all (its two ctors are dispatch-position and target-ped), so this context follows the dispatch-position ctor: the heli holds the point it was called to, however far the officer roams afterwards. This is the one interpretation call in the item — the alternative (keeping player-follow for manual requests) would have left the proposal's headline complaint in place for the only air request a player can actually make at a scene, and proof row 1 below untestable.

**One nuance, flagged, deliberately untouched:** the Pursuit page's manual air row passes `pursuit=false` even mid-pursuit, so a manually requested heli during a pursuit holds its request-point anchor rather than following the suspect; only the escalation auto-join heli is pursuit-flagged. Changing that row's flag would change the unit's pursuit identity (join counting, end-of-pursuit handling), which is outside this item's anchor-source scope.

**Scope held:** air spawn (300 m behind / +120 m), the CIRCLE mission's every argument (radius 55, heights 45/30, speed 40), the night spotlight leg in the same case (byte-identical), dismissal and the fly-out, the release distances, and every flag on the unit are unchanged. The header seam comment in `backup_pursuit.cpp` and the two stale passages in the living `BACKUP.md` note (the Air support paragraph + the Pursuit-page state table) were updated to match (documentation only; `BACKUP.md` is not in the source ZIP — same as items #1/#2/#4/#6).

## Gates

Fingerprint **5/5** · signature **PASS** · post-checks **PASS** · clean == incremental **byte-identical** (incremental recompiled exactly one unit: `backup_pursuit.cpp`) · host suite **160 passed / 0 failed** (unchanged — it covers the pure DLS decision functions, not the live backup air path; proof for this item is the hardware rows) · census **115, unchanged** (Check 9 / Check1 10 / Check2 96, delta 0 — no self-test call sites added, removed or moved). **Manifest diff vs the `1a8e5708` ZIP:** identical 76-entry list; contents differ in exactly **one file — `src/backup_pursuit.cpp`**; all 76 entries of the new ZIP verified byte-identical to the built tree.

## Hardware proof rows

1. Call air to a scene (Pursuit page → Air support, at a stop or a callout scene), then walk/drive ~100 m away — the heli stays over the scene, not over you. (Before this build it re-based to you at 60 m.)
2. In an escalated pursuit (the auto-join heli is up), the heli follows the suspect's movement — as the chase moves across the map, the orbit recentres on the suspect vehicle, not on your car.
3. Standing at the scene with the heli up, air behaves as before: same orbit radius/height, spotlight at night, dismiss fly-out unchanged.

## Deliverables (verified on disk)

- `lspdnx-6d409d4a.nro` — SHA-256 above
- `lspdnx-src-6d409d4a.zip` — SHA-256 `0f2ebcd033d5064b93f27ccc6eebb056921ebe4a19788e1a02854f84dcb4e4f0`, 889,943 B, 76 files
- This report at `docs/BACKUP-MECH-07-AIR-ANCHOR-REPORT.md` + root copy
