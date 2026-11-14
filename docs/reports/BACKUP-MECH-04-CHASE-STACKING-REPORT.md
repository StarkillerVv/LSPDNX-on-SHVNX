# BACKUP MECHANICS #4 — Pursuit chase-distance stacking

Candidate: **ed5539af** — SHA-256
`ed5539affb6051e8e07dd130626c7c1ee737091f340d084064deb3cf1c607b9d` ·
1,105,920 B · ModuleId `3bd42e63f2b1a73cd44ad3144600fc70b3bd6b64`

⚠ **Size collision:** 1,105,920 B is now **five-way** among delivered
NROs (`5956ab2c`, `d606691d`, `6ffcdd37`, `7cfbccdd` — the base — and
this candidate). The hash is the only identity. Verify the SHA-256
before copying to SD.

**Base discipline:** the untouched tree clean-built first and
reproduced `7cfbccddd4430de300d17539dcb201be880bfbef60b7feccf9c668ac59002812`
byte-for-byte before any edit. Badge stays v0.9.4. Items #1 (response
speeds), #2 (arrival ramp) and #3 (partner guard) are exactly as
built — the manifest diff against the `7cfbccdd` source ZIP is
exactly one file, `src/backup_pursuit.cpp`, and inside it the diff is
confined to the pursuit branch of `BackupSuperviseUnit` (two hunks:
the engage test + rank computation, and the follow call's distance
argument). The living note `BACKUP.md`'s pursuit-machinery row was
updated to match (documentation only — `BACKUP.md` is not in the
source ZIP, same as items #1/#2).

## What the code did before

In `BackupSuperviseUnit`'s `kBkEnroute` pursuit branch
(`src/backup_pursuit.cpp`), a joined pursuit unit hunted the seam's
suspect vehicle (`g_bk.pursuitVeh`, the shared primary) at 32 m/s
outside 32 m, and inside 32 m every joined unit issued the same flat
containment follow:

```cpp
TASK::TASK_VEHICLE_FOLLOW(u.driver, u.veh, g_bk.pursuitVeh, 30.0f,
                          786468, 12);
```

— 30 m/s, driving style 786468, **minimum distance 12 for every
unit**, so two or three joined units all crowded the same 12 m ring
on the suspect's bumper.

## The proposal and its counting rule

Proposal #4 (`BACKUP-MECHANICS.md`): "Give each joined unit an ideal
follow distance incremented **+15 m per cop** (LSPDFR+, PLUS-AI:128,
:147) instead of the flat 12 m min-dist. Gameplay: joined units
string out in convoy instead of bunching on the suspect's bumper."

The cited source (`EnhancedPursuitAI.cs`, readable on disk) fixes the
counting rule precisely:

```csharp
float distance = Distance(pursuitpeds[0], player) + 10f;   // :126
CopsInPursuitOrdered = cops ordered by DistanceTo(suspect); // :128
foreach (ped in CopsInPursuitOrdered) { distance += 15;     // :147
    SET_TASK_VEHICLE_CHASE_IDEAL_PURSUIT_DISTANCE(ped, distance); }
```

i.e. **per-unit indexed, ordered nearest-first by distance to the
suspect, recomputed continuously**; the player is not in the cop set
(the collection is AI police peds) and holds no assigned distance.

**Ambiguity, flagged, and the chosen reading.** The proposal's
one-liner alone does not say (a) whether the stack is per-unit
indexed or a uniform count for all joiners, or (b) what plays the
role of LSPDFR+'s base. The axis sections settle (a): axis 5 and the
PC census both describe LSPDFR+'s per-cop assignment in distance
order — a uniform distance would bunch the pack again at a farther
ring, defeating the proposal's own stated gameplay purpose — so the
stack is **per-unit indexed, nearest-first**. For (b), LSPDFR+'s
literal base (live player↔suspect distance + 10, pre-incremented so
even the nearest cop gets base + 15) is anchored to its *chase*-task
surface, where the anchor keeps AI behind the player; it does not
translate onto this tree's *follow* surface. The proposal names the
quantity being replaced — "the flat 12 m min-dist" — so **12 is the
base**: rank 0 (nearest joined unit) holds 12 m exactly as the
single unit does today, rank 1 holds 27, rank 2 holds 42. The first
joiner therefore does **not** add 15; each *additional* joined cop
ahead of a unit in the order adds 15 to that unit's distance. The
player's own car is not a backup unit and never counts.

## The change (one file, `src/backup_pursuit.cpp`)

In the same pursuit branch, before the follow/hunt choice:

- **Rank:** count of other joined ground pursuit units
  (`used && pursuit && state == kBkEnroute`, vehicle live, ground
  slots only — the air slot is supervised airborne and never enters
  this branch; a unit still loading holds no rank) strictly closer
  to `g_bk.pursuitVeh` than this unit, exact ties breaking to the
  lower slot so ranks are unique and stable. Recomputed every
  supervision beat (250 ms) from live positions — the follow was
  already re-issued every beat, so no state was added: a unit
  joining deepens the stack, a unit leaving (dismissed, freed, or
  reverted at pursuit end) contracts it on the next beat.
- **Distance:** `followDist = 12 + 15 × rank`, passed as
  `TASK_VEHICLE_FOLLOW`'s `FollowDistance` (int32_t per the SDK
  signature). With the ≤3 joined-ground cap the stack tops out at
  42 m.
- **Engage radius (necessary companion, flagged):** the follow
  branch previously engaged inside a flat 32 m. A 42 m follow
  distance can never be held inside a 32 m gate — the rank-2 unit
  would hunt to the gate, be told to keep 42 m, fall back out, and
  oscillate at ~32 m, and the +15 for the third cop would be dead
  code. The engage radius is therefore the unit's own stacked
  distance when that exceeds 32 m, and **exactly 32 m for ranks
  0/1, as before**. This changes no speed and no other radius: the
  hunt leg (32 m/s drive-to, re-tasked ≤ every 2 s, stop-range
  8.0f) and the follow speed (30 m/s) are byte-for-byte untouched.
  The post-pursuit revert drive-in below the branch is a park-point
  arrival, not a chase, and is not ranked.

**Multi-suspect (PUR-02):** target assignment is untouched — joined
units still hunt/follow the seam's shared `g_bk.pursuitVeh`
(primary), and ranks and distances are measured against that same
vehicle. This item changes distance only.

**Scope held:** hunt/follow speeds 32/30 unchanged; PIT, roadblock
and spike logic untouched (no shared code with this branch); the
arrival ramp (#2) never sees pursuit units (their branch breaks out
first, as before); the stop-queue follow in `pullover.cpp` is a
different system and untouched.

## Gates

- Fingerprint **5/5** · signature **PASS** · post-checks **PASS**
- Clean == incremental **byte-identical** (incremental recompiled
  exactly one unit: `backup_pursuit.cpp`)
- Host suite **160 passed / 0 failed** (unchanged — the suite covers
  the pure DLS decision functions, not the live backup pursuit
  path; stated plainly, the proof for this item is the hardware
  rows below)
- Census **115, unchanged** (Check 9 / Check1 10 / Check2 96 — no
  self-test call sites added, removed, or moved; the rank
  computation is straight-line code inside an existing call site)
- Manifest diff vs the `7cfbccdd` ZIP: identical 76-entry file
  list; contents differ in exactly **one file —
  `src/backup_pursuit.cpp`**; all 76 entries of the new ZIP verified
  byte-identical to the built tree

## Hardware proof rows (verdicts owed)

1. Start a pursuit, let **one** unit auto-join (or request one
   pursuit unit): it closes in and holds the **base ~12 m** follow
   behind the suspect, exactly as before this build.
2. Let a **second and third** unit join the same pursuit: the pack
   visibly **strings out in convoy** — nearest unit ~12 m back, the
   next ~27 m, the third ~42 m — instead of all three crowding the
   suspect's bumper.
3. Dismiss (or lose) one of the joined units mid-pursuit: the
   remaining units' follow distances **contract back** on the next
   beats (three units → two: 12 / 27; two → one: 12 alone).

## Deliverables (verified on disk)

- `~/workspace/lspdnx-ed5539af.nro` — SHA-256 above
- `~/workspace/lspdnx-src-ed5539af.zip` — SHA-256
  `2a6eacaca66be929387158529546940ab21f12ba50510eb667cc72e74f15f47f`,
  888,108 B, 76 files
- This report at `docs/BACKUP-MECH-04-CHASE-STACKING-REPORT.md`
  and at the tree root
