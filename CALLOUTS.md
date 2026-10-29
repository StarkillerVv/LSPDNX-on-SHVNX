# CALLOUTS — dispatch, the offer card, and the eight archetypes

Built 2026-10-19 on the Custody build (bb89791f). Governing spec:
`docs/CALLOUTS-PREP.md` (read in full) + `docs/CALLOUT-ROSTER.md`.
One cumulative NRO; everything else untouched (Custody incl. its
PHASE8 lines, CompuTeLink, Radar/ALPR panels, duty flow, TM/Scene,
pullover, DLS).

**Follow-on (2026-10-19, on the §2b build 29d5d8cd): the
Callout Manager (prep §0b)** — the Dispatch page's last row
opens a temporary page listing the whole roster with filters,
locks, and force-start through the shipped offer/accept path.
See "The Callout Manager" below; the boot self-test gains a
fourth PHASE9 line for it.

**Staged scene build (2026-10-20, Group D audit-fix build
`51e10046…` — B-01):** `CalloutModelReady`'s `WAIT(0)`
busy-wait (up to 2 s per model, ~12 s per accept, every
other machine frozen) is gone. Scene builds, the A5 duty
props and the scene tow now run as stored plans executed
across ticks: models are rolled once by the planner (the
RNG is not reproducible across passes), each step's model
streams in while the rest of the mod keeps ticking, and a
step spawns — with its weapons/health/seating effects, in
the same call — the tick its model lands. Resident models
still build the whole scene inside the accept. Per-model
deadline 2 s (a model that never loads skips only its
spawn, in the old failure shape), overall build deadline
20 s; the scene machine stands down until its build lands,
so arrival and interactions never open on a half-built
scene, and every requested model is released on spawn,
on timeout and on a mid-load scene end (J-05(b)).

**Scenario pack (2026-10-20, Group E audit-fix build
`4abdbd2e…` — C-F2 + C-F3 + C-F4):** Manhunt (A6 v16) flees
again — the warrant-guarantee promotion is held for v16
until arrival, so the arrival chase gate gets first claim
on stage 0 and `PursuitStartFromCallout` latches (if the
chase gate's own conditions are not met on arrival, the
guarantee proceeds in that same tick; variants 0/7 are
unchanged). The A6 warrant skins (descriptors 49/50, both
variant 0) no longer dead-end when Check ID's flee branch
sets stage 3: the scene tick now runs the existing threat
sweep for A6 v0 stage 3, so a custody claim on the fled
subject ends the call as arrested (outcome 1), getting
>300 m away ends it as fled (outcome 2), and death as
resolved (outcome 0) — all through `CalloutEndScene`, no
new outcomes, no new menu. And pursuit is now a callout
busy state everywhere the tree gates offers: `PursuitActive()`
joins `CalloutOfferGate`, the A/B offer read gate
(`offerInputFree` — the menu-closing B still never refuses,
via the standing `offerBtnBlock` discipline), and the
Callout Manager's force-start, which refuses mid-pursuit
with a Dispatch feed line.

**HATE pin + scene tow hook (2026-10-20, Group F audit-fix
build `2322e4f5…` — A-02 + A-03):** two dead literals.
`ProbeCalloutNatives` gated the combat HATE pin on an
orphan hash (`0x60570658b60feb9a`, matching no native), so
`CalloutCombatPed` never ran its
`SET_PED_RELATIONSHIP_GROUP_HASH(p, 0x2246d2a3)` and
callout combat peds fought unpinned; the probe now uses
the real hash `0xff4beb6cff55a013`, paired with the
already-correct `TASK_COMBAT_PED` gate. And the scene
tow in `CalloutTowTick` attached at bone 0 with a zero
offset (`false` passed for the INT bone index); it now
mirrors the §20 stop tow's MG-verbatim arguments exactly
— bone −1 (the hook), offset (0.0, −1.5, 0.0) — so a
towed callout car hangs on the hook like the stop tow.

**Self-test numbering note (per the brief): the prep's PHASE8
lines ship as PHASE9** — Custody took PHASE8 first. The boot
self-test gains three counted checks:

```
PHASE9 callouts t1=60 t15=9 arch=22/9/4/12/6/24/4/2 OK
PHASE9 callouts store roundtrip OK
PHASE9 callouts machine dryrun OK
PHASE9 callout manager rows=142 locked=59 OK
```

(descriptor-table integrity + per-archetype counts with the
generated zone table's count asserted, the settings store's
pack/unpack roundtrip, and a native-free dry run of the
registry + state walk + outcome classes.)

## Framework

- **Availability** is a session flag, DISTINCT from on-duty,
  defaulted OFF each boot, cleared when the officer goes off
  duty. Offers require: on duty + available + no active stop +
  no custody entries + no transport/booking in flight + no
  menu/shell/placement/scene-capture contexts open. The cadence
  tick returns before any work while the gate is closed — **zero
  scanning while idle or unavailable** (the optimization
  contract).
- **Cadence** by the Dispatch page's frequency: Low ~4–6 min,
  Normal ~2–4 min, High ~1–2 min (rolled per offer). Decline /
  expiry arms a flat **60 s** cooldown; a Code 4 arms **90 s**.
- **One callout at a time.** State machine: Idle → Offer →
  Active → Idle, all transitions through the registry release.
- **Store LXP10** (tag `0x4C585041`, `callouts-a.bin` /
  `callouts-b.bin`, journaled SavedSettings<8>): frequency,
  lifetime responded, lifetime offered, lifetime Code 4s.
  Availability is never persisted.
- **Events**: `EV_CALLOUT = 20` (api.h) — a = descriptor idx,
  b = outcome (0 offered, 1 accepted, 2 resolved, 3 arrested,
  4 escaped, 5 ended, 6 abandoned, 7 false alarm, 8 declined).
  Session counters publish to stations.txt (`callouts:` line).

## The Dispatch page (main menu, page 15 — "LSPDNX - DISPATCH")

Rides the main menu next to Scene (10) and Tools (13), same
pattern. Rows:

| # | Row | Behavior |
|---|-----|----------|
| 0 | Available for calls | On/Off (Left/Right or A); turning on starts the cadence clock; turning off withdraws a pending offer |
| 1 | Callout frequency | Low / Normal / High (persisted) |
| 2 | Current callout | readout: None / "Offer: {name}" / {name} |
| 3 | Responded (life) | readout: the persisted lifetime responded count (the persona-stat write) |
| 4 | End current callout | "End" only while a callout is active; A ends it through the registry (uncounted) |
| 5 | Backup suggested | ONLY while a suggestion is live (Backup build, conditional — see BACKUP.md); A sends the units |
| last | Callout Manager | "Open" — A opens the Manager page (below). Row 5 at rest, row 6 while a suggestion holds row 5: the Manager is the LAST row in every state (prep §0b) |

Footer: "Available is separate from on-duty - A accepts a
dispatch card, B refuses".

## The Callout Manager (prep §0b — temporary page 22)

The roster made playable, dual-purpose: the audit soak's test
harness (every callout startable on demand) and an in-game
"request that call" tool.

- **Page mechanics**: page 22, **family 8 — a family of one**,
  so it sits in NO LB/RB cycle (the Custody-page pattern,
  tightened: even its own cycle is just itself, and the tab
  strip never shows). `MenuTick` intercepts the page whole.
  **Exit rule (his word, 2026-10-19 05:33): BOTH exits land
  back on the Dispatch page** — selecting a callout starts it
  AND returns to Dispatch (cursor on the Manager row; the
  status rows there show the now-active call); Back returns
  starting nothing. The menu's own close paths (B, LB + Up)
  are re-routed to Dispatch by the page's tick — **no exit
  path leaves the menu from the Manager page**.
- **Panel width (2026-10-19, his screenshot)**: the Manager is
  the one wide page — `DrawMenu` gives page 22 the
  CompuTeLink-computer width (**0.70** vs the standard 0.265)
  through a per-page width term in the shared renderer (no
  private renderer), and its value column moves to a fixed
  tag column 0.20 in from the wide panel's right edge, so the
  tier / lock tags line up in one column on every row. In the
  standard panel the roster's longest names ran at fit scale
  ~0.15; at 0.70 the fit audit (tree metrics, `MenuTextEm`)
  shows every string at full base scale — worst name
  ("Roadway Hazard - Person In Traffic") 0.178 of a 0.482
  label budget, worst tag ("T4 - needs Choreography") 0.128
  of 0.192, Filter slider span 0.088. Title band, selection
  band, rows and footer span the wide panel; scrolling
  (18-row window), the Filter's 14 views, force-start and the
  exit rule are unchanged, and no other page's geometry
  moved.
- **The list**: one unified list — the 83 shipped descriptors
  (startable), then the 59 locked roster rows
  (`kCalloutLockedDescs`, a static table of the prep §7 Tier
  3 / Tier 4 names exactly as written there). 142 rows; the
  18-row panel shows a window (Filter row + 17 entries) over
  an absolute selection with scroll — Up/Down move through
  the whole filtered list, the window follows.
- **Filter row** (row 0, Left/Right or A cycles): **All /
  Tier 1 / Tier 1.5 / Tier 2 / Tier 3 / Tier 4 / Archetype
  A1–A8** (14 views). Tier views partition the list (60 / 9 /
  14 / 9 / 50); archetype views hold shipped rows only.
- **Rows**: name as the label; the value is the tag —
  `T1 - A1` style for shipped rows (the table's internal
  tiers map 1→T1, 2→T1.5, 3→T2), **`T3 - needs Backup`** /
  **`T4 - needs Choreography`** for locked rows (the lock
  reasons: Tier 3's skins wait on the Backup/services tier's
  build-out, Tier 4's on the choreography pass). Locked rows
  carry no archetype (prep §7 assigns none), so they appear
  in All + their tier view only. While a callout is active
  or an offer is pending, shipped rows read "Callout in
  progress" instead of their tag.
- **Force-start**: A on a startable row runs
  `CalloutForceStart` = `CalloutStageOffer` (the offer body
  factored out of `CalloutMakeOffer` — spawn rolls, offered
  stat, EV_CALLOUT outcome 0, the dispatch card, the beep)
  followed immediately by the shipped `CalloutAccept` (spot
  picker → scene build → registry → EV_CALLOUT outcome 1 →
  Backup auto-dispatch seam). The offer STAGE — the 30 s
  card window and the A/B reads — is the only thing skipped;
  downstream a forced call is indistinguishable from an
  offered one, Code 4 counts it the same. A spot failure
  lands exactly where an accepted offer's does ("unable to
  route" + 60 s cooldown, back to idle) and still returns to
  Dispatch.
- **Rules**: on duty required (off-duty A refuses by feed
  line and stays); one callout at a time — a live scene OR a
  pending offer locks the startable rows (A refuses by feed
  line); a locked row's A answers with its lock line. All
  refusals stay on the page. Force-start works **regardless
  of the Available toggle** (§0b is silent on it; the toggle
  gates the cadence offers, not a deliberate request) and
  does not change the toggle. The descriptor's region tag
  gates the dice only, so a county call (Poaching, Tractor
  Pursuit) can be forced in the city — the harness is the
  point.
- **Not rows**: the Tier 3 tail's coroner-grade DeadBodyFound
  upgrade (an upgrade note on a shipped call), "InjuredCop
  skins" (the base call is the Tier 3 row), the
  StarChase/explosives class (a deferral class), and Aliens
  (his call, unmade — excluded everywhere).

## The offer card (his visual spec, prep framework item 2)

**RESTORED (2026-10-20, his order: "Bring back the original
dispatch callout box and put the a accept b cancel right
under it"):** the offer is once again the **original
dispatch box** — the game's advanced feed-post card, posted
ONCE by `CalloutStageOffer` through `CalloutPostCard` mode 0
(the round-1 compact composition) — and card round 2's
custom per-frame panel (2026-10-19 evening) is **retired**:
its draw, geometry and 66 calls/frame are gone from the
tree. The card, exactly as posted:

- icon left: **CHAR_CALL911** (same post machinery as the
  Code 4 cards below)
- title: **DISPATCH**, subtitle: the dept line — the on-duty
  agency's line: LSPD / Port Authority / USCG-agency → "LOS
  SANTOS POLICE DEPT.", LSSD / Blaine SO → "LOS SANTOS
  COUNTY SHERIFF", SAHP → "SAN ANDREAS HIGHWAY PATROL",
  SAPR → "SAN ANDREAS PARK RANGERS", others → the agency's
  foundation name
- body line 1: `Call: ~b~{name}~s~` (the name in blue)
- body line 2: `~y~{zone}~s~ - Code {2|3}` (the zone in
  yellow, the response code riding the same line)
- body line 3, **directly under the call lines, inside the
  same post**: `~g~A - Accept~s~   ~r~B - Refuse~s~` — A
  green, B red, in the feed's own colour codes. No
  `DISPLAY_HELP` (it renders at the TOP of the screen — the
  round-1 defect round 2 was built to escape), no separate
  drawn element, nothing of ours at the bottom-left while an
  offer stands
- fallback (messagetext native unregistered): the same text
  heads a plain ticker post with a bare `DISPATCH` line
- one post per offer, at offer start; no re-post cadence
  (round 1's behaviour, unchanged)

Why the reversal: round 2 traded the feed post for a drawn
panel to get bigger text and the A/B row in one box; he
preferred the original box. The A/B line now rides INSIDE
the feed post, which is the one thing round 1 lacked. Text
size is the game's feed size again — that is the accepted
trade of this restore.

**Update (2026-10-21 23:13):** the card above is again the
live offer surface (it was displaced for one evening by the
drawn two-box offer — see "The offer surface" below, whose
REVERSAL note governs). Two lines differ from the composition
above: the Tier B RP detail line rides as body line 3, and the
response line trades the coloured letters for the glyph
tokens — `~INPUT_FRONTEND_ACCEPT~ - Accept   ~INPUT_FRONTEND_CANCEL~ - Refuse` —
so the game draws the real A / B button icons.

The **Code 4 cards** post through the same game's advanced
feed notification (`END_TEXT_COMMAND_THEFEED_POST_MESSAGETEXT`,
hash-verified in dev_ng + the SDK header + host index):

- icon left: **CHAR_CALL911** (verified present in the Switch
  build's texture census — `char_call911.ntd`, scaleform_generic)
- title: **DISPATCH**, subtitle: the dept line (as above)
- body: `Call: ~b~{name}~s~` / `Code 4 - scene clear` or
  `Code 4 - false alarm` (compact form, 2026-10-19:
  "Reported in" and the separate Code line are gone; the
  fallback ticker heads itself with a bare `DISPATCH` line)
- If the messagetext native were unregistered, the same text
  falls back to the plain ticker (probe-gated at first frame).

- **Accept = A, Refuse = B** while the offer is up (~30 s;
  his spec 2026-10-19, replacing Y): the reads are
  `INPUT_FRONTEND_ACCEPT` (201) / `INPUT_FRONTEND_CANCEL`
  (202) — the menu system's own buttons — plain + disabled
  (CtrlJust); passive reads, nothing is suppressed for a
  card. Because A/B are consumed across the tree, the reads
  stand down while a competing context owns them (any menu,
  the CompuTeLink shell, the selector/locker scenes, TM
  placement — the offer gate's own context terms, plus an
  active stop, a custody transport, a booking, the fleet
  test), and a block latch swallows the press that closes
  such a context so it cannot also answer the offer on the
  same frame. Refusal rides the expiry path
  (`CalloutDeclineOffer`, log word "declined", silent like
  expiry, 60 s cooldown). Expiry = decline.
- No scanner audio (per the prep; frontend beeps only — SELECT
  on offer, NAV_UP_DOWN on accept / Code 4).

Zone names: `GET_NAME_OF_ZONE` (hash-verified) → the generated
zone table (`src/callout_tables.h`, from the generator
`tools/gen_callout_tables.py`): 94 unique zones from LSPDFR's
regions.xml with region classes + display names (the game's
zone label text, shipped as data — the port's dev_ng carries no
GET_LABEL_TEXT). Region class drives the flavor gates (county
skins roll only in county zones, city skins in city zones).

## Locations

250–500 m spawn band, precomputed tables only:

- **MVA skins** (flag): nearest point from EverydayCallouts'
  shipped spawn XMLs, ported as data — 315 points (MVA 1) /
  150 points (MVA 2), within 150–1200 m.
- **Everything else**: up to 6 tries of a random bearing at
  260–480 m snapped through
  `GET_CLOSEST_VEHICLE_NODE_WITH_HEADING` (hash-verified),
  accepted at 230–560 m. No spot → the offer is dropped with a
  feed line and the 60 s cooldown (never a stuck state).

## The scene registry (cleanup proof)

One `CalloutScene` struct owns everything a scene spawns:
≤4 peds (with roles), ≤2 vehicles, ≤8 TM prop handles
(owner-flagged in the TM placed set; TM scene saves compact
past them), one service tow (veh+ped), the blip, plus all
per-scene scratch (stage, dwell, rolls) — **no shared globals**.
`CalloutEndScene` walks it on EVERY exit path:

- Code 4 (resolved / arrested / escaped / false alarm) — counted,
  writes responded + Code 4 stats, posts the Code 4 card
- End current callout (Dispatch page) — uncounted
- officer down (outcome 6), 12-minute timeout (5), abandon
  (>650 m for 10 s, outcome 4)
- off duty (silent, outcome 8) — also withdraws a pending offer
  and clears availability

Release rules per entity: custody-claimed peds are skipped
(Custody owns them — including a vehicle carrying a prisoner);
the dead are released to engine cleanup; the living are
unblocked, task-cleared and released ambient; vehicles near the
officer are deleted, far ones released; TM props are deleted
by handle from the placed set; the service tow drives off
ambient when crewed. The bookkeeping half (register / walk /
empty invariant + capacity discipline) is what the PHASE9 dry
run asserts.

**The scene blip's lifecycle (2026-10-21)** — one owner, the
callout subsystem, in both directions. CREATE: `CalloutMakeBlip`
at the accept finisher (routed, long-range, sprite 1 / colour
3). KEEP: `CalloutBlipKeep` on the 500 ms scene tick proves the
blip still exists and replaces it at the anchor if the game
took it — no code path in the tree removes or hides it
mid-scene (every `REMOVE_BLIP` is field-scoped or
graveyard-bound with this handle in the live set), but the game
drops blips on this port (the station keeper's shipped "the
game took it" branch is the precedent), and his drives lost it
mid-route while the call stayed live. BURY: every ending above
funnels through `CalloutEndScene`, whose verified burst
(`StopRemoveBlip`) runs as before — and the handle is recorded
in `buryBlip` first, so `CalloutsTick` keeps re-removing it
with the verified sweep remove until the game agrees it is
gone (a handle recycled into a live family blip is dropped
from the burial, never removed). His hardware report that
closed the class: Parking Dispute spoken to + warned + ended
with the blip standing, and blips vanishing en route on most
drives.

**The offer surface (2026-10-21, supersedes the 2026-10-20
feed-post offer)** — an offer is TWO stacked DRAWN boxes in the
shared dispatch-box construction (`DrawDispatchBox`): the
dispatch box (DISPATCH / dept line / `Call: <name>` /
`<zone> - Code <n>`, rows prebuilt by `CalloutStageOffer`) with
the response box directly under it, same width, carrying only
`A - Accept` (green) / `B - Refuse` (red). Accept → the
response box closes and the dispatch box STAYS for the whole
callout as the live box (DISPATCH / call name / objective —
the retired a4a8f10f live panel's rows); refuse/expiry → both
close; every ending → the box closes. The Manager's
force-start stages and accepts in one press, so its offer box
never draws — only the live box stands. Per-frame draw counts
(CR-03 method): live 26 (the diet build's count), offer phase
34 + 18 = 52 inside the ≤30 s window. Code 4 outcomes still
post as feed cards (`CalloutPostCard` modes 1/2).

**REVERSAL (2026-10-21 23:13, his order: "bring back original
dispatch card and keybind text with game icons")** — the
offer surface is the **feed-post card again**: `CalloutPostCard`
mode 0 is restored and `CalloutStageOffer` posts it once per
offer — CHAR_CALL911 icon, DISPATCH title, dept-line subtitle,
body: `Call: ~b~{name}~s~` / `~y~{zone}~s~ - Code {2|3}` (the
offer-time zone, as the original card carried) / the Tier B RP
detail line / the response line
`~INPUT_FRONTEND_ACCEPT~ - Accept   ~INPUT_FRONTEND_CANCEL~ - Refuse`.
The point of the reversal: the card is **game-rendered**, so
the `~INPUT_*~` tokens substitute and the line shows the real
A / B button **glyphs** — the only keybind icons that exist on
this port (the font / texture-dictionary / atlas routes were
all proven closed the same evening; our own drawn text cannot
substitute the tokens). The drawn offer box + response box
are **removed** (not dormant): the draw branch, the response
box, and the `offerDept` / `offerCall` / `offerZoneLine`
prebuilds are out of the tree; `offerDetail` stays (the card
reads it). The offer lifecycle is otherwise byte-identical —
staging, the ~30 s window, the A/B reads (201/202) with the
offerBtnBlock latch, the competing-context gates, silent
refusal/expiry, accept → `CalloutFinishAccept`; on accept the
card retires feed-way (a feed post expires on the game's own
schedule — the original never removed it actively), on
refuse/expiry the post is simply never answered. Manager
force-starts stage + accept in the same press, so theirs
never stands as an answerable offer. The **live box and the
pursuit box are untouched** — still `DrawDispatchBox` at the
bottom-right placement (0.218 / 0.940), counts unchanged
(live 26, pursuit 18, stacked 44). CR-03 accounting for the
offer phase: the drawn offer cost 59 per-frame draws (41 the
5-row box + 18 the response box) inside the window; the
restored card costs **zero** per-frame draws of ours — the
game renders it — plus a one-shot 3-call post at stage time.

**Placement (2026-10-21 11:25, his order + annotated photo)** —
the whole dispatch-box family (offer pair, live callout,
pursuit) moved from the above-minimap anchor (left 0.016,
bottom 0.790) to the **bottom of the screen, right of the
minimap**: left edge **0.218**, standing bottom edge **0.940**,
stack growing upward. The minimap's extent on his captures:
x 0.068–0.208, top ~0.789, health/armour bars under it ending
~0.94 — so 0.218 is its right edge + a 0.010 gutter, and
0.940 is the minimap assembly's own bottom (also the radar
readout's lower-margin class: its text top is 0.943, so the
boxes end above its band, and `ToolsSuspended` — CalloutBusy
/ PursuitActive — keeps the readout off any frame a box
stands anyway). In the bottom-anchored stack the response box
is the LOWER of the offer pair (bottom spot, [0.909, 0.940])
with the taller call box above it ([0.797, 0.903]) — the
tall-over-short proportions of his drawing, the pair totalling
0.143 against the minimap band's 0.151; on accept the call box
settles to the bottom spot as the live box ([0.859, 0.940]).
The helptext band over the minimap is the game's alone now.
Geometry only: content, rows, colours, widths and per-frame
counts unchanged. (The offer pair's two spots above are
history since the 23:13 reversal — offers are feed cards
again; the live callout and pursuit boxes keep this placement
exactly.)

## Archetypes and skins shipped

All skins are **static const descriptors** (name / tier /
archetype / variant / code / region / weight / flags) on eight
builders — Tier 1 = 60, Tier 1.5 = 9, Tier 2 = 14, **total 83**
(the per-archetype counts below include the Tier 2 skins, as
the self-test's `want[8]` asserts: A2 +1 armored, A4 +3 moving
offences, A6 +10 stolen/manhunt/HSP):

- **A1 talk & resolve (22)** — Question → Warn/Cite/Arrest/Let
  Go; dispute pairs (two peds), subject+vehicle, welfare,
  drunk (Breathalyzer on the stop impairment brackets), bench
  sleeper (Wake), sergeant-requested (Observe dwell).
  T1: Welfare Check, Noise Disturbance, Noise Disturbance -
  Band, Parking Dispute, Drunk Person Causing Disturbance,
  Public Urination, Customer Refusing To Leave, Trespassing,
  Trespassing - Motel, Trespassing - Property, Trespassing -
  Taxi Yard, Neighbor Harassment, Domestic Dispute, Store
  Dispute, Taxi Driver Dispute, Delivery Driver Dispute,
  Garbage Collection Dispute, Blocked Driveway Dispute, Fish
  Harassment (county). T1.5: Park Bench Sleeper, Sergeant
  Requested, Indecent Exposure.
- **A2 armed threat (9)** — approach roll at <25 m: armed
  singles 45% surrender / 30% flee / 25% fight; fight pairs 60%
  break up / 40% one attacks the officer; shots-fired pair
  biased to crossfire/flight. Order: Drop the Weapon row (60%
  drop). Fight, Bar Fight, Person With Knife, Knife Attack,
  Open Carry, Brandishing Weapon, Shots Fired, Public Peace
  Disturbance.
- **A3 scene secure (4)** — body (health-zeroed at spawn),
  construction body + witness + the sprayer variant (slumped
  driver, Check Driver → Search → Log & Clear — which now
  dispatches EMS/coroner through the Better EMS seam, Tier S
  S9 — tow for the car). Dead Body Found, Construction Worker
  Dead, Unresponsive Driver (renamed from Possible Sprayer,
  Tier S S3); T1.5 Pool Accident (body builder).
- **A4 vehicle incident (12)** — MVA 1/2 on the Everyday tables
  (INI flavor: 50% intoxicated driver, 35% flee-on-sight for
  MVA 1), broken-down (hood up; Assist = 5 s repair → drives
  off; or tow), shoulder stop (hazards), no-lights (warn →
  drive-off, equipment citation), illegal parking (car only:
  Ticket Vehicle files against the owner record via the shared
  plate store, or tow), generic accident, truck crash, T1.5
  Reckless Dirt Bike. The tow is a scene-local service unit on
  the section 20 pattern (drive-in, real
  `ATTACH_VEHICLE_TO_TOW_TRUCK`, delete-in-place fallback,
  depart, despawn >120 m).
- **A5 traffic duty (6)** — TM synergy: cones/barricades/work
  light auto-place on arrival (owner-flagged), 45 s hold-the-
  scene dwell resolves; road repair adds two worker peds;
  A3 body scenes and the Truck Crash dress the same way since
  Tier A. **Speed Trap spawns nothing** — since the
  2026-10-21 coherence Tier A it is ANCHORED: it resolves
  when a stop begins within 50 m of the posting or 3 radar
  overspeed captures land within 50 m of it (map-wide counts
  no longer complete it); blocking-traffic = warn (drive-off)
  or tow; Traffic Control's crash driver takes the A4 verb
  set (Speak / Breathalyzer / Tow) and Lane Closure is a
  crew-only scene (no crash car) since Tier A. Traffic
  Control After Crash, Lane Closure, Road Repair Assistance,
  Speed Trap, Blocking Traffic, Vehicle Blocking Traffic.
- **A6 warrant / suspicious (25)** — warrant skins guarantee
  the wanted flag (persona + CompuTeLink record written once the
  persona generates; Check ID → 55% comply / 45% flee);
  suspicious skins roll 15% into a dry A8 at spawn; parked car
  = Run Plate against the shared ALPR/plate store (stolen →
  tow); citizens arrest (holder + wanted suspect); supervisor
  stop (Observe dwell 20 s); poaching is county-gated with a
  carbine. Warrant For Arrest, Outstanding Arrest Warrant,
  Suspicious Person, Suspicious Vehicle, Suspicious Car,
  Suspicious Parked Car, Suspicious Activity Parking Garage,
  Suspicious ATM Activity, Poaching, Citizens Arrest,
  Supervisor Traffic Stop; T1.5 Suspicious Noise Behind
  Business, Vandalizing, Suspected Stalking; T2 Toilet Paper
  Bandit (moved from A8 by the 2026-10-21 coherence Tier S —
  an A6 v1 prankster scene, no A8 roll).
- **A7 robbery in progress (4)** — robber (+clerk hands-up;
  bank adds guard (no pistol, interim) + clerk hands-up);
  arrival <35 m: 60% opens fire / 40% flees; resolution when
  every robber is dead, in custody or escaped (the threat
  sweep — a fled robber now takes a wanted record, Tier S
  S9). Store Robbery In Progress, Active ATM Robbery,
  Silent Store Alarm (50/50 robbery / dry A8 at spawn),
  Bank Needs Assistance (**the BankRoll 50/50 WORKS as of
  the 2026-10-21 coherence Tier S build (C-F1 fixed)**:
  roll <50 builds the A1 v3 clerk assist — speak with the
  clerk, then Warn / Cite / Leave; roll >=50 builds the
  A7 v3 armed robbery; dispatched Code 3).
- **A8 false alarm (1)** — nothing spawns; 8 s on scene (or
  the page's Report False Alarm row) closes it as a false
  alarm (counted, Code 4 card says so). Fake Call only —
  Toilet Paper Bandit moved to A6 in the 2026-10-21
  coherence Tier S.

**Tier B placement (2026-10-21 coherence pass).** Six
descriptors anchor at NAMED PLACES instead of road nodes:
the store family (Store Robbery In Progress, Silent Store
Alarm, Store Dispute, Customer Refusing To Leave, Suspicious
Noise Behind Business) at one of 26 real stores (anchor =
the shopkeeper's counter point, from AssortedCallouts'
shipped store census, generated into `callout_tables.h`),
and Bank Needs Assistance at one of 3 street-level bank
branches (bob74 IPL coords). The picker chooses randomly
among the 3 nearest places in the 80–1200 m band and falls
back to the road-node picker when none is in band; the MVA
tables now also pick randomly among their nearest 4 in band
(the same-corner determinism is gone). The live box's title
row carries the place name. Time windows gate the dice
(hard filter): Noise/Band 18–02, Bar Fight 18–04, Sleeper
22–06, Driving Without Lights 19–06, Pool Accident 08–20.
Agency weighting: SAHP doubles A4/A5/Tier-2 skins, SAPR
trebles Poaching and doubles county skins, the Sheriff
halves city-only skins. The offer box carries a fifth row —
the RP detail line — and the card's zone is re-read at the
SCENE at accept (it was the player's offer-time zone).
Backup auto-dispatch now keys off the corrected dispatch
code: a Code 2 call never earns a Code 3 suggestion. Spot
tables for ATMs, motels, garages, bars, pools, construction
sites, driveways, waterside and the taxi yard are NOT in
this build — no grounded coordinate source for them exists
in the workspace yet; the machinery takes them as data when
one lands.

Interaction: on foot at the scene (≤6 m of the anchor, after
arrival) a prompt offers **D-pad Right → the Callout page**
(family 6, page 16 — rows built per archetype/variant/stage
from one action builder; DoorLock yields the press via
`CalloutHolds()`, the CustodyHolds precedent). A slim
**objective panel** (bottom-left, prebuilt by the 500 ms tick,
drawn per-frame) shows a `DISPATCH` title bar, the call name
and the current objective — compact form 2026-10-19 (0.270
wide, three rows, lifted into the feed band above the
minimap; it previously sat at 0.300 wide over the minimap
with `DISPATCH - {name}` as its title), then **small + low
form 2026-10-20** (his photo order: "Live dispatch box is
too big and should be down the screen right next to the
minimap"): **0.238 wide, 0.081 high, rows at 0.27** (title
bar at the panel top, name +0.027, objective +0.052), left
edge 0.016, and **bottom-anchored — the bottom edge sits at
0.790**, just above the minimap's top edge (~0.80 at the
default safezone, ~0.010 clearance), growing upward. The
pursuit panel shares this anchor and left edge; when a
callout-born pursuit keeps both panels live (the callout
stays active at stage 20 until the pursuit resolves), the
pursuit panel stacks directly above this one. Fit is
host-verified against the tree's `MenuTextEm` metrics: the
longest of the 83 call names renders 0.144 and the longest
objective line 0.157 at 0.27 against the 0.222 inner
budget, and both rows route through `MenuFitScale` so
nothing can clip. Draw count unchanged. Scene arrests use the Custody recipe verbatim
(claim + cuffs + hands-up + EV_ARRESTED; TASK_ARREST_PED census
stays 0) — book the prisoner through Custody as usual; the
scene's threat sweep notices the claim and closes the call as
arrested. Citations file through `RecFileCitation` with the
penal pack's own names (disturbance / equipment / reckless /
hunting found by name search at runtime).

## Seams

- **Radar/ALPR suspend predicate** gains `|| CalloutBusy()`
  (the seam the Tools build named).
- **DoorLock** yield list gains `!CalloutHolds()`.
- **TM**: `TmPlaced.callout` owner flag (+ save compaction).
- **Custody**: claims from scenes; the registry release skips
  custody-owned peds/vehicles.
- **Pursuit (future)**: A2/A7 flee paths and the MVA flee roll
  currently end in foot flight + the threat sweep's escape
  outcome; the vehicle-flee skins are Tier 2 by the prep and
  are NOT in the table.
- **Backup (future)**: no callout here requests units; the
  ResponseBackup-style auto-dispatch maps by archetype when
  Backup lands (Tier 3 gate).

## Not shipped (per the prep's tiering)

- **Tier 2** — SHIPPED since (the Pursuit build: all 14 skins,
  startable in the Manager like the rest).
- **Tier 3** (backup/service-gated skins) — not built; the
  Manager lists them locked ("needs Backup").
- **Tier 4** (heavy choreography) — not built; the Manager
  lists them locked ("needs Choreography").
- **Aliens** (UnitedCallouts) — excluded everywhere, the
  Manager included; his call, unmade.
- Scanner audio — none (text + beeps only).

## First-use hardware watch items

1. **The messagetext icon parameter (4)** — the card's icon
   slot beside CHAR_CALL911 is a first use of the advanced
   feed layout on this port; check the card renders with the
   911 icon, DISPATCH title, dept-line subtitle, blue name,
   yellow zone.
2. **Response keys + prompt** — A accepts / B refuses
   (INPUT_FRONTEND_ACCEPT 201 / INPUT_FRONTEND_CANCEL 202,
   the menu-proven buttons). First-use checks: the buttons
   answer in free play; they do NOT answer while a menu,
   the CompuTeLink shell, a scene or placement is up (and the
   press that closes one of those must not refuse); the
   offer card's last line renders the A / B **button glyphs**
   (the `~INPUT_*~` tokens, restored 2026-10-21 23:13) with
   `- Accept` / `- Refuse` inside the feed post, directly
   under the call lines, with nothing drawn by us at the
   bottom-left and nothing at the top of the screen.
3. **Zone display names** — transcribed label text (cosmetic);
   the zone→region-class mapping is data-exact from
   regions.xml regardless.
4. Frontend beep cues (SELECT / NAV_UP_DOWN as dispatch
   chirps) — same first-use class as the Tools build's.
