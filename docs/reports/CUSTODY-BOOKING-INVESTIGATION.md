# Custody-Booking Defect — Investigation + Design (2026-10-28)

**INVESTIGATION + DESIGN ONLY — zero source edits, zero builds.**
Authorized by StarkillerVv 2026-10-28 as the tracked defect he ruled
OUT of G-09 (a separate scope, its own GO). Origin: the adjacent
finding in `docs/G09-CITATION-AUDIT.md` §2.3. Baseline: accepted
candidate `ee3366b3`. The 48-file `src/` manifest was hashed before
and after this work and is byte-identical. FEATURES.md NOT touched.
**Implementation is NOT authorized.**

**Finding (as recorded in G-09 §2.3):** `CustodyRecordReady`
pre-checks that a durable record can be written;
`CustodyBookRecord` re-checks honestly and returns `wrote`; all
four callers discard the return, and inside the function the feed
line `"<name> booked"` and `EV_BOOKED` fire regardless of `wrote`.
The G-09 audit sized the residual window as "a constructible but
genuinely narrow race" (LRU-evict + saturate between check and
write).

**Headline answers, up front** (each proven in the sections cited):

1. **The race is REACHABLE in mechanism — but its window is wide
   and its precondition is narrow; G-09 had the two widths in the
   wrong places if read casually.** No caller pairs Ready and Book
   in one call stack (§2): hand-over bookings separate them by a
   fade machine bounded at 3.5 s; transport separates them by the
   entire van run (minutes). Named writers can run inside both
   windows (§3). But Book-failure additionally requires the
   subject's record to be evicted in the window **and** the store
   to be wall-to-wall pending-holding at the Book instant (§3.3).
2. **There is no non-race disagreement mode.** With the store
   frozen, Ready-pass ⟹ Book-success by construction: Book re-runs
   Ready's exact test against current state, the entry's seed is
   pinned by the monotonic link (§3.4), and the only store mutation
   that can flip the result is an eviction of this record. The
   failure is inherently interleaving-dependent.
3. **The durable write is effectively ATOMIC.** Booking has no
   case-add step — it is one `arrests` increment on an ensured
   record plus a save (§1). The person-without-case partial shape
   from the citation filings (the RecEnsure/RecCaseAdd seam) does
   not exist here. The fallible point is single: obtaining the
   slot.
4. **The gameplay plane is unconditional in every caller.** In all
   three modes the prisoner's physical disposition precedes or
   accompanies the write, never follows from it; the custody entry
   is cleared inside Book regardless of `wrote` (§4). A failed
   booking's prisoner is handed over exactly like a booked one —
   and is not re-bookable under any option priced in §6, because by
   Book time there is nothing left to hold him with.

---

## 1. The write path — `CustodyBookRecord` end to end

`CustodyBookRecord(int32_t idx, int32_t mode)` (custody.cpp:810–865).
Modes: 0 guard hand-over, 1 cells walk-in, 2 transport delivery —
`mode` is used only for the stations-log word and the `EV_BOOKED`
payload.

**Guards (silent):** `idx` outside `[0, kCustodyCap)` → return
false (:811); entry `state == kCustFree` → return false (:812).
Both return *before any surface* — a cleared or invalid entry
produces silence, not a false booking (load-bearing in §3.4).

**The durable write (the only one).** After
`CustodyEntryLink(e)` (:814) and the name resolution:

```cpp
bool wrote = false;
int32_t arrests = 0;
if (seed != 0) {
    int32_t slot = RecFind(seed);
    if (slot < 0) slot = RecEnsure(seed, e.gender);
    if (slot >= 0) {
        if (g_recPersons[slot].arrests < 255)
            ++g_recPersons[slot].arrests;
        arrests = g_recPersons[slot].arrests;
        RecPersonsSave();
        wrote = true;
    }
}
```
(custody.cpp:819–831)

- **What persists:** exactly one field — `RecPerson.arrests`
  (LXP7 persons store, records.h:59 "bookings written by
  Custody"), incremented by 1, saturated at 255, then
  `RecPersonsSave()` (records_computelink.cpp:124). **Booking
  writes nothing to the LXP8 docket** — it files no case.
  `CustodyHasCharge(seed)` (:831, :786–791) only *reads* the
  docket to decide the charges prompt. Charges are filed
  separately, by the officer, from the computer — for every
  prisoner, booked or not. The G-09 audit's RecEnsure→RecCaseAdd
  seam (a filing whose person is ensured but whose case-add
  fails, records_computelink.cpp:277–296) **has no analogue
  here**: there is no second sub-write to strand.
- **`wrote` composition:** `wrote == (seed != 0 && slot obtained)`.
  Once the slot is obtained, every remaining durable step is
  unconditional in code — the increment (modulo the cap) and a
  void save. **The write is therefore all-or-nothing at a single
  fallible point: slot acquisition.** The one "success that
  changes nothing": at `arrests == 255` the increment is skipped
  but `wrote` is true and the save runs — the booking did land on
  a real record; the count is saturated. Recorded as a data cap,
  not a failure shape.
- **Session-state flips besides the durable write** (all inside
  the same call, all unconditional on `wrote`): `PushEvent(
  EV_BOOKED, seed, mode)` (:836 — fires even for `seed == 0`,
  with a 0 payload, if such an entry could reach Book; §3.4 shows
  it cannot through the shipped flows); the stations.txt line
  (:838–849 — **truthful even on failure**: it prints the actual
  `arrests=` value, 0 when nothing was written);
  `CustodyClearEntry(idx, false)` (:851 — the custody entry is
  retired, presentation torn down with cuffs kept, the ped NOT
  released-to-game by the clear itself because the choreography
  owns him); the feed pair (:852–862 — `"<name> booked"`, then,
  when no charge case exists and `seed != 0`, `"No charges on
  file for <name> - file charges from the computer"`);
  `RecSyncLog()` (:863).

**`CustodyRecordReady`** (custody.cpp:798–803) — the pre-check:

```cpp
bool CustodyRecordReady(CustodyEntry& e) {
    CustodyEntryLink(e);
    if (e.seed == 0) return false;
    if (RecFind(e.seed) >= 0) return true;
    return RecEnsure(e.seed, e.gender) >= 0;
}
```

Ready is **not a pure check**: on the find-miss path it *creates*
the record (design comment, :793–796: "Creating the record early
is harmless — it reads 0 arrests until the booking lands"), and
that create can itself evict a bystander (§3.2). Ready does not
save; the created record persists at the next persons save
(Book's, or any other writer's).

**The records primitives** (records_computelink.cpp):
`RecFind` (:127–133) — seed match over 40 records
(`kRecPersonCap`); does **not** refresh `touch`. `RecEnsure`
(:156–205) — Gate B seed-0 refusal first (:165); find-hit returns
with a `touch` refresh (:167); else first free slot; else **LRU
eviction**: the least-recently-`touch`ed record with
`RecPendingFor(seed) == 0` (no pending docket case) is overwritten
in place (`r = RecPerson{}`, :185); **−1 only when all 40 records
hold ≥ 1 pending case**. Eviction is the *only* code that destroys
a person record outside the session loader (writer census:
`g_recPersons` entry assignment occurs at records:185 and in the
pack/unpack pair only).

---

## 2. The callers — census and call structure

### 2.1 `CustodyBookRecord` — exactly 4 call sites, all in custody.cpp

| # | Site | Mode | Enclosing flow | Return used? |
|---|------|------|----------------|--------------|
| B1 | custody.cpp:1657 | 0 | `CustodyBookGuardPlace` (under the fade) | No — bare call |
| B2 | custody.cpp:1693 | 1 | `CustodyBookCellsPlace` (under the fade) | No — bare call |
| B3 | custody.cpp:2641 | 2 | `CustodyTransportTick`, kPtxToDrop arrival leg | No — bare call in the delivery loop |
| B4 | custody.cpp:2674 | 2 | `CustodyTransportTick`, stuck-twice deliver-in-place leg | No — bare call in the delivery loop |

The G-09 audit's claim is verified verbatim: **all four discard
`wrote`**; the "`<name> booked`" line and `EV_BOOKED` are inside
the function, so no caller-side gating exists today at any site.
B3/B4 loop over the transport's ≤ 2 committed prisoners
back-to-back in one tick; nothing interleaves between the two
prisoners' writes, and neither write can evict (an eviction
requires a *create*, and by delivery both records are the
ensure's business one at a time — prisoner 2's Book runs its own
find/ensure against the state prisoner 1's Book left, which
includes prisoner 1's save; prisoner 1's Book cannot evict
prisoner 2's record unless prisoner 2's record is the LRU
non-pending candidate *and* prisoner 1 needed a create — possible
in principle, and it would then be prisoner 2's own ensure, one
statement later, that decides prisoner 2's `wrote`).

### 2.2 `CustodyRecordReady` — exactly 3 call sites, all in custody.cpp

| # | Site | Flow | On refusal |
|---|------|------|-----------|
| R1 | custody.cpp:1553 | `CustodyBookGuardStart` (menu press) | `Notify("Booking unavailable - no record for this ped")`, sequence never starts |
| R2 | custody.cpp:1585 | `CustodyBookCellsStart` (menu press) | Same line, sequence never starts |
| R3 | custody.cpp:2149 | `CustodyTransportRequest` (menu press) | `Notify("Transport unavailable - no record for this ped")`, prisoner not committed |

No other consumers exist (whole-tree grep: the three starts, the
definition, and one comment at custody.cpp:284). Ready's only job
in the tree is this pre-flight refusal.

### 2.3 Call structure — the decisive fact

**No Ready→Book pair shares a call stack.**

- **Guard / cells:** Ready runs in the Start function at press
  time. The Start arms the booking machine (`g_book.stage =
  kBookFadeOut`, deadline `now + 3500`). `CustodyBookTick` drives
  the machine on later ticks; when the screen has faded and the
  guard model is ready (or the 3,500 ms deadline passes), it calls
  the Place function, which performs the physical placement and
  *then* calls Book (B1/B2). **Window: the fade duration, hard
  bound ≈ 3.5 s, spanning many full game ticks.**
- **Transport:** Ready runs in `CustodyTransportRequest` at press
  time — and the prisoner's eligibility is consumed *there*
  (`e.state = kCustTransport`, custody.cpp:2177, in the same
  press; both machines are driven per-tick from the custody tick,
  custody.cpp:3221 and :3249). Book runs in `CustodyTransportTick`'s delivery legs
  after the van has loaded (5 s model deadline), driven to the
  officer, loaded the prisoners, and driven to the drop — with a
  90 s drop-timeout leg and a relocate retry (custody.cpp:1851,
  1872, 2265, 2652). **Window: the entire transport run —
  realistically minutes of free gameplay.**

### 2.4 What each caller does around Book (the disposition order)

- **B1 (guard):** placement FIRST — prisoner warped to the
  dropoff, guard ped spawned and grouped, tow vehicle fixed/
  washed (custody.cpp:1613–1656) — then Book (:1657), then the
  keeper window is armed (`cleanAt = now + 60000`, stage →
  kBookHold). The idle cleanup leg later releases guard +
  prisoner as ambient when the officer is 120 m away or the
  minute lapses (:1726–1753).
- **B2 (cells):** placement FIRST — prisoner warped into the
  cell, frozen, and *ownership transferred to the cell ring*
  (`g_book.prisoner = 0` at :1690, "the ring owns the prisoner
  from here") — then Book (:1693). The ring releases him (thaw +
  no-longer-needed) on wrap or when the officer leaves the area.
- **B3/B4 (transport):** the prisoners were committed at request
  (state flip at R3) and physically delivered by the van before
  Book runs. After the delivery loop: `g_ptx.count = 0`, the
  driver is tasked to wander, stage → kPtxDepart; the depart leg
  releases the prisoners as the game's at distance or on the
  60 s cap (:2686 comment: "The prisoners ride along (booked,
  the game's now)").

**In every mode, disposition precedes the write and nothing after
the write branches on it.**

---

## 3. The race, precisely

### 3.1 The failure predicate

`wrote == false` at Book ⟺ **(seed == 0 at Book)** OR
**(RecFind(seed) < 0 AND RecEnsure(seed) < 0 at Book)**.

Ready passed ⟹ at Ready time the seed was ≠ 0 and the record
existed or was created. So Book-failure requires the world to
change between the two: the seed leg is closed in §3.4; the store
leg needs **both** of:

- **(E) Eviction of this record in the window.** The record Ready
  left standing must be destroyed. Exactly one destroyer exists:
  `RecEnsure`'s LRU eviction (records:176–185), invoked when a
  *different* seed is ensured against a full store. It picks the
  least-recently-touched record with no pending cases.
- **(S) Saturation at the Book instant.** Book's own `RecEnsure`
  must also fail: all 40 records used **and every one holding ≥ 1
  pending docket case** (records:179 — `RecPendingFor > 0` for
  all). Pending capacity is bounded by the docket: ≥ 40 of its 48
  case slots must be pending, spread over 40 distinct persons.

### 3.2 Who can interleave (the writers inside the windows)

`RecEnsure` create-capable callers, whole-tree census:

| ID | Writer | Trigger | In fade window (≤3.5 s)? | In transport window (minutes)? |
|----|--------|---------|--------------------------|-------------------------------|
| W1 | `RecFileCitation` / `RecFileCharge` (records:279, :303) | Player filings — stop tickets (G-09 I1), callout I2/I3, pursuit I4, computer filings | No realistic path — the player is inside the booking fade; no filing UI is reachable | **Yes** — the transport runs autonomously while the player works other stops |
| W2 | `RecOverlayPersona` (records:216), from `GeneratePersona` (core.cpp:2023 → duty.cpp:344) | Automatic, tick-driven: any subsystem ensuring a persona for a newly encountered ped (other stops, callout actors, backup, EMS) | **Yes** | **Yes** |
| W3 | Callout fled leg (callouts.cpp:3827); warrant guarantee (callouts.cpp:4209) | Automatic when a callout scene is live | Yes, if a scene is live | Yes, if a scene is live |
| W4 | Pursuit wanted write (backup_pursuit.cpp:5434) | A pursuit ending | In principle | Yes |
| W5 | ALPR plate-owner flag (tools.cpp:242) | ALPR scan cadence | Marginal (officer stationary at a drop) | Yes |
| W6 | EMS incident report (backup_pursuit.cpp:3814 — return discarded, G-09 §2.4) | An EMS incident closing | In principle | Yes |
| W7 | Custody's own other machine (custody.cpp:802 Ready, :822 Book) | A guard/cells booking while a transport is en route, or vice versa — the two machines are independent singletons | **Yes, by construction** | **Yes, by construction** |

Only a create that *misses* (new seed, full store) evicts; a
find-hit merely refreshes `touch` — which cuts both ways: foreign
find-hits on *other* records make the subject's record relatively
older.

**Touch asymmetry (a precision G-09 did not record).** If Ready
*created* the subject's record, its `touch` is the newest clock
value in the store — it is the **last** record the LRU would
pick; evicting it requires cycling out every older non-pending
record first, each cycle needing its own foreign create. If Ready
*found* the record, `RecFind` does not refresh `touch`
(records:127–133), so a long-cold record keeps its old stamp and
is the **first** eviction candidate for the next foreign create.
The race's practical exposure therefore concentrates in:
pre-existing cold record + a full store + the transport-length
window.

### 3.3 Grading

- **Mechanism: demonstrated by construction.** The windows are
  real (different call stacks, tick-separated), at least two
  writer classes (W2, W7) are automatic and need no player
  contrivance, and the eviction + saturation conditions are
  ordinary store states, individually reachable (the all-pending
  store is the sustained end-state of the G-09 F2 docket-pacing
  regime, extended across the whole persons store).
- **Conjunction: reachable in principle, not demonstrated.** (E)
  and (S) must coincide *at the Book instant*, and (S) is a
  demanding global state (40 distinct persons each holding an
  undecided case). No source-derived rate exists; no hardware
  observation exists. In the fade window the conjunction is
  further bounded by the pre-staged saturation (S) having to
  already exist — the 3.5 s window admits the eviction trigger
  (one W2/W7 create suffices for (E) against a cold record) but
  cannot *build* (S).
- **Corrected characterization** (supersedes a casual reading of
  G-09's "genuinely narrow race"): **narrow precondition, wide
  window.** G-09's sentence is correct about the store state it
  names; it understates the temporal exposure (3.5 s / minutes,
  not a check→write beat) and omits that Ready itself is a writer
  (its early create can evict a bystander at *check* time — a
  store-policy side effect shared by all writers, §5).

### 3.4 The non-race legs — closed

- **Seed 0 at Book: unreachable through the shipped flows.**
  `CustodyEntryLink` (custody.cpp:274–290) is monotonic: it
  copies the seed only while `e.seed == 0`, and only when Gate
  C's owner check passes (`p.ped == e.ped`). Once landed, the
  seed never changes (the only `e.seed` writers are claim-init,
  Link, and entry clear). Ready returns true only with the seed
  landed ≠ 0; Book's own Link call then no-ops. An entry that is
  non-free with seed 0 cannot reach any Book site, because all
  three flows are Ready-gated at their starts.
- **Cleared entry at Book: silent, not false.** If the entry were
  cleared in the window, Book's `kCustFree` guard returns false
  before any surface (§1). No in-tree path clears a booking/
  transport-owned entry inside its window in any case (the
  machines own their entries; transport Fail/Cancel unwind the
  machine without booking — Book is reachable only on the two
  delivery legs).
- **Ready/Book same-state disagreement: impossible.** Book's
  durable test is Ready's test re-run verbatim against current
  state (find, else ensure). Absent an interleaving store
  mutation, the outcomes cannot differ. **If the window admitted
  no writer, the G-09 race would not exist; it admits several
  (§3.2), so the race stands — as an interleaving race, the only
  kind it could be.**

---

## 4. Two planes, per caller (addendum structure 1)

A booking commits on **two independent planes**:

- **Durable plane (LXP7/LXP8):** the `arrests` increment + persons
  save. LXP8 is never written by booking. This is the only plane
  that can fail.
- **Gameplay plane:** the prisoner's custody-state flips and
  eligibility consumption, the physical disposition, and the
  `EV_BOOKED` emission. Traced per caller:

| Caller | Gameplay transitions | Committed when | On `wrote == false` |
|--------|---------------------|----------------|---------------------|
| R3→B3/B4 transport | Entry flips to `kCustTransport` **at Ready time** (request press) — transport eligibility consumed there; van dispatched; entries cleared inside Book; `g_ptx.count` → 0; depart leg releases prisoners as the game's | State flip at request; disposition at delivery | **All of it stands.** The prisoner rode, was delivered, and is released identically. Only the durable increment is missing. |
| R1→B1 guard | Placement (warp, guard spawn) before Book; entry cleared in Book; keeper window (60 s / 120 m) releases the pair as ambient | Disposition before + inside Book | **All of it stands.** |
| R2→B2 cells | Placement + cell-ring ownership transfer before Book; entry cleared in Book; ring thaws/releases on officer departure | Disposition before + inside Book | **All of it stands.** |
| All | `EV_BOOKED(seed, mode)` emitted inside Book (:836) | Inside Book, before the clear | **Emitted anyway** — the journal records a booking the durable store does not. |

The journal's consumers: the 32-entry event ring + the persisted
`evTotal` counter (core.cpp:88–94; persisted via the duty store,
core.cpp:278–310) and the API event surface (`H_EventCount`,
core.cpp:724–730). No in-tree stat counter keys on `EV_BOOKED`
specifically (whole-tree grep: the enum at api.h:100 and the push
site are the only references) — so the false event's cost is
journal integrity and the persisted total, not a derived booking
count.

---

## 5. Consequences of a false booking — the three cases

### Case 1 — COMPLETE WRITE (`wrote == true`)

Verified consistent. The record exists, `arrests` moves +1 (or
sits at the 255 cap), the save runs, the log line prints the true
post-increment count, the feed and journal match the durable
fact, the entry clears into a disposition that was already
physical. Two side-observations, both properties of the records
store's design shared by every writer (not booking defects):
(i) the ensure leg — at Ready or at Book — may have **evicted a
bystander's record** to make room: that person's durable
`arrests`/license/wanted/timesStopped are destroyed, while their
decided cases remain in the docket keyed by seed (the docket
display paths already tolerate a missing person record — that is
the store's standing eviction semantics); (ii) at the 255 cap the
surface is true but the count cannot move.

### Case 2 — PARTIAL WRITE

**Booking cannot partially write.** The durable operation has one
fallible step (slot acquisition); there is no case-add, no second
store, no multi-field transaction to strand. The neighbouring
partial shape — person ensured, case-add refused — is real in
the *citation filings* (records:277–296) and is G-09's closed
ground; it is not reachable from Book. The partial-flavoured
states that do exist are cross-plane, and they are Case 3's
shape (durable absent, gameplay committed), plus one benign
residue: a record **created by Ready** that a later Book-failure
leaves standing with its pre-booking `arrests` — it is a complete
record of a person who was encountered; it claims nothing false
(only Book's surface claims the booking).

**Retry, traced (his three sub-questions):**
- *Retry the same Book call:* impossible. The first call cleared
  the entry (`CustodyClearEntry` is unconditional), so a second
  call hits the `kCustFree` guard and returns false silently —
  no duplicate write, no duplicate surface. Book is not
  idempotent by design; the clear is simultaneously what
  prevents duplicates and what forecloses retry.
- *Retry as a new booking:* impossible. No custody entry exists;
  no verb re-claims a handed-over ped (guard pair in its keeper
  window, cells prisoner in the ring, transport prisoner
  departed are all outside the claim paths).
- *Conflicting state on a second pass:* none exists to encounter.
  The record carries no booking-in-progress marker; a later
  `RecFind`/`RecEnsure` for the seed (e.g. the officer filing
  charges from the computer, as the charges prompt invites)
  behaves exactly as for any person — it creates/finds the record
  and files against it. The lost `arrests` +1 is **never
  reconciled** by any path; a later-created record for the same
  seed starts from generation values with one fewer arrest than
  the journal asserted. (Next-encounter overlay behaviour —
  `RecOverlayPersona`, `RecLivePersona` first-match — is G-07
  ground and is cited, not re-derived.)

### Case 3 — NO WRITE (`wrote == false`, surface fired)

The full false surface, itemized:
- **Feed:** `"<name> booked"` — false. Plus, when the prisoner
  has no charge case, `"No charges on file for <name> - file
  charges from the computer"` — this second line is *true and
  actionable* even here (the computer filing path ensures the
  record itself), which matters for option pricing in §6.
- **Journal:** `EV_BOOKED(seed, mode)` in the ring and in the
  persisted `evTotal` — a booking event for a booking that did
  not persist.
- **Stations log:** truthful (`arrests=0`) — the one surface that
  does not lie, per G-09 §2.3.
- **Custody state machine:** the entry is cleared; custody's
  belief ("this prisoner was booked and handed over") and the
  durable reality ("no record, no arrest") diverge permanently
  for that seed (Case 2's reconciliation note).
- **Prisoner:** handed over identically to a booked prisoner
  (§4) — detained no longer, eligible for nothing, gone.
- **Court/docket:** unaffected directly. Booking files no case,
  so there is no phantom case; a prisoner with charges filed
  later (before or after the failed booking) proceeds normally,
  because charge filing ensures its own record.

---

## 6. Minimal correction options (design — no winner)

His stated preference (2026-10-29, a preference, not a ruling):
*durable success should be the authority for booking confirmation
and `EV_BOOKED`, with a recoverable prisoner state on failure.*
Priced against the evidence: the confirmation half is achievable
in one function (Option A). The recoverable-state half is **not
achievable at Book time in the shipped choreography** — in all
three modes disposition precedes the write (§2.4), so by the
instant `wrote` is known there is no custody state left to
recover *to*; the only point where recoverability exists is
Ready, which already refuses. Option D prices the redesign that
would move the authority earlier, and its own false surface.

### Option A — Gate the surface on `wrote`, inside `CustodyBookRecord`

The durable result is already computed (:831) *before* every
surface fires (:836–862). Gate `EV_BOOKED` and the
`"<name> booked"` feed on `wrote`; on failure, post one
cause-neutral failure surface instead. Callers untouched (the
return stays discarded, now harmlessly — the truth lives where
the write lives).

- **Touch sites:** custody.cpp, `CustodyBookRecord` only.
- **Failure wording — HIS choice** (cause-neutral, per the G-09
  Option 1a precedent; the shipped G-09 form was
  `"Citation not filed."`): candidates —
  (i) `"Booking not filed."` (the exact G-09 parallel);
  (ii) `"Booking not recorded."`;
  (iii) `"Booking failed - no record written."` (cause-stating;
  the cause *is* known here — the record could not be ensured —
  so this does not violate the cause-neutral rule's reason,
  which was not guessing among causes);
  (iv) log-only, no feed line (the stations line already prints
  the truth; the player simply never sees a booking line).
- **Sub-decisions priced separately:** (a) the charges prompt on
  failure — suppress (strict "no success-shaped surface on
  failure") or keep (it is true, and it is the remediation path:
  filing charges ensures the record); (b) the stations line —
  add an explicit `wrote=` marker so failures are greppable, or
  leave the already-truthful `arrests=` as the record.
- **Unchanged, deliberately:** `CustodyClearEntry` stays
  unconditional — the ped has been placed/delivered by the
  choreography in every mode; withholding the clear would strand
  a live custody entry pointing at a ped the booking/transport
  machines have already disposed of, corrupting the entry pool
  to save a feed line. The prisoner's fate is identical to
  today's; what changes is that the journal, the feed, and the
  durable store agree.
- **Behaviour delta per caller:** none in flow; B1–B4 identical
  except the two gated emissions and the failure surface.
- **Partial shapes:** none to handle (§5 Case 2) — the gate is
  on a boolean that fully describes the durable outcome.

### Option B — Collapse Ready+Book into one operation

Priced and found empty: Book **already** re-runs the ensure
internally (§3.4) — "callers call Book; Book re-checks" is the
shipped shape. The only collapsible element is Ready itself, and
removing it degrades the design: sequences would start for
unbookable prisoners and fail at the end — for transport, after
a full van run to a delivery Ready could have refused at the
curb. No correctness gain; the defect is the ignored result, not
the two-phase shape. (Ready's other consumers: none — §2.2 — so
nothing else breaks either way; the loss is purely the
pre-flight refusal and its "never handed over into a void"
guarantee.)

### Option C — Retry / repair

- **Same-instant retry:** provably futile — `RecEnsure`'s
  refusal is a global store state (all-40-pending) that cannot
  change inside the call.
- **Deferred retry:** has no owner — the entry is cleared and
  the machines have moved on (§5 Case 2).
- **Pending-booking ledger** (record the failed seed; apply the
  +1 when the record next exists): new session state plus a hook
  inside the records layer's ensure paths — **records-layer
  adjacent; flagged as a scope question for him, not assumed**
  (per the investigation's boundaries). It also changes the
  meaning of a later +1 (an arrest credited at an arbitrary
  later encounter), which is a policy question, not a repair.
- Verdict within the option: no genuinely minimal retry/repair
  exists at Book time. Stated plainly rather than padded.

### Option D — Book-at-start (move the durable write to Ready time) — the recoverability redesign

Ready becomes the write (increment + save at sequence start,
when refusal is still recoverable: the prisoner simply stays in
custody); Book becomes a disposition finalizer with no durable
step. This is the only shape that satisfies both halves of his
preference. Its price: **transport's Fail/Cancel legs become a
new false surface** — a prisoner booked at request whose
transport then fails (G-05's unwind paths: van never arrives,
boarding fails, player cancels) returns to standing custody
*with a durable arrest already recorded and, under any honest
surface, an `EV_BOOKED` already emitted* — trading today's
narrow false-positive (booked claimed, not persisted; §3.3's
demanding conjunction) for a wider one (persisted, not
delivered; triggered by ordinary transport failures). Guard/
cells have no abort legs once started, so the trade is
transport-only — which is also where today's window is widest.
Priced as a redesign with a known regression shape; not minimal.

---

## 7. Decision list — his to rule

- **D1 — Option A (gate `EV_BOOKED` + the booked feed on
  `wrote`, inside `CustodyBookRecord`):** adopt or reject. If
  adopted: custody.cpp is the whole touch set.
- **D2 — Failure surface:** one of the §6A wordings, or log-only.
- **D3 — Charges prompt on failure:** keep (true + the
  remediation path) or suppress (strict surface discipline).
- **D4 — Stations line:** add a `wrote=` marker, or leave as is.
- **D5 — Option D (book-at-start):** rule in or out as a scope.
  The analysis (§6D) records that it trades the narrow
  false-positive for a wider transport-fail one.
- **D6 — Store-policy side effects** (Ready's early create; the
  ensure leg's bystander eviction): accept as the records
  store's standing policy (shared by every writer), or name as
  a separate records-layer scope. Not part of this defect's
  minimal correction either way.
- **D7 — Self-test:** no pure seam is factored by Option A (the
  gate reads live store state inside a store-driven function);
  if a candidate is later authorized, expect census 169
  unchanged with the no-seam justification, or a proposal
  submitted before any addition — per his standing rule.

## 8. Closing statements

- **No source was changed by this work** — the 48-file `src/`
  manifest is byte-identical before and after; the only file
  written is this report
  (`docs/CUSTODY-BOOKING-INVESTIGATION.md`).
- The accepted cumulative baseline remains **`ee3366b3`**.
  FEATURES.md NOT touched.
- **Implementation is NOT authorized.** The decisions in §7 are
  his; no option in §6 is a recommendation.
- The corrected race characterization (§3.3) supersedes the
  casual reading of G-09 §2.3's "narrow race" for this defect:
  the mechanism and the interleaving writers are real and named;
  the conjunction that reaches `wrote == false` remains
  demanding and undemonstrated on hardware.
- Boundaries held: G-09's shipped citation behaviour was read
  for evidence (its sites appear here only as interleaving
  writers W1) and is not re-opened; no records-layer redesign is
  proposed — the one records-adjacent shape (Option C's ledger)
  is flagged as a scope question (§6C, D6); the G-14 minors
  inventory remains a separate later scope and is not absorbed
  here.
