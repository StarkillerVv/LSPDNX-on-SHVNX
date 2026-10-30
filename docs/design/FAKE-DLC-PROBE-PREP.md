# FAKE-DLC PROBE — PREP (thinking only, NOT queued, NOT built)

Written 2026-10-20 after StarkillerVv's main-chat exploration
(13:14–13:43 UTC): subsdk that "could map a false dlc", benefits vs
regular DLC, audio + logo/UI textures in the same pipe, and why no
RPF building is needed. This doc is prep only — same status as
AUDIO-PROBE-PREP.md. Nothing here is scheduled or built until he
calls it.

## The idea (his words, mechanism as discussed)

A boot module (exlaunch subsdk, mgprobe-pattern throwaway) hooks the
game's file layer for exactly one path —
`dlcpacks:/patchday17ng/dlc.rpf` — and serves a **virtual RPF7 byte
stream**:

- Directory ranges → generated in memory at boot by scanning a loose
  folder on the SD.
- File ranges → served straight from the loose file that occupies
  that range in the virtual layout.

The game's own DLC pipeline parses it as a real pack and does the
catalog registration itself (ped variation / props / textures). No
RPF is ever built; the directory is recomputed every boot, so editing
one loose file + reboot is the whole iteration loop.

## Why patchday17ng

- `dlcpacks:/patchday17ng/` is already in the stock dlclist
  (verified, police-dlc/INTAKE.md) — no dlclist edit.
- It is the slot he already chose for the police DLC (2026-10-19),
  so a probe verdict transfers directly to the real pack decision.
- Fallback is proven and untouched: the patchday2ng-template real
  RPF route (native LEVEL_PACK/CCS registration, overlay="true",
  hardware-confirmed). If the probe fails, that route stands and
  nothing was lost.

## Probe payload — deliberately NOT production content

Default payload contains **no EUP files and nothing from the 5 held
police-DLC sources** (his 2026-10-19 order: files downloaded, no
merge/patch until he says so — a probe must not smuggle that lift in
through the back door):

1. **One tiny test texture dictionary** (.ytd→.ntd, authored for the
   probe, e.g. a marked test badge) referenced by a minimal
   content/setup pair — visible in game = the pipe works end to end.
2. Request logging only (below).

Optional second payload, ONLY on his explicit word: one single EUP
component set, to prove ped-variation registration specifically.
That is a separate decision from proving the file pipe.

## What the probe must answer (pass/fail, in order)

1. **Hook timing** — module live before DLC enumeration; game boots
   to menu with the module installed and the virtual pack present.
2. **Parse** — game requests the virtual directory, then the payload
   file ranges; the test texture is visible in game.
3. **Registration** — the pack's content registers (not merely
   mounts): the texture is reachable through the normal streamed
   path, not just readable.
4. **Request log** — every file request logged hit/miss with range;
   a deliberate miss (rename one loose file) logs cleanly and the
   game degrades instead of hanging.
5. **Performance** — boot time vs stock, and a drive/streaming pass
   watching for hitching (the Houston-fleet lesson: this port
   punishes streaming overhead). Hook must be a thin passthrough;
   any measurable hitch = fail, not "acceptable".
6. **Fail-safe** — module removed or config-off = byte-stock boot,
   no residue. A bug here fails at launch, so this gate is not
   optional.

Kill criteria: any boot failure attributable to the hook, any
streaming hitch in (5), or registration requiring catalog
reimplementation (that was the 9/10 route already rejected in chat
2026-10-20 13:15 — the whole point is the game registers it).

## Known work / risks (from the 13:15–13:43 discussion, unchanged)

- Finding the right file-layer functions in the decompiled main is
  the bulk of the work (~7/10 overall grade given in chat).
- Boot-critical: exlaunch modules run early enough; a defect fails
  at launch, not in a menu.
- RPF7 format is known territory (CodeWalker / carpack work).

## Audio — explicitly OUT of this spec

He raised adding audio in the same pass (2026-10-20 13:24). The
route discussed (registered .awc/REL audio through the DLC pipeline,
played by the game itself) is different from the held audio probe,
but **his audio hold stands**: no audio payload, no audio test in
this probe unless he explicitly adds it. If he does, it is one bank,
one sound, one native call — nothing more.

## Decision he actually has to make

One question, from the chat: **how many times will this content be
touched?** Build-once-and-freeze → regular DLC wins (already proven).
Iterate/trim over weeks (the "too much outfit" concern: L&O alone is
4,209 component files) → the fake DLC pays for itself in skipped
repacks and folder-level trimming. The probe is only worth building
if the answer is the second one.
