# G-06/07 GATE A REPORT — Existence validation at persona reservation

**Scope (his authorization, 2026-10-28):** Gate A of the
A + B + C + D sequence he approved from `docs/G06-G07-DESIGN-AUDIT.md`
(Package A) — `PersonaEnsureSlot` refuses a handle whose entity
does not exist. Implemented alone, built alone, delivered as its
own attributable candidate, stacked on the G-10 candidate
`83cae208…`, which remains the pre-A baseline (its delivery files
are untouched on disk, verified below). Gates C and D are **not**
in this scope. No identity seed change. Store formats untouched.
`FEATURES.md` untouched (still pins `71984a4b…`).

**Candidate (Gate A):**
`6e689ea5194c5706e9c702459c088a19b1c5822a227d0449260184c3176ab9e3`
· 929,792 B · ModuleId `2e8e40d2c5b849e29c90e74c31efbbb3add81aad`
**Stack:** P1 + P2 + G-01 + G-02 + G-03 + G-04 + G-05 + G-13 +
G-13-sibling + G-13-stage-22 + G-10 + **G-06/07-A**.
Nothing in this report is hardware-executed; runtime passage is
the weekend run.

---

## Step 1 — Caller census (done FIRST, before the edit)

`PersonaEnsureSlot` has 10 in-tree C++ call sites plus the API
handler. Each was read in context to establish whether it can
deliberately ensure a not-currently-existing handle. **None can.**

| # | Site | The ped ensured | Exists at the call? |
|---|---|---|---|
| 1 | `core.cpp:576` `H_PersonaEnsure` (API bus) | Whatever the invoker passes. The only in-tree invoker is the boot self-test (`selftest.cpp:206`) | **Yes** — the self-test ensures the **player** ped obtained from `PlayerReady`, which itself returns true only when the ped exists and is not dead (`core.cpp:714-717`). Its assertions (`personaSlot >= 0`, then PERSONA_GET ready/license in stage 2) therefore exercise exactly the path Gate A preserves. External bus consumers get the documented contract (api.h:24: "record slot or -1"); no in-tree consumer reserves dead handles through the bus |
| 2 | `pullover.cpp:625` (`StopBegin`) | The stopped driver | Yes — a live driver in an active stop |
| 3 | `ped_menus.cpp:62` (`ContactBindTo`) | The contact target | Yes — bound at interaction with a live ped |
| 4 | `custody.cpp:514` (`CustodyClaim`) | The claimed prisoner | Yes — claimed at interaction with a live ped |
| 5 | `backup_pursuit.cpp:3482` (`EmsScanPatients`) | Each registered EMS patient | Yes — `EmsCandidateAtScene`'s first test is `!p \|\| !DOES_ENTITY_EXIST(p)` (the G-10 filter), upstream of registration |
| 6 | `backup_pursuit.cpp:1640` (coroner work end) | The coroner body | Yes — the ensure sits inside `if (body && ENTITY::DOES_ENTITY_EXIST(body))`, an explicit existence guard on the preceding lines |
| 7 | `backup_pursuit.cpp:5298` (`PursuitStart`) | The pursuit suspect | Yes — a live suspect at pursuit start (from a stop flee-capture or fresh latch) |
| 8 | `callouts.cpp:1308` (`kCoFxPersonaF0`) | The scene-build target ped | Yes — build fx are "executed with its step's spawn (the same call)" (`CalloutBuildApplyFx`, callouts.cpp:1262-1267): the handle is the entity the build step just created, and a failed spawn leaves the handle 0, which the existing `if (h)` guard already excludes |
| 9 | `callouts.cpp:2419` (`CalloutPedSeed`, from :2919/:2934) | The callout subject | Yes — `subject` comes from `CalloutSubjectPed()` → `CalloutRolePed`, which returns only peds passing `DOES_ENTITY_EXIST` (callouts.cpp:2401-2408), and `CalloutPedSeed` early-returns on 0 |
| 10 | `callouts.cpp:3715` (threat-sweep fled leg) | The fled threat ped | Yes — the sweep loop skips `!p \|\| !DOES_ENTITY_EXIST(p)` at its head (callouts.cpp:3664) before any leg runs |

Read-only lookups that deliberately do **not** ensure (stop
candidate scan, DUI checkpoint test, CompuTeLink subject
building) are unaffected — they never called this function.

**Conclusion of the census:** no legitimate caller depends on
ensuring a nonexistent ped, so the refusal breaks no in-tree
path. The one theoretical loser is an out-of-tree API consumer
reserving a handle for a ped that has not spawned yet; none
exists in the tree, and the bus contract never promised it.

## Step 2 — The change (one file: src/core.cpp)

The existence refusal is placed **after** the `FindPersona` hit
and **before** the allocation scan, so it governs new
reservations only:

```cpp
int32_t PersonaEnsureSlot(int32_t ped) {
    if (!ped) return -1;
    if (PersonaRec* p = FindPersona(ped))
        return int32_t(p - g_core.personas);
    // G-06/07 Gate A (2026-10-28 gameplay audit): never RESERVE a
    // slot for a handle whose entity does not exist — the core
    // tick's generation pass tests existence too, so such a
    // reservation could never generate and would leak the slot
    // for the whole session. Existing records (the FindPersona
    // hit above) are unaffected; only new reservations refuse.
    if (!ENTITY::DOES_ENTITY_EXIST(Ped(ped))) return -1;
    for (int i = 0; i < 16; ++i) {
        ...
```

The function's header comment was updated in the same block
("or -1 when the ped is null, **the entity does not exist**, or
the 16-record pool is full"). That comment line is the whole of
the non-code diff; `diff -u` against the baseline tree shows
exactly one hunk (the comment sentence + the guard block).

Why after `FindPersona`: a slot already reserved for a ped keeps
being returned even if that ped has since despawned — Gate A
refuses *reservations for already-dead handles*, it does not
revoke or hide existing records. Retainers reading their slot
directly never call this function at all; consumers who
re-ensure a known subject (threat sweep, seed queries) see
identical results for every ped that exists, and for a
despawned-but-reserved ped they see the same slot they saw
pre-fix. The audit's Package A is implemented exactly: "refuses
a handle whose entity does not exist" at the point of
reservation.

## Step 3 — Scenario notes

- **Dead-handle ensure refused:** a handle with no live entity
  and no existing record returns -1 — the same value a full
  pool returns, which every caller already handles (slot -1 =
  unlinked: the stop runs uncounted, the contact unrecorded,
  the custody entry unlinked, the seed query returns 0, the
  fx slot stores -1). No caller can distinguish or needs to.
- **Live ensures unchanged:** for any existing ped, the
  function is control-flow identical to pre-fix — the new test
  is reached only on a `FindPersona` miss and passes trivially.
- **Self-test persona exercises unaffected:** the boot test
  ensures the player ped (exists by `PlayerReady`'s own test),
  then reads the generated record back in stage 2. Gate A does
  not touch that path; `selftest.cpp` is byte-identical to the
  baseline (manifest, Step 5) and passed=8 stands by
  construction — the observable contract is the weekend boot
  log.
- **What Gate A does NOT fix** (audit-honest): the
  despawn-*after*-reservation window (a ped ensured alive who
  despawns before the generation pass still leaks — the window
  is one beat wide but real), post-generation staleness,
  handle-recycling inheritance, and pool exhaustion itself.
  Those are Gates C/D and the held E/F questions, not A.

## Step 4 — Self-test decision (honesty label: none added)

No check added. The new predicate is a live native existence
query inside the reservation path; a boot check would have to
fabricate a dead handle and observe the refusal — reserving
through the real pool with synthetic handles mutates live pool
state (and a despawned handle is not fabricable at boot: any
handle the test invents is either 0, already refused, or may
alias a real entity). That is outside the framework's
provably-side-effect-free standard. Census recounted after
Gate B (both gates add no check): **167 — delta 0** (see the
Gate B report, Step 4).

## Step 5 — Build + verify

- **Touched files: exactly 1** — `src/core.cpp`
  (`2baa1dc6…` → `db633c81…`). 48-file `src/` manifest
  before/after: the other **47 byte-identical** (including
  `selftest.cpp`).
- **Incremental** `./build-inc.sh`: exactly **1 unit**
  recompiled (core.cpp; no header touched, no fan-out),
  relinked. **Clean** `./build.sh`: full rebuild. The two
  artifacts are **byte-identical** (`cmp` direct).
- **Identity:** SHA-256
  `6e689ea5194c5706e9c702459c088a19b1c5822a227d0449260184c3176ab9e3`
  · size **929,792 B** · ModuleId
  `2e8e40d2c5b849e29c90e74c31efbbb3add81aad`.
- **Audits:** fingerprint audit **5/5**, signature audit PASS,
  NRO post-checks PASS — on both runs.
- **TASK_ARREST_PED census: 0** (tree-wide grep).
- **Tests NRO restored** after the clean build:
  `build/tests/lspdnx-drawsoff-cr03.nro` back at `82d2bda5…`.
- **Baseline retained:** `~/workspace/lspdnx-83cae208.nro`
  re-hashed after delivery prep — still
  `83cae20844d0892f1ab36636f0cd88e10da6c26d9eb310084e4947a3e7586dcf`.
  Untouched.
- **Delivery files:** candidate at
  `~/workspace/lspdnx-6e689ea5.nro` (SHA verified on disk
  against the build output); source tree at
  `~/workspace/lspdnx-src-6e689ea5.zip` (66 files,
  integrity-tested; its `core.cpp` is the post-A file,
  `db633c81…`).

Nothing runtime is claimed by any line above.

## Hardware note (shared with Gate B — weekend sheet)

Gate A is **behaviour-invisible in normal play**: every ensure
in real gameplay targets a ped that exists, so no feed line,
menu, or flow changes. The only observable contract is the
standing one — boot self-test `passed=8` with counted total
**167** on the accumulated candidate, the self-test's persona
stages passing as before. There is no A-specific hardware
scenario to stage; if `passed=8` ever failed on the persona
stage, that would be Gate A's regression signature.

---

*Next in his sequence: Gate B (seed-0 guard in `RecEnsure`),
stacked on this candidate and delivered under its own identity
— see `docs/G0607-B-REPORT.md`. Gates C and D are not in either
scope.*
