# CFIX-SCHED — PC court scheduling adopted (wall-clock publication)

**Programme:** LSPDNX custody-chain audit fix chain (CF), the
scheduling half of CC-F12 — built on StarkillerVv's ruling
(2026-11-16): **adopt PC scheduling**. Report name per the
relay: CFIX-SCHED. It lands after CF-10 in the chain, as
relayed (CF-10's filed stamp is its prerequisite in the
audit's ordering).
**Base:** `57dc923ea0b1aa69c290f5650938748fb321798920caeb4d27c12b8426075f40`
(CFIX-10; reproduced byte-for-byte before the first edit —
verified again standalone from its source ZIP during this
cycle).
**Candidate:** `5d9c881647c372a273db97d2a224d53ec11499f9324aef4de1b893d18aea9941`
· 1,318,912 B · ModuleId `17037196184eb54cece563e78331d1acc590151d`.
**Source ZIP:** `lspdnx-src-5d9c8816.zip`, SHA-256
`9ea32e530c06301030e7301b817424ca030abaa327bb89f0984ec71565c34a0b` —
every file verified byte-identical to the built tree.

> **SIZE — verify by SHA-256, never by size.** This
> candidate is 1,318,912 B, *smaller* than its base
> (1,372,160 B). The shrink is explained and verified, not
> a truncation: .text/.rodata are unchanged in placement,
> and the delta is exactly the RecordsSelfTest scratch
> arrays (3 × 0x4380) moving from .data to .bss under the
> test's new code shape — BSS occupies no file bytes. Both
> builds reproduce byte-for-byte; every gate below passed.

## The pinned requirement, stated plainly

**The publish stamp is an ABSOLUTE wall-clock time
persisted in the durable docket record** — PC's way.
Closing the game neither loses nor stalls a verdict: the
stamp is epoch seconds (UTC) written into the case's own
docket word at filing, it survives in the sealed chunk
store, and on the next boot any case whose publish time has
passed is already due — the publication poll (running once
per accumulated play second from `PlayClockTick`) processes
it within the first seconds of play, before the court page
can meaningfully be opened; the court press can also force
any single case immediately. The countdown is **not** on
the play clock. (Licence-consequence expiry is untouched
and stays on the play clock, per his scope note — the two
clocks were deliberately not harmonized.)

## Delta vs the CFIX-10 tree — 4 files

- `src/records.h` — `RecCase.publishAt`; the docket chain
  constants (11 chunks / 2816 words / layout V3); the
  docket's own assembly buffer; wall-clock + poll
  declarations; the GET_UTC_TIME probe flag.
- `src/records_computelink.cpp` — the wall-clock reader
  (GET_UTC_TIME + civil-date conversion), the hearing-delay
  draw, the filing-time stamp in `RecCaseAdd`, the 6-word
  pack/unpack, `CourtPublishPoll`, the due suffix on the
  court label, PlayClockTick's poll hook, and the
  RecordsSelfTest pins (civil math + publish roundtrips).
- `src/core.h` — `DocketStore` on its own 11-chunk chain
  and buffer (docket9/docket10 chunks added).
- `src/core.cpp` — the StoreTagsSelfTest docket chain-top
  pin (0x78 → 0x7A) inside the existing function.

## How it works

- **Authored at filing.** `RecCaseAdd` — the one funnel
  every filing passes — stamps `publishAt = wallNow +
  delay`, with LSPDFR+'s windows (CC-P4 C-5, upper bounds
  exclusive): **citations +2–9 minutes, charges +1–3
  days**. Probe-less RNG takes the window midpoint, the
  court's own fail-closed shape (`CompRnd`).
- **The wall clock** is the game's own `GET_UTC_TIME`
  native — verified in dev_ng before use
  (commands_clock.sch:133, hash `0x735e0c24346de543`; the
  SDK wrapper's hash matches dev_ng exactly) and **probed**
  via `nativeIsAvailable` before its first call, the tree's
  standing discipline. Its broken-down fields are validated
  (year 2020–2100, real month/day/hour ranges) before the
  civil-date conversion, so a garbage answer reads as "no
  wall clock" (stamp 0), never as a bogus date. The
  conversion (days-from-civil) is pure and pinned in
  RecordsSelfTest against known epochs (1970-01-01 → 0,
  2000-01-01 → 10957 days, 2026-11-16 → 20774 days).
- **Publication.** `CourtPublishPoll` runs once per
  accumulated play second: every pending case whose stamp
  has come up is processed by `RecProcessCase` — the same
  adjudicator the press has always used, so the verdict
  roll happens **at publication** with priors counted at
  that moment, exactly PC's division (hearing date authored
  at filing, guilt rolled at publication). Each publication
  posts a feed line ("Court: \<name\> — \<charge\>:
  GUILTY / NOT GUILTY / citation upheld"); a backlog
  publishing at once posts one count line instead, and at
  most 8 cases publish per poll so a long absence spreads
  over a few seconds rather than one frame of docket saves.
- **The press is PC's force-hearing.** `CompProcessCourtRow`
  is mechanically unchanged — pressing a pending row hears
  that case now, LSPDFR+'s Insert-key shape (cc2 §6.3). The
  pending list also shows the schedule now: each row's
  label gains " · due in 7m / 2h 05m / 2d 4h / now" beside
  CF-10's filed age.
- **Unscheduled cases self-heal.** A case filed while wall
  time was unavailable carries stamp 0; the poll stamps it
  (now + its window) when the clock appears. It can always
  be force-heard at the press meanwhile.

## Storage change (disclosed)

The publish stamp needed its own word per case: the case
record is 6 words now, so the docket chain grew 9 → **11
chunks** (tags 0x70..0x7A, files docket0..10-a/b.bin) with
its own assembly buffer, and the docket layout marker
moved V2 → **V3**. **Cases pending at upgrade do not
carry over** — a pre-SCHED docket does not assemble under
the new chain and is refused by the marker besides, so the
docket restarts empty on this build. This is the disclosed
builder pick the relay called for (the audit gives no
upgrade treatment), and it follows the RECCAP precedent he
already ordered ("we will delete every save next boot").
**The persons store is completely untouched** — people,
wanted flags, arrests, licence terms and the play clock
all survive; only the court docket resets.

## Gates

- Base `57dc923e` reproduced byte-for-byte before editing
  (and re-verified standalone during this cycle).
- Fingerprint audit 5/5; signature audit PASS; post-build checks
  PASS.
- Clean build == incremental build, byte-identical
  (`5d9c8816…` both ways).
- Host suite **182 passed, 0 failed**.
- Self-test census held (no Check call sites added/removed);
  RecordsSelfTest gained its pins *inside* the existing
  function (civil math, publish-stamp roundtrips at the
  3-case and full-432 batteries, chunk-boundary slots
  included). Headline unchanged.

## Hardware rows (StarkillerVv's verdicts)

1. **The pinned row:** file a **charge**, note its "due in
   …" on the Court page, **close the game past its publish
   window** (set the Switch clock forward a day if you
   don't want to wait), reboot and play: within seconds the
   feed posts the verdict line — the case is **already
   published**, with no court visit. Open Court: the case
   is gone from Pending and the outcome stands on the man's
   record.
2. File a **citation**: it publishes 2–9 minutes later
   while you play (feed: "Court: \<name\> — \<citation\>:
   citation upheld") — no CompuTeLink visit needed.
3. File a charge and press its Court row immediately: the
   hearing is forced at the press (result page as before) —
   it does not also publish later.
4. The Court pending rows show both stamps: " · filed …
   ago · due in …".
5. Boot with an existing persons save from the previous
   build: people/records intact; the Court docket starts
   empty (the disclosed format reset) — new filings schedule
   and publish normally.
6. A verdict that lands while you play applies its
   consequences then (fine on the case, licence
   suspension/revocation on the record + live persona) —
   check a traffic charge with a suspension chance.
