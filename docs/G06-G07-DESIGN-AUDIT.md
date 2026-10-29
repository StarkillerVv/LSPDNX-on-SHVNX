# G-06 + G-07 JOINT DESIGN AUDIT — Persona Slot Lifetime & Identity Collisions

**Date:** 2026-10-28. **Order:** StarkillerVv, G-06+G-07 joint design audit
(GO for investigation only, 2026-10-28): establish persona slot lifecycle,
reference ownership, identity generation and collision consequences from the
source, and return the policy options **before** any implementation.
**This audit changes no source and runs no build.** The `src/` tree was
manifest-verified byte-identical to candidate `83cae208…` before and after
the audit (48 files). **Evidence baseline:** `docs/GAMEPLAY-AUDIT-TRIAGE.md`
Findings G-06 and G-07. All line citations are to the **current** tree.

**Headline:** the two findings are one design seen from two sides. The
persona pool is a 16-slot, session-only, *never-freed* cache keyed by ped
handle (G-06); the durable identity underneath it is a 40-record store keyed
by a position-derived seed with ~19,901 possible values for the whole map
(G-07). The pool's immortality is exactly what makes the six retainers' raw
slot indices safe today — and the seed's coarseness is exactly what makes
the durable records shared. Any fix to one side moves the other: reclaiming
slots increases generation churn (more collision exposure), and changing
the seed strands the durable records that retainers' seed copies point at.
The options in §8 are therefore joint packages, and **the choice is his.**

---

## 0. Verdicts on the triage, clause by clause

### G-06 (slot lifetime)

| Triage clause | Verdict | Evidence (current tree) |
|---|---|---|
| Pool size 16: `PersonaRec personas[16]` (core_state.h:58); `used`/`ready` at core_types.h:18 | **CONFIRMED** | core_state.h:58; struct at core_types.h:11-24, `used`/`ready` at :18 |
| `PersonaEnsureSlot` (core.cpp:108-121): only guard is a nonzero handle; no existence validation | **CONFIRMED** | core.cpp:108-121; the only early-out is `if (!ped) return -1;` (:109) |
| Generation loop checks existence later (core.cpp:1965-1967), so a despawn-before-generation slot is permanently leaked | **CONFIRMED** | core.cpp:1965-1967 — `if (p.used && !p.ready && ENTITY::DOES_ENTITY_EXIST(p.ped)) GeneratePersona(p);` |
| No reclamation: exhaustive write census finds only allocation (core.cpp:113-115) and `ready = true` (duty.cpp:345); no site sets `used = false` | **CONFIRMED** | Re-run on the current tree: the only persona-pool `used = true` write in `src/` is core.cpp:115; the only `ready = true` write is duty.cpp:345; no `used = false` write to any persona exists anywhere in `src/` |
| `FindPersona` (core.cpp:96-99) keys on handle equality alone; a recycled handle inherits the previous ped's identity intact | **CONFIRMED** | core.cpp:96-100 — `if (p.used && p.ped == ped) return &p;` No serial, model, or existence check |
| Six retainers hold raw slot indices (stop, contact, custody, EMS patients, pursuit, callouts-as-float) | **CONFIRMED-WITH-CORRECTION** | All six verified in the current tree (§3), but the census of *ensure sites* is larger than the triage's retainer list: ten in-tree C++ call sites plus the API handler (§1). The triage's six are the *retainers*; the extra sites are transient ensures that retain nothing. Line drift since the triage: pursuit field 4991 → backup_pursuit.cpp:5102; callout float read :4020 → callouts.cpp:4072 |
| Failure mode is exhaustion + stale identity, not index aliasing | **CONFIRMED** | Slots are never recycled, so a stored index can never name a different persona within a session (§3) |

### G-07 (identity)

| Triage clause | Verdict | Evidence (current tree) |
|---|---|---|
| Seed = `abs(RoundToInt(x) + RoundToInt(y))` — sum of the separately rounded coordinates, then abs | **CONFIRMED** | duty.cpp:330-339 (`GeneratePersona`); `RoundToInt` is round-half-away-from-zero (core.cpp:788) |
| `firstIdx = h % 100`, `lastIdx = (h / 100) % 100`, licence and wanted from `h`'s divisibility | **CONFIRMED** | duty.cpp:336-339. Licence: `h % 5 == 0 → 4` (Suspended), else `h % 9 == 0 → 2` (Expired), else 3 (Valid). Wanted: `h % 11 == 0 → 1` |
| Records key by seed purely: `RecFind` (records_computelink.cpp:127-132), `RecLivePersona` (:184-188) | **CONFIRMED** | RecFind at :127-133; RecLivePersona at :184-189 — both first-match seed equality, nothing else |
| Seed 0 producible; records treat 0 as "no seed" (`RecFind` :128, filing :267/:291, mirroring :227, loader :66) | **CONFIRMED** | RecFind guard :128; RecFileCitation guard :267-268; RecFileCharge guard :292-293; RecMirrorStops guard :227; unpack skip :66 ("a seed is never 0 on a record") |
| `RecEnsure` itself has no seed-0 guard (:159ff), so a seed-0 persona can allocate a durable record no find/file path can reach | **CONFIRMED, and broader than the triage stated** | RecEnsure at :156-182 has no seed test. Three unguarded call paths allocate seed-0 records (§5.3): the generation overlay itself, the callout threat-sweep fled leg, and the callout warrant guarantee |
| ~20,000 distinct sums map-wide, triangular distribution | **CONFIRMED** | The arithmetic is re-derived in §4.2: 19,901 distinct sums on the triage's coordinate bounds, trapezoidal (plateau, not pure triangle) |
| Two colliding peds share one durable record *and* one live persona resolution | **CONFIRMED-WITH-CORRECTION** | Durable sharing: yes, totally (§5). Live sharing needs precision: each ped keeps its *own* live `PersonaRec` (the pool is keyed by handle) — what is shared is (a) every seed-derived field, identically generated, (b) the durable overlay, which overwrites both personas from the same record at generation, and (c) every seed-keyed live resolution thereafter (`RecLivePersona` returns the *first* ready persona with the seed — court outcomes land on whichever colliding ped the scan finds first, §5.2) |

One facet the triage did not list: **date of birth is also seed-derived**
(`RecDob`, records_computelink.cpp:480-485 — year/month/day are pure
functions of the seed), so colliding peds share name indices *and* DOB.

---

## 1. Slot state map and lifecycle (his Q1)

### 1.1 The slot

`PersonaRec` (core_types.h:11-24), 16 of them in `CoreState`
(core_state.h:58):

| Field | Set by | Meaning |
|---|---|---|
| `ped` | allocation (core.cpp:116) | The ped handle — the pool's only key |
| `seed` | generation (duty.cpp:334) | The durable identity key (§4) |
| `firstIdx`, `lastIdx` | generation (:336-337) | Name-table indices, seed-derived |
| `gender` | generation (:335) | From the ped (`IS_PED_MALE`) — **not** seed-derived |
| `license`, `wanted` | generation (:338-339), then overlaid from the durable record (:343) | Seed-derived at first sighting |
| `identified`, `citations`, `timesStopped` | gameplay writers (§2) | Session counters; `timesStopped` mirrors to the durable record, `citations` is re-derived from the durable docket |
| `contraband` | gameplay (pat-down rolls via the persona handlers/consumers) | Bitmask |
| `used` | allocation only (core.cpp:115) | Slot occupied. **Never cleared by any code** |
| `ready` | generation only (duty.cpp:345) | Generation complete; gates most consumers and `H_PersonaSet` |
| `pullable` | default true; `H_PersonaSetPullable` (core.cpp:651ff) | CAN_BE_PULLED_OVER opt-out; orthogonal to generation |

### 1.2 The pool is session-only

No store packs, loads, or references `personas`: a tree-wide grep finds the
array declared at core_state.h:58 and *no* serialisation site (the only
`personas` mention in core.h/duty.cpp is the `EV_PERSONA_CREATED` push inside
`GeneratePersona`, duty.cpp:347). The pool is born zeroed with `CoreState`
at process start and dies with the process. **Exhaustion and leaks are
per-game-session; a game restart resets the pool.** The durable identity
(LXP7/LXP8, §5.1) is what persists across sessions — by seed.

### 1.3 Allocation — the one create path

`PersonaEnsureSlot(ped)` (core.cpp:108-121): returns the existing slot if
`FindPersona` matches the handle; else takes the first `!used` slot, resets
it (`personas[i] = PersonaRec{}`), sets `used`/`ped`, and returns the index;
returns **-1** when the handle is 0 or all 16 slots are used. Generation is
*deferred*: the core tick generates every `used && !ready` slot whose ped
currently exists (core.cpp:1965-1967), calling `GeneratePersona`
(duty.cpp:330-348), which fills the identity fields, applies the durable
overlay, sets `ready = true`, marks `g_core.dirty`, and fires
`EV_PERSONA_CREATED` (a = ped, b = slot).

**Every ensure call site in the tree** (the generation triggers):

| # | Site | Trigger |
|---|---|---|
| 1 | core.cpp:576 (`H_PersonaEnsure`) | The API-bus handler (`PERSONA_ENSURE`, api.h:24) — the path external consumers and the self-test use |
| 2 | pullover.cpp:625 (`StopBegin`) | Every traffic stop, for the driver |
| 3 | ped_menus.cpp:62 (`ContactBindTo`) | Every Stop-The-Ped contact bind |
| 4 | custody.cpp:514 (`CustodyClaim`) | Every custody claim |
| 5 | backup_pursuit.cpp:3482 (`EmsScanPatients`) | Every registered EMS patient (up to `kEmsMaxPatients` = 8 per incident) |
| 6 | backup_pursuit.cpp:1640 (coroner work end) | The coroner body, to arm the autopsy report — a *transient* ensure (local index, retains nothing) |
| 7 | backup_pursuit.cpp:5298 (`PursuitStart`) | Pursuit suspect, as a fallback when the latch handed no slot |
| 8 | callouts.cpp:1308 (`kCoFxPersonaF0` plan step) | Callout scene build for chase-descriptor subjects (planned at callouts.cpp:1920, :1939, :1944, :1973) — the result is stored in the scene float (§3) |
| 9 | callouts.cpp:2419 (`CalloutPedSeed`) | Any callout subject seed query — the ID-check action (:2919) and the cite action (:2934). *Transient* (returns the seed, retains nothing) |
| 10 | callouts.cpp:3715 (threat-sweep fled leg) | A fled callout subject, to write the S9 wanted consequence |

Read-only lookups that deliberately do **not** create: the stop candidate
scan (pullover.cpp:369-372 — its comment states the rule: "targeting must
never create a record: the acquisition fan probes many peds and the pool
holds 16"), the DUI checkpoint candidate test (traffic_manager.cpp:2469),
and CompuTeLink's subject building (records_computelink.cpp:760, :774,
:782-784 — it lists existing pool members; it ensures nobody, not even the
officer).

### 1.4 Retention — what keeps a slot alive

Nothing active: retention is the *absence* of a free path. `used` is written
exactly once per slot (allocation) and never cleared; there is no
last-touched clock, no refcount, no existence sweep. A slot is therefore
retained from its first ensure until the process ends, regardless of whether
its ped despawned a minute or a second later.

### 1.5 Can any slot be reclaimed safely today?

**No — not by any rule the current code supports.** Two independent reasons:

1. **The despawn-before-generation leak is structural.** A slot reserved
   for a ped who despawns before the next generation pass can never
   generate (the loop's existence test never passes again) and can never be
   freed. It is dead weight for the rest of the session.
2. **Four of the six retainers read by raw index without re-validating the
   ped** (§3). The stop and contact accessors re-check `p.ped == <subject>`
   before trusting a slot (pullover.cpp:1157-1162, :1973-1976;
   ped_menus.cpp:85-89) — the in-code comment at StopCountStopped names the
   assumption outright: *"records are never recycled once used, so the check
   is belt-and-braces, not a load-bearing path"* (pullover.cpp:1149-1152).
   Custody's link, the EMS report loop, the pursuit's seed/wanted paths and
   the callout warrant guarantee check only `used`/`ready`/`seed != 0`. If
   a slot were freed and re-issued, those four would silently read — and in
   three cases *write* — the wrong person's identity (§3, right column).

---

## 2. Writer/reader census (exhaustive, current tree)

### 2.1 Writes to pool state

| Writer | Site | What it writes |
|---|---|---|
| `PersonaEnsureSlot` | core.cpp:113-116 | Slot reset, `used = true`, `ped` — **the only `used` write in the tree** |
| `GeneratePersona` | duty.cpp:332-345 | `seed`, `gender`, `firstIdx`, `lastIdx`, `license`, `wanted` (pre-overlay), `ready = true` — **the only `ready` write in the tree** |
| `RecOverlayPersona` | records_computelink.cpp:205-224 | At generation: `license`, `wanted`, `timesStopped`, `citations` copied *from* the durable record when one exists |
| `H_PersonaSet` | core.cpp:606-648 | API-bus field writes (`license`, `wanted`, `citations`, `timesStopped`, `identified`, `contraband`, `pullable`); requires `ready`; validates ranges first (Phase-2 fix, §6) |
| `H_PersonaSetPullable` | core.cpp:658-672 | `pullable`; does **not** require `ready` (documented orthogonality) |
| `RecSyncLiveCitations` | records_computelink.cpp:196-201 | `citations` re-derived from the seed's docket count after each filing |
| `StopCountStopped` | pullover.cpp:1153-1164 | `timesStopped += 1` (ped-revalidated), then `RecMirrorStops` syncs it to the durable record |
| STP cores via `SubjectPersona()` | ped_menus.cpp:859, :1837 | `identified = 1` (Ask ID); `citations += 1` (ticket issue — the G-09 path) |
| `PursuitWriteWanted` | backup_pursuit.cpp:5399-5404 | Live `wanted = 1` by raw index (checks `used && ready`, **not** ped) |
| Threat-sweep fled leg | callouts.cpp:3715-3729 | Live `wanted = 1` on a freshly ensured slot (checks `used && ready`) |
| Warrant guarantee | callouts.cpp:4072-4085 | Live `wanted = 1` by scene-float index (checks `used && ready`, **not** ped) |

### 2.2 Reads

By handle (`FindPersona`): the API handlers (core.cpp:599, :606, :658),
CompuTeLink subject building (records_computelink.cpp:760, :774, :824,
:899-901), the pullable checks (pullover.cpp:369, traffic_manager.cpp:2469),
custody naming fallback (custody.cpp:286). By seed (`RecLivePersona`,
records_computelink.cpp:184-189): citation sync, filing, court application,
pursuit wanted write. By raw index: the six retainers (§3). By full scan:
the generation loop (core.cpp:1965-1967) and CompuTeLink's pool listing
(records_computelink.cpp:782-784 — every `used && ready` persona is a
computer subject, including personas of long-despawned peds).

---

## 3. Reference ownership — the six retainers (his Q2)

Re-derived against the current tree (the G-13/G-10 work touched custody and
callouts since the triage; the retainer set is unchanged, two line numbers
moved). **No stored index can dangle today** — slots are never recycled, so
an index names the same persona all session. The hazard is the mirror
image: the persona may belong to a *despawned* ped (stale, never refreshed),
and a *recycled handle* inherits it whole (§5.4).

| # | Retainer | Stored as | Written | Dropped | Ped-revalidated at read? | If the slot were recycled, this retainer… |
|---|---|---|---|---|---|---|
| 1 | Traffic stop — `Pullover.personaSlot` (pullover.h:118) | `int32_t` in the stop struct | StopBegin (pullover.cpp:625) | StopEnd zeroes the struct (:1092) | **Yes** — `StopCountStopped` (:1157-1162) and `StopDriverPersona` (:1973-1976) check `used && p.ped == s.driver` | Degrades to unlinked: the check fails and the stop runs uncounted. **Safe** |
| 2 | STP contact — `ContactBind.personaSlot` (pullover.h:190) | `int32_t` in the bind struct | Bind (ped_menus.cpp:62) | `ContactClear()` (ped_menus.cpp:53) on rebind / Let Go / lapse | **Yes** — `SubjectPersona` (ped_menus.cpp:85-89) checks `used && p.ped == g_contact.ped` | Degrades to unrecorded. **Safe** |
| 3 | Custody — `CustodyEntry.personaSlot` (custody.h:40) | `int32_t` in the entry | Claim (custody.cpp:514) | Entry clear (:596) | **No** — `CustodyEntryLink` (custody.cpp:274-280) checks `used && ready && seed != 0` only | Copies the **wrong ped's seed/gender into the entry**; the booking then lands `arrests + 1` on the wrong durable record (custody.cpp:801-819). **Unsafe.** Note the index is only load-bearing until the link lands — afterwards the entry runs on its own `seed`/`gender` copies — so the exposure window is claim→link (normally one beat) |
| 4 | EMS patients — `EmsPatient.personaSlot` (backup_pursuit.cpp:2962) | `int32_t` per patient | Patient registration (backup_pursuit.cpp:3482) | Patient registry released at `EmsResetIncident` | **No** — the report loop (backup_pursuit.cpp:3800-3804) checks `used && pr.seed != 0` only | `RecEnsure`s the **wrong seed** — the EMS report touches the wrong durable person record. **Unsafe** (the patient ped is in the same struct; the check was simply never written) |
| 5 | Pursuit — `PursuitState.personaSlot` (backup_pursuit.cpp:5102) | `int32_t` + a copied `seed` | `PursuitStart` (backup_pursuit.cpp:5296-5302): handed the stop's slot (:1234 flee capture → `PursuitStartFromStop`, backup_pursuit.h:109) or ensured; seed copied out immediately | Pursuit end (state reset) | **No** — start copy, tick re-resolve (:6489-6492) and `PursuitWriteWanted` (:5401-5403) check `used`/`ready` only | Tick re-resolve silently adopts the **wrong seed**; the wanted write then marks the wrong live persona *and* the wrong durable record wanted. **Unsafe** |
| 6 | Callouts — scene `s.f[0]` via `kCoFxPersonaF0` (callouts.h:233) | **`float`** in the scene's shared fx array | Scene-build plan step (callouts.cpp:1308) | Scene end (scene state dies) | **No** — the warrant guarantee (callouts.cpp:4072-4078) checks range + `used && ready` only | Writes `wanted = 1` into the **wrong live persona** and `RecEnsure`s the wrong seed. **Unsafe.** Storage is also the weakest of the six: `f[0]` is untyped scene scratch other fx kinds write for other archetypes (callouts.cpp:1729, :1845); within the gated variants (A6 v0/v7/v16, stage 0) the plan wrote the slot there, but nothing tags the float as a slot. (Numerically the round-trip is exact — integers ≤ 2²⁴ are exact in float, so -1..16 survive losslessly; the hazard is semantic, not numeric) |

**Lifetime classification:** every reference is bounded by its owner's
lifecycle (stop, contact, custody entry, incident, pursuit, scene) — none
outlives its owner, and two retainers (#3 custody, #5 pursuit) additionally
copy the *seed* out, after which the durable half of their behaviour no
longer depends on the slot at all. Under the current no-reclaim rule all
six are sound. Under any future reclaim rule, #1 and #2 stay sound as
written; #3–#6 must gain the ped check (or a retainer scan) first.

---

## 4. Identity generation (his Q3)

### 4.1 The derivation map — field by field

From `GeneratePersona` (duty.cpp:330-348), with `h = abs(RoundToInt(x) +
RoundToInt(y))` at the ped's position **at generation time**:

| Persona facet | Seed-derived? | Rule |
|---|---|---|
| `seed` | — | `uint32_t(h)` (:334) |
| `firstIdx` | **Yes** | `h % 100` (:336); display name recomputed from the seed by `RecPersonName` (records_computelink.cpp:467-474) into 100-entry tables (names.h:50) |
| `lastIdx` | **Yes** | `(h / 100) % 100` (:337) |
| `license` | **Yes** | `h % 5 == 0 → 4` Suspended; else `h % 9 == 0 → 2` Expired; else 3 Valid (:338). Over the seed domain: 20% Suspended, 4/45 ≈ 8.9% Expired, ≈71.1% Valid |
| `wanted` | **Yes** | `h % 11 == 0 → 1` (:339) — ≈9.1% of seeds |
| Date of birth (display) | **Yes** | `RecDob` (records_computelink.cpp:480-485): year `2013 - (18 + seed % 50)`, month `(seed/7) % 12 + 1`, day `(seed/13) % 28 + 1` |
| `gender` | **No** | The ped's own (`IS_PED_MALE`, :335) |
| `identified` | **No** | Gameplay (Ask ID), starts 0 |
| `citations` | **No** (but seed-keyed) | Re-derived from the seed's durable docket (overlay :205-224; `RecSyncLiveCitations`) |
| `timesStopped` | **No** (but seed-keyed) | Counted live, mirrored to the durable record (`RecMirrorStops` :226-235) |
| `contraband`, `pullable` | **No** | Gameplay rolls / consumer opt-out |

All seed-derived facets are functions of the *same* `h`, so they are
perfectly correlated: everyone on one diagonal shares name, DOB, licence
state and wanted state simultaneously — there is no independent roll to
break the tie.

### 4.2 The collision domain — the math

Using the triage's gameplay bounds (map spawn coordinates, not an in-tree
constant — the tree defines no map bound): rounded x ∈ [-3700, 3700]
(7,401 values), rounded y ∈ [-3800, 8700] (12,501 values).

- Distinct sums: -7500 … 12400 → **19,901 seeds** for the entire map.
- Positions per seed form a **trapezoid**: rising 1 → 7,401 across
  s ∈ [-7500, -100], flat at **7,401 positions per seed** for
  s ∈ [-100, 5000] (5,101 seeds — 25.6% of all seeds holding 40.8% of all
  92.5M positions), falling back to 1 at s = 12400.
- Two independently placed peds share a seed with probability
  Σp² ≈ **6.4 × 10⁻⁵** — equivalent to a uniform domain of only ~15,600
  identities.
- Expected shared-seed pairs among n generated personas ≈ C(n,2) × 6.4e-5:
  n = 100 → 0.3; n = 200 → 1.3; n = 300 → 2.9; n = 500 → 8.0. That is
  under a *uniform-position* assumption; real play clusters in the city,
  whose sums sit on the plateau, so the practical rate is higher
  (inference — the clustering is gameplay knowledge, not source).
- The collision set is not just the 16 live slots: every new persona can
  also collide with any of the **40 durable records** already on the card
  from prior sessions, whose seeds persist (§5.1).

### 4.3 Where generation happens in gameplay (time-to-exhaustion)

Every stop, contact, custody claim, EMS patient, pursuit suspect and
callout subject seed-query reserves a slot (§1.3). Sixteen reservations is
not a long-shift milestone; it is the first busy hour — e.g. ten stops, two
contacts, one EMS incident with three patients and one callout subject
exhausts the pool with room to spare. From that point until the game
restarts, **every** new ped is unlinked (§7, scenario A).

### 4.4 RecEnsure — seed 0 and colliding seeds

`RecEnsure(seed, gender)` (records_computelink.cpp:156-182):
create-or-find by seed; on a full store it evicts the least-recently-touched
record with no pending cases, and returns -1 only when all 40 records hold
pending cases.

- **Colliding seed:** the second ped gets the **existing record** — find,
  touch, return. No merge logic exists or is needed; there is only ever one
  record per seed, and both peds' histories pool into it by construction.
- **Seed 0:** `RecEnsure` has **no seed-0 guard**. `RecFind(0)` returns -1
  by its own guard (:128), so `RecEnsure(0, …)` allocates a *fresh* durable
  slot with `seed = 0` **every time it is called** — a record no find, file,
  mirror or live-resolution path can ever reach (all guard on 0), which the
  loader then silently drops at the next boot (unpack skip, :66). Unguarded
  call paths that reach it with a live seed-0 persona: the generation
  overlay itself (`RecOverlayPersona`, :205-218 — every seed-0 generation
  burns one durable slot and saves the store), the threat-sweep fled leg
  (callouts.cpp:3720-3726 — also writes `wanted = 1` into the junk record),
  and the warrant guarantee (callouts.cpp:4077-4081). Guarded paths, for
  contrast: custody booking (custody.cpp:792, :809), the EMS report loop
  (backup_pursuit.cpp:3802), pursuit wanted (backup_pursuit.cpp:5405).

---

## 5. Collision consequences (his Q4)

### 5.1 What is durable, keyed by what

Two SD stores, both journaled A/B pairs in the settings folder:

- **Persons — LXP7** (`persons-a.bin` / `persons-b.bin`; `PersonsStore`,
  core.h:603-606; tag `0x4C585037`, store version 1): 40 records × 6 words
  in a 256-word image — seed, packed gender/wanted/**arrests**, licence,
  suspension months, timesStopped, LRU touch (pack/unpack,
  records_computelink.cpp:40-81).
- **Docket — LXP8** (tag `0x4C585038`, records.h:19): 48 cases × 5 words,
  **first word is the seed** (records_computelink.cpp:86-96) — citations
  (kind 0) and charges (kind 1) with fine, state, jail/suspension.

The pool itself stores nothing durable (§1.2). Everything persistent about
a person — licence state as amended by court, suspension months, wanted,
times stopped, arrest count, and every pending/decided case — hangs off
the seed alone.

### 5.2 Two peds, one seed — what they actually share

- **At generation:** identical name indices, DOB, licence and wanted
  (§4.1); then the overlay copies the *same* durable record's licence,
  wanted, timesStopped and docket-derived citation count into **both**
  live personas (records_computelink.cpp:205-224).
- **Afterwards:** a citation filed against ped A (`RecFileCitation(seed,
  …)`, :265-289) is a case on the shared record; ped B's live citation
  count re-syncs from that docket (`RecSyncLiveCitations`). A charge, a
  court outcome (suspension, revocation, jail) and a custody booking
  (`arrests + 1`, custody.cpp:801-819) all land on the one record. Court
  consequences are also applied to "the live persona when the person is
  in the world" — resolved by `RecLivePersona(seed)`, which returns the
  **first** ready persona with that seed (records_computelink.cpp:184-189):
  with both colliding peds live, the outcome lands on whichever the scan
  finds first, not necessarily the ped whose case it was.
- **Wanted writes are seed-symmetric:** pursuit-lost and callout-fled
  consequences write wanted to the live persona *and* the durable record
  (backup_pursuit.cpp:5399-5414; callouts.cpp:3715-3729), so either ped's
  escape makes both of them wanted men at the next encounter.
- **What they do not share:** the live `PersonaRec` itself (pool is
  handle-keyed) — session fields written *after* generation diverge
  (`identified`, `contraband`, and counters between sync points), until a
  seed-keyed sync (overlay, citation re-sync, mirror) pulls them back
  onto the record's values.

### 5.3 The seed-0 black hole

A ped generated on the x + y ≈ 0 diagonal (7,401 positions produce seed 0 —
the plateau includes it) gets a live persona whose durable half is
unreachable: citations and charges refuse seed 0 (records_computelink.cpp:
267-268, :292-293), mirroring skips it (:227), booking refuses it
(custody.cpp:792), `RecLivePersona(0)` is null (:185) — while the unguarded
`RecEnsure` paths (§4.4) burn one durable slot per seed-0 generation on a
record that can never be found and evaporates at the next boot's load.

### 5.4 The reverse leak: handle recycling

`FindPersona` trusts the handle alone (core.cpp:96-100). If a persona's ped
despawns and the engine recycles the handle for a *new* ped in the same
session, the new ped **inherits the old persona whole** — seed, name,
licence, wanted, citation count — with no regeneration (`ready` stays
true, so the generation loop never revisits the slot). If the handle is
recycled *before* generation, the slot instead generates for the new ped
at the new ped's position — while any retainer who ensured it for the old
ped and reads by raw index (§3, #3-#6) now holds the new ped's identity
against the old ped's context. Neither case is detectable by any check in
the tree; both are consequences of handle-equality being the pool's only
key. (No evidence in the tree about how often this port recycles handles
within a session — the exposure is stated as a code path, not a rate.)

### 5.5 The shared key space: plate-owner seeds

Persona seeds are not the only keys in LXP7. A vehicle record's owner is
keyed by `ownerSeed = PlateHash(plate)` (records.h:81; records_computelink
.cpp:537-543) — FNV-1a over the plate text (records_computelink.cpp:
510-514), full 32-bit range. ALPR and callout paths create and amend
durable person records under owner seeds (tools.cpp:242-249 — wanted /
licence written from an ALPR roll; callouts.cpp:2989-2990 — a citation
filed against a plate's owner). The store has no tag distinguishing the
two seed families: a plate whose hash landed in [1, 12400] would alias a
persona seed exactly. The probability is ~2.9 × 10⁻⁶ per plate —
negligible in practice, stated so the key space is described honestly:
persona↔persona collision is the operative defect; the shared space is an
architectural note, not a second finding.

### 5.6 Is position-seeded identity a feature?

**Fact (in-code design text):** continuity is the architecture's stated
intent. The overlay's comment: *"a durable record for this seed (a court
suspension, a citation history...) OVERRIDES the generated values — the
record store is the person's history and generation is only the first
sighting"* (duty.cpp:340-343; echoed records_computelink.cpp:202-204).
`RecPersonName`'s comment: the name *"rides on the same derivation the
persona pool uses, so a record reads identically in the computer and at
the car window"* (records_computelink.cpp:464-466). The plate-owner seed
is the same pattern for vehicles (records.h:81). Deterministic synthetic
identity — re-encounter the same key, resume the same history — is the
house design, because ambient peds on this port have no durable identity
of their own across despawn.

**Inference (labelled):** that *position* was chosen as the key *for* that
continuity (rather than for cheapness) is not stated anywhere. What the
source establishes is that the design wants *a* reproducible key; the
defect is that this key is this coarse (19,901 values, plateau-weighted)
and this total (every identity facet derives from it), not that a
synthetic key exists.

---

## 6. Interaction with the Phase-2 H_PersonaSet validation

`H_PersonaSet` (core.cpp:606-648) validates before assignment — licence
0..5 (Revoked included), wanted/identified strictly 0/1, counters
non-negative with no upper bound — per the contract documented in api.h:
42-56. That validation governs the **API bus only**. The pool's internal
writers never pass through it: `GeneratePersona` writes licence/wanted
directly (values 2/3/4 and 0/1 — inside the documented ranges by
construction), the overlay copies from the durable record (whose unpack
clamps licence to ≤ 5, records_computelink.cpp:71-78), and the direct
writers (`timesStopped += 1`, `wanted = 1`, `identified = 1`,
`citations += 1`) all produce in-range values by construction. No internal
writer can currently produce a value the handler would reject — but
nothing *enforces* that either; the contract is a bus-boundary rule, and
any future internal writer inherits no protection from it. Conversely,
`H_PersonaSet` requires `ready` (core.cpp:610), so the bus cannot amend a
reserved-but-ungenerated record — while internal seed-keyed paths
(overlay, syncs) routinely write ungenerated-adjacent state through the
record side. The two regimes are consistent today; the audit notes the
seam because a reclamation rule (§8) would create a third regime —
recycled records — whose field provenance none of the existing checks
describe.

---

## 7. Scenario traces

**A — Slot exhaustion on a long shift.** Sixteen ensures land through any
mix of §1.3's triggers. The 17th distinct ped's ensure returns -1 at every
site, and each consumer degrades *silently* (no Notify exists on any -1
path): the stop runs uncounted (pullover.h:118-121: *"the stop runs
uncounted"*; TimesStopped never increments, the ticket path has no persona
to file through), the contact runs unrecorded (pullover.h:190-193), the
custody entry's link never lands (`CustodyEntryLink` sees slot -1; the
prisoner is "Suspect" and `CustodyRecordReady` fails — custody.cpp:789-794),
EMS patients resolve no seed (report loop skips them,
backup_pursuit.cpp:3800), the pursuit carries seed 0 (its durable wanted
write is skipped), callout seed queries return 0 so the cite action files
nothing (`seed && idx` guard, callouts.cpp:2944) and the warrant guarantee
never fires (float holds -1). Nothing crashes; records and
identity-dependent behaviour simply stop for the rest of the session. A
game restart resets the pool (§1.2) — the degradation is session-bounded,
and invisible to the player except as missing history.

**B — Despawn-before-generation leak.** A ped is ensured (EMS patient at a
scene edge, a callout subject, a custody claim) and despawns before the
next core-tick generation pass — or is already gone in the same beat. The
slot sits `used && !ready` forever: the generation loop's existence test
can never pass (core.cpp:1965-1967). One of sixteen slots is permanently
dead for the session, indistinguishable in behaviour from scenario A
arriving one ped sooner. If the handle is later recycled, the slot
generates for the *wrong* ped (§5.4).

**C — Two peds, one seed (citation against A surfaces for B).** Ped A is
stopped at one end of a diagonal and ticketed: the citation files against
the shared seed (records_computelink.cpp:265-289) and A's live count
re-syncs. Ped B — a different person, anywhere on the same x+y diagonal,
possibly across the map — is later stopped: B's persona generates with
A's name, DOB, licence and wanted (duty.cpp:336-339), and the overlay
hands B A's timesStopped and citation count (records_computelink.cpp:
205-224). In CompuTeLink, B's record *is* A's record — same pending
cases, same suspension, same arrest count. If A's case goes to court
while both are live, the outcome may be applied to B's live persona
(§5.2, first-match resolution). **Yes: a citation filed against A
surfaces for B, by construction, at every surface the record is read.**

**D — Seed-0 ped.** A ped generated on the diagonal (§5.3): the persona
works live (name from the seed-0 indices — first name 0, last name 0),
and because `h % 5 == 0` and `h % 11 == 0` are both *true* for h = 0,
he generates with licence **4 Suspended** and wanted **1** — every
seed-0 ped is born a suspended, wanted driver — and then the overlay
immediately tries to file that into a durable record no path can ever
read back (§4.4), so the *next* seed-0 ped generates
the same way from scratch. Bookings, citations and charges against him
all refuse seed 0: he is, durably, a man with no record who is always
wanted and always suspended, and each of his sightings burns a durable
slot until the store's LRU ages the junk out.

---

## 8. Policy options — joint packages (his Q5)

Lifetime and identity interact in two places, stated once here: (i) any
seed change is a **boot-time** change only — retainers hold live seed
copies mid-session (custody entries, the pursuit), so no migration can
take effect inside a running session; (ii) slot reclamation *increases*
generation churn per session, which *increases* collision exposure —
adopting a lifetime fix without an identity position makes G-07
measurably worse, and adopting an identity fix without a lifetime
position leaves the pool exhausting at 16 regardless. The packages are
ordered smallest first. **No winner is declared.**

### Package A — Existence validation at reservation (lifetime, minimal)

`PersonaEnsureSlot` also refuses a handle whose entity does not exist
(~3 lines, core.cpp:108-121).
- **Fixes:** reserving slots for already-dead handles.
- **Does not fix:** the despawn-*after*-reservation leak (the window is
  one beat wide but real — scenario B survives), post-generation
  staleness, handle recycling, exhaustion, or any of G-07.
- **Migration:** none (pool is session-only; durable store untouched).
- **Risk:** negligible. This is the half the triage called "safe alone".

### Package B — Seed-0 guard (identity, minimal)

`RecEnsure` returns -1 for seed 0 (1-2 lines, records_computelink.cpp:
156), matching every other records path.
- **Fixes:** the durable junk-slot burn (one slot per seed-0 generation,
  plus a store save each time) and the junk wanted-writes from the sweep
  and warrant guarantee.
- **Does not fix:** seed-0 personas still generate as born-suspended,
  born-wanted (scenario D's live half — that is the *formula's* h=0
  corner, a separate question), and no collision or lifetime issue.
- **Migration:** none — seed-0 records are already dropped at load
  (unpack :66); existing cards carry at most evaporating junk.
- **Risk:** negligible. Callers already handle -1 (it is the
  store-full outcome).

### Package C — Ped-revalidation at the four undefended retainers (hardening)

Add the stop's own check (`p.ped == <owner's ped>`) at custody's link
(custody.cpp:274-280), the EMS report loop (backup_pursuit.cpp:3800-3804),
the pursuit's start copy / tick re-resolve / wanted write
(backup_pursuit.cpp:5299-5302, :6489-6492, :5401-5403), and the callout
warrant guarantee (callouts.cpp:4072-4078). ~2 lines per site.
- **Fixes:** nothing observable today — it converts four silent
  wrong-person reads/writes into degradations *if* slots are ever
  recycled. It is the precondition that makes Package D sound.
- **Does not fix:** any current behaviour (by design — under
  no-recycling the checks never fire).
- **Migration:** none. **Risk:** very low; each check mirrors an existing
  in-tree idiom.

### Package D — Lazy reclaim at allocation (lifetime, full)

When `PersonaEnsureSlot` finds the pool full, scan for a slot whose ped
no longer exists (`DOES_ENTITY_EXIST` false) and re-issue it (reset +
reserve). Optionally also reclaim never-generated dead slots
(`!ready && !exists`) before ready ones.
- **Fixes:** exhaustion (scenario A) and the leak (scenario B) — the
  pool stops being a countdown.
- **Does not fix:** handle-recycling inheritance for *live* handles
  (a recycled handle still matches `FindPersona` before reclaim is ever
  consulted), stale-but-existing peds (a ped who exists but is a
  hundred metres and twenty minutes gone keeps his slot — reclaim only
  fires on despawn), or any of G-07. Churn note: more generations per
  session → more collision exposure (§8 preamble).
- **Requires:** Package C first (or instead, a retainer scan at reclaim
  time — rejected as the primary shape here because retainer #6's float
  cannot be scanned reliably: `f[0]` is untyped scratch, so a scan
  cannot distinguish a live persona float from another fx value).
  Even with C, one honest residue: a retainer whose owner ped *also*
  changed (custody entry for a released prisoner whose slot was
  reclaimed mid-entry) degrades to unlinked rather than corrupting —
  the designed failure shape, but a behaviour change to note.
- **Migration:** none (session-only pool). **Risk:** medium — the
  change is small, the blast radius is every persona consumer.

### Package E — Identity widening with a migration bridge (identity, full)

Seed v2: mix an entity-stable discriminator into the derivation — the
only reproducible candidates in-tree are the ped's **model**
(`GET_ENTITY_MODEL` at generation) and finer position bits; e.g.
`seed = h * K + (modelHash % K)` or a hash of (h, model). `RecFind` /
`RecLivePersona` / filing resolve **v2 first, then v1** (dual-key read);
all writes go to v2; the LXP7 store version (core.h:603-606, currently 1)
bumps or carries both generations during a transition.
- **Fixes:** the collision domain grows by the discriminator's entropy
  (ped models number in the hundreds; even an effective ×50 takes the
  pair rate to ~1.3 × 10⁻⁶ and the n=500 expectation to ~0.16 pairs);
  seed-0 stops being special if the mix is nonzero-offset.
- **Does not fix:** collisions *within* a (diagonal, model) cell —
  two same-model peds on one diagonal still share everything; diagonal
  correlation of licence/wanted persists inside the cell. Lifetime
  (G-06) untouched.
- **Migration:** the bridge is the cost. Without it, **every existing
  LXP7 record and LXP8 case is orphaned**: old seeds become
  unproducible, so histories are unreachable (not deleted — the files
  sit intact and unread), and pending cases keep processing against
  orphaned seeds, writing outcomes no live ped can ever carry. With
  the bridge, old records stay *readable* and their histories keep
  surfacing — including their collisions — until they age out of the
  40-record LRU; new filings accrue to v2. Dual-key lookup touches
  every `RecFind`/`RecLivePersona` consumer (records, custody,
  callouts, pursuit, tools/ALPR display paths).
- **Risk:** medium-high. The formula is one line; the blast radius is
  the whole records surface plus every saved card in the field.

### Package F — Identity widening, clean break (identity, maximal)

Seed v2 as in E, no bridge; LXP7/LXP8 store version bumps and old
images are discarded at load.
- **Fixes / does not fix:** as E.
- **Migration:** a deliberate, total history reset on upgrade — every
  player's accumulated records, suspensions and pending cases are
  wiped by the key change. Stated plainly because that is what it is:
  the files are not corrupted, they are *abandoned*.
- **Risk:** the code risk is lower than E (no dual-key regime); the
  product cost is the entire installed base's history.

### Package G — Do nothing, document (accept as design character)

Ship neither side; record G-06/G-07 as accepted behaviour.
- **The honest rates:** slot exhaustion is not probabilistic — it is
  *certain* in any session that ensures 16+ peds (§4.3), i.e. most
  full shifts, with silent degradation thereafter (scenario A).
  Collisions run ≈6.4 × 10⁻⁵ per generated pair (uniform assumption;
  higher in city play), expect the first shared-seed pair within a few
  hundred generations, and shared *durable* history is forever once it
  happens (records persist across sessions). Seed-0 peds are
  born-suspended, born-wanted and record-proof (scenario D).
- **Migration:** none, ever. **Risk:** none to build; the cost is the
  behaviour above, accepted knowingly.

Packages compose: A and B are independent one-liners that close the two
*unconditional* defects (dead-handle reservation; seed-0 durable burn)
without touching either design. C is inert alone and enabling for D.
E/F are the only packages that change what a seed *means*, and both are
unnecessary for — and unaffected by — A/B/C/D.

---

## 9. Decision point

The source establishes: the pool never frees (fact), four of six
retainers trust raw indices (fact), the seed is one position sum driving
every identity facet (fact), records pool by seed across peds and across
sessions (fact), seed 0 is a black hole that also burns durable slots
(fact), and continuity-by-key is the design's stated intent (fact, §5.6).
What the source cannot establish is how much identity correctness the
mod should buy at what price. **His choice:**

- **A + B** if the unconditional defects should close and both designs
  otherwise stand (smallest possible scope; exhaustion and collisions
  remain, documented).
- **A + B + C + D** if slot lifetime should be fixed properly —
  reclaim with its hardening precondition — accepting the churn
  increase against the *current* seed.
- **E or F (with any of A-D)** if identity itself should change —
  E to carry existing players' histories across, F to reset them —
  accepting that collisions shrink but do not vanish, and that the
  diagonal's correlated licence/wanted character survives inside each
  (position, model) cell.
- **G** if the current behaviour is the design's accepted character,
  with §7's scenarios as the standing description of what that means.

No option is implemented by this audit. Whichever package is chosen
becomes its own scoped fix under a separate GO, with the accumulated
candidate (`83cae208…`) and `FEATURES.md`'s pin unchanged until the
final hardware gate.

---

*Audit method note: line citations were re-derived from the current tree
for every claim; the write census (§2.1) was re-run exhaustively (the
reclamation negative is a grep over all of `src/`, not a sampling); the
collision arithmetic (§4.2) is shown from the triage's coordinate bounds,
which are gameplay-map bounds — the tree itself defines no map bound,
and §4.2 labels the one place (city clustering) where an inference
replaces a source fact.*
