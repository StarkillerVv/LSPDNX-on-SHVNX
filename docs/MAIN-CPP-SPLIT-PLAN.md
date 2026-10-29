# Plan — split src/main.cpp (45,056 lines, 1.96 MB) into ~15 units

StarkillerVv's call, 2026-10-25. Pure code motion: no behaviour change,
no feature work rides along. Each step is one gated build.

## Why it's mechanical (verified in the tree)

- build.sh already compiles a UNITS array (plugin_api.cpp, plugin_start.s,
  svc.s, main.cpp) one `-c` at a time and links — adding units is a
  one-line change per file, same FLAGS for every unit.
- The whole of main.cpp lives in ONE anonymous namespace (line 33 →
  45052). Everything shares file-scope state and functions by internal
  linkage. That web — not the line count — is the real work.

## The one structural change

- New `src/core.h`: shared types/enums, POD globals as `extern`
  declarations, and prototypes for the cross-unit helpers (Notify/feed,
  menu API, subject accessors, tick entry points). Globals stay POD —
  the no-global-constructors rule is untouched.
- Definitions live in exactly one .cpp each (core state in core.cpp).
- A missed declaration is a link error: loud and safe, never silent.

## The 15 units (today's line spans, approximate)

| # | File | Holds | ~Lines |
|---|------|-------|--------|
| 1 | core.cpp | Entry (Run, shvPluginQuery), core state + persistence, civilian snapshot/stores, custom natives, duty state machine, Welcome screen | ~5,500 |
| 2 | menu.cpp | Menu framework + corner hint | ~1,450 |
| 3 | duty.cpp | Stations (access, MRPD, blips, wanted-free zone), station garages, LSPDFR duty flow, Police Locker scene, vehicle selection | ~5,200 |
| 4 | doorlock.cpp | DoorLock incl. v5 raycast fan | ~900 |
| 5 | dls.cpp | Name resolution, DLS data model, embedded fleet tables, XML reader + parser, resolution | ~2,600 |
| 6 | dls_mem.cpp | Memory backend (svc query, signatures, base search, scan, table access), stage compose/apply, buffer pin + siren runtime, headlight control, DLS page, fleet test | ~3,400 |
| 7 | pullover.cpp | Traffic-stop core: scenario roll, Custom Pullover layer, walk-up, target-agnostic contacts, candidate acquisition | ~3,100 |
| 8 | ped_menus.cpp | Stop The Ped, Traffic Policer, Vehicle context + standalone arm, menu pages 3/4/8/11/12/23/24 | ~3,100 |
| 9 | traffic_manager.cpp | Traffic Manager, scenes + save/load, placement editor, spike strips, Close Road, DUI checkpoint | ~3,000 |
| 10 | records_computelink.cpp | Durable records, court, vehicle records, CompuTeLink shell | ~2,200 |
| 11 | custody.cpp | Custody: booking, C1 verbs, transport, tackle, route-to-jail, custody self-tests | ~3,450 |
| 12 | tools.cpp | Settings store (LXP9), Speed Radar, ALPR, Tools page | ~1,250 |
| 13 | callouts.cpp | Callouts: dispatch offer, scene builders, lifecycle, blip owner | ~4,900 |
| 14 | backup_pursuit.cpp | Backup matrix pipeline, pursuit, Better EMS, service supervision ticks | ~6,600 |
| 15 | selftest.cpp | Boot self-test (API consumer) — extracts last; it links against everything | ~2,600 |

Existing headers stay as they are (callout_tables.h, compulite_tables.h,
loadout_tables.h, backup_tables.h, door_models.h, api.h, names.h, …).
backup_pursuit.cpp is the known outlier; if it chafes it splits later
into backup.cpp + pursuit.cpp as a step 16, same method.

## Order (lowest-risk first, one gated build per step)

0. core.h skeleton + build.sh UNITS learns the new files (no code moves).
1. welcome → core.cpp already holds it; selftest.cpp out (consumes all,
   calls little back).
2. doorlock.cpp, tools.cpp — small, few cross-calls.
3. records_computelink.cpp, traffic_manager.cpp.
4. custody.cpp, callouts.cpp.
5. backup_pursuit.cpp.
6. dls.cpp, then dls_mem.cpp (see audit warning below).
7. duty.cpp, pullover.cpp, ped_menus.cpp.
8. menu.cpp last of the moves — everything consumes it, so it moves
   once the consumers are already separate units.
9. core.cpp is what remains of main.cpp; rename at the end.

## Gates for every step (non-negotiable)

- Pure motion: the diff moves code, it does not edit it.
- build.sh audits pass (5/5 class checks green).
- Boot self-test invariant: counted checks stay 103, passed=8.
- NRO size delta explained (separate TUs can change inlining; a large
  unexplained delta stops the step).
- Run()'s tick call order byte-identical in sequence — cadence is
  load-bearing (optimization restructure, 2026-10-19).
- Hardware: batch the boots — one spot-check build per 3–4 extractions
  on the consolidated sheet, not 15 separate boots.

## Known traps

- build.sh's two python audits read `src/main.cpp` BY PATH (fingerprint
  table; fleet colour tables). When dls.cpp/dls_mem.cpp extract, repoint
  the audits at the new homes in the same step or the build asserts.
- Cross-unit calls that were previously inlinable may change codegen.
  Same FLAGS everywhere (build.sh already does this); the self-test +
  soak gates are the net.
- Static-init order is NOT a risk: all state is POD by house rule.
- Do not split mid-subsystem state: a subsystem's globals and its tick
  move together, in one step.
