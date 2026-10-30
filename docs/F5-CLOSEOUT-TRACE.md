# F5 CLOSEOUT TRACE — the two integration questions on candidate 4a62ea51

Desk trace, read-only on the working tree at candidate
`4a62ea51…` (build/lspdnx.nro SHA-256 verified
`4a62ea5129c73400459c51cf9d38dcbeecf706eed30dad93caff925c9c80ea13`
before tracing). No code changed, nothing built. Line numbers are the
current tree's.

## Decisions, up front

- **Q1 — PROTECTED.** Every route that can reach `StopFleeFootArm`
  passes through `StopScenarioRoll`, whose entry gate fails closed to
  comply when `g_sn.leaveVeh` is unprobed — a flee-foot outcome
  cannot be *selected* in that state, so the arm's unguarded leave
  call is unreachable with the native unavailable. The inconsistency
  with the bail arm is cosmetic: the pursuit side has no equivalent
  outer gate, so its local guard is load-bearing there. No
  correction required. (In the unreachable hypothetical, the two
  arms degrade identically anyway — §Q1.3.)
- **Q2 — COVERAGE COMPLETE.** `CustodyHasEntry` and
  `PursuitCustodyOf` are the *same predicate over the same store*:
  both scan `g_custody[]` for `state != kCustFree && ped == handle`.
  Every custody-claim path in the tree creates its entry through the
  single writer `CustodyClaim`, which writes `e.ped` / `e.state`
  synchronously inside the claim call — there is no second store, no
  deferred recording, and no keying difference for a check to be
  blind to. Every claim path that can land inside either supervisor's
  window is visible to that supervisor on its next tick. The
  guarantee "any custody claim prevents a later flee" stands as
  stated. No correction required.

No minimal delta is specified: neither decision requires one.

---

## Q1 — Stop-side native availability / probe discipline

### Q1.1 What the probe is

`g_sn.leaveVeh` latches once in `ProbeStopNatives()`
(src/pullover.cpp:158–160 — `if (g_sn.probed) return; g_sn.probed =
true;`), at src/pullover.cpp:186:

```cpp
g_sn.leaveVeh = nativeIsAvailable(0x02f1caac7cb77e47ULL);  // TASK_LEAVE_VEHICLE
```

`nativeIsAvailable` (ScriptHookV-NX, source/script/native_caller.cpp:200–204)
is true iff the host native table holds a handler for the hash that
is not the `missing_native` stub and is executable. The latch is
run-once and is never cleared anywhere in the tree, so the flag's
value cannot change between a stop's roll and any sequence the roll
starts seconds later. If `ProbeStopNatives` had somehow never run,
every `g_sn` flag reads false — the safe direction, per Q1.2.

The bail arm's guard, for comparison — src/backup_pursuit.cpp:5937–5938,
inside `PursuitBailExitArm`:

```cpp
if (g_sn.leaveVeh && veh && ENTITY::DOES_ENTITY_EXIST(veh))
    TASK::TASK_LEAVE_VEHICLE(ped, veh, 0);
```

The arm under review — src/pullover.cpp:1810–1811, inside
`StopFleeFootArm`:

```cpp
if (veh && ENTITY::DOES_ENTITY_EXIST(veh))
    TASK::TASK_LEAVE_VEHICLE(drv, veh, 0);
```

### Q1.2 Every route into the arm, and the probe state on each

`StopFleeFootArm` (src/pullover.cpp:1794) has exactly **one** caller,
its funnel `StopScenarioFleeFoot` (src/pullover.cpp:1491–1495).
`StopScenarioFleeFoot` has exactly **two** callers in the whole tree:

| # | Route | Call site | Probe coverage |
|---|-------|-----------|----------------|
| A | Residual dice → flee-foot outcome | `StopScenarioRoll` → src/pullover.cpp:1638 | The roll's entry gate (below) |
| B | Standoff hold expiry → break and run | `StopStandoffTick` → src/pullover.cpp:1968 | Inherited: the standoff state exists only because the roll created it (below) |

**The covering check (both routes).** `StopScenarioRoll` opens at
src/pullover.cpp:1507–1508:

```cpp
if (!g_sn.randomInt || !g_sn.driveWander || !g_sn.smartFlee ||
    !g_sn.leaveVeh) {
    StopLogCp("scenario=comply (unprobed)");
    … return false;
}
```

With `leaveVeh` unprobed the roll fails closed to comply **before
any outcome is classified** — no flee-car, no flee-foot, no shoot
branch, no standoff. The roll itself is called from exactly two
arrival sites, `StopHardStop` (src/pullover.cpp:2010) and
`StopArrived` (src/pullover.cpp:2025), both through this one gated
function; there is no other entry to the scenario machinery.

- **Route A** is inside the roll, downstream of the gate by
  construction.
- **Route B** never passes the gate at run time, but it does not
  need to: the standoff state it serves is created at exactly one
  site, inside the roll at src/pullover.cpp:1600 (`s.standoff = 1`,
  shoot branch), downstream of the same gate. A standoff — and
  therefore its hold-expiry funnel call — can exist only in a world
  where the gate already passed with `leaveVeh` probed, and the
  probe latch (Q1.1) cannot flip afterwards. The 12 s hold cannot
  outlive the probe state that admitted it.

**The shoot-foot branch (asked about explicitly).** It does *not*
reach the arm at all. `StopShootFootArm` (src/pullover.cpp:1666,
called only from the roll at :1585) runs its own sequence;
`StopShootFootFlee` (src/pullover.cpp:1679, called from
`StopShootFootTick` at :1742 and :1764) issues `TASK_SMART_FLEE_PED`
directly and never calls the funnel or the arm. Its relevance is
sibling, not route: `StopShootFootArm`'s own leave issuance
(src/pullover.cpp:1676–1677) is likewise unguarded — and likewise
covered, since its only caller is the roll, and the foot branch is
additionally gated inside the roll on `g_sn.shootAt`
(src/pullover.cpp:1552–1554 region). The standoff's own leave
(src/pullover.cpp:1605–1606) is the third instance of the same
shape, behind the same gate. So the stop side's pattern is uniform:
*leaves are issued unguarded locally because the roll's fail-closed
set is the guard.* (For contrast, the tree does guard locally where
no outer gate exists: the order-out verb checks
`if (!g_sn.leaveVeh) return;` at src/pullover.cpp:2803.)

**Why the bail side guards locally.** `PursuitBail` is reached from
pursuit supervision, which has no fail-closed outcome gate —
`PursuitStart` calls `ProbeStopNatives()` (src/backup_pursuit.cpp,
in `PursuitStart`) merely to latch availability; nothing refuses a
pursuit, or a bail, when `leaveVeh` is unprobed. The arm's local
guard at :5937 is therefore the *only* protection on that side, and
it is load-bearing. The asymmetry the review flagged is real but it
is an asymmetry of *where the gate lives*, not of whether one
exists.

### Q1.3 What would happen anyway — the degraded behaviours compared

Suppose, purely hypothetically, the arm were reached with the
native unavailable. The call is **not** a crash and not undefined:
the SDK's `invoke` routes through `NativeInvoker::Invoke`
(ScriptHookV-NX, source/script/native_caller.cpp:99–135), which
detects a missing/invalid handler (including the `missing_native`
stub), records `NativeCall_MissingHandler` / `NativeCall_
InvalidHandler`, clears the results and returns without calling
anything. The leave simply never happens. Tick by tick, the stop
supervisor then: polls the exit test (`g_p2n.inAnyVeh &&
!IS_PED_IN_ANY_VEHICLE(q.ped, false)`, src/pullover.cpp:1826–1827),
never confirms, and at the 3,500 ms window expiry issues the flee
through the gate's FleeLate path — with the final issuance itself
re-gated on `g_sn.smartFlee` (src/pullover.cpp, `StopFleeFootTick`).

The bail side in the same state: the arm's guard skips the leave
call but the arm **still arms** (the guard wraps only the call,
src/backup_pursuit.cpp:5937–5938), its tick polls identically, and
at its own 3,500 ms expiry it issues smart-flee through the same
FleeLate path, likewise re-gated on `g_sn.smartFlee`
(`PursuitBailExitTick`). The end states are indistinguishable: one
wasted no-op invoke on the stop side is the entire behavioural
difference. Neither side polls forever; neither strands the suspect.

### Q1 decision — PROTECTED

Every route into `StopFleeFootArm` is covered by the roll's
fail-closed probe set at src/pullover.cpp:1507–1508, which includes
`g_sn.leaveVeh`: route A directly, route B by the standoff's sole
creation site inside the gated roll plus the run-once probe latch.
The bail arm's local guard is not evidence of a stop-side hole; it
is the same discipline placed where that side's architecture needs
it. **No correction.** (If a future change ever admits a flee-foot
outcome without passing the roll — a new funnel caller — the
covering argument dies with it and the arm should gain the bail
arm's guard at that time; that dependency is worth one line in the
funnel's comment whenever that file is next touched, but it is a
documentation nicety, not a correction to this candidate.)

---

## Q2 — Custody-check coverage across both systems

### Q2.1 The two checks are the same predicate over the same store

Stop supervisor's read — `CustodyHasEntry` (src/custody.cpp:301),
defined over `CustodyFind` (src/custody.cpp:294–300):

```cpp
int32_t CustodyFind(Ped ped) {
    if (!ped) return -1;
    for (int32_t i = 0; i < kCustodyCap; ++i)
        if (g_custody[i].state != kCustFree && g_custody[i].ped == ped)
            return i;
    return -1;
}
```

Bail supervisor's read — `PursuitCustodyOf`
(src/backup_pursuit.cpp:5461–5467):

```cpp
int32_t PursuitCustodyOf(Ped ped) {
    for (int32_t i = 0; i < kCustodyCap; ++i)
        if (g_custody[i].state != kCustFree &&
            g_custody[i].ped == ped)
            return i;
    return -1;
}
```

Same array (`g_custody[]`, the custody store), same predicate
(non-free state, raw ped-handle equality), same keying — neither
check keys on persona, seed, or slot; *slot* is only the return
value. The one textual difference, `CustodyFind`'s `ped == 0`
early-out, is immaterial: claims always store a real ped handle
(Q2.2), so a 0 query cannot match a live entry under either
function. There is no pursuit-side linkage or subset for the bail
check to be a partial view of — it is a second loop over the first
system's store. (The pursuit code reads the store directly
elsewhere in the same spirit, e.g. src/backup_pursuit.cpp:6896–6898.)

### Q2.2 The claim census — one writer, synchronous recording

Every entry creation in the tree goes through the single writer
`CustodyClaim` (src/custody.cpp:573), which records the claim
**synchronously, inside the call, before any task, feed, or journal
side-effect** (src/custody.cpp:580–582):

```cpp
CustodyEntry& e = g_custody[slot];
e.ped = ped;
e.state = base;
```

A grep of every `CustodyClaim(` call site and every direct
`g_custody[…].state` write outside custody.cpp confirms no other
creation path: outside writers only *read* the store
(src/backup_pursuit.cpp, src/callouts.cpp), and inside custody.cpp
every other `.state =` write is a transition on an entry that
already exists (held/follow/entering/seated/transport/tackled/
releasing, the clear at :662) — visible to both checks from the
original claim onward, since neither check reads `base` or the
specific state, only non-freeness.

| # | Claim path | Creates via | Stop check sees it | Bail check sees it |
|---|------------|-------------|:---:|:---:|
| 1 | **Detain verb** — `CustodyDetain` (src/custody.cpp:1027), claim at :1043 (`kCustDetained`). The STP page, CompuTeLink-adjacent menus and the DUI checkpoint's Detain all funnel to this one function. | `CustodyClaim` | ✓ | ✓ |
| 2 | **Arrest verb** — `CustodyArrest` (src/custody.cpp:1124): claim leg at :1143 (`kCustArrested`) when no entry exists; `CustodyApplyArrest` at :1149 on the entry either way. | `CustodyClaim` | ✓ | ✓ |
| 3 | **Tackle** — `CustodyTackle` (src/custody.cpp:3649), claim at :3653 (`kCustArrested`). Fired from the custody supervision tick (src/custody.cpp:4204) and the ped-menu press route (src/ped_menus.cpp:691) when `CustodyTackleContext` (src/custody.cpp:759) holds. | `CustodyClaim` | ✓ | ✓ |
| 4 | **Callout scene arrest** — `CalloutArrestPed` (src/callouts.cpp:1206): claim at :1219 (`kCustArrested`) when no entry exists. | `CustodyClaim` | ✓ | ✓ |
| 5 | **Pursuit surrender completion** — `PursuitClaimSuspect` (src/backup_pursuit.cpp:5676): claim at :5694 (`kCustArrested`) when no entry exists. | `CustodyClaim` | ✓ | ✓ |
| 6 | **G-13 upgrade route** — `CustodyUpgradeArrest` (src/custody.cpp:1103). Creates **nothing**: returns `kCustArrestNoEntry` when no entry exists; on an existing entry it upgrades detained → arrested in place (`CustodyApplyArrest`). Callers: the Arrest verb's in-place path, `CalloutArrestPed` (:1215), `PursuitClaimSuspect` (:5685), the pursuit tick's custody gate (src/backup_pursuit.cpp:6912). | — (mutation of an entry rows 1–5 already created) | ✓ (entry visible since its claim) | ✓ |
| 7 | **Boot self-test fixture** — src/custody.cpp:4407–4415 writes synthetic entries (ped 4242) directly, with the live store saved beforehand and restored after. Boot-time only, not a gameplay claim path. | direct write (test) | n/a | n/a |

Checked and **not** claim paths: the transport verbs and booking
(they refuse without an existing entry — `CustodyMoveGate`,
src/custody.cpp:1158–1161, "Not in custody - detain or arrest
first"); EMS (no custody writes anywhere); the Tier 4 choreography
(`ChoreoCustodyClaimed`, src/callouts.cpp:4936, is a *read* of the
same store for beat evaluation, not a writer).

### Q2.3 Timing — no deferred recording, no race inside a tick

Because `CustodyClaim` writes the store synchronously (Q2.2), a
claim exists in `g_custody[]` from the moment the claiming call
runs. Both supervisors re-read the store at the top of every beat,
before any issuance, and custody sits *inside* the shared gate
ahead of the exit poll and the timeout:

- Stop tick, per frame — custody read at src/pullover.cpp:1824
  (`alive && CustodyHasEntry(q.ped)`), fed into `FleeExitGate`
  before `out`/timeout are consulted; the flee issue sits below the
  gate's Stop return.
- Bail tick, per 250 ms beat — custody read at
  src/backup_pursuit.cpp:5946 (`alive && PursuitCustodyOf(q.ped)
  >= 0`), same gate, same precedence.

The runtime is a single cooperative script thread: a claim can only
be *made* by code running in some other tick (a menu press, the
custody tick, pursuit supervision), never interleaved inside the
supervisor's own gate evaluation. So the worst case is bounded and
harmless: a claim landing one beat after a supervisor's read is
seen at the next read (≤ 1 frame stop-side, ≤ 250 ms bail-side),
and since the flee can only be issued *from within* a supervisor
tick after that tick's custody read returned "none", there is no
interleaving in which a recorded claim and a flee issuance coexist.
Handle recycling is not a divergence risk: both checks use the
identical raw-handle equality, so neither can be fooled where the
other is not; and within either window the ped is existence- and
death-checked every beat, with death taking the gate's Stop branch
before the flee issue in all cases.

### Q2.4 Window reachability — which claims can actually land

**Stop window** (flee-foot driver; stop already ended `kStopFled`;
3.5 s; supervisor reads per frame):

| Claim path | Grade | Evidence |
|---|---|---|
| Tackle (#3) | **Reachable** | The designed case — the remedy's own comment names it ("a tackle mid-exit", src/pullover.cpp, `StopFleeFootTick`). The officer chases the exiting driver; the claim writes the store and the per-frame read stops the sequence, including on the beat the exit would have confirmed. |
| Detain / Arrest verbs (#1, #2) | **Reachable (narrow)** | Subject resolution (`CustodySubjectPed`) covers a contact-bound ped with no entry, officer on foot within range — the driver, once the stop has ended, is an ordinary approached ped under the target-agnostic doctrine. Realistically needs the officer already adjacent in a 3.5 s window, but nothing in the state machine forbids it — and if it lands, the same store write makes it visible next frame. |
| Callout arrest (#4) | Impossible for this ped | `CalloutArrestPed` is invoked on callout scene actors only; the stop's driver is not a scene ped, and no path routes him into it. |
| Pursuit surrender (#5) | Impossible for this ped | The foot-flee branch starts no pursuit; `PursuitClaimSuspect` acts only on `g_pu.ped`. |

**Bail window** (pursuit suspect bailing; pursuit tearing down or
already down; 3.5 s; supervisor reads per 250 ms beat):

| Claim path | Grade | Evidence |
|---|---|---|
| Pursuit surrender (#5) | **Reachable** | The designed overlap: the suspect surrenders during the bail exit window and pursuit supervision completes `PursuitClaimSuspect`; the entry is in the store before the bail tick's next beat, which reads custody before the exit poll. (The pursuit tick's own custody gate at src/backup_pursuit.cpp:6896–6918 reaches the same store the same way.) |
| Tackle (#3) | **Reachable** | The bail's stated purpose is a foot chase the custody tackle flow owns ("Custody's tackle/arrest flow owns the catch from here" — `PursuitBail`'s header). A tackle mid-window claims through the same writer; visible next beat. |
| Detain / Arrest verbs (#1, #2) | Impossible by binding | `CustodySubjectPed` deliberately skips a system-owned subject ("a read-only owned subject is skipped here so a claim can never steal him from his owning system", src/custody.cpp, subject-resolution comment ~:695) — the pursuit suspect is system-owned while the pursuit/bail owns him. |
| Callout arrest (#4) | Impossible for this ped | Scene actors only, as above. |

Every **Reachable** row writes through `CustodyClaim` into the one
store both checks scan — so for each, the corresponding supervisor
sees the claim on its next tick and the gate's Stop branch makes
the flee unissuable from that tick on, the resolution beat
included (the custody operand is computed before, and takes
precedence over, both the exit confirmation and the timeout in
`FleeExitGate`).

### Q2 decision — COVERAGE COMPLETE

The review's concern was that the shared gate proves precedence
only for the custody state its caller supplies, and the two callers
supply *different functions*. The trace shows the functions are
the same predicate over the same store, and the store has exactly
one creation writer, recording synchronously. There is no claim
path — reachable or theoretical — that records a claim anywhere
either check cannot see on its next tick. The guarantee as stated
("any custody claim prevents a later flee") is supported by the
code as written. **No correction.**

---

## Closeout summary

| Question | Decision | Correction |
|---|---|---|
| Q1 — stop-side probe discipline | **PROTECTED** (roll's fail-closed set, src/pullover.cpp:1507–1508, covers both routes into the arm; bail arm's local guard is that side's only gate) | None |
| Q2 — custody-check coverage | **COVERAGE COMPLETE** (`CustodyHasEntry` ≡ `PursuitCustodyOf` over the single `g_custody[]` store; sole writer `CustodyClaim`, synchronous) | None |

F5's two integration questions are answered at source level with no
delta specified. Any acceptance of the remedy remains
StarkillerVv's verdict on this trace.
