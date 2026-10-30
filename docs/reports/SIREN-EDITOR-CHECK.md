# Siren Editor — cross-check of SIREN-EDITOR-PREP.md (2026-10-19)

Prep done in the "Discussion avec Livelights" side chat at
StarkillerVv's call ("Prep the editor spec (no build)"), checked
against: the LiveLights 1.2 package on disk
(`~/workspace/lspdfr-nx/reference/pc-mods/LiveLights/` — README,
`LiveLightsSettings.ini`, DLL field/menu strings), the proven
Switch DLS facts (`PHASE2-DLS-MEMORY.md`, `DLS-MEMORY.md`, audit
input census), and the 2026-10-19 05:05 correction: **the editor
is an independent dev-tool NRO, never shipped; the mod consumes
its exports as data.** That direction stands — this file only
flags what the filed spec needs before a build is called.

## Confirmed as-is

- **Palette = INI, byte-exact.** The spec's six colours match
  `LiveLightsSettings.ini` [Default Color Options] verbatim
  (halogen red 0xFFFF1405, halogen blue 0xFF2130FF, LED red
  0xFFFF0300, LED blue 0xFF000AFF, amber 0xFFFF4800, white
  0xFFFFFFFF), plus custom hex in the tool.
- **Table geometry.** 21 records × 0x48 per setting, block pitch
  0x5E8, 20 lights — matches the engine's proven layout
  (`kDmSettingBlockSize`, `kDmRecordSize`).
- **Menu combo = LB + RB + B** (StarkillerVv, side chat
  2026-10-19 05:06 — supersedes the spec's original RB + D-pad
  Down proposal, and SIREN-EDITOR-PREP.md is updated to match).
  Census check (AUDIT-P2 input table): no mod binding uses the
  chord. B (202) alone is menu back/close, placement back, and
  scene cancel — all contexts where LB+RB are never held
  together (in-menu LB/RB are page-flip taps, TM rotate is
  placement-mode). Chord semantics for the tool: B just-pressed
  while LB AND RB are both already held — a state the mod never
  produces, so the two menus cannot fight over the same press.
- **Snapshot/restore, volatile-until-export, own plugin id +
  ModuleId, exports to SD** — all consistent with the dls-mapping
  tool precedent and the storage ABI (flat names, ≤64 KiB; an
  exported setting is a few KiB at most).

## CONFLICT — "apply any setting to the current vehicle"

The spec's siren switcher (repoint the vehicle's setting,
LiveLights-style) has **no proven Switch mechanism**. The
per-vehicle question was checked and closed on 2026-10-18: the
port keeps no per-vehicle settings reference; the sequencer
computes `block = base + id × pitch` per beat, and patching the
addressing code was declined as a risk class. LiveLights'
switcher rides the PC EmergencyLighting SDK object, which has
no analogue here. Options at build time:

- **A — block copy (recommended):** "apply setting X to this
  car" = copy X's 0x5E8 block over the current vehicle's own
  setting block (snapshot first, restore exists). Preview works
  on any car, but the blast radius is every vehicle sharing the
  car's own id, for the session. Label it that way in the menu.
- **B — drop the switcher in v1:** browse/edit is by setting id;
  preview only on a car that actually binds that id (spawn the
  right car from the fleet list: 13 → police/sheriff, 1 →
  police2/police4/sheriff2/pranger/riot, 2 → police3, 12 →
  fbi/fbi2, 5 → policet/policeold1, 6 → policeb, 4 → ambulance,
  7 → firetruk, 8 → policeold2).

## Gates (unproven on Switch — do not spec as working)

1. **RotationSeq offset.** FlashSeq (+0x20 in record) is
   write-proven and Colour (+0x38) is read-verified byte-exact;
   RotationSeq (+0x0C) is PC-layout-derived only, and stock
   fleet words there are 0xFFFFFFFF. Ship the rotation row
   experimental: first enable per session does write +
   readback + a visual rotator check before the row unlocks.
2. **Colour writes.** The mod engine never writes colour (the
   +0x38 hook was left for a future dialect). The tool's write
   mechanism (svc-validated write + readback, the DmWriteWord32
   pattern) is proven for FlashSeq; colour is a first write on
   a new offset — snapshot cover makes it safe to attempt.
3. **Colour edits vs the mod's verify gate (the one real
   interaction).** "Zero runtime interaction" is true of code,
   but both tools share the table: the mod's gate verifies a
   block's 20 colours byte-exact against stock before its first
   write to that id. If the tool edits a colour on an id the
   mod hasn't verified yet in that session, the mod fails dark
   on that id (vfail in the dlsmem line). Rule for authoring
   sessions: colour editing = tool-only sessions (mod not
   loaded), or accept fail-dark on colour-edited ids when both
   are loaded. Sequence/flash edits have no such interaction.

## Preview quirk the spec should carry (dls-mapping v2 lesson)

A lamp whose FlashSeq goes to zero mid-engagement does not go
dark until a fresh siren engagement (hardware, 2026-10-18). The
mod may never bounce the siren (adoption doctrine), but a dev
tool may — dls-mapping v2 did exactly this and was confirmed
working. Add a **Bounce on apply** row (default on): after an
apply that zeroes any lamp, bounce a running siren off→on
(~150 ms, mute preserved, debounced).

## Browse scope

The boot scan finds 9 blocks; pitch derivation can address
neighbouring ids, but embedded Sig colours (the strong
identity check) exist only for the 9 fleet settings
**1, 2, 4, 5, 6, 7, 8, 12, 13**. Ids outside that set are
header-check only (id + count 20). v1: non-Sig ids browse
read-only, marked unverified; editing them waits for a Sig
extension or an explicit override row.

## LiveLights parity gaps (optional — call them at build time)

LiveLights 1.2 also has, from the DLL's menu/field census:

- **Copy siren properties** between lights and between
  settings (copy-mode from/to/self) — cheap in the tool, high
  authoring value. Recommend in v1.
- **Per-setting sequencer BPM / time multiplier** — our
  analogue is the header rate word (+0x2C, observed 150–300
  across settings, never part of the verify gate, covered by
  the full-block snapshot). Editable in the tool with that
  clamp; export it in the carcols XML.
- **Head/tail light sequencer menus** — LiveLights edits them;
  our header words at +0x38/+0x3C are fleet-constant
  55555555/AAAAAAAA and the mod never writes them. Tool-only
  territory: expose with a warning, or leave out of v1.
- **Export options**: select multiple settings per export
  file, allow-overwrite toggle, siren id/name set in the menu
  before export (LiveLights' README workflow). The spec's
  filename choice covers part of this; add id/name rows.
- **Not portable, do not chase**: flashiness, corona
  size/intensity/pull, flash/rotation delta/start/speed/
  multiples, scale factor. LiveLights exposes them, but their
  offsets inside the 0x48 record are unmapped on Switch.
  Out of scope until a record-layout probe maps them.

## Export mapping decision (open, for the build call)

Our DLS configs bind by **model name** (file per model), the
editor edits by **setting id**. **Filename settled by
StarkillerVv (2026-10-19, final form): a new created setting
exports per model as `Livelights-<model>.xml`**, with a
`-<n>` suffix when more than one config exists for the same
car (never overwrite). How the mod later binds these configs
is a mod-side build-time follow-on, not the tool's problem.
Pattern→stage mapping is still open:
the editor authors ONE pattern set per light (the base
setting), a DLS config has three stage slots. Proposal: emit
the pattern as all three stages, `apply_default_siren_settings`
NOT set — authoring intent is "this is the car's look". The
alternative (Stage 3 only) leaves Stages 1/2 all-dark under
current engine semantics. Decide when the build is called;
the carcols export is unaffected either way.

## Bottom line

Filed spec stands with: switcher reworked (block copy or
dropped), rotation behind a first-use gate, the colour/gate
session rule written in, bounce-on-apply added, browse scoped
to the 9 Sig ids for editing, and the export stage mapping
decided at build time. No build ordered; tooling track.
