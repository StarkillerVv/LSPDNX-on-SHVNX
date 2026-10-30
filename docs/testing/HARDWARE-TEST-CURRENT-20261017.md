# LSPDNX consolidated hardware test — CURRENT build (2026-10-17, tuned DoorLock)

One session + one reboot covers every hardware verdict still open:
Phase 0 self-test close-out on paper, the Phase 1.5 backlog (phone
fix, menu capture v2, boot-duty fix, sheriff pass, MRPD wanted zone,
same-floor gate, blip keeper + short-range), Phase 2 (ELS + garages),
and DoorLock pairing v2 at StarkillerVv's tuning (1.5 m / 45°).

This supersedes HARDWARE-TEST-CONSOLIDATED-20261017.md (73,728 B
build — stale), the hardware scripts in PHASE2-REPORT.md and
PHASE1-DOORPAIR2.md, and the retest lists in PHASE1-BLIPFIX.md /
PHASE1-STATIONS.md. Those files remain the design record; grade
only against this one.

## Build under test — verified on disk 2026-10-17 ~15:57 UTC

- `build/lspdnx.nro` — 131,072 B
- SHA256 `b123a125702dbcedd89095361cc18648dc390f3ddde7465ed71403efa3204d98`
- ModuleId `b6d37fe9dc5f16177782b0b68abf8eb2e2efd1c50` (non-zero)
- Source constants verified in `src/main.cpp`:
  `kDoorInteractRange = 1.5f`, `kDoorPairHeadTol = 45.0f`,
  pair distance ≤ 2.4 m, scan radius 3.0 m, same-floor gate 1.6 m.
- If the file on the SD doesn't hash to the above, it's not this build.

Install: close GTA, replace `lspdnx.nro` in
`switch/gtav-scripthook/plugins/`, launch Story Mode with the
mount-fixed host as usual.

## 1. Boot (once, first)

- ONE ~10 s MP transition (freeze, loading circle, "entering
  online") shortly after loading in. A second one later = FAIL.
- Self-test notification reads PASS. `lspdnx-selftest.txt` must
  contain the PHASE2 lines:
  `PHASE2 els vcf extras=12 prml_lo=1,4 … OK`,
  `PHASE2 fallback sheriff src=… OK`, `PHASE2 garage stations=9`,
  `PHASE2 PASS`.

## 2. Menu capture + phone fix

- LB + D-pad Up opens the menu — phone must NOT appear.
- While open, hammer D-pad in all directions plus A and B: phone
  never appears, nothing in the game reacts.
- Close the menu: plain D-pad Up gives the phone back.

## 3. Station blips (keeper + short-range, current expectation)

- Pause/frontend map: all 11 stations, blue police sprite (60),
  named, "Police Station" legend entry, visible from across the map.
- Minimap: a station blip shows ONLY once within minimap range
  (short-range is now TRUE — edge-clamped badges from across the
  map = FAIL, that was the rejected behaviour).
- After 10+ min, cross-map travel and a death/respawn: all still
  there, no duplicates.
- Verdict on paper lives in `stations.txt`, "Station blips:"
  section: `spriteSet=0` + `spriteNow=60` = healthy.

## 4. MRPD / Downtown — one visit, five checks

a) **Whole-building access** — locker room, cells corridor,
   offices/briefing, garage + rear doors, rooftop. Note any door
   that still refuses (model + position is enough).
b) **DoorLock single + range (tuned)** — aim at a cell gate:
   prompt appears at ~1.5 m (step back past ~1.5 m: prompt gone).
   First aim reads "Right D-pad: Lock door" (default-unlocked).
   Toggle locks (won't open), toggle again unlocks, feed is the
   SINGULAR "Door locked" / "Door unlocked". Negatives: no prompt
   with menu open, in a vehicle, or aiming at a wall/ped/car.
c) **Pairing v2 (the headline fix)** — lobby double doors: aim at
   ONE leaf for a beat (let the scan land), Right D-pad once →
   feed says **"Doors locked"** (plural) and NEITHER leaf opens.
   Then aim at the OTHER leaf, Right D-pad → both unlock together.
   If it still goes single, do not retry blindly — `stations.txt`
   now logs it (see Report back).
d) **Same-floor gate** — from the lobby floor, aim down at a cell
   door below: NO prompt, Right D-pad does nothing. Go to the
   cells floor: same door prompts and toggles. Lock a cell
   downstairs, go upstairs: it stays locked.
e) **Wanted-free zone** — off duty, bring 2–3 stars in: they clear
   on entry, HUD stays empty. Fire a weapon inside (lobby,
   upstairs, garage): no wanted. Walk out past ~65 m, commit a
   crime: 100% vanilla. Go on duty inside, walk out: on-duty
   suppression intact outside. Go OFF duty while inside: within
   ~1 s the zone re-owns it (fire a weapon: still no wanted).

## 5. Garage + ELS (MRPD garage, ~434, −1014, 29; best at night)

- On duty at Downtown. In the garage zone (≤ 12 m of the anchor),
  open the menu, flip RB: Duty → ELS → **Garage** (page is only
  offered in-zone). Take a vehicle: spawns at the garage spawn
  point, plate **LSPDNX**, feed confirms.
- Get in as driver. **D-pad Left** cycles stages 0→1→2→3→0:
  Stage 1 — SECL advisor chase (extras 7–9). Stage 2 — advisor +
  lightbar outer pair only (extras 1+4, dimmer env). Stage 3 —
  full bar + rear warning + headlight wig-wag + stock siren while
  seated. Back to 0 — everything off except the dim cruise pair.
  (Stock-fleet caveat, known and accepted for this test: extras on
  stock cars are accessories, so judge the stage *sequence and
  gating*, not lightbar realism — the pro-ELS fleet is the parked
  patchday-DLC project.)
- Menu → **ELS page**: footer names vehicle, stage, VCF source
  (`fallback`, or `SD file` if `lspdnx-vcf-police.xml` was copied
  to settings/). Try SECL Off at stage 3, Cruise Off, Takedowns
  and Scene Lights on.
- Back in the zone, Garage page → **Store Vehicle**: car deleted,
  feed confirms. Take another: the previous one is replaced,
  never duplicated.

## 6. Sandy Shores Sheriff (~300 m approach triggers the pass)

- Interior loads and is walkable (cap removed, pinned/active).
- **Front pair = the distinct-model door test**: same pairing
  check as 4c on the sheriff front doors — lock from one leaf,
  both stay shut; unlock from the other leaf.
- Office door: DoorLock only (no hardcoded unlock) — aim →
  default-unlocked prompt → lock/unlock works and is remembered.
- `stations.txt` records which IPL name form activated.

## 7. Paleto Bay Sheriff

- Same checks as §6 (interior, front pair, office door).
- `stations.txt` records the form that took.

## 8. Reboot — boot-duty fix (do last)

- Go on duty at any station, quit the game mid-shift, relaunch.
- Expected NOW: duty lands **OFF**, civilian restored exactly,
  menu offers "Go On Duty". (The old HARDWARE-TEST.md expectation
  "still on duty" is stale — do not grade against it.)

## Report back

One PASS/FAIL line per numbered section (4a–4e separately), plus
two files from `switch/gtav-scripthook/settings/`:

- **`lspdnx-selftest.txt`** — closes the Phase 0 formal close-out
  (still never sent) and carries the PHASE2 section.
- **`stations.txt`** — one file, three verdicts: "Station blips:"
  (`spriteSet` / `spriteNow=60`), the sheriff IPL name forms, and
  "DoorLock toggles" — paired lines show
  `partner 0x… @(...) dh=…` (0-ish = same-facing, 180-ish =
  mirrored); a `partner none; nearest 0x… at X m` line names
  exactly what disqualified the pair, so a FAIL there is still a
  usable datum, not a dead end.

On any other FAIL: which step, what the screen showed, and a
screenshot if it's visual.
