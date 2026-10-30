# ID CARD AUDIT — "UI and identity consistency check" + Part II scope additions

Desk audit, 2026-10-30. READ-ONLY: no code changed, nothing built.
Part I subject: candidate **b851d675** (source ZIP
`~/workspace/lspdnx-src-b851d675.zip`) vs predecessor **04416291**
(`~/workspace/lspdnx-src-04416291.zip`). Builder's claims:
`docs/ID-CARD-REPORT.md`. Later-line checks against the current tip
snapshot **58fe44da** (`~/workspace/lspdnx-src-58fe44da.zip`).
Game-source ground truth: `~/workspace/gtav-source/GTAV Source/`.

Snapshot tags used in every citation: **[cand]** = b851d675,
**[base]** = 04416291, **[tip]** = 58fe44da. A quote's line numbers
are from the named snapshot only.

Method note: this is a desk audit — source-level design coverage
only. NOTHING here is hardware evidence. Where an axis can only be
settled on the Switch, it is graded NOT TESTED and listed in the
hardware-reserved rows.

---

# PART I — THE ID CARD

## Diff first (method step 1)

Whole-tree diff [base] → [cand] over `src/`: **exactly two files
differ** — `src/core.h` and `src/ped_menus.cpp`. The claimed set is
confirmed; nothing outside it changed.

- `core.h`: exactly **one added line** (+1, no deletions):

```cpp
@@ core.h (after RecPersonName decl, :1137 [cand])
+void RecDob(uint32_t seed, int32_t& d, int32_t& m, int32_t& y);
```

- `ped_menus.cpp`: exactly two hunks — the card block
  (`StopPostIdCard` + `IdCardEnderReady` + comment, inserted after
  :836) and one call + comment inside `StopRequestIdCore`
  (after the reveal `Notify`, [cand] ped_menus.cpp:935–942).
  No other line of the file moved.

## Axis 1 — Card data accuracy — **PASS** (one inherited minor, I-F1)

### Field-by-field data-source table

| Card field | Value on the card | Source (all [cand]) | Same source as |
|---|---|---|---|
| Subtitle (ender `sSubtitle`) | persona full name | `name.buf` — the `StrBuf` built by `StopDriverName(*p, name)` at ped_menus.cpp:929, passed to `StopPostIdCard(*p, name.buf)` at :942 | the reveal line itself (built from the same buffer at :931) |
| Body line 1 | `"~b~" + name` | same buffer, ped_menus.cpp:882–884 | reveal |
| Body line 2, gender word | `Female` if `p.gender == 1`, else `Male` | live persona field, ped_menus.cpp:888 | `StopDriverName`'s table pick (same `== 1` test, pullover.cpp:1998) |
| Body line 2, birthday | `M/D/YYYY` via `StrBuf::Num` | `RecDob(p.seed, d, m, y)` at ped_menus.cpp:880; definition records_computelink.cpp:488–492 | CompuTeLink persona page, records_computelink.cpp:1746 |
| Title (ender `sCharacterName`) | `STATE ISSUED IDENTIFICATION` | literal, ped_menus.cpp:900 | LSPDFR recipe (builder's spec) |
| Icon / TxD | `char_multiplayer` / `char_multiplayer`, icon 0, IsImportant true | literal, ped_menus.cpp:899–901 | recipe; rendering NOT source-settleable (hardware) |

### Name

`StopDriverName` (pullover.cpp:1992–2000 [cand]) clamps
`firstIdx`/`lastIdx` into [0, 99] before indexing the gendered
tables, so no persona state can read out of table. The card's
subtitle, body line 1, and the reveal line all consume the **same
`StrBuf` object** the core built at :929 — a divergence between
card and reveal is impossible by construction (one buffer, three
readers). The live indices are written **only** at generation
(duty.cpp:336–337 [cand]: `firstIdx = h % 100`,
`lastIdx = (h / 100) % 100` with `seed = h`), i.e. they are the
seed derivation `RecPersonName` uses (records_computelink.cpp:
475–481 [cand]: `fi = seed % 100`, `li = (seed / 100) % 100`) — so
the card's name form and the computer page's name form agree
whenever the gender input agrees (see I-F1 for the one exception).

### Gender

The live persona's `gender` has exactly **one writer**:
`GeneratePersona`, duty.cpp:335 [cand] —
`p.gender = PED::IS_PED_MALE(p.ped) ? 0 : 1`. The value domain is
{0, 1}; no third value can occur in a live slot (the durable
record's decode normalizes the same way, records_computelink.cpp:
69 [cand]: `r.gender = int32_t(s[1] & 0xFFu) ? 1 : 0`).
`RecOverlayPersona` (records_computelink.cpp:213–233 [cand])
overrides license/wanted/timesStopped/citations only — it never
overwrites gender. Even hypothetically, the card's ternary
(`== 1 ? "Female" : "Male"`, ped_menus.cpp:888 [cand]) and
`StopDriverName`'s table pick use the identical test, so a
non-{0,1} value would render **consistently** (male) on card,
reveal, and page alike. No third string exists.

### Birthday

There is exactly **ONE** `RecDob` definition in the tree
(records_computelink.cpp:488 [cand]) and exactly two call sites:
the card (ped_menus.cpp:880 [cand], on the live persona's
`p.seed`) and the computer page (records_computelink.cpp:1746
[cand], on the durable record's `rec.seed`). The candidate added
only the `core.h` declaration — no second formula exists.

Consistency card-vs-page: the page is keyed BY seed —
`CompSubjRecord` resolves the subject's seed from the live
persona (`FindPersona(u.subjPed)` → `u.subjSeed = p->seed`) and
returns the record FOR THAT SEED (records_computelink.cpp,
`CompSubjRecord`). Same seed in ⇒ same (d, m, y) out, always:
**the card's DOB and the page's DOB for the same persona cannot
disagree.** The presentations differ (card: `6/17/1972`; page:
`DOB 17 Jun 1972 · Age 41 · Male`, records_computelink.cpp:
1745–1757 [cand]) — presentation, not data.

Edge cases, settled from the formula (records_computelink.cpp:
489–491 [cand]): `y = 2013 − (18 + seed % 50)` ∈ [1946, 1995];
`m = (seed / 7) % 12 + 1` ∈ [1, 12]; `d = (seed / 13) % 28 + 1`
∈ [1, 28]. Since **d ≤ 28, every derived date is a real calendar
date in every month** — February is always safe (no Feb 29/30/31
is derivable). `StrBuf::Num` (core_types.h, `StrBufT::Num`
[cand]) emits digits with no padding, so the card's form is
exactly M/D/YYYY as the recipe specifies.

### Finding I-F1 (minor, INHERITED — not introduced by this candidate)

Gender — and therefore the gendered first name — **can** differ
between the card and the CompuTeLink page in one narrow case: a
**seed collision between two differently-gendered peds**. The
seed is position-derived (duty.cpp:333 [cand]:
`seed = |round(pos.x) + round(pos.y)|`), so collisions are a
property of the persona system. The durable record keeps the
**first-sighting** gender (`RecEnsure(p.seed, p.gender)` at
generation overlay, records_computelink.cpp:216 [cand]; the
overlay never overwrites it), while the card reads the **live**
ped's gender. If a second, differently-gendered ped generates
the same seed, the page (record gender) and the card (live
gender) show different first names / gender words for what the
system keys as one person. The DOB is immune (seed-only). The
reveal line has the identical live-vs-durable split — **the card
inherits the reveal's source exactly and can never contradict
the reveal**; the divergence is card-vs-PAGE only, pre-existing,
and outside this candidate's diff. No correction is proposed by
this audit.

### Wanted / licence content

The card carries **no** licence state and **no** WANTED marker —
verified in the construction (ped_menus.cpp:877–902 [cand]): the
ticker line keeps `" - licence <state>"` + `" - WANTED"`
(ped_menus.cpp:931–934 [cand]) and the card adds name/gender/DOB
only, per the LSPDFR recipe. Nothing on the card can contradict
the reveal or the page: the card is a strict subset of
already-revealed, persona-sourced facts.

## Axis 2 — Persona and record ownership — **PASS**

The genuine-presentation path is the tail of `StopRequestIdCore`
(ped_menus.cpp:910–943 [cand]). Every earlier exit returns before
`StopPostIdCard` is reachable:

| # | Exit | Condition | Shows instead |
|---|---|---|---|
| 1 | context refusal (:911–914) | caller's context gate false | `Notify(refuseLine)` — "Request ID - step to the driver's window" (window form) / "Request ID - stand by the driver" (ped form) |
| 2 | already requested (:915) | `SubIdRequested()` true | silent return — no line, no card |
| 3 | persona unavailable (:916–920) | `SubjectPersona()` null **or** `!p->ready` | `Notify("Driver ID unavailable")` |

Bindings that can reach the presentation:

- **Formal stop driver** — via `StopDriverPersona()`
  (pullover.cpp:1973–1979 [cand]).
- **Fresh / custody-backed contact** — via `SubjectPersona()`'s
  contact leg (ped_menus.cpp:84–92 [cand]).
- **System-owned ped under a read-only bind** — reachable, and
  traced deliberately: `PedMenuActivateRow` case 0
  (ped_menus.cpp:1103–1110 [cand]) has **no**
  `ContactSubjectOwned()` gate, unlike the Custody row (case 5,
  :1128–1147), which refuses with the owner named. This matches
  the read-only bind's stated purpose — the bind exists so
  identity and Info can be read on a system ped
  (`ContactBindOwned`, ped_menus.cpp:365–373 [cand]: "identity,
  Info and the read-only verbs"). The persona presented is the
  ped's **own real record**: every bind goes through
  `ContactBindTo` → `PersonaEnsureSlot` (ped_menus.cpp:57–64
  [cand]), the store's one create path, and generation rolls from
  the ped himself. The press applies the flow's own bookkeeping
  (`identified`, `dirty`) to that record — it makes **no custody
  claim** and steals nothing from the owner; the custody entry
  remains the gated verb. Presentation of a backup/callout/EMS
  actor's ID is therefore by-design reach with real data, not an
  ownership violation.

**The self-test fixture persona can never be presented.**
`RecordsSelfTest` runs on a local `RecPerson pin[3]` array —
"the live stores are never touched" (records_computelink.cpp:
420–425 [cand]). `CustodySelfTest` uses a local pin plus a
saved/restored `g_custody[]` with a fake ped handle
(custody.cpp [cand], fixture block) — it writes the **custody
store**, never `g_core.personas`. Menu acquisition reaches only
live entities (`GET_CLOSEST_PED` candidates are existence- and
dead-checked, ped_menus.cpp:316–333 [cand]; custody subjects
resolve from live entries). No fixture record can enter a slot
`SubjectPersona` reads.

## Axis 3 — Stale-handle protection — **PASS** (at the shipped norm; standing defect class applies equally)

Both surfaces **revalidate at press time**, inside the accessors
the core calls after the context gate:

- Contact leg — `SubjectPersona()` (ped_menus.cpp:84–92 [cand]):
  slot in [0, 16), `p.used`, and **`p.ped == g_contact.ped`**,
  else null → refusal path 3.
- Stop leg — `StopDriverPersona()` (pullover.cpp:1973–1979
  [cand]): slot bounds, `p.used`, **`p.ped == s.driver`**, else
  null → refusal path 3.
- The core then requires `p->ready` (:917 [cand]) — a
  reserved-but-ungenerated slot refuses.

`PersonaRec` carries **no owner field** (core_types.h:11–23
[cand]) — the Gate C owner-stamp pattern lives in other
subsystems' link fields, not in the persona store; the ID path
uses the store's own read discipline, identical to every other
§17–19 verb that reads through the same accessors.

Failure grading, precisely:

- **Slot reclaimed for a different ped between bind and press**
  → handle mismatch → "Driver ID unavailable". SAFE.
- **Slot reserved, generation pending** → `ready` false →
  refusal. SAFE.
- **Engine handle recycled to a NEW ped while the slot still
  names the old persona under the same handle value** → the OLD
  identity presents on the card. This is the standing
  recycled-handle persona-inheritance defect (open register; the
  Gate D reclaim only takes slots whose ped **no longer
  exists**, core.cpp:155–179 [cand], so a live recycled handle
  defeats it). The ID path is **exactly as exposed as every
  other persona reader in the tree — neither better nor worse** —
  and the card adds no new handle trust: it consumes the same
  pointer the reveal already consumed at the same press.
- **Crash risk: none identified.** All card-path reads are
  struct fields plus clamped table indices (`StopDriverName`)
  and pure arithmetic (`RecDob`); `StrBufT::Add`/`Num` writes
  are bounds-checked (core_types.h [cand]).

## Axis 4 — Menu lifecycle — **PASS**

The once-guard is `SubIdRequested()` (ped_menus.cpp:100–102
[cand]), routing to one flag per encounter:

- **Stop form:** `g_stop.idRequested`, reset at StopBegin
  (pullover.cpp:627 [cand]) and at StopEnd (pullover.cpp:1094
  [cand]).
- **Contact form:** `g_contact.idRequested`, reset by
  `ContactClear()` at **every** `ContactBindTo`
  (ped_menus.cpp:52, 57–59 [cand]).

Scope: **per stop / per contact-bind — NOT per persona.** The
persona's own `identified` field is set at the presentation
(:922 [cand]) but is never consulted by the guard, so a NEW stop
or a NEW bind on the same persona re-arms the card. That is
byte-for-byte the predecessor's reveal behaviour (the same guard
gated the reveal in [base]) — a repeat encounter re-reveals and
now re-cards; within one encounter a repeat press never
re-posts. No spam path inside an encounter; no once-per-session
lockout across encounters. Both behaviours match the flow's
documented intent (core comment, ped_menus.cpp:905–908 [cand]).

**Cross-surface consumption:** both surfaces of one stop read
the same `g_stop.idRequested` through the accessor, so a press
at the window consumes the ped-page press and vice versa — the
comment states this is intended ("an ID taken at the window
carries to the ped page and back"). The two callers are
`TrafficStopMenuActivateRow` case 0 → `StopRequestId()` (window
form) and `PedMenuActivateRow` case 0 → the core with
`StopPedContext` (ped form) — one core, one guard.

**Press/post interaction:** the press posts two feed items in
one invocation — the reveal via `Notify` (core.cpp:775–779
[cand]: `BEGIN…` / `ADD…` / `END_TEXT_COMMAND_THEFEED_POST_
TICKER(false, true)`) and immediately after, the card via the
MESSAGETEXT ender. They are **different post classes** through
the game's one post funnel; each construction individually
follows a proven in-tree pattern (Axis 5). No source-level
interaction with menu open/close, the welcome dismiss/swallow
machinery, or the DoorLock/stage feed items is present — the
card posts from inside the menu tick like every other verb's
`Notify`. Whether the same-frame ticker+card pair displays
exactly as intended is **hardware-reserved** (I-F3, observation
only — it is the builder's flagged screenshot row).

## Axis 5 — Display correctness — **PASS** (source-settled parts); icon/layout NOT TESTED (hardware)

The ender call (ped_menus.cpp:898–901 [cand]):

```cpp
HUD::END_TEXT_COMMAND_THEFEED_POST_MESSAGETEXT(
    "char_multiplayer", "char_multiplayer", true, 0,
    "STATE ISSUED IDENTIFICATION", name);
```

audited against the SDK declaration (ScriptHookV-NX
`include/natives.h:5679`):

```cpp
inline int32_t END_TEXT_COMMAND_THEFEED_POST_MESSAGETEXT(
    const char* sTXD, const char* sImageName, bool bIsImportant,
    int32_t eIcon, const char* sCharacterName,
    const char* sSubtitle) {
    return ScriptHook::invoke<int32_t>(0x3b81b9627e7885cfULL, …);
}
```

Argument order and types match position for position; the hash
is the family's own. Title is byte-exact
`"STATE ISSUED IDENTIFICATION"`. Side-by-side with the tree's
proven call (`CalloutPostCard`, callouts.cpp:655–668 [cand]):
same BEGIN/ADD/ENDER shape; the dispatch card uses ONE component
with embedded `\n`s, the ID card uses **two** components (the
LSPDFR construction) — both are ordinary component sequences to
the same ender.

Control codes: line 1 = `"~b~" + name` (blue, the recipe's name
line). Line 2 = `"~y~~n~" + gender + "~w~, Born: ~y~" + date`:
`~y~` opens yellow, `~n~` breaks to the second visual line,
gender in yellow, **`~w~` resets to white** before ", Born: ",
`~y~` re-opens yellow for the date. The string ends with `~y~`
active and no trailing reset — matching the recipe; feed posts
are independent text constructions (each `BEGIN_TEXT_COMMAND`
starts a fresh one), so no cross-post colour-bleed mechanism
exists at source level. All buffers are `StrBuf` =
`StrBufT<640>` (core_types.h [cand]) — the longest possible
card line is tens of bytes; no truncation path exists.

**Probe / fallback.** `IdCardEnderReady` (ped_menus.cpp:
867–876 [cand]) is shape-identical to the tree's two other
file-local lazy probes — `ThefeedRemoveReady` (core.cpp:
789–798 [cand]) and `CalloutCardBgReady` (callouts.cpp:586–592
[cand]): probe once, latch forever. Two consequences, both
inherited from the pattern, neither a card deviation: (a) a
first-press miss would latch the card off for the session — but
availability here is a static property of the build's native
table, and the **same hash is independently probed by two other
sites in this very tree** (callouts.cpp:535 [cand]:
`g_con.msgText = has(0x3b81b9627e7885cf)`; tools.cpp:40 [cand])
and `CalloutPostCard` posts through this ender in this
candidate — on any build where dispatch cards post, this probe
reads true; (b) probe-fail ⇒ `StopPostIdCard` returns before any
post (ped_menus.cpp:877–878 [cand]) — **no post at all**, no
flattened substitute, and the reveal ticker stands unchanged.
Verified in the flow: the card call sits after `Notify(msg.buf)`
(:937 [cand]) and its early return touches nothing else.

**Hardware-reserved:** whether `char_multiplayer` renders the
freemode silhouette on this port (first use — the builder's
flagged row), the two-component layout's on-screen form, and
the ticker+card pairing (Axis 4). Source settles argument
correctness only.

## Axis 6 — Persistence interactions — **PASS**

The candidate's delta is **write-free**. `StopPostIdCard` reads
`p.seed`, `p.gender` and the name buffer; `IdCardEnderReady`
writes two file-local bools. The whole-tree diff proves the
press path's writes are the predecessor's own, unchanged:

- `SubIdRequested() = true`, `p->identified = 1`,
  `g_core.dirty = true`, `StopRollVehRecord()` — all present
  byte-identically in [base]'s `StopRequestIdCore`; the [cand]
  hunk inside the function is only the trailing comment + the
  card call.
- Persona creation happens at bind/StopBegin
  (`PersonaEnsureSlot`), never at the press; the three refusal
  paths write nothing.
- The `core.h` change is a declaration only — no struct, store,
  layout, or saved-format change anywhere in the candidate.

So the card adds **no** persona stamp, record ensure, save,
journal event, or dirty flag beyond what the pre-card press
already caused — including on the refusal paths (which cause
none).

## Axis 7 — Regression — **PASS**

- The reveal ticker line is byte-identical (string, licence
  wording, WANTED suffix, conditions) — the diff's only
  in-function change is additive, after the `Notify`.
- Both surfaces' other rows/verbs are untouched (the
  ped_menus.cpp diff has no other hunks).
- CompuTeLink is untouched **by this candidate**
  (records_computelink.cpp is byte-identical [base]→[cand]).
- **Later line ([tip] check):** the entire card block — comment,
  probe, `StopPostIdCard`, `StopRequestIdCore` — is
  **byte-identical [cand]→[tip]** (extraction diff, this audit),
  and `RecDob` is byte-identical [cand]→[tip]. The flee package
  (4ce790ce, inside the tip) added persona firearm fields, §26
  question 8, and the page's "Firearm licence" row
  (records_computelink.cpp:979–991 [tip]) — **none of it touches
  the card**: the card reads seed + gender only, the new page row
  derives from `rec.seed` page-side, and question 8 lives in the
  questions machinery. The card presents the same three fields
  today as at its candidate.
- **Finding I-F2 (minor, documentation — [tip] only):** the
  card block's comment still cites "the CalloutCardBgReady
  pattern (callouts.cpp)" (ped_menus.cpp:858 [tip]). The
  dispatch-card revert (124924b6) removed that function from
  callouts.cpp, so the reference is stale **in the tip**. In
  [cand] the reference was accurate (callouts.cpp:586 [cand]).
  Comment text only; the probe it describes still exists in its
  `ThefeedRemoveReady` form (core.cpp). No behaviour.

## Axis 8 — Self-test coverage — **NOT TESTED**

Verified from the snapshots: `selftest.cpp` / `selftest.h` are
**byte-identical [base]→[cand]** — census 172 is preserved by
identity, and the candidate added **no check of any kind** for
the card (grep over [cand] selftest sources for `IdCard`,
`STATE ISSUED`, `StopPostIdCard`, `char_multiplayer`,
`RecDob`: zero hits — `RecDob` itself has no direct check
either; the records self-test exercises pack/unpack roundtrips,
not the derivation). The builder disclosed this and reasoned
that a feed post has no pure seam. That reasoning is accurate
for the post itself; the card's pure ingredients (gender
texting, date formatting over `RecDob`) could have had a seam
but none was built. Graded honestly: **the feature ships with
zero source-level executed coverage** — desk-audit review is
the only verification it has, plus the hardware screenshot row.
Consequence class is low (probe-gated post over shared,
covered-elsewhere data functions), but the coverage verdict is
NOT TESTED, not PASS.

## Part I — hardware-reserved rows

1. `char_multiplayer` icon rendering (first use) — his
   screenshot verdict settles it.
2. The card's on-screen layout (two-component body, subtitle).
3. The same-frame reveal-ticker + card pairing display.
4. A repeat press showing no second card (source-proven;
   hardware confirms the visible half).

## Part I — findings register

| ID | Finding | Grade |
|---|---|---|
| I-F1 | Card-vs-page gender/first-name divergence possible under a seed collision (durable first-sighting gender vs live gender); DOB immune; reveal shares the split — inherited, not introduced | Minor, inherited |
| I-F2 | [tip] ped_menus.cpp:858 comment cites the removed `CalloutCardBgReady` — stale reference, comment only | Minor, documentation |
| I-F3 | Same-frame ticker + MESSAGETEXT pairing — per-post construction proven; pairing display hardware-reserved | Observation |
| I-F4 | Once-guard is per-stop/per-bind, not per-persona — repeat encounters re-post (predecessor-identical) | Observation |


---

# PART II — SCOPE ADDITIONS (five items)

Part II dispositions use StarkillerVv's labels: **READY** = fully
specified and decision-ready for his per-item ruling (a buildable
finding does NOT authorize implementation — implementation waits
for his disposition on each item); **STOPPED — DECISION NEEDED**
= the exact decision is framed, with options and a recommendation;
**HARDWARE-ONLY** = source work is done; only a Switch observation
closes it.

## Item 1 — Custody record amendments (CUSTODY-SOURCE-PASS §6.2) + the sixth note

Each amendment re-verified first-hand against the game source
tree (`~/workspace/gtav-source/GTAV Source/`), not taken from
the pass on trust.

### A1 — IS_PED_CUFFED reads the IsHandCuffed flag — **QUALIFIED** (one clause narrowed)

Verified: `CommandIsPedCuffed` (game
`src/dev_ng/game/script/commands_task.cpp`, the function the
pass cites at :8627) returns
`pPed->GetPedConfigFlag(CPED_CONFIG_FLAG_IsHandCuffed)` — with
the game's own comment "Just check the handcuffed flag rather
than checking for the cuffed state". `SET_ENABLE_HANDCUFFS`
writes that same flag (`src/dev_ng/game/script/commands_ped.cpp:
1904`: `SetPedConfigFlag(CPED_CONFIG_FLAG_IsHandCuffed,
enable)`; `GET_ENABLE_HANDCUFFS` reads it back at :1918). So the
amendment's core is exact: **IS_PED_CUFFED is true for
LSPDNX-cuffed peds; it is not arrest-task state.**

The qualification: the pass's "SET_ENABLE_HANDCUFFS is the
flag's **only live writer** in build 2699" is too broad as
written. Other `SetPedConfigFlag(IsHandCuffed)` writers exist in
the binary: `CommandCuffPed` / `CommandUncuffPed` (the
CUFF_PED / UNCUFF_PED script commands, commands_task.cpp:
8816 / 8828), network sync (`NetObjPed.cpp:5725`,
`NetworkEventTypes.cpp:13230`), the ped debug visualiser
(`PedDebugVisualiser.cpp:5332`), and `ArrestHelpers.cpp:411 /
472` (serving the compiled-out arrest tasks). None of these is
part of the shipped single-player arrest flow, none is used by
LSPDNX or by the game's SP scripts' cuff flow, and CUFF_PED is
not a command LSPDNX calls. The corrected text below carries
the narrowed clause.

### A2 — SET_ENABLE_HANDCUFFS is broader than "ragdoll visuals only" — **CONFIRMED**

First-hand readers of the flag beyond the ragdoll constraint:
`TaskGetUp.cpp:5014` (the cuffed get-up branch — the pass's
exact citation), `TaskGetUp.cpp:2795 / 5477` (guards),
`Task/Movement/Climbing/TaskVault.cpp:2789` (vault abort — the
pass's exact citation), `ModelSeatInfo.cpp:1984` (seat-entry
refusal: `GetCannotBeUsedByCuffedPed() && IsHandCuffed`). The
pass's §3.11 census adds arm-IK blocking, AI target
prioritization, damage-response suppression and shove immunity;
my spot-verification covered the movement/seat readers above —
the amendment stands on the pass's census plus those checks.
The flag sets a persistent cuffed state with movement
encumbrance; it **poses** no one (LSPDNX's presentation remains
its prop + `mp_arresting` pose layers).

### A3 — The arrest-state read family is compiled out — **CONFIRMED**

`game/task/Default/TaskArrest.h:20` and
`game/task/Default/TaskCuffed.h:16` both read
`#define ENABLE_TASKS_ARREST_CUFFED 0` (verified verbatim).
IS_PED_BEING_ARRESTED / GET_PED_ARRESTER / IS_PED_ARRESTING /
GET_PED_ARRESTING_TARGET / IS_PED_TAKING_CUSTODY are constant
false/0 in build 2699; GET_PED_CUSTODIAN is constant 0 (its
writers are in the same compiled-out family). "Unproven on this
port" understates it permanently.

### A4 — CAN_PLAYER_PERFORM_ARREST is false-by-construction — **CONFIRMED**

`CTaskPlayerOnFoot::CheckShouldPerformArrest`
(`game/task/Default/TaskPlayer.cpp`, the function at ~:3696)
has its entire body inside `#if CNC_MODE_ENABLED`. It returns
false in the shipped game and was never a valid gate for
TASK_ARREST_PED (itself a designed no-op for a player arrester,
per the pass §6.1).

### A5 — IS_ARREST_TYPE_VALID is a paired-clip world-clearance test — **CONFIRMED**

`CArrestHelpers::IsArrestTypeValid` (`game/task/Default/
ArrestHelpers.cpp:167`): for ARREST_CUFFING / ARREST_UNCUFFING
it loads the `MP_ARRESTING` clip dictionary and tests whether
the paired clips can play against the world (hit accumulation
in the body) — a clearance test for the animation pair, not a
check of either ped's state.

### A6 — Sixth note: the custody.cpp comment (fold-in verification)

The comment the pass flagged at snapshot-era custody.cpp:
332–339 sits in **[tip] at custody.cpp:390–401** (the file grew;
same block, same wording). Both prepared-hunk anchors are
present **verbatim** in the tip:

- Hunk 1 anchor (tip custody.cpp:392–393): "SET_ENABLE_
  HANDCUFFS is a ragdoll-only flag (dev_ng commands_ped.sch:
  4144 — "whether hands should be cuffed when ragdolling"), so
  the old arrest never posed anyone".
- Hunk 2 anchor (tip custody.cpp:398): "(kept, for ragdoll
  correctness)".

The prepared fold-in (delivered 2026-10-29) applies cleanly —
no context drift beyond the line shift. Resulting text of the
two sentences, per the prepared hunks:

> "SET_ENABLE_HANDCUFFS is the game's own cuffed state — a
> persistent flag (the IsHandCuffed config flag, the same flag
> IS_PED_CUFFED reads) carrying the ragdoll wrist constraint
> and cuffed movement encumbrance — but it POSES no one, so
> the old arrest never posed anyone"

> "(kept — it is the game's own cuffed state, and it carries
> the encumbrance)"

The fold-in preserves the comment's local argument (the prop +
pose layers are the presentation) while correcting the
semantics. It is comment-only: by the standing build fact,
comment-only changes compile to a byte-identical NRO.

### Item 1 — the five corrected record texts (verbatim, for AGENTS.md / memory application)

Current AGENTS.md wording being replaced (the 2026-10-13
"Verified arrest natives" block): *"SET_ENABLE_HANDCUFFS /
SET_ENABLE_BOUND_ANKLES (commands_ped.sch:4144/4149) only
change ragdoll visuals; the cuff STATE is IS_PED_CUFFED"* and
the real-cuff flow line gating on `CAN_PLAYER_PERFORM_ARREST`
+ `IS_ARREST_TYPE_VALID`. Replacement texts:

**T1 (replaces the "cuff STATE is IS_PED_CUFFED" clause):**
"IS_PED_CUFFED reads the CPED_CONFIG_FLAG_IsHandCuffed config
flag (game commands_task.cpp, CommandIsPedCuffed) — the same
flag SET_ENABLE_HANDCUFFS writes (game commands_ped.cpp:
1904). It returns TRUE for LSPDNX-cuffed peds; it is not
arrest-task state. SET_ENABLE_HANDCUFFS is the only writer of
the flag in the shipped single-player cuff flow and the only
one LSPDNX uses; the flag's other binary writers (CUFF_PED /
UNCUFF_PED, network sync, the debug visualiser) sit outside
that flow and are unused."

**T2 (replaces "only change ragdoll visuals"):**
"SET_ENABLE_HANDCUFFS is NOT ragdoll-visuals-only: it sets the
persistent IsHandCuffed flag, which carries cuffed movement
encumbrance (cuffed get-up poses, TaskGetUp.cpp:5014; vault
abort, TaskVault.cpp:2789; seat-entry refusal for
cuffed-forbidden seats, ModelSeatInfo.cpp:1984; further
readers per the custody source pass census) in addition to
the ragdoll wrist constraint. The flag POSES no one —
LSPDNX's cuffed presentation is its own prop + mp_arresting
pose layers over the flag."

**T3 (new standing entry — the read family):**
"The arrest-state read family (IS_PED_BEING_ARRESTED,
GET_PED_ARRESTER, IS_PED_ARRESTING, GET_PED_ARRESTING_TARGET,
IS_PED_TAKING_CUSTODY) is COMPILED OUT of build 2699
(#define ENABLE_TASKS_ARREST_CUFFED 0, TaskArrest.h:20 /
TaskCuffed.h:16) — constant false/0 for every ped, never
merely 'unproven'. GET_PED_CUSTODIAN is constant 0. Do not
design on any of them."

**T4 (replaces the CAN_PLAYER_PERFORM_ARREST gate in the
real-cuff flow record):**
"CAN_PLAYER_PERFORM_ARREST is false-by-construction — its
body sits inside #if CNC_MODE_ENABLED (TaskPlayer.cpp,
CheckShouldPerformArrest). It was never a valid gate for
TASK_ARREST_PED, which is itself a designed no-op for a
player arrester."

**T5 (replaces the IS_ARREST_TYPE_VALID characterization):**
"IS_ARREST_TYPE_VALID(arrester, arrestee, type) is a
paired-clip world-clearance test (ArrestHelpers.cpp:167 — it
loads the MP_ARRESTING clip dictionary and tests whether the
cuff/uncuff clip pair can play in the world), not a ped-state
validity check."

**Item 1 disposition: READY** — decision-ready package: five
record texts verbatim (A1 as qualified in T1), the comment
fold-in verified clean against the tip. Application targets:
AGENTS.md + memory (record edits), and the custody.cpp comment
fold-in on his ruling (comment-only; byte-identical NRO).

## Item 2 — Illegal-carry discovery path — **DESIGNED**

The gap (flee package, `docs/FLEE-COMPLIANCE-REPORT.md:114`):
the persona firearm model exists — `carries` (seed % 8 == 5)
and `firearmLicensed` (unlicensed exactly in the wanted
residue class), stamped at generation from pure seed functions
([tip] duty.cpp:348–349; fields at [tip] core_types.h:20–29) —
but **no in-play discovery path surfaces the illegal state**:
the CompuTeLink page reads "Firearm licence: Valid / None"
from the record's seed ([tip] records_computelink.cpp:979–991),
so unlicensed carrier and non-carrier both read "None", and no
search or frisk models a firearm find. The chargeable home
exists — "(F)Possession of Deadly Weapon" ([tip]
compulite_tables.h:139, `kClCharges`) — fileable only through
the manual File Charge flow (`RecFileCharge`, [tip]
records_computelink.cpp:302).

### Current readers of the traits (complete census, [tip])

| Reader | Site | Use |
|---|---|---|
| generation | duty.cpp:348–349 | stamps both fields from the seed |
| scenario gate | pullover.cpp:1527–1528 | the shoot-outcome gate reads carries + licensed |
| §26 question 8 | ped_menus.cpp:3633–3641 | the honesty-idiom answers (unlicensed over-denial → wanted dodge → licensed truth) |
| CompuTeLink page | records_computelink.cpp:988 | "Firearm licence" row — from `rec.seed`, licence leg only |

No other reader exists. In particular, **neither search nor
frisk consults the traits at all today**:

- **Frisk** (`StopFrisk`, [tip] pullover.cpp, the function at
  ~:3008–3032): if no find yet this stop/contact, a flat 25%
  roll; a find draws a uniformly random item from
  `kClPatItems[0 .. kClPatDrawCount=35)`. The draw set **opens
  with firearms** ([tip] compulite_tables.h:467–474: index 0
  "a handgun", 1 "a 9mm serial scratched", 2 "a 45 pistol
  reported stolen", 4 "a small revolver", 5 "a grenade") — so
  today a frisk can "find a handgun" on a non-carrier, and
  finds nothing trait-specific on a carrier. The find latches
  (`friskFound` / `friskItem` on the stop/contact), posts
  `Frisk: found <item>` / `Frisk: nothing found`, journals
  EV_FRISK, logs via `StopLogFrisk` (duty.cpp:1096).
- **Vehicle search** (`StopSearchArea`, [tip] ped_menus.cpp:
  2262–2313): per-area one-shot, flat `kSearchFindPct` = 20%
  (pullover.h:15) roll, item drawn from `kClVehItems` (98
  entries; firearm names at :537–540). Persona-blind in the
  same way; finds write `vehFoundMask` / per-area items through
  `VehSearchMark` (:2219–2261), which the §26 answers read as
  the contraband truth.

### The design — frisk is the discovery surface

**Why frisk, by the shipped idioms.** `carries` is a trait of
the **person** (a seed property of the persona, gated by the
scenario roll on the driver himself). The frisk is the tree's
persona-find surface: its latch (`friskFound`) is already the
truth the §26 illegal-items answers read — contraband is
over-denied *until found*, and a find collapses the denial.
The vehicle search's truth is keyed to the **car** (coupled:
the stop's masks; standalone: a plate-keyed session memory),
not to a resolved driver persona — see decision D2.

**The discovery event (exact).** In `StopFrisk`, when the
subject persona is available (`SubjectPersona()`, ready) and
`carries != 0 && firearmLicensed == 0` and the frisk's find
roll **succeeds**, the find IS the firearm: `friskFound =
true`, `friskItem = 0` (the pat table's canonical "a handgun"
entry — no new table row, no new item text). Every other input
combination keeps today's behaviour byte-for-byte:

- licensed carrier → unchanged (random draw as shipped). His
  firearm is legal and, per §26 Q8's own fiction, sits in the
  glovebox — a frisk truth-find on his person would contradict
  the shipped fiction; the design does not punish a licensed
  carrier in any way.
- non-carrier → unchanged.
- unlicensed carrier, roll fails → no find (a pat-down can
  miss; the trait does not force a find — the 25% stays the
  discovery's price, exactly the frisk's shipped economics).
- wanted + unlicensed → identical treatment (wanted is not a
  frisk input today; the design adds none).

**Surfacing (feed + log shapes).** The feed keeps the shipped
form — `Frisk: found a handgun` via the existing composition —
because at the moment of the find the officer knows he has a
firearm, not yet its licence state (the licence check is the
computer's act, and the page already renders it). The
**distinction lives in the log**: the `StopLogFrisk` line for
a truth-driven find gains the marker `firearm=unlicensed`
(the log line's existing found/item fields unchanged). The
officer's actionable knowledge is the conjunction the shipped
surfaces already provide: the find (he carries) + the page's
"Firearm licence: None" (no valid licence) — together they are
exactly the flee report's "the officer otherwise learns of the
weapon", produced in ordinary play.

**Consistency with the honesty idiom.** A discovery is an
officer-side observation, not a persona statement — it
contradicts nothing the persona said; it *resolves* what Q8's
over-denial concealed, through the same found-state the
illegal-items answers already honour (`friskFound`). No §26
text changes.

**What it unlocks: knowledge only.** No charge is filed, no
record is flagged, nothing is written to the persona or the
durable store by the discovery. The manual File Charge flow
stays exactly as shipped; the officer who has the find + the
page can file "(F)Possession of Deadly Weapon" himself.
(Charging automation is decision D1, stopped below.)

**Touch set (a build would touch exactly):**
`src/pullover.cpp` (`StopFrisk`: the truth-find branch),
`src/duty.cpp` (`StopLogFrisk`: the marker parameter/line),
`src/selftest.cpp` (optional-but-recommended: one pure seam —
extract the find decision as `FriskFirearmFind(carries,
licensed, rollSucceeded)` and assert the four-cell table;
census +1 if adopted). No menu, records, or table changes.

**Acceptance checks for that build:** (i) unlicensed carrier +
successful roll ⇒ find is item 0 with the log marker;
(ii) licensed carrier and non-carrier frisk behaviour
byte-identical to shipped across roll outcomes; (iii) failed
roll ⇒ no find regardless of traits; (iv) §26 illegal-items
answer after the find reads the shipped found-state;
(v) grep-proof that no `RecFileCharge` / booking call was
added; (vi) the once-per-stop latch is respected (a second
frisk does not re-roll the firearm).

**STOPPED sub-decisions:**
- **D1 — auto-flag or pre-file on discovery?** Options: (a)
  knowledge only (the READY core above); (b) a durable record
  flag (the discovery remembered across encounters — needs a
  stored field or a docket note: a records-format decision);
  (c) pre-filing the charge into the File Charge page (an
  automatic trigger — explicitly outside the flee package's
  shipped discipline). **Recommendation: (a).** The records
  layer's rule is that filing is an officer act; (b)/(c) each
  change that contract and deserve their own scope.
- **D2 — vehicle-search inclusion?** The glovebox fiction
  (Q8) points at the car, and `StopSearchArea`'s glovebox area
  could mirror the same truth rule for a **coupled** stop —
  but the standalone vehicle bind resolves a plate, not the
  stop's driver, so the trait source differs by bind form,
  and the search's per-area item slots would need a firearm
  representation in `kClVehItems` terms. **Recommendation:
  defer** — ship the frisk core if adopted; spec the search
  leg separately once D1's knowledge model is settled.

**Item 2 status: DESIGNED. Disposition: the frisk core is
READY (decision-ready, conservative default); D1 and D2 are
STOPPED — DECISION NEEDED.** This item is a design, not a
defect finding.


## Item 3 — Dispatch-card FREEZE lever (THEFEED_FREEZE_NEXT_POST) — **FEATURE CANDIDATE**

Source: `~/workspace/DISPATCH-CARD-SEMANTICS.md` §5 (desk pass,
2026-10-29), which priced this lever and recommended against;
never built. Mechanism, re-stated from that pass's game-source
citations: `THEFEED_FREEZE_NEXT_POST` (SDK natives.h:5652,
hash `0xa3a13cfc0759da78`, SECURE-registered) →
`CGameStream::FreezeNextPost()` sets `m_bFreezeNextPost`; the
next `AllocPost` stamps that post frozen and resets the flag.
A frozen post is **exempt from queue-flush removal**
(GameStream.cpp:472), its **expiry alarm is skipped** while
showing (:792–794), and it may render while the stream is
paused (`CanShowPost`, :2937–2940). The only release is
`THEFEED_CLEAR_FROZEN_POST` (natives.h:5655, hash
`0x4d6d7401e41088cc`) — which unfreezes **all** frozen posts
at once.

### What it would do

For the callout offer specifically: pin the offer card on
screen past its 30-second offer window until cleared — the
card stops ageing out of the feed while the player finishes
what he is doing. It must never touch: the Code 4 cards
(CalloutPostCard modes 1/2 — a frozen "scene clear" is pure
harm), and no other feed user (the lever is global-next-post;
its only safe integration is a probe-gated setter in
straight-line sequence with the offer post, mode 0 only —
the same discipline the reverted background-colour lever
used; the two levers are independent one-shot flags on
CGameStream, consumed by the same AllocPost, and neither
affects the other's integration).

### Every acquisition and release path (his enumeration)

Acquisition is singular: the setter fires once, inside
`CalloutPostCard` mode 0, immediately before the post.
(Parked-flag failure, shared with the colour lever: if the
post early-outs before `AllocPost` — feed disabled /
phone-feed preference — the flag stays parked and the **next
post anywhere** is frozen instead. Exposure is nil-to-one
post because set-and-post are straight-line in one call.)

Release paths — for each, whether a clear exists in the
proposed integration shape:

| Path | What happens today ([tip]) | Clear in the proposed shape? |
|---|---|---|
| **Accept** (A press) | offer tick reads A → `CalloutAccept(now)` (callouts.cpp:2676; input at :5611) | **YES** — one probe-gated `THEFEED_CLEAR_FROZEN_POST` in the accept finisher |
| **Refuse** (B press) | `CalloutDeclineOffer(now, false)` | **YES** — clear in the decline funnel |
| **30 s expiry** | `now > offerExpiresAt` → `CalloutDeclineOffer(now, true)` (callouts.cpp:5576–5577) | **YES** — the same decline funnel |
| **Menu force-start superseding** | `CalloutForceStart` stages its own offer and calls `CalloutAccept(now)` in the same call (callouts.cpp:2810–2816) — never posts an offer card itself | **YES** — rides the accept clear, PROVIDED the clear lives in `CalloutAccept`, not in offer-input code |
| **Scene pre-emption** | No such path exists: `g_co` is one state machine (idle / offer / active); nothing pre-empts a pending offer except its own three exits above | N/A — no clear needed |
| **Player death mid-offer** | No death hook touches the offer machine | **NO direct clear** — the frozen card survives respawn; release comes only indirectly when the offer clock's expiry decline eventually runs |
| **Off-duty mid-offer** | The offer machine's only exit is its expiry; if the callout tick is duty-gated, the decline — and with it the clear — waits for the next on-duty tick | **PARTIAL** — same indirect path as death, delayed by the shift change |

### The price of a missed clear

A frozen post does not flush and does not expire. If a clear
is missed on any path, the consequence is not a stale card
for a few seconds — it is an **unanswerable offer card
standing for the rest of the session** (its offer state is
long gone), removable only by a later `CLEAR_FROZEN_POST` —
which is all-or-nothing across frozen posts. The two PARTIAL
paths (death, off-duty) are not exotic: both are ordinary
events inside a 30-second window's lifetime across a long
session's worth of offers, and each occurrence tests whether
the indirect expiry clear actually runs.

### Assessment

I concur with the semantics pass: **recommend against
adoption.** The lever fights the offer's own design — the
30-second window IS the offer's contract, and LSPDNX's state
expires on its own clock regardless of what the feed shows,
so a pinned card advertises a call the machine no longer
holds. The failure mode is session-persistent and
user-visible; the benefit is a convenience the response
box's successors never needed.

**Item 3 status: CANDIDATE. Disposition: STOPPED — DECISION
NEEDED** (adoption is his call alone; the record contains
only the semantics pass's recommendation against, with which
this audit concurs). NOT specified as ready-to-build.

## Item 4 — Audit remainders E-05, G-F7, G-F4, G-02, L-02 — a verdict each

Primary records: `docs/AUDIT-FLAW-REGISTER.md` (the campaign
register) + `docs/AUDIT-CONSOLIDATED.md`; current state
verified against **[tip]** sources.

### E-05 — Multi-body coroner — **ALREADY-RESOLVED (primary) / ACCEPTED-LIMIT (remainder)**

The register's own history (AUDIT-FLAW-REGISTER.md, E-05
entry): the defect half — a patient dying **under treatment**
kept `cls == kEmsClsTreat` and never reached the clearing body
pick — was **FIXED (primary)** in the 2026-10-20 behaviour
pack (the housekeeping death resolution now sets
`pat.cls = kEmsClsDead`; retest specified: a mid-treatment
death now gets a coroner + autopsy report — that retest is a
hardware row, still owed). What stands is the remainder: the
coroner machine is **single-body by construction** — [tip]
confirms one `coronerBody` / `coronerSlot` / `coronerBodyAt`
hand-off (backup_pursuit.cpp:3137–3139) and one request per
incident; further dead are released at `EmsResetIncident`
unexamined. G-10 (2026-10-29) saw this shape, priced it, and
recorded it as an **accepted limitation**; G-14's I-B2
acceptance (the 8-patient registry cap) sits in the same
class. Per his framing caution: an accepted single-operation
limitation is not a new defect. **Classification:
ALREADY-RESOLVED / ACCEPTED-LIMIT. Disposition: none** —
reopening means a body-queue restructure of the coroner
machine, which would be a new scope decision, not a fix.

### G-F7 — loadoutAgency persistence leg — **POLICY-DECISION**

Register (G-F7 entry): the staleness **defect was FIXED
(clear leg)** — `loadoutAgency = -1` now lands at every
duty-off / restore exit; [tip] confirms the clears in place
(duty.cpp:173, 194, 320, 3072). What never landed is the
**persistence leg**: `loadoutAgency` is not in the saved
duty record while `loadoutIdx` is ([tip] core.cpp:282–313 —
LXP1 load/store carries `loadoutIdx` at w6; no agency word).
The register states the blocker in the item's own rule: the
LXP1 `DutyStore` (`SavedSettings<8>`, schema 2) has **no
free/spare word** — w0–w7 are all allocated. So the fix is
not a code change looking for permission to be careful; it
is a **saved-format change** (schema 3 with a ninth word, or
a new store) plus its migration semantics for existing
saves — an approval the record explicitly reserves.
Residual harm today is narrow: after a reboot the pick's
agency is forgotten (fresh −1) and the loadout resolves from
the current agency — a fidelity gap, not the original
stale-resolution bug. **Classification: POLICY-DECISION.
Disposition: STOPPED — DECISION NEEDED:** approve an LXP1
layout extension (schema bump + migration rule) or accept
the clear-leg-only state as final.

### G-F4 — Station coordinates — **POLICY-DECISION**

Register (G-F4 entry) verified the three sources in full:
the code (`kDutyPoints` ≡ `kStations`) equals **stations.xml
`<Position>` verbatim for all 10 non-MRPD duty points**,
headings included — that verified state is the starting
point, and it is not under judgment. The item under judgment
is **PHASE4-DUTYFLOW.md §1's table**, which diverges on all
10: eight small offsets (~0.4–18.7 m), an LSIA point ~260 m
away from both other sources, and an 8/9 (Beaver Bush / LSIA)
index swap. [tip] still runs the code table (duty.cpp
`kDutyPoints` references throughout). The decision the item
holds is a ground-truth call only he can make: **was PHASE4
§1 an intended different point set (locker/interior points
rather than station entrances) — then the code/generator
should adopt it, a gameplay change — or a stale extraction —
then PHASE4 §1 is corrected to the code, a documentation
fix with zero code.** The register's standing instruction
stands: DO NOT ALIGN either way until he rules.
**Classification: POLICY-DECISION. Disposition: STOPPED —
DECISION NEEDED** (the two outcomes have opposite touch
sets; neither is specifiable before the call).

### G-02 — Booking-confirm press fires the headlight tap — **CONFIRMED-OPEN (his Phase 4 call)**

What the decision actually holds, from the register (G-02
entry) + consolidated record: the seated **booking-confirm
press (D-pad Right) also fires the headlight tap**, because
`HeadlightTick`'s gate carries no custody/booking term and
the headlight tick runs earlier in the frame than the
booking read — one headlight flip per booking, live,
cosmetic, exactly as graded in 2026-10-20 and confirmed open
in that pin. It was left as **"Phase 4 item, his call"** —
the decision is fix-or-accept, not a design question: the
mechanism and the remedy's shape are both known. [tip]
state: `HeadlightTick` still lives at dls_mem.cpp:2975 with
its gate unchanged in shape; nothing in the accumulated line
touched the interaction. Fix shape, if he calls it: the
headlight gate gains a booking-confirm-live term (custody
exposes the book machine's confirm state as a read-only
predicate; touch set `src/dls_mem.cpp` + `src/custody.cpp/.h`
for the predicate) — the same competing-context gating idiom
the offer A/B reads use. **Classification: CONFIRMED-OPEN
defect, remedy shape known. Disposition: STOPPED — DECISION
NEEDED** (his Phase 4 call: fix it, or accept the flip as a
known cosmetic).

### L-02 — Blip graveyard saturation — **HARDWARE-ONLY**

Register (L-02 entry): the graveyard (8 slots) retries
`REMOVE_BLIP` on a 500 ms cadence; a blip the game refuses to
kill occupies its slot for the session — bounded by
construction (8 slots, then log-only). The entry's remedy
**shipped 2026-10-19** (build f2cc87a1): an orphan sweep at
every StopEnd plus the recycling guard (creation sites
un-park their fresh handle), after the defect was
convicted firing in his own stations.txt. [tip] carries the
machinery tree-wide (graveyard forget/live sites across 8
files) and the 2026-10-21 callout-blip one-owner discipline
further covers the callout family. What remains is not a
code question: **the soak retest** — a long session measuring
(1) no orphan stop blips standing after stops end, (2) no
`blip stuck after remove` accumulation beyond the bounded
graveyard, (3) the janitor never removing a LIVE blip under
handle recycling, (4) saturation staying at its bounded,
log-only behaviour. **Classification: HARDWARE-ONLY.
Disposition: HARDWARE-ONLY** — closes on his soak verdict;
no source work is specified or needed.

## Item 5 — §4.2 flee-foot comment, as it NOW stands — **CONFIRMED accurate**

History, represented as it happened: the STP source pass
(§4.2) flagged the shipped comment's task-ordering guarantee
as unproven; the flee build preserved the false text verbatim
and flagged it (Finding 5); the **F5 investigation then
convicted the claim false** (a second script-task issuance
deletes the first's queued `CEventScriptCommand` — the pair
never executed as a pair); the **F5 remedy** implemented
exit-confirmed supervised sequencing (remedy (i)) **and**
corrected the comments (remedy (iii)); F5 closed GO
2026-10-30 with "comment corrections" among its six PASS
gates.

The CURRENT text, read in **[tip]** at both sites:

- **`StopScenarioFleeFoot`** (pullover.cpp, comment block
  above :1491): states the true mechanism — the two tasks
  "are NOT issued as a pair, and never could be: every
  scripted task reaches the ped as a queued
  CEventScriptCommand, and a second delivery flushes the
  first's still-queued event … so the shipped back-to-back
  pair always discarded the leave and left a still-seated
  driver to smart flee's own vehicle-vs-foot start decision"
  — then the supervised sequence (StopEnd first, leave alone,
  flee only on the exit poll) with the window's expiry
  pointed at `StopFleeFootTick`'s documentation. Accurate in
  every clause against the shipped remedy.
- **`StopShootFootFlee`** (pullover.cpp:1679 ff.): the flee
  issuance alone; on the timeout path "nothing here
  guarantees the exit … the seated smart flee decides
  vehicle-vs-foot at its own start and may drive. **That is
  the documented degradation the timeout accepts — not a
  guaranteed foot flee.**" Accurate, including the caveat.
- The degradation is stated a third time at the tick itself
  (`StopFleeFootTick`, pullover.cpp:1813; the timeout branch
  comment: "The fallback is NOT a guaranteed foot flee; the
  stations line below records which path ran"), and the log
  distinguishes `(exit confirmed)` from `(exit timeout -
  vehicle escape possible)`.

**Ruling: CONFIRMED — the replacement text correctly states
the supervised mechanism, the flush mechanic that killed the
old pair, and the timeout degradation caveat, at both sites.
No correction is needed and none is proposed. Disposition:
none (no implementation exists to dispatch).** The pre-F5
text is history, recorded in the F5 investigation and remedy
report; it is not re-litigated here.

---

## Part II — disposition summary

| Item | Status | Disposition |
|---|---|---|
| 1 — custody amendments ×5 + comment | A1 QUALIFIED; A2–A5 CONFIRMED; fold-in verified clean | **READY** (decision-ready package) |
| 2 — illegal-carry discovery | DESIGNED (frisk core) | Core **READY**; D1, D2 **STOPPED** |
| 3 — FREEZE lever | CANDIDATE (recommend against) | **STOPPED — DECISION NEEDED** |
| 4 — E-05 | ALREADY-RESOLVED / ACCEPTED-LIMIT | none |
| 4 — G-F7 | POLICY-DECISION (persistence leg) | **STOPPED — DECISION NEEDED** |
| 4 — G-F4 | POLICY-DECISION (PHASE4 table under judgment) | **STOPPED — DECISION NEEDED** |
| 4 — G-02 | CONFIRMED-OPEN (booking/headlight) | **STOPPED — DECISION NEEDED** (fix-or-accept) |
| 4 — L-02 | Remedy shipped; closure is the soak | **HARDWARE-ONLY** |
| 5 — §4.2 comment as it now stands | CONFIRMED accurate | none |

*End of audit. No implementation is authorized by this
document; every READY item is a decision-ready package
awaiting StarkillerVv's per-item disposition.*
