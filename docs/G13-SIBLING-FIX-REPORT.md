# G-13 SIBLING FIX REPORT — CalloutThreatSweep custody condition

**Scope (his authorization, 2026-10-28):** the G-13 sibling item
recorded as known-open in `docs/G13-FIX-REPORT.md` §1e — one
condition in one function. Nothing else. Separate candidate
identity; the G-13 candidate `5afe01c2…` remains the attributable
baseline and its delivery files are untouched on disk (verified
below).

**His decision (binding, implemented verbatim):** the sweep's
custody condition counts a threat as arrested **only** when its
custody entry has `base == kCustArrested`. Merely detained
subjects stay unresolved by the custody condition. The sweep
must **not** upgrade or arrest anyone — no `CustodyUpgradeArrest`
call from the watch (explicitly rejected). All other resolution
conditions and the scene lifecycle are preserved exactly.

**Candidate (new):**
`92f8c64f1a7912b2485c8b914e9a7b61e41302e99348b01a891b24a222bad791`
· 929,792 B · ModuleId `dc9fb9e8fd56f29bdc3f818e31dbb8689fa580e1`
**Stack:** P1 + P2 + G-01 + G-02 + G-03 + G-04 + G-05 + G-13 +
G-13-sibling. **FEATURES.md still pins `71984a4b…`.** Nothing in
this report is hardware-executed; runtime passage is the weekend
run (framing at the end).

---

## Step 1 — Audit (live tree, pre-fix line numbers)

### 1a. The sweep, in full

`CalloutThreatSweep` (callouts.cpp:3660–3717 pre-fix) runs on the
scene 500 ms tick. It first resolves the officer (`PlayerReady`;
not ready → `false`, scene untouched), then walks the scene's
four ped slots. A slot is a **threat** iff (:3669–3679):

- role is `kCoRoleRobber` (any archetype), or
- A2 and role is Subject or Second, or
- A4, role is Driver, and `s.stage == 7` (the fled-driver stage), or
- A6, variant 0, stage 3, and role is Subject (the warrant
  subject who fled at Check ID).

Per threat ped, conditions evaluate **in this order**:

1. **Gone:** `!p || !DOES_ENTITY_EXIST(p)` → slot skipped
   entirely — neither resolves nor blocks.
2. **Dead:** `IS_ENTITY_DEAD` → resolved (contributes the
   outcome-0 leg).
3. **Custody (THE DEFECT, :3684–3688):** `CustodyHasEntry(p)` —
   entry *presence*, any base, any state → resolved +
   `anyCustody`.
4. **Fled:** 2D distance from the officer > 300 m → resolved +
   `anyFled`, with the S9 consequence (the fled subject takes a
   wanted record, live persona + durable record).
5. **Otherwise** → `return false` immediately: a threat is
   still active, the scene stays open.

After the loop: if nothing resolved, `false`. Otherwise
`CalloutEndScene(anyCustody ? 1 : anyFled ? 2 : 0, true)` —
outcome 1 is *arrested*: it increments the arrested count and
writes journal outcome 3 (callouts.cpp:841–854). So pre-fix, a
merely detained threat closed the scene as an arrest the
custody entry never recorded — the G-13 disagreement, through
the passive watch instead of the verb.

**Callers (the only three):** the scene tick at :4062 (A2/A7,
stage ≥ 1), :4065 (A4, stage == 7), :4074 (A6 variant 0,
stage == 3).

### 1b. The entry model and the accessor idiom

A custody entry (custody.h:36–39) carries `base` — set at claim
to `kCustDetained` or `kCustArrested`, changed only by the
arrest upgrade — and `state`, the machine state (`kCustDetained`,
`kCustArrested`, `kCustHeld`, `kCustSeated`, `kCustTransport`,
…). Presence is `CustodyHasEntry(p)` = `CustodyFind(p) >= 0`
(custody.cpp:235–242), where `CustodyFind` scans the extern
registry `g_custody[kCustodyCap]` for `state != kCustFree &&
ped == p`. `CustodyFind` itself is custody.cpp-internal (no
header declaration); the established idiom for reading an
entry's fields from another unit is the direct registry scan —
used by the G-13 pursuit gate (backup_pursuit.cpp:6430–6432:
index + `g_custody[idx].base == kCustArrested`) and inside this
very file (callouts.cpp:3905–3907 pre-fix). The fix uses that
idiom; **no accessor, state or declaration was added.**

### 1c. What bounds a scene whose threat stays active

The sweep is not a scene's only ending. In the same tick,
before the sweep is reached: officer dead → outcome 6; the
**12-minute deadline** anchored at accept (callouts.cpp:2296)
→ outcome 5 ("call timed out - cleared"); **abandon** (officer
> 650 m away for 10 s) → outcome 4. Chase stages (≥ 20) leave
this tick entirely — the pursuit owns their endings. A threat
the custody condition no longer resolves can therefore keep a
scene open, but no scene is unbounded.

### 1d. Classification — case (a) vs case (b) (his addendum)

The addendum requires every sweep-fed family to be classified,
with source evidence, as either **(a)** *the scene remains open
correctly while its subject is merely detained* (custody
condition unsatisfied; other conditions/deadline govern), or
**(b)** *the archetype becomes impossible to complete through
its intended gameplay path because its only designed resolution
was detain-via-sweep*.

Two pieces of universal evidence first:

- **Detain is an intermediate state by design, never a
  resolution.** custody.h:104–106, on `kCustDetained`:
  *"detained (not arrested): hands up, no cuffs, no record —
  release or arrest are the only ways out."* No scene in the
  tree was designed to end *because* a subject is detained;
  detain-via-sweep closing scenes was the defect, not a design.
- **The upgrade route is always reachable.** `CustodyArrest()`
  (custody.cpp:1044) resolves its subject through
  `CustodySubjectPed(kCustodyHoldRange)` (custody.cpp:621),
  whose final branch returns the **nearest ped holding a
  custody entry** within 4.5 m (custody.cpp:656–668) — any
  detained callout subject standing by the on-duty officer is
  the Custody page's subject, and the verb upgrades his entry
  in place (`CustodyApplyArrest`). This route does not depend
  on the callout page's action rows at all.

Per family:

| Family (sweep gate) | Classification | Evidence |
|---|---|---|
| **A2** (stage ≥ 1) | **(a)** | The callout page itself offers the Arrest row at the sweep stages — stage 1 (`descIdx != 26`, callouts.cpp:2574 pre-fix numbering) and the failed-check stage 2 — routing through `CalloutArrestPed`, which since G-13 upgrades a detained entry before reporting success. The Custody-page route above is a second path. Other endings intact: Let Go row (outcome 0), death (0), flee (2), deadline (5), abandon (4). |
| **A7** (stage ≥ 1) | **(a)** | Stage 1 offers "Arrest Robber" (callouts.cpp:2712) → same G-13 verb route; Custody-page route also available; death/flee/deadline/abandon intact. |
| **A4 stage 7** (fled driver) | **(a)** | The callout page's Arrest row at stage 7 is conditional (the DUI gate in the A4 row block), so the guaranteed route here is the Custody page's Arrest verb — which is this family's own claim machinery: the fled driver is caught and handled through the custody verbs, and detain→arrest is that system's designed verb pair (custody.h:104–106). Death (0), escape > 300 m (2), deadline (5) and abandon (4) all still close the scene. |
| **A6 v0 stage 3** (fled warrant subject) | **(a)** — the closest to the line, stated plainly | By design this stage has **no action rows** and the sweep is his only resolution machinery (C-F3 comment at the caller). But the machinery's designated instrument is a custody *arrest*: a fresh arrest claim, a tackle claim, or the Custody-page upgrade of a detain all produce `base == kCustArrested` and resolve on the next pass. What changed is only that the intermediate *detain* step no longer closes the call by itself. The subject stays in hand, the player can finish the arrest at any moment, and the 12-minute deadline / abandon rule bound the scene if he doesn't. Completable through its intended path — arrest the subject — so **(a)**, not (b). |

**Case (b) verdict: none.** No sweep-fed archetype's only
designed resolution was detain-via-sweep. In every family a
detained subject keeps a live intended route to arrested
(callout Arrest row and/or the Custody page's verb), and every
family keeps its non-custody endings. One corner worth naming
inside A2: descriptor 26 (Open Carry) with a *passed* check
deliberately never offers Arrest — "a lawful carrier is never
offered Arrest" — and its designed ending is the Let Go row.
Pre-fix, detaining that carrier through the custody verbs
would have closed the call as an *arrest* (outcome 1) over a
man the design says must not be arrested at all; post-fix the
scene correctly stays with its release-type endings. That is
case (a) in its purest form.

**Honest consequence of the change, stated once:** a scene
whose threat the player merely detains and then neither arrests
nor releases now stays open until another condition fires or
the 12-minute deadline clears it (outcome 5). That is the
intended behaviour of his decision — the scene may not report
an arrest that did not happen — and it is bounded, per §1c.

### 1e. SEPARATE ITEM FOR HIS DECISION — NOT edited: the chase tick's stage-22 custody scan

The audit found one further presence-only site, in a different
function, **outside the authorized condition** — flagged here
as its own item, exactly as G-13 flagged the sweep itself:

`CalloutChaseTick500` (callouts.cpp:3855), stage 22 ("fled
unlatched" — the A4 driver who fled and was never latched to a
pursuit): its custody branch (pre-fix :3905–3911; post-fix
:3922–3927) scans `g_custody` for the driver and calls
`CalloutEndScene(1, true)` on **any** entry — `state !=
kCustFree && ped == drv`, base never read. A merely detained
stage-22 driver therefore still closes the callout as arrested
while his entry reads detained. Chase stages (≥ 20) never
reach `CalloutThreatSweep` (the tick returns into
`CalloutChaseTick500` first), so this fix does not touch that
path. Remedy candidates differ in kind (the same base test at
that scan, vs routing the conclusion through the pursuit's
G-13 gate behaviour) — **his decision; nothing here was
changed.**

---

## Step 2 — The fix (one file: src/callouts.cpp)

The custody condition in `CalloutThreatSweep` (pre-fix
:3684–3688):

```cpp
        if (CustodyHasEntry(p)) {
            anyResolved = true;
            anyCustody = true;
            continue;
        }
```

becomes (post-fix :3684–3705; comment + scan + branch):

```cpp
        // G-13 sibling (2026-10-28 gameplay audit): custody
        // resolves a threat only when the entry itself is
        // ARRESTED (base == kCustArrested). Presence alone
        // used to close the scene at outcome 1 over a merely
        // detained ped, while the entry stayed detained —
        // the same disagreement G-13 closed at the Arrest
        // verb. A detained threat falls through to the
        // distance / still-active rules below; the sweep
        // never upgrades or arrests anyone itself.
        bool custodyArrested = false;
        for (int32_t ci = 0; ci < kCustodyCap; ++ci)
            if (g_custody[ci].state != kCustFree &&
                g_custody[ci].ped == p &&
                g_custody[ci].base == kCustArrested) {
                custodyArrested = true;
                break;
            }
        if (custodyArrested) {
            anyResolved = true;
            anyCustody = true;
            continue;
        }
```

Semantics: a threat whose entry is arrested-base resolves
exactly as before. A threat with a detained-base entry — or a
blocked-shape entry — now falls through to the *unchanged*
distance rule, and if he is within 300 m the loop reaches the
*unchanged* still-active `return false`. No upgrade call, no
new Notify/feed, no timing change, no lifecycle change. The
dead check still precedes the custody condition; the fled rule
and its S9 wanted consequence are byte-identical.

**Comment-only touches (disclosed, no behaviour):** two
comments that described the old condition as fact were
corrected in place — the sweep's header line ("custody claim
-> outcome 1" → "arrested in custody -> outcome 1") and the
A6 caller's C-F3 note (a custody *claim* → an *arrest* in
custody ends the call as arrested, with the G-13-sibling note).
Nothing else in the file moved.

---

## Step 3 — Scenario audit

| # | Scenario | Result after the fix |
|---|---|---|
| (a) | Threat arrested (`base == kCustArrested`, any state) | Custody condition resolves; `anyCustody` set; scene ends outcome 1 when all threats resolve — **as before**. |
| (b) | Threat merely detained | Custody condition does **not** resolve. Per family: **A2/A7** — scene stays open; arrest via the stage's Arrest row (G-13 upgrade) or the Custody page resolves it outcome 1 on a later pass; Let Go (A2) ends outcome 0; death 0, flee 2, deadline 5, abandon 4. **A4 stage 7** — scene stays open at stage 7; Custody-page Arrest upgrades → outcome 1; death 0, escape > 300 m → 2, deadline/abandon bound it. **A6 v0 stage 3** — scene stays open; the Custody-page Arrest (the stage's only instrument) upgrades → outcome 1; death 0, flee 2, deadline 5. |
| (c) | Threat with no custody entry | Scan finds nothing → falls to distance / still-active rules — **identical** to pre-fix (presence was false and fell through the same way). |
| (d) | Threat resolved by a non-custody condition | **Unchanged.** The dead check precedes the custody condition and is byte-identical; the fled rule and its S9 wanted-record consequence are byte-identical. A dead *and* detained threat resolves on the dead leg, as before. |
| (e) | Threat detained, then arrested mid-scene via the G-13 route | The upgrade (callout Arrest verb or Custody-page Arrest) sets `base = kCustArrested` and pushes EV_ARRESTED; the next sweep pass (≤ 500 ms) resolves via the custody condition and ends outcome 1 — scene conclusion, journal and entry **agree**. |
| (f) | Threat in transport custody | The condition reads **base only**; state neither qualifies nor disqualifies. An *arrested* prisoner committed to transport keeps `base == kCustArrested` (state `kCustTransport`) → resolves — a real arrest stands behind it. A *detained*-base entry in transport state (the `CustodyArrestClassify` Blocked shape) has `base == kCustDetained` → does **not** resolve. |
| — | **Known-open (not this scope)** | Stage-22 chase scan (§1e): a merely detained fled driver can still close that scene at outcome 1. **His decision pending; not edited.** |

---

## Step 4 — Self-test decision (honesty label: none added)

**No check added; census delta 0 (167 → 167**: Check 9 /
Check1 10 / Check2 148, recounted with
`.campaign/split/census.py`; **passed=8 preserved** by
construction — `selftest.cpp` is byte-identical per the
manifest).

Reasoning, stated plainly: the changed condition reads the
**live** custody registry. There is no pure seam at this site
to exercise without inventing one — a boot check would have to
write `g_custody` (mutating live state) or read whatever
entries happen to exist (nondeterministic), and both are
outside the framework's provably-side-effect-free standard.
The predicate the condition applies — *arrested-base is the
arrest* — is the same classification the tree's existing pure
seam, `CustodyArrestClassify(base, state)`, encodes
(`base == kCustArrested` → `kCustArrestAlready` for every
state) and that the **G-13 Check2 already exercises over the
full base×state matrix**; that coverage stands and is not
re-claimed here as new. The sweep's runtime passage over live
entries is hardware-side (Step 6).

---

## Step 5 — Build + verify

- **Touched files: exactly 1** — `src/callouts.cpp`
  (`8d6ca90e…` → `787f2e05…`). 48-file `src/` manifest
  before/after: the other **47 byte-identical** (including
  `selftest.cpp`, `custody.cpp`, `custody.h`,
  `backup_pursuit.cpp`).
- **Incremental** `./build-inc.sh`: exactly **1 unit**
  recompiled (callouts.cpp; no header touched, no fan-out),
  relinked. **Clean** `./build.sh`: full rebuild. The two
  artifacts are **byte-identical** (`cmp` direct).
- **Identity:** SHA-256
  `92f8c64f1a7912b2485c8b914e9a7b61e41302e99348b01a891b24a222bad791`
  · size **929,792 B** (unchanged from G-13 — the change fits
  the same page) · ModuleId
  `dc9fb9e8fd56f29bdc3f818e31dbb8689fa580e1`.
- **Audits:** fingerprint audit **5/5**, signature audit PASS,
  NRO post-checks PASS — on both runs.
- **TASK_ARREST_PED census: 0** (tree-wide grep).
- **Tests NRO restored** after the clean build:
  `build/tests/lspdnx-drawsoff-cr03.nro` back at `82d2bda5…`.
- **Baseline retained:** `~/workspace/lspdnx-5afe01c2.nro`
  re-hashed after delivery prep — still
  `5afe01c2b4aaa968450ab183d3905c9e85c373acf68da9a6d41197981900767f`,
  untouched.
- **Delivery files:** candidate at
  `~/workspace/lspdnx-92f8c64f.nro` (SHA verified on disk
  against the build output); source tree at
  `~/workspace/lspdnx-src-92f8c64f.zip` (integrity-tested).

Nothing runtime is claimed by any line above.

---

## Step 6 — Hardware steps (weekend run; combined with G-13's)

1. **Boot:** self-test `passed=8`, counted total **167**; the
   two disclosed TM refusal lines (G-01/G-03 probes) as before;
   this fix posts **no** boot line.
2. **Detained does not close (headline):** A2 or A7 scene —
   detain the robber/subject through the custody verbs (do NOT
   arrest). The scene must stay **open** while his entry reads
   detained — no Code 4 card, no arrested count. Then arrest
   him (callout Arrest row or Custody page) → the scene closes
   outcome 1 within a beat, entry arrested, EV_ARRESTED in the
   journal (the G-13 repro checks ride along).
3. **A4 stage-7:** let the MVA driver bolt, catch and detain
   him → scene stays open at stage 7; arrest via the Custody
   page → closes as arrested, entry agreeing.
4. **A6 v0 stage 3:** warrant subject flees at Check ID; catch
   and detain → call stays open; arrest via the Custody page →
   closes outcome 1.
5. **Control cases (unchanged behaviour):** a threat arrested
   outright (no detain first) closes the scene as before; a
   threat who dies closes outcome 0; a threat who gets > 300 m
   away closes outcome 2 with the wanted record.
6. **Negative control:** detain a callout threat, then release
   him and leave him nearby — the scene must not close as
   arrested; it ends only by another condition or the deadline.

Standing caveat, as before: any scenario that cannot be staged
in reasonable attempts is recorded **untested, not passed**.

---

## Stacking note + weekend framing

The accumulated candidate is now
**P1 + P2 + G-01 + G-02 + G-03 + G-04 + G-05 + G-13 +
G-13-sibling** at `92f8c64f…`. **FEATURES.md remains pinned to
`71984a4b…`** — promotion happens only on a full pass of the
weekend hardware acceptance, which is the final gate for the
whole stack. This scope's own open item (§1e, the stage-22
chase scan) is recorded for his decision and is **not** part of
this candidate's claims.
