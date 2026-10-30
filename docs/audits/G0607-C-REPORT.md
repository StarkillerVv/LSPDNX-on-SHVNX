# G-06/07 Gate C — ped-owner revalidation at the retained-index readers (2026-10-28)

**HEADLINE — READ FIRST: Gate C ships THREE of its four sites. The EMS site is
STOPPED and NOT in the diff.** The brief's own stop rule fired on it: the EMS
retainer erases its owning ped before the read (every transported patient), so
the briefed check would refuse in the most legitimate flow there is. Shipping
it would have changed live behaviour; shipping a weakened form silently would
have overclaimed Gate C's coverage. The three implemented sites are complete
and provably inert. The EMS decision is laid out in §5 with three options —
it needs his ruling, and Gate D's EMS surface stays blocked on that ruling
regardless of the verdict on this candidate.

Candidate (stacked on Gate B): **1498ab08**
Stack: … + G-10 fix (83cae208) + Gate A (6e689ea5) + Gate B (3a5bc245) +
Gate C (custody / pursuit / callout only) = **1498ab08**.
FEATURES.md NOT touched.

- NRO: `lspdnx-1498ab08.nro`, 929,792 B,
  SHA-256 `1498ab08a73c38b23acde2876bf227c77885d44da6bf431658ac143760fed28b`,
  ModuleId `d52404a38db5015372d897254f8910457a14a1a4`.
- Source ZIP: `lspdnx-src-1498ab08.zip` (66 files, integrity-tested),
  SHA-256 `f1e2a943189e0c094e05e8ddd6454504f11bc142a38843966b122e9a05d512d4`.
- Incremental build: exactly 3 units recompiled (custody.cpp,
  backup_pursuit.cpp, callouts.cpp). Clean `./build.sh` byte-identical
  (`cmp` direct). Audits 5/5 PASS on both runs. Post-checks PASS.
- Census (`.campaign/split/census.py`): 167 → **167** (delta 0, §7).
  TASK_ARREST_PED census: **0**. Tests NRO restored
  (`82d2bda5f719d035e1f467a94ddb9ad44f3e7c35017d5b7621f0102a40e9dcf3`).
- Touched files: custody.cpp, backup_pursuit.cpp (pursuit hunks only — the
  EMS hunk is absent), callouts.cpp. Nothing else. 48-file src manifest:
  exactly these 3 hashes changed (§8).
- Self-test: **none added** — honest label, §7. passed=8 preserved by
  construction (selftest.cpp / selftest.h byte-identical).

---

## 1. What Gate C does

Four retained-index readers trusted a stored persona-slot index after
checking only used / ready / seed. Three of them now also require the slot's
recorded ped to equal the retainer's actual owning ped — the traffic stop's
own validation idiom (StopCountStopped, pullover.cpp:1158;
StopDriverPersona, pullover.cpp:1974; SubjectPersona, ped_menus.cpp:87) — so
that if a slot is ever recycled (Gate D), a stale reference degrades into a
pre-existing safe outcome instead of reading, booking, reporting, or marking
another person's identity. No existing check was removed or weakened at any
site; each ped term is ADDED to the site's existing conditions.

## 2. The three implemented sites — before / after

### Site 1 — Custody link (custody.cpp, CustodyEntryLink, :274–295)

Before:

```cpp
void CustodyEntryLink(CustodyEntry& e) {
    if (e.seed != 0 || e.personaSlot < 0) return;
    const PersonaRec& p = g_core.personas[e.personaSlot];
    if (p.used && p.ready && p.seed != 0) {
```

After (added: the `>= 16` range term on the early-out — idiom parity, see
§4 — and `&& p.ped == e.ped`):

```cpp
void CustodyEntryLink(CustodyEntry& e) {
    if (e.seed != 0 || e.personaSlot < 0 || e.personaSlot >= 16)
        return;
    const PersonaRec& p = g_core.personas[e.personaSlot];
    if (p.used && p.ready && p.seed != 0 && p.ped == e.ped) {
```

### Site 3 — Pursuit, all three raw-index reads (backup_pursuit.cpp)

Start seed copy (:5300–5308):

```cpp
-        if (ps.used) u.seed = ps.seed;
+        if (ps.used && ps.ped == u.ped) u.seed = ps.seed;
```

PursuitWriteWanted live write (:5410–5417):

```cpp
-        if (ps.used && ps.ready) ps.wanted = 1;
+        if (ps.used && ps.ready && ps.ped == u.ped)
+            ps.wanted = 1;
```

Tick re-resolve (:6505–6511):

```cpp
-        if (ps.used) u.seed = ps.seed;
+        if (ps.used && ps.ped == u.ped) u.seed = ps.seed;
```

All three sites already range-checked the slot (`>= 0 && < 16`); the owner
at every site is `u.ped`, the pursuit's suspect.

### Site 4 — Callout warrant guarantee (callouts.cpp, :4072–4092)

Before:

```cpp
            PersonaRec& ps = g_core.personas[slot];
            if (ps.used && ps.ready) {
```

After (owner resolved from the scene's stored role handles — Subject first,
Driver fallback, matching CalloutSubjectPed's precedence — then the added
conjunct):

```cpp
            PersonaRec& ps = g_core.personas[slot];
            Ped owner = 0;
            for (int32_t i = 0; i < 4 && !owner; ++i)
                if (s.roles[i] == kCoRoleSubject)
                    owner = s.peds[i];
            for (int32_t i = 0; i < 4 && !owner; ++i)
                if (s.roles[i] == kCoRoleDriver)
                    owner = s.peds[i];
            if (ps.used && ps.ready && ps.ped == owner) {
```

The gated variants and the role each one's build ensured into f[0]:
A6 v0 → Subject (callouts.cpp:1939 / :1944), A6 v7 → Subject (:1973),
A6 v16 → Driver (:1920). Why the owner is the RAW stored handle and not the
existence-filtered CalloutSubjectPed() resolver: §4.

## 3. Census completeness (addendum ¶1 — the stop rule was NOT triggered)

Every raw pool-index read in the tree was re-derived (all
`g_core.personas[...]` dereferences, all stored-slot consumers, all
FindPersona / RecLivePersona consumers), classified RETAINED vs TRANSIENT:

RETAINED, already defended (untouched, per the brief):
- pullover.cpp:1158 StopCountStopped — validates `p.ped != s.driver`.
- pullover.cpp:1974 StopDriverPersona — same idiom.
- ped_menus.cpp:87 SubjectPersona — validates against `g_contact.ped`.

RETAINED, undefended — the four named sites, complete set:
- custody.cpp CustodyEntryLink → Site 1 (implemented).
- backup_pursuit.cpp EMS report loop → Site 2 (STOPPED, §5).
- backup_pursuit.cpp pursuit start copy / tick re-resolve /
  PursuitWriteWanted → Site 3 (implemented, 3 reads).
- callouts.cpp warrant guarantee → Site 4 (implemented).

TRANSIENT (retain nothing; fresh ensure consumed in the same call/block):
- backup_pursuit.cpp:1641 coroner work-end report — `PersonaEnsureSlot(body)`
  ensured and read inside one block.
- callouts.cpp:2421 CalloutPedSeed — fresh ensure for the same ped.
- callouts.cpp:3717 threat-sweep fled leg — fresh ensure for the same ped.
- core.cpp allocation (:121–124) and generation scan (~:1975) — the pool
  machinery itself.
- selftest.cpp:205 / selftest.h fixture — test-only, ensures the player.

NOT retained-index reads:
- FindPersona consumers (core.cpp:607/614/666 API handlers, custody.cpp:286,
  pullover.cpp:369, records_computelink.cpp:768/782/832/907,
  traffic_manager.cpp:2469) — handle-keyed lookups; the hazard there is
  recycled-handle inheritance, explicitly out of Gate C's scope (§9).
- records_computelink.cpp:194 RecLivePersona and :786 CompuTeLink pool
  listing — seed-keyed full-pool scans, no stored index (G-07 semantics).
- ped_menus.cpp:1850 SubjectPersonaSlot() — exports the slot VALUE as an
  EV_TICKET journal payload; never dereferenced in-tree (the citation path
  reads through the defended SubjectPersona()).

**No fifth undefended retained reader exists.** The addendum's census stop
rule (any additional site → stop, do not expand the diff) was therefore not
triggered. The EMS stop in §5 is the brief's separate per-check stop rule
(a check that fires in a legitimate current flow), not a census expansion.

## 4. Inertness proofs (addendum ¶2 standard — stale references, invalid
handles, and state transitions traced, not just "never recycled")

Pool fact used throughout: a slot's `ped` field is written exactly once, at
allocation (core.cpp:124, stamped with the ped being ensured), and
FindPersona returns a slot only on an exact handle match. A slot ensured
for ped P therefore satisfies `personas[slot].ped == P` for its whole life
under today's rules.

**Custody.** `e.ped` and `e.personaSlot` are written together, once, at
CustodyClaim (custody.cpp:511–514: `e.ped = ped`,
`e.personaSlot = PersonaEnsureSlot(ped)`), and retired together at entry
clear (:593/:596). The link's callers (:402, :530, :790, :805) all run on
claim-owned entries. Invalid handles: slot −1 → the pre-existing early
return; slot ≥ 16 is unreachable (PersonaEnsureSlot's return contract) —
the added range term is idiom parity with zero behavioural delta.
State transitions: CustodyPresentSelfTest pokes entry ped/state wholesale
but never calls the link and restores the entry before returning; the tick
is single-threaded, no interleaving. **Newly reachable refusals: none.**

**Pursuit (×3).** `u.ped` and `u.personaSlot` are each written exactly
once, in PursuitStart (:5294/:5296/:5298), and never overwritten for the
pursuit's life (the state is replaced wholesale only at pursuit end).
Stop handoff: PursuitStartFromStop passes `s.driver` and `s.personaSlot`;
the slot was ensured for that same driver at StopBegin (pullover.cpp:625)
and `drv` is captured from `s.driver` at the flee conversion
(pullover.cpp:1232) — same ped by construction, no substitution point.
Callout entry passes −1 (ensured inside, for the same ped). The self-test
calls PursuitStart(0, 0, −1), which refuses on `!ped` before any persona
read. Bail / arrest / death transitions never rework `u.ped` or
`u.personaSlot`. **Newly reachable refusals: none at any of the three
reads.**

**Callout.** For the gated variants the PersonaF0 build fx writes
`s.f[0] = PersonaEnsureSlot(Ped(h))` (callouts.cpp:1307–1308) where
`h = s.buildHandles[fx.target]` (:1267) is the spawned handle of the
subject step (v0/v7) or driver step (v16), and CalloutRegPed registers that
same handle under `s.roles` at spawn (:211–213) — one spawn, one handle,
both records. Role handles are written at spawn registration and cleared
only at scene teardown; the scene struct is wholesale-reset between scenes
(`s = CalloutScene{}`, :864/:2286/:4490), so no f[0] or role survives into
another scene. The only other f[0] writers (:1729 A4 MVA v0 build,
:1845 A5 v3 build) belong to other archetypes, in whose scenes the
A6-gated guarantee never runs. **Design choice disclosed:** the owner is
the scene's RAW stored role handle (the threat sweep's raw-scan shape at
:3667), NOT CalloutSubjectPed() / CalloutRolePed() — those resolvers are
existence-filtered, so under the addendum's standard they would create a
newly reachable refusal: subject despawns between build and the guarantee
tick → resolver returns 0 → check fails → the guarantee would stop firing
where it fires today. The raw-handle comparison has an exactly empty
divergence set: it fails only when the slot is not the subject's own
(future recycling or a foreign f[0]) — the cases Gate C exists for. If no
role resolves (unreachable in the gated variants), owner stays 0 and the
check fails closed. **Newly reachable refusals: none.**

## 5. Site 2 — EMS report loop: STOPPED (not in the diff)

Site: EmsPostReport (backup_pursuit.cpp:3799–3805) reads
`g_core.personas[pat.personaSlot]` to RecEnsure each reported patient's
seed into the durable store.

The flow that defeats the briefed check, traced:
1. Registration (backup_pursuit.cpp:3482) ensures the slot for the
   patient's ped immediately after EmsPatientRegister stores that ped in
   `pat.ped`. At this moment `personas[slot].ped == pat.ped` holds.
2. **EmsLoadPatient (backup_pursuit.cpp:3555) zeroes `pat.ped` for every
   transported patient** — `pat.ped = 0; // the unit's registry frees the
   ped now` — while the entry keeps `used`, its state, and `personaSlot`.
   The retainer deliberately erases its owning handle at the transport
   handoff.
3. EmsPostReport runs at incident end over ALL used patients, transported
   included — by design: a transported patient's durable record is part of
   the report ("each patient's durable person record ensured and
   touched", :3770).

At read time, for every transported patient, `personas[slot].ped` is the
original handle and `pat.ped` is 0. The briefed validation
(`pr.ped == pat.ped`) would skip every transported patient from the
report — a live behaviour change in the most legitimate flow there is.
Under the brief's stop rule ("if a check would fire in a legitimate
current flow, STOP and report instead of shipping a check that changes
live behaviour"), the EMS hunk is NOT in this diff. No in-site completion
exists: the patient struct holds no second copy of the handle, and the
report resolves the seed live (there is no copied seed to neutralize —
the defect is the erased owner, not a stale copy).

Options for his decision (none implemented):
- **(a) Validate where the handle survives:** add the ped check guarded by
  `pat.ped != 0`. Inert today; protects dead / treated / waiting patients;
  leaves transported patients' slots unvalidated at the report.
- **(b) Capture at registration:** store the ensured ped in a new
  EmsPatient field at :3482 and validate against it at the report.
  Complete coverage; a struct change plus two writes — beyond the briefed
  hunk's shape.
- **(c) Leave the read, burden Gate D:** keep the report as-is and write
  D's reclaim rule to never reclaim a slot referenced by a live EMS
  patient entry (the erased-handle class is then safe by reclaim
  exclusion, not by validation).

**Consequence, stated plainly:** until he rules, the EMS report surface is
NOT Gate-C-hardened. If (a) or (c) is chosen, a known sub-case remains
open by design and must be carried into Gate D's own record. Gate D must
not treat this candidate as EMS coverage.

## 6. Degradation mapping + live/durable separation (addendum ¶3)

Every implemented failure lands in a pre-existing safe outcome:

| Site | On mismatch | Pre-existing outcome it equals |
|---|---|---|
| Custody link | link does not land; no seed/gender copy | slot −1 / ungenerated persona today: CustodyRecordReady false, booking refused |
| Pursuit start copy | `u.seed` stays 0 | persona absent at start (existing no-persona degradation) |
| Pursuit re-resolve | `u.seed` stays 0; nothing copied | persona seed never lands (existing) |
| PursuitWriteWanted | live `ps.wanted` write skipped | slot absent today; the durable half is separately guarded by `u.seed` |
| Callout guarantee | guarantee does not fire (no live write, no RecEnsure), stage stays 0 | `!used` / `!ready` no-fire today |

**Copied-seed rule, answered per site (his named scenario first):**
- *Pursuit:* the durable consumers of the copied seed are PursuitFileCharge
  (backup_pursuit.cpp:5385–5393, `if (!u.seed)` guard, then RecFileCharge)
  and PursuitWriteWanted's durable half (:5405+, `if (u.seed)`). Both copy
  points — start (:5308) and tick re-resolve (:6511) — now validate in the
  same condition that performs the copy, so a rejection copies nothing.
  The re-resolve runs ONLY while `u.seed == 0`; a rejection therefore
  leaves `u.seed == 0` and both durable consumers keep skipping. There is
  no path where an earlier copy survives a rejection: if the start copy
  landed, `u.seed != 0` and the re-resolve never runs; and the landed copy
  was itself taken under validation from the suspect's own slot — after
  the copy, `u.seed` is a value, not a reference, so a later slot
  recycling cannot mutate it into another person's seed. The LIVE half of
  WriteWanted (the slot dereference) re-validates at write time.
  Live and durable degradation are therefore independent and both safe.
- *Custody:* the copy (seed + gender into the entry) lands only inside the
  validated branch. `e.seed` is zeroed at every claim (custody.cpp:515)
  and written nowhere else; the consumers (CustodyRecordReady →
  RecEnsure(e.seed); CustodyBookRecord → the arrests+1 durable write) are
  gated on the landed copy, and BookRecord carries its own
  `if (seed != 0)` fence. A rejection means the copy never happened in a
  fresh entry — there is no earlier copy to outlive it. No booking
  (custody.cpp:801–819) can run off a mismatched slot.
- *Callout:* no copy exists; the seed is read live inside the validated
  branch and RecEnsure sits in the same branch.
- *EMS (stopped):* no copy exists either — the report resolves live. Its
  gap is the erased owner handle (§5), not a copy-lifetime defect.

## 7. Self-test decision + census

**No self-test check was added.** Honest label: the three implemented
validations read the live persona pool and the live scene state; there is
no pure seam. Manufacturing one (a shared pool-reading helper plus
fixture writes to the live pool) would widen the diff beyond the gate's
shape — the same call as G-10, the G-13 sibling, and G-05. The checks are
coverage for a future state (Gate D recycling), not behaviour exercisable
today.

Census recount (`.campaign/split/census.py`): **167 → 167**. Itemised
delta: zero Check / Check1 / Check2 call sites added or removed.
selftest.cpp SHA-256 `a3aed8dd14783f71ba6d426ec45bdb7c4b234e6d1b8e3522678dbf4d9aea0d2c`
and selftest.h `03aed6d71eb850e9585861aadc195f3ecd8681b0bd501fdfa5297e01b22b2b1a`
— byte-identical to the 3a5bc245 tree. Boot headline **passed=8** preserved
by construction.

## 8. Build identity + manifest

- `./build-inc.sh`: fingerprint audit 5/5, signature audit PASS;
  compiled exactly 3 units (custody.cpp, callouts.cpp, backup_pursuit.cpp);
  post-checks PASS.
- `./build.sh` (clean): same audits PASS; NRO byte-identical to the
  incremental output by direct `cmp`.
- NRO SHA-256 `1498ab08a73c38b23acde2876bf227c77885d44da6bf431658ac143760fed28b`,
  929,792 B, ModuleId `d52404a38db5015372d897254f8910457a14a1a4`.
- TASK_ARREST_PED census: 0. Tests NRO restored
  (`82d2bda5f719d035e1f467a94ddb9ad44f3e7c35017d5b7621f0102a40e9dcf3`).
- 48-file src manifest, before (3a5bc245 tree) → after: exactly 3 changed:
  - custody.cpp `1d3985b416730fcd590dc14796c5948953685cfa13f56de78f17203e3a89cd85`
    → `9dd2768665165c100c2a4986ef714f8d48b6618d2f6bf597f6956f52572ce2c4`
  - backup_pursuit.cpp `56845d432f0ae2191f4fa95bc0421a7af49437de291c0217c85717a382c88f68`
    → `c5e2ba57a2ae0a4a1c75bf31e069f9cf7df01e0e237a9180782563a5efd6f0ae`
    (pursuit hunks only — diff-verified, no EMS lines touched)
  - callouts.cpp `f7a2854f8cc41304a5a39bafdc355ebff1712107585778c6f2c65402892af547`
    → `a261d63c2547c8363e8734d47cd7aa9040a40d1f1247e224912c9f4cf8c8b838`
  - The other 45 src files (incl. core.cpp `db633c81…`,
    records_computelink.cpp `b6f20b4f…`, selftest.cpp `a3aed8dd…`) are
    byte-identical.
- Prior delivery files untouched on disk: `lspdnx-3a5bc245.nro`,
  `lspdnx-src-3a5bc245.zip` (`5a6e22de…`), `lspdnx-6e689ea5.nro` — hashes
  re-verified after delivery.

## 9. Hardware note + stacking + what this does NOT do

**Hardware:** Gate C's three implemented sites are inert in normal play by
proof, not by a stageable scenario — there is no hardware repro for a check
that cannot fire under the never-recycled pool, and none is claimed. Their
evidence is this source-level review; their purpose is to unlock Gate D.
The EMS stop, by contrast, is a normal-play fact (every transported
patient in every EMS incident) and needs no hardware run to be real.

**Stacking:** … + G-10 fix + Gate A + Gate B + Gate C (3 of 4 sites) =
1498ab08. FEATURES.md stays pinned to 71984a4b.

**Explicit statements:**
- **Gate D remains blocked on his review of this candidate** — and, per
  §5, D's EMS surface remains blocked on his EMS ruling regardless of that
  review's outcome.
- **E/F remain on hold.** No seed formula change, no reclaim logic, no
  `used=false` write exists anywhere in this diff.
- **Recycled-handle inheritance is untouched by Gate C.** FindPersona
  itself is unchanged (core.cpp byte-identical); C hardens RETAINED
  references only. A recycled handle can still inherit the old slot's
  persona at lookup time — that remains the separate identity-lifetime
  hazard it was before this gate, and nothing here claims otherwise.
