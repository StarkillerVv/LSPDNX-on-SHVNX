# PFIX-5 — PF-5: bail blip re-points to the ped

**Programme:** LSPDNX pursuit-endings audit fix chain (PF), fix PF-5
(audit §6.2; P-P4 §5.1 guard correction folded in).
**Base:** `3c1e2b7d88d1e913f001d6f8d81edb6f090681692766cb91cf099a8dc6d30952`
(PFIX-4; reproduced byte-for-byte before the first edit).
**Candidate:** `137f2330067c28200be1ca640452075d940fdc370f4a90bb3a763258ad93f8dd`
· 1,359,872 B · ModuleId `88c529ee5df4e4e553c755430d196b98236b67fb`.
**Source ZIP:** `lspdnx-src-137f2330.zip`, SHA-256
`a10f342aa0852b54757e546f61efabeb91d7f23cea17b3c6cbef1a7284e4f10d` —
every file verified byte-identical to the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.**
> 1,359,872 B is now a **six-way** collision (`3f830eab` /
> `b15176f3` / `f79af273` / `7842b623` / `3c1e2b7d` / this one).
> Only the hash tells them apart.

## Delta vs the PFIX-4 tree — exactly 1 file

- `src/backup_pursuit.cpp` — the blip re-point inside
  `PursuitBailSuspect`. Nothing else.

## The defect (convicted)

The suspect blip is created on the **vehicle** at the latch
(`ADD_BLIP_FOR_ENTITY(veh)`), and `PursuitBailSuspect` contained
no blip code at all — after the bail, the red mark stayed on the
abandoned car for the entire foot phase while the man ran. The
panel's "ON FOOT" tag knew; the map lied. PC's chase blip reads
the suspect's in-vehicle state — the mark follows the ped.

## The fix

Inside `PursuitBailSuspect`, after the bail state is set:

1. `StopRemoveBlip(s.blip)` — the remover every resolve already
   uses;
2. `ADD_BLIP_FOR_ENTITY(s.ped)` — the native already used on a
   ped in this file (the partner blip), with the latch's own
   `BlipGraveyardForget` so the janitor never condemns the new
   live handle;
3. `PursuitSuspectBlipFace(s, idx == u.primary)` — the rank face
   restored (primary's flashing wanted star / secondary's dot).

The whole re-point is wrapped in an explicit `if (s.blip)`
(P-P4 §5.1's correction: the remove and the re-face self-guard,
but an unconditional re-add would have **created** a blip for a
passenger at his bail — passengers deliberately carry none,
`s.blip == 0`, and still carry none after this fix). All
downstream consumers are handle-based and unchanged: the resolve
removes the blip the same way, and the D3 primary handover
re-faces it the same way, now on the ped.

## Gates

- Base `3c1e2b7d` reproduced byte-for-byte before editing.
- Fingerprint audit 5/5; signature audit PASS; post-build checks
  PASS.
- Clean build == incremental build, byte-identical
  (`137f2330…` both ways).
- Host suite **182 passed, 0 failed**.
- Self-test census held (no Check call sites added/removed).
  Headline unchanged.

## Hardware rows (StarkillerVv's verdicts)

1. Bail a suspect out: the red mark moves from the car to the
   running man at the bail and follows him on foot; the car is
   left unmarked.
2. Primary suspect bails: his mark keeps the flashing wanted
   star on foot. A secondary's mark stays the steady dot.
3. A passenger bails: he still has **no** blip (only the driver's
   mark exists, now on the driver).
4. Arrest/exhaustion on foot: the ped blip is removed at the
   resolve exactly as the vehicle blip was.
