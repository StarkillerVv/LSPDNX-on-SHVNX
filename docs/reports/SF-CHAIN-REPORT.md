# SF CHAIN REPORT — traffic-stop audit fixes SF-1…SF-8

**Programme:** the three-audit fix chains (StarkillerVv's order,
2026-11-16: "Build the 3 audit fix one by one" — PF first, then
SF, then CF), one candidate per fix, stacked.
**Audit basis:** `~/workspace/lspdnx-parity-audit/stops/`
(STOPS-MASTER + ts1–ts4, incl. the TS-P4 verification pass and
its corrections C-1…C-4).
**Chain base:** `02740123bd0f756f0fb721675ce326ec1157a5cfb414e862d5a7e24453371967`
(PF chain tip; reproduced byte-for-byte before SF-1's first
edit).
**Chain tip:** `bc5cb42f8df8f584f9afc8e25170287eb0af29200e75aa03172462c973a370a6`
· 1,359,872 B · ModuleId `0121b052298c8cca17ec005c4aeb22562976b320`.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.**
> Every candidate in this chain (and the whole PF chain) is
> 1,359,872 B — a **fifteen-way** collision at the chain tip.
> Only the hash tells them apart.

## Every fix accounted for

| Fix | Audit | Verdict | Candidate |
|---|---|---|---|
| SF-1 book the refused-latch flee (+ G-1 log) | F-7 | **BUILT** | `b45ca51f` |
| SF-2 roll once per stop (ready-read latch) | F-11 + C-2 | **BUILT** | `a0d3ea37` |
| SF-3 filing honesty (spend + events key on filed) | F-1 + F-16 | **BUILT** | `1215436c` |
| SF-4 checkpoint force fence (observed stamp) | R-1 | **BUILT** | `739c9107` |
| SF-5 death split from target-lost (= G-2) | F-3 | **BUILT** | `de66c6bf` |
| SF-6 re-seat custody guard | F-12 | **BUILT** | `87287a97` |
| SF-7 testRefused cleared at StopEnd | F-2 | **BUILT** | `f1f6441c` |
| SF-8 null persona doesn't latch sober | R-2 | **BUILT** | `bc5cb42f` |

**Decisions owed: none.** No SF fix reached a behavioural
choice the audit left open; every correction the verification
pass issued (C-1…C-4) was folded into the build it corrected.
Per-fix reports: `docs/SFIX-1-REPORT.md` … `SFIX-8-REPORT.md`.

## The stack

| Step | Candidate SHA-256 | ModuleId | ZIP SHA-256 |
|---|---|---|---|
| SF-1 | `b45ca51fdecb5cdddcb946b6ac0ce5bb405c6777faaca2850128eba30c7d9029` | `7174e259b0e5a4e47714724f597d22a8a58b8263` | `2f9916aa7abf24ab0789b97d3e1ffc4c35d7b6ce35a6851b4405f84f182fe1db` |
| SF-2 | `a0d3ea37dad13bba272af760ca7d78fd10c3d34d3706aa90736a85229d2f56fa` | `d1f4786212d5ec0a28c755b03fcf49042810be70` | `8bab2d9b482d9730723747777ee34dcd242ed6176488de5afa9d1b85ed8e5fd6` |
| SF-3 | `1215436c15df03272e15c6993bc413bb1eefa51e02244e07588f79f94b5305da` | `567f9374d80e06719d2d960d6af0db3f2b2c595e` | `e6b2677abeca9f65ec76ee0294160f2bcfd873f8f390e297a87900138c7c493c` |
| SF-4 | `739c9107641d9b054a8d572010c95f23e98e26eaeb2ebbd19eb44965cf4cacea` | `08b23931e886759acf4a30e144749bae2bdb3cbb` | `c6f946ad5395af51a350171c7619ca27e4134dc2a46ab3bc3db96e81ec480cfa` |
| SF-5 | `de66c6bf0754ba2a5c23ef8363a38f607812e89fcc54e1a1243e7e448e2c5b7d` | `4f01ebed826901b0da68b9e45d24fdc0afd3554b` | `bb7ee16f26d77fa2f5f2b314bf59ddfafa9ef7d557dba9b5b6bf2ffcde426c78` |
| SF-6 | `87287a979e089af0d42a59f2c5bdf674b70587afa589841953eee2565ce10bb0` | `cda72485de29f5b818bdc7267386df40ca8baf30` | `b735553e4e524c52139eb0dbf527fced97010116ca6c8ef08643d08bf27924ab` |
| SF-7 | `f1f6441cf580474c6cd7208a9053cca78d212bc8e14219562ebaaa04daca04a9` | `01cc1cc432eaeb3552465e833c753f912613e292` | `d49fa2892236a4fc81bdf0dd65e77c611c3b21189afe39709008ccd34baba707` |
| SF-8 | `bc5cb42f8df8f584f9afc8e25170287eb0af29200e75aa03172462c973a370a6` | `0121b052298c8cca17ec005c4aeb22562976b320` | `8abb2f5f20de51183ec5decfcbaab4f6490b2cb0f93aa97d8cfd352197d02f65` |

Every step: previous tip reproduced byte-for-byte first;
fingerprint 5/5; signature audit PASS; post-build checks PASS;
clean == incremental byte-identical; host suite **182/0**;
self-test census held; headline unchanged.

## What changed, in one line each

- **SF-1** — a flee the pursuit refused to latch now books
  evading + wanted through the pursuit's own unlatched
  writers, and the refusal is logged on all five flee-car
  paths (G-1 closed). Owned asymmetry (TS-P4 C-1): the
  refused booking is *more* than a taken-latch lost ending
  books — both writes at refusal, versus the taken latch's
  split by ending. His order covers it; the report says so.
- **SF-2** — the scenario roll runs once per stop: arrivals
  arm only while `scenarioRolled` stands false, and the
  latch sets inside the roll **only on a ready-persona read**
  (C-2) — an ungenerated persona's residual-only roll never
  latches, so that driver is still judged once known.
- **SF-3** — the ticket spends only when something filed;
  `EV_TICKET`/`EV_OFFENCE` fire for the **filed** set; a
  fully-refused filing leaves the selection standing for a
  retry. The shared seam fixes the contact ticket too.
- **SF-4** — impairment truth an encounter has read is
  stamped on the persona (`impairObserved`); the checkpoint
  force skips stamped drivers. `PersonaForceImpairment` and
  the DUI callout's own bias are untouched.
- **SF-5** — a driver who dies mid-stop ends with
  `stop end cause: driver dead` in the log and "Driver
  deceased" in the feed, before the same `StopEnd(kStopLost)`
  (G-2 closed; no enum or EV change).
- **SF-6** — the re-seat guard gains `!CustodyHasEntry`.
- **SF-7** — StopEnd's zero block clears `testRefused`
  beside its siblings; the X-1 contact→stop transfer is
  untouched.
- **SF-8** — a null persona no longer latches sober;
  unlinked subjects re-ask on the next press, like unready
  ones.

## Disclosed picks

1. **SF-2 latch placement:** TS-P4 described the latch as set
   "beside the hook's roll call", but the hook cannot see
   whether the roll's read was ready — and C-2 makes
   readiness the condition. The latch sets inside
   `StopScenarioRoll` at the read. Same semantics; the only
   seam where C-2 is implementable. (SFIX-2 report.)
2. **SF-4 fence placement:** the fence sits immediately
   before the force call, after the incidence roll and bands
   — the literal spec ("skips the force when the stamp
   stands"); dice consumption for unstamped drivers is
   byte-for-byte the shipped sequence. (SFIX-4 report.)

## Explicitly NOT built (per the brief / audit)

- **F-13 `towed` state** — set aside by the audit itself: no
  impound state exists in LSPDNX, PC has none either (its tow
  ends in `car.Delete()`), and no consumer would read the
  flag. Nothing built.
- **F-8(b) checkpoint siren-off disarmament** — recorded by
  the audit as a fail-safe-dead shape with no behavioural
  fix (TS-2 §3). Nothing built.
- **F-6 warning beat** — a design option the audit recorded,
  not a fix. Nothing built.

## Hardware rows (per fix; StarkillerVv's verdicts)

Collected from the SFIX reports:

1. **SF-1** — wanted driver flees the walk-up with the
   pursuit pool full: stations.txt shows
   `scenario=flee car (no pursuit latch)`, his record gains
   the evading charge and the wanted flag; the next stop's
   roll treats him as wanted. Ordinary latching flees are
   unchanged (no double-booking).
2. **SF-2** — a compliant driver repositioned repeatedly
   never flees on a later walk-up; a wanted driver still
   flees at the first; a never-walked-up stop still rolls at
   its first walk-up after a reposition; a custody-claimed
   then released driver can still be rolled.
3. **SF-3** — normal tickets unchanged; a full-docket issue
   refuses *without* spending (selection standing, retry
   files); partial filings journal only what filed.
4. **SF-4** — a previously tested driver detained at a
   checkpoint tests the same number; a checkpoint-first
   driver still gets incidence seeding; the DUI callout
   driver still tests impaired.
5. **SF-5** — a driver killed mid-stop: feed "Driver
   deceased" + the death line in stations.txt; a despawn
   still ends silent as target lost.
6. **SF-6** — a custody-claimed driver is not warped back
   into the stop car mid-escort; collision ejection re-seat
   unchanged.
7. **SF-7** — a refusal in one stop does not pre-arm the
   refusal offence (or the checkpoint exclusion) in the
   next; the contact→stop refusal transfer still lands.
8. **SF-8** — under persona-pool pressure, an unlinked
   driver no longer tests a locked 0.00 all stop; once a
   slot frees, a repeat test reads his real number.

## Next

CF chain (custody) builds on this tip, `bc5cb42f`.
