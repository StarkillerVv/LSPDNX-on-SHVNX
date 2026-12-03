# CFIX-6 — CF-6: the six custody reason-log lines (complete)

**Programme:** LSPDNX custody-chain audit fix chain (CF), fix
CF-6 (audit CC-F10 + the §9 instrumentation spec).
**Base:** `5d9c881647c372a273db97d2a224d53ec11499f9324aef4de1b893d18aea9941`
(CFIX-SCHED; reproduced byte-for-byte before the first edit).
**Candidate:** `774173dc3ece7129b994a85e4e1185f84526e1af5bfc22dafcc1ba7c92edf39f`
· 1,323,008 B · ModuleId `730aa36874b58f8d566efec587f61c008fd01cdc`.
**Source ZIP:** `lspdnx-src-774173dc.zip`, SHA-256
`193ea1e4ae44d4409f5315c33158530d2ffaea7b52e9c9b899912e8bf7735a41` —
every file verified byte-identical to the built tree.

> ⚠ **SIZE — verify by SHA-256, never by size.** This
> candidate is 1,323,008 B, unique at that size in the
> chain so far; the hash remains the only reliable
> distinguisher.

## Delta vs the CFIX-SCHED tree — exactly 1 file

- `src/custody.cpp` — log lines (+ one feed line) at the
  four remaining silent sites. No behaviour changes: every
  edit is a log/feed call placed immediately before a clear
  or release that already ran.

## The six lines, all landed

The audit's instrumentation spec named exactly six gaps;
two of them were specced to land inside earlier fixes of
this chain, and this candidate completes the set:

| # | Line | Site | Landed in |
|---|---|---|---|
| 1 | `custody dead name=<n> seed=<s> state=<st>` / `custody gone …` | supervision head clear | **this candidate** |
| 2 | `custody transport-gone name=<n> seed=<s>` | transport validation clear (E-01) | **this candidate** |
| 3 | `custody keeper-release name=<n> seed=<s> by=far\|time` | idle pair leg + cell-ring release | **this candidate** |
| 4 | `custody teardown n=<count>` | off-duty clear | **this candidate** |
| 5 | `wanted=cleared` on the booked line | `CustodyBookRecord` | CFIX-1 |
| 6 | `custody book-refused-place …` | the two booking places | CFIX-5 |

Plus CF-6's second half: a prisoner **death** at the
supervision clear now also posts a feed line —
"\<name\> died in custody". The nothing-*written* half of
the silent clears is deliberate and PC-shaped (PC creates
no custody entry for a death either); the nothing-*logged*
half was the defect (CC-P4 gap 1: "a prisoner dying in
custody leaves no trace in any log" — `CustodyClearEntry`
itself contains no log call, and still doesn't: the lines
live at the completing sites, in the audits' contract style
— one line per hand-off completion, the completing
condition named).

Details worth naming:

- Line 1 splits **dead** from **gone** on
  `IS_ENTITY_DEAD` vs not-exists, and carries the entry's
  state — the two halves of the clear finally read
  differently in stations.txt.
- Line 3's pair-leg line resolves name/seed through the
  persona (the booked prisoner's entry is long cleared —
  the booking *was* the handover), using `CustodyName`'s
  own fallback; `by=` names which arm of
  `CustodyBookKeeperDue` fired. The ring's release logs the
  same line with `by=far` (its only arm).
- Line 4 counts the entries at the moment the clear loop
  runs — after the transport fail has returned its
  prisoners to standing entries, since those are entries
  the loop is about to clear.

With PF-0 (pursuit reasons) and SF-1/SF-5 (stop reasons),
this completes end-reason coverage across all three
audited systems.

## Gates

- Base `5d9c8816` reproduced byte-for-byte before editing.
- Fingerprint audit 5/5; signature audit PASS; post-build checks
  PASS.
- Clean build == incremental build, byte-identical
  (`774173dc…` both ways).
- Host suite **182 passed, 0 failed**.
- Self-test census held (no Check call sites added/removed).
  Headline unchanged.

## Hardware rows (StarkillerVv's verdicts)

1. Let a prisoner die in custody (or kill him): the feed
   shows "\<name\> died in custody" and stations.txt
   carries `custody dead name=… seed=… state=…`.
2. Let a prisoner's ped despawn instead: stations.txt
   carries `custody gone …` for him, and no feed line.
3. Book a prisoner and walk away / wait out the minute:
   stations.txt carries `custody keeper-release … by=far`
   (walked away) or `by=time` (waited) when the pair is
   released.
4. Go off duty with prisoners in custody: stations.txt
   carries `custody teardown n=<count>` with the number of
   entries that were cleared.
5. A committed transport prisoner who dies before pickup:
   stations.txt carries `custody transport-gone …`.
