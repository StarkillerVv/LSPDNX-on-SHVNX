# Whole-mod audit — 4 phases (2026-10-19)

Spec: StarkillerVv, main chat 2026-10-19 00:53 — deep analysis,
flaw discovery, fix, audit again; the mod must work for **at least
1 hour** of continuous play. **This is the LAST item in the build
queue** (Callouts → Backup → Pursuit → this audit). Every flaw goes
in a register: id · severity (crash > leak > logic > cosmetic) ·
subsystem · evidence · fix · retest result. Nothing closes on a
claim — only on a retest.

## Phase 1 — Static audit (offline, source-level)

- **Native census**: every native call in the tree checked against
  the SHVNX headers/EXACT table — signature widths, BOOL vs INT,
  handle types, return-value handling. (The SanScript lesson in
  C++ form; this error class cost the most cycles all project.)
- **Budgets**: image + BSS vs the 2 MiB per-plugin caps with the
  full feature set in; static allocation inventory — every fixed
  array justified or shrunk; descriptor/table data in image
  (const), never BSS.
- **Data integrity**: all static tables round-tripped by a checker
  — DLS config corpus (the 22), charges/citations (255/118),
  callout descriptors, unit matrix, stations/agencies — parse
  counts must match the prep docs exactly.
- **Persistence audit**: every LXP store — version fields, load
  defaults on corruption, save/load round-trip, cross-build
  compatibility (a settings file from build N must not crash N+1).
- **Self-test coverage map**: every subsystem lists its PHASE
  lines; gaps (subsystems with no lines) are flaws by definition.
- **Dead code + TODO census**; build reproducibility (clean build
  from the tree = the shipped hash class).

## Phase 2 — Dynamic audit (logic and interactions)

- **State machines**: duty, stop, custody, dispatch, backup,
  pursuit — every state has an exit, every exit walks its cleanup
  registry, no state reachable that can't be left.
- **Interaction matrix**: the ugly crossings, enumerated and
  answered for each pair — off-duty during transport · death
  during booking · pursuit starts during a callout scene · menu
  opens mid-PIT · ALPR hit on the pursuit suspect · backup
  dismiss during felony stop · locker duty while a prisoner rides ·
  scene props inside a pursuit route. Each cell: defined behavior
  or a flaw.
- **Timers and races**: cooldowns, offer expiry vs accept on the
  same tick, join intervals vs caps, despawn ranges vs re-requests.
- **Input census**: every control id read anywhere, one table —
  collisions (the D-pad Right family) listed with their disam-
  biguation rule; any control with two live meanings in the same
  context is a flaw.
- **Failure injection** (code review level): entity deleted by
  the game mid-scene, model load timeout, save write failure,
  scene spot invalid — each path must degrade, never hang.

## Phase 3 — Hardware soak (his console, structured protocol)

The 1-hour bar lives here. One continuous session, scripted mix:
duty on (locker) → stops (comply + a flee → pursuit → custody →
booking) → CompuLite work (records, charges, court) → callouts
(≥3, mixed archetypes) → backup (patrol + K9 + a panic) → a TM
scene left running → radar/ALPR patrol → duty off/on cycle.
- **Checkpoints every 10 min**: self-test + stations files pulled,
  entity counts (arrested list, scene registry, active units)
  must return to baseline between beats — a rising count is a
  leak, logged as a flaw with the checkpoint number.
- **Stress corners** inside the hour: max backup + pursuit
  overlap · rapid menu paging across all menus · repeated
  garage/vehicle-selection cycles · two bookings back to back ·
  dismiss-all during a felony stop.
- **Logging**: any crash (exact beat + last action), any hitch
  >1 s, any stuck state (what unfroze it). Pass = **≥60 min
  continuous, zero crashes, counts at baseline at minute 60, no
  progressive slowdown**.

## Phase 4 — Fix and re-audit (the loop)

- Triage the register: crashes first, then leaks, then logic,
  then cosmetic. Fixes land **one severity class at a time**, each
  fix adding a regression guard (a new self-test PHASE line or a
  Phase 2 matrix cell) so the flaw can never silently return.
- **Re-audit**: Phase 1 static pass re-run over every changed
  file · Phase 2 matrix re-checked for the touched subsystems ·
  **Phase 3 soak repeated in full (another clean 60 minutes)**.
- Exit criteria: clean static pass + clean interaction matrix +
  clean 60-minute soak + register closed (or items explicitly
  deferred by StarkillerVv, in writing in the register).
- If the re-soak fails, the loop repeats — Phase 4 has no fixed
  iteration count; the bar doesn't move.

## Deliverables

docs/AUDIT-P1-STATIC.md · docs/AUDIT-P2-DYNAMIC.md ·
docs/AUDIT-P3-SOAK.md (per run) · docs/AUDIT-FLAW-REGISTER.md
(living) · final docs/AUDIT-SIGNOFF.md against the exit criteria.
