# XSCAN §3 — Frisk yield shape — ALREADY BUILT; verification report (2026-11-16)

**Outcome: no new candidate was built, because the decided shape is
already in the tree, exactly as specified.** StarkillerVv's
2026-11-16 decision ("adopt the PC shape: 2–5 items per search,
tier weights Red 15 / Yellow 30 / Green 55, mostly legal items") is
the same decision he took on 2026-11-14 as **Decision 4** of the
extended-scan fix programme, built in programme build B4 (tip
`e81b9f55`) and carried through every stack since into the current
tip `f5fa285d`. Per the chain's reconciliation discipline, the item
was verified seam-by-seam against the current tree instead of being
rebuilt.

## The specified shape, as found in the tree

- **Haul size 2–5 items per search** — `FriskHaulCount`
  (src/pullover.cpp:1795): draw 0..3 → 2+draw = 2..5 items. Used
  at the pat-down site (pullover.cpp:4305).
- **Tier weights Red 15 / Yellow 30 / Green 55 (clean persona)** —
  `kFriskTierRedPct = 15`, `kFriskTierYellowPct = 30` (Green = the
  rest, 55) at src/pullover.h:37-38; the tier of each haul item is
  drawn by the pure `FriskTierForDraw` (pullover.cpp:1786, its
  comment names it "DECISION 4's pure halves").
- **Mostly legal items** — the tiers are the adopted table's own
  severity partition (Red [0,19), Yellow [19,35), Green [35,63) of
  `kClPatItems`); Green (legal) is the largest band, and a
  legal-only haul is reported and forgotten — only a haul holding
  a Red or Yellow item latches as the stop's find.
- **X-6 interaction, as the relay anticipated** — a carrier's draw
  shifts to Red 40 / Yellow 35 / Green 25 (`kFriskTierRedPctSeeded`
  / `kFriskTierYellowPctSeeded`, pullover.h:39-40), seeded by the
  persona's contraband truth (pullover.cpp:4301-4303). X-9's
  search memory is untouched by the shape (different seam:
  vehicle compartments, ped_menus.cpp).
- **Self-pins** — `FriskTablePartitionOk` (pullover.cpp:1808)
  proves every table item's sev matches its tier band; pinned in
  the boot self-test (selftest.cpp:2336). The old one-roll /
  one-item / contraband-only form survives nowhere in the frisk
  path; B1's flat find roll remains only as the illegal-carry
  discovery draw inside `FriskFirearmFind` (pullover.cpp:1774),
  wanted state deliberately not an input.

## Gates

No build was run for this item: the tree is untouched and builds
byte-identical to the chain base (see XSCAN-CHAIN-REPORT.md —
fingerprint 5/5, signature PASS, post-checks PASS, output
SHA-256 `f5fa285d…`, host suite 182/0).

## Hardware row (rides on `f5fa285d`, which he already has)

Frisk a clean driver at a stop: the pat-down reports 2–5 items,
mostly legal (Green), and a legal-only haul is forgotten; frisk a
carrier and the haul skews Red/Yellow with the find latching.
