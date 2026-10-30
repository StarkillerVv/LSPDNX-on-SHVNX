# Siren Editor — INDEPENDENT dev-tool NRO (2026-10-19)

Spec: StarkillerVv, main chat 2026-10-19 05:05 — the LiveLights-
style editor is a DEVELOPMENT TOOL in its OWN NRO. Never shipped
with the mod; loaded only during config-authoring sessions. The
mod consumes its exports as data. No memory API involved: like
the DLS probe it is based on, it does its own table scan.

## Base

The Route B probe code (proven on hardware, fleet test 16/16):
main-base discovery, siren settings table scan (21 records per
setting, record pitch 0x48, block pitch 0x5E8, 20 lights), pool
resolution for the current vehicle. The editor grows a menu and
an export on top of that foundation — the risky part is done.

## Functions

- **Browse settings**: list every siren setting in the table by
  id; view its 20 lights; **apply to current vehicle** (repoint
  the vehicle's setting, LiveLights-style) to preview any setting
  on any car.
- **Edit per light** (1–20): flash sequence and rotation sequence
  as 32-step patterns (step editor: advance per step, toggle),
  colour from the palette (LiveLights' defaults: halogen red
  0xFFFF1405, halogen blue 0xFF2130FF, LED red 0xFFFF0300, LED
  blue 0xFF000AFF, amber 0xFFFF4800, white 0xFFFFFFFF) + custom
  hex entry. White-lamp awareness: the tool WARNS when editing a
  lamp whose stock colour is 0xFFFFFF (the headlight lesson).
- **Live preview**: edits write the live table immediately — the
  pattern plays on the car in front of you (via the mod's stage 3
  when LSPDNX is loaded, stock siren behaviour otherwise).
- **Snapshot/restore**: original bytes of every touched setting
  are captured at session start; one row restores stock. Session
  edits are volatile until exported.
- **Export**: writes the edited setting as (a) carcols-style XML
  and (b) our DLS config XML, via its own settings namespace to
  the SD card. **Filename rule (StarkillerVv, 2026-10-19,
  final form): a new created setting exports per model as
  `Livelights-<model>.xml`** (e.g. `Livelights-police3.xml`);
  **when more than one config exists for the same car, a
  `-<n>` suffix is appended** (`Livelights-police3-2.xml`,
  `-3`, … — his "-10" was an example of the tenth). Exports
  never overwrite (the original LiveLights' default:
  `DefaultAllowOverwriteOnExport = false`). This supersedes
  the earlier `livelights-dls-config-<settingId>.xml` rule.
  Exports are the deliverable — they join the dls-import
  corpus like PC packs.

## Form rules

- Separate plugin id + auto-stamped unique ModuleId (the 0x616
  lesson); its own menu combo that cannot collide with the mod's
  inputs: **LB + RB + B** (StarkillerVv, 2026-10-19 — supersedes
  the RB + D-pad Down proposal). Chord semantics: B just-pressed
  while LB AND RB are both already held. Census check
  (SIREN-EDITOR-CHECK.md): no mod binding uses the chord; B's
  mod handlers are all in-menu/placement contexts where LB+RB
  are never held together.
- Zero interaction with lspdnx.nro at runtime: both read the same
  game table, nothing else. Either works without the other.
- Out of the mod's build queue: tooling track, built when called.
  Release builds of the mod never contain editor code (protects
  the 2 MiB image budget and the audit surface).
