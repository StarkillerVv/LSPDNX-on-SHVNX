# G-12 Investigation — The Speed Radar capture record's stored model is write-only (2026-10-28)

**INVESTIGATION + DESIGN ONLY — zero source edits, zero builds.** Authorized by
StarkillerVv 2026-10-28 (investigation/design only; **no G-12 implementation is
authorized**). Method: every stored field of the Speed Radar capture record
was censused by exhaustive search across `src/` (direct field reads, struct
member greps, whole-tree identifier greps, consumer tracing), the design
record was searched for a documented purpose (code comments at the
declaration/write sites, the in-tree radar docs, git history), and each
consumer was graded against the stale-handle / stale-record distinction. The
48-file `src/` manifest was hashed before and after this work and is
byte-identical. FEATURES.md NOT touched.

---

## 0. The finding, quoted — and the standing correction that scopes it

**Source note:** the in-tree `docs/GAMEPLAY-AUDIT-TRIAGE.md` copy ends at
G-10; the G-12 entry below is quoted verbatim from the deep-audit snapshot
(`~/workspace/user/files/LSPDNX-Deep-Gameplay-Audit-Progress-2026-10-28_0_k5vg.md`,
§G-12):

> ### G-12 --- Radar capture can outlive the vehicle identity it captured
>
> **Priority:** P3 stale-handle risk\
> **Source:** `src/tools.cpp`, `ToolsCapturePrune()`,
> `ToolsFlaggedVehicle()`
>
> Capture pruning checks entity existence and expiry but does not verify
> the stored model/plate identity. If a captured vehicle disappears and
> its numeric handle is reused before expiry, the new entity can remain
> nominated as the captured vehicle. The stored model field is not used by
> the lookup path.
>
> **Evidence status:** Source-supported handle-reuse risk; not reproduced.

**Standing correction (StarkillerVv, 2026-10-28, binding on this
investigation):** G-12 is the Speed Radar capture record's stored vehicle
model being **write-only** — stored at capture, never read back. It is NOT
a stale-handle finding; the handle-reuse identity risk in the snapshot
text belongs to the separate recycled-handle defect row and is **not**
imported into G-12's scope. This report therefore censuses the record's
fields and their consumers, reports what the record's own consumers do
with lifetime (existence guards, compare-only uses), and stops there. The
one sentence of the snapshot that is G-12's subject is its last: *"The
stored model field is not used by the lookup path."* That claim is
**confirmed, and strengthened**: the stored model is not used by *any*
path (§2).

**One census correction to the snapshot's wording:** the record stores
**no plate** — `ToolsCapture` (tools.h:33–39) is exactly five fields
(`veh`, `blip`, `model`, `at`, `until`). There is no stored plate identity
to verify or neglect; the "model/plate" phrase maps to the model alone.
The captured **speed** is likewise not stored — it lives only in the
capture card's text and the session overspeed counter.

---

## 1. The record under census

Two structures, both in `ToolsState` (tools.h:41–86), session-only statics
— nothing in either is serialized (the LXP9 settings pack, tools.h:24–25,
packs six *setting* ints; the captures and the mirror never enter it), and
no whole-state reset exists anywhere (searched: no `g_tools = …`
assignment in the tree), so both live from process start to process end,
managed only by the functions below.

- **The table** — `ToolsCapture captures[4]` (`kToolsCaptureCap`,
  tools.h:15, :56). One entry per standing capture: the vehicle, its own
  60 s blip, the cached model, the capture time, the blip expiry.
- **The mirror** — `flagVeh` / `flagBlip` / `flagModel` / `flagUntil`
  (tools.h:63–70), documented at declaration as *"preference mirror: the
  NEWEST live capture"*.

Functions that touch them (all in tools.cpp): the sweep's capture block
(:853–866), `ToolsCaptureAdd` (:617–639), `ToolsCapturePrune` (:590–606),
`ToolsCapturedLive` (:607–614), `ToolsFlagMirrorNewest` (:568–586),
`ToolsFlaggedVehicle` (:556–562), `ToolsClearFlag` (:640–664), the
`ToolsTick` housekeeping (:1156–1164), and one external reader of the blip
fields, `BlipHandleIsLiveOther` (backup_pursuit.cpp:5209–5216).

---

## 2. Field-by-field census — writers, readers, reaching paths

Searches run (named, per the brief): whole-tree greps for `flagModel`,
`flagVeh`, `flagBlip`, `flagUntil`, `captures`, `c.model`, `.model`
(filtered), `ToolsCapture`, `ToolsFlaggedVehicle`, `ToolsClearFlag`,
`ToolsCapturePrune`; a full read of every `flag` occurrence in tools.cpp;
reads of the display-name path (`ToolsPostCaptureCard`,
`VehicleModelName`), the readout (`ToolsDrawRadarReadout`), the log
counters (`ToolsLogState`), the ALPR record path (`VehRecSlotFor`), and
the self-tests (`ToolsRadarSelfTest`, tools.cpp:130–144 — pure
zone/quadrant/speed checks; it touches no capture field).

### 2.1 Table fields

| Field | Writers | Readers | Verdict |
|---|---|---|---|
| `veh` | Add :633; zeroed Prune :598, ClearFlag :651 | MirrorNewest :571 (skip test), Prune :594/:596 (skip + existence), CapturedLive :610 (equality — the sweep's re-capture dedupe), Add :620 (free-slot test), ClearFlag :648 (match) | **Live** — the record's identity key |
| `blip` | Add :634 (`ToolsAddBlip`); zeroed :599/:652 | Prune :597 (removal), Add eviction :629–630 (removal), ClearFlag :649 (removal), MirrorNewest copy :583, `BlipHandleIsLiveOther` backup_pursuit.cpp:5214 (pure handle compare) | **Live** |
| **`model`** | **Add :635 (the captured `GET_ENTITY_MODEL` result, passed in from the sweep :853/:861); zeroed :599/:653** | **MirrorNewest :584 — a copy into `flagModel`, which itself has no reader (§2.2). No other read exists in the tree.** | **WRITE-ONLY** (its sole "read" feeds a second write-only field) |
| `at` | Add :636; zeroed :600/:654 | MirrorNewest :572 (newest compare), Add :624 (oldest/eviction compare) | **Live** |
| `until` | Add :637 (`now + 60000`); zeroed :601/:655 | MirrorNewest :571, Prune :596, CapturedLive :610 | **Live** |

The capture card deserves a precise sentence, because it *looks* like a
model reader: `ToolsPostCaptureCard(model, …)` (tools.cpp:724) renders
"Model: " via `VehicleModelName(model)` (:736) — but its argument is the
sweep's **local** `model` variable (:853), passed at :860 *before* the
store at :861. The card consumes the value at capture time from the live
vehicle; it never reads the stored field. The stored copy's value and the
card's value are the same number from the same native call — the store is
not in that path.

### 2.2 Mirror fields

| Field | Writers | Readers | Verdict |
|---|---|---|---|
| `flagVeh` | MirrorNewest copy :582; cleared :575, :659 | `ToolsFlaggedVehicle` :557/:560/:561 (the pullover nomination, ped_menus.cpp:1269), ToolsTick :1162 (stop-link compare), ClearFlag :644 (retirement key) | **Live** |
| `flagBlip` | copy :583; cleared :576, :660 | `BlipHandleIsLiveOther` backup_pursuit.cpp:5215 — pure handle compare only; **no native is ever called on it, and the blip's removal always goes through the table entry's `blip`** | **Read, but provably redundantly** (§5, Field C) |
| **`flagModel`** | **copy :584; cleared :577, :661** | **NONE — no read exists anywhere in `src/`** (whole-tree grep: declaration + three write/clear sites only) | **WRITE-ONLY** |
| `flagUntil` | copy :585; cleared :578, :662 | `ToolsFlaggedVehicle` :558 (expiry gate) | **Live** |

### 2.3 The write-only claim, stated at full strength

`ToolsCapture.model` is written at capture, zeroed at death, and copied
once into `flagModel`; `flagModel` is written by that copy and cleared in
lockstep; **neither field is ever read by any consumer** — not by the
lookup path (the snapshot's wording), not by the card, not by the
readout, not by any log line, not by ALPR or records, not by the
self-tests, and not by any serialization. The remainder of this report
explains how that happened (§3), what the fields' lifetimes touch (§4–5),
and what each candidate treatment costs (§6).

---

## 3. Documented purpose — searched, found, and lapsed

*(Per his addendum: write-only is not automatically defective. The purpose
question was searched before any option is offered — code comments at the
declaration/write sites, the in-tree radar design docs, and git-visible
history. Git: **no repository exists in the tree** (`git log` — "not a git
repository"), so no git-visible history is available to search; that
absence is itself recorded.)*

**A documented purpose exists, and it is quotable.** The stored model is
the residue of the CR-03 pre-audit's suspect **S-2**:

- `docs/CR3-RADAR-PREAUDIT.md:58` — *"S-2 — FLAGGED hint calls
  GET_ENTITY_MODEL on the 60 s retained `flagVeh` in the draw path"*:
  the old radar panel's FLAGGED hint called
  `GET_ENTITY_MODEL(g_tools.flagVeh)` **every frame** on a handle
  retained for up to 60 s, with the residual exposure that the game
  could stream the car out between the housekeeping check and the draw.
- The preaudit's prescribed minimal fix (:88–91): *"delete the draw-path
  native — cache the model in `ToolsState` when the flag is set (the
  sweep already fetched it for the note) and have the hint read the
  cached value. One field, one assignment, one read change."*
- The fix shipped, and `docs/CR3-DRAW-CENSUS.md:89–96` records the
  result as a draw-path fact: *"`VehicleModelName(flagModel)` in the
  FLAGGED hint: **zero natives in steady state** … (the S-2 fix's doing:
  the flagged model is cached at flag time). The draw path makes no
  entity calls."*
- The declaration comment still carries the rationale (tools.h:65–68):
  the model is *"cached when the flag is set — no consumer ever calls a
  native on the retained flag handle (pre-audit S-2)"*; the capture
  site repeats it (tools.cpp:849–850): *"S-2: the model is cached in
  the entry, so no consumer ever calls a native on a retained handle."*

**The consumer was then removed by a separate, authorized change.** The
Speed Radar presentation rework (StarkillerVv's order, 2026-10-19)
deleted the custom panel wholesale; its own comment records the casualty
list (tools.cpp:1020–1036): *"the zone chips, the patrol line, the big
target number, the LIMIT/LOCK sub-line and the FLAGGED hint that hung
under the panel all die with it."* The capture event moved to the feed
card, which takes the model as a live parameter (§2.1). The flag *state*
was explicitly preserved — *"The flag STATE behind the old hint (lock,
60 s blip, pullover preference) is engine and lives on untouched"* — but
the stored model was not a state the engine used; it was the hint's
cache, and the rework did not revisit the writes.

**Conclusion for the options:** this is not "no documented purpose
found." The purpose is documented, was real, and **lapsed** when its
only consumer was deliberately removed on 2026-10-19. Any "keep
storing" case (§6, Field A/B option (c)) must therefore be argued as a
fresh acceptance — e.g. as a standing cache-first convention so a
future consumer never reintroduces a native call on the retained
handle — not as continuity of a live purpose.

---

## 4. Ownership and lifetime

### 4.1 Who owns a capture record

The **table owns the record**; the sweep creates it, and exactly three
funnels end it (§5). Its lifetime is bounded by whichever comes first:
the 60 s `until`, the vehicle ceasing to exist, eviction by a fifth
capture, or the stop claiming the flagged vehicle. Housekeeping is
per-frame and unconditional — `ToolsTick` runs `ToolsCapturePrune`
**before** its store-null return and before the poll (:1156–1161, under
the comment *"Housekeeping runs even while suspended: capture expiry
and the stop claiming its own flagged car"*), so expiry keeps its
schedule with the radar off, the menu up, or off duty. Two boundary
facts, stated as lifetime observations, not defect claims:

- **No duty-boundary cleanup exists.** Nothing clears the table at
  off-duty (no reset site exists — §1); a capture taken on duty stands
  — blip and nomination included — into off-duty time until its 60 s
  lapses, its vehicle dies, or a stop claims it. The nomination path
  itself only runs inside the on-duty pullover acquisition.
- **Tick order is load-bearing.** Prune (per frame, ToolsTick) always
  precedes the poll/sweep (250 ms, ToolsPoll) within a tick, so an
  expired or dead entry is retired before any sweep can evaluate
  re-capturing the same vehicle — the table cannot accumulate a
  duplicate entry for one vehicle through the expiry seam.
  `ToolsCapturedLive`'s window test is the second half of that
  discipline while the entry stands.

### 4.2 Stale handle ≠ stale record — every consumer graded

*(His distinction, applied in its own terms: an expired/invalid
**live-entity reference** — a handle whose entity is gone — is a defect
only where a consumer treats that handle as a live entity without an
existence guard. **Historical capture data** — stored values from a
vehicle that has since despawned — is legitimate for the record's full
window; values cannot go stale the way handles can.)*

| Consumer | What it does with a stored field | Grade |
|---|---|---|
| `ToolsFlaggedVehicle` (:556–562) | Returns `flagVeh` only if set, unexpired (`flagUntil`), no stop active, and `DOES_ENTITY_EXIST(flagVeh)` | Live-entity treatment, **existence-guarded** — clean |
| Pullover nomination (ped_menus.cpp:1269–1279) | Takes the accessor's guarded result and nominates it into `StopCandidate`, the ordinary candidate validation (existence, live driver, cone/range), with latch revalidation downstream | Clean — the mirror nominates; the stop's own gates decide |
| ToolsTick stop-link (:1162–1164) | Pure handle **equality** (`g_stop.veh == g_tools.flagVeh`) to trigger `ToolsClearFlag`; never dereferences the handle, calls no native on it. Runs *after* this tick's prune (:1161), so the mirror it compares was re-derived from live entries moments earlier in the same function | Identity compare, not live-entity treatment — clean |
| `BlipHandleIsLiveOther` (backup_pursuit.cpp:5209–5216) | Pure handle compares against `captures[i].blip` and `flagBlip`; its own header: *"Plain handle compares only: the janitor runs this on its cadence, never per frame"* — it answers "is this blip handle claimed by a live family," a claim-marker question, not a dereference | Compare-only by design — clean |
| `ToolsCapturePrune` (:596–597) | Existence-tests `c.veh`; removes `c.blip` via `StopRemoveBlip` (pullover.cpp:828), which tolerates 0, removes, then **verifies** with `DOES_BLIP_EXIST` under bounded retries with a graveyard tail — a dead blip handle is a handled case, not a hazard | Guarded, removal path dead-handle-safe — clean |
| `ToolsCapturedLive` (:607–614) | Handle equality + window test — the re-capture dedupe key | Identity test — clean |
| The stored `model` (table + mirror) | A **value**, not a handle; the distinction's historical-data limb exactly. It describes the vehicle *as captured*; nothing about the vehicle's later despawn alters what the value says, and no consumer reads it at all | Historical data — not gradable as a handle risk |

**Net:** no consumer of the capture record treats a stored handle as a
live entity without an existence guard, and no consumer misreads
historical data as live state. Per the standing correction, the
question of whether a *reused* handle could inherit the nomination is
the recycled-handle row's, not this report's; the record-side fact that
bounds it is the one above — the nomination's only live-entity consumer
existence-guards the handle and revalidates the candidate through the
ordinary stop gates.

### 4.3 The mirror authority question — answered

**The mirror is MERELY A PROJECTION of the table.** Evidence:

- **One writer, one direction.** `ToolsFlagMirrorNewest` (:568–586) is
  the mirror's only non-clearing writer, and it *derives* the mirror
  from the table: scan for the newest entry with `veh` set and
  `now <= until`, copy its four fields; if none stands, clear all
  four. It is invoked at exactly the three moments the table changes:
  `ToolsCaptureAdd` (:638), `ToolsCapturePrune` when anything dropped
  (:605), and `ToolsClearFlag` after retirement (:663). No code path
  writes the mirror from any other source, and no mirror value exists
  that is not, at the moment of writing, a copy of a table entry's.
- **Its readers consume a table fact through the copy.** The
  accessor + tick link (§4.2) read "the newest live capture's vehicle
  and expiry" — a pure function of the table — via the mirror as a
  convenience copy, sparing each reader the four-entry scan.
- **The one place the mirror appears to drive state proves the rule.**
  `ToolsClearFlag` takes `flagVeh` as the *key* selecting which table
  entry to retire (:644–656) — then immediately re-derives the mirror
  from the table (:663). It can retire nothing the table does not
  hold; the mirror selects, the table owns, the mirror is re-synced.
- **No consumer trusts the mirror where it would not trust the
  table,** and the mirror never outlives the table's state by more
  than the bounded transient between a vehicle's despawn mid-frame
  and the next tick's prune — during which its readers either
  existence-guard (the accessor) or compare only (tick link, janitor).

**Consequence for §5:** because the mirror is a projection, any cleanup
behaviour that differed between table and mirror would be an
inconsistency by construction, not a design. The census finds none
(§5.3) — the classification the evidence supports is **consistent**,
not "intentionally asymmetric."

---

## 5. Cleanup consequences

### 5.1 The three death paths

1. **Expiry / vehicle gone — `ToolsCapturePrune`** (per frame). Entry's
   blip removed via `StopRemoveBlip` (dead-handle-safe, §4.2); **all
   five fields zeroed** (:598–602); mirror re-pointed iff anything
   dropped (:605).
2. **Eviction — `ToolsCaptureAdd` at capacity** (fifth capture). The
   oldest entry (by `at`, :619–627) has its blip removed *before*
   overwrite (:629–630); the slot is then **fully overwritten** — all
   five fields assigned (:633–637), so no field of the evicted record
   survives into the new one; mirror re-pointed to the new capture
   (:638).
3. **Stop claim — `ToolsClearFlag`** (ToolsTick stop-link, :1162–1164).
   The flagged vehicle's entry is retired exactly as in prune (blip
   removed, five fields zeroed, :649–655 — the loop matches on `veh`
   and does not break, so even a hypothetical duplicate would be
   retired whole); mirror cleared, then re-pointed at the newest
   remaining capture (:659–663).

### 5.2 What persists past a record's death

- **In the record: nothing.** Every death path zeroes or overwrites
  every field; there is no residue field, no tombstone, no history
  ring.
- **The dedupe lifts with the entry.** Once an entry dies by any path,
  `ToolsCapturedLive` is false for that vehicle and a later sweep may
  capture it again — the designed behaviour (a car still speeding
  after its minute, or re-encountered, is a fresh capture with a
  fresh card and blip).
- **The session counter persists, as a counter.** `g_toolsLog.
  overspeeds` counts captures session-wide (tools.h:91–103) and is
  printed in the stations tools line; it is bookkeeping about the
  session, not state about any vehicle.
- **The blip graveyard is the removal path's own tail**, not the
  record's: a blip the game still reports after `StopRemoveBlip`'s
  retries is parked for the janitor (pullover.cpp:828 ff.) — shared
  machinery, identical for every family's blips.

### 5.3 Table ↔ mirror cleanup symmetry

**Symmetric — no asymmetry found.** Each table mutation ends in a
mirror re-derivation or a clear-then-re-derive within the same call;
the mirror has no independent cleanup because it needs none — there is
no path on which an entry dies and the mirror keeps pointing at it
past the current call, and the per-frame prune bounds even the
despawn transient (§4.3). The one apparent special case — eviction
removing the blip *before* overwrite while prune removes it *during*
zeroing — is ordering inside a single function each, with the same
net effect: exactly one `StopRemoveBlip` per blip per death, and the
mirror consistent at every function exit. Under the §4.3 verdict
(projection), this symmetry is what correctness looks like; there is
no intentional-asymmetry story to tell, and none was found in the
comments or docs.

---

## 6. Options — per field, independently (no winner)

*(Per his structure ruling: each field is decided separately; nothing
here proposes a broader Speed Radar change. Behaviour deltas are
stated exactly; all are display-only or nil, because no option touches
the sweep, the scans (G-08's closed ground), the blip machinery, or
the stop link's logic.)*

### Field A — `ToolsCapture.model` (the G-12 subject)

- **(a) Read it back.** No live consumer is waiting: the card already
  prints the model from the sweep-local value, the readout carries
  speed only, the stations line carries counters only, and no surface
  displays a standing capture's identity. A read-back would have to
  *invent* its consumer — e.g. a drawn "flagged: \<model\>" line
  (a new FLAGGED-hint-class surface, i.e. re-adding what the
  2026-10-19 rework removed) or a stations-log capture line naming
  the model. Each is a **feature addition**, player-visible by
  definition, and would need its own authorization as such; none is
  a repair. Touch sites: a new consumer, field untouched.
- **(b) Stop storing it.** Remove the field (tools.h:36), the Add
  store (:635), the two zeroings (:599, :653), the `model`
  parameter of `ToolsCaptureAdd` (:617) and its argument at the
  single call site (:861). **Side-effect proof:** the write is a
  plain field store with no other effect; the sweep's local `model`
  survives untouched because the card needs it (:853/:860), so
  `GET_ENTITY_MODEL` still runs exactly once per capture; nothing
  else reads the parameter. Behaviour delta: **nil, provable by the
  §2 census** — the field has no reader, so removing its store
  changes no observable behaviour. (Field B's copy at :584 must be
  decided with it — see Field B.)
- **(c) Keep storing, as re-ruled acceptance.** Keep the field and
  writes; amend the declaration comment to record the true state:
  S-2 cache whose consumer was removed 2026-10-19, retained (if he
  so rules) as a standing cache-first convention — any future
  consumer of the flagged car's model reads the cache, never a
  native on the retained handle. Strength, graded per §3: the
  *historical* purpose is documented and real but lapsed; (c) is
  honest only as this fresh, explicit acceptance, and its practical
  value is the convention, not the data. Behaviour delta: nil.

### Field B — `flagModel` (the mirror copy)

- **(a) Read it back.** Identical consumer situation to Field A(a) —
  the hint that read it is gone; a read-back is the same feature
  addition wearing the mirror's field. Not a repair.
- **(b) Stop storing it.** Remove the declaration (tools.h:65–68),
  the copy (:584) and the two clears (:577, :661). Behaviour delta:
  nil (no reader). **Dependency:** if Field A keeps its store, (b)
  here creates the tree's first table↔mirror content asymmetry —
  the mirror would copy three of the entry's four identity fields.
  §4.3/§5.3 found the mirror's wholeness to be its consistency
  property; splitting the copy for one dead field trades that
  property for four fewer lines. The natural pairings are A(b)+B(b)
  (the field leaves both structures) or A(c)+B(c) (it stays in
  both, documented once).
- **(c) Keep as part of the whole-entry copy.** The mirror copies the
  entry as a unit; `flagModel` rides a copy whose other three fields
  are live. Keeping it costs the copy's uniformity nothing and
  preserves §5.3's symmetry verbatim. Behaviour delta: nil.

### Field C — `flagBlip`'s janitor read (the one redundant read found)

`BlipHandleIsLiveOther` tests `flagBlip` (backup_pursuit.cpp:5215)
in addition to every `captures[i].blip` (:5213–5214). Because the
mirror is a projection (§4.3), `flagBlip` is at every instant either
0 or equal to some live entry's `blip` — so the clause can never
return true where the table loop returned false. It is **defensive
duplication**: harmless, and exactly as strong as the mirror
invariant it duplicates.

- **(a) Read it "properly"** — no other consumer wants the mirror's
  blip; there is nothing to read it *for*. Not applicable beyond the
  janitor.
- **(b) Remove the clause.** One line in backup_pursuit.cpp.
  Behaviour delta: nil **while the mirror invariant holds** — and
  the invariant is enforced by construction (single deriving
  writer, §4.3). The cost is the loss of a guard that would catch a
  future mirror bug by keeping its blip claimed.
- **(c) Keep as documented duplication.** Zero cost (one compare in
  a cadence function); optionally a comment clause noting the
  redundancy is deliberate. This report takes no position; the
  field is **not** part of the G-12 finding and is listed only
  because the census surfaced it — it can also simply be left
  unruled without consequence.

### Fields with no class opened

`veh`, `blip`, `at`, `until`, `flagVeh`, `flagUntil` all have live
readers doing graded-clean work (§2, §4.2); no dead or asymmetric
behaviour was found in them, and no option is offered for them.

---

## 7. Decision list — his to rule, per field

- **D-A — `ToolsCapture.model`:** (a) read it back via a newly
  authorized consumer (a feature, separately scoped), (b) stop
  storing it (nil behaviour delta, census-proven), or (c) keep it
  under a re-ruled documented acceptance (the cache-first
  convention), with the declaration comment amended to tell the
  truth about the lapsed S-2 consumer.
- **D-B — `flagModel`:** (b) remove with D-A(b), or (c) keep with
  D-A(c) — the pairings that preserve mirror wholeness; a split
  ruling (keep in the table, remove from the mirror, or vice
  versa) is possible but should be taken knowingly, as the first
  deliberate table↔mirror asymmetry.
- **D-C — the janitor's redundant `flagBlip` clause:** keep as
  defensive duplication, remove as provably redundant, or leave
  unruled (no consequence either way; outside the G-12 finding).
- **D-D — the record's boundary facts** (no duty-boundary cleanup;
  tick-order-dependent dedupe, §4.1): accept as the record's
  lifetime design, or name either as a separate future scope.
  Neither is part of the write-only finding; both are recorded so
  the lifetime picture he asked for is complete.

## 8. Closing statements

- **No source was changed by this work** — the 48-file `src/`
  manifest is byte-identical before and after; the only file
  written is this report (`docs/G12-INVESTIGATION.md`).
- The accepted cumulative baseline remains **`d120bd94`** (… +
  G-08 `2928172b` + G-11 `d120bd94`). FEATURES.md NOT touched.
- **G-12 implementation is NOT authorized.** The per-field
  decisions above are his; no option in §6 is a recommendation.
- Boundaries held: the radar sweep / ALPR scan mechanics (G-08's
  closed ground) were read for context only and are not reopened;
  the recycled-handle persona/handle-reuse defect row was not
  absorbed — §4.2 reports the record's own consumers and stops
  there; no capacity or format change is proposed anywhere.
- Hardware: the write-only claim is a static fact and needs no
  hardware proof; nothing in this report makes a runtime claim
  beyond what the shipped comments and docs record about the
  2026-10-19 rework.
