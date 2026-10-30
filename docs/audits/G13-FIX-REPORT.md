# G-13 FIX REPORT — Callout Arrest verb routed through the custody detained→arrested upgrade

**Scope:** G-13 only (StarkillerVv's policy decision + GO, 2026-10-28;
standalone, separate from G-05). Evidence baseline:
`docs/GAMEPLAY-AUDIT-TRIAGE.md`, Finding G-13 (callout half reclassified
REACHABLE by the live-tree triage), re-verified against the live tree
below. Tree in: candidate `6cd6150f…` (P1 + P2 + G-01 + G-02 + G-03 +
G-04 + G-05). FEATURES.md not touched.

**His policy (binding):** route the callout Arrest verb through
`CustodyArrest()`'s detained→arrested upgrade — NOT a blanket gate on
the traffic-stop system, NOT blocking the STP-detain route.

**Candidate out:** `5afe01c2b4aaa968450ab183d3905c9e85c373acf68da9a6d41197981900767f`
· 929,792 B · ModuleId `6d62e85301eaa3868f98e062b62de5658791d41a`
(stack: P1 + P2 + G-01 + G-02 + G-03 + G-04 + G-05 + G-13).

---

## Step 1 — Audit (live tree, pre-fix line numbers)

### 1a. The callout Arrest verb, end to end

The verb is menu action `kCoActArrest` (callouts.cpp:2936), whose whole
body is:

```cpp
case kCoActArrest:
    if (subject && CalloutArrestPed(subject)) {
        if (s.arch != kCoArchA2 && s.arch != kCoArchA7)
            CalloutEndScene(1, true);
    }
    break;
```

`CalloutEndScene(1, …)` is the **arrested conclusion**: outcome 1
increments the callout log's arrested count and writes journal
outcome 3 (callouts.cpp:841–854). So whatever `CalloutArrestPed`
returns decides whether the callout is recorded as an arrest.

`CalloutArrestPed` (callouts.cpp:980–1000, pre-fix):

```cpp
bool CalloutArrestPed(Ped ped) {
    if (!ped || !ENTITY::DOES_ENTITY_EXIST(ped) ||
        ENTITY::IS_ENTITY_DEAD(ped, false) || CustodyHasEntry(ped))
        return CustodyHasEntry(ped);
    const int32_t idx = CustodyClaim(ped, kCustArrested);
    if (idx < 0) {
        Notify("Custody full - release or book a prisoner");
        return false;
    }
    ProbeCustodyNatives();
    if (g_cun.handcuffs) PED::SET_ENABLE_HANDCUFFS(ped, true);
    Ped officer = 0;
    if (PlayerReady(officer) && g_cun.handsUp)
        TASK::TASK_HANDS_UP(ped, 3000, officer, -1, 0);
    PushEvent(LxApi::EV_ARRESTED, int32_t(ped), 1);
    CustodyFeedName("Arrested ", &g_custody[idx], ped);
    CustodyLog("arrest", &g_custody[idx], ped);
    return true;
}
```

The defect is the guard: **any** existing custody entry — of either
base, in any state — short-circuits to `return CustodyHasEntry(ped)`,
i.e. `true`. The fresh-claim path below it (the real arrest: claim
with `kCustArrested`, handcuffs, hands-up beat, `EV_ARRESTED`,
feed, log) never runs. A detained entry passes because the guard
tests *presence*, never *state*.

Why a detained entry exists for a callout subject: the formal
traffic-stop system has no ownership gate. `CustodySubjectPed`
(custody.cpp:621) returns `g_stop.driver` as its first branch when a
stop is in phase 2 with the driver ordered out — with no check
against callout ownership — and the Detain verb
(`CustodyDetain`, custody.cpp:948) claims that ped with
`kCustDetained`. The exact repro sequence from the triage stands as
audited: A4 callout, Driver subject → Stage-3 traffic stop → Detain
→ end the stop (the entry is preserved by design) → callout page,
Arrest verb → guard returns `true` → scene closes outcome 1
("arrested") → the entry is still `base = kCustDetained`, and no
`EV_ARRESTED` was pushed by the verb (the detain pushed
`EV_ARRESTED` with param **0**, custody.cpp — `CustodyDetain`'s own
line; arrest is param **1**). Custody state and callout completion
disagree, and the journal is missing the arrest. **The triage's
account is exact; no material difference.**

### 1b. CustodyArrest()'s contract (custody.cpp:990–1033, pre-fix)

`CustodyArrest()` is the ped-menu Arrest verb. It takes no ped
parameter — its subject is `CustodySubjectPed(kCustodyHoldRange)`,
gated on duty (`Notify("Custody - on duty only")`) and on
`CustodyVerbContext` (officer on foot within range). Its contract
for an **existing** entry is the refusal guard (:994–1001):

```cpp
    int32_t idx = CustodyFind(subject);
    if (idx >= 0) {
        const CustodyEntry& e0 = g_custody[idx];
        if (e0.base == kCustArrested ||
            e0.state == kCustTransport || e0.state == kCustTackled) {
            Notify("Ped is already arrested");
            return;
        }
    }
```

and, past the gates (claiming first if `idx < 0`), the **upgrade
tail** — the code the fix routes through:

```cpp
    CustodyEntry& e = g_custody[idx];
    e.base = kCustArrested;
    e.cuffed = 1;
    if (e.state == kCustDetained) e.state = kCustArrested;
    ProbeCustodyNatives();
    if (g_cun.handcuffs) PED::SET_ENABLE_HANDCUFFS(subject, true);
    if (e.state == kCustArrested) {
        if (g_cun.handsUp)
            TASK::TASK_HANDS_UP(subject, 3000, officer, -1, 0);
        e.holdAt = 0; // the arrest leg takes it from the beat
    }
    PushEvent(LxApi::EV_ARRESTED, int32_t(subject), 1);
    CustodyFeedName("Arrested ", &e, subject);
    CustodyLog("arrest", &e, subject);
```

Contract points that matter for the routing:

- **States accepted for upgrade:** any entry whose base is
  `kCustDetained` and whose state is not `kCustTransport` /
  `kCustTackled`. The upgrade is in place: base → `kCustArrested`,
  cuff decision set, state `kCustDetained` → `kCustArrested`;
  movement states keep their state (the function's own comment:
  "an escort in progress stays an escort; only his base
  changes") — held / follow / seated entries upgrade by base
  alone, and the supervision arrest leg (`CustodyArrestLeg`)
  completes the cuffed presentation from the entry's state.
- **EV_ARRESTED:** pushed exactly once per upgrade, param 1 —
  the same push the fresh-claim paths make. (Detain pushes
  param 0.) Criterion 3 is therefore satisfied by construction
  if the verb routes through this tail: the event behaviour is
  not merely similar, it is the same code.
- **Idempotence:** an already-arrested entry is refused by the
  guard — no state change, **no second EV_ARRESTED**. A
  transport / tackled entry is refused the same way (same
  Notify). Note the tackle shape: `CustodyTackle` claims with
  `kCustArrested` and then sets `state = kCustTackled`
  (custody.cpp:2679–2696), so a tackled entry's base is already
  arrested — it is an arrest in progress, not a detain.
- **Failure shape:** `void` return; refusal is a Notify side
  effect only. The verb cannot be called programmatically for
  another ped — its subject is the player's current custody
  subject and it re-checks duty + proximity. **Consequence:**
  the fix cannot literally call `CustodyArrest()` from the
  callout verb (wrong subject selection, wrong gates, no
  result). The routing is therefore implemented by factoring
  the upgrade tail into a shared function (Step 2) — the same
  verbatim-extraction pattern as G-04's `EmsUnitOwned`.

### 1c. Caller census (blast radius)

- `CalloutArrestPed`: exactly one caller — the `kCoActArrest`
  menu action (callouts.cpp:2937 pre-fix). Nothing else.
- `CustodyArrest`: exactly one caller — the custody menu verb
  dispatch (custody.cpp:1403, `case 2`). (`CustodyArrestLeg` is
  a different function — the supervision completion leg.)
- `PursuitClaimSuspect`: two callers, both in `PursuitTick500`
  (backup_pursuit.cpp:6547 and :6567 pre-fix — the surrender-hold
  retry and the boxed-surrender completion).
- `CustodyHasEntry` consumers overall: the verb guard (the
  defect), the pursuit claim/gate (below), the threat sweep
  (1e), and a set of ownership/bookkeeping reads that test
  *presence* correctly and credit no arrest — scene-ped release
  skip (callouts.cpp:795), custody-ride detection (:815),
  EMS patient exclusion (backup_pursuit.cpp:3126), felony-stop
  occupant sequencing (:2170, "occupant secured" — presence is
  the correct predicate there), contact/menu binding
  (ped_menus.cpp:262/292/626), stop bookkeeping
  (pullover.cpp:989/1048) and checkpoint bookkeeping
  (traffic_manager.cpp:2475/2687/2754). None of those was
  touched.

### 1d. The pursuit half — determination: SAME defect, two sites, one of them operative

**Site 1 — `PursuitClaimSuspect` (backup_pursuit.cpp:5405).**
Identical shape to the callout verb:

```cpp
    if (PursuitCustodyOf(u.ped) >= 0) return true;
```

Any entry → claim success → both callers conclude
`PursuitFinish(kPuEndArrested)`. Entry untouched, no
EV_ARRESTED. **But it is currently shadowed:** both call sites
sit *below* the tick's endings gate in the same function, and
the gate fires on any entry first (site 2), so in the current
tick order the claim's early return cannot be the one that
concludes a pursuit over a detained entry. Latent as written,
live the moment tick order changes.

**Site 2 — the `PursuitTick500` endings gate
(backup_pursuit.cpp:6418–6421 pre-fix; the triage's ":6260"):**

```cpp
    if (PursuitCustodyOf(u.ped) >= 0) {
        PursuitFinish(kPuEndArrested);
        return;
    }
```

Same check shape (`entry exists ⇒ arrested conclusion`), same
false outcome (pursuit recorded arrested, entry still
detained, no EV_ARRESTED), and this is the **operative** site:
detain the bailed suspect by any route while the pursuit
stands open and the next 500 ms beat concludes the pursuit as
arrested over a detained entry.

**Determination:** the pursuit half is the identical seam by
the work order's own test — same check shape, same false
outcome — at both sites. Per the work order, the same upgrade
routing is applied at both and flagged here as the in-scope
sibling. One judgement inside that call, stated plainly for
his review: at the gate, the upgrade fires as part of the
pursuit's conclusion, so a suspect the player deliberately
*detained* mid-pursuit has his entry upgraded to arrested at
the moment the pursuit concludes — that is his stated policy
applied to the pursuit's only custody conclusion (make the
states agree by upgrading the entry), not a new gate: a
blocked entry does **not** conclude the pursuit, and nothing
about who may be detained has changed.

### 1e. NEW observed item — NOT edited: `CalloutThreatSweep`

The census found a third callout site with the same
disagreement, in a shape the triage did not name:
`CalloutThreatSweep` (callouts.cpp:3646) counts a threat ped
as resolved-in-custody on `CustodyHasEntry(p)` alone (:3667),
and when every threat is resolved with any custody it ends
the scene at outcome 1 (arrested). Its threat set includes
the **A4 Driver at stage 7** (the fled-driver stage — the
same archetype family as the repro), A2/A7 robbers/subjects,
and the A6 variant-0 warrant subject at stage 3.

It was **not** edited: it is a passive scene watch, not the
Arrest verb, and it was not in this scope's named fix set.
Its remedy also differs in kind from the verb's (a watch does
not claim or upgrade; the candidates are: require
`base == kCustArrested` to count as custody-resolved — a
detained threat then stays "active" until arrested, released
or fled — or route an upgrade through the sweep, which would
have a 500 ms watch mutating custody state). Recorded here
as a separate observed item for his decision (a G-13 sibling
scope if he wants it); the scenario table carries it as a
known-open row so nothing below overclaims.

---

## Step 2 — The fix (5 files; post-fix line numbers)

### custody.h (:126–152) — the outcome contract

New `CustodyArrestOutcome` enum (`kCustArrestNoEntry` /
`kCustArrestUpgraded` / `kCustArrestAlready` /
`kCustArrestBlocked`) + declarations for the two functions
below. Header-only; no state added.

### custody.cpp — the shared upgrade

- **`CustodyApplyArrest(e, subject, officer)` (:992)** —
  CustodyArrest's tail, factored out **verbatim**: base →
  `kCustArrested`, `cuffed = 1`, state detained → arrested,
  handcuffs visual, hands-up beat + `holdAt = 0`, then
  `PushEvent(EV_ARRESTED, ped, 1)`, feed, log — in the
  original order. One disclosed, behaviour-preserving delta:
  the hands-up line gained `&& officer` — in CustodyArrest
  the officer always holds a real handle (verb context), so
  the verb's behaviour is unchanged; the claim sites, whose
  own fresh paths skip the beat when `PlayerReady` fails,
  get the same skip instead of a task against handle 0.
- **`CustodyArrestClassify(base, state)` (:1014)** — the pure
  half of the decision, mirroring CustodyArrest's guard with
  the Already/Blocked split the claim sites need: arrested
  base → Already (this is where the tackled shape lands —
  it claims with the arrested base); detained base in
  transport/tackled state → Blocked; any other detained
  entry → Upgraded.
- **`CustodyUpgradeArrest(ped, officer)` (:1026)** —
  `CustodyFind` → classify → on Upgraded, run
  `CustodyApplyArrest` on the entry and return the outcome.
  Creates nothing; claiming stays with the claim sites.
- **`CustodyArrest()` (:1044)** — gates, guard, claim and
  messages byte-identical; its tail is now the one call
  `CustodyApplyArrest(g_custody[idx], subject, officer);`.

### callouts.cpp — the verb (:990)

The guard no longer treats an entry as success. The
dead/nonexistent cases return exactly what they returned
before (`CustodyHasEntry(ped)` — unchanged outcomes, including
dead-with-entry → true). A live subject **with** an entry now
routes through `CustodyUpgradeArrest`: Upgraded or Already →
`true`; Blocked → `false`, and since the caller's only action
on `false` is to *not* end the scene, the verb fails in the
scene's existing idiom (no conclusion, scene stays open,
entry untouched — no new Notify was added; the custody-full
Notify in the claim path is untouched). A live subject with
**no** entry runs the original fresh-claim path byte-for-byte.

### backup_pursuit.cpp — the pursuit sibling (flagged, §1d)

- **`PursuitClaimSuspect` (:5405):** the existing-entry branch
  routes through `CustodyUpgradeArrest` — Upgraded/Already →
  `true`; Blocked → `false`, which is exactly this
  function's standing contract (the surrender hold retries
  next beat). Fresh-claim path byte-identical.
- **`PursuitTick500` endings gate (:6430):** an entry whose
  base is already `kCustArrested` concludes
  `kPuEndArrested` as before (that case was always truthful).
  A merely detained entry now upgrades through
  `CustodyUpgradeArrest` (with the tick's own `officer`
  parameter) and concludes only on Upgraded; a Blocked entry
  (the transport bookkeeping) falls through — pursuit stays
  open, next beat re-evaluates. All other endings (lost,
  wrecked, given-up) and everything below the gate are
  untouched.

### selftest.cpp (:2427) — one Check2, see Step 4.

**Preserved exactly (criterion 5 + scope):** `StopCandidate` /
`StopBegin` / `CustodySubjectPed` and the four STP-detain
barriers are untouched — the traffic-stop system gained no
gate of any kind. CustodyArrest's gates/messages unchanged.
No G-04 (EMS) or G-05 (transport unwind) surface touched.
`CalloutThreatSweep` untouched (Step 1e).

---

## Step 3 — Scenario audit

| # | Scenario | Entry after | EV_ARRESTED | Conclusion | Verdict |
|---|----------|-------------|-------------|------------|---------|
| a | Callout arrest, subject has **no** custody entry | Fresh claim, base/state arrested, cuffed | pushed (param 1) by the original claim path | Scene ends outcome 1 | Unchanged — original path byte-identical |
| b | Callout arrest, subject **detained via traffic stop** (the repro) | **Upgraded in place**: base arrested, state detained→arrested, cuffed; arrest leg presents the package | pushed (param 1) by `CustodyApplyArrest` | Scene ends outcome 1 | **Fixed** — entry, journal and conclusion now agree |
| c | Callout arrest, subject **already arrested** | Untouched | none from the verb (the original arrest pushed its own) | Scene ends outcome 1 | Consistent — idempotent success, no duplicate entry, no second event; mirrors CustodyArrest's own already-arrested refusal split (Already ≠ Blocked) |
| d | Verb pressed **twice** (reachable where the scene survives the first press — A2/A7 don't end on the verb — or a re-press before teardown) | First press as (a)/(b); second press sees base arrested → Already | exactly one push total | No duplicate entry, no corruption | Consistent — criterion 4 |
| e | Subject detained by a **non-stop route** (ped-menu/contact Detain verb; checkpoint detain) | Same upgrade as (b) | pushed (param 1) | Scene ends outcome 1 | Same treatment, deliberately: the upgrade keys on the custody **entry**, not on which system created it — every detain route produces the same `kCustDetained` entry shape (`CustodyDetain` / checkpoint claim), so no route gets a different arrest semantics |
| f1 | Pursuit claim (surrender), suspect detained | Upgraded in place (or Already) | pushed on upgrade | `PursuitFinish(kPuEndArrested)` | **Fixed** (latent site — shadowed by f2 in current tick order, live if order changes) |
| f2 | Pursuit tick gate, suspect detained mid-pursuit | Upgraded in place, then conclusion | pushed on upgrade | `PursuitFinish(kPuEndArrested)` only after the entry is arrested | **Fixed** (operative site) |
| f3 | Pursuit tick gate, suspect already arrested / in transport bookkeeping | Already-arrested: untouched. Transport-detained: untouched, pursuit stays open, re-evaluated next beat | none at the gate | Arrested conclusion only for the already-arrested case | Consistent; transport case is the honest fall-through (no arrest credited that hasn't happened) |
| — | **Threat sweep** (A2/A7, A4 stage-7 driver, A6 v0): threat detained, never arrested via the verb | Entry stays detained | none | Scene can still end outcome 1 on presence alone | **KNOWN OPEN — not edited (Step 1e), his decision** |

Blocked-entry callout case (subject detained *and* in the
transport bookkeeping when the verb is pressed): the verb
returns `false`, the scene stays open, the entry is
untouched; once the transport resolves, a re-press takes the
normal path. The verb does not force an arrest over the
transport machine — that mirrors CustodyArrest's own refusal
of transport-state entries.

---

## Step 4 — Self-tests (honesty labels)

**Added: one stage-3 `Check2` (selftest.cpp:2427)** over
`CustodyArrestClassify` — the one pure seam this fix has.
It asserts the full decision matrix the claim sites depend
on: detained × {detained, held, follow, seated} → Upgraded;
detained × {transport, tackled} → Blocked; arrested ×
{arrested, tackled, transport} → Already (the tackled and
in-transport rows are the shapes that actually occur —
tackle claims with the arrested base; arrested prisoners
ride transport). The function reads only its two int
arguments: no entry is created or mutated, no native is
called, nothing is posted — provably side-effect-free, so
unlike G-05 there *is* a testable seam and it is tested.
Census (`.campaign/split/census.py`): **166 → 167** (+1
Check2; Check 9 / Check1 10 / Check2 148). `passed=8`
preserved by construction (stage-0 `Check` sites untouched).
The compound-`&&` shape follows the established stage-3
idiom, carrying its known caveat (an early failing probe
skips the later probes of this one check for that boot).

**Not tested in the boot test, plainly:** the verb, the
claim and the gate themselves — they act on live peds,
entries and scenes; exercising them at boot would mutate
live custody state and post feed lines (the G-05 reasoning).
Their shared core is CustodyArrest's own tail, factored
verbatim; its runtime passage is the hardware repro in
Step 6.

---

## Step 5 — Build and verification

**Touched files (5):** `src/custody.cpp`, `src/custody.h`,
`src/callouts.cpp`, `src/backup_pursuit.cpp`,
`src/selftest.cpp`. SHA-256 manifest over all 48 files under
`src/`, before vs after (re-verified after the builds):
exactly those five differ —

- `backup_pursuit.cpp` `097cb346…` → `06b17a98…`
- `callouts.cpp` `3dea53b7…` → `8d6ca90e…`
- `custody.cpp` `8c703e19…` → `1d3985b4…`
- `custody.h` `6807f070…` → `86993c86…`
- `selftest.cpp` `95c28dd4…` → `a3aed8dd…`

— the other 43 are byte-identical. The full unified diff
(257 lines) is appended as this report's Appendix, generated
against pre-fix copies whose SHA-256 values match the
pre-fix manifest, so the diff is exact.

**Builds — byte-identical pair.** `./build-inc.sh build`
(recompiled exactly 10 units: the five touched files plus
the `custody.h` fan-out — core, doorlock, traffic_manager,
pullover, ped_menus, menu) and clean `./build.sh` both
produced:

- **SHA-256:** `5afe01c2b4aaa968450ab183d3905c9e85c373acf68da9a6d41197981900767f`
- **Size:** 929,792 B (one page over the G-05 candidate —
  the added custody upgrade code)
- **ModuleId:** `6d62e85301eaa3868f98e062b62de5658791d41a`

`cmp` direct on the pair: identical. Audits on both runs:
fingerprint audit **5/5**, signature audit PASS, post-checks
PASS. `TASK_ARREST_PED` census **0**. Tests NRO restored
after the clean build (`build/tests/lspdnx-drawsoff-cr03.nro`,
`82d2bda5…`). FEATURES.md not touched — it still pins
`71984a4b…`.

**Acceptance criteria, mapped:** (1) the detained entry
itself becomes arrested — the upgrade mutates the existing
entry in place (§2). (2) Callout completion and custody
state agree — the verb reports success only when the entry
is arrested (upgraded or already). (3) EV_ARRESTED behaviour
preserved — the push is CustodyArrest's own tail, param 1,
once per upgrade, none on Already. (4) Repeated attempts
safe — scenario (d): second press classifies Already, no
duplicate entry, no second event. (5) The STP-detain route
and its four barriers are byte-untouched — no traffic-stop
file appears in the manifest delta at all (`pullover.cpp`
recompiled only because it includes `custody.h`; its source
hash is unchanged).

All of the above is **source- and build-verified here;
nothing is hardware-verified.** Runtime passage is Step 6.

---

## Step 6 — Hardware steps (weekend accumulated-candidate run)

Boot first: self-test `passed=8`, counted total **167**, the
two disclosed TM refusal lines (G-01/G-03 probes) — the G-13
check posts nothing.

1. **The repro (headline).** Take an A4 callout with a Driver
   subject. Before using the callout page, run a Stage-3
   traffic stop on the driver, order him out, **Detain** him,
   then end the stop. Open the callout page and press
   **Arrest**. Expected: the custody entry now reads
   **arrested** (Ped page / custody state), the subject gets
   the cuffed presentation, the scene concludes as arrested,
   and the journal (`stations.txt` event log) contains
   **EV_ARRESTED** for the arrest — where the pre-fix build
   showed a detained entry, no arrest event, and an
   "arrested" scene card.
2. **Repeat press.** On an A2/A7 scene (the verb doesn't end
   those), arrest a subject, then press Arrest on him again:
   nothing changes — one entry, no second EV_ARRESTED, no
   duplicate feed arrest line.
3. **Normal arrest regression.** A fresh callout subject with
   no custody entry: Arrest works exactly as before (claim,
   cuffs, scene concludes).
4. **Pursuit seam.** Start a pursuit, let the suspect bail,
   detain him through the custody verbs while the pursuit is
   still open: the pursuit should conclude as arrested
   **with** the entry upgraded to arrested and EV_ARRESTED in
   the journal (pre-fix: pursuit concluded arrested over a
   detained entry). Control case: a normal surrender
   (boxed-in) still concludes arrested as before.
5. **Detain stays detain.** Outside any callout/pursuit
   conclusion, detaining a ped and doing nothing else leaves
   him detained — the upgrade fires only from the three
   arrest-conclusion sites, never from a tick on its own
   (the pursuit gate only runs while a pursuit is active and
   concluding).

If the Step-1 repro cannot be staged in reasonable attempts
(the stop must land on the callout's driver specifically),
record it as **untested, not passed** — the same discipline
as G-05's boarding failure.

---

## Stacking note

The accumulated candidate is now **P1 + P2 + G-01 + G-02 +
G-03 + G-04 + G-05 + G-13** (`5afe01c2…`). The weekend run
remains the **final acceptance gate** for the whole stack;
FEATURES.md stays pinned to `71984a4b…` until it passes.

Open items this report deliberately leaves on the table:
the `CalloutThreatSweep` presence test (Step 1e — his
decision), and the previously recorded unscoped items
(G-14 minors, the Close-Road-during-load observation, the
records_computelink rider) — none touched here.

---

## Appendix — full unified diff (pre-fix → post-fix)

257 lines over the five touched files, generated against
pre-fix copies whose SHA-256 values match the pre-fix
manifest byte-for-byte, so the diff is exact.

```diff
--- a/src/custody.cpp
+++ b/src/custody.cpp
@@ -978,6 +978,60 @@
     CustodyFeedName("Detained ", &e, subject);
     CustodyLog("detain", &e, subject);
 }
+// The arrest tail, factored out verbatim (G-13): everything
+// CustodyArrest does to an entry once the ped is claimable —
+// the base upgrade, the cuff decision, the presentation
+// beat, EV_ARRESTED, the feed and the log. CustodyArrest
+// runs it after its gates; CustodyUpgradeArrest runs it on
+// an existing detained entry, so every route lands the
+// entry in exactly the same arrested state. The hands-up
+// beat needs a real officer handle (CustodyArrest's verb
+// context guarantees one; the claim sites pass theirs and
+// skip the beat when they have none, like their own claim
+// paths do).
+void CustodyApplyArrest(CustodyEntry& e, Ped subject,
+                        Ped officer) {
+    e.base = kCustArrested;
+    e.cuffed = 1;
+    if (e.state == kCustDetained) e.state = kCustArrested;
+    ProbeCustodyNatives();
+    if (g_cun.handcuffs) PED::SET_ENABLE_HANDCUFFS(subject, true);
+    if (e.state == kCustArrested) {
+        if (g_cun.handsUp && officer)
+            TASK::TASK_HANDS_UP(subject, 3000, officer, -1, 0);
+        e.holdAt = 0; // the arrest leg takes it from the beat
+    }
+    PushEvent(LxApi::EV_ARRESTED, int32_t(subject), 1);
+    CustodyFeedName("Arrested ", &e, subject);
+    CustodyLog("arrest", &e, subject);
+}
+// The pure half of the upgrade decision, mirroring
+// CustodyArrest's own existing-entry guard: an arrested
+// base already stands (a tackled entry claims with the
+// arrested base, so it lands here, not in Blocked); a
+// detained entry in the transport / tackled bookkeeping
+// refuses; any other detained entry upgrades.
+int32_t CustodyArrestClassify(int32_t base, int32_t state) {
+    if (base == kCustArrested) return kCustArrestAlready;
+    if (state == kCustTransport || state == kCustTackled)
+        return kCustArrestBlocked;
+    return kCustArrestUpgraded;
+}
+// G-13: route an existing detained entry through
+// CustodyArrest's upgrade. The claim sites (the callout
+// Arrest verb, the pursuit claim, the pursuit tick's
+// custody gate) call this instead of counting any entry
+// as an arrest, so custody state and their conclusions
+// can no longer disagree.
+int32_t CustodyUpgradeArrest(Ped ped, Ped officer) {
+    const int32_t idx = CustodyFind(ped);
+    if (idx < 0) return kCustArrestNoEntry;
+    CustodyEntry& e = g_custody[idx];
+    const int32_t outcome = CustodyArrestClassify(e.base, e.state);
+    if (outcome == kCustArrestUpgraded)
+        CustodyApplyArrest(e, ped, officer);
+    return outcome;
+}
 // Arrest: the original's shipped recipe opens it — hands up
 // for the 3 s cuffing beat, the handcuffs flag set — and the
 // supervision cadence's arrest leg (CustodyArrestLeg) completes
@@ -1015,20 +1069,7 @@
             return;
         }
     }
-    CustodyEntry& e = g_custody[idx];
-    e.base = kCustArrested;
-    e.cuffed = 1;
-    if (e.state == kCustDetained) e.state = kCustArrested;
-    ProbeCustodyNatives();
-    if (g_cun.handcuffs) PED::SET_ENABLE_HANDCUFFS(subject, true);
-    if (e.state == kCustArrested) {
-        if (g_cun.handsUp)
-            TASK::TASK_HANDS_UP(subject, 3000, officer, -1, 0);
-        e.holdAt = 0; // the arrest leg takes it from the beat
-    }
-    PushEvent(LxApi::EV_ARRESTED, int32_t(subject), 1);
-    CustodyFeedName("Arrested ", &e, subject);
-    CustodyLog("arrest", &e, subject);
+    CustodyApplyArrest(g_custody[idx], subject, officer);
 }
 // The shared refusal shape for the movement verbs.
 bool CustodyMoveGate(Ped subject, CustodyEntry*& eOut,
--- a/src/custody.h
+++ b/src/custody.h
@@ -123,6 +123,33 @@
 extern CustodyBooking g_book;
 extern CustodyTransport g_ptx;
 int32_t CustodyClaim(Ped ped, int32_t base);
+// G-13 (2026-10-28 gameplay audit): the outcome of asking
+// custody to make an EXISTING entry arrested. The claim
+// sites (the callout Arrest verb, the pursuit claim and the
+// pursuit tick's custody gate) may only report an arrest
+// when the entry itself is arrested — a merely detained
+// entry upgrades in place through CustodyArrest's own
+// detained→arrested path (CustodyUpgradeArrest), an entry
+// already arrested stands as-is, and an entry in the
+// transport / tackled bookkeeping refuses for now.
+enum CustodyArrestOutcome : int32_t {
+    kCustArrestNoEntry = 0,  // no entry for the ped
+    kCustArrestUpgraded = 1, // detained entry upgraded in
+                             // place (EV_ARRESTED pushed)
+    kCustArrestAlready = 2,  // entry already arrested;
+                             // untouched, no second event
+    kCustArrestBlocked = 3,  // entry in transport / tackled
+                             // state; untouched
+};
+// The pure half of the upgrade decision (base/state only —
+// the self-test exercises this matrix directly).
+int32_t CustodyArrestClassify(int32_t base, int32_t state);
+// Upgrade the ped's existing detained entry to arrested,
+// exactly as CustodyArrest's upgrade path does (same tail:
+// base, cuff decision, presentation, EV_ARRESTED, feed,
+// log). Returns a CustodyArrestOutcome. No entry is created
+// here — claiming stays with the claim sites.
+int32_t CustodyUpgradeArrest(Ped ped, Ped officer);
 void CustodyFeedName(const char* verb, const CustodyEntry* e, Ped ped);
 void CustodyLog(const char* kind, const CustodyEntry* e, Ped ped);
 void CustodyTick();
--- a/src/callouts.cpp
+++ b/src/callouts.cpp
@@ -977,10 +977,27 @@
 // The scene arrest (CUSTODY.md's recipe, verbatim shape): claim
 // into Custody, cuffs visual + hands-up, EV_ARRESTED. Custody
 // owns the ped from here — the registry release skips him.
+// G-13 (2026-10-28 gameplay audit): an EXISTING entry is not
+// by itself an arrest — a subject the player already detained
+// (e.g. through a traffic stop mid-callout) used to pass
+// this verb on the entry's presence alone, so the scene
+// closed as arrested while the entry stayed detained and
+// no EV_ARRESTED was pushed. Now the entry upgrades through
+// CustodyArrest's own detained→arrested path first; only an
+// entry that IS arrested (upgraded or already) reports
+// success, and a blocked entry fails the verb — the caller
+// leaves the scene open.
 bool CalloutArrestPed(Ped ped) {
     if (!ped || !ENTITY::DOES_ENTITY_EXIST(ped) ||
-        ENTITY::IS_ENTITY_DEAD(ped, false) || CustodyHasEntry(ped))
+        ENTITY::IS_ENTITY_DEAD(ped, false))
         return CustodyHasEntry(ped);
+    if (CustodyHasEntry(ped)) {
+        Ped officer = 0;
+        PlayerReady(officer);
+        const int32_t outcome = CustodyUpgradeArrest(ped, officer);
+        return outcome == kCustArrestUpgraded ||
+               outcome == kCustArrestAlready;
+    }
     const int32_t idx = CustodyClaim(ped, kCustArrested);
     if (idx < 0) {
         Notify("Custody full - release or book a prisoner");
--- a/src/backup_pursuit.cpp
+++ b/src/backup_pursuit.cpp
@@ -5405,7 +5405,19 @@
 bool PursuitClaimSuspect() {
     PursuitState& u = g_pu;
     if (!u.ped || !ENTITY::DOES_ENTITY_EXIST(u.ped)) return false;
-    if (PursuitCustodyOf(u.ped) >= 0) return true;
+    if (PursuitCustodyOf(u.ped) >= 0) {
+        // G-13 (the callout verb's sibling seam): an existing
+        // entry counts only if it IS arrested — a detained
+        // entry upgrades through CustodyArrest's own path,
+        // and a blocked entry returns false, so the standing
+        // retry contract leaves the suspect surrendered and
+        // the next beat tries again.
+        Ped officer = 0;
+        PlayerReady(officer);
+        const int32_t outcome = CustodyUpgradeArrest(u.ped, officer);
+        return outcome == kCustArrestUpgraded ||
+               outcome == kCustArrestAlready;
+    }
     // An arrest claim, like every other claim site: this
     // function sets the handcuffs, plays the cuffing beat and
     // posts EV_ARRESTED — the entry's base is kCustArrested, so
@@ -6415,10 +6427,28 @@
         PursuitFinish(kPuEndLost); // gone entirely: he got away
         return;
     }
-    if (PursuitCustodyOf(u.ped) >= 0) {
+    const int32_t custodyIdx = PursuitCustodyOf(u.ped);
+    if (custodyIdx >= 0 &&
+        g_custody[custodyIdx].base == kCustArrested) {
         PursuitFinish(kPuEndArrested);
         return;
     }
+    if (custodyIdx >= 0) {
+        // G-13: the suspect is in custody but merely DETAINED
+        // (e.g. detained through a traffic stop or the custody
+        // verbs while the pursuit stood open) — that is not
+        // an arrest, and this gate used to conclude the
+        // pursuit as one anyway. Upgrade the entry through
+        // CustodyArrest's own path and conclude only once
+        // the entry itself is arrested; a blocked entry
+        // (transport bookkeeping) leaves the pursuit open
+        // and the next beat re-evaluates.
+        if (CustodyUpgradeArrest(u.ped, officer) ==
+            kCustArrestUpgraded) {
+            PursuitFinish(kPuEndArrested);
+            return;
+        }
+    }
     if (ENTITY::IS_ENTITY_DEAD(u.ped, false)) {
         PursuitFinish(kPuEndWrecked);
         return;
--- a/src/selftest.cpp
+++ b/src/selftest.cpp
@@ -2424,6 +2424,49 @@
                            g_chk.stage == chkWasStage &&
                            g_tm.loading == tmWasLoading2);
                 }
+                // G-13 (2026-10-28): the custody upgrade
+                // classification — the pure half of
+                // CustodyUpgradeArrest, which the callout
+                // Arrest verb, the pursuit claim and the
+                // pursuit tick's custody gate now route
+                // through. The matrix mirrors CustodyArrest's
+                // own existing-entry guard: a detained entry
+                // in a standing / movement state upgrades; a
+                // detained entry in the transport / tackled
+                // bookkeeping is blocked; an arrested base
+                // already stands — including the tackle
+                // shape (claims with the arrested base, state
+                // tackled) and an arrested prisoner in
+                // transport. The function reads only its two
+                // int arguments — no entry, no native, no
+                // state is touched, nothing is posted.
+                Check2(CustodyArrestClassify(kCustDetained,
+                                             kCustDetained) ==
+                           kCustArrestUpgraded &&
+                       CustodyArrestClassify(kCustDetained,
+                                             kCustHeld) ==
+                           kCustArrestUpgraded &&
+                       CustodyArrestClassify(kCustDetained,
+                                             kCustFollow) ==
+                           kCustArrestUpgraded &&
+                       CustodyArrestClassify(kCustDetained,
+                                             kCustSeated) ==
+                           kCustArrestUpgraded &&
+                       CustodyArrestClassify(kCustDetained,
+                                             kCustTransport) ==
+                           kCustArrestBlocked &&
+                       CustodyArrestClassify(kCustDetained,
+                                             kCustTackled) ==
+                           kCustArrestBlocked &&
+                       CustodyArrestClassify(kCustArrested,
+                                             kCustArrested) ==
+                           kCustArrestAlready &&
+                       CustodyArrestClassify(kCustArrested,
+                                             kCustTackled) ==
+                           kCustArrestAlready &&
+                       CustodyArrestClassify(kCustArrested,
+                                             kCustTransport) ==
+                           kCustArrestAlready);
                 // Report: capture the boot results for the file
                 // writer (the writer adds the DLS memory backend's
                 // live rows; Run() writes the file again when they
```
