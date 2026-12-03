# G-D2 → G-D4 chain — ALREADY BUILT; verification report (2026-11-16)

**Outcome: no new candidates were built, because there is nothing left
to build.** The three fixes were built on 2026-11-14 as the extended
scan's Delta 2 stack (tip `da6f39cf`) and have been carried through
every stack since — owner binding, the resolution-fix programme, the
merged display — into the current tip `f5fa285d`. The order was called
in again on 2026-11-16 against a stale queue picture (the scan's
frozen basis `f6254e79` predates the fixes; in that basis they were
indeed still open). Building them "again" would either reproduce the
identical bytes or gratuitously rewrite working, self-test-pinned
code, so the chain was verified instead, seam by seam, against the
master's Delta 2 closure text (EXTENDED-MASTER.md, Appendix).

## Base gate

- `~/workspace/lspdnx-rewrite/build.sh` on the untouched tree:
  fingerprint 5/5, signature audit PASS, post-checks PASS, output
  **byte-identical to the base**: SHA-256
  `f5fa285d7cc4138167f66cbddb294f6ab8321502292504e308f00fc54042ac84`,
  1,261,568 B, ModuleId `96c96bb7e0012833f535d8ae738d0fb6e3fecfd8`.
- Host suite on the current tree: **182 passed, 0 failed.**

## G-D2 — persona seeds are no longer positional (CLOSED in tree)

- `PersonaSeedMix(posSum, model, counter)` declared at
  `src/core.h:1232` ("identity is per-person, not per-place"),
  defined beside the derivations in `records_computelink.cpp`;
  boot pin at `records_computelink.cpp:920-924` (determinism +
  counter sensitivity).
- `src/duty.cpp`: `g_personaGenCounter` (line ~427) is incremented
  once per `GeneratePersona` call and never reused in-session; the
  seed is `PersonaSeedMix(|x+y| sum, GET_ENTITY_MODEL, ++counter)`
  assigned at duty.cpp:468–471 — the only generation assignment in
  the tree (remaining `seed =` sites are store load/save round-trips
  and self-test fixtures). Same-spot same-model merges are
  impossible within a session.
- Save compatibility: no store format or key type changed. Durable
  stores stay seed-keyed and load sites read the stored seed
  verbatim (`r.seed = s[0]`) — pre-fix saved personas load as-is
  with their existing seeds; only newly generated personas get
  mixed seeds. Recorded residue (Delta 2): a cross-session seed
  equality now requires a genuine full-32-bit hash collision.

## G-D3 — Revoked (licence state 5) is chargeable (CLOSED in tree)

- Picker row 13 `{"Driving While Revoked", "revoked", 750,
  kOffLicence, 5, -1}` at `src/ped_menus.cpp:2037`, beside
  Unlicensed {1,0} / Expired {2} / Suspended {4} — the detection
  set covers the full writable licence space {0,1} / {2} / {4} /
  {5}; generation still writes only {2,3,4}, the court writes 5.
- `kClOffenceCitation[13] = 44` (`src/compulite_tables.h:665`) —
  the pack's DWLS/R citation, shared with Suspended (index 12).
- Boot pin: `OffenceLicenceMatch` + `StopOffencesSelfTest`
  (ped_menus.cpp) pin the whole state space against the table,
  including that the Revoked row detects exactly state 5 and files
  citation 44.

## G-D4 — vehicle records key on plate + model (CLOSED in tree)

- `VehRecFindIn` (`src/records_computelink.cpp:1405`): a record
  matches when the plate matches AND (`query model == 0` OR
  `stored model == 0` OR `stored model == query model`). Stored
  model 0 completes against any model; query model 0 stays the
  plate-only question; a different real model gets no match.
- `VehRecSlotFor` resolves through `VehRecFindFor(plate, model)`;
  it only *completes* a blank stored model (0) with the caller's
  model — a known model is never overwritten — and a plate hit
  with a different real model falls through to a fresh record, so
  state and the G-D1 bound owner no longer inherit across models.
- Boot pins at `records_computelink.cpp:960-970` cover all four
  match cases. The build's own caveat stands: plate-*derived*
  values (pre-bind owner seed, ins/reg rolls) still come from the
  plate alone by construction — two real cars sharing a plate roll
  the same values but keep separate records.
- Save compatibility: the vehicle-record cache keying is in-memory;
  no durable store format changed.

## What remains

Hardware verdicts — his, still owed, against the current tip
`f5fa285d` (which he already has):

- G-D2: stop a car with a passenger — driver and passenger carry
  different surnames/records.
- G-D3: a court-revoked driver (licence state 5) can be filed
  "Driving While Revoked" at a stop; it records as citation 44.
- G-D4: two different cars sharing a plate across sessions keep
  separate records (no inherited owner/flags).

The rest of the extended-scan queue ("then everything from the
extended scan") is unaffected by this finding where later deltas
already closed rows (e.g. X-1 in Delta 3); it stands as its own
order when he calls it.
