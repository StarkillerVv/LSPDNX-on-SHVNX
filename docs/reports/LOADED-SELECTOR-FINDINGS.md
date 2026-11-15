# LOADED SELECTOR — findings (desk pass, 2026-11-14)

**READ-ONLY pass. No source edited, nothing built.**

## Verdict in one line

The game does **not** run the selector that the 2026-11-10 derivation analysed.
`update2.rpf` carries **two** parallel script archives: `script.rpf` (a
**debug** compile — the analysed file) and `script_rel.rpf` (the
**release / `-final`** compile — the one that loads). The release selector's
`g_sSelectorUI` base is **23011**, the replay-feed flag is at field offset
**134**, and the true script-global index of
`bReplayFeedDisabledThisFrame` in the running build is:

# **23145**  (= 23011 + 134)

LSPDNX has been writing **23412** — in the release layout that is offset 401
from the same struct base: an unrelated cell the gate never reads and the
selector never clears. That single fact explains every probe result
(§4). The neighbouring feed cell `bFeedAddedForRecording` is likewise
**23146** (= 23011 + 135), not 23413.

---

## 1. The analysed file (step 1 — provenance re-verified)

Per `~/workspace/siren-audio/SELECTOR-GLOBAL-INDEX-2026-11-10.md` §1, and
re-verified byte-for-byte in this pass:

| Item | Value |
|---|---|
| On-disk file | `selector.nsc` (game file) |
| Size | 901,136 B |
| SHA-256 | `562a2156ea8b6ca36b258aa502d0dd3357d92039a2967caab3b293fe28941405` |
| Chain | full-game zip → `romfs/update/update2.rpf` (the a copy of update2.rpf, 729,283,584 B, SHA-256 `0588073059bb44295168a0d7cb5f86ab55bac8b74d0e28b24265b156d4ba03b2`) → nested `switch/levels/gta5/script/script.rpf` @ outer offset `0x7421C00` (381,898,240 B, SHA-256 `8437e24ed33147933a41b8b1372ccdbaf4d7984f87ea015900beb61bea951adc` — identical to the local copy `script.rpf` (local copy)) → resource entry `selector.nsc` |
| Header (payload) | CODE_LENGTH 651,928 · STATICS 432 · NATIVES 600 · GlobalsCount (+0x28) = 0 |
| Build flavour | **DEBUG**: native table contains `ADD_WIDGET_BOOL` / `START_WIDGET_GROUP` / `ADD_WIDGET_FLOAT_SLIDER`; ENTER instructions carry inline function names; debug `PRINTLN` strings present (e.g. `IS_REPLAY_RECORDING_UI_SAFE_TO_USE - FALSE: Disabled this frame`) |

## 2. The game's actual script set (step 2 — from the full-game zip)

Source: `~/workspace/user/files/drive-pull-2026-10-30/NSP GTA5 Switch Port - Full Game (build-9b485eb8).zip`.
Extracted selectively to `~/workspace/loaded-selector-scratch/`.

- `romfs/update/update2.rpf`: 731,163,136 B, SHA-256
  `6bfb0eecf98c1f3b064aef91e964cb047336127340b858fe562759512e1e6405` — the
  **only** archive in the pull carrying a story-mode script set.
- `romfs/update/update.rpf`: 932,314,112 B, SHA-256
  `bd0a92f36df3343d6a21233c8bd5c640e18640bdc8495982ee67f980f9b1617a` —
  checked: **no** script archive inside (only
  `common/data/scriptmetadata.meta`, `switch/textures/script_txds.rpf`, etc.).
- `romfs/common.rpf`: no scripts.
- Inside zip `update2.rpf` there are **two** nested script archives, both
  1,027 entries, both containing a `selector.nsc`:

| Nested archive (path inside update2.rpf) | Outer offset | Size | SHA-256 (archive slice) | `selector.nsc` stored | `selector.nsc` extracted | SHA-256 (extracted) |
|---|---|---|---|---|---|---|
| `switch/levels/gta5/script/script.rpf` | `0x14FFBA00` | 378,782,208 B | `61fdf5235640b5a76b6695710b99a68139b857c94184538741457dfeed2258c0` | 316,283 B | 901,136 B | `562a2156ea8b6ca36b258aa502d0dd3357d92039a2967caab3b293fe28941405` |
| `switch/levels/gta5/script/script_rel.rpf` | `0x7A38200` | 223,897,600 B | `4d0307d162ae1bd42d5ccaac5e6215d26a036cc81e93dad3ab53b2010360be21` | 217,281 B | **565,264 B** | **`7d924038f53f2bd6f85113282396e1a1a1f43fa6e8842f1d7db79710dac33ee9`** |

**Diff verdict: the two selectors are DIFFERENT binaries.** The
`script.rpf` selector is byte-identical to the analysed file (same SHA-256
in both the zip and the deliver copy). The `script_rel.rpf` selector is a
different, smaller build of the same script — and it is also byte-identical
between the stock zip and his modded deliver `update2.rpf` (extracted
SHA-256 `7d924038…` in both), so the modding layer never touched it.

Release selector header (payload): CODE_LENGTH **504,736** · STATICS
**250** · NATIVES **550** · GlobalsCount (+0x28) = **0** (so the probe's
`gcount=0` reading is consistent with this binary too). Build flavour
**RELEASE (`-final`)**: 541/550 native slots decode against the SHVNX SDK
name table and the debug-only widget natives are **absent**; ENTER
instructions carry **no** function names (name length 0); no debug
`PRINTLN` strings. Corroborating detail: in `script_rel.rpf`,
`selector_example.nsc` is a 139 B stub, vs 290,864 B in `script.rpf`.

## 3. Re-derivation from the release binary (step 3 — same bytecode-walk method as 2026-11-10)

All offsets are payload code offsets in the release `selector.nsc`
(`~/workspace/loaded-selector-scratch/selector_zip_script_rel.nsc`),
walked with the same `walk.py` / native-table derotation as the original
derivation. The shared access form is `52 E3 59 41/42 xx` — `pGlobal2`
with immLE `0x59E3` = **23011** (`g_sSelectorUI`), then Get/SetStruct1.

### (a) READ — the gate, `IS_REPLAY_RECORDING_UI_SAFE_TO_USE()` (selector.sc:854)

ENTER at code **11431** (name stripped). Chain head at **11436**:

```
52 E3 59    pGlobal2 23011          ; g_sSelectorUI
41 86       GetStruct1 134          ; .bReplayFeedDisabledThisFrame   <- THE FLAG
2A 06 56…   dup / iNot / JumpFalse  ; OR-chain accumulation
```

followed by the source-ordered native chain, term for term as in
selector.sc:854–886 (release slots): PLAYER_PED_ID 273 @11446 ·
IS_PED_INJURED 456 @11450 · PLAYER_ID 521 @11460 · IS_PLAYER_CONTROL_ON
407 @11464 · IS_PLAYER_SWITCH_IN_PROGRESS 482 @11475 · IS_CUTSCENE_PLAYING
156 @11508 · PLAYER_ID 521 @11528 · IS_PLAYER_READY_FOR_CUTSCENE 334
@11532 · GET_NUMBER_OF_THREADS_RUNNING_THE_SCRIPT_WITH_THIS_HASH 401
@11546 · PLAYER_ID 521 @11559 · IS_PLAYER_BEING_ARRESTED 448 @11564 ·
IS_PAUSE_MENU_ACTIVE 528 @11666 · IS_SYSTEM_UI_BEING_DISPLAYED 199
@11676 · (401, 401) @11691/@11708 · IS_REPLAY_INITIALIZED 177 @11749 ·
IS_REPLAY_AVAILABLE 36 @11760 · … — the same fingerprint the 2026-11-10
memo used at debug code 18457, where the load was `52 98 5A 41 DC`
(23192 + 220).

### (b) CLEAR — the per-frame clear (selector.sc:705–706)

- Code **1844**: `52 E3 59 41 86` (load flag) → code **1849** StaticSet
  (op `0x3C`, static 210 = `bReplayFeedDisabledLastFrame`; debug build:
  static 379).
- Code **1851**: `71` (push 0) → code **1852**: `52 E3 59 42 86`
  (store flag = FALSE).
- This is the **only store** to (23011, 134) in the binary (raw-pattern
  search: 1 hit). Loads total **3**: @1834 (the main-loop neighbourhood
  read, cf. debug @6033), @1844 (clear copy), @11436 (gate). The debug
  build's 4th load (@18836, the `#IF IS_DEBUG_BUILD` ELIF chain) is
  absent — exactly as a `-final` build requires.

### (c) NEIGHBOUR — `bFeedAddedForRecording` at (23011, **135**) = **23146**

- Loads: code **9160**, code **11092**.
- Stores: code **9448**, code **11176** (`71 52 E3 59 42 87` = push 0 →
  store, in the cleanup function, ENTER @11087 — cf. debug
  `CLEANUP_REPLAY_RECORD_FEED`).
- The next field sits exactly at flag+1, as in the source struct — the
  offset frame is confirmed, not just one lucky value. (Debug
  equivalents: loads 14147/17889, stores 14530/17989 at (23192, 221).)

### (d) The post path the gate guards

In the release binary, the feed-post block sits between the feed load
@9160 and the feed store @9448: `BEGIN_TEXT_COMMAND_THEFEED_POST`
(native slot 538) at code **9235, 9271, 9299, 9336, 9364, 9395, 9423**
(the `UPDATE_REPLAY_RECORDING_FEED_REQUEST` item posts; two further
slot-538 calls @11205/@11265 sit in the cleanup function). The pair's
label keys are in the release string table (payload offsets
508521–508888): `REC_FEED_WAR`, `REC_FEED_0`…`REC_FEED_7`,
`~INPUT_REPLAY_START_STOP_RECORDING~`, `~INPUT_SAVE_REPLAY_CLIP~`,
`~INPUT_REPLAY_START_STOP_RECORDING_SECONDARY~`. Source correspondence:
selector.sc — `bAllowReplayRecording = IS_REPLAY_RECORDING_UI_SAFE_TO_USE()`
feeding `UPDATE_REPLAY_RECORDING_FEED_REQUEST(bDisplayReplayFeedIcons)`
in `MAINTAIN_SELECTOR_UI`, with the gate's first OR-term being the flag
itself (selector.sc:854). Base 23011 is used by 456 `pGlobal2` sites in
this binary (debug: 546 for base 23192) — it is selector's principal
state struct in both builds.

**Note on the 2026-11-10 memo's §6 caveat:** it recorded that a
calibration probe compiled from the extracted headers with `-final`
puts this field at base 23011 + offset 134 (= 23145) and warned not to
use that number, on the assumption the debug binary was the shipped
one. The probe's `-final` layout **is** the release binary's layout,
byte for byte at every site above. The arithmetic was right; the
assumption about which archive loads was wrong.

## 4. Why the hardware probe (build 68a91241) read exactly as it did

- **Cell 23412 held 1 through both read routes, never cleared:** in the
  release layout 23412 = 23011 + 401 — not the flag, not the feed cell.
  The running selector's only store to its flag is at (23011, 134); it
  never touches 23412, so nothing ever cleared LSPDNX's write between
  samples. (Had the *debug* selector been running, its per-frame clear
  — debug code 6072, storing to (23192, 220) = 23412 — would have
  zeroed that cell every frame.)
- **Cell 23413 never moved during the holds:** the release feed cell is
  23146. 23413 is the *debug* build's feed cell; the running selector
  has no site addressing it.
- **Selector registered, gcount=0, one global space, bank-0 size
  152277:** all still true and consistent — the release header's
  GlobalsCount is also 0, and 23145 < 152277, so `getGlobalPtr(23145)`
  is in-bounds in the same bank the probe measured.

## 5. Which copy wins (step 5 — precedence)

Both archives live in the **same** `update2.rpf`; there is no second
update RPF overriding either. The engine does not load both script sets
— it mounts one release script container: the game binary's only
script-container reference is the string `script_release.rpf`
(`main` file offset 0x1940930; VA 0x7102a32c97, `game_nx` strings.txt
:627), described in `~/workspace/game_nx/README.md` as the script
container "loaded from `rom:/update`". The on-disk archive that
matches that role is `script_rel.rpf`:

1. **Every working custom-script injection in this project went into
   `script_rel.rpf` only** — `~/workspace/game_nx/build_oai_rpf.py`
   rebuilds the nested archive at the `script_rel` offset, and his
   deliver `update2.rpf`'s `script_rel.rpf` differs from stock exactly
   there: +`oai.nsc`, +`ragemenu.nsc` (both `bin`), and
   `achievement_controller.nsc` (the loader) and `shop_controller.nsc`
   converted `res`→`bin` custom versions — 1,029 entries vs stock
   1,027. Its `script.rpf` selector is untouched/stock. Those injected
   scripts demonstrably ran on hardware (MG menu / OAI / the SanScript
   LSPDNX era), which is only possible if the engine loads the
   `script_rel` set.
2. **Release characteristics:** the `script_rel` set is the `-final`
   compile (debug names, widget natives and debug strings stripped;
   example script stubbed) — the retail set a game ships running; the
   `script.rpf` set is the debug companion archive.
3. **Hardware consistency (§4):** the probe's untouched 23412/23413
   cells are inexplicable if the debug selector were executing, and
   fully explained by the release selector.

Census (step 4's check, run anyway for completeness): all 1,026
resource entries of **each** zip script archive were extracted (0
errors); the strings `REC_FEED_` / `INPUT_REPLAY_START_STOP_RECORDING`
occur in **`selector.nsc` only**, in both sets. There is no alternate
poster program in the loaded set — the poster is the release selector,
gated as derived in §3.

## 6. Build instruction (the fix)

In LSPDNX's recording-prompt suppression (`ReplayPromptSuppress` in
`src/dls_mem.cpp`), change the per-frame write target from script-global
**23412 to 23145** — `g_sSelectorUI.bReplayFeedDisabledThisFrame` as
compiled into the release `selector.nsc` the game actually loads from
`update2.rpf` → `switch/levels/gta5/script/script_rel.rpf` (base 23011 +
field offset 134, gate load at code 11436, per-frame clear store at
code 1852) — keeping the write itself exactly as-is (`(uint64_t)1` via
`getGlobalPtr` every frame while the mod is loaded and the player is
live, no context gating added); if the selector probe is retained in
the same build, repoint its witness/feed cell from 23413 to **23146**
(`bFeedAddedForRecording`, release loads @9160/@11092, stores
@9448/@11176) so the next hardware log can confirm the running
selector's own clear and feed lifecycle move the sampled cells; no
other suppression code changes.

---

## Working files

All under `~/workspace/loaded-selector-scratch/` (read-only evidence,
nothing in the game trees was modified):

- `zip_update2.rpf`, `zip_update.rpf`, `zip_common.rpf` — selective
  extracts from the full-game zip, with `*-list.txt` TOC listings.
- `selector_zip_script.nsc` / `selector_deliver_script.nsc` — the
  analysed debug selector (901,136 B, `562a2156…`).
- `selector_zip_script_rel.nsc` / `selector_deliver_script_rel.nsc` —
  the release selector (565,264 B, `7d924038…`).
- `work/` — `analyze_rel.py` (native-table decode), `findchain_rel*.py`
  (gate fingerprint), `verify_rel.py` (flag/feed pattern census, both
  binaries), `dump_region.py`, `feedposts_rel.py`, `census_recfeed.py`
  (whole-set REC_FEED census).
