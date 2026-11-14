# BACKUP MECHANICS #14 — docs corrections (the 8 registered disagreements)

**Candidate:** `e14a5b1edafd6d504604445e17154b25711cc4a590ac6c2a37ef8018a784c414`
· 1,114,112 B · ModuleId `58ed002e18fef43d0d0eef173c3e2848af867cdf`
**Base:** `e14a5b1e…` (item #12) — this item is **docs-only**, so
the candidate binary is **byte-identical to the base**: the
untouched tree was clean-built first and reproduced `e14a5b1e…`
byte-for-byte before any edit; after the edits the clean build
produced the same hash again, and the incremental build
compiled 0 units with no relink. The hash-named deliverables
on disk are therefore the same artifacts item #12 delivered —
that is the correct outcome for a docs correction, stated
plainly rather than dressed up as a new build.

⚠ **Size collision:** 1,114,112 B is **nine-way** among
delivered NROs (`52fe9d59`, `55b3ad46`, `57fd04ce`,
`5ce3e2d9`, `6be8ac43`, `86e42630`, `b67dc0ba`, `e9838608`,
and this candidate). The SHA-256 is the only identity —
verify it before copying to SD.

**No hardware proof rows for this item** — it changes no
code and no behaviour; there is nothing to prove on the
Switch. Source-implemented status of everything below is
unchanged from item #12.

**Scope discipline held:** no source file was touched
(`src/` and `tools/` diffed against the item-#12 source ZIP
before and after the edits: identical). Every edit is in the
living tree doc `BACKUP.md` (tree root). `BACKUP.md` is
**not** a member of the source package (the ZIP's 76 entries
are `src/**`, `tools/**` and the build scripts), so the ZIP
is likewise unchanged: identical manifest, and all 76
entries re-verified byte-identical to the current tree after
the edits.

**FEATURES pin:** the GitHub repo's FEATURES.md stays pinned
to baseline `71984a4b` until the final weekend hardware
acceptance. This item touched neither the repo nor the pin —
no push, no re-pin. The one registry item that names
FEATURES wording (#4) needed no FEATURES edit at all: the
code moved to the doc (see below).

## The registry

Source: the "Doc/code disagreements found" list collected at
the end of `~/workspace/lspdnx-parity-audit/mechanics-lspdnx.md`
(Pass B census, 2026-11-13). Rule applied per item: the code
is the shipped behaviour; a doc describing
intended-but-unbuilt behaviour is the wrong side. Two items
had already been resolved on the **code** side by earlier
programme builds (#1 and #3) — for those the deliverable is
the verification, not an edit. No item required a code
change, so nothing is deferred.

### 1. Air dismiss distance (~800 m) — DOC EDIT (addition)

- **Registry:** a "~800 m" air-dismiss figure is in neither
  BACKUP.md, FEATURES.md nor the audit's backup.md; code:
  GOTO target = heli position + 600 m in +x, +80 m z
  (`backup_pursuit.cpp:1247-1252` at census time); actual
  release at 250 m from player / 90 s.
- **Verified now:** `grep "800"` over BACKUP.md and
  FEATURES.md = **zero hits** — the figure exists nowhere
  and there was nothing to remove. The code is as the
  registry said, at its current lines: `BackupDismissUnit`'s
  air branch tasks `TASK_HELI_MISSION(…, MakeVec(pp.x +
  600.0f, pp.y, pp.z + 80.0f), 4, …)`
  (backup_pursuit.cpp:1650-1657); the `kBkLeaving` release
  frees an air unit at 250 m from the player or 90 s
  (:2359-2371). The gap was that BACKUP.md's air section
  never stated the fly-out at all (only a first-use watch
  item named it).
- **Edit (BACKUP.md, Air support paragraph):** after
  "dismisses it while it's up" —
  > "…: dismissal tasks a GOTO fly-out to a point 600 m in
  > +x (world east, not along its heading) and 80 m up from
  > the heli's position, and the unit is released at 250 m
  > from the player or 90 s — long before it reaches the
  > point. (No "~800 m" figure exists anywhere in the docs
  > or the code; the target offset is 600 m.)"
- **Verdict:** doc side incomplete; code is right and now
  documented.

### 2. Code 1 retry speed — ALREADY CONSISTENT (verified; resolved code-side by #1)

- **Registry:** project note gives Code 1 = 13 m/s flat;
  code's enroute deadline retry used `code == 3 ? 28 : 15`,
  so a Code 1 unit retried at 15 m/s.
- **Verified now:** build #1 replaced both drive sites with
  the full ternary. The initial drive-in
  (backup_pursuit.cpp:1512-1514) and the deadline retry
  (:2192-2194, in the `u.retried == 0` leg) both read
  `code == 3 ? 30.0f : code == 2 ? 20.0f : 13.0f` — a Code 1
  unit now retries at exactly the 13 m/s the doc states.
  BACKUP.md's pipeline states the three speeds (30 / 20 /
  13) with no exception, and there is no longer an
  exception to state.
- **Verdict:** doc was right; the code was fixed by
  BACKUP MECHANICS #1. No edit.

### 3. Release distances — DOC EDIT (pipeline summary completed)

- **Registry:** project note "released at 130 m (air:
  250 m) or 90 s" omits the EMS 200 m override and the
  hospital-run exemption. Doc incomplete, code wins.
- **Verified now:** the `kBkLeaving` free test
  (backup_pursuit.cpp:2359-2371) frees at air 250 m, else
  `releaseFar` when set, else 130 m, or at stageAt +
  90,000 ms — with the departMode-1 hospital run exempt
  from **both** limits until it arrives (arrival = within
  15 m of the delivery point, :2372-2376). `releaseFar =
  200.0f` is set for EMS units at :4224, :4268, :4738,
  :4743, :4751. BACKUP.md's Better EMS section already
  stated both facts (:604-607); the unit-pipeline summary
  — the passage the registry flagged — did not.
- **Edit (BACKUP.md, unit pipeline, dismiss leg):**
  > before: "released to the game at 130 m (air: 250 m)
  > or 90 s."
  > after: "released to the game at 130 m (air: 250 m;
  > EMS units: 200 m) or 90 s — a hospital run is exempt
  > from both limits until it arrives (Better EMS,
  > below)."
- **Verdict:** doc side incomplete; code is right and the
  summary now carries the exceptions.

### 4. Partner "nearest prisoner" — ALREADY CONSISTENT (verified; resolved code-side by #3)

- **Registry:** FEATURES.md:703-704 says the partner
  "guards your nearest prisoner"; code took the FIRST
  custody entry within 20 m in slot order (and a far first
  entry vetoed nearer ones entirely).
- **Verified now:** build #3 rewrote the pick. The
  prisoner-guard branch of `BackupPartnerTick`
  (backup_pursuit.cpp:2630-2667) scans the **whole**
  custody array and takes the smallest squared 2D distance
  strictly inside 20 m of the player (earliest slot on an
  exact tie). FEATURES.md:694 still reads "guards your
  nearest prisoner" — and it is now a true description of
  the code. BACKUP.md's partner passage ("a custody
  prisoner within 20 m → he stands guard beside the
  prisoner, facing him") is consistent with both readings
  and needed nothing.
- **Verdict:** doc (FEATURES) was right; the code was
  fixed by BACKUP MECHANICS #3. No edit — and the repo
  FEATURES pin is untouched, as required.

### 5. K9 dog transport — DOC EDIT (K9 section corrected to the honesty section + code)

- **Registry:** the project note's pipeline/K9 text says
  the dog "rides in the unit car"; its honesty section
  says he spawns beside the car because seats are
  unreliable; the two sections tension against each
  other. Code: spawned at the car at deploy, never seated
  on arrival — but dismissal **does** task a seat-1 enter
  + 5 s warp into seat 1.
- **Verified now:** driver and passenger are created
  **inside** the vehicle at spawn
  (`CREATE_PED_INSIDE_VEHICLE`, backup_pursuit.cpp:1398,
  :1413); the dog is not — he is `CREATE_PED(28,
  0x431FC24C, vp, …)` at the vehicle's position in
  `BackupDeployUnit` (:1578). At dismissal, the
  `kBkLeaving` boarding leg tasks the dog
  `TASK_ENTER_VEHICLE(dog, veh, −1, 1, …)` (seat 1) and
  the 5 s fallback warps him with
  `SET_PED_INTO_VEHICLE(u.dog, u.veh, 1)` (:2394,
  :2404-2405); `BackupDismissUnit`'s own comment records
  the miss case ("he is released with the crew if the
  warp misses", :1663).
- **Edits (BACKUP.md, two places):**
  - K9 section opening — before: "The dog (a_c_shepherd,
    PEDTYPE_ANIMAL) rides in the unit car and comes out
    at deploy." After: "The dog (a_c_shepherd,
    PEDTYPE_ANIMAL) is created beside the unit car at
    deploy — he never rides in a seat on the way in. At
    dismissal he is tasked back into seat 1, with the
    crew's 5 s warp fallback; if the warp misses he is
    released with the crew."
  - Honesty list — before: "The dog spawns at deploy
    beside the car ("rides in the back") rather than
    exiting a seat — animals in vehicle seats are not
    reliable on this port." After: the same first half
    (the scare quotes dropped), plus "Dismissal still
    attempts the seat (enter task into seat 1 + the 5 s
    warp); a miss releases him with the crew." — closing
    the census's Axis-8 note that the port-limit line
    never mentioned the exit attempt.
- **Verdict:** the K9 section was the wrong side; the
  honesty section and the code agree, and both passages
  now say the same thing the code does.

### 6. Stop-queue fallback — DOC EDIT (fallback + step-back cap documented)

- **Registry:** the project note presents the stop-queue
  point as unconditional, but `BackupStopParkPoint` can
  return false and the unit then falls back to the
  GENERIC (node-snapped) park point. Doc omits the
  fallback.
- **Verified now:** the fallback is real in the current
  code. `BackupStopParkPoint` (backup_pursuit.cpp:
  960-1017) returns false when the officer vehicle no
  longer exists (:963-965), and `BackupSpawnUnit`'s park
  pick (:1454-1461) then falls through to
  `BackupParkPoint` — the generic, node-snapped point.
  (One precision vs the census text: in the current code
  the within-queue exhaustion path no longer returns
  false — the step loop tries up to three occupied
  step-backs and accepts the fourth candidate as it
  stands, occupancy test `step < 3` at :1002-1004; the
  false return rides on the officer-vehicle-gone
  condition. The doc now describes the current code.)
  BACKUP.md's stop section claimed the snap "lives only
  in the generic `BackupParkPoint` /
  `BackupFindSpawnNode`, which a stop unit's park point
  never passes through" — false in the fallback case.
- **Edit (BACKUP.md, Stop context — parking):** the
  step-back sentence gains "— up to three step-backs;
  the fourth candidate is taken as it stands", and the
  no-snap passage gains:
  > "One exception: if the officer's vehicle no longer
  > exists when the point resolves, `BackupStopParkPoint`
  > fails and the unit falls back to the generic park
  > point, snap and all — the only case a stop unit's
  > point passes through the generic path."
- **Verdict:** doc side wrong by omission (and by one
  absolute claim); code is right and now documented.

### 7. Air spawn distance — DOC EDIT (matrix overgeneralisation corrected)

- **Registry:** the project note's matrix section
  describes spawn distance as a per-(type, region)
  property of every type; the air types' table distances
  (150/250) are never used — air spawn is a hard-coded
  300 m / +120 m. The doc's air section does state the
  300 m figure, so this is a matrix-section
  overgeneralisation only.
- **Verified now:** `BackupSpawnUnit`'s air branch
  computes the spawn as
  `MakeVec(u.ax + DoorSin(ang) * 300.0f, u.ay +
  DoorCos(ang) * 300.0f, u.az + 120.0f)`
  (backup_pursuit.cpp:1297-1298) without consulting
  `div.spawnDist`; the table value feeds only the ground
  pick (where #6's progressive growth applies). The air
  section's "spawns 300 m out at +120 m" was already
  correct.
- **Edit (BACKUP.md, matrix v2 bullet):**
  > before: "spawn distance (150 / 200 / 250 as PR
  > writes them)"
  > after: "spawn distance (150 / 200 / 250 as PR writes
  > them; the air types' table distances are never used
  > — air spawn is a fixed 300 m at +120 m, see Air
  > support)"
- **Verdict:** doc side overgeneralised; code is right
  and the exception is now stated where the table is
  described.

### 8. Guard spread — DOC EDIT (parity, not per-slot)

- **Registry:** project note: guard points "spread by
  slot". Code: the spread is ±3.0 m by slot **parity**
  only — slots 0/2 and 1/3 pairwise share a side and a
  magnitude.
- **Verified now:** in `BackupDeployUnit`'s guard-point
  computation (backup_pursuit.cpp:1589-1612) the point is
  halfway from the parked car to the anchor, stepped
  sideways along the perpendicular by
  `side = (slot % 2 == 0) ? 3.0f : -3.0f` (:1598) —
  exactly parity: slots 0/2 at +3.0 m, slots 1/3 at
  −3.0 m. (The code comment's own "stepped sideways by
  slot" is the same simplification the doc copied.)
- **Edit (BACKUP.md, unit pipeline, deploy leg):**
  > before: "guard points taken (halfway car→anchor,
  > spread by slot)"
  > after: "guard points taken (halfway car→anchor,
  > spread by slot parity — ±3.0 m: slots 0/2 to one
  > side, 1/3 to the other)"
- **Verdict:** doc side imprecise; code is right and now
  described exactly.

## Disposition summary

| # | Item | Outcome |
|---|------|---------|
| 1 | Air dismiss ~800 m | Doc edit — fly-out documented (600 m / 250 m / 90 s); "~800 m" exists nowhere |
| 2 | Code 1 retry speed | Already consistent — code fixed by #1 (30/20/13 at both sites) |
| 3 | Release distances | Doc edit — pipeline summary now carries EMS 200 m + hospital exemption |
| 4 | Partner "nearest prisoner" | Already consistent — code fixed by #3 (nearest within 20 m) |
| 5 | K9 dog transport | Doc edit — K9 section + honesty bullet now match spawn-at-car / seat-attempt-on-exit |
| 6 | Stop-queue fallback | Doc edit — fallback + 3-step-back cap documented; "never passes through" corrected |
| 7 | Air spawn distance | Doc edit — matrix bullet now states the air exception |
| 8 | Guard spread | Doc edit — parity (±3.0 m) stated |

Code-side items deferred: **none.** Items 2 and 4 were the
registry's only code-wrong entries, and both were already
closed by programme builds #1 and #3 before this item ran.

## Gates

- Base reproduced first: untouched tree clean-built to
  `e14a5b1e…` byte-for-byte before any edit.
- Fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** (both builds).
- Clean == incremental **byte-identical** (incremental
  compiled 0 units, no relink — docs are not build
  inputs; provenance verified "stamped").
- Host suite **160 passed / 0 failed**, unchanged (no
  battery touched; the suite covers the pure DLS decision
  functions, not documentation).
- Census **115, unchanged** (Check 9 / Check1 10 /
  Check2 96, delta 0).
- ZIP manifest vs the item-#12 ZIP: **identical 76-entry
  list, identical contents in all 76 entries** (BACKUP.md
  is not a package member); every entry verified
  byte-identical to the built tree after the edits.
- Badge stays v0.9.4 (no source change of any kind).

## Deliverables (verified on disk)

- `~/workspace/lspdnx-e14a5b1e.nro` — SHA-256 above,
  1,114,112 B (the item-#12 artifact, byte-identical by
  construction; re-verified on disk for this item).
- `~/workspace/lspdnx-src-e14a5b1e.zip` — SHA-256
  `5c5aaf57a50f1c82e822bcb2857cde902a8c1ac5187278f847c47b05b251f424`,
  902,788 B, 76 files, contents unchanged from item #12
  and byte-identical to the current tree.
- The corrections themselves live in the tree's
  `BACKUP.md` (outside the package, as with every item's
  doc updates in this programme).
- This report, also at the tree root.
