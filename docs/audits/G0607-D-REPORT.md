# G-06/07 GATE D REPORT — Lazy persona-slot reclamation at allocation exhaustion

**Scope (his authorization, 2026-10-28):** Gate D of the A + B + C + D
sequence approved from `docs/G06-G07-DESIGN-AUDIT.md` (Package D) —
when `PersonaEnsureSlot` finds all 16 persona slots occupied, it may
re-issue a slot whose recorded ped no longer exists, preferring a
never-generated (`!ready`) dead slot, and fully reinitializes the
slot before assignment. Implemented alone, built alone, delivered as
its own attributable candidate, stacked on the Gate C-EMS candidate
`2a6aeb58…`, which remains the pre-D baseline (its delivery files are
untouched on disk, verified below). **Gate D is the first
NON-inert gate in the A–D sequence** — it changes behaviour by
design (§6). No seed-formula change, no durable-format change
(LXP7/LXP8 untouched), no pool-capacity change. `FindPersona` is
unchanged (§5). `FEATURES.md` untouched (still pins `71984a4b…`).

**Candidate (Gate D):**
`37a4d3488b42973f086fd5614cd5e4df653b5ee6f0e202403da6953c3375fe4f`
· 929,792 B · ModuleId `664b5e60a4e654e4992487924c7fc41b3e7a922b`
**Stack:** P1 + P2 + G-01 + G-02 + G-03 + G-04 + G-05 + G-13 +
G-13-sibling + G-13-stage-22 + G-10 + G-06/07-A + G-06/07-B +
G-06/07-C + G-06/07-C-EMS + **G-06/07-D**.
Nothing in this report is hardware-executed; runtime passage is
the weekend run (§9).

---

## 1. Lookup order (his addendum ¶1 — proven as its own item)

The reclaim passes sit at the END of `PersonaEnsureSlot`'s existing
control flow (core.cpp:132–177). Nothing ahead of them moved:

```
PersonaEnsureSlot(ped)
  (1) if (!ped) return -1;                              null refusal
  (2) if (FindPersona(ped)) return its slot;            EXISTING reservation
  (3) if (!DOES_ENTITY_EXIST(ped)) return -1;           Gate A refusal
  (4) free-slot scan: first !used slot → reserve, return
  (5) RECLAIM (new): snapshot used/ready/exists per slot →
      PersonaReclaimPick → on a pick, reset + reserve, return
  (6) return -1;                                        refusal preserved
```

Consequences, by construction:

- The reclaim block (step 5) is reachable **only** on the combined
  path *FindPersona miss → Gate A existence pass → free-slot scan
  empty*. An existing reservation returns at step 2, before any
  reclaim logic exists in the flow — reclaim can never displace,
  reset, or re-issue a slot that `FindPersona` would have matched.
- Gate A's refusal (step 3) stays ahead of reclaim symmetrically:
  reclaim never fires to serve a ped that does not exist.
- `FindPersona` itself is byte-identical code, still consulted
  first. Whatever `FindPersona` did before D — including its
  handle-only matching — it does identically now (§8 states the
  retained limitation in his terms).

## 2. The change (4 files; behavioural core in core.cpp only)

**core.cpp** — two additions:

(a) `PersonaReclaimPick` (core.cpp:112–124), a pure selection
helper in the campaign's established pure-seam shape
(`CustodyArrestClassify`, `EmsUnitOwned`): it reads only three
snapshot arrays and returns the slot to re-issue, or −1.

```cpp
int32_t PersonaReclaimPick(const bool used[16], const bool ready[16],
                           const bool exists[16]) {
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; i < 16; ++i) {
            if (!used[i] || exists[i]) continue;
            if ((pass == 0) == ready[i]) continue;
            return i;
        }
    }
    return -1;
}
```

Pass 1 takes the first used, dead, `!ready` slot; pass 2 the first
used, dead, ready slot; a slot whose ped still exists is skipped in
both passes.

(b) The reclaim block in `PersonaEnsureSlot` (core.cpp:150–176),
after the free-slot scan and before the final `return -1;`: it
snapshots the pool, calls the picker, and on a pick applies
**the same three reservation writes the fresh-slot path directly
above it uses** — whole-struct reset, `used = true`, ped stamp —
to the reclaimed index. The function's header comment gains the
reclaim clause ("…or the 16-record pool is full and no dead slot
can be reclaimed (Gate D)"), the same comment-maintenance shape
Gate A used.

**core_state.h** — the `PersonaReclaimPick` declaration beside
`PersonaEnsureSlot`'s (2 lines; needed for the self-test, exactly
the `CustodyArrestClassify`-in-custody.h precedent).

**selftest.cpp** — one Check2 over the picker's preference matrix
(§7).

**pullover.cpp** — comment-only (no code): `StopCountStopped`'s
header comment asserted "records are never recycled once used, so
the check is belt-and-braces, not a load-bearing path." Gate D
falsifies that sentence the moment it lands, so the comment now
states the check is load-bearing under reclaim. This is the single
deliberate extra beyond the allocator, flagged here rather than
folded in silently; a tree-wide grep confirms it was the only
"never recycled" invariant comment in `src/`.

## 3. Reinitialization field census (his addendum ¶3)

The reclaimed slot is reset by `g_core.personas[pick] =
PersonaRec{};` — the pool's own initialization idiom, the identical
statement the fresh-reservation path uses — *before* the
reservation writes (`used`, `ped`) run. Every `PersonaRec` field
carries an in-class initializer (core_types.h:11–24), so the
whole-struct assignment leaves exactly the never-used state:

| His category | Fields | State after reset |
|---|---|---|
| Previous owner's identity | `ped`, `seed`, `firstIdx`, `lastIdx`, `gender` | `ped` restamped to the new ped by the reservation write; `seed` 0, name indices 0, `gender` 0 — the old owner's seed and generated identity are gone |
| Generation state | `ready`, `used` | `ready` false (generation deferred to the core tick, exactly as a fresh reservation); `used` set true by the reservation write |
| Licence | `license` | 0 (None) until the new generation derives the new owner's |
| Wanted status | `wanted`, `identified` | 0 / 0 — no wanted flag or identification survives |
| Other persona data | `citations`, `timesStopped`, `contraband`, `pullable` | 0 / 0 / 0; `pullable` back to the fresh default `true` — the old owner's CAN_BE_PULLED_OVER opt-out does not carry over, by fresh-slot parity |

No field of the old identity survives. After the reset, the core
tick's generation pass (`p.used && !p.ready &&
DOES_ENTITY_EXIST(p.ped)` → `GeneratePersona`, core.cpp:1974–1975)
and the durable-overlay flow run on the reclaimed slot exactly as
on a fresh one — generation derives from the *new* ped's position
and record continuity stays keyed by seed (G-07's
continuity-by-key), untouched by D.

## 4. Exhaustion correctness

- **All 16 slots held by existing peds:** every `exists[i]` is
  true, both passes skip every slot, the pick is −1, the ensure
  returns −1. The pre-D refusal is preserved bit-for-bit on this
  path — no live slot is ever taken. The player is in this class
  permanently: the player exists, so the player's slot is never
  reclaim-eligible (and the player's ensure returns at the
  `FindPersona` hit in any case).
- **≥1 dead slot:** the first post-exhaustion ensure reclaims and
  succeeds. Preference is demonstrated by the pass structure in
  §2(a) and exercised by the self-test matrix (§7): `!ready` dead
  before ready dead, first index within a pass.
- **Laziness:** reclaim runs only inside `PersonaEnsureSlot`,
  only after the free-slot scan fails. No timer, no sweep, no
  eager pass anywhere — a dead slot keeps its old identity
  untouched until the moment a new reservation actually needs it
  (which is also why §5's stale reads keep working until then).

## 5. Retainer walk vs a reclaimed slot (his addendum ¶2 — all six)

Premise for every row: a slot can be reclaimed only after its
recorded ped stops existing, so a retainer whose owner is alive
and present can never lose its slot mid-interaction. Each row is
the corner that remains — the owner despawned while a reference
survived — and in every row the read now refuses on the Gate C
ped-owner validation and lands in that retainer's pre-existing
safe outcome. No row can attribute the new owner's data to the
old retainer.

| # | Retainer | Validation (unchanged by D) | Post-reclaim outcome |
|---|---|---|---|
| 1 | **Custody** — `CustodyEntryLink` (custody.cpp:286) | `p.used && p.ready && p.seed != 0 && p.ped == e.ped` | Mismatch → link never lands, `e.seed` stays 0 → `CustodyRecordReady` false → booking refused. Identical to the ungenerated / slot −1 outcome today |
| 2 | **Pursuit** — start copy (backup_pursuit.cpp:5319), tick re-resolve (:6522), `PursuitWriteWanted` live half (:5427) | `ps.ped == u.ped` at all three reads | Mismatch → start and re-resolve copy nothing (`u.seed` stays 0; charge filing and the durable wanted write keep skipping — no stale wrong-seed copy can form, the Gate C §6 result, preserved); the live wanted write is skipped. The pre-existing no-persona degradation |
| 3 | **Callouts** — warrant guarantee (callouts.cpp:4092) | `ps.ped == owner` (raw stored Subject/Driver handle) | Mismatch → guarantee does not fire: no live wanted write, no `RecEnsure`. The pre-existing no-fire outcome |
| 4 | **EMS** — incident report (backup_pursuit.cpp:3811) | `pr.ped == pat.personaOwner` (Gate C-EMS captured handle) | See the two sub-cases below |
| 5 | **Traffic stops** — `StopCountStopped` (pullover.cpp:1158), `StopDriverPersona` (:1974) | `p.ped != s.driver` refuses | Mismatch → the stop counts nothing and driver-persona reads return null — the pre-existing unlinked-stop behaviour (pool full at `StopBegin`). During a live stop the driver exists, so the slot is reclaim-ineligible outright |
| 6 | **Contacts** — `SubjectPersona` (ped_menus.cpp:87) | `p.ped != g_contact.ped` refuses | Mismatch → null persona; the ped menu degrades to its unlinked presentation, never the new owner's identity |

**Row 4, the EMS cases explicitly.** (a) *Entry retired before
reclaim:* the report already ran; the sole reader gates on
`pat.used`, and a retired entry is never read again — nothing
reaches the reclaimed slot. (b) *Live entry, slot reclaimed:* the
patient ped despawned mid-incident and a later ensure took the
slot; at report time `pr.ped` (the new owner) ≠ `pat.personaOwner`
(the captured patient handle), so the patient is skipped **before
any seed access and before `RecEnsure`** — no wrong-person durable
record, exactly the C-EMS Reassignment invariant operating as
designed; every other report element proceeds as for a seedless
patient today. *Transported patients:* `personaOwner` retains the
original handle independently of the `pat.ped = 0` handoff
(C-EMS, untouched by this diff). While the transported ped still
exists — in the unit, at the hospital — its slot is not
reclaim-eligible at all, so the normal transported report is
doubly protected; if the entity is gone and the slot was taken,
the mismatch refusal in (b) applies. Gate C-EMS's three invariants
(Registration, Transport, Reassignment) all survive D intact.

## 6. Behaviour-change disclosure — D is NOT inert

Gates A, B, C and C-EMS were proven inert: no check could fire in
legitimate current flow. **Gate D is the first gate in the
sequence that changes behaviour, deliberately and by design:**

1. **The 16-slot wall is gone.** After the pool first fills, a new
   ped whose ensure would previously have returned the silent −1
   now receives a reclaimed slot and, a beat later, a generated
   persona. Everything that silently degraded at exhaustion
   resumes for peds beyond the sixteenth: stops count, custody
   prisoners link and book, tickets file, EMS reports include
   their patients, pursuit/callout identity paths resolve.
2. **Slot indices are no longer session-stable once a reclaim
   occurs.** A slot index names whoever currently holds it.
   Historical event payloads that carry a slot value (e.g. the
   EV_TICKET slot export via `SubjectPersonaSlot`,
   ped_menus.cpp) refer to the slot's owner **at emission time**.
   The seed remains the durable key everywhere it was before;
   LXP7/LXP8 are untouched.
3. **Retainer degradation becomes reachable.** Pre-D, a retainer
   whose owner despawned kept reading the dead ped's stale
   persona indefinitely. Post-D, if that slot has been reclaimed,
   the retainer degrades to its unlinked outcome instead (§5).
   This is the design audit's Package D "honest residue," now
   live: degradation, never corruption.
4. **Generation churn increases.** More ensures succeed per
   session, so more personas generate — and G-07's per-generation
   seed-collision exposure accrues proportionally more often. The
   per-generation rate is unchanged; the count is not.

No other observable delta: reclaim is silent (allocation has never
logged or notified; D adds neither), no timing or tick changes, no
Notify added anywhere.

## 7. Self-test

One Check2 added — the seam is natural, not manufactured:
`PersonaReclaimPick` is a pure function of its three snapshot
arrays, in the exact shape of the G-13 `CustodyArrestClassify`
and G-04 `EmsUnitOwned` precedents. The check drives the
preference matrix: all-live pool → −1; one ready dead slot → its
index; an unready dead slot joining → preferred over the ready
one; an earlier unready dead slot → wins its pass; an unused slot
→ never eligible even with its ped gone; all ped
...[truncated 3072 chars]