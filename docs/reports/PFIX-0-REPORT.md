# PFIX-0 — PF-0: pursuit-end reason logging (instrumentation)

**Programme:** LSPDNX pursuit-endings audit fix chain (PF), fix PF-0 —
the §8 instrumentation of `PURSUIT-MASTER.md` / `pp3-verdicts.md`,
with the P-P4 recount folded in (10 resolve sites, not 11).
**Base:** `8e67a040c7af7ee32e57963d6e871feba80e84f36d26753ae21c7240dad466e2`
(RECCAP-360 tip; reproduced byte-for-byte before the first edit).
**Candidate:** `3f830eab694de382f77a42812d087e39032844829e279cabf6de67cfadf5240b`
· 1,359,872 B · ModuleId `d88b6aa23150aeccd0976ee348cb507c8b9d3580`.
**Source ZIP:** `lspdnx-src-3f830eab.zip`, SHA-256
`26389958b1ccf74b28d4335fc15d7341d3aa7ef686c53475c01a696036ee26ba` —
every file verified byte-identical to the built tree.

Size 1,359,872 B is unique among delivered NROs — no collision.

## Delta vs the `8e67a040` tree — exactly 1 file

- `src/backup_pursuit.cpp` — the reason enum + name table + the two
  log helpers; a `reason` parameter on the three funnels
  (`PursuitResolveSuspect`, `PursuitFinish`, `PursuitClosePursuit`);
  the reason supplied at all 10 resolve sites and all 3 global
  producers; boot-battery pins for the reason table.

## The fix (audit §8, verbatim contract)

Until now no pursuit ending named its reason anywhere: the feed
line's GivenUp variant is identical for all three of its triggers,
and PUR-14 had to be convicted by elimination for exactly that
reason. Now, through the pursuit file's own logger (`StopLogCp`):

```
pursuit resolve reason=<entry> ending <n>
pursuit end origin=<stop|callout> reason=<entry> ending <n>
```

- The **resolve line** is written once per suspect resolution,
  from inside `PursuitResolveSuspect`, and once per suspect from
  `PursuitFinish`'s loop for a global close (each carrying the
  global reason).
- The **end line** is written once per pursuit from inside
  `PursuitClosePursuit`, carrying the final suspect's reason
  (the D4 rule — the reason rides the same plumbing as his
  ending) or the global reason of a `PursuitFinish` close.
- **The reason is supplied at the resolution site, never derived
  from the ending** (audit rule 3): the funnels take it as a
  parameter, chosen by the site from the state it already holds.

The 12 reason values (9 per-suspect + 3 global), mapped over the
10 resolve sites + 3 global producers (P-P4 §7.1 recount):

| Site | Ending | Reason |
|---|---|---|
| `PursuitBailRollSurrender` claim | 1 | `claim-bail-roll` |
| Pass 1, ped not existing | 2 | `ped-gone` |
| Pass 1, custody entry arrested | 1 | `custody-gate` |
| Pass 1, detained upgrade | 1 | `detained-upgrade` |
| Pass 1, death | 3 (5 after PF-4) | `suspect-dead` |
| Pass 1, bailed surrender claim retry | 1 | `claim-exhaustion` |
| Pass 1, exhaustion surrender + claim | 1 | `claim-exhaustion` |
| Pass 2, no-visual 30 s | 2 | `no-visual` |
| Pass 3, surrender-hold claim retry | 1 | `claim-surrender` |
| Pass 3, boxed surrender + claim | 1 | `claim-boxed` |
| Pass 0, off duty → `PursuitFinish` | 4 | `givenup-off-duty` |
| Pass 0, officer dead → `PursuitFinish` | 4 | `givenup-officer-dead` |
| `PursuitEndFromCallout` → `PursuitFinish` | 4 | `givenup-callout-end` |

The callout-side chase endings keep logging through the callout
reason contract and are not duplicated; a stage-20 scene's
`chase-givenup` now has the pursuit's own `givenup-*` line under
it, naming which of the three triggers fired.

## Behaviour change

None. No ending, booking, counter or feed line changes — this is
instrumentation only, landed first because PF-2's booking tier
keys on its reason plumbing (the filing receives the reason
through `PursuitResolveSuspect`).

## Gates

- Base `8e67a040` reproduced byte-for-byte before editing.
- Fingerprint audit 5/5; signature audit PASS; post-build checks
  PASS.
- Clean build == incremental build, byte-identical
  (`3f830eab…` both ways).
- Host suite **182 passed, 0 failed**.
- Self-test census held: no Check call sites added or removed in
  `selftest.cpp` (the reason-table pins live inside the existing
  `PursuitLatchSelfTest` battery, the tree's own pattern).
  Headline unchanged.

## Hardware rows (StarkillerVv's verdicts)

1. End any pursuit each way (arrest claim, suspect lost, suspect
   dead, go off duty mid-pursuit): stations.txt shows one
   `pursuit resolve reason=… ending …` per suspect and one
   `pursuit end origin=… reason=… ending …` per pursuit.
2. Go off duty mid-pursuit: the lines read
   `reason=givenup-off-duty` — the trigger is named, not inferred.
3. Multi-suspect pursuit: one resolve line per suspect, one end
   line total.
