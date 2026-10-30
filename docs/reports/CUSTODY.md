# CUSTODY.md — Custody (Arrest Manager depth): C1 verbs, C2 booking, C3 transport

Built 2026-10-19 on the Radar/ALPR baseline (479,232 B, SHA256
`408110d9…`). One cumulative NRO: **520,192 B, SHA256
`bb89791f998ffd9b748142cc1beabf063fa9634445cd96bb51941a16d3305498`,
ModuleId `40e0a92618ec1f69cf8c621a39f3b7980f09de49`** — fingerprint
audit 5/5, signature audit PASS, post-checks PASS, two byte-identical
rebuilds.

Governing spec: `docs/CUSTODY-PREP.md`. The pipeline is everything
after the cuffs: **secured → moved → seated/transported → booked**.

## The ban, and the cuff recipe

**TASK_ARREST_PED is BANNED** (hardware crash, 2026-10-16). Census in
this build: `TASK_ARREST_PED` / `ARREST_PED` occur **0 times in
`src/main.cpp` + `src/api.h`** — no call site, no probe, no mention;
the raw hash `0x463d4f9c4826a59b` also occurs 0 times in the ELF and
the NRO (corroboration only — this build register-materializes native
hashes, so the source census is the operative one).

Cuffing is LSPDFR's own architecture, the original's shipped recipe:
`TASK_HANDS_UP` + `SET_ENABLE_HANDCUFFS` + our own cuff state in the
custody list. The supervision cadence's stand-still
(`TASK_STAND_STILL`) is the cuffed hold from there. *(Superseded for
presentation by the 2026-10-19 fix section below: `SET_ENABLE_HANDCUFFS`
proved to be a ragdoll-only flag, so the cuffed state is now a real
presentation — cuffs prop + cuffed pose — owned by the S3 presentation
owner; the stand-still survives only as its logged fallback.)*

## The list and the states

Four slots (`g_custody[4]`), plain members. Per entry: ped handle,
state, base state (Detained | Arrested — where movement verbs return
him), persona slot + record seed (lazy — `PersonaEnsureSlot` seeds
generation; the link resolves the seed/gender when generation lands),
vehicle/seat while placed, the relationship group captured at claim,
the yellow flashing blip while held, and two timers (state deadline,
hold cadence).

States: Free · Detained · Arrested · Held (escort) · Follow ·
Entering · Seated · Transport (machine-owned) · Tackled · Releasing.

At claim: mission entity, keep-task, non-temporary events blocked,
and the relationship move — his group is captured, he is put in
`LSPDNX_PRIS`, set to **Respect both ways against COP** (dev_ng
`ACQUAINTANCE_TYPE_PED_RESPECT = 0`), so AI cops never attack a
prisoner. Full release restores his group, drops the cuffs flag,
clears tasks, and hands the entity back to the game.

Subject resolution (every verb and row): the stop's ordered-out
driver first — custody verbs act on him from inside the stop — else
the nearest custody ped within range (verbs 3.0 m; the open page
holds at 4.5 m and lapses closed when no subject exists).

## Entry points (no new keybinds)

- **Ped menu → row 12 "Custody"** opens the Custody page (page 14,
  family 2 with Ped/Tests). It is also where a stopped driver enters
  custody.
- **Tackle** (below) claims a fleeing ped directly.
- A random ambient ped cannot be detained cold — entry is the stop
  flow or a tackle, per the prep's scope (see Seams).

## Ped-menu access in every custody state (2026-10-21)

His order: "make sure any ped at any state can be controlled
with the ped menu" — reported failure: an arrested ped in
transport (or the officer standing next to the transport)
would not open Stop The Ped. Two tree defects compounded:
(1) ContactTick's supervision retired the interaction binding
the moment custody claimed the subject (only the HELD state
was excepted, by the 2026-10-20 strand fix), and the
candidate exclusion barred re-acquisition; (2) worse, the
unbound path checked `CustodyHolds()` BEFORE the held
re-derivation branch — CustodyHolds is true wherever a
custody subject stands in 3 m, so the strand fix's branch
was shadowed and never fired at all, and no custody press
surface (dropoff / cells / tackle) opens the menu for a
generic prisoner. The press died silently in every state.

The rule now: **a custody claim never retires the binding**
(the binding is the menu's view onto the subject; the entry
remains the state authority), ContactTick resolves an
unbound press beside ANY live custody entry — detained,
arrested, held, follow, entering, seated, transport,
tackled, releasing — ahead of the CustodyHolds stand-down,
re-deriving the binding from the entry
(`contact bind custody` in the stop log), and a
custody-backed binding reopens through its own context
(officer on foot within 3.0 m of the ENTRY's ped, any seat
state). Custody's own presses keep precedence at the bind:
the cells context books and a sprint tackle context tackles
instead of binding. The Custody page's verbs were already
state-complete (Release, Cuff / Uncuff and the conditional
Cancel Transport included) — only reachability was broken.
System-owned peds ride the same opener read-only (see
PHASE3 §29 addendum note, 2026-10-21).

## C1 — the verbs (Custody page, 9 rows)

| Row | Verb | Semantics |
| --- | --- | --- |
| 0 | Subject | Readout: name + state. |
| 1 | Detain | Hands up forever (`TASK_HANDS_UP(-1)`), **no cuffs, no record**. Held by the S1 watchdog (fix section below): re-issued only when the task is actually gone — never on a cadence. Refusals in Arrest Manager's style: "Ped is already arrested/detained", "Get closer to the ped". Only exits: Release (writes nothing) or Arrest (upgrades in place). Posts `EV_ARRESTED` b=0. |
| 2 | Arrest | Opens with the cuff recipe (hands up 3 s, `SET_ENABLE_HANDCUFFS`); the arrest leg then completes it: the `mp_arresting` cuffing pair, then the S3 cuffed package (cuffs prop + cuffed idle). On a detained ped upgrades the base in place (an escort in progress stays an escort). Posts `EV_ARRESTED` b=1. "Ped is already arrested" when he is. |
| 3 | Cuff / Uncuff | Toggle on the entry's **cuff decision** (cuff round below). The value reads his current state ("Cuffed"/"Uncuffed"). **Cuff** lands the decision; the package follows through the arrest leg (standing) or the presentation maintenance (movement states). **Uncuff** is the only mid-custody removal of the package — the officer's hand only, never a transition's side effect. Refusals: "Ped unavailable" (tackled/releasing/in transport), "Get closer to the ped". |
| 4 | Grab / Escort | Toggle. The suspect is **attached to the officer** at his side (0.55 m offset, detach on death/ragdoll) with the **yellow flashing blip** — he moves with the officer by construction; an attach watchdog re-attaches once, then stands him down. Officer entering a vehicle drops him back to standing custody. The old go-to escort survives only as the stated degradation if the attach native ever probes missed ("Grab unavailable - escorting instead"). |
| 5 | Follow | Toggle. `TASK_FOLLOW_TO_OFFSET_OF_ENTITY` (offset 0, −1.3 m, blend 2.0 = RUN, radius 0.6, relative), issued **once**; the watchdog re-issues only on task theft (ped still + left behind on two consecutive scans). The old go-to bursts are the probe-miss fallback. |
| 6 | Place in Vehicle | Nearest vehicle within 4.5 m **of the prisoner** with a free rear seat (dev_ng `VEHICLE_SEAT` back-left 1, then back-right 2). `TASK_ENTER_VEHICLE`; the cadence confirms the seat; at the 6 s deadline the **warp fallback** (`TASK_WARP_PED_INTO_VEHICLE`) lands him, with a 12 s hard deadline back to standing + "Could not place ped in vehicle". Multi-prisoner: both rear seats fill, one verb each. Refusals: "No free rear seat", "Place in vehicle - no vehicle in reach". |
| 7 | Release Suspect | Full unwind. Seated/entering: `TASK_LEAVE_VEHICLE` first, completes in the cadence's Releasing leg (5 s deadline → placed beside the car, then unwound). **Writes nothing** — a release is not a booking. |
| 8 | Request Transport | C3 (below). Arrested prisoners only; a second arrested ped can be committed while the unit is inbound/loading. |

Movement-verb refusals on a seated ped: "Remove ped from vehicle";
during transport: "Transport already pending".

**Route to Jail** is automatic, not a row: while an arrested prisoner
is seated in the officer's vehicle, a yellow coord blip with the GPS
route flag stands at the nearest dropoff (re-targeted as the nearest
point changes); within 60 m the dropoff marker draws (pillar + ring,
custody yellow).

**Tackle**: on duty + officer sprinting (≥ 5.3 m/s) + a fleeing ped
(`IS_PED_FLEEING`; the ped's own speed > 2.5 m/s stands in when the
probe is absent) within 2 m + **D-pad Right** → both ragdoll
(`SET_PED_TO_RAGDOLL`: officer 800–1400 ms, target 1200–2000 ms).
The arrest completes in the cadence when he is back up: cuffs on,
`EV_ARRESTED` b=1, feed "Arrested {name}". A full list never tackles
("Custody full…" and no ragdoll — no claim, no whiff).

## C2 — booking

Dropoffs are stations.xml's own `DropOffPosition` data — **five of
the eleven stations define one; none is invented**:

| # | Station | Point | County |
| --- | --- | --- | --- |
| 0 | Vinewood | 535.22, -28.05, 70.89 | no |
| 1 | Downtown / MRPD | 479.84, -1021.21, 27.59 (Arrest Manager's point, per prep) | no |
| 2 | Sandy Shores | 1851.00, 3711.92, 33.17 | yes |
| 3 | Paleto Bay | -452.70, 5998.00, 31.40 | yes |
| 4 | LSIA | -864.73, -2363.62, 13.43 | no |

### Guard hand-over (the Arrest Manager trigger)

Context: officer driving, speed < 0.25 m/s, an **arrested prisoner
seated in his vehicle**, within 4 m of a dropoff. Prompt in the
locker-room idiom: `~INPUT_FRONTEND_RIGHT~ Hand prisoner to the
guard`. Press → the record check runs first (below) → fade out → under
the black: the prisoner is placed at the point, a prison guard
(`s_m_m_prisguard_01`) spawns beside him — in the prisoner's own
relationship group, facing him — and **the car is fixed and washed**
(`SET_VEHICLE_FIXED` + `SET_VEHICLE_DIRT_LEVEL 0`). Booking writes,
fade in. The pair stays at the dropoff until the officer is 120 m
away or 60 s pass, then both become the game's. If the guard model
never streams in, the hand-over degrades to the prisoner placed
alone; the booking still writes.

### MRPD cells walk-in

MRPD cells point **464.44, -1007.45, 25.56, heading 355.84** (prep).
Officer on foot within 2 m, arrested prisoner on foot within 3.5 m of
the point → prompt `~INPUT_FRONTEND_RIGHT~ Book prisoner` → fade →
prisoner placed in the cell, heading set, **frozen**
(`FREEZE_ENTITY_POSITION`) → booking writes → fade in. He stays
frozen until the officer is 120 m from the cells, then thaws and
becomes the game's (a 4-slot ring; the oldest is released early only
if the ring wraps).

**Booking guard-pair fixes (2026-10-20, audit J-02/E-02, build
`95dc5f0f…`):** a duty drop mid-booking no longer orphans the
pair — `CustodyBookTeardown` hands the guard (and, in the Hold
stage, the prisoner, whose custody entry the booking write has
already cleared) to the game before forgetting the handles. And
while a booked pair is still live in its 60 s / 120 m keeper
window, a second booking (guard or cells) refuses with "Booking
already in progress" instead of overwriting the pair's handles.

### How booking writes the record

All three modes (guard 0, cells 1, transport 2) write through one
function, `CustodyBookRecord`, **through the existing CompuLite
records backend** — no parallel store:

1. The record is ensured **at sequence start**
   (`CustodyRecordReady`: persona link → `RecFind` / `RecEnsure`).
   If no record can exist, the sequence refuses before any
   choreography ("Booking unavailable - no record for this ped") —
   a prisoner is never handed into a void.
2. `arrests` + 1 on the `RecPerson` (the byte packed into word 1's
   spare bits 16–23 of the LXP7 layout; the store version is
   unchanged, old saves read 0), capped at 255, then
   `RecPersonsSave()`.
3. Journal: `EV_BOOKED` (a = seed, b = mode).
4. `stations.txt` line: `custody booked name=… mode=guard|cells|
   transport arrests=<n> charges=<0|1>`.
5. The custody entry clears (handoff form — the ped belongs to the
   choreography/machine from here).
6. **Charges**: booking scans the docket for a charge case (kind 1)
   on the seed. If none exists, the feed posts "No charges on file
   for {name} - file charges from the computer" — the prep's charges
   prompt: the officer files from the computer's existing charge
   picker (its subjects include the persona pool's recent
   encounters, so a booked prisoner stays reachable there). Nothing
   is auto-filed. DUI/wanted flags from the stop tests remain
   flavour-to-record until filed this way (named seam, per brief).

The person card in the computer shows the new **Arrests** row (after
"Times stopped").

## C3 — prisoner transport

The **same service-vehicle pattern the tow/insurance machine proved
on hardware**, structured shared: staged model load (5 s deadline) →
spawn 85 m behind the officer, on the ground → drive in
(`TASK_VEHICLE_DRIVE_TO_COORD`, 15 m/s) → arrive ≤ 9 m → driver exits
and walks to the lead prisoner → **load**: each prisoner
`TASK_ENTER_VEHICLE` into rear seats 1/2, 6 s per prisoner, warp
fallback, one confirmation beat, else fail clean → driver re-enters
(same fallback) → drive to the **nearest dropoff** (17 m/s) → arrive
≤ 10 m → every committed prisoner books (mode 2) → driver wanders
off with the prisoners aboard → release at > 120 m or the 60 s cap.

Timeouts fail clean, never soft-lock: enroute 45 s → **one relocate
retry** (unit re-placed behind the officer) → fail (prisoners back to
standing custody, "Transport unavailable"); walk-up 20 s → the warp
fallback still loads; delivery 90 s → one relocate retry → deliver in
place rather than strand prisoners in a van. *(The enroute 45 s timer
+ relocate retry is superseded by the 2026-10-20 reliability round
below — an arrival watchdog on distance progress; the delivery
90 s relocate stands.)*

Models follow the **delivery dropoff's county flag** (agency.xml's
`RespondsAsTransport` covers both): city → POLICET (`policet`) +
`s_m_y_cop_01`; county → SHERIFF2 (`sheriff2`) + `s_m_y_sheriff_01`.

**The seam for the coroner**: a later pass reuses this exact machine
shape — staged load, drive-in, walk-up, timed load with warp
fallback, delivery drive, distance release. Only the payload (a
body, not prisoners), the vehicle/driver models, and the delivery
action differ. No coroner code exists yet.

## Integration

- **The stop**: `StopEnd`'s release-wander skips a custody-held
  driver (taking him into custody does not free him when the stop
  resolves); the stopped hold's stand-still skips custody peds in
  **every** state (S2 — custody owns its peds' tasks outright); the
  stop's own presses keep precedence over the tackle and cells
  presses (`StopPedHolds` / `StopWalkupHolds` guards).
- **DoorLock** yields D-pad Right wherever a custody press could land
  (`CustodyHolds`: by a custody ped, at sprint over a fleeing ped, at
  the cells point with a prisoner in reach). The hand-over press
  needs no yield — it is in-vehicle and DoorLock is on-foot only.
- **Off duty** unwinds custody completely (entries released, transport
  aborted, a mid-fade booking faded back in, route blip removed) —
  the civilian restore never strands mission peds.
- **Menu**: page 14 in family 2; the menuOk self-check now also
  asserts `MenuFamilyOf(14) == 2`, `CustodyMenuRowCount() == 8`,
  `PedMenuRowCount() == 12`.

## Self-test (PHASE8)

Three new counted stage-3 checks, printed in `lspdnx-selftest.txt`:

- `PHASE8 custody dropoffs OK count=5 mrpd=479.84,-1021.21,27.59` —
  table exactness + nearest-point math on its own points.
- `PHASE8 custody arrests roundtrip OK` — the arrests byte at its
  edge values (255, 1) through the records pack/unpack pair.
- `PHASE8 custody transport models OK` — city pair at MRPD, county
  pair at both sheriff dropoffs, out-of-range defaulting to city.
- `PHASE8 custody presentation OK task=0 props=2 busy=standing
  cuffs=manual` — (2026-10-19 fix) `CODE_TASK_HANDS_UP` resolved by
  name (= 0), the cuffs prop pair's JOAATs, a zeroed entry's
  un-presented shape, and the S2 branch shape of `CustodyPedBusy`
  (standing states busy, seated/free not — poked and restored
  whole, native-free). The `cuffs=manual` term (cuff round, below)
  pins the decision-flag shape of `CustodyCuffWanted`: wanted
  exactly on the flag, never on the arrested base alone.

## The presentation + task-ownership fix (2026-10-19)

Built on the stop build (`dc9f5176…`): **761,856 B, SHA256
`155507ab405e4946d940667f6cc69e34a61cb8665057dcd610070f63d2f1aab7`,
ModuleId `cf5dd622810d9569ce3fd53dab5a7493c3df05b5`** — fingerprint
5/5, signature PASS, post-checks PASS, byte-identical double build,
zero warnings, `TASK_ARREST_PED` census 0 (source + binary).

StarkillerVv's reports (19:06–19:08): a detained ped's arms pumped
up and down; "Arrest should be cuffed"; "Grab should be grabed";
"Follow should follow"; "Fix the whole custody page." The read-only
audit convicted one root: **the supervision cadence treated
re-tasking as maintenance, and no state owned a presentation.**
Place / Release / Transport / booking / Route to Jail / the 4-slot
list / page gates / Tackle all verified working and are mechanically
unchanged, apart from the teardown hooks below.

- **S1 — the watchdog (Detain).** The 2 s hands-up re-issue is
  deleted. Per 500 ms scan, a detained ped's hands-up is re-issued
  **only** when `GET_IS_TASK_ACTIVE(ped, CODE_TASK_HANDS_UP)` reads
  false (`CODE_TASK_HANDS_UP = 0`, resolved by name from dev_ng's
  enum, `commands_task.sch:144`). While the task lives: zero calls.
  Fallbacks, in order: if the task-state probe ever misses, the old
  2 s beat maintains by **duration extension**
  (`UPDATE_TASK_HANDS_UP_DURATION(ped, 4000)` — extends a live task
  without restarting it; a fresh stand issues once at 4 s); if that
  probe also misses, the shipped cadence stands as the last resort.
- **S2 — task ownership.** `CustodyPedBusy` now includes the
  standing states (Detained/Arrested), so `PulloverTick`'s
  stand-still refresh skips every custody-claimed driver — the
  second pump source (two unsynchronized 2 s cadences fighting over
  a stop's ordered-out driver) is gone, and no stop code can kill
  the cuffed presentation.
- **S3 — the presentation owner.** `CustodyPresent` /
  `CustodyUnpresent(keepCuffs)` own how an arrested ped looks,
  LSPDFR 0.4.9's TaskCuffed recipe mined from the decompilation:
  `SET_ENABLE_HANDCUFFS` (kept — it is a ragdoll-only flag per
  dev_ng `commands_ped.sch:4144`, never a pose) + the **cuffs
  prop** — `p_cs_cuffs_02_s` (male) / `prop_cs_cuffs_01` (female) —
  created and `ATTACH_ENTITY_TO_ENTITY`-ed at bone **18905**,
  offset (0.02, 0.06, 0.023), rotation (−70, 283, 0), the handle
  carried in the entry + the **`mp_arresting` "idle"** cuffed pose
  (`TASK_PLAY_ANIM`, AF_LOOPING). The prop is task-independent, so
  it survives grab/follow/place untouched.
- **The arrest leg.** `CustodyArrestLeg` (in the cadence) keys on
  STATE, so the verb, tackle completion, `CalloutArrestPed` and
  `PursuitClaimSuspect` all land cuffed with no per-caller changes:
  the 3 s hands-up beat runs (the leg waits while the task is
  active) → the **pair** plays (officer `a_cuff` + suspect
  `b_cuff`, simultaneous; officer only on foot within ~2 m) → the
  package. The pair names are the inferred counterparts of the
  decomp's verified `a_uncuff`/`b_uncuff` literals, so the pair and
  the pose are **first-use-verified** via `IS_ENTITY_PLAYING_ANIM`,
  logged to stations.txt as `custody cuffpair` / `cuffpair-miss` /
  `cuffed` / `cuffed-nopose`; a streaming prop gives up after 10 s
  as `cuffprop-miss`. A failed pair or pose never blocks the
  package; a poseless arrest falls back to the old stand-still and
  the log says so — a pose is never claimed that didn't verify.
  Detain→Arrest upgrades in place route through the same leg; an
  escort in progress stays an escort (prop + flag apply in the
  movement states; the pose lands when he stands again).
- **Grab = attached.** Grab attaches the suspect to the officer
  (bone 0, offset (0.55, 0, 0), detach-when-dead/ragdoll,
  collisions off, relative) after clearing his standing task.
  The Held leg is an attach watchdog (`IS_ENTITY_ATTACHED_TO_ENTITY`:
  two consecutive unattached scans → one re-attach → stand down).
  **Every ungrab detaches**: the Grab toggle, `CustodyToStanding`,
  officer-in-vehicle, Place, Release, Transport commit, both
  booking starts, the off-duty unwind, and a new officer-death
  sweep in `CustodyTick` (no live officer handle → held entries
  stand down and detach). If the attach probe ever misses, Grab
  degrades to the shipped go-to escort **and says so in the feed**.
- **Grab strand fix (2026-10-20, hardware report 21:06).**
  Closing the Stop The Ped menu while holding a grabbed ped
  stranded him in the officer's hands permanently: the
  custody claim had retired the contact binding (ContactTick
  supervision), `ContactPedExcluded` barred re-acquisition,
  and family 2 has no other opener — so the Custody page
  (whose availability already rode the custody entry) was
  unreachable, and the grab has no non-menu release valve.
  Fix: ContactTick's unbound tail re-derives the binding
  FROM the live custody entry — a `kCustHeld` ped in walk-up
  range re-offers the prompt, and D-pad Right binds him as a
  ped contact and opens the Ped page (the supervision's
  claim-retirement carries the matching held exception, so
  the restored binding lives while the grab does). The
  holder outranks the exclusion for the ped he is holding
  only; every other custody-claimed ped stays excluded, and
  the formal-stop subject path is untouched (it never had a
  custody term — a held driver reopens through his stop
  while it lives, and through this branch once it ends).
  Belt: `HeldReopenWatch` logs `held reopen suppressed
  why=<gone|bound|menu|shell|phase|offduty|seat|holds|range>`
  to stations.txt once per change while a grab stands
  unbound, so a residual strand is log-visible.
- **Follow = the follow task.** `TASK_FOLLOW_TO_OFFSET_OF_ENTITY`
  (the port's spelling — `…OF_ENTITY`), offset (0, −1.3, 0),
  blend 2.0, time −1, radius 0.6, relative — issued once by the
  verb. The watchdog re-issues only on task theft (speed < 0.1 and
  distance > 3.0 on two consecutive scans). Officer-in-vehicle →
  standing, as before.
- **Teardown routing.** `CustodyClearEntry` (both `releasePed`
  values) routes through `CustodyUnpresent`: grab detach, prop
  detach + delete, presentation fields reset. The booking handoff
  passes `keepCuffs=true` — the flag stays on the booked ped, the
  prop never outlives its entry. The supervision dead/gone leg
  deletes the prop **even when the ped is dead or missing** (the
  prop block is deliberately not gated on the ped existing).
- **Found + fixed on the way:** `PursuitClaimSuspect` claimed its
  entry with a literal `1` (= kCustDetained) while performing a
  full arrest — handcuffs, the cuffing beat, `EV_ARRESTED`,
  "Arrested" feed. A pursuit prisoner was therefore merely
  *detained* to the rest of custody (transport refused him —
  "arrest first"; Route to Jail and the cells context, both
  base-arrested-gated, ignored him). The claim now passes
  `kCustArrested`, like all five other claim sites. One token.
- **Not used, by design:** `IS_PED_CUFFED` (absent from the port's
  SDK index — the entry's own presented flag is the state, which is
  LSPDFR's architecture anyway) and the `anim@move_m@prisoner_cuffed`
  movement clipset (its name is unevidenced in the decomp dump — out
  of v1). All thirteen new natives ride the `g_cun` probe set with
  the degradations stated above.

Hardware retest: detain a stop's ordered-out driver — arms up and
they STAY up; arrest — the cuffing beat, then cuffs visible on his
wrists + the cuffed stance, still on through grab/place; grab —
he's held at your side and moves with you; follow — he trails at
~1.3 m without stop-start; release — everything unwinds, no leftover
prop; transport called on a grabbed suspect detaches clean. The
stations.txt `custody cuffpair` / `cuffed` lines are the first-use
verdicts for the anim names.

## The cuff round (2026-10-19)

Built on the questions build (`ef09c4b3…`): **770,048 B, SHA256
`b1a2573b99de2bc24ba28084e452b7990cf232a681dc41bd1e1e38e487ce7d76`,
ModuleId `15336303f5fad853539bcbb0b8b29fdfe78e69b3`** — fingerprint
5/5, signature PASS, post-checks PASS, byte-identical double build,
zero warnings, `TASK_ARREST_PED` census 0 (source + binary),
`lite`/`compulite` strings 0.

StarkillerVv's orders (21:13 + 21:16): "Grab/escort should keep the
suspect cuffed.. the only way he is uncuffed is if i donit myself..
add a cuff/uncuff option in the custody menu" — and a hardware bug:
a cuffed suspect placed in his car to drive to the cells; he turned
his siren lights off, the traffic stop ended, and **the suspect
exited the car**.

- **The cuff decision (`CustodyEntry::cuffed`).** Before this round,
  "arrested base" was the presentation's proxy, so cuffs were a
  consequence of state, not a decision — there was nowhere for an
  officer's "leave them off" to live (the arrest leg would have
  re-cuffed him on the next scan). Now the entry carries the
  decision itself: every arrest claim sets it (`CustodyClaim` with
  an arrested base, the Arrest verb's upgrade), and
  `CustodyCuffWanted` — wanted exactly on the flag — gates
  `CustodyPropTry`, `CustodyPresent`, the standing re-present in
  `CustodyToStanding`, the movement-state maintenance, and the
  arrest leg itself.
- **Persistence (Part A).** The `CustodyUnpresent` census is one
  call site — `CustodyClearEntry`, terminal only — so nothing
  mid-custody unpresented *by call*; what mid-custody actually did
  was leave the package unmaintained where the game could take
  pieces of it. Fixed by maintenance, per transition: **Grab** —
  the verb's task clear dropped the cuffed idle before the attach;
  the package now re-asserts **over** the attach (prop + pose),
  and the Held leg repairs a stolen pose (playing-anim read,
  re-issue) alongside its prop maintenance; the probe-miss escort
  degradation carries prop + flag (a pose task would fight the
  escort task). **Follow** — prop + flag maintenance, as before;
  the pose is the follow task by design and lands at standing.
  **Place / Seated** — the Entering and Seated legs now maintain
  the package (previously: nothing ran there at all); while seated
  the game's sit animation owns the pose — prop + flag are what
  persist, and the standing pose re-asserts through
  `CustodyToStanding` when he leaves the car (the Seated leg's
  not-in-any-vehicle exit routes there). **Transport** — commit
  only ever detached the grab; the supervision cadence now also
  maintains the package on transport entries (tasks stay the
  machine's), so a prisoner boards and arrives cuffed.
  Underpinning all of it, **`CustodyPropVerify`** (inside
  `CustodyPropTry`): a stale handle whose object is gone is
  dropped and re-created; an object that exists but is no longer
  attached is deleted + re-created **only when provably off him**
  (left behind > 1.5 m, or a standing state) — so a game-side
  detach on vehicle entry is repaired, while a spurious
  unattached read inside a vehicle can never churn objects.
  Terminal paths unchanged: Release (his verb), booking
  completion/hand-over (`keepCuffs` still keeps the flag), the
  off-duty unwind, the dead/gone leg.
- **The Cuff / Uncuff verb (Part B, page row 3).** Toggle on the
  page's subject entry, detained and arrested alike. **Cuff**:
  decision on; for a standing ped the standing hold is dropped
  and the arrest leg's fields rewound, so the pair + package run
  exactly as an arrest's do; in movement states the presentation
  maintenance carries prop + flag. The apply path is idempotent —
  cuffing an already-cuffed entry changes nothing. **Uncuff**:
  `CustodyStripCuffs` (the package half of `CustodyUnpresent`,
  split out for this) — prop deleted, flag cleared, fields reset;
  a grab attach is **not** ended (an escort continues uncuffed);
  a standing ped's pose is cleared to standing (a detained ped's
  hands-up returns via the S1 watchdog; an arrested ped stands
  under the stand-still, and the gated leg never re-cuffs him).
  Both verbs post the feed ("Cuffed {name}" / "Uncuffed {name}")
  and log to stations.txt in the custody family (`custody cuff` /
  `custody uncuff`). Refused in Tackled / Releasing / Transport
  ("Ped unavailable"). Page is now **9 rows**; the PHASE1 topology
  pin moved 8 → 9 with it, and PHASE8's presentation term gained
  `cuffs=manual` (decision-flag pins in `CustodyPresentSelfTest`).
- **The stop-end handoff wall (Part C).** Convicted path:
  `StopEnd`'s driver-release block — `CLEAR_PED_TASKS` +
  `SET_PED_KEEP_TASK(false)` + events unblocked +
  `SET_PED_AS_NO_LONGER_NEEDED`, on the driver — ran on **every**
  end whenever the driver existed. The DRIVE_WANDER below it had
  its custody exclusion (the S2-era comment says it plainly); the
  release block never got one. On his run the driver was
  custody-claimed and **seated in the officer's cruiser** (Place
  takes the nearest car in the prisoner's reach): the siren-off
  end released him in place — tasks cleared and handed back to
  the game in the player's own car — and he climbed out, while
  Custody's entry still pointed at a ped it no longer owned.
  The wall: `drvCustody = drvOk && CustodyHasEntry(s.driver)`
  gates the release block (and logs `stop end: driver in custody
  - no release` to stations.txt). Every end reason funnels through
  `StopEnd` exactly once — letgo, sirenoff, lost, abandoned, duty,
  fled, towed, insured — so the wall covers all of them; the rest
  of the teardown (blips, the **stop** vehicle, services,
  `BackupOnStopEnd`) is untouched. The fled paths are safe by
  construction: the scenario roll fires at Stopped arrivals,
  before any walk-up exists, so a fleeing driver is never
  custody-claimed at `StopEnd(kStopFled)` — and even in the
  theoretical overlap the wall skips only the bookkeeping
  release; the roll issues its own flee tasks on captured handles
  *after* `StopEnd` returns. `PursuitClaimSuspect` claims long
  after the stop ended — unreachable by the wall. After the wall,
  Custody's Place state is the sole authority: **Route to Jail and
  the guard booking read only the custody entry** (`kCustSeated` +
  `e.veh ==` the officer's vehicle — `CustodyRouteTick`,
  `CustodyDropoffContext`), never the stop, so a prisoner whose
  stop ended mid-drive still routes and books normally.

Hardware retest: arrest → cuffs on; grab/escort — still cuffed
(prop + stance at your side); place in car — prop on; drive,
sirens off → the stop ends (stations.txt: `stop end: driver in
custody - no release`) and he **stays seated**; arrive → Route to
Jail + guard booking complete as before. Custody page → Uncuff:
prop off, pose clears (`custody uncuff` in the log); Cuff: the
package returns. Release still frees him clean, no orphan prop.

## The transport reliability round (2026-10-20)

Built on the RB placement-leak build (`17251f2a…`): **798,720 B,
SHA256 `b93bc2c12036d912843203a4f4c41f65880004cff9fda77187ad767f08545462`,
ModuleId `efca03a9fbfb8b7376a027cb84ff299008caa040`** — fingerprint
5/5, signature PASS, post-checks PASS, byte-identical double build,
zero warnings, `TASK_ARREST_PED` census 0 (source + binary),
compulink/compulite strings 0, computelink 8.

StarkillerVv's pick (option 3 of the transport prep): the shipped
C3 machine, made reliable and visible — same dispatch, same
models, same booking on arrival.

- **The unit's blip.** The §20 tow/insurance responder carries no
  blip at all, so the precedent is the other dispatched service
  family: **Backup units** — `ADD_BLIP_FOR_ENTITY` on the
  vehicle, `SET_BLIP_COLOUR` **3 (blue)**, no sprite, no
  short-range call. The transport unit mirrors it exactly
  (`CustodyTransportBlipOn`, with the L-02 graveyard-forget at
  creation). The blip stands from the spawn and is removed in
  `CustodyTransportReleaseUnit` — the one funnel every ending
  passes (delivery depart release, every Fail, off-duty abort)
  — and in the re-route despawn. One transport blip ever
  stands; none outlives the job.
- **The ETA line.** The request-time "Prisoner transport
  dispatched" is gone: dispatch announces itself once, at
  spawn, from the ACTUAL distance: `Transport: <unit> en
  route - 85 m, ETA ~5s` — the unit named by the tree's
  display resolver (`VehicleModelName`), distance in metres
  under 1 km else one-decimal km, **ETA = distance ÷ 15 m/s**
  (the enroute drive's own tasked speed, `kPtxEnrouteSpeed`),
  rounded to the nearest 5 s with a 5 s floor. Re-routes post
  "Transport re-routed"; nothing else is added — no periodic
  updates, no arrival spam.
- **The arrival watchdog.** The enroute leg's 45 s timer +
  teleport retry is deleted. The leg is now judged on
  DISTANCE PROGRESS on the transport tick's own cadence:
  beating the best-so-far distance by **≥ 5 m** restarts an
  **18 s** window, so a unit closing distance through traffic
  never trips it and a wedged unit is caught in 18 s, not 45.
  On a trip: **re-route** — the stuck unit despawns
  (`DELETE_PED` + `DELETE_VEHICLE`, both probed in the custody
  set; a probe miss falls back to the release discipline, so
  nothing orphans) and a fresh unit spawns through the staged
  load at the vehicle node nearest a point **45% of the
  remaining distance** out from the scene. Cap **2 re-routes**;
  then one **fallback** spawn at the node nearest the scene
  itself — if that node lands beyond **25 m**, the unit spawns
  at the scene point on the ground instead. One more
  no-progress window after the fallback fails the call clean
  ("Transport unavailable", prisoners back to standing), as
  before. The loaded drive to the dropoff keeps its shipped
  90 s relocate behaviour untouched. Prisoners, entries, cuff
  decisions and supervision are never touched by a re-route —
  only the unit is replaced; pickup resumes against it.
  Watchdog/ETA/blip state is per-job session state in
  `g_ptx` (zeroed by `CustodyTransportReset`) — no new journal.
- **Cancel Transport (page row 9, conditional).** Dispatch-page
  style: the row exists only while a job is live for the
  page's subject **and** cancellable — stages Load / Enroute /
  Walkup, plus Loading only before the first boarder (loading
  index 0, no warp in flight). **Once a prisoner is loaded the
  row hides and the job cannot be cancelled** — the loaded leg
  runs its course. A press recalls the whole job (one unit
  serves both commitments): every committed prisoner returns
  to standing custody (the Fail path's entry handling), the
  unit leaves the dismissal way — driver tasks cleared,
  keep-task/events unblocked, both entities handed back to
  the game (`Transport cancelled`, logged `transport-cancel`)
  — and the machine resets at once, so transport can be
  re-requested for the same entries immediately. The page's
  base row count stays 9 (the PHASE1 pin); the conditional
  row takes it to 10 while visible.
- **Self-test**: new PHASE8 line — `PHASE8 custody transport
  reliability OK blip=entity wd=18s reroutes=2 fallback=25m
  cancel=row` (`CustodyTransportSelfTest`: watchdog constant
  shape, a reset machine's zeroed blip/watchdog fields, the
  cancel gate's stage shape — poked and restored whole,
  native-free).

Hardware retest: request transport → one feed line with the
unit's name, distance and ETA, and a blue blip on the unit;
the blip is gone once the job completes. Block the unit's
path and wait ~20 s → "Transport re-routed" and a fresh unit
spawns closer; it arrives and loads as before. Cancel
mid-wait → the unit is handed back, the prisoner stays in
standing custody, the Cancel row disappears, and Request
Transport works again at once. After the first prisoner
boards, the Cancel row is gone.

## Transport prisoner lifecycle fixes (2026-10-20)

Group B of the consolidated audit's ranked fix list
(AUDIT-E §8, findings E-01 + E-03), built on the Group A
build (`d4db59da…`): **798,720 B, SHA256
`a452e521fd8c01e537d1bfe1012375eb2120e51c248b45ae785105f0eb1421e3`,
ModuleId `fb4f4bc211124a1bbbf61fd05025231426fb2503`** —
fingerprint 5/5, signature PASS, post-checks PASS,
byte-identical double build, zero warnings,
`TASK_ARREST_PED` census 0 (source + binary), binary
strings compulink 0 / compulite 0 / computelink 8.

- **E-01 — a dead/cleared transport prisoner now clears.**
  The transport tick's validation walk detects a committed
  prisoner who died or vanished; it now clears his custody
  entry through `CustodyClearEntry(idx, false)` (cuff prop
  stripped, entry blip removed, slot zeroed) as part of
  removing him from the job, guarded by the walk's own
  checks (index in range, entry still Transport, ped
  match — an entry already cleared or reused is never
  touched). Previously he was only compacted out of
  `g_ptx`, burning one of the 4 custody slots and leaving
  the cuffs prop on the corpse until duty drop —
  supervision's transport branch continues before its
  dead/gone clear, so the walk is the clear's one home;
  supervision is unchanged. Survivors compact and ride
  exactly as before; if the count empties, the existing
  `CustodyTransportFail(true)` path proceeds over the
  survivors, and Fail's survivor behaviour is unchanged.
- **E-03 — compaction no longer inherits load sub-state.**
  When the removed prisoner is the current boarder
  (`i == loading` in Loading), `step`/`at` reset to the
  fresh enter window (`step = 0`, `at = now + kPtxEnterMs`)
  so the shifted prisoner runs his own enter/warp ladder
  instead of fail-cleaning at the removed prisoner's
  stale confirmation deadline. Same shape in Walkup: if
  the removed prisoner is the walk target (`ped[0]`, the
  lead the driver's go-to names), `step = 0` and the walk
  timer `at = now`, so the go-to re-issues to the new lead
  instead of walking to the removed prisoner's position
  until the 20 s timeout. Survivor index arithmetic is
  unchanged.

Hardware retest: commit two prisoners — kill one en route:
his custody slot frees at once, no prop left on the corpse,
and the survivor books normally. Kill the first prisoner
during his Loading confirmation beat: the second warps in
and the job delivers. Kill the lead during Walkup: the
driver walks to the surviving prisoner.

## Standing return clears the ped's task (2026-10-20)

Item 12 of the consolidated audit's fix list (AUDIT-E §8,
finding E-04), built on the item 11 build (`cf876aab…`):
**806,912 B, SHA256
`7e71495ffef0c136e462ba567b6731f34103e778eda4570bad6983d1dd47f4d8`,
ModuleId `b8d0987bdd28c1c436413877e72488b17f313286`** —
fingerprint 5/5, signature PASS, post-checks PASS,
byte-identical double build, zero warnings,
`TASK_ARREST_PED` census 0 (source + binary), binary
strings compulink 0 / compulite 0 / computelink 8.

- **E-04 — `CustodyToStanding` now clears the current
  task.** The return to standing (grab detach, blip off,
  state/watch reset, cuffed re-presentation) previously
  left whatever task the exited state had issued running
  ownerless: an uncuffed arrested ped toggled out of
  Follow (or stood down when the officer entered a
  vehicle) kept his `TASK_FOLLOW_TO_OFFSET_OF_ENTITY`
  forever — the arrest leg early-returns on `!cuffed`, so
  no owner ever revoked it — and a prisoner whose
  Transport was cancelled (or failed) during Loading
  step 0 kept his in-flight enter task and seated himself
  in the dismissed van. The return now runs
  `CLEAR_PED_TASKS` under the tree's standing discipline
  (`ProbeStopNatives()` + the `g_sn.clearTasks` probe
  gate, the CustodyGrab / CustodyStandStill shape),
  placed before the cuffed re-presentation so the cuffed
  idle issued there survives the clear. All 12 callers
  were censused first: none issues a task before the call
  and relies on it surviving, and none issues one after
  except through the standing owners — a detained ped's
  hands-up is re-issued by the S1 watchdog on the next
  scan (`holdAt` zeroed), a cuffed arrested ped is
  re-presented inside the call and maintained by the
  arrest leg, an uncuffed arrested ped simply stands.

Hardware retest: uncuffed arrested ped — Follow on →
Follow off → he stands, does not trail you. Cancel
Transport during the boarding beat → the prisoner stays
standing, never seats himself in the dismissed van.

## Seams and deviations

- **Resist**: the scenario Resist outcome was deferred to Custody,
  but CUSTODY-PREP does not cover it — the roll is left exactly
  as-is, per the brief's condition.
- **Cold detain of an ambient ped**: not in the prep's scope. Entry
  into custody is the stop flow (Ped menu) or a tackle.
- **Recruit a nearby cop as transport** (Arrest Manager's other
  option): waits on the Backup subsystem; the dispatched unit is
  the only transport.
- **"Leave in their own car"** optional release: skipped; Release
  takes the ped out of any vehicle.
- **First-use hardware check**: the hand-over press is D-pad Right
  *in a vehicle* — it rides the frontend control (190), which fires
  in vehicles (CompuLite's opener proves the class). Whether it
  coincides with any stock in-vehicle Right binding (the
  headlight-74 question) is a first-run observation item: watch the
  headlights on the first hand-over press.
- **Guard degradation**: if `s_m_m_prisguard_01` hasn't streamed in
  by the fade deadline (3.5 s), the hand-over places the prisoner
  alone; the booking write is unaffected.
