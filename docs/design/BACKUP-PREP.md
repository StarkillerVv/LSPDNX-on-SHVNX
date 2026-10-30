# Backup — implementation prep (2026-10-19)

> AMENDED by docs/PR-OVERHAUL-PATCH.md §B1–B8 (Unit Manager, Panic/
> Group presets, capability flags, matrix v2, felony stop, K9 depth,
> autopsy reports, service codes). Read both before building.

Spec: StarkillerVv, main chat 2026-10-19 00:27 — "Prepare backup.
Independent menu. Opened LB + D-pad Right."
Reference packs filed: PoliceBackup (pursuit auto-join), ResponseBackup
1.1.0 by Chzy (auto-dispatch on callout accept), Ultimate Backup +
Policing Redefined (library), LSPDFR 0.4.9 data (foundation spec:
8 unit types × 6 regions backup matrix from agency data).

## 0. The menu — INDEPENDENT, LB + D-pad Right

Backup is NOT a main-menu page. It has its own menu on **LB + D-pad
Right** (main menu stays LB + D-pad Up — the LB modifier keeps it
distinct from the plain D-pad Right contextual prompts and the
headlight tap; same capture discipline as the main menu while open).
**Layout: pages by SITUATION, not one flat list** (StarkillerVv,
2026-10-19 00:37). Doctrine: the page sets the urgency — inside
Assist, code is a row choice; on the Pursuit and Tactical pages
everything is Code 3 by doctrine (no code-picking mid-chase).

- **Page 1 — Assist** (stops, callouts, general help):
  Patrol Code 2 · Patrol Code 3 · State unit · K9 · Partner toggle
- **Page 2 — Pursuit** (rows live only while a pursuit is active):
  Request pursuit unit · Spike strip ahead · Roadblock ahead ·
  Air support · PIT status row
- **Page 3 — Tactical**: SWAT · Felony stop · Panic package ·
  Group response (PR-OVERHAUL-PATCH B2/B5)
- **Page 4 — Services**: EMS · Fire · Coroner (the service-vehicle
  pattern, same family as tow/transport; tow/transport themselves
  stay in their contextual menus)
- **Page 5 — Units**: the Unit Manager (B1) — one row per active
  unit with status, select = dismiss that unit · Dismiss all
- Status rows on every page: units en route / on scene (count)

## 1. Unit matrix (LSPDFR data, foundation spec)

Units spawn as the REGION's agency (agency.xml/backup matrix over
the 6 regions): city → LSPD, county → LSSD, highway → SAHP, parks →
SAPR. Officers wear the agency duty loadouts (existing tables);
their cars run the fleet DLS configs. Unit types: Local Patrol,
State Patrol, Local SWAT, State SWAT, K9, Air Support (+ services).
Availability flavors by region — a city patrol request in Blaine
sends sheriff, not LSPD.

## 2. Response behavior

Per unit, one pipeline: spawn at a road node 250–400 m out → drive
to the scene (Code 2: road-legal, no siren, arrives quiet ·
Code 3: DLS stage 3 + siren, urgent driving) → park offset from the
player's position/facing → officers exit → working positions:
guard the player/suspects, cover angles, engage hostiles only.
Dismiss (menu or Code 4): return to car → drive off → despawn at
range. Units are registered entities (cleanup on off-duty/death/
reload, same registry doctrine as callouts). **Caps for perf:
max 4 ground units (8 officers) + 1 air unit active at once**; the
menu refuses beyond the cap with a feed line.

Air support: helicopter arrives, orbits the scene, spotlight at
night; no weapons unless a pursuit escalates it (Pursuit spec).

## 3. Partner (Ultimate Backup's signature)

One persistent partner, agency-matched: follows on foot, rides as
passenger in the player's car, takes the passenger-side position at
traffic stops, guards arrested peds (custody synergy — a partner
present makes escort/booking smoother), engages hostiles. Toggle in
the backup menu; dismissed like any unit but re-requestable anytime.
Partner state persists with the duty session, not across off-duty.

## 4. Pursuit integration (PoliceBackup's domain)

When the Pursuit subsystem runs a pursuit, AI units AUTO-JOIN on an
interval toward a cap — PoliceBackup's shape: maxUnits with a
unitJoinInterval (theirs: 15 / 20 s; ours: pursuit cap from the
Pursuit spec, join ~15–20 s), helicopter joins when desperation
escalates (sustained pursuit / shots fired). Hardcore toggle
(SWAT-only joins) noted as a settings row, default off. Spike
strips and roadblocks belong to the Pursuit prep, not here.

## 5. Auto-dispatch (ResponseBackup's idea)

ResponseBackup 1.1.0 (Chzy) auto-sends backup when a callout is
accepted, mapping callout-name keywords → type/code/count
(Robbery/Shots → Code 3 units; default LocalPatrol Code 2 ×1).
Ours maps the CALLOUT ARCHETYPE instead of name keywords (cleaner —
the descriptor table already carries it): A7 robbery → patrol ×1
Code 3 suggested; A2 shots → patrol ×2 Code 3; A1/A4/A5/A6/A8 → none
by default. **Toggle: Auto-dispatch ON/OFF in the backup menu,
default OFF** — the suggestion shows on the Dispatch status row when
off ("Backup suggested: Patrol Code 3") so the player keeps agency.

## 6. Optimization (same contract family)

Timers not ticks for unit state checks · drive/guard are engine
tasks (cheap) · staged spawns (one unit per beat, never a burst of
four cars in one frame) · registry cleanup on every exit ·
despawn discipline (drive-off + range, no teleport-vanish in view).

## 7. Build order + self-test

Roadmap slot: after Callouts Tier 1 (the T3 callouts consume it:
TrafficStopBackup ×3, K9BackupRequired, PrisonTransport cover,
AmbulanceEscort, OfficerShootout). Build: menu + patrol pipeline →
K9 → SWAT/state flavors → air → partner → services rows →
auto-dispatch + pursuit seams. Self-test: matrix integrity across
the 6 regions, cap invariant, registry empty-after-dismiss dry-run.
