# G-09 Fix Report — Option 1a: truthful citation confirmation (2026-10-28)

**G-09 is implemented** under StarkillerVv's Option 1a policy
rulings and his five binding sub-rulings (S1-a, L2-no, E1-keep,
I2 cause-neutral, I3 Shape B + cause-neutral), exactly as
designed in `docs/G09-OPTION1A-DESIGN.md`. The four ignoring
sites now report what actually filed; the stop ticket's
provisional counter increment is deleted; the records layer
is **not modified at all**. Separately attributable candidate
stacked on Gate D's `37a4d348`.

Candidate: **1332bcbc**
Stack: … + G-10 fix (83cae208) + Gate A (6e689ea5) + Gate B
(3a5bc245) + Gate C (1498ab08) + Gate C-EMS (2a6aeb58) +
Gate D (37a4d348) + G-09 = **1332bcbc**. FEATURES.md NOT
touched.

- NRO: `lspdnx-1332bcbc.nro`, 929,792 B, SHA-256
  `1332bcbc3f3d2420a47313e1c9a43f565ea265fcb81037808f9198bd6128a8ed`,
  ModuleId `68dc0a86e8add1f836f777eda0ce8e2be085c829`.
- Source ZIP: `lspdnx-src-1332bcbc.zip` (66 entries,
  integrity-tested), SHA-256
  `419c7b8484e1a5a218b406b05c26829656f62c7677db44c014ddde93f3a63272`.
- Incremental build: 13 units recompiled (the pullover.h
  declaration's fan-in: core, selftest, doorlock, tools,
  records_computelink, traffic_manager, custody, callouts,
  backup_pursuit, duty, pullover, ped_menus, menu). Clean
  `./build.sh` **byte-identical** (direct `cmp`). Fingerprint
  audits 5/5 + signature audit PASS on both runs; post-checks
  PASS.
- Census: 168 → **169** (+1 Check2, §6). TASK_ARREST_PED
  census: **0**. Tests NRO restored (`82d2bda5…`).
- Touched files: exactly the five authorized — ped_menus.cpp,
  callouts.cpp, backup_pursuit.cpp, pullover.h, selftest.cpp.
  The other 43 of 48 src files are byte-identical, including
  **records_computelink.cpp and records.h** (independently
  re-verified byte-identical between the 37a4d348 and
  1332bcbc source ZIPs). No duty.cpp, no custody.cpp.

---

## 1. What changed, per site

**I1 — Stop ticket (`StopIssueTicketCore`, ped_menus.cpp).**
The provisional `p->citations += 1` and its paired
`g_core.dirty = true` are **deleted** — there is no
caller-side counter increment anywhere in the tree after
this change (grep-verified: no `citations +=` remains in
`src/*.cpp`). The per-offence loop now captures each
`RecFileCitation` result and tallies, caller-locally,
`filedCount`, `filedTotal` (filed fines only) and
`filedNames`; the tally feeds ONLY the confirmation line and
the log. The §17 header comment is overwritten to the
per-filing unit (one ticket per stop remains the interaction
rule; the counter counts durable filings maintained by the
records re-sync). The outcome classification is factored as
the pure helper `StopTicketClassify(selectedCount,
filedCount)` → {`kStopTicketNone`, `kStopTicketPartial`,
`kStopTicketAll`} (pullover.h declaration, ped_menus.cpp
definition, immediately above its only caller), total on all
inputs: filed ≤ 0 or filed > selected → None; filed ==
selected → All; otherwise Partial. Confirmation lines:
All → `"Citation issued - $T"` (S1-a: the existing line
verbatim, T = filed total); Partial → `"Citations filed: k
of n - $T"` (T = successful fines only); None → `"No
citations filed"` (cause-neutral, per the design: the none
case includes seed-0 subjects, where any capacity wording
would be a new lie). The log call keeps the existing
`StopLogTicket` format and argument positions (L2 = no),
passing the post-loop `p->citations`, `filedCount`,
`filedTotal`, `filedNames`. `SubTicketIssued` still spends
unconditionally, ahead of the filing loop as before;
EV_TICKET + EV_OFFENCE × selected remain unconditional
(E1 = keep).

**I2 — Callout citation (`kCoActCite`, callouts.cpp).** The
filing result is captured. Success: the existing
`"Citation filed in CompuTeLink."` + `CalloutEndScene(0,
true)` run, unchanged. Failure: `Notify("Citation not
filed.")` (his cause-neutral wording) and **no EndScene** —
the scene stays active. The seed-0/no-index refusal path is
untouched.

**I3 — Callout vehicle ticket (`kCoActTicketVeh`,
callouts.cpp).** The filing result is captured. Success:
`"Ticket filed on the vehicle owner."` and the scene ends,
as today. Windshield outcome: `"Ticket written on the
windshield."` and the scene ends, as today — and it remains
reachable ONLY from the no-owner-seed / no-index branch,
exactly as before. Filing failure: `Notify("Citation not
filed.")` and the scene **stays active** — the previously
unconditional `CalloutEndScene(0, true)` is now placed
inside the success branch and the windshield branch, and
nowhere else. A filing failure is never converted into a
windshield ticket. The scene deadline and the successful
terminal outcomes are unchanged. **Disclosed plainly: I3
Shape B is a deliberate gameplay change, made under his
ruling** — a failed press followed by scene timeout now
resolves through the generic deadline path instead of this
action's outcome-0 ending; that consequence was presented
in the design and accepted with the ruling.

**I4 — Pursuit evading charge (`PursuitFileEvading`,
backup_pursuit.cpp).** The result is captured; on `false`
(and only then) one log line is written through the existing
channel: `pursuit: evading charge not filed (no docket
capacity)` — `StopLogCp`, the same channel and prefix family
as the pre-existing seed-0 skip line beside it. No `Notify`
is added anywhere in the function or in `PursuitFinish`;
`"Pursuit over - suspect in custody"` is untouched. The
seed-0 skip and the `idx < 0` silence are unchanged.

## 2. The four I1 outcome traces (+3 / +2 / +1 / 0)

Counter invariant relied on throughout (design §2, unchanged
callees): on entry to `StopIssueTicketCore`, the subject's
live counter C₀ equals the durable citation-case count D₀
for the seed — every internal writer assigns the durable
count (records sync, generation overlay, Gate D reclaim
reset), and the deleted pre-increment was the only exception.
Each successful `RecFileCitation` appends exactly one case
and then assigns C := D via `RecSyncLiveCitations`; each
failure returns before any counter write. Therefore after k
successes C = D₀ + k, **by the callee's mechanism, not by
caller arithmetic** — the caller's tally never writes the
counter (it has no write to it; the field's only remaining
writers tree-wide are the sync, the overlay, the Phase-2
API setter, and initialisation).

Three-offence ticket (selected n = 3, fines f₁+f₂+f₃ = T):

| Filed | Classifier | Confirmation line | Log values (citations= / offences= / total=$ / names=) | Counter Δ |
|-------|-----------|-------------------|--------------------------------------------------------|-----------|
| 3 (+3) | All | `Citation issued - $T` — the pre-fix line verbatim; T = filedTotal = f₁+f₂+f₃ | D₀+3 / 3 / T / all three names — **byte-identical to the pre-fix log line** (pre-fix, the sync likewise overwrote the +1 to D₀+3, and count/total/names were the selected values, which equal the filed values here) | **+3** |
| 2 (+2) | Partial | `Citations filed: 2 of 3 - $(fᵢ+fⱼ)` — successful fines only | D₀+2 / 2 / fᵢ+fⱼ / the two filed names — the unfiled offence appears in NO field | **+2** |
| 1 (+1) | Partial | `Citations filed: 1 of 3 - $fᵢ` | D₀+1 / 1 / fᵢ / the one filed name | **+1** |
| 0 (0) | None | `No citations filed` | D₀ / 0 / 0 / (empty) — the readout value D₀ is the durable truth; pre-fix this row claimed `$T`, named all three offences, and left the counter at D₀+1 (the phantom) | **0** |

Case notes: the +2/+1 rows arise when docket headroom runs
out mid-ticket (audit F2) or the person store refuses a
first-ever record (F3); the failures interleave arbitrarily
with the successes without changing the arithmetic, because
each success independently re-derives C from D. The 0 row
includes the seed-0 subject (audit F1): every call refuses
on the callee's first test, at any store state — the stop
now reports `No citations filed` and the window readout
never moves, where pre-fix it produced the full success
surface. The RecEnsure-succeeds-but-RecCaseAdd-fails seam
(a durable person record now exists, no case) lands in the
0 row for that item: the filing returned `false` before the
sync, so the counter — which counts CASES — is unchanged,
exactly as the per-filing unit requires. The ticket is
still spent in all four rows (`SubTicketIssued`,
unconditional), and EV_TICKET / EV_OFFENCE fire in all four
rows (E1: interaction-act events; the durable truth has its
own success-only EV_CITATION_FILED inside the callee,
unchanged).

Dirty flag: on the all-fail row the ticket path now sets no
`g_core.dirty` — it mutated no counter and no persona state
(the deleted dirty was paired with the deleted increment);
on any success, dirty arrives via the sync itself, as
before. The duty store does not persist the pool, so no
save is lost (design §2.iv).

## 3. I2 / I3 failure behaviour, branch by branch

**I2 (`kCoActCite`)** — shipped branch structure:
`seed && idx >= 0` → file → success branch (line +
EndScene) / failure branch (`"Citation not filed."`, return
to the scene loop); else the pre-existing refusal line.
Retry safety, re-verified against the shipped code: the
failure branch writes no scene field, no latch, no flag —
the diff for this case adds no `s.` write; action
availability is computed from archetype/variant/description
conditions only (no cite-consumed flag exists), so the row
is offered again on the same conditions; a second press
recomputes seed/idx from live scene state and calls
`RecFileCitation` again — the failed attempt appended
nothing (the callee appends only on its success path), so a
retry success files **exactly once** and ends the scene
through the same success branch as a first-press success.
While the scene stays active, all other actions remain
available and the scene deadline is untouched.

**I3 (`kCoActTicketVeh`)** — shipped branch structure (the
diff is the whole argument): `CalloutEndScene(0, true)` now
appears at exactly two points in this case — inside the
filed-success branch and inside the windshield branch. The
filing-failure branch contains only the `Notify`. Hence:
owner + filed → owner line, scene ends; owner + refused →
`"Citation not filed."`, scene active, no other state
written (the player may tow, run the plate, or retry);
no-owner/no-index → windshield line, scene ends. The
windshield string cannot be produced by a filing failure:
it sits in the `else` of the `idx >= 0 && rec.ownerSeed`
test, which a filing failure never reaches (the failure is
inside the true branch). The vehicle's `VehRec` lookup and
plate read above the branch are untouched.

## 4. Unchanged full-success behaviour — diff-level argument

- **I1:** the success path executes the same spend, the
  same EV_TICKET, the same EV_OFFENCE loop over the same
  mask, the same mask clear, and a `Notify` whose string is
  built from the identical literal `"Citation issued - $"`
  with a total that equals the pre-fix `total` whenever all
  filings land (filedTotal sums the same `kOffences[i].fine`
  over the same selected set); the log line is byte-identical
  (§2, +3 row). The only success-path text that changed is
  the §17 header COMMENT (per-filing unit) — documentation,
  the Gate D comment-correction precedent. One structural
  note, visible in the diff: the selected-names pre-build
  loop and the filing loop are merged (names are now built
  in-loop from filed items); in the all-filed case the
  produced string is the same sequence of the same
  `logName`s joined by the same `";"` separator.
- **I2:** the success branch's two statements are the
  pre-fix two statements, verbatim, in the same order.
- **I3:** the success branch keeps the pre-fix line; its
  EndScene call is the pre-fix unconditional call, relocated
  into the branch — same call, same arguments, same point in
  the outcome (immediately after the line).
- **I4:** no success-path output existed and none was
  added; the success path is the same single call, now in a
  condition.
- **Records layer:** byte-identical (manifest + cross-ZIP
  verification, header of this report). The two checked
  computer filing rows keep their existing wording pair,
  untouched — including their known "Docket full" imprecision
  (audit §2.2), which this fix neither extends nor repairs;
  the four fixed sites use his cause-neutral wording instead.

## 5. The two known invariant limits — restated, not repaired

1. **External PF_CITATIONS writes (W4).** The Phase-2
   hardened API setter can write an arbitrary ≥ 0 value to
   the live counter, desyncing it from the durable count
   until the next sync or overlay. Pre-existing API
   semantics; unchanged by this fix; the never-disagree
   invariant in §2 is stated for mod-internal writes.
2. **G-07 seed-collision sync targeting.** The records sync
   resolves its target by seed first-match
   (`RecLivePersona`); under a live seed collision it can
   assign a different pool entry's counter than the stop's
   subject. Pre-existing records-layer behaviour, identical
   before and after this fix. E/F remain held; nothing in
   this diff touches seed resolution.

Neither limit is authorized for repair in G-09, and neither
is repaired.

## 6. Self-test + census

**+1 Check2** in selftest.cpp, immediately after the Gate D
picker block — the classifier matrix over tallies alone:
(3,3)→All, (3,2)→Partial, (3,1)→Partial, (3,0)→None,
(1,1)→All, (1,0)→None (the shipped Check2 also passes the
classifier's totality argument in its comment: an
over-tally classifies as None). The test calls only the
pure helper — **no `RecFile*` call, no synthetic docket
fill, no durable store is touched at boot** (the Phase-1
defect class, explicitly avoided per his instruction).
Census recounted with `.campaign/split/census.py`:
Check 9 / Check1 10 / Check2 149 → 150; **total 168 → 169**,
the delta being exactly this one Check2. passed=8 preserved
by construction (no stage logic touched; the new check sits
inside an existing stage's Check2 sequence alongside the
Gate D picker block).

## 7. Build identity + manifest

- build-inc: audits 5/5 PASS, 13 units recompiled,
  post-checks PASS. build.sh (clean): audits 5/5 PASS,
  post-checks PASS, output **byte-identical** to the
  incremental NRO by direct `cmp`.
- NRO `1332bcbc3f3d2420a47313e1c9a43f565ea265fcb81037808f9198bd6128a8ed`,
  929,792 B, ModuleId `68dc0a86e8add1f836f777eda0ce8e2be085c829`.
  TASK_ARREST_PED census 0. Tests NRO restored
  (`82d2bda5f719d035e1f467a94ddb9ad44f3e7c35017d5b7621f0102a40e9dcf3`).
- Manifest (48 src files, 37a4d348 → after): ped_menus.cpp
  `72c7a8bb…`→`be37eeb4…`; callouts.cpp
  `a261d63c…`→`41bec5f0…`; backup_pursuit.cpp
  `035f97bf…`→`da2d3604…`; pullover.h
  `33dd92af…`→`e3cb693b…`; selftest.cpp
  `4186c274…`→`f3641871…`. The other 43 files byte-identical;
  src tree unchanged by the builds (manifest re-taken after
  building, identical).
- Prior deliveries untouched, re-hashed after delivery:
  `lspdnx-37a4d348.nro` (`37a4d348…`), `lspdnx-2a6aeb58.nro`,
  `lspdnx-1498ab08.nro`, `lspdnx-3a5bc245.nro`,
  `lspdnx-6e689ea5.nro`, `lspdnx-src-37a4d348.zip`
  (`0772439e…`).

## 8. Exact source diff

```diff
--- a/src/ped_menus.cpp
+++ b/src/ped_menus.cpp
@@ -1796,12 +1796,29 @@
     }
     SubOffenceMask() |= bit;
 }
-// Issue the citation: ONE citation per stop however many
+// The confirmation class of a ticket, from its tally alone
+// (G-09): every selected offence filed, some, or none. Filed
+// can never exceed selected — each offence bit files at most
+// once — but an out-of-range tally classifies as None rather
+// than claiming a success that did not happen.
+int32_t StopTicketClassify(int32_t selectedCount, int32_t filedCount) {
+    if (filedCount <= 0 || filedCount > selectedCount)
+        return kStopTicketNone;
+    if (filedCount == selectedCount) return kStopTicketAll;
+    return kStopTicketPartial;
+}
+// Issue the citation: ONE ticket per stop however many
 // offences it carries (section 17's ticketIssued guard is the
-// same state). In order: Citations + 1 -> EV_TICKET (as section
-// 17 fired it) -> one EV_OFFENCE per offence -> the feed total
-// -> the stations.txt line. The selection clears; the picker is
-// spent for the stop.
+// same state) — but the persona's Citations counter counts
+// durable filings, not the ticket (G-09 Option 1a): each
+// selected offence files its own case, RecFileCitation
+// re-syncs the counter from the durable count on every
+// success, and this function never increments it. In order:
+// spend the ticket -> file per offence, tallying what landed
+// -> EV_TICKET (as section 17 fired it) -> one EV_OFFENCE per
+// offence -> the feed line, reporting what actually filed ->
+// the stations.txt line with the same filed values. The
+// selection clears; the picker is spent for the stop.
 void StopIssueTicketCore(bool contextOk, const char* refuseLine) {
     if (!contextOk) {
         Notify(refuseLine);
@@ -1824,28 +1841,33 @@
         Notify("No driver record to cite");
         return;
     }
-    const int32_t total = StopOffenceTotal();
     const int32_t count = StopOffenceSelectedCount();
+    SubTicketIssued() = true;
+    // Records & Court: the citation also lands in the durable
+    // backend — one pending court case per selected offence,
+    // filed under the offence's mapped Lucianboi citation at
+    // the offence's own fine (COMPULITE.md, the section 19
+    // mapping). G-09 Option 1a: only filings that land are
+    // tallied, and the tally feeds the feed line and the log
+    // below — never the counter, which the callee's re-sync
+    // maintains from the durable count on each success. A
+    // filing can refuse (seed 0, docket or person store full);
+    // the tally is how the stop learns that it did.
+    int32_t filedCount = 0;
+    int32_t filedTotal = 0;
     char names[kStopLogLineCap];
     int nlen = 0;
     names[0] = '\0';
     for (int32_t i = 0; i < kOffenceCount; ++i) {
         if (!(SubOffenceMask() & (1u << i))) continue;
+        if (!RecFileCitation(p->seed, kClOffenceCitation[i],
+                             kOffences[i].fine))
+            continue;
+        ++filedCount;
+        filedTotal += kOffences[i].fine;
         if (nlen) LogCat(names, nlen, kStopLogLineCap, ";");
         LogCat(names, nlen, kStopLogLineCap, kOffences[i].logName);
     }
-    p->citations += 1;
-    g_core.dirty = true;
-    SubTicketIssued() = true;
-    // Records & Court: the citation also lands in the durable
-    // backend — one pending court case per selected offence,
-    // filed under the offence's mapped Lucianboi citation at
-    // the offence's own fine (COMPULITE.md, the section 19
-    // mapping). The stop's own behaviour above is unchanged.
-    for (int32_t i = 0; i < kOffenceCount; ++i)
-        if (SubOffenceMask() & (1u << i))
-            RecFileCitation(p->seed, kClOffenceCitation[i],
-                            kOffences[i].fine);
     PushEvent(LxApi::EV_TICKET, int32_t(SubjectPed()),
               SubjectPersonaSlot());
     for (int32_t i = 0; i < kOffenceCount; ++i)
@@ -1853,12 +1875,27 @@
             PushEvent(LxApi::EV_OFFENCE, i, int32_t(SubjectPed()));
     SubOffenceMask() = 0; // the selection is spent with the citation
     StrBuf m;
-    m.Add("Citation issued - $");
-    m.Num(total);
+    switch (StopTicketClassify(count, filedCount)) {
+        case kStopTicketAll:
+            m.Add("Citation issued - $");
+            m.Num(filedTotal);
+            break;
+        case kStopTicketPartial:
+            m.Add("Citations filed: ");
+            m.Num(filedCount);
+            m.Add(" of ");
+            m.Num(count);
+            m.Add(" - $");
+            m.Num(filedTotal);
+            break;
+        default: // kStopTicketNone
+            m.Add("No citations filed");
+            break;
+    }
     Notify(m.buf);
     const uint32_t model = SubjectLogModel();
     StopLogTicket(model ? VehicleModelKey(model) : nullptr, model,
-                  p->citations, count, total, names);
+                  p->citations, filedCount, filedTotal, names);
 }
 // The two pages' forms: the window pair (Pullover page) and the
 // ped pair (Stop The Ped page) — same cores, own contexts.
--- a/src/callouts.cpp
+++ b/src/callouts.cpp
@@ -2942,9 +2942,17 @@
             if (idx < 0)
                 idx = CalloutFindCitation("Disturbance", "Disorderly");
             if (seed && idx >= 0) {
-                RecFileCitation(seed, idx, -1);
-                Notify("Citation filed in CompuTeLink.");
-                CalloutEndScene(0, true);
+                if (RecFileCitation(seed, idx, -1)) {
+                    Notify("Citation filed in CompuTeLink.");
+                    CalloutEndScene(0, true);
+                } else {
+                    // G-09: the filing refused (docket or person
+                    // store full) — say so, and leave the scene
+                    // active so another action can be chosen.
+                    // Nothing is latched: a later press files
+                    // again, and a success files exactly once.
+                    Notify("Citation not filed.");
+                }
             } else {
                 Notify("No record available to file against");
             }
@@ -2987,12 +2995,21 @@
                 const int32_t idx =
                     CalloutFindCitation("Parking", "Parked");
                 if (idx >= 0 && rec.ownerSeed) {
-                    RecFileCitation(rec.ownerSeed, idx, -1);
-                    Notify("Ticket filed on the vehicle owner.");
+                    if (RecFileCitation(rec.ownerSeed, idx, -1)) {
+                        Notify("Ticket filed on the vehicle owner.");
+                        CalloutEndScene(0, true);
+                    } else {
+                        // G-09 Shape B: the durable filing
+                        // refused — report it plainly (never as
+                        // a windshield ticket, which is only the
+                        // no-owner outcome below) and keep the
+                        // scene active for another action.
+                        Notify("Citation not filed.");
+                    }
                 } else {
                     Notify("Ticket written on the windshield.");
+                    CalloutEndScene(0, true);
                 }
-                CalloutEndScene(0, true);
             }
             break;
         }
--- a/src/backup_pursuit.cpp
+++ b/src/backup_pursuit.cpp
@@ -5408,7 +5408,8 @@
                            ? "Fleeing Traffic Stop"
                            : "Evading Arrest";
     const int32_t idx = PursuitFindCharge(want);
-    if (idx >= 0) RecFileCharge(u.seed, idx);
+    if (idx >= 0 && !RecFileCharge(u.seed, idx))
+        StopLogCp("pursuit: evading charge not filed (no docket capacity)");
 }
 // The lost/given-up wanted write: the live persona AND the
 // durable record, so the computer and ALPR meet a wanted man
--- a/src/pullover.h
+++ b/src/pullover.h
@@ -295,6 +295,16 @@
 void StopFrisk();
 void StopHardStop();
 bool StopHornJust();
+enum StopTicketOutcome : int32_t {
+    kStopTicketNone = 0,    // no selected offence filed
+    kStopTicketPartial = 1, // some, not all, filed
+    kStopTicketAll = 2,     // every selected offence filed
+};
+// The pure half of StopIssueTicketCore's confirmation choice
+// (G-09: driven by the filing tally only — the durable counter
+// is the records layer's re-sync, never this function's
+// arithmetic; the self-test exercises this matrix directly).
+int32_t StopTicketClassify(int32_t selectedCount, int32_t filedCount);
 void StopIssueTicketPed();
 void StopIssueTicketRow(const char*& label, StrBuf& value);
 void StopOffenceCycle(int32_t dir);
--- a/src/selftest.cpp
+++ b/src/selftest.cpp
@@ -2508,6 +2508,25 @@
                                                       rkExists) == -1;
                     Check2(rkOk);
                 }
+                // G-09 (2026-10-28): the stop ticket's outcome
+                // classification — StopTicketClassify is the pure
+                // half of StopIssueTicketCore's confirmation
+                // choice, driven here on tallies alone: every
+                // offence filed is All, a proper subset is
+                // Partial, none is None, and an impossible
+                // over-tally classifies as None rather than
+                // claiming a success. No filing is attempted and
+                // no durable store is touched — the real
+                // RecFileCitation path writes the player's
+                // records and is exercised on hardware only.
+                Check2(StopTicketClassify(3, 3) == kStopTicketAll &&
+                       StopTicketClassify(3, 2) ==
+                           kStopTicketPartial &&
+                       StopTicketClassify(3, 1) ==
+                           kStopTicketPartial &&
+                       StopTicketClassify(3, 0) == kStopTicketNone &&
+                       StopTicketClassify(1, 1) == kStopTicketAll &&
+                       StopTicketClassify(1, 0) == kStopTicketNone);
                 // Report: capture the boot results for the file
                 // writer (the writer adds the DLS memory backend's
                 // live rows; Run() writes the file again when they
```

## 9. Hardware note — source proof vs Switch observation

Everything above is **source-level proof**: the diff, the
unchanged-callee invariant, the census, and the build
identity. None of it is hardware execution, and the
candidate has not been run on a Switch. The stageable
hardware rows for the weekend sheet, all long-session
setups:

- **Saturated-docket stop ticket, partial:** fill the docket
  toward 48 pending, then issue a multi-offence ticket with
  headroom for only some items → partial line with the filed
  count and filed-only total; the window "Citations" readout
  rises by exactly the filed count; the computer shows
  exactly those cases.
- **Saturated-docket stop ticket, none:** at 48 pending,
  issue any ticket → `No citations filed`; readout unmoved;
  no new case in the computer.
- **Seed-0 subject ticket:** cite a seed-0 driver (any store
  state, fresh session included) → `No citations filed`;
  readout unmoved. (Staging depends on encountering a seed-0
  persona — if none can be produced in the session, this row
  is **NOT FORCED**, recorded untested, not passed.)
- **I2 failure:** at a full docket, use a callout Cite
  action → `Citation not filed.`, scene still active; then
  complete the scene through a different action (or free
  docket capacity and cite successfully — exactly one case
  filed).
- **I3 failure:** at a full docket, use a callout vehicle
  Ticket action → `Citation not filed.`, scene still active,
  NOT a windshield ticket; then take another vehicle action
  in the same scene.
- **I4 failure:** at a full docket, end a pursuit in an
  arrest → stations.txt carries `pursuit: evading charge
  not filed (no docket capacity)`; the feed shows only
  `Pursuit over - suspect in custody`; the computer shows
  no evading charge for the suspect (and shows it after a
  later successful filing path, if exercised).

Rows that cannot be staged in the session are recorded
untested / NOT FORCED under his evidence discipline —
source acceptance is not hardware acceptance.

## 10. Closing statements

- **G-09 is implemented, pending his source review** of this
  candidate. The accumulated candidate is now `1332bcbc…`.
- **Custody booking final-write gating remains a separate
  tracked defect** (audit §2.3) — untouched by this diff; no
  custody file changed.
- **E/F remain HELD.** No seed change, no capacity change,
  no durable-format change, no records-layer change.
- **Recycled-handle inheritance remains open** — FindPersona
  unchanged (core.cpp byte-identical).
- **FEATURES.md remains pinned to `71984a4b…`** until the
  weekend hardware acceptance passes.
