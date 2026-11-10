# Button Icons Report (2026-11-08)

**Candidate:** `57e7d6ed0e13bd2ae8f026de5ba8650f2dfafd5ea8d4061c2c66a88f21501b7a`
**Size:** 1,077,248 B — a new size, **not** one of the 1,073,152 B club (`8d7fbad5`, `e6ec169a`, `0c392834`, `57c954c3`, `bc202227`, `aea1ac1a`). Verify the hash anyway before copying to the SD card.
**ModuleId:** `437dc2dfaeed6fe171209269f402153a1c373e52`
**Baseline:** `aea1ac1a` (tree verified byte-identical to `lspdnx-src-aea1ac1a.zip` before editing; the breathe `==` fix, `DlsOffModeSirenOff`, the ALPR ticker guard, and the siren engage/disengage writes all confirmed present and untouched).
**Changed files vs baseline:** `src/btnicons.cpp` + `src/btnicons.h` (new), `src/core.cpp`, `src/menu.cpp`, and the two build lists (`build.sh`, `build-inc.py` — the new translation unit registered in both, identically).

## What this is, in plain words

His order (2026-11-08): real Switch button assets on the welcome page and the top-left helptexts, and LB/RB at the top of the menu. The art is the White set he picked (Zacksly's Switch Button Icons, CC BY 3.0), renamed flat — `a.png`, `b.png`, `dpad_up.png`, … — and dropped into `switch/gtav-scripthook/assets/lspdnx/` on the SD card. Nothing is embedded in the NRO.

The wiring uses ScriptHookV-NX v1.4.1's texture extension, which the plugin was already linked against (the SDK's `plugin_api.cpp` carries the bind shim and the `createTexture` / `drawTexture` wrappers — no new linkage was needed). On the first tick with a live player, the new unit (`src/btnicons.cpp`) makes the one load attempt: it checks the runtime's custom-textures capability bit, then loads the 14 PNGs by name. **The gate is all-or-nothing:** capability missing, or even one file missing, and the mod runs the whole session in text mode — every surface renders exactly as it did before this build. The probe was skipped at his order (the VI HUD already taught him textures work on this port); this build's screenshot is the test.

Each surface owns a `drawTexture` instance range (welcome 0–23, corner hint 24–31, menu 32–39; the runtime caps at 64) and resets it at the start of its own draw pass, since the three surfaces draw at different points in the frame.

## The three surfaces

1. **Welcome controls table** (`src/core.cpp`): each row's bind — "LB + D-pad Up" and friends — draws as a glyph sequence starting at the bind column (now one shared constant, `kWelcomeBindX`, used by both the item builder and the icon pass), glyphs 0.034 high, vertically centred on the row's text line. The label and note texts are unchanged. The bind *text items stay in the panel's draw list verbatim* — the boot self-test censuses them there — so the swap happens at draw time: with icons ready, a bind whose string parses fully into icons is skipped as text and drawn as glyphs; a bind that doesn't parse keeps its text even in icon mode.
2. **Corner hint** (`src/menu.cpp`): the top-left helptexts. The recorded line is split into segments — every mapped `~INPUT_*~` token becomes a glyph (0.028, inside the existing bar, which widens to fit), everything else stays a verbatim text run drawn exactly as today. The shapes the callers actually post both ride this pass: the single leading token ("~INPUT_FRONTEND_RIGHT~ Speak with driver", "… Detain vehicle", "… Duty", the custody prompts, the callout prompt) and the placement line's two-action form ("~INPUT_FRONTEND_ACCEPT~ Place   ~INPUT_FRONTEND_CANCEL~ Back   LB/RB Rotate" → [A] Place [B] Back LB/RB Rotate). Any *unmapped* INPUT token anywhere in the line, or more than 3 glyphs, sends the **whole** line back to today's text expansion — never a half-icon line.
3. **Menu header** (`src/menu.cpp`): the tab strip's end slots — the menu's existing LB/RB positions at the top of the panel — carry the real L and R glyphs instead of the "LB"/"RB" letter chips, sized 0.026 to the existing 0.026 slot so the strip's layout is untouched. (Placement note: the glyphs could not go in the blue title band itself — the title text is left-aligned and fit-scaled across the band's full width, so corner glyphs there would sit on the title. The strip slots are where LB/RB already live.) Single-page menus without a strip are unchanged, as today.

## The token → icon map (as implemented)

| Token | Icon |
|---|---|
| `INPUT_FRONTEND_ACCEPT` | A |
| `INPUT_FRONTEND_CANCEL` | B |
| `INPUT_FRONTEND_X` | X |
| `INPUT_FRONTEND_Y` | Y |
| `INPUT_FRONTEND_LB`, `INPUT_FRONTEND_LEFT_SHOULDER` | L |
| `INPUT_FRONTEND_RB`, `INPUT_FRONTEND_RIGHT_SHOULDER` | R |
| `INPUT_FRONTEND_UP` | D-pad Up |
| `INPUT_FRONTEND_DOWN` | D-pad Down |
| `INPUT_FRONTEND_LEFT` | D-pad Left |
| `INPUT_FRONTEND_RIGHT` | D-pad Right |

The welcome bind parser maps the table's own words: `LB` `RB` `ZL` `ZR` `A` `B` `X` `Y`, and `D-pad` + `Up`/`Down`/`Left`/`Right`; `+` is spacing only.

## Gates

- Incremental (`./build-inc.sh`, recipe change → full rebuild, 19 units incl. the new `btnicons.cpp`) + clean `./build.sh` **byte-identical** (`cmp` direct), both `57e7d6ed…`. Fingerprint **5/5** + signature **PASS** + post-checks **PASS** on both runs.
- Manifest vs `aea1ac1a`: new `src/btnicons.cpp` + `src/btnicons.h`; changed `src/core.cpp`, `src/menu.cpp`, `build.sh`, `build-inc.py` (the unit lists). Nothing else.
- Census **112 unchanged** (9 + 10 + 93): `selftest.cpp` untouched, and the welcome panel's item census is untouched by construction — the builder still emits every item including the bind texts; icons are a draw-time layer.
- Host suite re-run: **128 passed, 0 failed** — honest scope note: the host suite covers the pure DLS functions, not the icon path; this feature's proof is the hardware check below. Tests NRO `82d2bda5…` preserved (`.campaign` keep file, untouched). `TASK_ARREST_PED` **0** in source and binary. All 14 PNG filenames verified present in the built NRO, and the extension wrappers (`createTexture`, `drawTexture`, `getScriptHookCapabilities`) verified in the linked ELF.

## Spotted, not changed (his call)

The welcome table's "Siren stages" row still carries the note **"(cycle 0-3)"** — stale since the Phase 4 scheme (tap cycles the declared stages from OFF, hold turns off). Left verbatim in this build; say the word and it gets its own line in a later one.

## His checks, in simple words

Put the assets on the SD first (the `lspdnx` folder from the assets zip goes to `switch/gtav-scripthook/assets/lspdnx/` — the 14 renamed PNGs), verify the NRO hash starts `57e7d6ed`, manual load:

1. **Welcome page:** the controls table's right column is button pictures now — LB + D-pad glyphs for "Open menu", a D-pad glyph for "Siren stages", and so on. Labels and notes still text.
2. **Corner hint:** walk up to a duty point (or a driver's window) — the top-left bar starts with the D-pad Right picture, then the words.
3. **Menu:** open the menu — the strip at the top of the panel has the real L picture at its left end and R at its right end instead of the LB/RB letter chips.
4. **The control check:** rename or remove the `assets/lspdnx` folder, reboot — everything is text again, exactly like before, nothing breaks. (That is the fallback working, not a failure.)

**Alpha caveat, honestly:** Bap's own docs mark the extension's alpha blending as locally covered but not console-confirmed. These glyphs are white line art on transparency — if they render as solid white squares instead of button pictures, that's the extension's alpha path, and the screenshot decides. The mod stays fully usable either way (worst case: rename the folder and you're back to text), and the same screenshot tells us whether to fix the art (pre-composited glyphs) or the draw.
