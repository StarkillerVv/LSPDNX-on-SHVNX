# LSPDNX — Feature list

Single ScriptHookV-NX plugin: one all-C++ NRO, no external
plugins. Current build (2026-10-25): **921,600 B**,
SHA256 `71984a4bb6e444b034ef85d4d8c990c89fb38b8e15c6911caa3817134c1aa45c`,
ModuleId `3220d858e638f4b60eac43175640479922ced22b`, built against
the ScriptHookV-NX v1.4.1 SDK (ABI 1, unchanged). The v1.4.1
migration package still carries the 1fd9d0d7 build it shipped
with; the current line (the siren="off" runtime, the lag fix,
the split, then this build) ships as the bare NRO.

This build is the **duplicated-table fix** (docs/specs/TABLES.md) on top
of the **main.cpp split** (docs/design/MAIN-CPP-SPLIT-PLAN.md): the former
45,056-line monolith is now 15 units behind core.h (core, selftest,
doorlock, tools, records_computelink, traffic_manager, custody,
callouts, backup_pursuit, dls, dls_mem, duty, pullover, ped_menus,
menu) — **pure code motion**, same behaviour, self-test counts
identical (boot headline passed=8 / failed=0; 149 counted
Check/Check1/Check2 call sites), Run() tick order unchanged.
The split had left every header table as a per-TU copy
(internal-linkage arrays); all table headers now declare their
arrays `inline`, so the linker keeps exactly one copy of each —
the final ELF contains zero duplicated table objects. All ten
table generators emit the inline form, so regeneration cannot
reintroduce copies. Linkage/structure only: no table content and
no behaviour changed. 1,019,904 → 921,600 B; the remaining
28,672 B over the pre-split 892,928 B is the split's cross-TU
inlining/string cost, not duplication.

> **Scope note.** This list is pinned to the hardware-documented
> build above on purpose: a ✅ here means it ran on a Switch.
> Everything shipped after this pin — v0.9.2, v0.9.3 and v0.9.4
> (the Phase 4 SirenEditor-format lighting, the Megaphone, the
> final siren sound model) — is documented in
> [CHANGELOG.md](CHANGELOG.md) and the release notes, and joins
> this list only when its hardware pass lands.

Status key: ✅ working on hardware · 🔧 built, awaiting hardware verdict

## Core & duty ✅

- Every boot lands **off duty**; a shift interrupted mid-way recovers
  the civilian on the next boot
- Civilian snapshot before the shift (model, 12 components, 8 props,
  weapons + ammo, health/armour — plus a freemode civilian's face:
  head blend, overlay values and eye colour, token-paired to the
  snapshot and restored exactly with it) — off duty restores you
  exactly; if the snapshot save fails, duty doesn't start
- 16 agencies, 30 loadouts (ped models, inventories, weapons) from
  the LSPDFR 0.4.9 data
- Persona store: everyone you meet gets a record — name, DOB, licence
  state (incl. Suspended and court-imposed Revoked), citations, times
  stopped, arrests, wanted — that persists across sessions
- Internal subsystem bus (custom natives + a polled event journal);
  every subsystem below talks through it. Persistence is journaled
  A/B stores on the SD card (duty snapshot, records, docket, scenes,
  per-subsystem settings) — a torn write never produces a half state
- **Phone is fully disabled while on duty** (which also frees plain
  D-Pad Up for CompuTeLink). Off duty the phone is never touched:
  an incoming call raises it by itself, as vanilla

## Going on duty — Police Locker + Vehicle Selector 🔧

Duty changes **only at a station duty point** (the MRPD locker room,
or the other 10 stations' points) — on foot within 2 m, D-pad Right
on the `Duty` prompt. There is no range toggle and no quick key.

- **Police Locker**: you're posed at the point under a scripted
  camera and dressed live as you choose — **Outfit** (the
  original LSPDNX uniform selection, restored 2026-10-19: the 9
  uniforms from the original build — Cop Male / Female,
  Highway, Sheriff / Female, FIB Agent, SWAT, Ranger / Female) ·
  **Last Duty Outfit** (one press re-wears the exact look of
  your previous shift — uniform + every slider — saved when a
  shift starts and kept across reboots) · the **variation
  sliders** — Head, Arms, Accessories, Gear, Insignia, Props —
  each wrapping within the model's own drawable counts, None
  included where the original had it, every slider flanked by
  `< >` chevrons; the Top (shirt/badge) variation still applies
  on every dress, at its default · **Inventory** (**every
  agency's loadouts — all 30** — plus Random; what you see is
  what Confirm commits). No agency/character rows: your agency
  is standing state, and Default outfit means your Inventory
  pick's own duty ped. **R3** turns you to face the camera.
  Confirm starts the shift; backing out restores your civilian
  untouched. The blue duty-point marker's base rests on the
  floor at the point itself (MRPD: z 30.69, the locker-room
  floor)
- **EUP locker — PARKED (2026-10-21, StarkillerVv's order: "only
  keep the original one we have")**: the EUP outfit pages
  (Outfit Files / Outfits / Variations), the Character page,
  the freemode duty path and the LXP14 CharStore are out of
  the shipped build — the Police Locker above is the only
  locker. Nothing was deleted: the code is parked at
  `src/parked/eup_parked.h`, the generated catalog at
  `src/parked/eup_tables_parked.h` (generator parked at
  `tools/parked/gen_eup_tables.py`), and the LXP14 store
  files stay on the SD untouched and unread, so un-parking
  restores the saved pick exactly. The civilian **face
  pairing** that arrived with it stays shipped — it is
  snapshot infrastructure, not locker surface (see the
  snapshot bullet under Core & duty)
- On duty, the same point is your status page with **Go Off Duty**
- **Vehicle Selector** ("Patrol Vehicle") at the station garage
  (9 of 11 stations): the preview car stands in the **garage bay**
  under the big **Patrol Vehicle** title, viewed with the game's
  own camera. **Every car is offered to every cop** — the full
  18-car roster (police4, the **Unmarked Cruiser**, sits
  between police3 and policet), starting with the **Police
  Cruiser** — cycle
  **Vehicle**, audition a **Siren** stage on the preview (muted,
  through the real DLS engine), toggle the car's **Extras** live,
  and pick a **Color** — **Default** (the car's own factory
  colours, captured when it spawns; the row starts there for
  every car and writes nothing) or one of 12 named colours
  that repaint the preview as you dial; back to Default and
  the factory colours return. Switching cars never
  closes the menu — the preview swaps in place, and the
  panel's height never steps mid-switch either: the drawn
  Extra-row count is latched to the standing car until the
  swap completes, so even cars with different extra counts
  trade places inside a dead-steady panel. **Select &
  Continue** puts you in the car **right there in the bay**, in
  your colour (or its factory colours on Default), **washed
  clean** — fixed and dirt-free, the custody hand-over's
  courtesy — with **engine, brakes and transmission at
  Level 4**

## Stations & world ✅

- All 11 station blips (self-healing keeper, sprite 60, short-range)
- Mission Row interior loaded; lobby doors unlocked; Sandy Shores +
  Paleto Bay sheriff stations opened
- MRPD wanted-free zone, 65 m radius — works on or off duty
- **DoorLock** 🔧: 746-model door catalog, camera-raycast +
  proximity targeting, **doors unlocked by default** — your toggles
  are remembered, paired doors move together, one feed line per
  toggle, 1.5 m range, same floor only. **Pairing v5 (2026-10-21)**:
  a double door is one lock — at the toggle press, two shape-test
  probes fan along the targeted leaf's plane from its bounding-box
  centre (2.8 m each way, on the same LOS probe targeting uses);
  a probe hit on another catalog door is the partner, and the new
  state lands on both leaves in the same tick. The v1-v4 catalog
  sweep + stored pair links are REMOVED (v4 still locked leaves
  separately on hardware, and its negative verdict was silent);
  the pair is re-derived at every press and the toggle log prints
  the fan verdict per side. **Locked-door sphere**: a locked
  tracked door shows a small semi-transparent white sphere at its
  centre while you stand within unlock distance (1.5 m — the same
  distance, no separate radius); unlocked doors show nothing.
  Yields to every other
  D-pad Right context in the mod. (Audit G-01's old
  "group-2-only toggle" text is stale: the toggle reads
  `CtrlJust` on D-pad Right (190), and the G-11 widening
  already reads groups 0+2 for 189/190 — no DoorLock fix is
  outstanding; only a logged-toggle hardware retest remains)

## DLS lighting ✅

- **Real DLS on stock cars**: at boot the engine scans memory for
  the game's own siren-settings table (heap-first, early exit —
  a few seconds, no boot hitch) and overwrites the flash sequences
  in place, live, per beat. Stock bytes are snapshotted before the
  first write and restored when a stage ends — fail-dark on any
  verification miss
- Per-model DLS v2 XML configs: embedded choreography, an SD
  override per model (`lspdnx-dls-<model>.xml`), 10 universal
  **extra slots** that apply to any car, and 10 per-model
  **Livelights slots** after them (`lspdnx-Livelights-<model>.xml`,
  `-2` … `-10` — the Livelights editor's exports renamed with this
  plugin's prefix) — cycled from the Tools page, remembered per car
- **D-pad Left**: tap cycles stages — **the cycle is always
  0→1→2→3→0**, for every config, and the feed reads **"DLS: N"**;
  **hold** toggles the siren
  mute — including as a latent setting while the siren is off
- **Four-stage model (0–3) + per-stage `<Mode>` attributes** — the
  Livelights editor's export contract: stages are numbered, and
  the cycle is the fixed 0-1-2-3 in number order for every
  config (his ruling, 2026-10-24: "all 4 staged 0-1-2-3") —
  **the cycle has no Off** (his earlier ruling the same day:
  stages 0–3 only; the internal no-stage value survives only
  for detached / no-config states). A file's declared Stages
  group no longer governs membership or walk order; it is still
  parsed (it gates which modes land in the slots). **Final stage
  model: stages 0–2 are config-defined — and a stage a config
  does NOT define stands as STOCK**: any undefined slot 0–2 is
  canonicalized to the same stock mode as Stage 3, so applying
  it is the full snapshot restore; the parser never synthesizes
  a copy of another stage. **Stage 3 is a RESERVED name
  for the vehicle's STOCK siren setting** — it stays in the cycle
  (reachable, and still the pullover stage), but no config content
  defines it: the parser IGNORES any Stage 3 mode a file carries
  (older/third-party files keep parsing), and applying Stage 3 is
  a full snapshot restore — sequences, BPM and head/tail words all
  return to stock, exactly as the embedded configs have always
  treated it. **The default (embedded) config's authored stages
  sit at 0–2** (his rename, 2026-10-24): its first look is Stage 0,
  its second Stage 1, its Stage 2 is authored stock — config
  files keep their own numbering, untouched. **Stage 3 is also the default stage**: a car starts
  at Stage 3 when the game launches and at every attach (the
  Vehicle Selector's Siren audition starts there too, and a
  config change re-presents the car at Stage 3) — so a freshly
  entered DLS police car is at the stock full-emergency stage,
  pullover-ready without cycling. Attributes on a
  `<Mode>`: **`bpm="3520"`** — the stage's clock, written to the
  setting header on entry and restored to stock when the stage has
  none or the stage ends (load-bearing for steadylight: steady
  sequences at the stock BPM still flash); **`tails="off"`** —
  per-stage tail sequencer state (tri-state vocabulary: absent =
  Auto, `off`, `on`, or an authored pattern; entry writes it,
  exit restores the stock words; `heads=` is reserved, not built);
  **`siren="off"`** — **parsed as data only in this build**: the
  Siren=Off runtime function is held pending the Livelights v9
  silent-burn verdict; the verdict landing releases the build.
  First consumer: the embedded Stanier's Stage 0 is all-ones steady
  sequences ×20 + `bpm="3520"` + `tails="off"` (plus `siren="off"`
  as parsed data) — every siren lamp steady, tails dark.
  **Lag fix (2026-10-25):** stations.txt saves are throttled to
  one per second in the main loop (duty transitions and DLS
  detach flush immediately, so no tail lines are lost), the
  siren runtime logs its state line on transitions only instead
  of every frame, and the pin driver caches its located
  sequencer block per (vehicle, config, stage, setting) —
  holding a `siren="off"` stage no longer costs a whole-log
  compose + SD write on every frame. Siren behaviour itself is
  unchanged (the natives still re-assert every frame).
- **Headlights are completely independent of every config** — the
  engine never writes a white lamp, in any setting, from any
  source. Your own control rides D-pad Right in the car: **tap =
  on/off, hold = high/low beam**. (Latch fixed 2026-10-19: the
  control's press sample had been routed through the frontend
  pad group, where id 74 has no binding, so no gesture ever
  registered and the lamps froze in whatever state they held —
  the sample is now a direct group-0 read, and every fire logs
  one `hl` line to stations.txt. Known and expected until
  Phase 4: the seated booking-confirm press also flips the
  headlights once — audit G-02.) (Second latch fix
  2026-10-20: with the sample alive, the ON write fired but
  the toggle never reversed — the fires branched on the
  port's GET_VEHICLE_LIGHTS_STATE read, whose on-out never
  reflects our own write on this port (valid but not
  truthful). The branch now runs on the tick's tracked
  state — its own write history — with the read kept as
  bind-seed and log evidence; see
  the headlight investigation addendum
  (docs/reports/HEADLIGHT-STANIER-INVESTIGATION.md).)
- Honest scope note: a stage write is global to the siren setting
  id (every car sharing it, AI included, shows the pattern);
  there is no per-vehicle DLS on this port
- **Fleet Test** (Tools page): walks all 16 emergency models
  through their stages automatically — **16/16 on hardware, twice**

## Traffic stops ✅ core · 🔧 layers

- LSPDFR-faithful core: closest car in a ±45° cone within 15 m,
  initiated by horn tap or siren blip, **DLS stage 3 only**. The
  driver parks himself; the white arrow marker rides over the car;
  **the stop never touches your lights, ever** — only a deliberate
  siren-off (after a short arming delay) ends it that way
- Radar-flagged cars win the targeting sweep (see Tools)
- **Custom Pullover layer**: **Follow** me / **Mimic** (crawl-and-
  mirror: it holds the offset it had when you engaged it and
  creeps with your movement), **Mark Position** (place the stop
  point yourself — the car drives to it, pillar marker while en
  route), **hold the horn to reposition** a stopped car; follow
  distance / style and reposition mode are configurable and
  persisted
- **Mimic retune (2026-10-19)**: Mimic no longer seeks a beside
  spot or rolls in while you sit parked — it captures the car's
  offset from your cruiser when it engages and mirrors your
  movement at a 2.5 m/s crawl cap: you creep forward, it crawls
  forward holding the gap; you stop, it stops with you; it never
  cruises at traffic speed, and it stays put while you're on
  foot at the window. (The old **Mimic Side** row still cycles
  and persists, but the mirror no longer reads it — the
  captured formation replaced the beside point it used to pick.)
- **Scenario roll** once per stopped arrival: ~90% comply,
  7% flee by car (a pursuit latches — see Pursuit), 3% flee on foot
- Every stop counts on the driver's record (times stopped, before
  the roll); a driver can be flagged un-pullable through the API
- Letting a driver go actually releases him — he drives away
- **Stop blip orphan fix (2026-10-19)**: a stop-end blip removal
  the game refuses inside its tick no longer leaves an orphan
  standing next to the next stop's blip — every stop end now runs
  an orphan sweep (a second verified removal attempt on the ended
  stop's blips, plus a verified walk of every parked leftover),
  rescues are logged in stations.txt (`blip orphan swept …`), and
  recycled blip handles can no longer condemn a live blip

## Target-agnostic interactions — the doctrine 🔧

The interaction menus bind to whatever you approach, never to
stop lineage (2026-10-19): walk up to **any pedestrian** and
D-pad Right opens the Stop The Ped menu on **that ped**; walk
to **any occupied car** and the window interact opens the
Traffic Stop menu on **that car and driver** — no formal stop
required. First contact creates the records, rolled once and
remembered: his persona joins the persona store (the same
record CompuTeLink shows), his car's record resolves by plate
through the plate cache, his impairment truth rolls once at
the first question or test. Everything the menus do at a stop
works on a contact — Request ID, questions, frisk, tests,
citation (filed to the docket), Order Out (the open menu
switches to the ped page on him), custody claim, Info — and
**Let Go** simply releases the contact. No flee roll and no
scenario on a contact (those belong to formal stops), and a
live formal stop always wins: contacts bind only when no stop
is active, and yield to custody-claimed peds, backup crews,
callout actors, EMS patients and pursuit suspects.

## At the window — the Traffic Stop menu 🔧

Its own menu: **D-pad Right at the driver's window** (by the
car the press arms the Right + A vehicle combo and the menu
lands as the combo lapses). The Pullover management page has
exactly one opener — **LB + D-pad Left** during a stop; LB +
D-pad Up stays on the main menu even mid-stop. Nine rows: **Request ID · Breathalyzer ·
Drug Swab · Offence · Issue Ticket · Order Out · Ask Questions ·
Info · Let Go**.

- **Info** page: driver, licence, wanted, citations, times stopped,
  insurance, registration
- **Ask Questions** page: seven questions for the driver (where
  he's coming from / headed, why he was stopped, anything illegal
  in the vehicle, drinking, drugs, whose vehicle it is) — every
  answer is read off the stop's own record (his impairment, his
  persona, the offences, what a search or frisk has found, the
  plate's vehicle record), so an answer never contradicts a test,
  and asking again gets the same answer. The page renders BIG
  (rows at 0.42 in a wider panel — every question at full size)
  and the **Stop The Ped page has the same Ask Questions entry**
  to the same page once the driver is out — B returns to
  whichever menu opened it. Each question and its answer post
  to the feed as their own standing entries (queued, one line
  per frame), so asking another question never removes the
  pairs already in the feed — the conversation stacks
- **Order Out** while this menu is open: the moment the driver
  is standing out of the car, the menu switches in place to the
  Stop The Ped page (a closed menu stays closed)
- Impairment is rolled once per stop, so the driver's answers,
  the tests and the offences always agree
- **15 offences** (Traffic Policer set): speeding ×3 tiers
  ($100/$200/$350), red light $150, careless $200, reckless $400,
  seatbelt $75, phone $150 — plus detected offences that **refuse
  without their evidence**: DUI alcohol/drugs $750, unlicensed
  $300, expired licence $150, suspended $500, no insurance $400,
  expired registration $150
- One citation per stop however many offences; every offence files
  its own case into the CompuTeLink docket at the §19 fine

## Stop The Ped menu 🔧

**D-pad Right** when the driver is out of the car: an
actions-only page — Request ID (shared with the window),
**Question** the driver
(licence / destination / drinking — answers match his record and
his impairment), **Ask Questions** (the same big Questions page
as the Traffic Stop menu — same seven questions, same answers),
**Frisk** (25%
find rate, items from the penal pack's pools), the **Tests &
Citation** page (**Breathalyzer**, **Drug Swab**, the offence
picker and citation flow), and the door into **Custody**. The
seven readouts (driver, licence, wanted, citations, times
stopped, insurance, registration) sit on their own **Info page**
inside the menu — the Traffic Stop menu's split, mirrored.

## Vehicle menu 🔧

On duty, beside **any** car, **D-pad Right + A** — the menu binds
to the car you're standing at, no stop required (an arrested
driver's car stays reachable after the stop ends). With a live
stop on that car the coupled behaviour is unchanged (tow ends
the stop as *towed*, search feeds the stop):

- **Search Vehicle** — five compartments searched separately
  (driver seat, front passenger, rear seats, glovebox, trunk),
  20% find rate per area; finds on a stop-free car are remembered
  for that car (by plate) for the session
- **Tow Service** — a tow truck drives in and **really
  attaches** the car (outside a stop the car just needs no driver
  seated); if its path wedges, an arrival watchdog re-routes it
  (a fresh approach from the car's own road, then a placement
  beside the car) instead of the car ever vanishing on a timer
- **Vehicle Insurance** — flatbed pickup; the car's record
  resolves through its plate, same as the computer reads it

## Custody 🔧

Everything after the cuffs (hands-up + cuffs + our own state —
the game's arrest task is banned in this mod; it crashed on
hardware). From the Ped menu's **Custody** page, up to 4 prisoners:

- **Detain** (no cuffs, no record) · **Arrest** · **Cuff / Uncuff**
  · **Grab / Escort** · **Follow** · **Place in Vehicle** (rear
  seats, warp fallback) · **Release Suspect** (writes nothing)
  · **Request Transport** · **Cancel Transport** (conditional —
  only while a unit is coming for the selected prisoner and
  nobody has boarded yet)
- **Presentation fix (2026-10-19)**: a detained ped's hands go up
  and **stay up** (a task watchdog replaced the 2 s re-issue that
  pumped his arms); **Arrest ends cuffed** — the cuffing pair plays,
  then LSPDFR's own recipe lands: a cuffs prop on his wrists and
  the cuffed stance, held through grab/place/transport; **Grab**
  physically holds the suspect at your side (attached — he moves
  with you); **Follow** trails you continuously instead of in
  bursts. Custody owns its peds' tasks outright, so the traffic
  stop's hold no longer fights a detained driver
- **Cuff round (2026-10-19)**: cuffs are a **decision, not a side
  effect** — Grab/Escort, Place and Transport now **keep the
  suspect cuffed** (prop + stance maintained through every move),
  and the new **Cuff / Uncuff** row is the only way cuffs come
  off mid-custody. Also fixed: ending the traffic stop (sirens
  off included) no longer releases a custody prisoner seated in
  your car — he stays put and still books at the station
- **Grab re-open (2026-10-20)**: a held prisoner can't strand
  you any more — grab a ped, close the menu, and the interaction
  prompt comes back on its own (the ped re-binds as a contact),
  so the Ped page → Custody page verbs (Place in Vehicle,
  Release, …) are always reachable again
- **Ped-menu access, any state (2026-10-21)**: the Stop The Ped
  opener (D-pad Right at the ped) now resolves **every** custody
  state — detained, arrested, held, following, entering, seated
  in a vehicle, **in transport** (standing next to the transport
  included), tackled, releasing. A custody claim never retires
  the interaction binding any more (the binding is the menu's
  view; the entry stays the state authority), and an unbound
  press beside any prisoner re-derives the binding from his
  entry. Root cause of the old dead press, found in the tree:
  `CustodyHolds` claimed the press for custody ahead of the
  2026-10-20 held branch, which therefore never fired, and no
  custody press surface opened the menu — that order is now
  reversed for the menu bind (booking at the cells and the
  tackle keep press precedence). Peds owned by another system
  (backup crew + partner, callout actors, EMS patients, the
  pursuit suspect, the tow responder) bind **read-only**: the
  menu opens (identity, Info, questions, frisk/tests readouts),
  the Custody entry is inert with the owner named in the feed,
  and a custody claim promotes the binding to full. A press on
  a bound subject that lands on no context answers in the feed
  ("Stop The Ped - stand by the subject") — no silent presses
- **Tackle**: D-pad Right while sprinting at a fleeing ped — both
  ragdoll, the arrest completes when he's up
- **Route to Jail**: automatic GPS route to the nearest of the 5
  booking stations while a prisoner rides with you
- **Booking**, two ways: hand the prisoner to a **guard** at the
  dropoff (your car is fixed and washed under the fade) or walk him
  into the **MRPD cells**. Booking writes **Arrests +1** to his
  CompuTeLink record; charges are never auto-filed — the feed tells
  you to file them from the computer
- **Prisoner transport**: a unit (city POLICET / county SHERIFF2)
  drives in, loads up to two prisoners, and books them at the
  nearest dropoff
- **Transport reliability (2026-10-20)**: the unit carries a
  **blue map blip** from dispatch to job end; dispatch posts one
  **ETA line** ("Transport: <unit> en route - 85 m, ETA ~5s")
  from the actual spawn distance; an **arrival watchdog** judges
  the drive-in on distance progress — 18 s without progress
  **re-routes** the unit to a closer road point (twice, then a
  fallback spawn at the scene), so a wedged unit never strands
  the prisoner; **Cancel Transport** recalls the unit while it
  is still coming

## Records & Court — CompuTeLink 🔧

**Plain D-Pad Up**, on duty: in a police vehicle it's the
**COMPUTER** (large panel); on foot, the **TABLET**. Same backend,
stock game textures only, runtime ped headshots on the record cards.
Renamed from CompuLite to CompuLink (2026-10-19), then to
CompuTeLink (2026-10-19, "Replace COMPULINK WITH COMPUTELINK"),
and reworked the same day:
every text class scaled way up, the Person Record is a two-column
page (big portrait + name + DOB on the left, all the infos as rows
on the right), and label/value pairs everywhere sit grouped in a
middle column instead of at opposite screen edges.

- **MG-menu gate**: while the MG menu (ragemenu) is open it
  owns the pad — pad-disable state is shared across scripts
  on this port (mgprobe verdict, 2026-10-19), so CompuTeLink's
  D-Pad Up opener stands down while D-pad Up reads disabled;
  navigating the MG menu no longer opens CompuTeLink behind it.
  MG closed, the opener works exactly as before. Each
  suppressed press leaves one `computelink gate blocked
  mg-open` line in stations.txt
- **Ped Lookup**: the stop's driver, the nearest ped, recent
  encounters — record card with DOB/age, licence (incl. court
  suspension length), wanted, stops, arrests, citation/charge
  counts, last decided cases. The decided-case rows no longer
  fit-shrink (court-round census find, unparked 2026-10-19):
  each case takes two full-size rows — kind + offence name
  (split at the statute reference, as on the court Outcome
  page), then the reference with the outcome — and the card
  renders at the computer's panel width on the tablet too, so
  the lines keep the full row size on both shells
- **Vehicle Lookup**: model, plate, registered owner, insurance,
  registration, stolen, and the ALPR flag when one exists — the
  stop, the computer and the ALPR can never disagree about a car
- **Penal code** (Lucianboi's pack): **255 charges in 22 groups**,
  **118 citations in 9 groups** — file either from a record card.
  On the tablet, the filing pages (group pickers + item lists)
  render at the computer's panel width so their long names draw
  at the full row size instead of shrinking to fit the narrow
  panel
- **Court**: citations are upheld; charges roll a verdict (85%
  guilty), fines roll 25–100% of max, probation can commute jail,
  jail rolls in range up to LIFE; traffic charges can **suspend**
  (months, on the record) or **revoke** the licence — and the next
  stop of that driver reads the consequence back. The Outcome
  page's case line no longer fit-shrinks (his photo report): the
  name + offence sit on one full-size line, the statute
  reference ("(VEH § 21719)") on its own line under it, and both
  court pages render wide on the tablet — every string on the
  page at the full row size

## Tools — Speed Radar + ALPR 🔧

Main-menu **Tools** page (the DLS section lives here too):

- **Speed Radar** (BejoIjo's SpeedRadarLite spec, fully replaced
  2026-10-19 — the feature is never called "Lite"): on duty in a
  police vehicle. Auto zones — parked, it traps front + rear;
  moving, front + left (oncoming). A single bottom-centre readout
  line (`Speed Radar: {n} MPH`, red while the live target is over)
  shows the fastest target; there is no panel. Over your threshold
  (5–200, MPH or KPH) a speeder **captures** — beep, a feed card
  (threshold, the captured speed in red, model, colour), its own
  red 60 s blip — and every speeder captures, no lock: a second
  speeder gets its own card + blip while the first stands. The
  newest capture is **flagged** — horn/blip at stage 3 and the
  pullover takes that car. Vehicle names in the card and
  CompuTeLink's vehicle list/card are the **game's own model
  names** (fleet table, then "unlisted", as fallbacks)
- **Radius** (Tools row): one shared range for the radar sweep
  and the ALPR read envelope — 10–100 m in 5 m steps, default
  70 m, saved with the other Tools settings. Adjusting it drops
  a low-alpha blue ring at your car, sized to the new radius,
  for one second. (The ALPR envelope was 45 m before the shared
  control; it follows the shared value now.)
- **ALPR**: reads plates in four quadrants (~2 s cycle, parked
  cars too) and checks them against the records store — stolen,
  expired registration, no insurance, wanted/suspended/revoked
  owner. A hit pins a red alert card over the plate ticker, posts
  the feed and blips the car for 60 s. The card's reason line (the
  flag text under the plate) renders at 0.30 scale — raised from
  0.24 (2026-10-19) so it reads at a glance; fit-proven against
  the longest reason string. Reads are stable per plate:
  the same plate always gives the same answer, everywhere
- **Emergency vehicles are exempt from both systems**
  (2026-10-19): a police / sheriff / ambulance / fire vehicle is
  never a radar target or capture and is never ALPR-scanned — no
  reads, no flags (a pre-fix record rolled for one can never
  surface as a hit again)

## Scene — the Traffic Manager 🔧

Main-menu **Scene** page: build a scene anywhere, props persist
in a placed set (cap 250).

- **48-prop catalog** (cones, road posts, barriers, signs, work
  lights, scene equipment) — placement editor with a ghosted
  preview: left stick slides it, right stick is the camera only,
  LB/RB rotate, A places, B returns to the menu. No punch while
  placing, and no weapon wheel on an LB/RB hold while placing
  (placement captures suppress the wheel family; the wheel is
  untouched everywhere else). RB/LB themselves reach nothing
  in-game while placing either — the placement captures
  suppress both bumpers' full alias blocks (RB's cover and
  drive-by fire, LB's grenade throw and drive-by aim, …);
  rotation still reads the bumpers, and outside placement
  both bumpers are vanilla
- **Obstacle braking**: ambient traffic brakes and creeps around
  placed obstacles · **per-prop speed zones** (5 m barriers,
  2 m everything else) hold cruising traffic · **spike strips**
  burst all four tyres of anything that crosses — suspects,
  backup, and you
- **Scenes**: 4 save slots (journaled, CRC-checked) — save/load
  your whole layout
- **Close Road**: one tap drops a 4-barricade line across the
  nearest road ahead; tap again to reopen
- Settings (Repeat, Ground Snap, Zones, Braking) persist

## DUI Checkpoint 🔧

A Scene-page operation — no menu of its own. Left/Right picks the
layout, A opens it where you stand, A again closes it.

- **Two authored templates**, extracted from the source scenes and
  re-anchored at your spot: **Great Ocean Hwy** (25-cone line)
  and **Route 68** (barriers + 34 cones), plus **free placement**
- **Standing setups**: both presets are physically set up at
  their home spots all session (they materialize as you approach),
  marked by **short-range yellow blips** (the station-blip rule);
  opening a preset at its home
  **adopts** the standing setup instead of deploying a copy.
  A checkpoint you open anywhere gets its own flashing blip,
  removed when it closes
- **The loop**: a funnel speed zone slows traffic through the
  lane → **Detain** prompt → the car drives itself to the
  inspection point (a real traffic stop) → run the normal check
  (Request ID, breathalyzer, drug swab) → clean drivers **Release**
  and rejoin traffic · a DUI goes to Custody and **the checkpoint
  calls the tow itself** · a flee latches a pursuit
- Intoxication is seeded per detained driver: **15% by day,
  25% at night**; session counts ride the Scene row
- Closing — by the row, off duty, or Clear Scene — removes the
  stop, the zone and every deployed prop, mid-detain included
- **Orientation fix (2026-10-19)**: the Great Ocean Hwy setup now
  runs **parallel to the road** — the source scene's cone line
  was a stop line across the highway (its axis sat ~84° off the
  scene's own traffic), so the shipped template is the authored
  arrangement rotated onto the road's bearing (heading
  133.4° → 49.9° about the same anchor; Route 68 checked, not
  changed — no coherent traffic stream convicts its frame)
- **Single-instance fix (2026-10-19)**: deployment is atomic —
  presses during the ~5 s setup do nothing instead of cancelling
  and restarting it, and an adopted home operation no longer
  self-closes on the supervision's scene-cleared check (its
  props are fixtures, not deployed handles). Spamming the row
  can no longer stack or cycle checkpoints
- **Blip range fix (2026-10-19)**: the checkpoint blips were the
  mod's one full-map exception — they now follow the station
  rule, **short-range**, homes and temporary deployments alike
  (one shared creation, so the keeper's recreations agree)
- **Prompt binding (2026-10-19)**: the Detain / Release prompts
  read **D-pad Left** (his main-chat decision) — checkpoint
  context only (on foot, operation open, at the inspection
  point); the traffic stop's D-pad Right interact is untouched,
  and a bumper-held Left still belongs to the Pullover menu

## Dispatch & Callouts 🔧

Main-menu **Dispatch** page: **Available for calls** (a session
flag, separate from on-duty) and a frequency (Low / Normal / High).

- Offers arrive as the **original dispatch card** — the
  game's own feed post (CHAR_CALL911 badge, DISPATCH title,
  your agency's department line, `Call: <name>`, `<zone> -
  Code 2/3`, the RP detail line) with the response line
  inside it: the **A / B button glyphs the game itself
  draws**, with `- Accept` / `- Refuse`. Restored 2026-10-21
  23:13 at his order ("bring back original dispatch card and
  keybind text with game icons") — the game renders the card,
  so its keybind line is the one place the real button icons
  exist on this port; the drawn offer box + response box of
  the same day's unification could only spell the buttons as
  text and are retired. The A/B buttons stand down while a
  menu, the computer, a scene or placement owns them. On
  **accept** the card retires feed-way and the drawn
  **dispatch box stays printed for the whole callout** as
  the live box (call name + objective line) — there is no
  separate live panel; on refuse or expiry the card goes and
  nothing else stands, and the live box closes at every
  callout ending. Expiry costs a 60 s cooldown, a finished
  call 90 s. Code 4 outcomes still post as feed cards
  (CHAR_CALL911 icon). The live box sits at the bottom of
  the screen, right of the minimap (his 2026-10-21
  placement): 0.238 wide, rows at 0.27, left edge 0.218,
  bottom edge anchored at 0.940 — the band beside the
  minimap is this family's alone, and the helptext band over
  the minimap is the game's again
- **94 playable callouts** across 8 archetypes: talk & resolve,
  armed threat, scene secure, vehicle incident, traffic duty,
  warrant / suspicious, robbery, false alarm — including all 14
  Tier 2 chase callouts (stolen vehicles, manhunt, high-speed
  pursuit, hit and run…); 48 more are listed locked
- One callout at a time; every exit path (Code 4, officer down,
  timeout, abandon, off duty) cleans the scene registry completely
- **Callout Manager** (Dispatch page, last row): the full
  **142-row roster** with filters (tier / archetype) — force-start
  any playable call on demand; both exits land back on Dispatch.
  The page renders **wide** (0.70, the CompuTeLink-computer width):
  full-length names at full scale, tier / lock tags in one fixed
  column — every other menu keeps the standard panel

## Backup 🔧

**LB + D-pad Right**, on duty — five pages by situation (the page
sets the urgency): **Assist · Pursuit · Tactical · Services ·
Units**. Units are composed from the region matrix (11 unit types
× 6 regions): right agency, right car, one or two officers, armed
from the agency loadout. Caps: 4 ground + 1 air. Code 3 units run
the stock siren show; Code 2 and services run dark. Officers
spawn in their model's **stock uniform dress, pinned at
creation** — freemode character models never roll as backup
(they spawn in randomized civilian clothes).

- **At a traffic stop**: **every** assist unit called during a
  stop — Patrol, State, K9, SWAT, packages, auto-panic — parks in
  a **queue behind your vehicle on your side of the road**: the
  first **1.5 m behind your car, 1 m to your left**, the rest
  slotted behind it at the same clearance, parallel to your
  car, headings matched — and units **drive the last metres to
  the point and settle there** instead of stopping short in
  the lane. They are **dismissed when the stop ends**; if the
  stop turns into a pursuit they stay and join it instead
- **Refusals say why**: a denied request names its gate in the
  feed — **at capacity** (4 ground / 1 air, dismiss one first),
  **no vehicle staffed in this region**, or **no officer
  staffed in this region** — and a unit that can't spawn or
  can't reach the scene reports **stood down** with the reason
- **Assist**: Patrol Code 2 / Code 3, State unit, **K9** (the dog
  searches peds and cars with the same pools and odds as your own
  searches, and SITs on a find), **Partner** (rides with you,
  posts at the suspect car on stops, guards your nearest prisoner)
- **Tactical**: SWAT, **Felony stop** (on-scene units take gunpoint
  corners; occupants come out one at a time for you to claim),
  **Panic** (3 patrol + 2 state, Code 3), Group
- **Services**: EMS (see Better EMS), **Fire**, **Coroner** — the
  coroner's autopsy report posts ~40 s after the unit clears
- **Units**: dismiss one or all — Dismiss all sweeps Backup only;
  a running tow or prisoner transport is never touched
- **Auto-dispatch**: robbery and armed-threat callouts can roll
  patrol automatically — off by default; instead the Dispatch page
  offers a 30 s **Backup suggested** row you accept with A

## Better EMS 🔧

The Services EMS row runs a full incident, not a generic pickup:

- **Composition at the call**: an ambulance always; a firetruck
  joins for fire/explosion nearby, a wreck (vehicle under 850
  engine health), more than 2 patients known, or a much closer
  fire station. A second call at the same scene sends what was
  held back
- **Patients** within 50 m are registered: medics treat on scene
  (worse injury = longer), the stabilized walk to the ambulance,
  and it **drives them to the nearest hospital** (Mount Zonah /
  Pillbox / Sandy / Paleto). The dead stay — and a **coroner is
  requested to the first body** when the scene clears
- **You are a patient** below 90% health: a medic treats you on
  scene and restores health and armour to full
- Response speeds band by distance (30 far / 18 / 12 off-road /
  8 near), with a speed-6 zone calming the scene; the incident
  report posts counts to the feed and writes every patient's
  record. Callouts and wrecked pursuits can raise an
  **EMS suggested** row on the Dispatch page

## Auto-Panic 🔧

Part of Deadly Weapons — the half that's built. On duty, if you
take **gunfire damage**, backup dispatches itself: no menu, no key.

- Attribution is per-weapon (a 40-weapon table): stun gun, flare
  and extinguisher hits are ignored; falls, fire and rams don't
  count. An unlisted gun still counts
- Packages (Tactical page, INI defaults): **Patrol ×2 Code 3** on,
  SWAT ×1 and NOOSE ×1 off — enable any mix; 120 s cooldown
- If combat units are already on scene, it **escalates** instead:
  one unit of the next tier up

## Pursuit 🔧

No ambient pursuits — a chase starts only from a stop's flee-by-car
roll or a Tier 2 callout.

- **Three phases** by time: 0–30 s at 26 m/s, 30–90 s at 33
  reckless, 90 s+ at 40 — and **levels 1–5** on top (clock,
  shots fired, officer down, a bypassed roadblock all raise it)
- **Backup joins automatically** (capability-flagged units only;
  services never join; air joins once, on escalation); the panel
  shows suspect, plate, time, phase, level, units, PIT status —
  since 2026-10-21 the live box is a **dispatch box** in the
  same unified construction as the callout's (one box family
  serves offers, live callouts and pursuits), standing for the
  whole pursuit: 0.300 wide, rows at 0.27, in the same
  right-of-minimap band as the callout's box — left edge
  0.218, bottom anchored at 0.940 (stacking directly above
  the callout's box when a callout-born pursuit keeps both
  live; it drops to the solo anchor when the callout ends
  first)
- **Bail-out** when the car is undriveable, stripped to a crawl,
  or pinned — Custody owns the catch. **Surrender** when boxed
  (<0.5 m/s for 4 s with 2+ officer cars close): engine off, hands
  up, claimed into custody
- **PIT** is authorized at phase 2: a *clean* PIT (yaw swing >35°
  + speed scrub >40%) rolls its effect chance — 25% in phase 2,
  40% in phase 3 — alternating tyre pop / engine kill
- **Spike strip ahead** from the Pursuit page (bursts friend and
  foe alike)
- **Automatic roadblocks**: the first can deploy 90 s in, then one
  per 60 s (the Pursuit page's Roadblock row is the same engine,
  on your call). Backup units drive in Code 3 and square across
  the road; the composition grows with the level — 1 car + cones,
  2 cars, + spike strip chance, + funnel barriers, and at level 5
  a full closure line; nights add work lights. Outcomes are
  reported: deployed / spiked / hit / bypassed (bypass raises the
  level)
- **Endings**: arrested → an evading charge is filed on his record
  · lost (30 s without visual) → he's **wanted** on the live
  persona and the durable record — ALPR will find him again ·
  wrecked / given up. Lifetime stats persist

## Menus & input

- **Corner hints** 🔧: the standing top-left control prompts
  (Duty · Vehicle selection · Speak with driver · Scene
  placement · checkpoint Detain/Release · custody booking ·
  callout scene) draw the mod's own bar — same texts, same
  spot, same per-frame lifetime as the game's help posts they
  replace, but the black background sits at alpha 128 instead
  of the game's near-opaque ~200 (no native controls the
  help bar's background; the posts are recorded and drawn
  once per frame, last post wins, exactly like the game's
  single help slot). The button named in each prompt draws
  as a plain label ("D-pad Right", "A", …): our draw path
  does not substitute the game's ~INPUT_ glyph tokens on
  this port — the first hardware photos showed the token's
  internal name ("b_7") leaking as literal text — so the
  tokens are expanded to labels at draw time (docs/reports/MENU-CHROME.md)
- **Welcome screen** 🔧: once per session, at load (first player
  tick after the boot self-test) — full-screen panel with the
  controls table, the duty line and "Press any button to
  skip/continue" over a 30 s timer bar; any button dismisses it
  and the press is consumed (it cannot open the menu or fire
  anything else); it dismisses itself at 30 s
- **Main menu (LB + D-pad Up)** cycles **Scene · Tools · Dispatch**
  (it lands on Tools, stop or no stop — the Pullover page is
  LB + D-pad Left only); every
  other menu is context-anchored and closes when its context dies:
  Police Locker, Vehicle Selector, Traffic Stop / Info /
  Questions (D-pad Right at the window), Pullover
  (LB + D-pad Left during a stop), Stop The
  Ped, Vehicle, Custody, Callout, Backup (LB + D-pad Right),
  Callout Manager
- Chrome: compact panel, big condensed title, a **light selection
  band with dark text** (one shared renderer, family-wide — the
  locker and the Vehicle Selector read through the same
  treatment), sliders drawn as `< value >`, LB/RB page flipping
  (no Page row)
- While **any** menu is open, bumpers + D-pad + A + B never reach
  the game (triggers deliberately untouched); melee is suppressed
  wherever a combo could turn a press into a punch; the game's
  recording prompt ("Start Recording / Turn On Action Replay")
  never surfaces under any LSPDNX UI — the INPUT_REPLAY_*
  family rides every input capture (menu, CompuTeLink shell,
  placement modes, welcome screen)

## Not in this build

- **Transport options 1 + 2** — the prison-bus batch pickup
  and the escorted handoff (docs/reports/TRANSPORT-OPTIONS12-REPORT.md)
  are built in-tree, alongside the van flow — source-complete,
  not hardware-proven
- **Tier 3 callouts** ("needs Backup") and **Tier 4** ("needs
  Choreography") — listed locked in the Callout Manager (48 rows),
  not playable yet; Aliens are excluded everywhere
- **Deadly Weapons damage model** — not in. It's research-gated
  (a damage-event probe with a hardware verdict comes first) and
  scheduled as the **final item of the whole build**, after the
  audit. Auto-Panic (above) is its other half and *is* in
- **Audio probe / dispatch scanner audio** — on hold; dispatch is
  text cards + frontend beeps until he calls it
- **Siren editor** — a separate dev-tool NRO (`Livelights`), not
  part of this mod; the mod only consumes its exported configs
- **Megaphone speech** — saved for the end-of-mod polish pass
- **Freemode duty character / EUP locker** — parked
  2026-10-21 at StarkillerVv's order (see the parked note in
  the locker section above); the code, catalog and generator
  are preserved in parked form and the LXP14 store stays on
  disk unread. (The older parked 144-entry per-agency outfit
  catalog also stays parked, its LXP5 store dormant)
- **Per-car lamp mapping** — parked at his call; the standalone
  `dls-mapping` dev tool exists for authoring configs, and the
  per-vehicle DLS question (a stage write is global to the
  setting id) stays open
- **Police DLC packs** — the five source packs (EUP Law & Order,
  EUP Serve & Rescue, the LSPD EUP Mega Pack, Police K9
  Shepherd, Addon Props) are downloaded and inventoried only:
  no merge, conversion or patching until he says so
- AI units don't PIT (the player's PIT is judged; AI containment-
  follow is Backup's), pursuit stats are global, not per-person
  (the per-person record is the filed evading charge), and the
  two traffic-control rows (Slow Down / Stop Traffic) stay parked
