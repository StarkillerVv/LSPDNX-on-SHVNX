# SirenEditor SE-F03 — consolidated run for candidate 78d7569f

**Build to boot:** `78d7569fffa4e37d456e01ad47628573334b8aa7c4b70763970b02f034cfc576`
- File: `~/workspace/sireneditor/build/sireneditor.nro` — verified 2026-11-13, 307,200 B
- Size note: NINE builds now share the 307,200 B size (`d044e15b` probe, `16d53b18`, `df079ce5`, `f4ba2bd0`, `20d7d704`, `7045a5bc`, `8caf4f89`, `e4f2e596`, and this one); `52271dae` remains the only build at 311,296 B. SHA-256 only, never size.
- Suite: 1449 CHECK PASS (builder-verified at the `78d7569f` delivery)
- This candidate stacks, in order: Stage 0 removal (`16d53b18`) → per-light colour slider (`eaec148d`) → Breathe on-foot forcer hold (`b03e2fdd` lineage) → brightness 0–10 + flash scope + steady-float removal (`df079ce5`) → Has-siren-on / yield live fix (`f4ba2bd0`) → footer gap (`20d7d704`) → direction × steady fix (`7045a5bc`) → bridge client: Save to LSPDNX (`8caf4f89`) → bridge amendment 1: overwrite ask + backup, protocol v1.1 (`52271dae`) → pullover retired from the format (`e4f2e596`: Stage page at 8 rows, `pullover=` legacy-accepted and ignored, never emitted — your saved configs carry it and load unchanged in every other field) → yield retired (`78d7569f`: Stage page at 7 rows, the Has siren on row gone, `yield=` legacy-accepted and ignored, never emitted, and the editor never writes the act-as-if flag — your saved configs carry `yield="0"` and load unchanged in every other field).
- Base script: `~/workspace/sireneditor/README.md` Hardware test script (v1.0), steps 1–10. This sheet adds only the post-GO legs that README predates. Do not run SE-F03 on any earlier hash — Audit #3 GO (`cc177463`) does not cover any of these.

## A. Base README run (all 10 steps, unchanged)

Boot / menu on Config, Setting 13 header / page flips + row help / panel height / load flow with a copied Livelights-era config renamed `SirenEditor-police.xml` / edit + Mute + Breathe toggle / stages + Stock-stage desync trip (Steady + Brightness 1.50 → Stock → back, all restore) / colour / save-as-new + reload readback / close warning.
Closing evidence still required: a session with non-zero applies / exports / loads counters — a browse-only session (the 2026-10-31 first log) does not close SE-F03.

## B. Stage 0 removal legs (from `16d53b18`)

1. Stage row cycles 1..count only — no 0 anywhere in menu, header, or cycle.
2. Menu opens on Stage 1; every load also lands on Stage 1; opening the menu performs no stage-applying write.
3. Load a file that carries a Stage 0 mode: that mode is dropped whole (never carried), and the load summary names it. Other stages load exactly as before. Legacy Stage 3 stock reservation unchanged.

## C. Breathe forcer hold leg (from `b03e2fdd`)

With Breathe Off on the applied stage, step out of the car: lights stay identical on foot (full lights parity), log shows `force: hold buf=…`. Driverless siren *tone* being silenced by the game in SP is a known game-side limit — not a failure.

## D. Malformed-XML leg

Load the malformed `SirenEditor-police.xml` fixture: correct outcome is refusal with a reason, loaded/working config untouched.

## E. Brightness 0–10 legs (new in `df079ce5`)

1. Slider range 0.00–10.00. Steps: 0.10 below 1.00, 0.05 from 1.00 to 2.00, 0.50 above 2.00 to 10.00.
2. Save → reload survival: set, save, reload — values 0 / 1.00 / 2.00 / 2.50 / 10.00 all survive (parser gate is now 0..1000 hundredths; 1001 reads as absent).
3. At 0.00: lamps go black but corona stays stock — 0 is **not** fully dark. That is the expected result, not a bug.
4. At 10.00: on a 50.0-base record the corona composes to 500.0 (the Steadybar v12 hardware-proved value). Editor preview shows the full range; LSPDNX in-game above 1.00 still waits on Phase 4 corona compose — do not fail this build for that.

## F. Flash preset scope leg (new in `df079ce5`)

Flash preset “This light: Off/On” changes **only** the selected light. “All lights” still sweeps the whole stage. (Before this build the scope flag was in the data but never read — every preset swept.)

## G. Steady float removal leg (new in `df079ce5`)

Steady page has no steady-float row; a re-save emits no `steadyf=`. An old file carrying `steadyf="2"` loads clean and behaves identically after re-save (every real config on disk carries the default 2; LSPDNX reads the value flat, default 2.0).

## H. Yield retirement leg (the `f4ba2bd0` live leg — RETIRED in `78d7569f`)

The live yield leg this section used to grade is REMOVED (his order, 2026-11-13 — it settles the editor-behaviour question this sheet left pending: the row is deleted, not reworded). The mechanism was already hardware-falsified and source-proven impossible: traffic's MakeWayForCarWithSiren fires on `GetIsSirenOn() || bActAsIfHasSirenOn` (TaskCar.cpp:3004-3012) — the act-as-if flag is additive-only and cannot cancel a real siren. What this leg proves now:
1. The Stage page has **7 rows** — no Has siren on row anywhere (Stage count, Stage, Stage type, Mute sound, Breathe, BPM, Brightness).
2. The session log carries **no** `siren yield state:` lines, in any state.
3. A config saved by this build carries **no** `yield=`; your existing saved configs (which carry `yield="0"` on Stage 1) load unchanged in every other field, and their re-save drops the attribute.
Traffic behaviour was never a pass criterion for this leg and is not one now. LSPDNX removes its §3.4 yield consumer in its own build (falls back to the plain siren state) — untouched here.

## I. Direction × steady leg (new in `7045a5bc` — the user's 2026-11-07 Stanier report)

On a Stanier (setting 13), Stage 1:
1. Put lights 1–6 in the steady set (Steady master On) and set **Direction = Back** on each of lights 1–6.
2. View the car from behind: **all six lightbar lamps burn full** — light 2 included (on `20d7d704` and earlier it stayed dark from every side: its frozen angle summed to the corona curve's exact zero).
3. Light 6 is **no longer dimmer** than lights 1/3/4/5 from behind (it was ≈0.20 vs ≈0.50).
4. Spot-check the reverse: light 2's Direction back to Stock (still steady) — full brightness, as before; and light 2 out of the steady set with Direction still Back — flashes rearward.

## J. Footer gap leg (from `20d7d704` — visual)

On any page, the keybind footer line sits with clear space below the row-help text — at one-line help and at wrapped (2–3 line) help alike; the panel still ends above the 0.70 cap.

## K. Bridge leg — Save to LSPDNX (new in `8caf4f89`; rows 6–8 new in `52271dae`, protocol v1.1 — those rows need the LSPDNX amendment-1 build `bf13c0c6` loaded alongside; rows 1–5 run against `11665626` or `bf13c0c6`)

The live cross-NRO call is provable only here — the host suite grades the flow's decision logic against a fake bridge and claims nothing about the real one.

1. **Provider alone first:** boot with LSPDNX `11665626` (no editor run needed) — its selftest.txt shows `BRIDGE sireneditor v1 OK`.
2. **Absent:** boot the editor WITHOUT the LSPDNX bridge build (editor alone, or a pre-bridge LSPDNX). Config page → **Save to LSPDNX**: the feed reads `SirenEditor: LSPDNX not loaded - nothing saved`, and nothing is written anywhere (no new files in `settings/SirenEditor/`, none in `settings/lspdnx/`).
3. **Setting 13 save:** with LSPDNX `11665626` loaded, load or author the Stanier (setting 13) config in the editor and press **Save to LSPDNX**: the feed reads `SirenEditor: Saved to LSPDNX - 2 files written`. On the card, `settings/lspdnx/dls-police.xml` and `settings/lspdnx/dls-sheriff.xml` exist and their bytes equal the editor's own export of that config; LSPDNX's stations.txt carries `bridge save saved setting=13 files=2`; the editor session log shows `saveto=` incremented and a `bridge save: setting=13 files=2` line. The Stanier and the sheriff then run the saved config through LSPDNX's normal override path.
4. **Setting 1 save:** same flow on a setting-1 config → `Saved to LSPDNX - 5 files written` (police2, police4, sheriff2, pranger, riot).
5. **Refusals in plain words:** a config over LSPDNX's 60 KiB cap (if one can be put together) → `SirenEditor: LSPDNX refused the save - config too large`, with the matching `bridge save refused (…)` line in stations.txt and `savetofail=` incremented in the editor log.
6. **Overwrite ask (amendment 1):** with `settings/lspdnx/dls-police.xml` already on the card and LSPDNX `bf13c0c6` loaded, press **Save to LSPDNX** on the setting-13 config: the feed reads `SirenEditor: LSPDNX already has a config for this setting - nothing was written; press Save to LSPDNX again to overwrite`, and NOTHING is written — the existing `dls-police.xml` bytes are untouched and no `.bak` appears; stations.txt carries `bridge save refused (exists - confirmation needed) setting=13`; the editor log's `saveto=`/`savetofail=` do not move for the ask.
7. **Confirm:** press **Save to LSPDNX** again (same setting, same config, menu still open): the new config is written AND `dls-police.xml.bak` holds the previous file's content byte-for-byte; the feed reads `SirenEditor: Saved to LSPDNX - 2 files written (overwrote the old config - backup kept)`; `saveto=` moves by exactly one for the whole ask + confirm episode.
8. **Decline:** repeat row 6's setup, get the ask, then do NOT press again — instead change the setting or close the menu. The folder stays completely untouched (no new file, no `.bak`), and a later press on any setting starts from the ask again, never from a silent overwrite.

## Pass criteria

SE-F03 passes on `78d7569f` only when A–K all pass in one build identity, with the log + session counters returned. Passing on any earlier hash does not count.
