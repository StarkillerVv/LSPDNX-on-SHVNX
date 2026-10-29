# COMPUTELINK — Records & Court

**Renamed again 2026-10-19 (StarkillerVv's order 22:10:
"Replace COMPULINK WITH COMPUTELINK"): the system is
CompuTeLink now.** Every display string, the self-test's
PHASE6 tokens and the stations.txt gate token carry the new
name; a strings sweep of the shipped NRO finds zero
"compulink" and zero "compulite". The filename stays
COMPULITE.md (the rename-#1 decision below), the internal
identifiers and Lucianboi's pack name are untouched —
exactly the first rename's discipline.

**Renamed 2026-10-19 (StarkillerVv's order): the computer is
CompuLink now — "don't say CompuLite anywhere."** Every visible
string in the build (window title, feed lines, the welcome
controls table, the self-test's printed PHASE6 tokens) carries
the new name; a strings sweep of the shipped NRO finds zero
"compulite". The filename stays COMPULITE.md and Lucianboi's
pack keeps its own published name in the provenance notes
below — both are internal/historical, never display text.
Internal code identifiers (Comp* functions, the Cl* types,
compulite_tables.h) likewise keep their names.

The CompuLite build (StarkillerVv, 2026-10-18 23:05: "After traffic ui
work on the best implementation of CompuLite u can make"), on top of
the traffic-stop UI round (build 11309826). One cumulative NRO;
everything else — duty flow, Traffic Manager, the pullover incl. the
§25 menu topology, DLS, DoorLock — is untouched except the five
one-token input gates listed under "Shell discipline" below.

Final build: 454,656 B, SHA256
`2d70ec92648c6916e91edaa5e59a819e41b44dc50585b4d24bded55fe097b89b`,
ModuleId `80f1ef9a0326dc444044e2bd7f0ed644820e1957`. Fingerprint 5/5,
signature PASS, post-checks PASS, byte-identical rebuilds.

## The two shells

**Plain D-PAD UP opens CompuTeLink** — on duty only. Context picks the
shell:

- In a police vehicle (the model binds a DLS fleet config) → the
  **COMPUTER**: a large centred panel (x 0.150, w 0.70), 9 visible
  rows. In a civilian vehicle the press is refused with a feed line
  ("CompuTeLink - police vehicles only") — the computer lives in the
  patrol car.
- On foot → the **TABLET**: the same components in a smaller panel
  (x 0.290, w 0.42), 7 visible rows.

LB + D-Pad Up stays the main menu's press, strictly: LB held means
the CompuTeLink opener never fires. The opener reads D-Pad Up on the
same three ids the stop openers use (frontend up 188, cellphone up
172, phone 27), groups 0+2, normal + disabled — on duty,
DutyPhoneTick disables the phone ids every frame, so the press the
phone suppression "eats" is exactly the press the shell reads (the
on-foot primitive fix's lesson, reused). The shell opens only when
nothing else owns the screen: no menu, no TM placement, no garage
scene, no stop Mark-Position placement, no fleet test.

### Navigation map

One list model everywhere: Up/Down move (with the menus' repeat
timing), Left/Right jump ±5, A confirms, B goes back; B on the home
page closes (with the fade-out). Every page is a flat row list —
readouts are inert rows, actions are live rows.

- **HOME — "Records & Court"**: Ped Lookup (value: records on file),
  Vehicle Lookup, Court (value: pending count).
- **PED LOOKUP**: subjects in order — the active stop's driver, the
  nearest ped (35 m, `GET_CLOSEST_PED` with the shipped TRUE/TRUE
  scan flags), then recent encounters (live personas, then durable
  records by recency; the officer's own record is never a subject).
  A row shows name + WANTED or licence state (+ "· Stop" / "· Near").
  A subject whose persona hasn't generated yet reads "Identifying…"
  and resolves on the card.
- **PERSON RECORD**: portrait header (see UI) + name, DOB/age,
  gender, WANTED line; then License (with the court suspension
  length when suspended), Wanted, Times stopped, Citations on
  record, Charges on record (pending called out), the three most
  recent decided cases, and **File Citation** / **File Charge**.
- **FILE CITATION / FILE CHARGE**: group page (9 citation groups /
  22 charge groups, counts shown) → item page. The footer carries
  the highlighted entry's numbers live (citation: fine, arrestable;
  charge: max fine, jail range, probation %, and for traffic
  charges the suspension/revoke figures). A files it: feed
  confirmation, journal entry, straight back to the record card.
- **VEHICLE LOOKUP**: the stop car, the officer's current vehicle,
  the nearest vehicle (25 m) — model + plate rows.
- **VEHICLE RECORD**: model, plate, registered owner (a persona
  generated deterministically from the plate), insurance,
  registration, stolen flag — and, for the stop car, the stop's
  driver as a separate row when the ID is in.
- **COURT**: every pending case across all records (person — kind,
  fine or "to $fine"). A processes the case (below) and lands on
  the **OUTCOME** page: the case, the verdict, the fine, custody /
  probation, and any licence consequence, spelled out. Done (or B)
  returns to the docket.

## UI — stock resources only

Hard constraint honoured: no DLC, no imported assets, nothing via
update.rpf. Chrome is the game's own **commonmenu** dictionary,
requested at open and released at close, with every texture
verified against this Switch build's own texture census
(`game_nx/census_update/all_textures.tsv`, commonmenu.ntd res
32346):

| Texture | Size | Used for |
| --- | --- | --- |
| gradient_bgd | 512×512 | panel body (tinted deep blue) |
| header_gradient_script | 4×128 | title band (tinted CompuTeLink blue) |
| gradient_nav | 512×64 | sub-bar + footer strips (faint) |
| shop_arrows_upanddown | 64×64 | "list scrolls" affordance |
| mp_alerttriangle | 64×64 | wanted marker on the record card |

If the dictionary fails `HAS_STREAMED_TEXTURE_DICT_LOADED`, the
identical layout renders rect-only — same geometry, same palette,
no missing pieces. Layered translucent rects carry the fullscreen
dim (behind the panel), the selection band, and the sub/footer
shading either way. One title font (4, the menu chrome's
FONT_CONDENSED), one body font (0), the CompuTeLink blue/white
palette — chrome (32, 98, 170), accent (140, 200, 255), dim text
(150, 168, 185) — on the strict padding grid the menus use.

**CompuTeLink rework (2026-10-19, his screenshot verdict on the
person record: "infos are spread on both sides of the screen
its uggly")** — three changes, geometry only, no flow changes:

- **Type way bigger on every page**: window title 0.52 → 0.64,
  shell tag 0.24 → 0.30, page title 0.26 → 0.34, rows 0.30 →
  0.38 (pitch 0.040 → 0.050), card name 0.44 → 0.52, DOB/wanted
  0.27 → 0.34, footer 0.22 → 0.28. The panels grew to carry it
  (computer w 0.65 → 0.70 / 9 rows; tablet w 0.39 → 0.42 /
  7 rows). Every string draws through `MenuFitScale` against
  its geometric budget — worst cases measured with the tree's
  own metrics (longest table name 31.9 em, longest footer
  detail line 37.1 em), so nothing clips at the new scale.
- **Person Record is two columns**: LEFT = identity block —
  big portrait (0.118 wide on the computer, was 0.075), name
  under it, DOB/age/sex under that, the wanted banner under
  that. RIGHT = all the infos as the page's rows (License,
  Wanted, Times stopped, Arrests, Citations, Charges, recent
  cases, File Citation, File Charge) — nothing from the old
  page is lost, and selection/input behaviour is unchanged.
- **Label/value pairs are grouped**: on every list/record page
  (Home, Ped/Vehicle Lookup, group pickers, Vehicle Record,
  Court, and the card's info rows) the value sits in a fixed
  column in the middle of the row span, right after the labels
  — no more label at the left edge, value at the right edge.
  Rows with unbounded labels (citation/charge item lists)
  keep a right-aligned value inside their own span with the
  label fitted to the remainder. (The card's recent-case rows
  were of this kind too until 2026-10-19 — they are two-row
  split rows now; see "Person card recent-case text" below.)

**Tablet filing type fix (2026-10-19, his photo: the tablet's
File Charge group list reading small — "On tablet")**: the
filing pages' rows are paired rows, so on the tablet's 0.42-wide
panel a label only had the 0.157 before the fixed value column —
`MenuFitScale` shrank the long group/item names hard (worst
charge group 0.258, worst charge item 0.148, worst citation
item 0.138 against the 0.38 row base), while on the computer's
0.70 panel the same rows kept 0.38 / 0.25–0.27 and read fine.
The four filing pages (File Citation / File Charge pickers +
item lists) now render on the tablet at the computer's panel
geometry (px 0.150, w 0.70 — the page-conditional widening the
Callout Manager set as precedent) with the filing value column
at 0.450. Measured with the tree's own metrics over every real
string (all 22 + 9 group names, all 255 charge + 118 citation
names, all value forms, item-page titles): **every filing
string now draws at the full 0.38** — worst fit is the 33.51 em
citation name at 0.436/(0.034·33.51) = 0.383 of headroom, and
no name renders smaller than before. Row pitch (0.050) and
visible rows (7) are unchanged — that pitch is the shell's own
rhythm for 0.38 rows on every other page; the filing rows were
simply the only text still below it. Computer shell, the
tablet's other pages, filing behaviour and group contents are
untouched.

**Ped headshots are runtime-generated**: opening a person record
for a live ped registers a headshot (`REGISTER_PEDHEADSHOT`,
verified in dev_ng + registered in the host index, with
IS_PEDHEADSHOT_READY / GET_PEDHEADSHOT_TXD_STRING /
UNREGISTER_PEDHEADSHOT); the portrait draws (dict = texture = the
TXD string, copied out immediately) once ready, over a fallback
tile with the subject's initial until then. The registration is
released on subject change, on leaving the card, on shell close,
and if the ped despawns — it never leaks. Vehicle cards are clean
text + plate, no image, per spec.

Motion: open/close is a ~150 ms fade/slide interpolated in the
tick (computer slides down-in, tablet up-in). The chrome and dim
fade with it; text joins once the panel is mostly in (the text
helpers draw at full alpha — stated plainly rather than faked).

Shell discipline (the menu-capture discipline, reused): while
open, the shell captures input every frame (`MenuCaptureInput`),
reads nav through the same disabled-aware `CtrlJust` / `NavStep`
path as the menus, and the other pad readers stand down — the DLS
stage input, the headlight gesture, both walk-up openers, the
vehicle combo arm and the duty-flow tick all gained the same
`CompShellOpen()` term their `g_menu.open` gates already had, so
nothing fires behind the shell.

## Records backend

Two journaled `SavedSettings<256>` stores in the established
idiom (stack locals in Run(), POD global pointers), loaded at
boot, saved on every mutation:

- **Persons — tag LXP7 `0x4C585037`, `persons-a.bin` /
  `persons-b.bin`, schema 1.** Cap 40. Per person (6 words):
  `{seed, gender|wanted<<8, license, suspMonths, timesStopped,
  touch}`. Keyed by persona seed.
- **Docket — tag LXP8 `0x4C585038`, `docket-a.bin` /
  `docket-b.bin`, schema 1.** Cap 48 cases. Per case (5 words):
  `{seed, kind<<16|idx, fine, state, jail<<16|susp}` — kind 0
  citation / 1 charge; state 0 pending, 1 upheld, 2 dismissed,
  3 guilty-fine, 4 guilty-probation, 5 guilty-jail; jail is
  months with `0xFFFF` = life.

The live persona pool stays the session layer; the record store
is the durable layer, and they are kept in agreement by
construction:

- **Generation overlays the record.** `GeneratePersona` computes
  its deterministic fields, then `RecOverlayPersona` runs: a
  durable record for the seed overrides license / wanted /
  times-stopped, and citations are set to the record's
  citation-case count; a first sighting writes the record from
  the generated values. Court consequences therefore survive
  sessions and greet the officer at the next stop.
- **Stops mirror.** `StopCountStopped` writes the new
  times-stopped through to the record.
- **Citations sync live.** Every filing re-syncs the live
  persona's citation count from the docket, so the stop readouts
  and the computer always read the same number.
- **Eviction.** A full person store evicts the least-recently
  touched record with NO pending cases; a full docket evicts the
  oldest DECIDED case. Pending cases are never evicted — a store
  or docket full of open cases makes filings fail clean with a
  feed line, never a silent drop.

Identity display needs no stored fields beyond the record: name
and DOB are derived from the seed exactly like the persona pool
derives them (first = seed % 100, last = (seed/100) % 100). DOB:
age 18 + seed % 50 reckoned to the game's 2013, month/day from
other seed bits — stable per seed across sessions.

### Vehicle records

**Model names (2026-10-19)**: the vehicle list rows and the card's
Model line print `VehicleModelName`'s display resolution — the
game's own name for the model first
(`GET_DISPLAY_NAME_FROM_VEHICLE_MODEL`, probe-gated; accepted
strings are copied into a per-model cache), then the fleet table's
key, then "unlisted" — never null (the CR-02 site's guard stays).
A session cache (24 slots) keyed by plate text
(`GET_VEHICLE_NUMBER_PLATE_TEXT` — verified in dev_ng, registered
in the host index, and used by the original SanScript
computer.sc). One generator, two readers, so the stop flow and
the computer can never disagree about a car:

- At Request ID, the stop consults the cache **before** rolling
  (`RecVehicleAdopt`): a car the computer already knows keeps its
  computer truth. After rolling, the stop publishes its roll into
  the cache (`RecVehiclePublish`).
- The target-agnostic doctrine (PHASE3-PULLOVER.md §29,
  2026-10-19): the adopt/publish pair is generalized to take the
  vehicle (`RecVehicleAdoptFor` / `RecVehiclePublishFor`), so a
  CONTACT's Request ID — any driver in any car, no formal stop —
  resolves and publishes through the same cache, and a contact's
  Issue Ticket files its court cases through `RecFileCitation`
  under the contact driver's persona seed, exactly as a stop's
  does. A pedestrian contact adopts his persona through the
  persons store (LXP7) via the pool's one create path. Nothing
  user-visible changes in the computer itself: the same records,
  now also reachable from a walk-up.
- A computer-first lookup fills the cache deterministically from
  the plate's FNV-1a hash, at the §19 rates (insurance invalid
  ~15%, registration invalid ~10%), plus a stolen flag (~4%) the
  stop never rolls, and the registered owner as a persona derived
  from the same hash.

## Penal code — Lucianboi's pack

`tools/gen_compulite_tables.py` → `src/compulite_tables.h`, in
the established generator pattern, parsing the pack's XML as-is
and failing loudly on anything that doesn't fit the model (the
parse is clean: zero anomalies):

- **Charges: 255 in 22 groups.** Model per the pack's own header:
  fine is the MAXIMUM fine (fine_k × 1000 or fine, never both);
  jail range in months (year ranges × 12; max "life" on 7 →
  −1); probation_chance on all; traffic="true" on exactly 23, all
  carrying susp_chance / min_susp / max_susp / revoke_chance.
- **Citations: 118 in 9 groups**, every one with a fine;
  arrestable="true" on 6.
- **Item pools: PatDownItems 63** (Red 19 / Yellow 16 / Green 28),
  **VehicleItems 98** (Red 35 / Yellow 32 / Green 31), carried
  with a severity byte.

### Item-pool swap (§18 / §20)

The frisk and the per-area vehicle search draw from the pack's
pools now, replacing the interim 6-item tables (deleted). Same
draw semantics — frisk 25% per press until a find stands, search
20% per area — but a find draws from the **Red+Yellow tiers**
(35 pat-down / 67 vehicle entries): those are the tiers
StopThePed semantics report as a find. Green items (legal flavor)
are carried in the tables (the self-test counts the full 63/98)
but never drawn as finds; the clean result text is unchanged.

### The §19 mapping

Issue Ticket also lands in this backend: one pending court case
per selected offence, filed under the closest Lucianboi citation
at **the offence's own fine** (the fine actually imposed — §19
behaviour otherwise unchanged). The mapping is authored data in
the generator, with name assertions, so a data shift breaks the
build loudly:

| §19 offence | Citation | §19 offence | Citation |
| --- | --- | --- | --- |
| Speeding - Under 15 | Speeding (Between 10-15) | No Seatbelt | Safety Belt Violation |
| Speeding - 15 to 30 | Speeding (Between 16-30) | Mobile Phone | Operating a Telecommunications Device |
| Speeding - 30+ | Speeding (Over 30+) | DUI - Alcohol | Driving under the Influence |
| Red Light | Failure to Stop at a Traffic Signal | DUI - Drugs | Driving under the Influence |
| Careless | Careless Driving | Unlicensed | No Drivers License |
| Reckless | Reckless Driving | Expired Licence | Expired Drivers License |
| Suspended | DWLS/R With Knowlege | No Insurance | Failure to Present/No Insurance |
| | | Expired Registration | Expired Registration |

(DUI - Drugs shares the pack's single DUI citation — the pack
has no drug-specific one.)

## Court

Processing resolves a case from its own data:

- **Citation → upheld.** The fine stands, recorded as imposed.
- **Charge → verdict roll, 85% guilty** (v1 choice; without the
  RNG probe the court reads the case as proven — the mod's
  fail-closed habit, same as the impairment rolls' mirror).
  Dismissed: fine zeroed, case closed.
- **Sentencing when guilty:** fine rolls 25–100% of the pack's
  maximum; probation_chance can commute the jail term (state
  probation, fine still imposed); otherwise the jail term rolls
  inside the pack's range — a life maximum sentences to LIFE.
  A jail roll of 0 months lands as a fine-only guilt.
- **Traffic charges** (the 23) additionally roll licence
  consequences: revoke first (revoke_chance → licence state 5,
  **Revoked** — a durable-layer extension; generation never
  yields it and §19's detection states stay 0–4), else
  suspension (susp_chance → suspMin–suspMax months → Suspended
  with the length on the record). Consequences write BOTH layers:
  the durable record and the live persona when the person is in
  the world. No suspension-expiry mechanic in v1 — a suspension
  stands until a later subsystem lifts it (named seam).

Decided cases stay on the record as history (the card shows the
three most recent).

**Outcome page text size (2026-10-19, his photo report — "Court
outcome text too small").** In his photo the selected case line
on the Court — Outcome page rendered fit-shrunk far below the
page's other lines: composed as ONE paired row ("name — item"),
its label budget was the 0.287 up to the value column, and the
worst case (45.74 em) drew at ~0.185 against the 0.38 row base.
Fix, three parts:

- **The case line splits at the item name's statute reference**
  (`CompCaseRefAt`): line 1 = "person — offence core", line 2 =
  the reference alone ("(VEH § 21719)"). All information kept,
  same reading order; strings without a reference stay one line.
  The splitter's token set is the pack's own (PEN/VEH/HSC/INS/
  CIV) and was verified byte-for-byte against a host model over
  all 373 penal names (224 split, 0 mismatches).
- **Outcome rows are flow rows** (full panel span instead of the
  paired column budget). Fit proof with the tree's own metrics
  (kMenuK 0.034, byte-wise MenuTextEm): worst line 1 over every
  producible case — longest persona name "Francesca Richardson"
  (10.00 em) × longest unsplit/split item — 39.90 em = 0.516 at
  the full 0.38 vs the 0.656 flow budget; worst reference 8.56
  em; every outcome body line ≤ 18.29 em. Nothing on the page
  shrinks, on either shell. The result store grew 5 → 7 lines
  (a guilty charge with a reference needs 6).
- **Both court pages take the filing pages' wide geometry on
  the tablet** (px 0.150, pw 0.70; the court value column takes
  the computer's 0.301 offset): the court list's "name —
  Citation/Charge" labels (worst 15.62 em = 0.202) were the
  same shrink on the tablet's native panel (0.157 budget →
  ~0.296) — the census find. On the computer both court pages
  are byte-identical in geometry to before; the court list on
  the computer already fit (0.202 < 0.287).

Census note (outside the court flow): the person card's
"recent decided cases" rows carry the bare item name (worst
33.51 em) — flagged for a future call. **RESOLVED
(2026-10-19, unparked by his call)** — see the next
subsection.

### Person card recent-case text (2026-10-19, unparked)

The card's ≤3 recent decided cases were single flow rows:
"kind prefix + full item name" as the label, the outcome
("Upheld $250" / "Jail LIFE") right-aligned in the same span.
The span beside the identity column is 0.461 on the computer
and only 0.241 on the tablet, and the label is fitted into
what the outcome leaves — measured on the live draw path
with the tree's metrics, the worst name (33.51 em + prefix)
rendered at ~0.30 on the computer and ~0.12 on the tablet
against the 0.38 row base.

- **Each case is now two flow rows**: row one = kind prefix
  + the offence core (the name split at its statute
  reference via `CompCaseRefAt` — the court outcome page's
  device; 224 of 373 names split), row two = the reference
  as its label with the outcome as its right-aligned value.
  No reference → row one carries the full name, row two the
  outcome alone. All information kept, same reading order.
- **The card takes the wide geometry on the tablet** (px
  0.150, pw 0.70, like the filing/court pages): the row span
  beside the identity column becomes 0.521. The two-column
  layout is unchanged — the identity column's width and
  budgets are shell terms, not panel terms, so its rendering
  is identical; the paired info rows keep their 0.130 value
  column and simply gain span.
- **Fit proof** (host-compiled from the exact source
  metrics + splitter over all 373 names and every outcome
  form): worst row one = "Chg: (F)Unlawful Throwing/
  Discharging of Destructive Device/Bomb" (no recognised
  reference — stays whole) at 30.06 em = 0.388 at the full
  0.38, against label budgets 0.445 (computer) / 0.505
  (tablet wide); worst reference "(VEH § 40000.13)" 8.56 em
  = 0.111 against row-two label budgets 0.365 / 0.425; worst
  outcome "Upheld $2735" class 6.23 em = 0.080. Nothing in
  the recent-case rows shrinks, on either shell.
- **Rest-of-card census** (measured, report-only except as
  noted): identity name full-scale on the computer (worst
  10.00 em = 0.177 ≤ 0.199 budget); on the tablet the
  longest names fit-shrink (worst → 0.409) and the WANTED
  line fits slightly (→ 0.319) — pre-existing identity-column
  budgets, unchanged by this fix. The DOB line is full for
  typical lines; the extreme combination (day 28, longest
  month, Female, Age 67 = 18.12 em) fits to 0.323 on the
  computer / 0.226 on the tablet. Paired labels are full on
  both shells; paired values are full on the computer, and
  on the tablet the License value "Suspended (24 months)"
  fit to ~0.306 — it renders at the full 0.38 now as a side
  effect of the widening (its row is otherwise untouched).
  The footer legend is full on both shells.

## Journal, logs, self-test

- api.h journal v3: `EV_CITATION_FILED = 15` (a = citation idx,
  b = seed), `EV_CHARGE_FILED = 16` (a = charge idx, b = seed),
  `EV_COURT = 17` (a = outcome code 0 upheld / 1 dismissed /
  2 fine / 3 probation / 4 jail, b = seed).
- stations.txt gains a records line (published-state pattern):
  `records: persons N citations N charges N pending N decided N`.
- Self-test stage 3 gains four counted PHASE6 checks, each with a
  printed line (no invisible checks): table counts + invariants
  (`PHASE6 computelink charges=255 groups=22 …` and the items
  line), the records roundtrip through the stores' own
  pack/unpack pair (`PHASE6 records roundtrip OK persons=40
  cases=48`), and the §19 mapping's completeness
  (`PHASE6 computelink map19=15 OK`).

## Seams

- **Custody hand-off**: charges are record-level here. When the
  Custody subsystem lands, an arrest attaches to the same seed —
  the pending charges CompuTeLink filed are the arrest's paper
  trail, and the docket is where transport/booking reads them.
- **ALPR**: the plate-keyed vehicle cache is the lookup an ALPR
  layer needs (plate → record in one find); a camera pass would
  feed plates through `VehRecSlotFor` and flag stolen/wanted
  hits.
- **Suspension expiry**: suspMonths is stored on the record;
  nothing decrements it yet.
- **Green-tier items**: carried for a future "legal items found"
  flavor line in search results.

## Pad-state probe (TEST build 86dad894…, 2026-10-19 — NOT production)

Route R1 for the MG-menu collision (his report 18:57: with the
MG menu open, D-pad Up opens CompuTeLink anyway): the opener MUST
read disabled-variant presses (DutyPhoneTick disables its ids
on duty), and dev_ng's disabled variants report the physical
press "even if the control is disabled" — so another program's
disables cannot suppress the opener as written. The one
unproven signal: the MG menu disables (group 0, id 188) every
frame while open, and LSPDNX never disables (0,188) outside its
own menu capture (which already stands the opener down). If the
port's pad state is SHARED across scripts, that reading betrays
MG; if it never moves, pad state is per-script and R1 is dead
(fallback R2 = RB + D-pad Up opener, his call).

The probe build changes NO behaviour — it only observes. A
fenced PadProbe block (src/main.cpp, switch `kPadProbeEnabled`)
samples `IS_CONTROL_PRESSED`, `IS_DISABLED_CONTROL_PRESSED` and
`IS_CONTROL_ENABLED` on (0,188) every 250 ms, duty or not, and
logs TRANSITIONS ONLY to stations.txt (ring of the first 200
lines; pushes ride the normal station-log save beats):

    padprobe t=<ms> pressed=<0/1> disPressed=<0/1> enRaw=<0/1> menuOpen=<0/1>
    padprobe compulink-open t=<ms>

`enRaw` is logged neutrally — dev_ng's PURPOSE line for
IS_CONTROL_ENABLED contradicts its name, so the data resolves
the semantics; nothing interprets it. stations.txt is stamped
`pad probe build` at the top so the file proves its build.
Removal: the probe is superseded by the next production build;
full removal = the switch + the fenced block + three marked call
sites (SaveStationLog stamp, CompOpen note, Run tick).

**Protocol**: install the probe build → sit 5 s with the MG
menu CLOSED → open MG, navigate up/down a few times, sit 5 s →
close MG → send stations.txt. Any (0,188) value flipping in step
with MG open = shared pad state = the gate gets built; a flat
record = per-script, R1 dead.

**Stripped (2026-10-19)**: the probe block, its switch and its
three call sites were removed in full from the Traffic Stop
Questions build (dc9f5176…) — the production tree carries no
probe code (source + binary census: padprobe strings 0). The
section above stands as the record of the test; the R1
question itself stays open pending a probe session's
stations.txt.

**Resolved by mgprobe (2026-10-19, hardware)**: the R1
question was answered by a standalone probe NRO (mgprobe,
`~/workspace/mgprobe/` — a dev tool, never part of the mod)
instead of an in-tree probe session. Its log
(`mgprobe-mgprobe_0_xwt3.txt`) convicts the signal: when he
pressed LB + Down physically (t=76284) the MG menu opened,
and ~46 ms later the `IS_CONTROL_ENABLED` bits on (2,188),
(0,188), (0,27), (2,172) and (2,201) all dropped 1→0
(t=76330) and stayed 0 while the menu was open; his second
LB + Down restored baseline at t=77751. Exactly ragemenu's
capture set. **Pad-disable state IS shared across scripts on
this port**, and the semantics are resolved by the data:
raw 1 = enabled, 0 = disabled (dev_ng's PURPOSE line for
IS_CONTROL_ENABLED contradicts its name — the name is
right). The same log killed the injection route:
`SET_CONTROL_VALUE_NEXT_FRAME` returned TRUE for every call
but the injected values never surfaced as control presses,
not even to the caller's own reads — mgprobe v2 (long-hold
pulses) is moot and was never delivered. The in-tree pad
probe (86dad894…) is superseded by this verdict.

**The gate (built 2026-10-19, on the checkpoint-blip build
0b9f52d9…)**: the first term of CompuLiteTick's closed-state
branch samples `IS_CONTROL_ENABLED` on D-pad Up (188) in
both groups; while either reads disabled the opener does not
fire — plain D-pad Up is navigation inside the MG menu, not
a CompuTeLink opener. The term lives only in the closed-state
branch (never in StopPadJust, never in the open shell), and
172/27 are never terms: DutyPhoneTick disables those itself
on duty, so gating on them would kill the opener. A
suppressed press is silent in-game and writes one line per
press to stations.txt through the station-log path:

    computelink gate blocked mg-open t=<ms>

**The (0,188) census** (why both groups are safe terms):
every DISABLE_CONTROL_ACTION site in src/main.cpp was swept.
The ONLY producer of a 188 disable, in either group, is
MenuCaptureInput (kMenuCaptureIds carries kCtrlUp, applied
to groups 0+2 as a pair) — and it runs solely in states the
closed-state branch already stands down for: own menu open
(MenuTick runs only under g_menu.open in Run; every
menu-open transition site sets g_menu.open first), the
Vehicle Selector (SceneOpen sets g_scene.active before its
capture call), stop/TM placement exits (they land in a menu),
and this shell's own open branch. Every other disable site
never touches 188: DutyPhoneTick (27 + 172–186), the Run
LB-phone block (27, 172), HeadlightTick (74), the §20 combo
arm (melee 140/141/142/263/264), StopPlaceCapture and
TmPlaceCapture (movement/A/B/bumpers/melee sets). The
welcome screen disables nothing — it gates reads via
g_welcomeGate, and the opener cannot be attempted then
anyway (boot lands off duty). One residual artifact, shared
identically by both groups: in the exact frame MenuTick
closes the menu (capture already ran at its top), a same-
frame Up edge would read disabled and log one line — that
press was a menu-context press, so standing down is the
correct outcome regardless of attribution.

## Hardware script

1. **In-car**: on duty, sit in a patrol car, tap **D-Pad Up** —
  the COMPUTER fades/slides in. Home → Court shows 0 pending.
2. **Stop + lookup**: pull a car over (DLS stage 3), Request ID at
  the window, get back in, D-Pad Up → Ped Lookup → the driver
  (marked "· Stop") → record card: headshot fills in, licence /
  wanted / stops read like the window readouts.
3. **File**: File Citation → a group → an item → A. Feed confirms;
  the card's citation count steps; Court now shows the pending
  case.
4. **§19 agreement**: on another stop, Issue Ticket with two
  offences → Court shows two pending cases for that driver at the
  §19 fines, under the mapped citation names.
5. **On foot**: step out, D-Pad Up → the TABLET (smaller panel).
  Vehicle Lookup → the stop car: insurance/registration match
  what Request ID showed — guaranteed, same record.
6. **Court**: process the pending cases. A citation upholds; a
  traffic charge can suspend or revoke — re-open the person's
  record and watch the licence line change; stop the same driver
  again later and the window readout agrees.
