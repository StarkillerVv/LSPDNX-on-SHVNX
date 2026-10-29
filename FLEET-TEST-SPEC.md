# Fleet test — automated per-car DLS verification (spec, 2026-10-18)

StarkillerVv's idea (2026-10-18, after the Interceptor vfail): an automated
per-car fleet test inside the plugin — his save spawns him in a police
Stanier, so a test can work its way through every fleet model applying
stages. It would have caught the rate-220 verify gate in ONE run, because
it exercises every setting id's verify instead of only the cars he happens
to drive. This spec is ready to build as its own NRO change, on top of the
c788fce0 build (stage-feed + buffer + rate fix, NEXT-NRO.md §1–3). No part
of it is built yet.

## Why two layers (the bug class decides)

The Interceptor failure lived in the TABLE layer, not the car layer:
`DlsMemVerifyBlock` rejected setting 2 before any car-specific code ran.
A spawn-only test that reports "stage didn't change" per car re-creates
the original ambiguity (verify? config? spawn?). Split it:

### Layer 1 — table verify sweep (no cars, no writes)

Once the boot scan finishes (`g_dlsMem.finished && found`), iterate the
nine unique fleet settings `kSigIds = {1,2,4,5,6,7,8,12,13}`:

- `block = DlsMemBlockFor(id)` (found block preferred, pitch-derived
  otherwise — derivation is exactly what needs exercising).
- Call `DlsMemVerifyBlock(id, block)` DIRECTLY — never via
  `DlsMemApplyMode`. ApplyMode latches a failed id into
  `g_dlsMemIdState[id] = 2` for the whole session; a diagnostic must not
  poison the engine it is testing.
- Record per id: block address, found-vs-derived, verify pass/fail,
  WHICH check failed (header count / header id / colors — and for colors
  the first mismatching light index, got vs want), and the rate word at
  header +0x2C (`kDmRateOff`, diagnostics only since the c788fce0 fix).
- Expected rates from run 6.1 captures (NEXT-NRO.md §3):
  1→220, 2→200, 4→180, 5→150, 6→200, 7→220, 8→150, 12→200, 13→220.
  A rate mismatch is a warning line, not a failure (live read wins).
- Snapshot-buffer hygiene: VerifyBlock loads the candidate block into
  `g_dlsMemSnap` and the engine's restore path trusts
  `g_dlsMemSnapId/g_dlsMemSnapValid`. Run the sweep BEFORE any stage has
  been applied in the session, or save/restore the snap id+valid flag
  around it and re-verify the active id afterwards. Do not skip this —
  a sweep that corrupts the live snapshot turns a diagnostic into a
  restore bug.

Layer 1 alone catches the entire rate-gate class for every id in one boot.

### Layer 2 — per-model spawn + stage walk (the DLS fleet census)

For each of the 16 models in `kDlsModelSettings`:
police, police2, police3, police4, sheriff, sheriff2, pranger, fbi,
fbi2, ambulance, firetruk, policet, policeb, policeold1, policeold2,
riot — plus riot2 as a 17th, spawn-only census line (see below).

1. Spawn through the same machinery the garage preview/Take uses (model
   request → load wait → create). Record spawn success/failure PER MODEL.
2. Resolve the model's setting id via `DlsSettingIdForModel` and its
   config via `DlsResolve` (record source: SD / embedded / none).
   Expected mapping: police 13, police2 1, police3 2, police4 1,
   policeb 6, policeold1 5, policeold2 8, sheriff 13, sheriff2 1,
   fbi 12, fbi2 12, riot 1, pranger 1, ambulance 4, firetruk 7,
   policet 5.
3. **riot2 (the RCV) is a special case, settled by StarkillerVv
   (2026-10-18): the model is absent from the port because its DLC
   isn't loaded** — vehicle streaming registration is boot-time and a
   plugin cannot register models, so no plugin code can spawn it. It
   IS in the original-14 garage roster, which is exactly his earlier
   "couldn't spawn all the cars": the RCV row shows no preview and Take
   can't spawn it; the other 13 roster cars are real. The fleet test
   therefore gives riot2 a spawn-only census line expecting LOADFAIL,
   NOT counted in the 16-model PASS score, and no DLS setting question
   attaches to it (it also has no `kDlsModelSettings` entry). The
   garage row stays — his list verbatim; if the port ever loads the
   model, the row starts working on its own.
4. With the siren engaged (muted is fine — the write path doesn't care),
   apply stage 1 then stage 2 through the normal `DlsMemSync` desire
   path, hold each ~1 s, then return to stage 0 (restore). Record per
   model: applies/restores deltas and vfail delta from the live counters.
5. Delete the test car before the next model; at the end, restore the
   player's original vehicle/state (he starts in a Stanier — return him
   to a Stanier, duty state untouched).

Trigger: manual only — a menu row (DLS page: "Fleet test") or a boot
flag file in settings/. Never automatic at boot: it spawns/deletes
vehicles and drives the siren.

## Report

One file, `lspdnx-fleettest.txt` via scriptSaveFile (same 64 KiB cap
discipline; the full report is ~40 short lines, no cap risk):

```
FLEETTEST table scan=found blocks=9
id=1 block=0x... src=found verify=OK rate=220
id=2 block=0x... src=derived verify=OK rate=200
...
model=police3 spawn=OK setting=2 cfg=SD apply12=OK restore=OK
model=riot2 spawn=LOADFAIL (expected: DLC not loaded in port) census-only
model=... spawn=FAIL ...
FLEETTEST result: table 9/9, models 16/16 spawn+stages, riot2 LOADFAIL expected
```

Plus one feed line at completion (pass count / first failure name) —
single post, not a banner.

## What this does NOT do

- No visual/lamp judgments — lamp identity stays the separate
  screenshot-driven mapping pass. This test proves verify + spawn +
  apply + restore per car; eyes still own choreography.
- No new write paths: Layer 2 uses only the existing stage application
  and restore contract (§6). Layer 1 writes nothing at all.
- Not a recurring/automatic check — one manual run per build is the
  point; it belongs in the hardware-check list next to the self-test.

## Build order note

Land it AFTER the c788fce0 Interceptor retest confirms rate=200 /
vfail=0 on police3 — if that retest surprises, the diagnosis changes
first. The sweep's per-check failure detail (which check, which light)
is the part to keep even if the spawn layer gets cut for scope.
