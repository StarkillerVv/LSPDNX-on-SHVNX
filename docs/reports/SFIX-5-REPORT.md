# SFIX-5 — SF-5: death split from "target lost"

**Programme:** LSPDNX traffic-stop audit fix chain (SF), fix SF-5
(audit F-3, which is also instrumentation gap G-2).
**Base:** `739c9107641d9b054a8d572010c95f23e98e26eaeb2ebbd19eb44965cf4cacea`
(SFIX-4; reproduced byte-for-byte before the first edit).
**Candidate:** `de66c6bf0754ba2a5c23ef8363a38f607812e89fcc54e1a1243e7e448e2c5b7d`
· 1,359,872 B · ModuleId `4f01ebed826901b0da68b9e45d24fdc0afd3554b`.
**Source ZIP:** `lspdnx-src-de66c6bf.zip`, SHA-256
`bb7ee16f26d77fa2f5f2b314bf59ddfafa9ef7d557dba9b5b6bf2ffcde426c78` —
every file verified byte-identical to the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.**
> 1,359,872 B is now a **twelve-way** collision. Only the
> hash tells them apart.

## Delta vs the SFIX-4 tree — exactly 1 file

- `src/ped_menus.cpp` — the target-lost trigger in
  `PulloverTick`'s active-stop supervision: death is tested
  separately inside the same ending branch.

## The defect (convicted, F-3)

`drvOk` folded existence and `!IS_ENTITY_DEAD` into one bool,
so a driver killed mid-stop (a crash during the follow, a
third party's violence) ended under the same
`StopEnd(kStopLost)`, the same stats bucket and the same
silence as a despawn — unrecoverable after the fact from the
log. PC's `EndTrafficStop` takes the ending as a parameter
precisely because the caller knows why. The audit classified
the *despawn* half of `kStopLost` PLAYS and the *death* half
FIXABLE, on the strength of the split alone.

## The fix

At the one call site, before the unchanged
`StopEnd(kStopLost)`: if the driver exists and
`IS_ENTITY_DEAD` holds, the stop first writes
`stop end cause: driver dead` to stations.txt (`StopLogCp`)
and posts the feed line **"Driver deceased"**. Nothing else
moves:

- no enum change — `kStopLost` remains the machinery's word
  for "the stop's subject is gone", and the custody-of-the-
  scene story (a stopped driver who dies is handled by the
  custody/EMS layers, not the stop layer) is untouched;
- no EV contract change — `EV_STOP_END` still carries reason
  5 for both halves, as the audit specced;
- vehicle loss and driver despawn reach the same ending
  exactly as before, now distinguishable in the log by the
  *absence* of the death line.

## Gates

- Base `739c9107` reproduced byte-for-byte before editing.
- Fingerprint audit 5/5; signature audit PASS; post-build checks
  PASS.
- Clean build == incremental build, byte-identical
  (`de66c6bf…` both ways).
- Host suite **182 passed, 0 failed**.
- Self-test census held (no Check call sites added/removed).
  Headline unchanged.

## Hardware rows (StarkillerVv's verdicts)

1. Kill a stopped driver mid-stop (or let a crash do it): the
   feed shows **"Driver deceased"**, the stop ends, and
   stations.txt carries `stop end cause: driver dead` for
   that stop.
2. A driver who despawns mid-stop (drive the scene far away
   and back): the stop still ends as target lost, with **no**
   death line in the log and no feed line.
3. Ordinary stops (release, citation, arrest funnel) end
   exactly as before.
