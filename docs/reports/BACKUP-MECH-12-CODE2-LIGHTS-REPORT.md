# BACKUP MECHANICS #12 — Code 2 backup: lights on, sound off

**Candidate:** `e14a5b1edafd6d504604445e17154b25711cc4a590ac6c2a37ef8018a784c414`
· 1,114,112 B · ModuleId `58ed002e18fef43d0d0eef173c3e2848af867cdf`
**Base:** `55b3ad46de9a9a1b123b73c9798febeb3c360e30038388e8b20f0b1ab2fc641a`
(item #11) — the untouched tree was clean-built first and
reproduced it byte-for-byte before any edit. Badge stays v0.9.4.

⚠ **Size collision:** 1,114,112 B is now **nine-way** among
delivered NROs (`52fe9d59`, `55b3ad46` — the base, `57fd04ce`,
`5ce3e2d9`, `6be8ac43`, `86e42630`, `b67dc0ba`, `e9838608`, and
this candidate). The SHA-256 is the only identity — verify it
before copying to SD.

Source-implemented only; nothing in this item is
hardware-proven yet.

## The ruling and the change

Per StarkillerVv's ruling, proposal #12 is adopted: a Code 2
backup unit no longer runs fully dark. It runs the **Ultimate
Backup model (UB-INI:55)** — lights on, sound off — for its
response, exactly as Code 3 already runs lights + sound through
the same natives. One file changed: `src/backup_pursuit.cpp`
(the spawn siren block in `BackupSpawnUnit`, plus the AI LIGHTS
header comment, which now states the new behaviour). The living
`BACKUP.md` was updated to match (documentation only, not in
the source ZIP — same as items #1/#2/#4/#6/#11).

At spawn, beside the untouched Code 3 block:

```cpp
} else if (u.code == 2 && g_p2n.setSiren && g_p2n.muteSirens) {
    VEHICLE::SET_VEHICLE_SIREN(veh, true);
    VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS(veh, true);
    u.sirenOn = true;
}
```

Both natives are the tree's own, already verified and already
called on this same vehicle class at this same site: Code 3's
block engages with `SET_VEHICLE_SIREN` and unmutes with
`SET_VEHICLE_HAS_MUTED_SIRENS` (`g_p2n.setSiren` /
`g_p2n.muteSirens` probes). `SET_VEHICLE_HAS_MUTED_SIRENS` is
`bSirenMutedByScript` — the G4-settled LSPDNX mute, the same
pin the player's DLS mute drives (dls_mem.cpp). No new native
was introduced.

**Gate asymmetry, deliberate:** Code 3 requires only the siren
probe (its unmute is conditional). Code 2 is gated on **both**
probes, because the mute IS the mechanic: engaging a Code 2
without the mute pin would make it *sound* — the opposite of
the model. If the mute probe ever failed to resolve, a Code 2
unit runs dark (the pre-#12 behaviour) rather than loud.

## The exact legs (scope)

- **Engages at spawn**, in `BackupSpawnUnit`, at the same point
  Code 3 engages — i.e. for the whole response: the drive-in,
  the arrival ramp, the enroute re-task/retry legs (they never
  touch siren state), and — like a Code 3 unit — a stop-context
  unit transferred into a pursuit keeps its engaged state
  through the hunt (lights on, sound off), because the pursuit
  branch never touches siren state either.
- **Boundary at the far end is the tree's existing one:**
  `u.sirenOn` carries the state, so the two siren-off legs that
  already serve Code 3 serve Code 2 unchanged —
  `BackupDeployUnit` (park/deploy: siren off before the crew
  steps out) and `BackupDismissUnit` (siren off before the
  drive-off). Nothing about arrival, parking, or posting
  changed.
- **Who is in scope:** any registry unit whose request carries
  Code 2 — the gate is on `u.code` only. Services are **not**
  affected in practice: every service request in the tree is
  made at Code 1 (ambulance/coroner/firetruck), so they stay
  dark as Code 1. Code 1 patrol requests stay dark. Code 3 is
  byte-for-byte untouched. The player's own car and all DLS
  behaviour are untouched.

## Cleanup — no lit-muted car left behind

Mid-response stand-down funnels through `BackupDismissUnit`
(player dismissal, the cannot-reach stand-down at the enroute
deadline, stop/EMS/pursuit dismissals): it kills the siren
first whenever `u.sirenOn`, so a dismissed Code 2 unit drives
off dark — the tree's existing handling, inherited by setting
the same flag Code 3 sets. Deploy likewise. The remaining
`BackupFreeUnit` edges that can release a vehicle without a
siren-off — the enroute driver-dead/gone free and
`BackupTeardownAll` (off-duty/death/boot hygiene) — are
exactly today's Code 3 edges, unchanged by this item: the
vehicle is handed back to the game via
`SET_VEHICLE_AS_NO_LONGER_NEEDED` with its siren state as-is.
Stated plainly rather than papered over: those paths are
whole-scene teardown/abnormal exits, not the dismissal path
this item was scoped to, and they behave identically for
Code 3 in the base build.

## Gates

- Fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** (both builds).
- Clean == incremental **byte-identical** (incremental
  recompiled exactly one unit: `backup_pursuit.cpp`).
- Host suite **160 passed / 0 failed**, unchanged — no battery
  was touched; the suite covers the pure DLS decision
  functions (the player's siren-state reads), not the live
  backup drive path. Proof for this item is the hardware rows.
- Census **115, unchanged** (Check 9 / Check1 10 / Check2 96,
  delta 0 — no self-test call sites added/removed/moved).
- ZIP manifest vs the `55b3ad46` ZIP: identical 76-entry list;
  contents differ in exactly **one file —
  `src/backup_pursuit.cpp`**; all 76 entries verified
  byte-identical to the built tree.

## Hardware proof rows (verdicts owed)

1. Request **Patrol Code 2** (Assist page): the unit arrives
   with its **lights flashing and NO siren sound** — the whole
   drive-in, including the final approach.
2. Request **Patrol Code 3**: full lights + sound, exactly as
   before this build.
3. Request a **Code 1** response (and, separately, an
   ambulance): fully dark, exactly as before.
4. Let the Code 2 unit arrive: once it has parked and the crew
   has posted, its **lights are off**.
5. Request Code 2 again and **dismiss the unit mid-response**
   (while it is still driving in): it turns away and drives
   off **dark** — no lit, muted car is left behind or drives
   off lit.
6. **FIRST-USE WATCH (standing instruction):** an AI Code-2
   car goes onto the stock siren show under the global DLS
   write. On this first hardware run, watch what its lights
   actually show — pattern sanity on an AI car under DLS
   (BACKUP.md's first-use watch for AI cars, now extended to
   the newly lit Code 2 cars). If the show is wrong for AI
   cars, that is a **finding for a follow-up order**, not
   something to fix inside this build.

## Deliverables (verified on disk)

- `~/workspace/lspdnx-e14a5b1e.nro` — SHA-256 above.
- `~/workspace/lspdnx-src-e14a5b1e.zip` — SHA-256
  `5c5aaf57a50f1c82e822bcb2857cde902a8c1ac5187278f847c47b05b251f424`,
  902,788 B, 76 files.
- This report, also at the tree root.
