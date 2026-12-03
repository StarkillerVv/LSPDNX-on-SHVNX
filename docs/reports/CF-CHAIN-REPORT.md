# CF CHAIN REPORT — custody-chain audit fixes

**Programme:** the three-audit fix chains (StarkillerVv's order,
2026-11-16: "Build the 3 audit fix one by one" — PF, then SF,
then CF), one candidate per fix, stacked. This is the third
and final chain.
**Audit basis:** `~/workspace/lspdnx-parity-audit/custody/`
(CUSTODY-MASTER + cc1–cc4, incl. the CC-P4 verification pass
and its corrections C-1…C-5, folded into the builds they
correct).
**Chain base:** `bc5cb42f8df8f584f9afc8e25170287eb0af29200e75aa03172462c973a370a6`
(SF chain tip; reproduced byte-for-byte before CF-1's first
edit).
**Chain tip:** `774173dc3ece7129b994a85e4e1185f84526e1af5bfc22dafcc1ba7c92edf39f`
· 1,323,008 B · ModuleId `730aa36874b58f8d566efec587f61c008fd01cdc`.

> ⚠ **Verify by SHA-256, never by size.** Sizes moved during
> this chain (1,359,872 → 1,368,064 → 1,372,160 → 1,318,912 →
> 1,323,008) as structs grew and compiler placement shifted;
> several candidates share a size. Only the hash tells them
> apart.

## Every fix accounted for

| Fix | Flag | Verdict | Candidate |
|---|---|---|---|
| CF-1 booking clears wanted | CC-F1 | **BUILT** | `92c909d4` |
| CF-2 booking stamp for the F-1 poll | CC-F2 | **BUILT** | `a64a5ec4` |
| CF-3 deferred arrest count | CC-F3 | **BUILT** | `a6ed7244` |
| CF-4 pending-only dedupe | CC-F4 | **BUILT** | `ae52f143` |
| CF-5a deliver-in-place returns, no booking | CC-F7 | **BUILT** | `f8aaf8ac` |
| CF-5b refused booking cannot hand over | CC-F5 | **BUILT** | `f8aaf8ac` |
| CF-10 court identity (filed stamp) | CC-F12 (identity) | **BUILT** | `57dc923e` |
| CFIX-SCHED PC scheduling adopted | CC-F12 (scheduling) | **BUILT** (his ruling, mid-chain) | `5d9c8816` |
| CF-6 six custody reason-log lines | CC-F10 + §9 | **BUILT** | `774173dc` |
| CF-7 keeper `far` from the pair | CC-F13 | NOT BUILT — outside the brief's enumeration (below) | — |
| CF-8 tackle ragdoll completion | CC-F14 | NOT BUILT — outside the brief's enumeration (below) | — |
| CF-9 booking-start force-release | CC-F6 | NOT BUILT — outside the brief's enumeration (below) | — |

**Decisions owed: none.** The one ruling this chain needed —
court scheduling — was asked, decided ("adopt PC
scheduling"), and built as CFIX-SCHED. Per-fix reports:
`docs/CFIX-1-REPORT.md` … `CFIX-6-REPORT.md`,
`CFIX-10-REPORT.md`, `CFIX-SCHED-REPORT.md`.

**On CF-7 / CF-8 / CF-9:** the audit names them as fixes and
CC-P4 verified their seams, but the build brief for this
chain enumerated CF-1…CF-5, CF-10, the log lines and (by
relay) SCHED only. They are small, self-contained, and
unbuilt — flagged here and in the delivery message so they
can be ordered as a follow-up chain rather than silently
dropped or silently added. Their shapes, for the record:
CF-7 measures the keeper's `far` from the booked pair's
position instead of the dropoff point (custody.cpp idle
leg; the pure rule and its pin are untouched); CF-8 makes
the tackle completion read the in-tree-probed
`IS_PED_RAGDOLL` with a hard cap at `e.at + 4000`; CF-9
makes a booking start force-release a live booked pair
(the idle leg's release block) instead of refusing.

**Held / set aside, untouched per the audit and the brief:**
CC-F9 (recycled-handle witness — HELD, do not touch);
CC-F8 (booking before the walk-in — set aside, PC-shaped);
CC-F11 (no entry expiry — set aside, PC parity); CC-F12's
arrest-link half (not buildable at this size — no common
provenance token exists to stamp; recorded as the remaining
gap after CF-10).

## The stack

| Step | Candidate SHA-256 | Size | ModuleId | ZIP SHA-256 |
|---|---|---|---|---|
| CF-1 | `92c909d4e9fd27e20741c9207400ed18c80078e4f56d841e531397d00038ada8` | 1,359,872 | `e6cbaaf38132142365ce3a891701b4175a1ce240` | `d9fd15af3f45a1d52b7d654527fa25078dacf7bd618a3c4954f9665d508fa3e6` |
| CF-2 | `a64a5ec4b0e3da262924890dd38527e937fc450ae4c93c31989cdd6450973c53` | 1,359,872 | `1a2516251729a66d0a4f81391ee40fdc0e3dee66` | `ac7e00873066417d44aa9775b58f151695b91587f74342d8742fce0c04cf57d6` |
| CF-3 | `a6ed724456b56621b7b616dbc9876912dca36ae313046fcf71652435154587c3` | 1,368,064 | `7c7c080ae1b5ae0339693206646d1f819df260d4` | `66547db3c0f948644ff2902b22cba796d0280161c067e119a136d1cd2fd6f5cf` |
| CF-4 | `ae52f1435258cfd4aa5881a55dc6ad122ae07e821485497c63e1e15860f070fe` | 1,368,064 | `8d4fca4718cebd51c4903df897c1e0bff7dc22e2` | `6b565775351de049f5b337f21fa80361a7f17c6b30e15551122d68fabd6e3fa0` |
| CF-5 | `f8aaf8ac9c477d2d7e248eb29ed21f724f86f2e853cadaebc56a0406845fb3e2` | 1,372,160 | `0635137375124cb9d02066a9bc3c72b3344adce2` | `8c4b57d6222cae308b53f94d68f85a8016d3966bda7b5e868eb509a06d493e96` |
| CF-10 | `57dc923ea0b1aa69c290f5650938748fb321798920caeb4d27c12b8426075f40` | 1,372,160 | `03361c9d7930be3036f1b7e5c83474fb60469bad` | `2682a1268441095673c51b4f8eaabdb7d4fb8984c7979c46c15ccfbf555b99cd` |
| CF-SCHED | `5d9c881647c372a273db97d2a224d53ec11499f9324aef4de1b893d18aea9941` | 1,318,912 | `17037196184eb54cece563e78331d1acc590151d` | `9ea32e530c06301030e7301b817424ca030abaa327bb89f0984ec71565c34a0b` |
| CF-6 | `774173dc3ece7129b994a85e4e1185f84526e1af5bfc22dafcc1ba7c92edf39f` | 1,323,008 | `730aa36874b58f8d566efec587f61c008fd01cdc` | `193ea1e4ae44d4409f5315c33158530d2ffaea7b52e9c9b899912e8bf7735a41` |

Every step: previous tip reproduced byte-for-byte first;
fingerprint 5/5; signature audit PASS; post-build checks PASS;
clean == incremental byte-identical; host suite **182/0**;
self-test census held; headline unchanged. Two disclosed
exceptions to "census held" in spirit, both inside existing
check functions per the tree's own pattern: CF-2's end-reason
count pin (42 → 43, the appended reason) and the
StoreTagsSelfTest docket chain-top pin (SCHED's 11-chunk
chain) — no call sites added or removed anywhere.

## What changed, in one line each

- **CF-1** — booking clears `wanted` on the durable record
  (the booking's own save) and the live persona (direct
  field write via `RecLivePersona`, CC-P4 C-1); the booked
  line gains `wanted=cleared`. Arrest and release clear
  nothing — an unbooked release cannot launder the flag.
- **CF-2** — `CustodyBookRecord` writes a last-booking stamp
  {seed, at}; F-1 Prison Transport's stage-2 poll ends
  arrest-success only when the stamp names the claimed
  prisoner at/after the claim, else on the new
  `prisoner-not-booked` ending. EV_BOOKED was rejected on
  evidence (32-slot ring, no cursor).
- **CF-3** — a charges-less booking stamps `bookedUncounted`
  (bit 24 of persons word 1 — no format change); the first
  later charge filing performs the deferred `arrests + 1`
  and clears it. Decision 1 itself untouched.
- **CF-4** — filing refuses a **pending** (seed, kind, idx)
  twin at the funnel; the pickers post "Already on file:
  …". Decided cases never block a new filing. Priors can no
  longer be manufactured by re-presses.
- **CF-5** — deliver-in-place is gone: a twice-stuck
  transport fails and returns its prisoners unbooked beside
  the van. And a booking that cannot write returns before
  its clear: modes 0/1 re-gate before the teleport (abort
  with the starts' refusal line), mode 2 routes a refused
  prisoner to the return path instead of the walk-out.
- **CF-10** — every case carries its filed play-clock stamp
  (packed into the state word's spare bits — no layout
  change), shown as a filed age on the court list.
- **CFIX-SCHED** — publication is scheduled on the
  **wall clock**: the hearing is authored at filing
  (citations +2–9 min, charges +1–3 days) as an **absolute
  epoch stamp in the durable record**; a per-second poll
  processes due cases through the unchanged adjudicator.
  **Closing the game neither loses nor stalls a verdict** —
  a case whose time came up while the game was closed is
  due at the first poll after boot. The court press is now
  PC's force-hearing. Licence expiry stays on the play
  clock (his scope note). The docket format reset at this
  step (11 chunks, layout V3) is disclosed in the SCHED
  report; persons are untouched.
- **CF-6** — the six custody reason-log lines are complete
  (dead/gone split at the supervision clear, transport-gone,
  keeper-release by=far|time, teardown count, plus CF-1's
  wanted=cleared and CF-5's book-refused-place), and a
  custody death posts a feed line.

## Disclosed picks

1. **CF-2's new end reason** (`prisoner-not-booked`,
   appended; count 42 → 43): the audit specified the ending's
   family and outcome class, not an enumerator; no existing
   reason names it honestly. PF-4 precedent.
2. **CF-3's one-bit bound:** two charges-less bookings
   before any filing owe one deferred count between them —
   the audit's named shape (the debt is not derivable any
   other way).
3. **CF-5's invite:** the charges-less feed invite now posts
   only on a completed booking, not on a refusal (the entry
   survives for the retry instead).
4. **SCHED's upgrade treatment:** pending cases at upgrade
   do not carry over (docket format change; the audit gives
   no treatment, the relay made it a builder pick, and the
   RECCAP wipe precedent covers it). Persons survive.
5. **SCHED's publication pacing:** at most 8 publications
   per one-second poll, and a multi-case backlog posts one
   count feed line rather than one line per case.
6. **Process note:** a service restart mid-CF-2 wiped `/tmp`
   (including the original candidate script). The CF-1 base
   was re-proven by building its delivered source ZIP
   standalone (byte-identical), a tree diff confirmed the
   CF-2 delta was exactly its five files, and the candidate
   script now lives durably at `~/workspace/auditfix/`.
   No candidate was lost or rebuilt differently.

## Hardware rows (per fix; StarkillerVv's verdicts)

Collected from the CFIX reports:

1. **CF-1** — a booked wanted man stops auto-fleeing at
   future stops (`wanted=cleared` on his booked line); a
   released-unbooked wanted man still flees.
2. **CF-2** — Prison Transport booked = arrest ending;
   released or dead prisoner = `prisoner-not-booked`,
   never arrest-success; an unrelated booking doesn't end
   the call.
3. **CF-3** — book charges-less, file a charge after: the
   Arrests count lands at the filing; citations never
   trigger it; the owed count survives a save/reload.
4. **CF-4** — re-pressing a pending charge/citation row
   posts "Already on file" and files nothing twice; after
   a decision the same act files normally.
5. **CF-5** — a twice-stuck transport returns its prisoners
   unbooked beside the van (no Arrests written); a
   full-store transport delivery leaves the refused
   prisoner a live entry beside the van while the booked
   walk out.
6. **CF-10** — court rows show filed ages that advance on
   the play clock and survive save/reload; pre-CF-10 cases
   show no suffix.
7. **SCHED** — **file a charge, close the game past its
   window, reboot: the verdict is already published** (feed
   line within seconds; case off Pending). Citations
   publish in minutes during play; the press force-hears;
   rows show "due in …"; persons survive the docket reset.
8. **CF-6** — custody death/gone, keeper-release arms and
   the teardown count all appear in stations.txt as
   specced; a death also posts its feed line.

## The three-audit programme, closed

PF tip `02740123` → SF tip `bc5cb42f` → CF tip `774173dc`,
all stacked on the RECCAP base `8e67a040`. Across the three
chains: 7 + 8 + 8 = 23 candidates, every gate green at every
step, zero lock-equivalents built (none exist), and the
only items left standing are the ones the audits or the
brief reserved: CF-7/CF-8/CF-9 (above, awaiting an order),
CC-F9 (held), and the pursuit escape-clock design option
(recorded in the PF chain report, not a defect).

## Follow-up (2026-11-16): CF-7 / CF-8 / CF-9 — built

Ordered by StarkillerVv the same day ("Build CF-7/8/9
too") and stacked on this chain's tip `774173dc`, one
candidate per fix, in audit order. The item above that
read "awaiting an order" is closed: all three are built,
gated, and delivered. Per-fix reports: `CFIX-7-REPORT.md`,
`CFIX-8-REPORT.md`, `CFIX-9-REPORT.md` (docs + workspace
root).

| Fix | Candidate | SHA-256 | Size | ModuleId |
|---|---|---|---|---|
| CF-7 (CC-F13) | `6a7ba9e3` | `6a7ba9e3b6c51be5fca7fe3b313c9e90827e110adf45d0d0f48e95fc69b78bba` | 1,323,008 B | `979b8e08ecf514e403d42eb913f28ee45be61ea6` |
| CF-8 (CC-F14) | `cb6265bf` | `cb6265bffe1b57c9f99e1900eedc10fa3fd429e9bd6996a8a60f437db2518160` | 1,323,008 B | `279b34037abed81a07fb278e3f60ba9c956673a4` |
| CF-9 (CC-F6) | `18fc33ad` | `18fc33ad58d4ddac2976932ed16a30ef4e1333a816f3232906c61a59f789bd30` | 1,318,912 B | `83739b7fd2c43ab4b9ae24f60032716032e924f4` |

- **CF-7** — the keeper idle leg measures `far` from the
  pair (the prisoner's live position; dropoff-point
  fallback when the handle is gone) instead of the
  dropoff point. `CustodyBookKeeperDue` and its self-test
  pin untouched; the 60 s arm stays.
- **CF-8** — the `kCustTackled` completion leg completes
  on `now >= e.at && !IS_PED_RAGDOLL(ped)` with a hard
  cap at `e.at + 4000`; custody's probe table gains the
  IS_PED_RAGDOLL read (dev_ng `commands_ped.sch:5261`,
  hash `0x32dcda1b2f8a0694`, already probed by
  backup_pursuit). A probe miss degrades to the shipped
  timer-only behaviour.
- **CF-9** — both booking starts force-release a live
  booked pair (the idle leg's release block, factored as
  `CustodyBookReleasePair()`) instead of refusing with
  "Booking already in progress"; the pair is released,
  never overwritten, so E-02's anti-orphan purpose holds.

Gates, every candidate: base reproduced byte-for-byte
first; fingerprint 5/5; signature audit PASS; post-build
checks PASS; clean == incremental byte-identical; host
suite 182/0; self-test census held.

> ⚠ **Sizes collide across this stack** — `774173dc`,
> `6a7ba9e3` and `cb6265bf` are all 1,323,008 B, and
> `18fc33ad` shares 1,318,912 B with CFIX-SCHED
> `5d9c8816`. Verify every NRO by SHA-256.

**New final tip: `18fc33ad`** (SHA-256
`18fc33ad58d4ddac2976932ed16a30ef4e1333a816f3232906c61a59f789bd30`,
1,318,912 B, ModuleId
`83739b7fd2c43ab4b9ae24f60032716032e924f4`). The CF chain
now stands at 11 candidates; the three-audit programme
at 26. Still standing, as reserved: CC-F9 (held) and the
pursuit escape-clock design option (not a defect).
