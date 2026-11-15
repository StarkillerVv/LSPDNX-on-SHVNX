# Phone draw leak + recording-pair always-on — report (2026-11-14)

Base: `019a2242676a04fb79205d6dff628e08d8d1cf48dd408bf92643b03ada4e1798`
(reproduced byte-for-byte from the untouched tree before any edit).
Candidate: **`f43b0edd981b0ce5a06e0093e9355f4273a28fe3322f343599f703d354647cc2`**
(1,122,304 B, ModuleId `a678416a1cf90278b27e2b60c8f118381981063d`, badge v0.9.4).
Manifest diff vs the 019a2242 source ZIP: exactly 3 files —
`src/core.cpp`, `src/dls_mem.cpp`, `src/dls_mem.h`.

> ⚠ **SIZE COLLISION:** 1,122,304 B was unique to 019a2242 among all prior
> delivered NROs; it is now a **two-way collision** (019a2242 vs f43b0edd).
> Verify by SHA-256 before copying to SD.

---

## PART 1 — LSPDNX draws rendering inside the phone screen

His report (2026-11-14, two photos): since the move to ScriptHookV-NX,
whenever the phone opens while an LSPDNX screen is displayed, the LSPDNX
drawn UI renders INSIDE the phone's screen (photo 1: the Welcome screen
squished over the phone's active-call UI, "Downtown Cab Co" call in
progress; photo 2: the phone's Contacts after). "All of our menu does
this." His correction to the first fix shape: **"i still want the menu
to show.. just not inside the phone.."** — hiding is not acceptable.
His key comparative evidence: **"It wasnt doing this when we were on
SanScript .. and mg menu doesnt neither."**

### The capture mechanism — CONVICTED (redirect, not duplication)

Every script GFX draw item (rect, sprite, text) is stamped at creation
with the ambient static `CScriptHud::scriptTextRenderID`, and each
render pass draws only the items stamped with its own target id:

- `intro_script_rectangle::SetCommonValues` stamps
  `m_RenderID = CScriptHud::scriptTextRenderID` (game
  `script/script_hud.cpp:777`); text lines are stamped the same way
  (`script/script_text_construction.cpp:475`).
- Draw filter: `if (CurrentRenderID == m_RenderID)` in
  `intro_script_rectangle::Draw` (`script_hud.cpp:2058`) and the text
  counterpart (`script_hud.cpp:481`).
- The passes: the main-screen passes call
  `CScriptHud::DrawScriptGraphics(CRenderTargetMgr::RTI_MainScreen, …)`
  (`renderer/RenderPhases/RenderPhaseStd.cpp:558, 668, 750`); the
  phone-screen pass calls it with `RTI_PhoneScreen`
  (`RenderPhaseStd.cpp:1144`) — `DrawScriptGraphics` even special-cases
  the phone target (`script_hud.cpp:3493`).

Each item carries exactly ONE render id, so the three candidate shapes
discriminate cleanly: **(a) duplication is impossible** (an item cannot
be stamped with two targets), **(c) camera view is ruled out** by his
photo (2D composite over the phone's own call UI), and **(b) REDIRECT
is the mechanism**: while the phone is up, plugin items are stamped
`RTI_PhoneScreen`, so the main passes skip them and the phone pass
draws them into the phone's render target, squished to its aspect —
exactly the photo.

### Why scripts don't leak and the plugin does — the seam

`CScriptHud::BeforeThreadUpdate()` — *"Called before every script
thread is updated. Used to reset certain parameters"* — resets
`scriptTextRenderID = CRenderTargetMgr::RTI_MainScreen`
(`script_hud.cpp:1989-1991`). A real script therefore always starts
its tick on the main-screen target; a script that draws into the phone
(the cellphone frontend) sets the phone id explicitly for its own
items, and the NEXT script thread's `BeforeThreadUpdate` resets it
before that thread draws. The SanScript LSPDNX and Bap's MG menu are
real script threads — bracketed, immune.

The SHVNX plugin is NOT a script thread update. The host hooks the VM
tick (`source/script/scr_thread.cpp`: `sh_vm_tick` runs the original
interpreter tick, THEN calls `ScriptManager::OnTick(thread)`), and
`OnTick` dispatches plugin fibers under a context borrowed from the
host script (`source/script/script_manager.cpp`, `GameContext`) —
**after** the host script's tick has returned, outside the
Before/AfterThreadUpdate bracket. No reset runs for the plugin. Its
draws inherit whatever id the ambient global holds at dispatch time;
while the phone is displayed, the phone UI flow leaves
`RTI_PhoneScreen` in the global, so every plugin item of that frame is
phone-stamped. With the phone down, nothing sets the phone id and the
stamps stay on the main screen — matching the leak appearing only
while the phone is open.

### The fix — replicate BeforeThreadUpdate for the plugin

One reset at the draw root, first act of every `Run()` loop iteration,
before any tick that can draw (`src/core.cpp`, `ScriptGfxRenderIdTick`):

```cpp
HUD::SET_TEXT_RENDER_ID(HUD::GET_DEFAULT_SCRIPT_RENDERTARGET_RENDER_ID());
```

Both natives verified three ways:

| Native | Game source | dev_ng | SDK |
|---|---|---|---|
| `SET_TEXT_RENDER_ID` `0xcf0e3bb302eac0ea` | `CommandSetTextRenderId`, `script/commands_hud.cpp:2106`, registered SECURE `:8165` — sets `CScriptHud::scriptTextRenderID` + `UseRenderTarget` | `script_headers/commands_hud.sch:4284` | `include/natives.h:6465`, same hash |
| `GET_DEFAULT_SCRIPT_RENDERTARGET_RENDER_ID` `0x56555a9ed8b80dfd` | `CommandGetDefaultScriptRenderTargetRenderId`, `commands_hud.cpp:2114` — `return CRenderTargetMgr::RTI_MainScreen;`, registered `:8166` | `commands_hud.sch:4289` | `natives.h:6468`, same hash |

Probe-gated with `nativeIsAvailable` (tree idiom): a miss leaves the
pin inert. The default id is read from the game every frame — no
hardcoded enum value. One stations line, once per session, via the
durable event ring: `gfx render id: main-screen pin live` (or the
inert variant). Later scripts in the frame cannot be harmed by the
reset: each either relies on its own `BeforeThreadUpdate` (same value)
or sets its target explicitly before drawing into it — that is the
mechanism's own contract.

Nothing is hidden: menu/session state is untouched, draws simply carry
the main-screen stamp again, so every surface stays visible in its
normal place with the phone open, and nothing of ours enters the phone
target. The Welcome screen's 30 s life is unaffected — there is no
lifetime interaction to name, because no surface is ever suppressed.

### Drawn-surface census (coverage by construction)

LSPDNX registers **no** host render/present callbacks and **no**
additional script threads (grep: zero hits) — every draw is issued
from the single `Run()` fiber, inside the loop iteration, after the
pin. Coverage is therefore total for every stamped surface:

| Surface | Draw path | Leaks? | Covered |
|---|---|---|---|
| Menu shell (all pages) | GRAPHICS/HUD natives in
...[truncated 7375 chars]