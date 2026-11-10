# DPAD-DOWN GAME-ACTION BLOCK — the game never sees D-pad Down in an emergency vehicle

**Order:** StarkillerVv, 2026-11-09 23:11: "When in an
emergency vehicle, holding dpad down should block any game
action (switch character and record)."

**Candidate:** SHA-256
`bdd42cc75b4cbb22c57fb93c430406507a2e7954a34700d355fa9bea7b3a92a4`
· 1,085,440 B · ModuleId `5d3249bfcf6c409c2a6be309a9947efcae3e8dbd`
⚠ **Size collision:** 1,085,440 B is exactly the size of BOTH
`3ae19147` (the closed takeover build) and `f0a6c370` (the
tone-select build this one supersedes) — three builds, one
size. The SHA-256 is the only identity. Verify before
copying to SD.
**Supersedes:** `f0a6c370` (ELS-way tone selection). This
build is `f0a6c370` plus this one block, nothing else.
**Base fidelity:** the untouched tree was clean-built first
and reproduced
`f0a6c370fd374f01d5f3623cfb3a86ab5b99f6ae5ee4bdc44befc82aff84bba8`
byte-for-byte; then the fix was applied. Source manifest
against the delivered `f0a6c370` source ZIP: exactly **one**
file changed — `src/dls_mem.cpp`.

## The defect

D-pad Down is plugin-owned while driving a DLS car: its
**hold** is the mute toggle and its **tap** steps the ELS
tone. But the plugin never suppressed the press for the
game, so the same hold also reached the game's own Down
actions — the character-switch wheel surfaced and the
recording controls read the hold. A mute toggle that opens
the character wheel is the defect; a long tone-stepping
session could trip recording the same way.

## The fix (one function, one call site)

`DlsDownBlockInput()` (src/dls_mem.cpp, immediately above
`DlsTick`), called from `DlsTick` on every frame where the
player is **driving the DLS-bound vehicle** (`driving &&
cur == in.veh`, after the instance-binding early return,
before the classifiers — the HeadlightTick order: disable
first, then sample through the disable). It calls
`PAD::DISABLE_CONTROL_ACTION` in **groups 0 and 2** for:

| id | name | why it's in the set |
|---:|---|---|
| 187 | `INPUT_FRONTEND_DOWN` (`kCtrlDown`) | The frontend surface of the physical press — and the exact id the plugin's own Down classifier reads. |
| 19 | `INPUT_CHARACTER_WHEEL` (`kCtrlCharacterWheel`) | **The character switch.** A different control from the classifier's 187 — see evidence below. |
| 20 | `INPUT_MULTIPLAYER_INFO` (`kCtrlMultiplayerInfo`) | The remaining group-0 alias of the same physical press. |
| 170, 288, 289, 296–328, 349 | the recording family | Via the tree's own `CaptureReplayControls()` — see below. 289 is the Down-hold record surface; 302 (`INPUT_REPLAY_RECORD`) rides inside the block. |

### The character switch reads a DIFFERENT control — 19, not 187

This is stated plainly because it decides the build: the
plugin's Down classifier reads the **frontend** id **187**
(`INPUT_FRONTEND_DOWN`, PAD group 2). The game's character
wheel reads the **gameplay** action **19**
(`INPUT_CHARACTER_WHEEL`). Disabling 187 alone would have
left the wheel fully live. Evidence:

- dev_ng `commands_pad.sch`, `CONTROL_ACTION` enum counted
  directly for this build: `INPUT_CHARACTER_WHEEL` = 19,
  `INPUT_MULTIPLAYER_INFO` = 20, `INPUT_FRONTEND_DOWN` = 187,
  `INPUT_REPLAY_START_STOP_RECORDING` = 288, `…_SECONDARY`
  = 289, `INPUT_REPLAY_RECORD` = 302,
  `INPUT_SAVE_REPLAY_CLIP` = 170 — every value reproduces
  the tree's existing constants in core.h exactly.
- core.h's own alias resolution for the menu capture: "the
  same physical button surfaces under a different action
  id in each gameplay context… and every alias has to be
  disabled or the ones left out still reach the game" —
  with `kCtrlCharacterWheel` annotated "(D-pad Down, hold)"
  and `kCtrlMultiplayerInfo` "(D-pad Down)". The menu
  capture set (`MenuCaptureInput`) carries 187 / 19 / 20 as
  the D-pad Down ids for exactly this reason.
- His symptom is the third leg: holding Down in a car pops
  the wheel — a group-0 action firing under a press the
  plugin only ever sampled in group 2.

(A literal read site for 19 was also looked for in the
game source's frontend/control directories and not found
there — the wheel is driven through the frontend input
layer. The conviction rests on the enum, the tree's
hardware-built alias resolution, and his symptom, which
agree.)

### The recording family

Reused, not reinvented: `CaptureReplayControls()` (menu.cpp,
declared in core.h) is the capture every LSPDNX UI already
runs — the menu, both placement captures, the welcome gate —
"so while any LSPDNX UI is up the game's recording prompt
can never surface". Its evidence is recorded in core.h: on
this pad **the secondary start/stop control (289) reads
held while D-pad Down is held** (his photo, 2026-10-19
22:12 — the replay help pair surfaced under a plain menu
navigation hold), and the original build's own capture
disabled exactly 288 / 289 / 302 against the same leak.
Every remaining family id is a Rockstar Editor control
with no meaning outside the editor, and disabling an
unbound id is a no-op — the family's documented floor
logic, applied here unchanged.

### Considered and excluded

The phone-context aliases of physical Down — 173
(`INPUT_CELLPHONE_DOWN`), 181 (`INPUT_CELLPHONE_SCROLL_BACK`)
— are **not** in the driving set. They surface only inside
the phone UI, which is not the driving context (the menu
capture carries them because menus navigate alongside the
phone state; on duty the phone is deactivated entirely).
No other control was added: nothing else is provably a
switch/record input on this pad.

## The context that gates the block

- **Active:** every frame the player is the driver of the
  vehicle the DLS instance is bound to — the same binding
  `DlsTick` already maintains (`DlsResolve` / `DlsAttach`;
  the instance exists only for a DLS/siren-equipped car).
  It is **not** gated on the DLS master setting: in Off mode
  the car is still the bound emergency vehicle and the
  wheel/record leak is still his, even though the Down
  classifier itself stands down there. It is not gated on
  the classifiers' menu/comp/welcome/placement terms
  either: where those are up, their own captures already
  disable a superset of this set, so these calls land as
  the same per-frame latches twice — harmless — and the
  gate here stays exactly the ordered context.
- **Inactive, zero residue:** on foot, as a passenger, or
  in a civilian/unbound vehicle, nothing calls the block
  (a config-less car never rebinds the instance, so
  `cur == in.veh` is false there). Disabling is per-frame:
  the block ends the same frame the context does, not one
  frame later — D-pad Down is exactly stock again,
  wheel and record included.

## The classifier reads through the disable

No classifier code changed. The Down tap/hold classifier
samples `CtrlDown(kCtrlDown)` (menu.cpp), whose group-2
read is `IS_CONTROL_PRESSED(2, 187) ||
IS_DISABLED_CONTROL_PRESSED(2, 187)` — the disabled-aware
path every capture in the tree relies on (the menu's own
navigation runs under `MenuCaptureInput`'s identical
disable of 187). Verified in source: the classifier's
sample at `dls_mem.cpp` (the `ddown` read) is untouched,
as are the tap branch (`DlsToneTap`), the hold branch
(`DlsDleftFireHold`), the drop-classification block above
it, and `kDleftHoldMs` classification itself. A tree-wide
grep confirms every other `kCtrlDown` consumer also reads
through `CtrlDown`/`CtrlJust`/`NavStep` — no raw reader of
187 exists for the disable to starve. The host suite's
tone-step battery (13 checks) passes unchanged, and the
mute/tone functions are outside the one changed file's
edited region — the manifest diff is the helper + the
call site + their comments only.

## Gates

- Fingerprint audit **5/5** · signature audit **PASS** ·
  post-checks **PASS** (both builds).
- Clean build == incremental build **byte-identical**
  (`bdd42cc7…` from both).
- Host suite **141 passed / 0 failed** (unchanged — no
  host-covered function was touched).
- Self-test census **112, unchanged** (no Check sites
  added; this is a runtime input block, not a self-test
  surface).

## Hardware sheet

Setup: Sapphire pack installed as usual; this NRO loaded.
Police car (the Stanier is fine — use a sounding stage for
the tone checks, Stage 1 is mute-authored):

1. **Hold D-pad Down ~2 s** → the mute toggles ("Siren
   muted" feed line). **No character wheel appears. No
   recording prompt/starts.** Release.
2. **Tap D-pad Down** → the tone still cycles (Yelp burst;
   feed line "Tone: Yelp"). The block does not eat taps.
3. **Hold D-pad Down ~2 s again** → unmute ("Siren sound
   on"). Still **no wheel, no record**.
4. **Hold L3 / cycle stages / drive normally** → nothing
   else changed; the wheel's absence is Down-only.
5. **Civilian car:** hold D-pad Down ~2 s → **stock**: the
   character wheel surfaces exactly as vanilla. (Recording
   behaves as vanilla too.)
6. **On foot:** hold D-pad Down → **stock** wheel behaviour
   as vanilla.
7. Bring back `stations.txt` if anything above misbehaves
   — the tone/mute log lines (`tone select`, `burst enter`,
   mute flips) should read exactly as on `f0a6c370`.

## Deliverables

- `lspdnx-bdd42cc7.nro` — SHA-256
  `bdd42cc75b4cbb22c57fb93c430406507a2e7954a34700d355fa9bea7b3a92a4`,
  1,085,440 B (⚠ size collision above — verify the hash).
- `lspdnx-src-bdd42cc7.zip` — SHA-256
  `5542f49fa68d596b267a33120e04a6af36d15db09ac8233177c9746b3ecb946a`,
  74 files, same file list as the `f0a6c370` source ZIP;
  contents verified byte-identical to the built tree.
- This report at `docs/DPAD-DOWN-BLOCK-REPORT.md` (+ root
  copy `DPAD-DOWN-BLOCK-REPORT.md`).
