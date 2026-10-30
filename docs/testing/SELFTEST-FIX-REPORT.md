# Self-Test State-Contamination Fix — Report

Date: 2026-10-26. Order: StarkillerVv, relayed from the main chat.
Source of the findings: external deep-gameplay audit
(`~/workspace/user/files/LSPDNX-on-SHVNX-Deep-Gameplay-Audit_0_pfv1.md`),
P1 items (a) and (b). Both P1 findings were correct.

Scope: **`src/selftest.cpp` is the only source file changed.** No other
file in `src/` differs from the accepted post-dependency-campaign
state (verified by a SHA-256 manifest over every file in `src/`
taken before and after the edit — only `src/selftest.cpp` mismatches).
`FEATURES.md` was NOT touched; it stays pinned to the previous build
until this build is hardware-verified.

This fix deliberately changes behaviour: **the NRO hash has moved off
the 71984a4b baseline.** That is expected and intended — the old binary
contained the contamination. New hash in the Build section below.

---

## Fix 1 — Agency check (audit P1-a)

### What the test did before (the contamination path, field by field)

Stage 0 called `LxApi::SET_AGENCY` with index 2. The handler
(`src/core.cpp`, `H_SetAgency`) only queues `g_core.pendingAgency = 2`.
On the next `Run()` frame, `ApplyPendingAgency()` (`src/duty.cpp:310`)
applied it to the live state, off duty:

| Field | Effect of the test apply | Before the fix |
|---|---|---|
| `agency` | set to 2 | never restored |
| `selAgency` | set to 2 | never restored |
| `agencyExplicit` | set to `true` | never restored |
| `presetModel` | reset to 0 — the character preset pick wiped | never restored |
| `presetIdx` | reset to -1 | never restored |
| `loadoutAgency` | reset to -1 | never restored |
| `loadoutIdx` | clamped into agency 2's loadout range (forced to 0 if out of range) | never restored |
| `dirty` | set to `true` | forced a DutyStore save the game had not asked for |
| `evTotal` / journal | +1, one `EV_AGENCY_CHANGED` (a=2, b=1) pushed | see Event honesty below |
| `pendingAgency` | consumed back to -1 by the apply | transient; not user state |

The persisted subset (DutyStore words: agency, `evTotal`,
`agencyExplicit`, `selAgency`, `loadoutIdx`) was then written to the
SD settings record by the save the test itself forced — so every
ordinary boot silently re-selected agency 2, marked it explicit,
wiped the preset pick, and persisted that. `presetModel` /
`presetIdx` / `loadoutAgency` are session-only fields, but they were
still wiped for the whole session.

### What the test does now

- **Stage 0** captures the full selection block from live `g_core`
  state *before* exercising the API: `agency`, `selAgency`,
  `agencyExplicit`, `presetModel`, `presetIdx`, `loadoutAgency`,
  `loadoutIdx`, and the prior `dirty` flag. All eight are read
  directly from the same `CoreState` fields `ApplyPendingAgency()`
  mutates — no getter indirection was needed for any of them.
  `pendingAgency` is not captured: at stage-0 time it is always -1
  (the Run loop calls `ApplyPendingAgency()` before `test.Step()` in
  the same frame, so any earlier queue is already consumed), the SET
  overwrites it, and the apply consumes it back to -1.
- The mid-test assertions are unchanged: SET returns 1, and in stage 1
  `GET_AGENCY == 2` is still asserted, as is the journal scan for
  `EV_AGENCY_CHANGED`.
- **Stage-1 assertion handling:** the off-duty `GET_AGENCY == 2`
  assertion and the event scan genuinely depend on the stage-0
  mutation having been applied, so the restore is deferred to
  immediately after the event-scan `Check` — the last dependent
  assertion. At that point the captured block is restored by direct
  field assignment in `selftest.cpp`, all eight values including
  `dirty` restored to its *prior* value, so the test neither forces
  nor suppresses a save. The restore result is recorded
  (`AgencySelectionMatches(true)` — all eight fields compared).
- **On-duty branch:** `ApplyPendingAgency()` ignores the queued
  selection while on duty, so nothing was mutated and no restore is
  needed; the branch records that the seven selection fields still
  equal the capture.
- The restore deliberately does **not** go through `SET_AGENCY`:
  that would queue a second apply and push a second event (below).

### Event honesty

Plainly: **the test's `EV_AGENCY_CHANGED` event cannot be removed,
and it is still in the journal.** `PushEvent` (`src/core.cpp:88`) is
append-only over a 32-slot ring with a persisted lifetime total
(`evTotal`): it writes slot `evTotal % 32`, increments `evTotal`, and
there is no removal or rollback API. Rolling the total back from the
test would be unsafe and dishonest — event indices are absolute,
other events can interleave after the test's, and `evTotal` is itself
persisted by DutyStore. What the fix does guarantee:

- The restore pushes **no second event** (direct field restore, not
  the API), so the journal carries exactly one test event, with the
  same payload as before (type `EV_AGENCY_CHANGED`, a=2, b=1).
- The event is a truthful record that an agency change was applied
  and then reverted at the state level; the *state* it announced no
  longer stands. The event's lifetime-total increment is likewise
  persisted exactly as before — unchanged from the pre-fix build.

### Boot-order observation check

Verified in `src/core.cpp` `Run()`: all stores load before the
`SelfTest` object is constructed. Each frame runs, in order: the
subsystem ticks, `ApplyPendingAgency()` (line 1894),
`ApplyPendingDuty()`, `DutyStageTick()`, boot-
...[truncated 6412 chars]