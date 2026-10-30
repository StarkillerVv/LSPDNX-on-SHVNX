# Audit Phase 2 — Triage (verification only, no source edits)

**Date:** 2026-10-27. **Tree verified:** live `~/workspace/LSPDNX-on-SHVNX/src`
(post-dependency-campaign state + the self-test fix candidate `362e39ee…`).
**Audit under triage:** `LSPDNX-on-SHVNX-Deep-Gameplay-Audit-Phase2_0_g8n7.md`,
which ran against the pre-fix source ZIP; all line numbers below are
**live-tree** numbers, re-derived during this triage.

**Verdicts at a glance**

| # | Finding | Verdict |
|---|---|---|
| 1 | Persisted agency validation (P2) | **CONFIRMED-WITH-CORRECTION** |
| 2 | Persona API accepts invalid values (P2) | **CONFIRMED-WITH-CORRECTION** |
| 3 | Timer rollover robustness (P3) | **CONFIRMED-WITH-CORRECTION** |
| — | Build blocked on missing SHVNX profile | **Environment artefact** (same class as Phase 1 P2(i), already closed) |

No source files were modified by this triage. Fixes wait for
StarkillerVv's order, as with Phase 1.

---

## Finding 1 — Persisted agency validation

### Verdict: CONFIRMED-WITH-CORRECTION

The defect is real, at the cited place, with the cited mechanism. The
corrections widen it slightly (three more words share the pattern, plus
two sibling sites in another store) and bound it precisely (the OOB
index inside `Load()` itself is short-circuit-guarded; the poisoned
value's real reach is the consumers that index with it afterwards).

### Evidence — `DutyStore::Load()`, live `src/core.cpp:207-222`

```cpp
void Load() {
    uint32_t w[8]{};
    if (!store.Load(w)) return;
    g_core.onDuty = w[0] != 0;
    g_core.agency = int32_t(w[1]) < 16 ? int32_t(w[1]) : 0;          // :211
    g_core.station = int32_t(w[2]) < 11 ? int32_t(w[2]) : 4;         // :212
    g_core.evTotal = w[3];
    g_core.agencyExplicit = w[4] != 0;                               // :214
    g_core.selAgency = int32_t(w[5]) < 16 ? int32_t(w[5]) : 0;       // :215
    if (g_core.agencyExplicit) g_core.agency = g_core.selAgency;     // :216
    g_core.loadoutIdx = int32_t(w[6]);                               // :217
    if (g_core.loadoutIdx < 0 ||
        g_core.loadoutIdx >= kAgencyLoadouts[g_core.agency].count)   // :218-219
        g_core.loadoutIdx = 0;
    g_core.snapshotState = int32_t(w[7]) <= 2 ? int32_t(w[7]) : 0;   // :221
}
```

Word map (confirmed against `Save()`, `core.cpp:223-232`): w[0] onDuty,
w[1] agency, w[2] station, w[3] evTotal, w[4] agencyExplicit,
w[5] selAgency, w[6] loadoutIdx, w[7] snapshotState.

Cast/check order, per word — the cast to `int32_t` happens **before**
the check, and the check is one-sided (`< N`, never `>= 0`):

- **w[1] agency** — any value ≥ `0x80000000` casts negative, passes
  `< 16`, and is stored negative. The audit named w[5] "in
  particular"; **w[1] has the identical defect directly**.
- **w[2] station** — same pattern (`< 11`); a negative station is
  stored. Not named by the audit.
- **w[5] selAgency** — same pattern (`< 16`); negative stored.
  `selAgency` receives **no lower-bound validation anywhere**: the
  only other writers are `H_SetAgency` (validated, below) and
  `ApplyPendingAgency` (copies the validated value).
- **w[7] snapshotState** — `<= 2` also admits every negative. Lower
  impact: consumers only equality-test it (`core.cpp:1735`,
  duty-stage writes of 1/2), never index with it. A negative value is
  inert, but it is the same idiom.
- w[6] loadoutIdx is the one field corrected properly (both bounds
  checked, `:218-220`) — except that its correction expression is
  itself the first index site (next paragraph).

The `agencyExplicit` gate is at `:216` exactly as the audit says: a
negative `selAgency` is copied into `agency` when w[4] ≠ 0. Without
the flag, a negative w[1] alone already poisons `agency`.

**First table index consuming `agency`:** `core.cpp:219`,
`kAgencyLoadouts[g_core.agency]` inside the loadout correction.
Precision the audit didn't state: C++ `||` short-circuits, so this
read only executes when `loadoutIdx >= 0`; if w[6] also carries the
high bit, the read inside `Load()` is skipped — but the negative
`agency` remains in `g_core` and is indexed by every later consumer,
none of which re-validates:

- `duty.cpp:107` `kAgencyShort[g_core.agency]`, `duty.cpp:109`
  `kStations[g_core.station].name` (the on-duty completion message —
  this is also the first index consuming the negative-`station` case);
- `callouts.cpp:315` `kAgencies[g_core.agency].name`;
- `core.cpp:931` `ResolveInventory()` → `kAgencyLoadouts[agency]`,
  reached via `DutyLoadoutAgency()` (`core.cpp:923-926`);
- `duty.cpp:246, 322` further `kAgencyLoadouts[…]` reads in the
  duty-on / pending-agency flows; `BeginDutyOn` (`duty.cpp:206-208`)
  additionally copies an unvalidated `selAgency` into `agency` when
  `agencyExplicit` is set.
- A few call sites mask instead (`duty.cpp:2903` `ag & 15`,
  `duty.cpp:3862` `g_core.agency & 15`) — the discipline is
  inconsistent, which is the point: correctness currently depends on
  each consumer remembering to defend itself.

Table sizes: `kAgencies[16]` (`data_tables.h:7`),
`kAgencyLoadouts[16]` (`loadout_tables.h:314`),
`kAgencyShort[16]` (`loadout_tables.h:294`), `kStations[11]`
(`data_tables.h:33`). A negative index reads before the array —
undefined behaviour / wild read at startup, before any clamp exists.

**Contrast inside the same file:** the runtime path validates.
`H_SetAgency` (`core.cpp:531-539`): `if (a < 0 || a >= 16) return;`
with the result left 0 — no queue, no mutation. The gap is specific
to the persisted-load path.

**Sibling sites of the identical idiom** (not in the audit; found by
census of `int32_t(w[…])` / `int32_t(s[…])` one-sided checks):

- `records_computelink.cpp:72` — durable-person load:
  `r.license = int32_t(s[2]) <= 5 ? int32_t(s[2]) : 3;` — a negative
  license can enter a `RecPerson`. No table index consumes it
  (`LicenseStateName` is a switch, Finding 2), so impact is semantic.
- `records_computelink.cpp:114` — court-case load:
  `c.state = int32_t(s[3]) <= 5 ? int32_t(s[3]) : 0;` — same shape.
- Everything else the census turned up is safe: counts are clamped
  on both sides (persons/docket unpack, `core.cpp:166-167`
  weaponCount), and `core.h:361-362` compares the **unsigned** word
  (`if (w[0] <= 2)`) — the correct form already exists in the tree.

### Integrity layer and realistic exposure

`DutyStore` wraps the SDK's `SavedSettings<8>`
(`~/workspace/ScriptHookV-NX/include/shv/settings.h:19-52`). A record
is accepted only if the file reads at full size **and** tag ==
`kStoreTagDuty` ("LXP1"), schema == 2, count == 8, and
`record.crc == Crc32(&record, offsetof(Record, crc))` (settings.h:38)
— CRC-32 over the entire record, generation-selected between the two
journal slots.

Consequences, stated plainly:

- **Random corruption is unreachable**: a flipped bit fails the CRC;
  with both slots invalid, `Load()` returns false and the game starts
  on defaults. The audit's framing ("ordinary random bit corruption
  may be rejected") is correct.
- The threat model that remains is a **CRC-valid** malformed record.
  CRC-32 is an integrity check, not a MAC — anyone who knows the
  format can mint one. But who can write `state-a.bin`/`state-b.bin`
  in LSPDNX's settings folder? In practice: (a) LSPDNX's own `Save()`,
  which serializes live state that only ever holds in-range values
  through every validated entry point — with one caveat: once a
  poisoned value were in `g_core`, `Save()` would faithfully
  round-trip it, so the load path is the only wall; (b) the user
  hand-editing their own settings files on the SD card; (c) another
  homebrew deliberately writing into LSPDNX's folder with knowledge
  of the tag/schema/CRC (all public in the SDK header); (d) format
  skew — a past/future LSPDNX build writing different word meanings
  under the same tag **and** schema (schema discipline has held so
  far: schema-1 records fail the count check and are ignored,
  `core.cpp:204-205`).
- **Bottom line:** unreachable in ordinary play; this is
  defence-in-depth at a trust boundary, correctly rated P2
  hardening, not a live bug. The fix is cheap and the pattern is
  already the tree's own correct form elsewhere.

### Minimal fix shape

In `DutyStore::Load()` only: validate the **unsigned** words before
any conversion, keeping today's defaults —

```cpp
g_core.agency       = w[1] < 16u ? int32_t(w[1]) : 0;
g_core.station      = w[2] < 11u ? int32_t(w[2]) : 4;
g_core.selAgency    = w[5] < 16u ? int32_t(w[5]) : 0;
g_core.snapshotState = w[7] <= 2u ? int32_t(w[7]) : 0;
```

`selAgency` is then valid independently, `agency` is in [0,15]
before `:219` indexes with it under both the direct and the
`agencyExplicit` paths, and behaviour for every record LSPDNX itself
can write is bit-identical. **Sites touched: `core.cpp` DutyStore::Load
(four lines).** Optional, same pattern, if StarkillerVv wants the
idiom closed tree-wide: `records_computelink.cpp:72` and `:114`
(`s[2] <= 5u`, `s[3] <= 5u`). No other site needs the change.

---

## Finding 2 — Persona API validation

### Verdict: CONFIRMED-WITH-CORRECTION

The handler does exactly what the audit says. The corrections are
about the documented range (0..**5**, not 0..4), the downstream
impact (no consumer indexes with these fields — the harm is
semantic, and one field self-heals), and the caller set (today the
only in-tree caller of the native is the boot self-test).

### Evidence — `H_PersonaSet`, live `src/core.cpp:573-592`

```cpp
void H_PersonaSet(void* raw) {
    auto& c = *static_cast<Ctx*>(raw);
    SetRes(c, 0);
    if (c.count < 3) return;
    PersonaRec* p = FindPersona(int32_t(c.args[0]));
    if (!p || !p->ready) return;
    const int32_t f = int32_t(c.args[1]), v = int32_t(c.args[2]);
    switch (f) {
        case LxApi::PF_LICENSE:       p->license = v; break;        // :581
        case LxApi::PF_WANTED:        p->wanted = v; break;         // :582
        case LxApi::PF_CITATIONS:     p->citations = v; break;      // :583
        case LxApi::PF_TIMES_STOPPED: p->timesStopped = v; break;   // :584
        case LxApi::PF_IDENTIFIED:    p->identified = v; break;     // :585
        case LxApi::PF_CONTRABAND:    p->contraband = uint32_t(v); break; // :586
        case LxApi::PF_PULLABLE:      p->pullable = v != 0; break;  // :587
        default: return;                                            // :588
    }
    g_core.dirty = true;                                            // :590
    SetRes(c, 1);                                                   // :591
}
```

Field by field:

- Five `int32_t` fields (`PersonaRec`, `core_types.h:11-23`) are
  assigned the caller's value **with no range check of any kind**:
  license, wanted, citations, timesStopped, identified.
- `PF_CONTRABAND` takes `uint32_t(v)` — a bitmask; every 32-bit
  pattern is by definition a valid mask. Not a defect.
- `PF_PULLABLE` coerces `v != 0` — a bool; inherently safe.
- `PF_READY`, `PF_GENDER`, `PF_FIRST_IDX`, `PF_LAST_IDX` are **not**
  settable — they hit `default:` and are rejected. The name-table
  index fields therefore cannot be corrupted through this handler.
- Return contract (documented `api.h:26`: `(ped, field, value) ->
  bool`): result preset 0; 1 only after a successful assignment.
  An **unknown field already rejects cleanly** — `default: return`
  at `:588` precedes the dirty set at `:590`, so nothing mutates and
  dirty is untouched. A **known field with an out-of-range value**
  mutates, sets `g_core.dirty = true`, and returns 1.
- Preconditions that do exist: arg count ≥ 3, record exists, record
  `ready` (generated). The gap is purely value ranges.

### Documented ranges — `src/api.h:40-54`

- `PF_LICENSE` is the only field with a documented numeric range:
  `ELicenseState: 0 None, 1 Unlicensed, 2 Expired, 3 Valid,
  4 Suspended, 5 Revoked` (`api.h:43-45`). **The audit said 0..4;
  the header documents 0..5** — 5 (Revoked) is reserved to the
  Records & Court layer, and generation/detection stay within 0..4.
  A fix enforcing 0..4 would break the documented contract.
- `PF_WANTED`, `PF_CITATIONS`, `PF_TIMES_STOPPED`, `PF_IDENTIFIED`
  carry **no documented ranges at all** — the audit's "choose and
  document non-negative bounds" is the right description of the gap.
  By usage, wanted/identified are 0/1 flags (generation writes 0/1,
  `duty.cpp:339`; the durable layer packs wanted into a byte and
  coerces to 0/1 on unpack, `records_computelink.cpp:70`).

### Downstream consumers — what actually breaks

Census of every reader of the five fields (excluding the handler and
the self-test):

- **License — no indexing anywhere.** `LicenseStateName`
  (`pullover.cpp:1980-1989`) is a `switch` over 1..5 with
  `default: return "None"`. Pullover's stop-outcome logic
  (`pullover.cpp:2185-2193`) is an `==` chain (3/4/2/1) with an
  implicit else. Display sites (`ped_menus.cpp:870`,
  `pullover.cpp:2346`, `records_computelink.cpp:937`) all route
  through `LicenseStateName`. An out-of-range license displays
  "None", matches no outcome branch, and satisfies no
  `license == 4/5` court checks — **semantically wrong, memory-safe**.
  The audit explicitly declined to claim a downstream crash; the
  census backs that restraint.
- **Wanted / identified — truthiness only.** `if (p->wanted)`
  (`ped_menus.cpp:871`), `p->wanted != 0` (`ped_menus.cpp:3422`),
  `p->wanted ? "Yes" : "No"` (`pullover.cpp:2351`), question
  matching by equality against specific 0/1 option values
  (`ped_menus.cpp:1676-1677` is license; identified set to 1 at
  `ped_menus.cpp:859`). Any nonzero — including a negative — reads
  as "yes". Wrong semantics, no unsafe use.
- **Citations — displayed and derived.** Printed via `StrBuf::Num`
  (`pullover.cpp:2356`) — a negative prints as a negative number
  (cosmetic). More importantly, the live record's citations are
  **overwritten from the docket** on records sync:
  `live->citations = RecCitationCount(seed)`
  (`records_computelink.cpp:198, 223`), because the durable layer
  derives the count from filed citations. A bogus PF_CITATIONS write
  **self-heals** at the next sync.
- **TimesStopped — displayed and synced.** Printed via `StrBuf::Num`
  (`pullover.cpp:2381`); mirrored into the durable record by
  comparison (`records_computelink.cpp:230-231`). A negative value
  would persist into the durable record as-is (its unpack takes
  `int32_t(s[4])` unchecked, `:74`) — durable cosmetic corruption,
  no unsafe consumer.

### Caller set — who can actually call this

The API is LSPDNX's custom-native bus: `api.h`'s preamble states the
contract — "consumers (other NROs, .snb-bound scripts, and LSPDNX's
own modules) invoke these by hash." Any plugin or script running in
the same ScriptHookV-NX environment can invoke `PERSONA_SET` by its
frozen hash. That is the honest boundary the audit identifies.

Equally honest: **today's actual caller set is one** — the boot
self-test's citations round-trip (`selftest.cpp:211, 221`, the
Phase-1 fix's own code, value 3 plus restore). Every production
internal writer bypasses the native and writes `PersonaRec` fields
directly in C++ (records layer sets license 4/5,
`records_computelink.cpp:383-398`, `tools.cpp:245`; pullover
`timesStopped += 1`, `pullover.cpp:1160`; ped_menus
`identified = 1`, `citations += 1`). No third-party consumer of the
LSPDNX API is known to exist in the current environment. Exposure =
contract/future-integration risk at a deliberately public boundary,
not a present-day exploit path.

### Fix shape

Validate inside `H_PersonaSet`, **before** assignment, rejecting by
falling through to the existing failure path (result stays 0, no
mutation, no dirty) — the exact pattern `H_SetAgency` already uses
in the same handler table, and the only shape that preserves the
documented bool contract (`api.h:26`).

- **PF_LICENSE (enum): reject unless 0..5.** Reject, not clamp — a
  clamped enum silently falsifies court state (a clamped Revoked is
  a lie with legal consequences in-fiction), and the bool result
  exists precisely to signal refusal.
- **PF_WANTED, PF_IDENTIFIED (0/1 flags): reject unless 0 or 1.**
  Every consumer treats them as flags and the durable layer stores
  them as 0/1; accepting arbitrary nonzero values only manufactures
  states the rest of the tree never produces. (The `PF_PULLABLE`
  coercion precedent exists in the same switch; rejection is
  recommended for consistency with the enum rule — StarkillerVv's
  call at fix time.)
- **PF_CITATIONS, PF_TIMES_STOPPED (counters): reject negative;
  no upper bound.** Reject rather than clamp, for the contract
  reason: the handler returns bool, and `H_SetAgency` already uses
  refusal as its vocabulary. Clamping a negative to 0 would report
  success (result 1, dirty set) while silently falsifying the
  caller's intent — the failure becomes invisible. No upper bound
  is documented or implied by any consumer (in-tree increments are
  +1 per event; `int32_t` headroom is not a practical limit), so the
  defensible documented bound is `>= 0`, written into `api.h`.
- **PF_CONTRABAND, PF_PULLABLE: unchanged** (bitmask / bool
  coercion are already total).
- **Sites touched: `core.cpp` `H_PersonaSet` (validation in the
  switch) + `api.h` field comments (document the enforced ranges).**
  No caller changes: the sole in-tree caller passes 3 (in range),
  and direct C++ writers are unaffected by construction.

### Same-class check on the other handlers (one paragraph)

The class does not repeat. `H_PersonaGet` is read-only and returns
-1 for unknown fields; `H_PersonaEnsure` only allocates a slot;
`H_EventGet` validates its journal window (`idx >= evTotal ||
evTotal - idx > 32` → reject, `core.cpp:622-631`); `H_SetDuty`
coerces to 0/1; `H_SetAgency` range-checks 0..15; `H_PersonaSetPullable`
coerces to bool and sets dirty only on an actual change
(`core.cpp:600-616`) — it is the model the fix should resemble.
`H_PersonaSet` is the only handler in the table performing
unvalidated value writes.

---

## Finding 3 — Timer rollover robustness

### Verdict: CONFIRMED-WITH-CORRECTION

The vulnerable idiom exists at scale, exactly as described — but the
tree is **mixed**, not uniformly absolute: roughly half of all timed
conditions already use the wrap-safe subtraction form, and two of
the audit's four cited sites are themselves mixed (one compare of
each kind). Per-citation verification:

| Audit citation | Live-tree reality |
|---|---|
| `duty.cpp:274-279` | The deadline is **set** at `duty.cpp:253` and `:268` (`g_core.dutyDeadline = GET_GAME_TIMER() + 5000`; also `core.cpp:1905`) and **compared** at `duty.cpp:277`: `if (MISC::GET_GAME_TIMER() < g_core.dutyDeadline) return;` — absolute signed compare, class (a), as described. `dutyDeadline` is `int32_t` (`core_state.h:42`). |
| `callouts.cpp:1080-1088` | This region is the **tow-service** machine, and it is mixed: `svcAt` is `uint32_t` (`callouts.h:95`); the arrival timeout uses subtraction — `now - int32_t(s.svcAt) > 90000` (`:1085`, class b) — while the stage-2 gate uses an absolute compare — `now >= int32_t(s.svcAt)` (`:1088`, class a). |
| `callouts.cpp:1360-1393` | `CalloutDriveBuild`: the **overall** build deadline is subtraction — `now - int32_t(s.buildStartAt) > kCoBuildOverallMs` (`:1362`, class b); the **per-model** deadline is absolute — `s.buildStepAt = uint32_t(now + kCoModelLoadMs)` (`:1389`), `if (now <= int32_t(s.buildStepAt)) return false;` (`:1393`, class a). |
| `backup_pursuit.cpp:945-947` | The cited lines are the **assignment** side (`u.stageAt = now; u.deadline = now + 6000;`, `:945-947`; fields `int32_t`, `backup_pursuit.cpp:224-228`). The compares live in the unit tick and are absolute: `now > u.deadline` (`:1446, 1571, 1573`), `now >= u.stageAt + 2000` (`:1473, 1558`), `now >= u.workAt` (`:1626`) — class (a), as described in effect. |

### Census — timer idioms across `src/`

Basis: 109 `GET_GAME_TIMER()` call sites in 13 `.cpp` files (none in
headers), plus every compare site against a stored timer field.
Counts below are grep-derived **timed-condition sites**, by family;
`CalloutNow()` (`callouts.cpp:280`) and `PursuitNow()`
(`backup_pursuit.cpp:5113`) are the only `Now()` wrappers — there is
no other seam.

**Class (a) — absolute-deadline compares (vulnerable as described):
≈62 sites, 9 files.** A stored `stamp + duration` (or inline
`stamp + N`) is compared directly against now with `<`/`<=`/`>`/`>=`.
At the wrap, a deadline stamped just before 2^31 reads as "far
future" just after it (timeouts stall) and `now + N` stamped near
the limit overflows negative (timeouts fire instantly) — the two
failure flavours the audit names.

| File | Sites | Representative fields/compares |
|---|---|---|
| backup_pursuit.cpp | 20 | backup unit `deadline`, `stageAt + N`, `workAt`, `partnerAt`, `felonyAt`, `k9At`, both `suggAt` (incl. EMS `:3309`), `superviseAt` |
| custody.cpp | 16 | booking `g_book.at` / `cleanAt`, transport `g_ptx.at`, escort `e.holdAt` beat, entry `e.at` |
| traffic_manager.cpp | 6 | `loadDeadline`, `ldDeadline`, `closeDeadline`, `scanAt`, checkpoint `deployAt`, `nextTick` |
| callouts.cpp | 6 | `svcAt` stage gate, `buildStepAt`, scene `deadline` (12-min, `:3952`, compared in `uint32_t`), `stageAt`, `offerExpiresAt`, `nextOfferAt` |
| duty.cpp | 4 | `dutyDeadline`, garage `previewDeadline` + `deadline`, locker `stageDeadline` |
| tools.cpp | 4 | `flagUntil`, `alertUntil`, `markUntil`, `pollAt` |
| dls_mem.cpp | 4 | fleet-test `t.deadline` state machine (`:3837, 3873, 3887, 3890`) |
| ped_menus.cpp | 1 | service-vehicle stage gate `g_svc.at` (`:2563`) |
| menu.cpp | 1 fn | `NavStep` held-repeat `nextRepeat` (two compares, one function) |

**Class (b) — elapsed-since via subtraction (wrap-safe in practice):
≈57 sites, 11 files.** The condition computes `now - stamp` and
compares the difference against the interval. Semantics, stated
honestly: where both operands are `int32_t` (most sites; callouts
casts its `uint32_t` fields to `int32_t` first), the subtraction is
the conventional two's-complement difference — for any true interval
inside (−2^31, 2^31) ms it yields the correct signed elapsed on this
toolchain (formally, signed overflow is UB in the abstract machine;
the SDK's own helper, below, does the same subtraction in `uint32_t`
where it is strictly defined). Every in-tree interval is ≤ 300,000 ms
(the 5-minute coroner timeout, `backup_pursuit.cpp:3855`) — five
orders of magnitude inside the safe window. These sites are **not**
practically vulnerable. Families: pursuit/EMS elapsed logic
(`startedAt`, `phaseAt`, `lastBeat`, `stillSince`, … — 16 sites in
backup_pursuit.cpp alone), DLS hold-to-activate and scan budgets
(dls_mem.cpp ×10), doorlock probe/raycast windows (×4), custody
transport watchdog + anim windows (×6, including the hybrid form
`now - g_ptx.at > kPtx…TimeoutMs`, which measures a grace interval
*from a deadline stamp* by subtraction and is likewise wrap-safe),
callouts overall-build/away/bury timers (×4), station-log and
save throttles (`StationLogSaveDue`, `duty.cpp:367-371`, does the
subtraction in `uint32_t` then casts — the textbook form), the
MRPD IPL wait and station-blip cadence (duty.cpp ×3 with core.cpp's
save throttle), menu arm windows, TM style/action cadences, the
welcome card (core.cpp ×3 with dismiss), pullover/records frame-dt.

**Class (c) — non-deadline uses (unaffected):** LRU/oldest-stamp
ordering compares (TM `seenAt` ×2, ped_menus `usedAt` — relative
order of two stamps, disturbed only if the two stamps straddle the
wrap); identity stamps (`g_stop.startedAt` copied into backup's
`stopStamp` for stop↔unit matching — equality, not ordering);
callouts `startedAt` (written, no timer compare); the timer as a
random-seed input (`core.cpp:806`); pursuit clock **display**
formatting of an already-computed class-(b) elapsed (`% 60`,
`backup_pursuit.cpp:6218-6224`); pullover's own `superviseAt`/`holdAt`
(written in pullover.cpp, no compare read found in the tree).

**Shared helper:** none exists in LSPDNX's tree — every subsystem
hand-rolls its idiom, which is how the tree ended up mixed. One
exists one include away: the SDK ships
`ScriptHook::Util::Due / Elapsed / Every` in
`~/workspace/ScriptHookV-NX/include/shv/time.h` (unsigned-subtraction
based, with the header note "Keep intervals below 2^31 ms"). LSPDNX
includes it nowhere and calls none of the three (its only
`ScriptHook::Util` use is `SavedSettings`).

### Impact framing

`GET_GAME_TIMER()` returns `int32_t` (SDK `natives.h:8320`) — GTA's
millisecond timer, counting from **game launch**, not console
uptime: it resets every time the game restarts. 2^31 ms ≈ **24.9
days**. The trigger is therefore a single uninterrupted GTA V
session accumulating 24.9 days of timer time. Whether the timer
advances while the Switch sleeps with the game suspended is
**unknown on this port** (the timer is game-side; a suspended
process's clock typically freezes with it, which would make even a
weeks-long real-world session accumulate only awake time — but this
triage cannot verify the port's behaviour, and it doesn't change
the verdict either way). For any human play pattern the exposure is
effectively nil; at the boundary itself the failure is transient
misordered timeouts in class-(a) machines (a stalled backup-unit
timeout, an instantly-expired poll), self-clearing as post-wrap
deadlines are stamped. The audit's P3 rating is right.

---

## Build-block note — environment artefact, confirmed

The audit's build attempt died in the fingerprint audit on
`/home/oai/workspace/ScriptHookV-NX/targets/6e3e9b3af5746e74b615bd981080c9271bc226620/bindings.hpp`.
That profile **exists in our workspace**, verified on disk during
this triage at
`~/workspace/ScriptHookV-NX/targets/6e3e9b3af5746e74b615bd981080c9271bc226620/bindings.hpp`
— the identical relative path; the audit environment simply has no
ScriptHookV-NX clone (nor the `game_nx/elf_main.elf` third input).
This is the same workspace-inputs artefact class as Phase 1's
P2(i), reviewed-and-closed there: an environment limitation, not a
source defect, and not evidence about the candidate's build, which
was produced and byte-verified in the real workspace.

---

## Recommended disposition

Mirroring the audit's own order:

1. **Findings 1 + 2 as one separately scoped defensive fix** (when
   StarkillerVv orders it — nothing here is authorized yet):
   four unsigned-comparison lines in `DutyStore::Load`, validation
   in `H_PersonaSet`, and the `api.h` range documentation. Small,
   behaviour-identical for every record/value the current tree can
   legitimately produce, and deliberately **not** bundled with DLS
   or gameplay work. Optional rider, his call: the two sibling
   idiom sites (`records_computelink.cpp:72, 114`).
   Regression additions, adapted to this tree's boot-self-test idiom:
   - *Persisted words:* exercise the DutyStore parse against crafted
     words `0xFFFFFFFF` and `0x80000000` in w[1], w[2], w[5] (and
     w[7]) and assert the defaults land (agency 0, station 4,
     selAgency 0, snapshotState 0) with `agencyExplicit` both off
     and on. Honest implementation note: `DutyStore::Load` reads
     through `SavedSettings`, so a faithful test either factors the
     word-parse into a pure helper the test can call directly
     (recommended — it is also the only way to make the audit's
     "unit test" literal) or writes a crafted record through the
     same `SavedSettings<8>` into both slots under the
     capture → craft → assert → restore discipline of the Phase-1
     self-test fix.
   - *Persona writes:* on a scratch persona, assert
     `PERSONA_SET PF_LICENSE` with −1 and with 6 returns 0 and
     leaves the field **and** `g_core.dirty` untouched; same for
     PF_CITATIONS / PF_TIMES_STOPPED with −1, and PF_WANTED /
     PF_IDENTIFIED with 2; assert the in-range writes (license 5,
     citations 3 — the existing round-trip) still return 1 and
     apply. The existing stage-2 citations round-trip is unaffected
     by the fix (3 is in range).
   As with the Phase-1 fix, this changes the NRO hash deliberately;
   FEATURES stays pinned until hardware verification.
2. **Finding 3: defer as a separate robustness task — do not bundle,
   do not schedule against the weekend session.** Honest severity
   call: P3 is generous. The trigger needs ~24.9 days of accumulated
   in-game timer inside one unrestarted session; roughly half the
   tree is already wrap-safe; the failure at the boundary is
   transient and self-clearing. If it is ever taken, the cheapest
   correct scope is converting class-(a) compares to the
   subtraction form in place (no helper migration required),
   prioritising the long-lived machines (backup units, custody
   transport, TM deadlines) — and the audit's synthetic wrap tests
   would need a `Now()` seam the tree mostly doesn't have
   (`CalloutNow`/`PursuitNow` are the only two), which is a refactor
   in its own right. Record it as a known, bounded, accepted-for-now
   limitation.
3. **Weekend hardware session:** the five candidate acceptance
   checks first (promotion gate), then the subsystem scenarios in
   Appendix A, in the audit's order.

---

## Appendix A — Weekend hardware checklist (condensed from the audit)

Candidate acceptance first (all five, from the candidate review):
agency ≠ 2 with non-default preset + loadout survives two restarts ·
citations ≠ 3 unchanged after startup and after the self-test ·
self-test reports passed=8 · selections usable in gameplay · no
unintended change after a further normal restart. (The single
`EV_AGENCY_CHANGED` test event in the journal is by design and is
not a failure.)

Then, per subsystem — for each: record expected / observed / log
evidence / cleanup result, and whether the conclusion is
source-derived or hardware-verified.

**Duty & recovery** — enter duty, exit duty, restart mid-shift,
model-load failure if a safe hook exists. Cleanup assertions:
civilian snapshot neither lost nor consumed early; no stale
player-ped handle after the model swap; off-duty restore is exact
(model, weapons, components, props, face, health order).

**Traffic stops** — start a stop then leave the vehicle; cancel a
stop; switch vehicles; dismiss the target; go off duty mid-stop.
Cleanup assertions: no lingering stop state, blips, or persona
links; ALPR hits behave with menus/callouts open.

**Callouts** — cancel during each build phase; end a scene while a
pursuit, tow, or custody transfer is in progress; force a model
streaming failure. Cleanup assertions: no invisible mission
entities, no stranded tow vehicles, no orphaned blips, no stuck
active-callout state; the scene blip is buried.

**Backup / pursuits / EMS** — dismiss a unit while it is spawning;
officer or vehicle death; end a pursuit with units attached; K9
timeout; ambulance spawn and patient-loading timeouts; repeated
dispatch/cancel cycles. Cleanup assertions: entity count and
dispatch state return to baseline after each path.

**Custody / transport** — suspect already in custody when a callout
ends; transport vehicle destroyed or lost; both rear seats full;
drop-off interrupted; repeated custody actions on the same ped;
go off duty during transport. Cleanup assertions: a ped is never
owned by both callout cleanup and custody cleanup; no double-booked
or vanished subjects.

**Traffic Manager / tools** — place and delete the maximum prop
count; restart with a saved placed scene; toggle speed zones and
Close Road. Cleanup assertions: props, blips, speed zones, and
active flags consistent after restart; radar/ALPR state clean.

**DLS** — only after the candidate is verified: each stock vehicle
and config, each lighting stage in the 0→1→2→3→0 walk. Standing
rule: intensity/memory probes are one lamp, one field at a time,
and must show write readback plus restoration to Stock. A matching
NRO hash or a passing self-test is not evidence the live memory
layout is right — hardware observation is.
