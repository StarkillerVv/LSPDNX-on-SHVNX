# G-06/07 Gate C-EMS — the Option (b) completion of Gate C's EMS site (2026-10-28)

**HEADLINE: Gate C's fourth site is now hardened, by the route he chose.**
Gate C (candidate 1498ab08) shipped three of its four sites and STOPPED on
EMS: `EmsPostReport` reads a retained persona slot, but `EmsLoadPatient`
deliberately zeroes the patient entry's `ped` at the transport handoff, so
the briefed owner check would have refused every transported patient. His
ruling chose Option (b) — capture the owning ped at registration, validate
against the captured handle at report time. This candidate implements
exactly that, in `backup_pursuit.cpp` only: one new struct field, one stamp
at the single ensuring registration path, one added conjunct at the report
read. No reclamation, no Gate D work, no other change.

Candidate (stacked on Gate C): **2a6aeb58**
Stack: … + G-10 fix (83cae208) + Gate A (6e689ea5) + Gate B (3a5bc245) +
Gate C three-site (1498ab08) + Gate C-EMS = **2a6aeb58**.
FEATURES.md NOT touched.

- NRO: `lspdnx-2a6aeb58.nro`, 929,792 B,
  SHA-256 `2a6aeb58b9cbc0f5ac7d7976b2cd92e36fe161f3680e9f69df4491d29d9a08ea`,
  ModuleId `44112079a76ecc48d2e9301aea55bb1af3dbe2dc`.
- Source ZIP: `lspdnx-src-2a6aeb58.zip` (66 entries — the identical entry
  set to the 1498ab08 ZIP — integrity-tested),
  SHA-256 `5850279d602a9bcc091c9ac45c8552a220ff967396d5a56671413f34afe8de5c`.
- Incremental build: exactly **1 unit** recompiled (backup_pursuit.cpp).
  Clean `./build.sh` byte-identical (`cmp` direct). Fingerprint audit 5/5
  and signature audit PASS on both runs; post-checks PASS.
- Census (`.campaign/split/census.py`): 167 → **167** (delta 0, §6).
  TASK_ARREST_PED census: **0**. Tests NRO restored
  (`82d2bda5f719d035e1f467a94ddb9ad44f3e7c35017d5b7621f0102a40e9dcf3`).
- Touched files: **backup_pursuit.cpp only.** 48-file src manifest:
  exactly 1 hash changed (§7). selftest.cpp / selftest.h byte-identical.
- Self-test: **none added** — honest label, §6. passed=8 preserved by
  construction.

---

## 1. The exact diff (3 hunks, backup_pursuit.cpp only)

### Hunk 1 — the field (struct EmsPatient, :2953–2969)

```cpp
     int32_t personaSlot; // persona store slot (-1 = unlinked);
                          // the report resolves its seed
+    Ped personaOwner;    // the ped personaSlot was ensured for
+                         // (0 = never ensured); the report
+                         // validates the slot against it. Kept
+                         // separately because pat.ped is zeroed
+                         // at the transport handoff (Gate C-EMS)
 };
```

The field follows the struct's own convention: EmsPatient declares plain
fields with no member initializers, and every entry activation passes
through value-initialization (`p = EmsPatient{}` in EmsPatientRegister),
which zeroes it. "Defaults to zero" is therefore delivered by the struct's
existing mechanism — see §4; no initializer or clearing call was invented
for this field.

### Hunk 2 — the stamp (EmsScanPatients, :3486–3491)

```cpp
         // Link the persona: the report resolves its seed
         // and touches the durable person record. The owner
         // is stamped with the slot: pat.ped is zeroed when
         // the patient is loaded for transport, so the report
         // cannot validate the slot against it (Gate C-EMS).
         pat.personaSlot = PersonaEnsureSlot(p);
+        if (pat.personaSlot >= 0) pat.personaOwner = p;
```

The stamp and the slot assignment are one act, at the only ensuring
registration site in the tree (§2): the owner is recorded exactly when a
slot was successfully ensured, from the same ped `p` the ensure consumed.
A failed ensure (slot −1) leaves the owner 0 — "no slot ensured ⇒ owner
stays 0" holds literally.

### Hunk 3 — the report conjunct (EmsPostReport, :3809–3813)

Before:

```cpp
        if (!pat.used || pat.personaSlot < 0) continue;
        const PersonaRec& pr = g_core.personas[pat.personaSlot];
        if (!pr.used || pr.seed == 0) continue;
        RecEnsure(pr.seed, pr.gender);
```

After:

```cpp
        if (!pat.used || pat.personaSlot < 0) continue;
        const PersonaRec& pr = g_core.personas[pat.personaSlot];
        if (!pr.used || pr.ped != pat.personaOwner ||
            pr.seed == 0)
            continue;
        RecEnsure(pr.seed, pr.gender);
```

The owner term is ADDED to the site's existing conditions and sits before
the seed term in evaluation order: on a mismatch the patient is skipped
before the slot's seed is ever consumed and `RecEnsure` never runs — the
pre-existing skip outcome for an unlinked or seedless patient. Nothing
existing was removed or weakened. The comparison is against the captured
historical handle only: **no entity-existence check was introduced
anywhere** — the original ped may legitimately have been transported or
deleted by report time; existence is irrelevant to what this check
detects (a slot reassigned to another owner).

## 2. Registration-path census (his stop rule: not triggered)

Every path that registers an EmsPatient or assigns a personaSlot,
re-derived from the tree (all `EmsPatientRegister` call sites, all
`pat.personaSlot` / `p.personaSlot` writes, all `PersonaEnsureSlot` calls
in the file):

| Path | Registers? | Ensures a slot? | personaOwner |
|---|---|---|---|
| Scene scan — EmsScanPatients (:3480 register, :3490 ensure) | yes, per classified candidate (treat + dead classes alike) | **yes — the only ensuring path** | stamped from `p` in the same act (hunk 2) |
| Player-patient branch — EmsScanPatients (:3502) | yes, `kEmsClsTreat`, `isPlayer = true` | **no** — the branch never calls PersonaEnsureSlot | stays 0; slot stays −1 → the report skips on `personaSlot < 0`, exactly the pre-C unlinked behaviour |
| Coroner-adjacent flows | no patient registration exists | the coroner work-end ensure (:1640) is a transient fresh ensure consumed in its own block (Gate C report §3); EmsBeginClearing's body pick reads `pat.ped` only and assigns no slot | n/a |
| EmsPatientsSelfTest (:4800–4816) | local fixture array only | no | 0 via `EmsPatient{}`; fixture behaviour unchanged |

Completeness evidence: `personaSlot` writes for patient entries exist at
exactly two lines — :2984 (register's `= -1`) and :3490 (the scan ensure).
`PersonaEnsureSlot` is called at exactly three lines in the file — :1640
(coroner transient), :3490 (EMS scan), and the pursuit's :5306 (not a
patient path). **No registration path ensures a slot in a way the stamp
cannot cover; invariant 1 is satisfiable on every path, so the stop rule
did not fire.**

One boundary, stated for the record: the player patient is *unlinked by
design* in the current code (no ensure in his branch) — C-EMS preserves
that; it does not add an ensure for the player. If the player branch ever
gains an ensure, the stamp rule in hunk 2's shape must be applied there
too; nothing in this diff pre-empts that future change.

## 3. His three invariants, established

### Invariant 1 — REGISTRATION: every successfully retained persona slot has its matching historical owner recorded

The scan path is the only path that retains a slot (§2), and hunk 2 stamps
`personaOwner = p` under the same condition (`personaSlot >= 0`) and from
the same ped value the ensure consumed. There is no interleaving: the
tick is single-threaded and the two statements are adjacent. Conversely,
every entry with `personaSlot >= 0` arrived there via this act — the only
other slot write is register's `= -1`. Slot ≥ 0 ⟹ owner == the ensured
ped, always.

### Invariant 2 — TRANSPORT: clearing pat.ped does not invalidate the owner; transported patients keep their existing report behaviour

Trace, for a transported patient (the flow that stopped the original
Gate C site):

1. **Register** (EmsScanPatients :3480): entry value-reset, `pat.ped = p`,
   slot −1, owner 0.
2. **Ensure + stamp** (:3490–3491): slot = PersonaEnsureSlot(p) ≥ 0;
   `personaOwner = p`. Pool fact (Gate C report §4): a slot's `ped` field
   is written once, at allocation, with the ensured ped, and FindPersona
   returns a slot only on an exact handle match — so
   `personas[slot].ped == p` from this moment.
3. **Treatment → load** (EmsLoadPatient :3537): state → kEmsPatLoaded,
   patient seated into the ambulance or vanished per the existing
   handoff, then :3564 `pat.ped = 0; // the unit's registry frees the ped
   now` — **unchanged by this diff.** `personaSlot` and `personaOwner`
   are not touched by the load path (full-file grep: :3564 is the only
   post-registration `pat.ped` write; personaOwner has exactly three
   references in the file — declaration :2964, stamp :3491, report read
   :3811).
4. **Report** (EmsPostReport :3809): `used` ✓, slot ≥ 0 ✓, `pr.used` ✓,
   `pr.ped == pat.personaOwner` — both sides are the original handle `p`
   (the slot is never recycled under today's rules, so its `ped` field
   still holds `p`) → the conjunct passes, the seed check runs as before,
   `RecEnsure(pr.seed, pr.gender)` proceeds **exactly as pre-C**. The
   Notify lines, the treated/transported/deceased counts, the EV_EMS
   journal payload, and the `RecPersonsSave` trigger are all outside the
   per-patient loop's condition and untouched.

The same trace covers the non-transported classes: treated patients
(state Done, `pat.ped` never zeroed — the comparison passes on the
retained owner, which equals the live handle), dead-class patients (state
Left at registration; slot + owner stamped identically; the report
includes them as before), waiting/resolved patients (same stamp), and
the player patient (no slot — skips at `personaSlot < 0` before the owner
is ever consulted, the pre-existing unlinked outcome). **Newly reachable
refusals in normal flow: none.**

### Invariant 3 — REASSIGNMENT: if Gate D later reuses the slot for another ped, the report refuses the mismatched identity without writing to the wrong durable record

Hypothetical, under a future recycling allocator: the patient's slot is
reassigned to ped Q ≠ personaOwner; the slot's `ped` field now holds Q.
At the report, `pr.ped != pat.personaOwner` fires before the seed term is
evaluated and before `RecEnsure` — the patient is skipped for the
identity-dependent operation, `RecPersonsSave` is not triggered by this
patient (`any` stays as the other patients leave it), and no durable
person record is created or touched for the wrong identity. Every other
report element — the counts, the Notify lines, the EV_EMS payload, the
other patients' records — proceeds exactly as it does today for a
seedless patient. Live-persona degradation and durable-record degradation
are the same single refusal here, because the report's only persona use
is this one read.

## 4. Reset hygiene — the existing mechanisms only (addendum requirement)

No new cleanup mechanism, no extra clearing call sites: `personaOwner`
is cleared exclusively by the struct's pre-existing reset behaviour.
Every patient-entry reset/reuse path, enumerated:

1. **Program start:** `g_ems` is a static global; the patients array is
   zero-initialized — every owner starts 0.
2. **Activation / reuse — the only path:** `EmsPatientRegister` (:2981)
   executes `p = EmsPatient{};` (whole-struct value-initialization, which
   zeroes personaOwner with every other field) before stamping any field.
   Proof this is the sole activation path: the only `used = true` write
   to a patient entry in the file is :2982, inside this function (the
   other `used = true` writes at :873/:4554/:4560/:4861–4886 are
   BackupUnit entries, a different struct).
3. **Retirements (pre-existing, unchanged):** EmsStartAt's sweep (:3397),
   EmsReleasePatient (:3266, invoked by EmsResetIncident for every used
   entry), and EmsUnloadAtHospital (:3773) set `used = false` only and
   clear no other field — the struct's existing retirement behaviour,
   which this diff does not alter. A retired entry's stale
   personaSlot/personaOwner can never be consumed: the field's sole
   reader (EmsPostReport :3809–3811) and every other patient consumer
   gate on `used` first, and a retired entry can become used again only
   through path 2, which value-resets it first. No stale owner can leak
   into a later incident's patient entry.
4. **Self-test fixture:** `arr[i] = EmsPatient{}` (:4798) — the same
   value-initialization mechanism.

**Persistence check (required by the brief):** EmsPatient / EmsState are
session-only incident state. The struct is declared inside
backup_pursuit.cpp and referenced outside it only through function
declarations (EmsPatientsSelfTest, EmsPatientOwned); no store, save, or
file-write path in the tree touches `g_ems` or the patient array (the
only persistence calls in the unit belong to other subsystems). The new
field changes no on-disk format.

## 5. What was deliberately preserved

- The `pat.ped = 0` transport handoff (:3564) — untouched, comment and
  all; this diff works *around* it by design, it does not "fix" it.
- The patient state machine (kEmsPat* transitions), the report counts
  (treated / transported / deceased), the EV_EMS journal payload, and the
  Notify wording — none of their code is in the diff's three hunks.
- The unlinked-patient behaviour (player branch; failed ensures):
  slot −1 / owner 0 → report skip, byte-for-byte the pre-C outcome.
- No entity-existence check added at report time or anywhere else.

## 6. Self-test decision + census

**No self-test check was added.** Honest label, same standard as Gate C,
G-10, the G-13 sibling, and G-05: the validation reads the live persona
pool against live incident state; no pure seam exists, and manufacturing
one (live-pool fixture writes) would widen the diff beyond the gate's
shape. passed=8 is preserved by construction — selftest.cpp
(`a3aed8dd14783f71ba6d426ec45bdb7c4b234e6d1b8e3522678dbf4d9aea0d2c`) and
selftest.h (`03aed6d71eb850e9585861aadc195f3ecd8681b0bd501fdfa5297e01b22b2b1a`)
are byte-identical to the 1498ab08 tree, and the EmsPatientsSelfTest
fixture's behaviour is unchanged (register on a local array; the new
field value-initializes to 0 exactly like every other field).

Census recount (`.campaign/split/census.py`): **167 → 167**. Itemised
delta: zero Check / Check1 / Check2 call sites added or removed
(Check 9 / Check1 10 / Check2 148).

## 7. Build identity + manifest

- `./build-inc.sh`: fingerprint audit 5/5, signature audit PASS;
  compiled exactly 1 unit (backup_pursuit.cpp); post-checks PASS.
- `./build.sh` (clean): same audits PASS; NRO byte-identical to the
  incremental output by direct `cmp`.
- NRO SHA-256 `2a6aeb58b9cbc0f5ac7d7976b2cd92e36fe161f3680e9f69df4491d29d9a08ea`,
  929,792 B, ModuleId `44112079a76ecc48d2e9301aea55bb1af3dbe2dc`.
- TASK_ARREST_PED census: 0. Tests NRO restored
  (`82d2bda5f719d035e1f467a94ddb9ad44f3e7c35017d5b7621f0102a40e9dcf3`).
- 48-file src manifest, before (1498ab08 tree) → after: exactly 1 changed:
  - backup_pursuit.cpp `c5e2ba57a2ae0a4a1c75bf31e069f9cf7df01e0e237a9180782563a5efd6f0ae`
    → `035f97bff7ff352e392c4630cad9ed6f7a7e392887d4025ec251e5378b7fe39f`
  - The other 47 src files (incl. core.cpp, custody.cpp, callouts.cpp,
    records_computelink.cpp, selftest.cpp) are byte-identical.
- Prior delivery files untouched on disk: `lspdnx-1498ab08.nro`,
  `lspdnx-src-1498ab08.zip` (`f1e2a943…`), `lspdnx-3a5bc245.nro`,
  `lspdnx-6e689ea5.nro` — hashes re-verified after delivery.

## 8. Hardware note + stacking + explicit statements

**Hardware:** C-EMS is inert in normal play by proof, not by a stageable
scenario — no hardware repro exists for a check that cannot fire under
the never-recycled pool, and none is claimed. The behaviour that must
remain identical, and the one observable surface, is a transported
patient's incident report (Notify counts + the durable record touch);
invariant 2's trace is the evidence. Gate C's EMS coverage is complete
only with this candidate stacked on 1498ab08.

**Stacking:** … + G-10 fix + Gate A + Gate B + Gate C (three sites) +
Gate C-EMS (the fourth site) = 2a6aeb58. With this candidate, all four
Gate C retained-index readers are hardened. FEATURES.md stays pinned to
71984a4b.

**Explicit statements:**
- **Gate D remains on HOLD until this candidate passes his review.** No
  reclamation logic, no `used=false` write on any persona slot, and no
  allocator change exists anywhere in this diff.
- **E/F remain on hold.** No seed formula change.
- **Recycled-handle inheritance is untouched.** FindPersona is unchanged
  (core.cpp byte-identical); C-EMS hardens the EMS retained reference
  only. A recycled handle can still inherit the old slot's persona at
  lookup time — the separate identity-lifetime hazard, unclaimed here as
  everywhere in Gate C.
