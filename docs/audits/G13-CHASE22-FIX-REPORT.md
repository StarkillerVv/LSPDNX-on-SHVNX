# G-13 STAGE-22 CORRECTION REPORT — CalloutChaseTick500 arrested-base requirement

**Scope (his authorization, 2026-10-28):** the stage-22 item
recorded as the separate open item in
`docs/G13-SIBLING-FIX-REPORT.md` §1e — one condition in one
branch of one function. Nothing else. Separate candidate
identity; the accepted sibling candidate `92f8c64f…` remains
its own attributable baseline (and the G-13 candidate
`5afe01c2…` the baseline under it) — both delivery files are
untouched on disk (verified below).

**His decision (binding, implemented verbatim):** the
stage-22 custody conclusion requires the driver's custody
entry to have `base == kCustArrested`. A detained driver must
not produce an arrested outcome. The tick must **not**
automatically upgrade the driver, pursuit handling is not
altered, chase deadlines are not changed, and the other
chase outcomes are preserved exactly.

**Candidate (new):**
`b8f3c3b546a1a9b3f6847645cc960435e9b3b866a30e9340f1ac17a4dc91bb4a`
· 929,792 B · ModuleId `c1788613dc94a99d1f82656250aa3df878135d04`
**Stack:** P1 + P2 + G-01 + G-02 + G-03 + G-04 + G-05 + G-13 +
G-13-sibling + G-13-stage-22. **FEATURES.md still pins
`71984a4b…`.** Nothing in this report is hardware-executed;
runtime passage is the weekend run (framing at the end).

---

## Step 1 — Audit (live tree, pre-fix line numbers unless noted)

### 1a. What stage 22 is, and who reaches it

Stage 22 is **"fled, unlatched"**: a chase-descriptor driver
fled by car and the pursuit latch refused him
(`PursuitStartFromCallout` returns false because a pursuit is
already running elsewhere), so no pursuit owns him and the
callout scene supervises him itself through
`CalloutChaseTick500` (callouts.cpp:3872). The tick is entered
from `CalloutSceneTick500` for **any** scene stage ≥ 20,
*ahead of* the deadline and abandon rules (post-fix
callouts.cpp:4002–4005; the comment there: "the pursuit owns
the endings — the deadline and abandon rules below do not
apply").

Stage 22 is entered through exactly **two** transitions, both
latch refusals:

1. **Arrival flee refused** — `CalloutChaseFlee`
   (callouts.cpp:3854–3868), called from the arrival engage
   (callouts.cpp:4032–4033) when `s.stage == 0 &&
   CalloutIsChaseDesc()`. On refusal the driver takes a
   drive-wander task and `s.stage = 22` (:3865).
   `CalloutIsChaseDesc` (callouts.cpp:3840–3848) names the
   descriptors: **A6 variants 9–16** and **A4 variants 9–11**
   (parked stolen / moving-offence skins).
2. **Intercept refused** — the High Speed Pursuit skin spawns
   already rolling (A6 variant 17, `kCoFxWander21` planned at
   callouts.cpp:1924–1927 inside the `kCoArchA6` chase-skin
   branch, variants 9–17 at :1882–1887) at **stage 21**
   (:1335); closing inside 150 m fires the latch, and on
   refusal `s.stage = 22` (callouts.cpp:3893).

So stage 22 is **not A4-only**: A4 v9–11, A6 v9–16, and the
A6 HSP skin (via stage 21) all reach it. (The sibling report
framed the site as "the A4 driver"; this audit corrects the
*reach*, not the defect — the defect site is single.) In
every case the stage-22 block keys on the Driver-role ped,
`drv = CalloutRolePed(kCoRoleDriver)`.

### 1b. OUTCOME CENSUS — every conclusion reachable at stage 22

`CalloutChaseTick500`'s stage-22 block (pre-fix
callouts.cpp:3912–3933) evaluates its legs **in order** on
each 500 ms pass. The census below lists every branch that
can end or resolve the stage-22 scene, its outcome code and
journal effect, its trigger, and whether this fix touches
it. Outcome semantics are `CalloutEndScene`'s (callouts.cpp:
720): outcome 1 increments the arrested count
(`g_calloutLog.arrested += 1`, :847) and writes journal
outcome 3 (:848–851 maps outcome 0→2, 1→3, 2→4); the
`true` second argument posts the Code 4 card.

**Reached inside `CalloutChaseTick500` at stage 22:**

| # | Branch (pre-fix lines) | Trigger | Conclusion | Touched? |
|---|---|---|---|---|
| C1 | Driver gone (:3914–3917) | `!drv \|\| !DOES_ENTITY_EXIST(drv)` | `CalloutEndScene(2, true)` — outcome 2 (escaped/gone), journal 4 | **No** |
| C2 | Driver dead (:3918–3921) | `IS_ENTITY_DEAD(drv)` | `CalloutEndScene(0, true)` — outcome 0 (death), journal 2 | **No** |
| C3 | **Custody scan (:3922–3927)** | a `g_custody` entry for `drv` — pre-fix: **any** entry (`state != kCustFree && ped == drv`), base never read | `CalloutEndScene(1, true)` — outcome 1 (arrested), journal 3, arrested count +1 | **YES — the only branch touched.** Post-fix the trigger additionally requires `base == kCustArrested` (post-fix :3932–3939) |
| C4 | Distance rule (:3928–3932; post-fix :3940–3945) | driver > 300 m (2D) from the officer | `CalloutEndScene(2, true)` — outcome 2 (escaped), journal 4. No S9 wanted consequence on this leg (unlike the threat sweep's fled leg) | **No** — code byte-identical. A detained driver now *reaches* it (see §1c) |
| C5 | Fall-through (end of function) | none of C1–C4 fires | **No conclusion.** The scene stays open at stage 22; nothing is written; the next 500 ms pass re-evaluates | **No** — the pre-existing non-conclusion state |

**Tick-wrapper guards in `CalloutSceneTick500`, evaluated
before the chase fork (post-fix lines):**

| # | Guard | Trigger | Effect on a stage-22 scene | Touched? |
|---|---|---|---|---|
| W1 | Blip keeper + build gate + `PlayerReady` (:3966–3993) | build still streaming, or officer not resolvable | Tick stands down; no conclusion that pass | **No** |
| W2 | Officer dead (:3995–3998) | `IS_ENTITY_DEAD(officer)` | `CalloutEndScene(6, false)` — outcome 6 (officer down). Fires **before** the chase fork, so it is reachable for stage-22 scenes | **No** |

**Explicitly NOT reachable at stage 22 (for the record):**

| # | Rule | Why unreachable |
|---|---|---|
| N1 | Deadline (:4007) — 12-minute, outcome 5 | The chase fork (:4002–4005) returns into `CalloutChaseTick500` first. Chase stages were already exempt from the deadline before this scope; unchanged |
| N2 | Abandon (:4011–4020) — officer > 650 m for 10 s, outcome 4 | Same reason |
| N3 | `CalloutThreatSweep` | Chase stages never reach it (the fork returns first) — which is precisely why this site needed its own correction after the sibling fix |

Two boundary notes, for completeness: inside
`CalloutEndScene`, the stage ≥ 20 pursuit teardown
(callouts.cpp:739) is a **no-op** for stage-22 scenes — no
pursuit is linked, by construction of "unlatched". And the
general scene-teardown paths outside the tick (off-duty end,
dispatch/manager conclude) can end any scene through
`CalloutEndScene` directly; they are not conclusions
`CalloutChaseTick500` reaches, and none was touched.

### 1c. Fall-through trace — where a merely detained driver goes

Take the stage-22 driver the player has caught and
**detained** (entry exists, `base == kCustDetained`), standing
at the officer — the physical norm, since the custody
machine holds a detained ped at the officer:

- **Pass N:** C1 does not fire (he exists — the custody
  machine owns him) → C2 does not fire → **C3:** the scan
  finds his entry, but `base == kCustDetained`, so the
  condition is false → **C4:** distance ≈ 0, does not fire →
  **C5:** the function returns. Nothing is written on that
  pass: no journal entry, no count change, no entry
  mutation, stage stays 22. The scan is read-only.
- **Passes N+1, N+2, …** are identical, until exactly one of
  the census conclusions fires:
  - he is **arrested via a legitimate route** — the
    Custody-page Arrest verb's upgrade (the G-13 machinery:
    `CustodyUpgradeArrest` → `CustodyApplyArrest`, which
    itself pushes EV_ARRESTED) or a fresh arrest claim — his
    base becomes `kCustArrested`, and the next pass's C3
    fires: outcome 1, with entry, journal and conclusion
    **agreeing**;
  - he **dies** → C2, outcome 0;
  - he is **released** (entry cleared) and then gets
    > 300 m away, or despawns → C4 (or C1), outcome 2;
  - the **officer dies** → W2, outcome 6.
- **The detained-but-distant corner, named explicitly:** if
  a detained-base driver is somehow > 300 m from the officer
  on a pass, C4 fires outcome 2 (escaped). Pre-fix, C3 fired
  first regardless of distance and reported outcome 1. This
  is the one reachability change outside C3 itself, and it
  is exactly the authorized shape: a non-matching scan falls
  through to the *unchanged* chase logic, precisely as a
  no-entry driver already did pre-fix. (By machine
  construction a detained ped stands at the officer, so this
  is a corner, not a flow — but the review should see it
  here rather than discover it.)

Conclusion of the trace: the fix invents **no** new
completion path (it adds one conjunct to an existing
condition — no new branch, ending, Notify or state write),
and a detained driver stays subject to exactly the
pre-existing chase lifecycle — C1/C2/C4/W2 bound him, and
N1/N2 did not apply to stage 22 before this scope and still
do not. His scene does not hang on any state this fix
introduced; it waits, as an unresolved stage-22 scene always
could, on the player's arrest/release decision or on a
census outcome.

### 1d. The entry-access idiom at the site

The stage-22 block already scans the extern registry
`g_custody[kCustodyCap]` directly (the defect site *is* a
registry scan; `CustodyFind` remains custody.cpp-internal).
The fix adds the `base` conjunct to that same scan — the
identical shape the sibling fix used in this same file
(callouts.cpp:3693–3701) and the G-13 pursuit gate used in
backup_pursuit.cpp:6430–6432. **No accessor, state or
declaration was added.**

---

## Step 2 — The fix (one file: src/callouts.cpp)

The stage-22 custody scan (pre-fix :3922–3927):

```cpp
    for (int32_t i = 0; i < kCustodyCap; ++i)
        if (g_custody[i].state != kCustFree &&
            g_custody[i].ped == drv) {
            CalloutEndScene(1, true);
            return;
        }
```

becomes (post-fix :3932–3939; comment + scan):

```cpp
    // G-13 stage-22 correction (2026-10-28 gameplay
    // audit): the custody conclusion requires the driver's
    // entry to be ARRESTED (base == kCustArrested) — the
    // same test the threat sweep took in the G-13 sibling
    // fix. Presence alone used to end the scene at outcome
    // 1 over a merely detained driver, while his entry
    // stayed detained. A detained (or entry-less) driver
    // falls through to the distance rule below; this tick
    // never upgrades or arrests anyone itself.
    for (int32_t i = 0; i < kCustodyCap; ++i)
        if (g_custody[i].state != kCustFree &&
            g_custody[i].ped == drv &&
            g_custody[i].base == kCustArrested) {
            CalloutEndScene(1, true);
            return;
        }
```

Semantics: an arrested-base driver concludes outcome 1
exactly as before. A detained-base driver — or none —
falls through to the *unchanged* distance rule and the
*unchanged* fall-through, exactly as a non-matching scan
did pre-fix. No upgrade call, no new Notify/feed, no
pursuit-file change, no deadline or timing change, no
change to any other chase stage (20/21 blocks above are
byte-identical) or any other outcome. No comment-only
touches elsewhere in the file.

---

## Step 3 — Scenario audit

| # | Scenario | Result after the fix |
|---|---|---|
| (a) | Driver arrested (`base == kCustArrested`, any state incl. `kCustTransport`) | C3 fires; scene concludes outcome 1, journal 3, arrested count +1 — **as before**. The condition reads base; an arrested prisoner committed to transport still concludes, because a real arrest stands behind it |
| (b) | Driver merely detained | **No arrested conclusion.** The chase continues under its other outcomes (census §1b): death → outcome 0 (C2); released-and-gone or despawn → outcome 2 (C4/C1); officer down → outcome 6 (W2); arrest via a legitimate route → outcome 1 on a later pass (row d). No deadline applies at stage 22 (N1 — pre-existing) |
| (c) | Driver with no custody entry | Scan finds nothing → distance / fall-through — **identical** to pre-fix (presence was false and fell through the same way) |
| (d) | Driver detained at one pass, arrested via a legitimate route before a later pass | The upgrade sets `base = kCustArrested` and pushes EV_ARRESTED at the verb; the next chase pass (≤ 500 ms) fires C3 and concludes outcome 1 — entry, journal and conclusion **agree** |
| (e) | Driver dead / fled / despawned per the other conditions | **Unchanged.** Dead → C2 outcome 0 (precedes the custody scan, byte-identical); > 300 m → C4 outcome 2; nonexistent → C1 outcome 2 |
| (f) | The Blocked shape (detained base, `kCustTransport` state) | Does **not** conclude. `state != kCustFree` is true but `base == kCustDetained` fails the new conjunct — the same shape the G-13 pursuit gate refuses to credit, and consistent with his ratified pursuit ruling |

---

## Step 4 — Self-test decision (honesty label: none added)

**No check added; census delta 0 (167 → 167**: Check 9 /
Check1 10 / Check2 148, recounted with
`.campaign/split/census.py`; **passed=8 preserved** by
construction — `selftest.cpp` is byte-identical per the
manifest).

Reasoning, the sibling's precedent applied to this site:
the changed condition reads the **live** custody registry;
there is no pure seam here to exercise without inventing
one — a boot check would have to write `g_custody`
(mutating live state) or read whatever entries happen to
exist (nondeterministic), both outside the framework's
provably-side-effect-free standard. The predicate applied —
*arrested-base is the arrest* — is the same classification
the tree's existing pure seam `CustodyArrestClassify(base,
state)` encodes and the **G-13 Check2 already exercises over
the full base×state matrix**; that coverage stands and is
not re-claimed here as new. The scan's runtime passage over
live entries is hardware-side (Step 6).

---

## Step 5 — Build + verify

- **Touched files: exactly 1** — `src/callouts.cpp`
  (`787f2e05…` → `f7a2854f…`). 48-file `src/` manifest
  before/after: the other **47 byte-identical** (including
  `selftest.cpp`, `custody.cpp`, `custody.h`,
  `backup_pursuit.cpp`).
- **Incremental** `./build-inc.sh`: exactly **1 unit**
  recompiled (callouts.cpp; no header touched, no fan-out),
  relinked. **Clean** `./build.sh`: full rebuild. The two
  artifacts are **byte-identical** (`cmp` direct).
- **Identity:** SHA-256
  `b8f3c3b546a1a9b3f6847645cc960435e9b3b866a30e9340f1ac17a4dc91bb4a`
  · size **929,792 B** (unchanged from the sibling — the
  change fits the same page) · ModuleId
  `c1788613dc94a99d1f82656250aa3df878135d04`.
- **Audits:** fingerprint audit **5/5**, signature audit
  PASS, NRO post-checks PASS — on both runs.
- **TASK_ARREST_PED census: 0** (tree-wide grep).
- **Tests NRO restored** after the clean build:
  `build/tests/lspdnx-drawsoff-cr03.nro` back at `82d2bda5…`.
- **Baselines retained:** `~/workspace/lspdnx-92f8c64f.nro`
  re-hashed after delivery prep — still
  `92f8c64f1a7912b2485c8b914e9a7b61e41302e99348b01a891b24a222bad791`;
  `~/workspace/lspdnx-5afe01c2.nro` still
  `5afe01c2b4aaa968450ab183d3905c9e85c373acf68da9a6d41197981900767f`.
  Both untouched.
- **Delivery files:** candidate at
  `~/workspace/lspdnx-b8f3c3b5.nro` (SHA verified on disk
  against the build output); source tree at
  `~/workspace/lspdnx-src-b8f3c3b5.zip` (66 files,
  integrity-tested; its `callouts.cpp` hash-verified
  against the tree).

Nothing runtime is claimed by any line above.

---

## Step 6 — Hardware steps (weekend run; combined with G-13's and the sibling's)

1. **Boot:** self-test `passed=8`, counted total **167**;
   the two disclosed TM refusal lines (G-01/G-03 probes) as
   before; this fix posts **no** boot line.
2. **Detained does not conclude (headline):** take a chase
   callout (A4 v9–11 or A6 v9–16 skin) **while another
   pursuit is already running elsewhere**, so the latch
   refuses and the driver flees unlatched (stage 22) — or
   take High Speed Pursuit and let the intercept latch
   refuse the same way. Catch the driver and **detain** him
   through the custody verbs (do NOT arrest). The scene
   must stay **open** — no Code 4 card, no arrested count —
   while his entry reads detained. Then arrest him (Custody
   page) → the scene concludes outcome 1 within a beat,
   entry arrested, EV_ARRESTED in the journal.
3. **Outright-arrest control (unchanged):** same stage-22
   setup, but arrest the driver without a detain first →
   the scene concludes outcome 1 as before.
4. **Other chase outcomes still reachable:** an unlatched
   driver who is never caught gets > 300 m away (or
   despawns) → outcome 2; a driver who dies → outcome 0.
5. **Negative control:** detain the stage-22 driver, then
   release him and stay nearby — the scene must not
   conclude as arrested; it ends only via a census outcome
   (he leaves → outcome 2, or a later arrest → outcome 1).

Standing caveat, as before: any scenario that cannot be
staged in reasonable attempts is recorded **untested, not
passed**. (Note the staging constraint for step 2: stage 22
requires the pursuit latch to refuse, i.e. a pursuit already
running elsewhere — if that cannot be arranged, this scope's
headline check is exactly such an untested item, and the
source record stands on its own.)

---

## Stacking note + weekend framing

The accumulated candidate is now
**P1 + P2 + G-01 + G-02 + G-03 + G-04 + G-05 + G-13 +
G-13-sibling + G-13-stage-22** at `b8f3c3b5…`.
**FEATURES.md remains pinned to `71984a4b…`** — promotion
happens only on a full pass of the weekend hardware
acceptance, which is the final gate for the whole stack.
No G-10 EMS work is included in or implied by this scope —
that audit is a separate, later item on his order.
