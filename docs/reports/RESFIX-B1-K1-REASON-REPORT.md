# RESFIX-B1 — K-1 Cite-pick repair + end-reason logging

**Programme:** LSPDNX resolution-fix programme (callout resolution audit,
RESOLUTION-MASTER.md), Build 1 of the ranked list.
**Order:** StarkillerVv, 2026-11-15 (build the audit's fixes, in the audit's
ranked order; K-1 + the §7 instrumentation spec first, together).
**Base:** `6f4d8d4cc76ba184a1bc08a91b83d0fb3c59a61ec85f8887540b4dd624ad0b9a`
(ID-card fix tip; basis verified byte-identical to `lspdnx-src-6f4d8d4c.zip`
by the coordinator before the programme opened).
**Candidate:** `8fea8fa132e0be6b626b903f51b371dd4fbeb1efba6d9e22d80760d5770b3960`
· 1,253,376 B · ModuleId `46123622fd5ccfcaaeece98283b71070abbd72a8`.
**Source ZIP:** `lspdnx-src-8fea8fa1.zip`, SHA-256
`3b2053f398b8092b0155d952ce2f25c58104d85844374baa24d0d88c5883e091`,
75 files — the basis ZIP's exact layout.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** This candidate is
> 1,253,376 B, the same size as `3c9814eb` / `185ce45f` / `7ee9e86e` /
> `6f4d8d4c` — the collision is now **five-way**. Only the hash tells them
> apart.

## Delta vs the `6f4d8d4c` ZIP — exactly 3 files

- `src/callouts.cpp` — the Cite-pick repair, `CalloutFindCharge`, the
  end-reason names + ending line, the `CalloutEndScene` signature and all
  40 call sites, the two pre-log removals.
- `src/callouts.h` — `CalloutFindCharge` + the `CoEndReason` enum (41
  values) + `CalloutEndReasonName` declarations.
- `src/selftest.cpp` — the pins, folded into the existing callout Check2
  battery (census delta 0).

## (a) K-1 — the Cite verb files again

The shipped pick's needles matched **no** name in `kClCitations`, so every
A1 / A6 / A4 v4 press fell through to "No record available to file
against" and the verb was dead code (audit K-1). Verified against the
shipped tables, needle by needle (`CalloutFindCitation` is a
case-insensitive substring search, first match wins):

| Branch | Shipped needles | Why they failed | Repaired needles | Lands on |
|---|---|---|---|---|
| Fallback (A1 "Issue Citation") | `"Disturbance"`, `"Disorderly"` | the table holds "Disturbing the Peace"; "Disorderly" exists nowhere | `"Disturbing"`, `"Peace"` | **"Disturbing the Peace (PEN § 404)"** (citation idx 6) |
| A4 v4 ("Cite - Equipment", the no-lights car) | `"Defective"`, `"Equipment"` | neither string exists in any citation name | `"Improper Lighting"`, `"No Light at Night"` | **"Improper Lighting (VEH § 24000)"** (idx 47) |
| A4 generic (v8, "Cite - Reckless") | `"Reckless"`, `"Careless"` | — already matched | unchanged | "Careless Driving (VEH § 23103)" (idx 24) |
| A6 v6 ("Cite - Poaching") | `"Hunting"`, `"Poach"` | hunting offences exist **only in the charges table** | charge find `"Poaching"` | **the charge "(M)Poaching"**, filed via `RecFileCharge` |

**One deviation from the brief, disclosed:** the brief assumed a matching
citation exists for A6. It does not — `kClCitations` (118 entries, generated
from Lucianboi's pack under exact data parity) holds no hunting offence at
all, and adding one would break that parity and be overwritten by the
generator. The repair therefore files the offence the row names through
the tree's existing charge machinery: a new `CalloutFindCharge` (the
`PursuitFindCharge` idiom from backup_pursuit.cpp, same substring rule)
+ `RecFileCharge(seed, idx)`. The handler's shape is preserved — ends the
scene only on filing success, G-09 plain refusal + no latch on failure —
and the notify tells the truth about what was filed ("Charge filed in
CompuTeLink." vs "Citation filed in CompuTeLink."). The row label
"Cite - Poaching" is unchanged (no relabel was ordered). The poaching
branch is keyed on `s.variant == 6` (only v6 offers the row), and it never
falls back to the Disturbing-the-Peace citation: if the charge were ever
missing, the refusal is the honest answer (it is not missing — the boot
battery pins the find).

## (b) End-reason logging (master §7)

- `CalloutEndScene(outcome, code4Card, reason)` — every one of the **40
  call sites** passes its reason from the 41-value `CoEndReason` enum
  (master §7.3 mapping, site by site). The reserved entries
  `choreo-timeout-end` / `choreo-abort-end` are in the enum and wired at
  the two `kAbortEndScene` sites, which have no live call path in the
  shipped sheets.
- Exactly one line per ending, written from inside `CalloutEndScene` for
  **every** outcome, outcome 8 included:
  `callout end '<name>' reason=<entry> outcome <n>`.
- The outcome-derived `"code4"` / `"ended"` / `"abandoned"` /
  `"officerdown"` / `"timeout"` lines inside `CalloutEndScene` are gone
  (stats, journal events and the Code 4 card are byte-identical in
  behaviour — only the log text changed). The two ad-hoc pre-logs are
  removed: `"buildfail"` (build-failure site) and `"ended-silent"`
  (off-duty teardown) — the end line supersedes both (§7.4 rule 1).
- Splits decided at the call site from state it already holds (§7.4
  rule 3): the dwell site passes `dwell-observe` at stage 9, else
  `dwell-duty`; the pursuit mailbox splits `chase-lost` /
  `chase-givenup` on the raw `PursuitOutcome()` value (4 = given up)
  before it maps to outcome 2; the threat sweep reads its reason off the
  same `anyCustody` / `anyFled` facts as its outcome.
- An out-of-range reason names itself `unknown` rather than crashing the
  ending that carries it (pinned).

## Self-test

Folded into the existing firearm-traits / callout Check2 (the B1–B7
fold-in pattern): the three dead needle pairs find nothing in either
table; the repaired picks land on "Disturbing the Peace", "Improper
Lighting", a "Driving" citation, and the "(M)Poaching" charge; all 41
reason names are non-empty and not "unknown"; spot names (`leave`,
`cite-filed`, both reserved choreo names, `build-fail`) match the spec's
wire strings; `CalloutEndReasonName(-1)` is `"unknown"`.
**Census 129 held** (no Check call sites added or removed).

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `8fea8fa1…`.
- Clean == incremental **byte-identical** (cmp, both `8fea8fa1…`).
- Host suite **182/0 held**.
- **Rebuilding from the delivered ZIP alone reproduces the delivered NRO
  byte-for-byte** (verified in a scratch dir).
- Delivered NRO's SHA-256 verified on disk against its name.

## Hardware rows

1. Boot; end any callout by **Leave** → stations.txt carries
   `callout end '<name>' reason=leave outcome 0` (and no `callout code4`
   line for it).
2. At any A1 callout (e.g. Noise Disturbance), Question then **Issue
   Citation** → "Citation filed in CompuTeLink." and the scene ends; the
   citation "Disturbing the Peace" is on the subject's CompuTeLink
   record. (Before this build the press always refused.)
3. At **Poaching** (#57), Question then **Cite - Poaching** → "Charge
   filed in CompuTeLink."; the "(M)Poaching" charge is on his record.
4. At the no-lights car (#38), Speak With Driver then **Cite -
   Equipment** → files "Improper Lighting".
5. Go off duty with a callout live → stations.txt still names the ending:
   `reason=off-duty outcome 8`. Force a build failure is not testable
   from the menu; `reason=build-fail` covers it in code.
