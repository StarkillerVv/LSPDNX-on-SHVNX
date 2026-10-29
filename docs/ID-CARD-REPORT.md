# ID CARD — LSPDFR "STATE ISSUED IDENTIFICATION" in the ask-for-ID flow

Build report, 2026-10-29. StarkillerVv's order (main chat, 2026-10-29):
reproduce LSPDFR's identification card at the genuine ID presentation in
the existing STP ask-for-ID flow, built exactly to the LSPDFR 0.4.9
recipe. A presentation addition to an existing flow — no flow redesign,
no new branches, no new persona data.

## Candidate

- **NRO:** SHA-256 `b851d67513357abb9a14c0b2d57c2454a319bd76fca6c04d138e41c248ff5cbf`,
  **966,656 B** (+4,096 B over the baseline — one page-alignment page,
  the same growth class as the custody-booking candidate; no segment
  analysis was needed beyond noting it), ModuleId
  `d5aaaa6b05c641716209e2be3207259e9e1fe91d`.
- **Stacked on:** the dispatch-card candidate `04416291…` (962,560 B),
  verified as the tree's build output in both build dirs before editing.
- **Source ZIP:** `lspdnx-src-b851d675.zip`, SHA-256
  `b1fca73bf7a4eff2590b01815083816960b149c328d0425644c4f6cdaac7ba1c`,
  integrity-tested; both changed files verified byte-identical inside.
- **Files changed: exactly 2** (48-file src/ manifest before/after):
  `src/ped_menus.cpp` (the card + the hook) and `src/core.h` (one
  declaration line, see Data below). `CalloutPostCard` and the
  dispatch-card change are byte-for-byte as shipped. FEATURES.md, the
  weekend sheet, frozen `9a992f69` and all delivered artifacts untouched.

## The hook point

The ask-for-ID flow has ONE shared core: `StopRequestIdCore` in
`src/ped_menus.cpp`. Both menu surfaces call it:

- **Traffic Stop page (window form):** `StopRequestId()` → the core,
  gated on the walk-up context at the driver's window.
- **Stop The Ped page (ped form):** `PedMenuActivateRow` case 0 → the
  core, gated on the ped context.

Because the cores are shared, the card also reaches **contact-bound**
subjects (any approached ped/car), not only formal-stop drivers —
that is the shipped flow's own structure, not a new reach.

Inside the core, the genuine presentation is unambiguous — it is the
one path that performs the handover:

1. context fails → `Notify(refuseLine)`, return. **No card.**
2. `SubIdRequested()` already true → silent return (the state-aware
   "already have it" behaviour). **No card** — a repeat press never
   re-posts it.
3. persona missing / not ready → `Notify("Driver ID unavailable")`,
   return. **No card.**
4. otherwise: `SubIdRequested() = true`, `p->identified = 1`, the
   vehicle record rolls, and the reveal posts.

The flow has no refused-ID or fake-ID branch to preserve — refusal in
this flow is contextual (wrong place to stand) or persona-unavailable,
and both keep their existing outcomes untouched.

**Before / after at the moment:** before this build, the presentation
showed exactly one thing — the feed ticker line
`"<name> - licence <state>"` (plus `" - WANTED"` when applicable) via
`Notify`. After: that same line, unchanged, and the ID card posted at
the same press, immediately after it. Nothing was removed or reworded.

## The card as built

Posted by the new `StopPostIdCard` (ped_menus.cpp, beside the hook),
only from path 4 above:

```cpp
HUD::BEGIN_TEXT_COMMAND_THEFEED_POST("STRING");
HUD::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(line1.buf);  // "~b~" + name
HUD::ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(line2.buf);  // "~y~~n~" + gender
                                                           // + "~w~, Born: ~y~" + M/D/YYYY
HUD::END_TEXT_COMMAND_THEFEED_POST_MESSAGETEXT(
    "char_multiplayer", "char_multiplayer", true, 0,
    "STATE ISSUED IDENTIFICATION", name);
```

Side by side with the tree's reference call (`CalloutPostCard`,
callouts.cpp) — the SDK signature (natives.h:5679) is
`(sTXD, sImageName, bIsImportant, eIcon, sCharacterName, sSubtitle)`:

| arg | CalloutPostCard | ID card (recipe) |
|---|---|---|
| TxD | `"CHAR_CALL911"` | `"char_multiplayer"` |
| TxN | `"CHAR_CALL911"` | `"char_multiplayer"` |
| IsImportant | `false` | `true` (recipe: 1) |
| Icon | `4` | `0` |
| Title | `"DISPATCH"` | `"STATE ISSUED IDENTIFICATION"` |
| Subtitle | dept line | persona full name |
| Body | one component, embedded `\n`s | **two** components, LSPDFR's construction |

Every recipe value has a counterpart in the shipped signature — no
ender improvisation was needed, and the stop rule did not fire.

## Data — the persona's own fields, nothing added

- **Full name:** `StopDriverName(*p, …)` — the persona's `firstIdx` /
  `lastIdx` into the gendered name tables. The card's subtitle and
  blue body line use the *same* StrBuf the reveal itself just built,
  so the card can never disagree with the line above it.
- **Gender:** stored as an int code on the persona —
  `PersonaRec.gender`, **0 = male, 1 = female** (the records.h
  convention; `RecPersonName` and `StopDriverName` both test
  `gender == 1` the same way). Texted `Female` when 1, else `Male` —
  the strings LSPDFR carries.
- **Birthday:** there is **no stored birthday field** — it is derived
  from the persona's seed by `RecDob` (records_computelink.cpp), the
  same derivation the computer's person page reads:
  `y = 2013 − (18 + seed % 50)` (ages 18–67 reckoned to 2013),
  `m = (seed / 7) % 12 + 1`, `d = (seed / 13) % 28 + 1`. Stable for a
  seed across sessions by construction. Formatted at the post site
  only as `m/d/y` through `StrBuf::Num`, which never zero-pads — so
  the output is exactly the short form (e.g. `6/17/1972`).
- **The one header line:** `RecDob` previously had only its definition
  in records_computelink.cpp (called within that file). `src/core.h`
  gains its declaration beside `RecPersonName` — the name/DOB
  derivation pair now reads together. No stored data, layout, or store
  changed. (This line is also why the incremental build recompiled
  widely — see Gates.)

## Probe / fallback

The ender is this family's first use outside the card sites, so the
post is gated on a **file-local lazy availability probe** of the
`END_TEXT_COMMAND_THEFEED_POST_MESSAGETEXT` hash
(`0x3b81b9627e7885cf` — the same value callouts.cpp's probe latches
into `g_con.msgText`), following the tree's standing pattern for
file-local first use (`CalloutCardBgReady` in callouts.cpp, itself the
`ThefeedRemoveReady` pattern in core.cpp). ped_menus.cpp does not
include callouts.h, so reading `g_co.hasMsgText` was not available
without widening includes; the file-local probe keeps the diff inside
the flow's own file.

**If the probe fails: no post at all.** A flattened `Notify` ticker is
not a substitute for this card, so none is posted for it. The reveal's
own ticker line still posts — that is the flow's pre-existing
feedback, not a fallback for the card, and it is unchanged either way.

## Gates

- Incremental `./build-inc.sh`: fingerprint audit **5/5**, signature
  audit **PASS**, post-checks **PASS**; **15 units recompiled** — the
  full `core.h` fan-out, caused by the one declaration line above
  (ped_menus.cpp is one of the 15); disclosed here rather than hidden
  in a small-diff claim: the *source* diff is 2 files, the *rebuild*
  is tree-wide, exactly as a core.h touch implies.
- Clean `./build.sh`: same audits PASS, NRO **byte-identical** to the
  incremental (`cmp` clean).
- **Census 172, unchanged** (Check 9 / Check1 10 / Check2 153);
  passed=8 expected. No counted check was added: the only new
  formatting sits over `RecDob`, which the computer path already
  exercises, and a feed post at a flow moment has no pure seam — none
  was invented.
- Binary sanity: `"STATE ISSUED IDENTIFICATION"` present,
  `"char_multiplayer"` present, `"v0.9.1"` present in the built NRO.
- `TASK_ARREST_PED` census **0**. Tests NRO restored and verified
  `82d2bda5…` after the clean build.

## Hardware check — one row, and the flagged first use

**`char_multiplayer` rendering on this port is FIRST USE** — the
freemode silhouette texture has never been posted by this mod before,
the same class of unknown the dispatch card's icon was before its
first screenshot. His verdict settles it.

In simple words: **pull over any driver (or stop any ped), press
Request ID, and when he hands the ID over, a STATE ISSUED
IDENTIFICATION card appears** — the freemode silhouette icon on the
left, his name as the subtitle and again in blue under it, and a
yellow line under that reading `Male, Born: 6/17/1972` (his persona's
own gender and birthday). The old ticker line still shows too.
Asking a second time shows no second card. Screenshot the card — the
icon is the thing being settled.
