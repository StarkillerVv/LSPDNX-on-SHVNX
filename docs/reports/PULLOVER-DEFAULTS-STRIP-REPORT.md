# PULLOVER DEFAULTS STRIP — REPORT (2026-11-13)

Candidate: `5462a00392221b7a0aee931e2e2ad423034d1ff7c037cab658831b5e8bb8727b`
· 1,101,824 B · ModuleId `a494aac8acd7809e46b66da3f4ca515401e655ae`
Base: `390f3aea` (pullover-gate removal), reproduced byte-for-byte
before any edit. Badge stays v0.9.4.

⚠ SIZE COLLISION: 1,101,824 B is now FIVE-way among NROs on disk in
`~/workspace` — `68973ffb`, `d1bfc9c8` (closed takeover-era),
`bf13c0c6`, `390f3aea`, and this candidate. The SHA-256 is the
only identity.

## The change — text only

His follow-up to the gate removal ("Remove it from default configs
to?"): the `pullover="..."` attribute is stripped from all 14
embedded default configs. Nothing else: no logic changed anywhere;
the parser keeps legacy-accepting and ignoring the attribute, so
his saved files and SirenEditor exports carrying the text still
load clean with zero effect.

The defaults live in two places, kept byte-identical by the tree's
own invariant: the staged files `docs/new-dls-defaults-2026-11-07/*.xml`
(the source texts) and their verbatim embedding in
`src/dls_defaults.h`. No generator script ships in the tree, so
both received the identical transform (` pullover="N"` token +
its separating space removed), and the verbatim invariant was
re-verified after the edit: all 14 embedded strings are still
byte-identical to their staged files.

## Counts (from the actual diff)

Per config, exactly 3 occurrences removed — Stage 1 `pullover="0"`,
Stage 2 `pullover="0"`, Stage 3 `pullover="1"`:

| Configs | Per config | Total |
|---|---|---|
| police, police2, police3, police4, policeb, policeold1, policeold2, policet, sheriff, sheriff2, fbi, fbi2, pranger, riot | 3 (2× `"0"`, 1× `"1"`) | 42 |

**42 occurrences removed** (28 × `pullover="0"`, 14 ×
`pullover="1"`) in the staged XMLs, and the identical 42 in
`src/dls_defaults.h` (42 diff lines, each losing exactly the one
token; remaining attribute spacing is single-space clean in all
three line shapes). Zero `pullover="` attributes remain in either
location.

One retained mention, named rather than hidden: the police
config's XML header comment still contains the prose string
`(mute=/yield=/pullover=)` — format documentation inside a
comment, not an attribute (identical in police.xml line 2 and
dls_defaults.h line 21, before and after). The diff constraint
(attribute tokens only) left it untouched; it describes the legacy
format the parser still accepts from user files.

## Behaviour identity

- Host suite: **160 passed / 0 failed** — the same total as the
  base. The "corpus: 14 embedded defaults" battery still asserts
  every other pinned field of all 14 configs (declaration, stock
  stage, mute/yield legs, steady sets, item counts, phases,
  colours) and passes: a post-strip default parses to exactly the
  pre-strip reading, except the pullover field itself, which now
  parses absent (−1) instead of an authored inert value.
- The "pullover legacy attribute" battery — fixtures modelling
  OLD/user files that still carry `pullover=` — passes
  **unchanged**: those files parse whole, the values land as
  inert data, exactly as before.
- Boot self-test parses every embedded default through
  ParseDlsText (unchanged code); census **114, unchanged**.

## Changed checks (named, with reasons)

Two sites in `tools/host-suite/batteries.cpp.inc`, both the same
class — expectations pinned to the defaults' authored pullover
values, updated to pin the attribute's absence (−1):

1. The embedded-police battery: `embPolice.stages[3].pullover
   == 1` → `== -1`, with its comment rewritten (it described the
   authored `pullover="1"`).
2. The 14-defaults corpus battery: the per-config stage checks
   `stages[1].pullover == 0`, `stages[2].pullover == 0`,
   `stages[3].pullover == 1` → all three `== -1`, and the
   shape comment above them updated ("no-stop" / "pullover
   allowed" wording removed; the strip noted).

No fixture outside the defaults was edited. No fixture asserting
the attribute's presence in a default exists beyond these two
sites (grep-verified across src/ and the suite before editing).

## Gates

Fingerprint **5/5** · signature **PASS** · post-checks **PASS** ·
clean == incremental **byte-identical** · host suite **160/0** ·
census **114, unchanged**.

Manifest diff vs the `390f3aea` source ZIP (76-file list
identical; new ZIP verified byte-identical to the built tree):
exactly `src/dls_defaults.h` and
`tools/host-suite/batteries.cpp.inc` differ. (The staged XMLs
under `docs/` are edited identically but are not part of the
76-file source package, as before.)
