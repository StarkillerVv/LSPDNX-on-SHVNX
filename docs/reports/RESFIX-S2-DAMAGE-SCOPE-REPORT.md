# RESFIX-S2 — Choreo damage interruption: scoped to who bled

**Programme:** LSPDNX resolution-fix programme, Tier-4 rank 3 (S-2,
shared machinery).
**Base:** `b552efce8de7889092bee62107612432a2b968f40d36f6a1c68b4d8b87746c1c`
(RESFIX-T4H2).
**Candidate:** `c624f53916d7e41f5bbce55f7991d7804e2416d16d792973355fa419a1ad9b7a`
· 1,261,568 B · ModuleId `d08f3cb943c5bbcfb5cc5da72b2fc9e6e2f1eaec`.
**Source ZIP:** `lspdnx-src-c624f539.zip`, SHA-256
`94d83665ea3711516251f31a71e7fb895b538274ef088961dde750a63fc689ba`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,261,568 B
> is now a **fourteen-way** collision (every candidate since F-10).
> The hash is the only identity.

## Delta vs the `b552efce` ZIP — exactly 1 file

- `src/callouts.cpp` — the damage/melee interruption block in
  `CalloutChoreoTick500`.

## The fix (Tier-4 spec S-2)

The Director read every actor against its beat-entry health
snapshot: **any** actor's health drop, or melee contact near the
officer, degraded the whole sheet — the hostage clipped by a
passing car collapsed the flagship choreography into a generic A2
scene. The check now splits by who bled, reusing the retire
machinery verbatim:

- **Principal** damaged or in melee → **degrade**, exactly as
  before (the officer engaging the taker/dealer is the sheet
  ending early by design).
- **Non-principal threat role** (the scene registry's
  Subject/Robber — the accomplice) **in melee with the officer**
  → **degrade**: he has joined the fight and the archetype sweep
  should own him.
- **Everyone else** — a non-threat actor (Worker hostage, Second
  buyer) damaged or in melee, or a threat actor damaged without
  melee → **retire the slot** (`s.choreoRetired |= (1u << i)`, the
  identical write the vanish/death/300 m paths in the same loop
  already use) and continue. The struck-slot block below then
  gives the machine's own answer if the current beat actually
  tasks the retired actor: twin re-entry, skip, or degrade on the
  last beat — so a hostage hurt mid-sync-beat still degrades the
  *beat* through that path, which is correct, instead of killing
  the sheet for a bystander's scratch.

No new state, no new helper: the retire write, the scene role
registry (`s.roles`) and the struck-slot block all existed.

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `c624f539…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held**.
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. **Hostage Situation**: have a stray car clip the hostage (or
   otherwise scratch a non-principal actor) mid-sheet — the sheet
   must NOT collapse into a generic scene on the spot; the beat
   machinery answers for her slot instead. Engaging the TAKER
   directly must still degrade the sheet as before.
