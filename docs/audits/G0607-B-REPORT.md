# G-06/07 GATE B REPORT — Seed-0 guard in RecEnsure

**Scope (his authorization, 2026-10-28):** Gate B of the
A + B + C + D sequence he approved from `docs/G06-G07-DESIGN-AUDIT.md`
(Package B) — `RecEnsure` refuses seed 0, the guard every sibling
records path already has. Implemented on top of Gate A, built on
top of Gate A, delivered as its own attributable candidate.
Gate A's candidate `6e689ea5…` remains its own attributable
step; the pre-A baseline `83cae208…` remains the baseline under
it — both delivery files untouched on disk (verified below).
Gates C and D are **not** in this scope. No identity seed change
(Gate B does not touch seed-0 persona *generation* — the
born-Suspended/Wanted live half is the formula's h=0 corner, a
Package E/F question, explicitly held). Store formats untouched.
`FEATURES.md` untouched (still pins `71984a4b…`).

**Candidate (Gate B, = A + B):**
`3a5bc2450f2316db55bde892cfa196ceb9faff97c037b7e8d519a5d49876ce18`
· 929,792 B · ModuleId `36d2929d47acb6f8fbdb6949c972f2382093d299`
**Stack:** P1 + P2 + G-01 + G-02 + G-03 + G-04 + G-05 + G-13 +
G-13-sibling + G-13-stage-22 + G-10 + G-06/07-A + **G-06/07-B**.
Nothing in this report is hardware-executed; runtime passage is
the weekend run.

---

## Step 1 — Caller census (done FIRST, before the edit)

`RecEnsure` has 10 call sites. Each was read to prove it handles
a -1 return safely — -1 is already a live outcome today (the
store-full-of-open-cases refusal), so every caller was required
to have a -1 path; the census confirms each one, line by line.
The three seed-unguarded paths (the point of the fix) are marked
◆: they are the only sites that could ever *pass* seed 0 in.

| # | Site | -1 handling (proof) | Can pass seed 0 pre-fix? |
|---|---|---|---|
| 1 ◆ | `records_computelink.cpp:208` — `RecOverlayPersona` (generation overlay) | `const int32_t made = RecEnsure(p.seed, p.gender); if (made >= 0) { … }` — the record write, save and sync all sit inside the `made >= 0` branch; -1 falls through to `return` with the persona keeping its generated values. No indexing on -1 | **Yes** — every seed-0 generation reached it and burned a durable slot + a store save |
| 2 | `records_computelink.cpp:271` — `RecFileCitation` | Seed 0 refused at the function's first line (`if (seed == 0 …) return false;`); the ensure result is checked: `if (made < 0) return false;` before any indexing | No (entry guard) |
| 3 | `records_computelink.cpp:295` — `RecFileCharge` | Identical shape to #2: entry guard, then `if (made < 0) return false;` | No (entry guard) |
| 4 | `backup_pursuit.cpp:3803` — EMS report loop | Per-patient `if (!pr.used \|\| pr.seed == 0) continue;` precedes the call, and the return value is deliberately unused (ensure-or-touch side effect only; the patient is counted from the live registry regardless). -1 is a no-op for this caller by construction | No (per-patient seed test) |
| 5 | `backup_pursuit.cpp:5408` — `PursuitWriteWanted` | Wrapped in `if (u.seed)`; result checked: `const int32_t ri = RecEnsure(…); if (ri >= 0) { g_recPersons[ri].wanted = 1; … }` | No (seed test) |
| 6 ◆ | `callouts.cpp:3720` — threat-sweep fled leg | `const int32_t ri = RecEnsure(ps.seed, ps.gender); if (ri >= 0) { g_recPersons[ri].wanted = 1; RecPersonsSave(); }` — the durable wanted write and the save are inside the check; on -1 the leg keeps exactly its live half (`ps.wanted = 1`, set before the call) and nothing else | **Yes** — a fled seed-0 subject wrote `wanted = 1` into a junk record |
| 7 ◆ | `callouts.cpp:4077` — callout warrant guarantee (A6 v0/v7/v16) | Identical shape to #6: `if (ri >= 0)` gates the record write and save; the live `ps.wanted = 1` and the stage advance happen regardless | **Yes** — same junk wanted write |
| 8 | `custody.cpp:793` — `CustodyRecordReady` | `if (e.seed == 0) return false;` precedes; the call *is* the return expression: `return RecEnsure(e.seed, e.gender) >= 0;` | No (seed test) |
| 9 | `custody.cpp:813` — `CustodyBookRecord` | Whole block wrapped in `if (seed != 0)`; `if (slot < 0) slot = RecEnsure(seed, e.gender);` is followed by `if (slot >= 0)` before `g_recPersons[slot]` is touched | No (seed test) |
| 10 | `tools.cpp:242` — ALPR owner record | `const int32_t pr = RecEnsure(r.ownerSeed, gender); if (pr >= 0) { … }` — wanted/licence writes and the save all inside the check. `ownerSeed` is the FNV-1a plate hash (the shared key space, audit §5.5): a hash of exactly 0 is not producible by a real plate in practice, but if one ever occurred, pre-fix this site would have *created* a seed-0 record; post-fix it cleanly skips — handled by the same `pr >= 0` check, no adjustment needed | Not in practice (hash) |

**Conclusion of the census:** all 10 callers handle -1 safely
today — seven never pass seed 0 at all (their own guards make
Gate B unreachable from them), and the three that could (◆)
each gate every durable write on `>= 0`. **No caller adjustment
was needed**, and none was made: the diff is the guard alone
(Step 2), inside `RecEnsure`'s own contract ("returns … a store
full of open cases refuses", now also "seed 0 refuses").

## Step 2 — The change (one file: src/records_computelink.cpp)

One guard, as the first test of `RecEnsure`, in the exact idiom
of `RecFind`'s guard at :128 (`if (seed == 0) return -1;`):

```cpp
int32_t RecEnsure(uint32_t seed, int32_t gender) {
    // G-06/07 Gate B (2026-10-28 gameplay audit): seed 0 is "no
    // seed" everywhere else in the records paths (RecFind,
    // filing, mirroring, the loader) — refuse it here too, as
    // the first test. Without this, a seed-0 persona allocated
    // a durable record no path could ever read back, burning a
    // store slot and a save on every seed-0 generation. Every
    // caller already handles -1 (the store-full refusal).
    if (seed == 0) return -1;
    int32_t slot = RecFind(seed);
    ...
```

`diff -u` against the Gate A tree shows exactly this one hunk.
For every `seed != 0` the function is control-flow identical to
pre-fix: `RecFind(0)` already returned -1 by its own guard, so
the new first test changes nothing except *where the seed-0
path ends* — previously it fell through to the allocation scan
and created a record; now it returns the refusal every caller
already understands.

## Step 3 — Scenario notes

- **Seed-0 generation no longer burns a durable slot:** the
  overlay (caller #1) calls `RecEnsure(0, …)` exactly as
  before, receives -1, and skips the record write, the
  `RecPersonsSave()` and the `RecSyncLog()` — a seed-0 ped's
  generation now costs no store slot and no SD write, and the
  40-record store keeps its slots for reachable people. The
  junk wanted-writes from the fled leg and the warrant
  guarantee (#6/#7) likewise no longer land in an unreachable
  record or trigger its save.
- **Seed-0 filings still refused as before:** citations and
  charges against a seed-0 persona were refused at their own
  entry guards (#2/#3) pre-fix and are refused identically
  post-fix; Gate B changes no filing behaviour. `RecFind`,
  `RecMirrorStops`, the loader's seed-0 skip, and
  `RecLivePersona(0) == nullptr` are all untouched and now
  *consistent* with `RecEnsure` instead of contradicted by it.
- **Normal behaviour byte-identical for seed != 0:** same
  find/touch path, same free-slot scan, same LRU eviction of
  pending-free records, same store-full -1. Existing cards are
  unaffected: seed-0 records were already dropped at load
  (unpack skip, records_computelink.cpp:66), so no migration
  exists or is needed.
- **What Gate B does NOT fix** (audit-honest): a seed-0 persona
  still *generates* — born licence-Suspended and Wanted from
  the formula's divisibility corner (`0 % 5 == 0`,
  `0 % 11 == 0`) — and lives its session as a record-proof
  person. That is the seed formula's h=0 behaviour, a Package
  E/F design question, explicitly held by his decision and
  untouched here.

## Step 4 — Self-test decision (honesty label: none added)

No check added in either gate. Gate B's predicate is one
comparison, but exercising it means calling the durable-store
path at boot: `RecEnsure(0, …)` pre-fix *wrote the store and
saved it*, and a check that asserts "the store did not change"
would have to snapshot and compare live store state — the
persona/record stores are live state, and prior gates have
held the line that boot checks stay provably side-effect-free
or are omitted. The guard is instead proven by the caller
census (Step 1) and the one-hunk diff (Step 2). Census
recounted after both gates (`.campaign/split/census.py`):
**Check 9 / Check1 10 / Check2 148 — total 167, delta 0**
against the 167 baseline; **passed=8 preserved** by
construction — `selftest.cpp` is byte-identical in both gates'
manifests.

## Step 5 — Build + verify

- **Touched files: exactly 1** — `src/records_computelink.cpp`
  (`56aedacc…` → `b6f20b4f…`). 48-file `src/` manifest
  before/after: the other **47 byte-identical** (including
  `core.cpp`, which carries Gate A unchanged, and
  `selftest.cpp`). Cumulative A+B delta vs the `83cae208…`
  baseline tree: exactly 2 files (`core.cpp`,
  `records_computelink.cpp`).
- **Incremental** `./build-inc.sh`: exactly **1 unit**
  recompiled (records_computelink.cpp; no header touched, no
  fan-out), relinked. **Clean** `./build.sh`: full rebuild.
  The two artifacts are **byte-identical** (`cmp` direct).
- **Identity:** SHA-256
  `3a5bc2450f2316db55bde892cfa196ceb9faff97c037b7e8d519a5d49876ce18`
  · size **929,792 B** · ModuleId
  `36d2929d47acb6f8fbdb6949c972f2382093d299`.
- **Audits:** fingerprint audit **5/5**, signature audit PASS,
  NRO post-checks PASS — on both runs.
- **TASK_ARREST_PED census: 0** (tree-wide grep).
- **Tests NRO restored** after the clean build:
  `build/tests/lspdnx-drawsoff-cr03.nro` back at `82d2bda5…`.
- **Baselines retained:** `~/workspace/lspdnx-83cae208.nro`
  still `83cae20844d0892f1ab36636f0cd88e10da6c26d9eb310084e4947a3e7586dcf`
  and Gate A's `~/workspace/lspdnx-6e689ea5.nro` still
  `6e689ea5194c5706e9c702459c088a19b1c5822a227d0449260184c3176ab9e3`,
  both re-hashed after delivery prep. Untouched.
- **Delivery files:** candidate at
  `~/workspace/lspdnx-3a5bc245.nro` (SHA verified on disk
  against the build output); source tree at
  `~/workspace/lspdnx-src-3a5bc245.zip` (66 files,
  integrity-tested; its `records_computelink.cpp` is the
  post-B file, `b6f20b4f…`).

Nothing runtime is claimed by any line above.

## Hardware note (shared with Gate A — weekend sheet)

Gate B is observable only in the store: on the accumulated
candidate, seed-0 generations (a ped generated on the
x + y ≈ 0 diagonal) no longer add unreachable records to the
persons store or trigger its save — visible only by inspecting
the store/log across a session, not in gameplay. The standing
boot contract applies: self-test `passed=8`, counted total
**167**. No B-specific hardware scenario is required; rows
(a)/(b) style staging does not exist for a one-comparison
guard — if the persons store were ever found accumulating
seed-0 records on this candidate, that would be Gate B's
regression signature.

## Stacking note + what is NOT in A or B (his sequence, verbatim in effect)

The accumulated candidate is now **… + G-10 + G-06/07-A +
G-06/07-B** at `3a5bc245…`. **FEATURES.md remains pinned to
`71984a4b…`** — promotion happens only on a full pass of the
weekend hardware acceptance, which is the final gate for the
whole stack.

- **Gate C is next and is NOT included here:** ped-owner
  revalidation at the four undefended retainers (custody link,
  EMS report loop, pursuit start/tick/wanted, callout warrant
  guarantee) — his GO for C is already given ("GO, before D"),
  but C is its own scope and its own candidate, following his
  review of A and B.
- **Gate D is gated on C's review:** lazy reclamation of
  dead-ped slots at allocation exhaustion must not start until
  C has passed source review. Not included, not started.
- **E/F are on hold** pending the dedicated migration design
  (LXP7/LXP8 behaviour, pending cases, the plate-owner seed
  namespace, re-encounter persistence of any new formula). No
  identity seed formula change is authorized or present.
- **The recycled-handle inheritance hazard is untouched by A
  and B:** `FindPersona` still keys on handle equality alone,
  so a handle recycled within a session still inherits the old
  slot's identity whole (audit §5.4). Gate A refuses only
  *new reservations for handles with no live entity*; it
  neither detects nor mitigates recycling. Recorded here so
  neither gate is overclaimed.
