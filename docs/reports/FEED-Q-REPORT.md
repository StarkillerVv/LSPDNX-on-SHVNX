# FEED-Q — the stacking feed queue (arrival bursts stop flooding the minimap)

**Order:** StarkillerVv, 2026-11-15 (~16:45 EST, via the Drawing audit
chat): the feed ticker stacks several boxes over the minimap at the
callout arrive latch — "On scene" plus beat-0 / scene / backup lines
land in the same seconds. Shown three shapes, he said "do the best you
can"; this is the delegated pick, built as spec'd. Slotted after F-1,
the candidate in flight when the order arrived (HINT-ARB was ordered
and retracted in the same window — never built, nothing to unwind).

**Base:** `fcb20f5230941a3c2729cd6e750dcfe4c8c5b2d3bd61bff72486f36abb350208`
(RESFIX-F1).
**Candidate:** `bb8ede0a345f790d2d0dbd75844cbb31f8c9fd8ce53523af06f0bd93d58dd429`
· 1,257,472 B · ModuleId `be0fa3f20166081405dfde3f1c55cf07d7f3fc54`.
**Source ZIP:** `lspdnx-src-bb8ede0a.zip`, SHA-256
`19abbeb00c6bc12d7caae79742426473c8185ca3f8ff9e8b98032997cb30b371`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

Size note: 1,257,472 B is a **new size** — no collision with any
earlier candidate (the 1,253,376 B six-way family is behind us; still
verify by SHA-256 as always).

## Delta vs the `fcb20f52` ZIP — exactly 4 files

- `src/core.h` — the `FeedQueue` ring + `FeedOfferResult` enum +
  `FeedQueueOffer` / `FeedQueueTake` / `FeedQueueTick` declarations.
- `src/core.cpp` — the queue inside the Notify path + the Run-loop
  drain call.
- `src/selftest.cpp` — the ring's boot pin (folded into the existing
  core-predicate battery beside `StationLogSaveDue`; census held).

## The fix, per the spec's four points

1. **Enqueue, drain at ~2 s.** `Notify()` no longer posts directly:
   it offers the line to the ring (`FeedQueueOffer`). `FeedQueueTick`,
   called every frame from `Run()` (station section, beside the log
   drain), takes at most one line per 2,000 ms of game time
   (`FeedQueueTake`) and posts it through the unchanged raw post
   (`FeedPostRaw` — the old `Notify` body verbatim). FIFO order is
   preserved; nothing is lost. The burst at the arrive latch now
   shows one box at a time, ~2 s apart, all lines delivered.
2. **Single-instance lines bypass.** `NotifyStage`, `NotifyMute`,
   `NotifyTone`, `NotifyDoor` are untouched — instant, self-replacing,
   exactly as shipped. A stage/mute/tone press still echoes the frame
   it happens.
3. **Cap 6, drop-oldest, never silent.** The ring holds 6 pending
   lines. On overflow the OLDEST pending line is dropped and
   stations.txt gains `feed queue overflow - dropped oldest:
   '<text>'`. A lone line after a quiet interval (> 2 s since the
   last post, or the first line ever) posts **immediately** — no
   artificial delay.
4. **No call-site changes.** Every `Notify(...)` call in the tree
   keeps its text and pattern. The feed-post **cards** (dispatch
   offer, ID card) are separate BEGIN/END blocks, not Notify lines —
   untouched, still instant.

Two engineering notes, disclosed:

- **Line storage is 256 chars per slot** (6 × 256 B static ring, no
  heap). Feed lines in the tree are short (the longest composed ones
  run ~80 chars); a hypothetical longer line would be clipped at
  255 chars rather than dropped — no shipped line comes close.
- **API-handler posts now land from the Run loop.** A `Notify` from a
  custom-native handler used to post in the handler's context; it now
  enqueues and posts from the main tick within the 2 s cadence —
  same text, same feed, safer context.

The queue's pure ring is pinned in the boot self-test: first line =
post-now; burst = queued FIFO; take refuses before 2,000 ms and
releases the oldest at 2,000 ms; a full ring drops the oldest and
hands its text back for the log note.

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `bb8ede0a…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held** (pins
  folded into an existing Check2 battery; no Check sites added).
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Accept any callout and arrive: the "On scene" line and the
   scene/backup lines that used to stack 4–6 boxes now appear **one
   at a time, ~2 s apart**, every line delivered.
2. Tap D-pad Left / hold D-pad Down while lines are queued: the
   stage / mute / tone lines still appear **instantly** (they bypass
   the queue).
3. A lone notification (e.g. a door lock status is NotifyDoor —
   instant by design; a single custody or records line) posts with
   no delay.
4. stations.txt: during a heavy burst, any line past the 6-pending
   cap is named in a `feed queue overflow - dropped oldest: '…'`
   line — expected to be rare; if it appears in normal play, tell
   me the scene and I'll re-tune the cap/cadence.
