# PROMPT FIX — true selector index 23145 (2026-11-14)

**Candidate:** `34647a611592cf0159e2b16dd75e1aa9bdd52e69c43e3b3c20e6d6bbaf13e98a`
· 1,130,496 B · ModuleId `728c036f79fd9195287887d0282dc9c9040bfd3b` · badge v0.9.4
**Base:** `f6254e79573fdbfadb05c5cb5c565b592d8d13ff2c55782a222c51fb190bcd07` (blip variety tip)
**Source ZIP:** `lspdnx-src-34647a61.zip`, SHA-256 `89b651999e9c8184c74154304f92a8a7f98d50fc4eca98616b037ca8dfd7d097`

⚠ **SIZE COLLISION:** 1,130,496 B is shared with the base `f6254e79` itself —
this candidate and its base are the same size. Verify the SHA-256 before SD copy.

## The change (one number, as briefed)

`ReplayPromptSuppress()` in `src/dls_mem.cpp` wrote the replay-feed-disable
flag to script-global **23412** every frame. Per
`docs/LOADED-SELECTOR-FINDINGS.md`: the game loads the RELEASE (`-final`)
selector from `update2.rpf` → `switch/levels/gta5/script/script_rel.rpf`,
whose `g_sSelectorUI` base is **23011** and whose
`bReplayFeedDisabledThisFrame` field offset is **134** — true index
**23145**. The old 23412 came from the DEBUG compile in `script.rpf`
(base 23192 + field 220), which the game never loads; in the release
layout it is struct offset 401, a cell the gate never reads — which is
why hardware probe `68a91241` read it pinned at 1 while the prompts
still posted.

- `kSelectorReplayFeedGlobal`: 23412 → **23145**. Nothing else about the
  write changes: every frame on Run()'s main tick, gated only on a live
  player, host pointer re-fetched and null-checked per frame, null
  retires suppression for the session.
- The null-retire log string now names the true index:
  `replay prompts: getGlobalPtr(23145) null - suppression off for the session`.
- The armed line is unchanged in format and now reads/writes the true
  cell: `replay prompts: suppression armed pre=<v> post=<v>`.
- The write-site comment now states the provenance (release selector,
  `script_rel.rpf`, base 23011 + 134, gate load at code 11436, clear
  store at code 1852, findings doc) and records the correction: the
  earlier comment's claim that 23412 was proven is replaced — the probe
  and the loaded-selector pass convicted the index, not the context.

## Tree sweep (23412 / 23413 in production)

Verified before editing: the production tree (`src/`, `tools/`) contained
exactly three references to the old indices, all in `src/dls_mem.cpp` —
the comment, the constant, the log string. **No probe instrumentation
exists in production** (the `SelectorProbeTick` sampler and the 23413
witness lived only in the `68a91241` diagnostic), so there is no witness
cell to repoint to 23146. After the fix, 23412 survives only inside the
corrected comment, as history. Historical dated reports
(e.g. `docs/MENU-GATE-AND-PROMPTS-REPORT.md`) still quote 23412 as the
shipped-at-the-time value; they are records of past builds and were not
rewritten.

## Gates

- Base discipline: untouched tree clean-built first, reproduced
  `f6254e79…` byte-for-byte before any edit.
- Fingerprint audit **5/5** · signature audit **PASS** · post-checks **PASS**
  (clean and incremental runs).
- Clean == incremental **byte-identical** (cmp).
- Host suite **162/0** — plainly: it covers the DLS pure functions, not
  this write site; unchanged from base.
- Census **115**, unchanged.
- Extraction diff vs `lspdnx-src-f6254e79.zip`: manifest identical
  (76 entries), **exactly one file differs: `src/dls_mem.cpp`**. All ZIP
  entries verified byte-identical to the built tree; src manifest
  before/after confirms the same single file.

## Hardware rows (one boot closes the standing order)

Boot this candidate, then:

- (a) In a car: hold D-pad Down ~3 s — the "Start Recording / Turn On
  Action Replay" pair must **not** appear.
- (b) On foot: hold D-pad Down ~3 s — the pair must **not** appear.
- (c) Bring `stations.txt`: the line `replay prompts: suppression armed
  pre=<v> post=<v>` must be present (post=1 expected; pre is whatever
  the cell held before the first write).

One clean pass on (a)+(b) closes StarkillerVv's standing order:
the recording prompts are removed from the game whenever the mod is
loaded, in every context.
