# PUR-02 — multi-suspect pursuits (dedicated build)

Candidate: `cb95a0cd4d2031386fff437ecd23bfc82b2dc860c4af0a3230e2c7eb22aafa67`
· 1,097,728 B · ModuleId `269eb0c53e365b0a711bab79eeeda75e0de57fb5`
Base: Speedgun candidate `371f1b56…` — the untouched tree
clean-built and reproduced it byte-for-byte before any edit.
Size: 1,097,728 B is **unique** among delivered NROs in
`~/workspace` — no same-size collision at this size.

The design is the locked one (PUR02-DESIGN-OPTIONS.md, all
leans): D1 cap 4 · D2 forced split · D3 first-latched
primary, then longest-live · D4 final-suspect endings · D5
same-scene joins only.

## The D2 split as implemented (field by field)

New `PursuitSuspect` struct, `PursuitState.suspects[4]`
(`kPuSuspectCap = 4` = `kCustodyCap`, pinned by the boot
battery). Moved per-suspect, from the singleton:

- `ped`, `veh`, `personaSlot`, `seed` — identity + persona
- `carFire`, `carFireShotsSeen` — the car-fire adoption is
  per suspect (a joined suspect adopts via the same
  `PursuitAdoptCarFire(ped)`, now resolved to his slot)
- `lastVisualAt`, `stillSince`, `boxedSince`, `slowSince`,
  `stripHit`, `stripHitAt` — visual/stillness/strip timers
- `surrendered`, `bailed` — per-suspect mode flags
- `blip` — each suspect's car carries its own red blip
- added: `live` (slot occupied/unresolved), `latchedAt`
  (the D3 longest-live key)

Stayed shared in `PursuitState` (properties of the
incident, per D2): `active`, `origin`, `startedAt`,
`lastBeat`, `phase`, `level`, `shotsAt`, the officer-down
watch (`downWatch`/`downDead`), PIT authorization +
counters + the contact sampler, the spike-strip tactic
record (`stripStage`/`stripDeadline`/`stripObj`), the
whole roadblock deployment record, `panelTitle`/
`panelLine`. Added shared: `primary` (the D3 index).

One more per-suspect move outside the struct: the bail-exit
sequence (`g_puBailExit`) is now an array of 4, index-aligned
with the suspect slots. It is per-suspect state by nature
(it supervises one ped's exit), and a single shared machine
would let two suspects bailing inside one 3.5 s window
overwrite each other's supervision and drop one flee
issuance. It keeps its deliberate file-scope placement (it
still survives the pursuit teardown, exactly as before); a
one-suspect pursuit uses slot 0 identically.

## How each locked decision landed

**D1 — cap 4.** `PursuitFreeSlotIn` picks the first non-live
slot; a latch against a full array refuses (below).

**D3 — primary.** `PursuitPickPrimaryIn` (pure): the current
primary holds while live; on his resolution the live slot
with the earliest `latchedAt` takes over (lowest slot on a
tie). Primary steers: the Backup seam pair
(`g_bk.pursuitPed/Veh` — Backup hunts one pair, and it is
the primary's), the roadblock frame + outcome watches, the
spike placement, the PIT contact sampler, the panel title.
At a handover the seam re-points and the title rebuilds for
the new primary. Per-suspect accounting (visual/Lost,
boxed/surrender, bail, car fire) runs for every suspect
regardless of primary, per the design note.

**D4 — endings.** Two-tier, in `backup_pursuit.cpp`:
`PursuitResolveSuspect(idx, ending)` files the suspect's
own ending — the exact singleton filing body per suspect
(evading charge by origin name against HIS seed, or the
wanted write against HIS persona/record) — counts his
session outcome (`g_pursuitLog` arrested/lost/wrecked are
per suspect), closes his car fire, removes his blip, and
posts a continuation feed line ("Suspect in custody -
pursuit continues" / "Suspect lost - pursuit continues" /
"Suspect vehicle wrecked - pursuit continues"). Only when
the LAST live suspect resolves does `PursuitClosePursuit`
run: seam off, strip + deployment cleanup, the durable
outcome counted ONCE by the final ending (`data.won` /
`data.lost`), the pursuit-over feed line (the singleton's
four texts, by final ending), stats save, ONE
`PushEvent(EV_PURSUIT, origin, ending)`, and the
`g_puOutcome` mailbox posted once with the final suspect's
ending. `kPuEndGivenUp` still reaches the mailbox only from
the global closers (off duty / officer dead / the PUR-14
callout end), which now resolve every live suspect as
given-up and close once. Stats: pursuits count per pursuit
(`started`, `data.pursuits` — fresh latch only), arrests
per suspect.

**D5 — joins.** `PursuitStart` no longer refuses while
active; it JOINS when all of: origin matches the live
pursuit's, the ped is not already latched, and a slot is
free. A join latches the suspect at the pursuit's CURRENT
phase (no clock/phase/level reset, no started count, no
EV_PURSUIT start event), gets his own blip + collision
records + drive adoption, and posts feed + stations lines
("Another suspect joins the pursuit" / "pursuit: suspect
joined - multi-suspect"). Every refusal — origin mismatch,
duplicate, full — is the singleton refusal's exact
behaviour: the callers leave a plain unlatched flee (stop
side) or resolve on the distance rule (callout stage 22).

**Origin under joins (the PUR-14 reading, verified in the
mechanism, not assumed):** joins are same-origin ONLY —
the join gate compares the latch's origin against the
pursuit's shared `origin` and refuses a mismatch. Mixed
joins are therefore impossible by construction: every
suspect in a pursuit carries the pursuit's one origin, so
`PursuitEndFromCallout`'s PUR-14 guard (`origin ==
kPuOriginCallout`) speaks for all of them at once, and a
callout scene ending finishes a callout-born GROUP as
given-up exactly once (one close, one mailbox post), while
a stop-born group is never touched by it. PUR-14's guard
text is unchanged.

## Tick shape

The 500 ms beat keeps the singleton's exact per-suspect
order by running its stages as passes over the slots:
tactic machines (primary-steered) → level engine (the
shots watch now loops the driving suspects; the refractory
stays shared) → officer-side closers → pass 1 ending gates
per suspect (gone / custody-arrested / G-13 upgrade /
dead) → shared phase advance + PIT authorization → pass 2
seed re-resolve + visual/Lost per suspect → panel rebuild
→ pass 3 vehicle legs per suspect (bail, strip watch,
wrecked→bail, stillness, boxed/surrender with per-suspect
claims, pinned→bail, his car fire, and the PIT sampler at
the end of the PRIMARY's leg, where the singleton ran it).
A resolution that closes the pursuit stops the beat at the
same point the singleton's finish did.

Panel: the title names the primary; the status line gains
`SUSPECTS n` only while more than one suspect is live — a
one-suspect line is byte-for-byte the singleton's.

Bail readings worth naming: only the PRIMARY's bail cleans
up the roadblock deployment (B-05's rule applied to the
deployment's owner — a second suspect going on foot leaves
the block standing for the chase still driving); the seam
re-point at any bail targets the primary (for the singleton
that is the bailing suspect himself — the shipped
behaviour).

## Census of the old singleton (desk, pre-edit)

Every `g_pu.`/`u.` field access in the pursuit region was
enumerated before restructuring (~50 `u.ped`, ~43 `u.veh`,
13 `u.bailed`, 12 `u.personaSlot`, 11 `u.seed`, 9
`u.surrendered`, 7 `u.blip`, 5 `u.carFire`, … — full table
in the build handoff). External surface: `PursuitStart` is
reached only via `PursuitStartFromStop` (pullover.cpp) and
`PursuitStartFromCallout` (callouts.cpp ×3); `PursuitFinish`,
`PursuitClaimSuspect`, `PursuitBail`, `PursuitDriveIssue`
had no callers outside `backup_pursuit.cpp`;
`PursuitPedOwned`/`PursuitVehOwned` (ped_menus, core) now
match ANY live suspect. Post-build desk verification:
`g_pu.ped` / `g_pu.veh` direct reads in the tree = **0**.

## Files changed (manifest diff vs the 371f1b56 source ZIP)

- `src/backup_pursuit.cpp` — the restructure.
- `src/backup_pursuit.h` — one added declaration
  (`PursuitMultiSelfTest`). No signature changed; every
  external caller's contract is intact.
- `src/selftest.cpp` — OUTSIDE the pursuit surface, flagged:
  one `Check2` registration for the new boot battery.
- `src/pullover.cpp` — OUTSIDE the pursuit surface, flagged:
  COMMENT ONLY (the latch comment's refusal sentence
  updated for join semantics; zero code lines).

The four prior fixes are behaviourally untouched: PUR-14's
guard text is byte-identical, CUS-11 (custody.cpp), Mimic
(pullover.cpp code / pullover.h) and VST-09/VST-14 files do
not appear in the diff except as noted above.

## Gates

- Base reproduction: untouched tree → `371f1b56…` exact.
- Fingerprint audit **5/5** · signature audit **PASS** ·
  post-checks **PASS** (both builds).
- Clean == incremental **byte-identical**
  (`cb95a0cd…` from both pipelines).
- Host suite: **160 passed / 0 failed** — unchanged; its
  scope is the DLS pure functions, and this build touches
  none of them. The pursuit slot decisions are instead
  covered by a new BOOT battery, `PursuitMultiSelfTest`
  (cap == custody cap, fresh-state shape, free-slot pick,
  D3 hold/handover/tie/full cases over local arrays,
  native-free like the other pursuit batteries).
- Self-test census: **112 → 113** (Check 9 / Check1 10 /
  Check2 94) — the delta is exactly the one added
  `Check2(PursuitMultiSelfTest())` site. Boot headline
  expectation unchanged (passed=8 family intact).

Proof status, stated plainly: the slot/primary decisions
are battery-pinned at boot; the live multi-suspect
behaviours are **source-proven only** until the hardware
rows below run.

## Hardware proof rows

1. **Two cars fleeing one scene both tracked:** get two
   vehicles fleeing the same stop/callout scene — both
   latch (feed: "Another suspect joins the pursuit",
   stations: "pursuit: suspect joined - multi-suspect"),
   both carry red blips, the panel line shows SUSPECTS 2,
   and Backup units hunt the primary (the first latched).
2. **Primary handover:** with two suspects live, resolve
   the FIRST (box + arrest him, or let him wreck): the
   pursuit does NOT end — feed shows the continuation line,
   the panel title flips to the second car's model/plate,
   and the chase (roadblocks, PIT authorization, panel)
   now steers on him.
3. **Files once, at the final suspect:** resolve the last
   suspect — exactly one pursuit-over feed line, one
   EV_PURSUIT record, and the callout (if callout-born)
   consumes one outcome. Session line check: `pursuit:
   started` rose by 1 for the whole incident while
   `arrested` rose per arrested suspect.
4. **One-suspect pursuit unchanged:** a plain single-car
   flee runs end to end as before — same feed lines, same
   panel line (no SUSPECTS term), same endings (arrest /
   lost at 30 s out of sight / wrecked / given-up on duty
   end), PUR-14 intact: end a callout scene near a
   stop-born pursuit and the pursuit survives; cancel a
   callout-born pursuit's scene and it ends given-up once.
