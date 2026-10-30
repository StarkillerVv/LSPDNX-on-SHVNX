# Audio probe prep — R2b (ON HOLD, queued after Pursuit)

Status (2026-10-19, side chat): **thinking only — no build.**
Queue stands: Callouts → Backup → Pursuit → **Audio probe**.
Pursuit sits after Backup structurally (it joins on Backup's unit
pipeline), so the probe waits for both. This doc is the offline
work that can be done without spending a hardware cycle: when the
probe is unheld, it builds in one session from §4.

## 1. The question

Can code running inside the GTA process open its own **audout**
session alongside the game's **audren** renderer and play a short
wav off the SD — cued, one-shot, on foot and in car — so PR's 160
scanner clips (and LSPDFR's compositional fragments later) become
Dispatch/Backup event audio? If yes, the player becomes an LSPDNX
subsystem behind thin custom natives (handlers queue, the tick
plays — same rule as the rest of the API layer). If no, fall back
to R1 (custom SFX bank via the radio toolchain) or R2 (ask Bap
for a host-side audio API) with the failure code as evidence.

## 2. Offline verdicts (checked 2026-10-19, no hardware)

- **Service access is NOT blocked — dead offline.** `hactool` on
  the stock `main.npdm` (title 0100b00b51230000): the Service
  Access Control list contains **audout:u, audren:u and audin:u**.
  The game process is allowed to connect to audout:u. The fear
  that the SAC would refuse the session is unfounded.
- **The SVC allowlist is sufficient for raw IPC + playback.**
  Allowed: ConnectToNamedPort 0x1F, SendSyncRequest 0x21 (+Light
  0x20, +WithUserBuffer 0x22), CreateThread 0x08 / StartThread
  0x09, WaitSynchronization 0x18, CreateTransferMemory 0x15,
  MapSharedMemory 0x13, CloseHandle 0x16, GetSystemTick 0x1E,
  SleepThread 0x0B. **Not** allowed: CreateSession 0x40,
  CreateEvent, ReplyAndReceive — none are needed client-side:
  `sm:` returns service session handles inside IPC responses,
  and audout's buffer event handle arrives the same way.
- **A SHVNX plugin has no services of its own.** Plugins are
  freestanding (-nostdlib, no libnx/nn); the whole API surface is
  invoke / WAIT / registerNative / scriptSaveFile / scriptReadFile
  via the host. So libnx's `audoutInitialize()` is not callable —
  the probe must speak **raw CMIF IPC by hand** over
  ConnectToNamedPort("sm:") → GetServiceHandle("audout:u").
  Precedent that a plugin may issue SVCs directly: lspdnx's
  `svc.s` runs svc 0x6 (QueryMemory) in-process, hardware-proven
  across the Route B line. Command IDs / protocol flavour
  (CMIF vs TIPC on this firmware) get pinned from libnx's
  audout.c at build time — not guessed here.
- **The game renders through audren, not audout** (both service
  names exist in the SDK elf; GTA's nn audio stack is the
  renderer). The one genuinely open unknown is therefore narrow:
  **device-sink coexistence** — whether the audio server lets an
  audout device session open and play while the same process
  holds an audren device sink. That is exactly what stage P1
  measures, and its Result code is the verdict either way.
- **Self Radio NX proves the thread shape, not this route.**
  subsdk4 streams WAV→PCM on its own thread gated to the game
  audio clock — but into the game's own RADIO_19_USER pipeline,
  never audout. In-process thread + PCM streaming works on this
  title; the audout session itself remains unproven.
- **Clip reality check (PR set, measured):** 160 wavs, 32 kHz
  mono 16-bit; median 40 KB, mean 79 KB, max 541 KB (~8.5 s);
  96/160 ≤ 64 KiB, 58 ≤ 32 KiB. audout wants **48 kHz stereo
  Int16, 0x1000-aligned buffers** — the player resamples
  32→48 kHz (×1.5) and duplicates mono→stereo. A 2 s clip is
  ~384 KB of PCM: double-buffering fits the 2 MiB plugin BSS,
  longer clips stream through audout's buffer queue in chunks.
- **File-read cap is ambiguous — probe tests it.** SHVNX docs
  say script files cap at 64 KiB; the host's write path hard-
  codes 65536, but its read path only checks file size against
  the caller's capacity. Whether scriptReadFile can pull a
  123 KB wav in one call is a P2 side-test, not an assumption.
  If the cap is real for reads, production clips need
  transcoding down (16 kHz mono halves them) or segmentation;
  the probe clip stays under 64 KiB either way.

## 3. Non-goals / rejected shapes (carried from PR-OVERHAUL-PATCH)

Scanner-as-radio-station (continuous stream, no cueing, silent
on foot) · any WAIT or file I/O inside a custom-native handler ·
touching the game's audren session · an npdm edit (the stock
npdm already grants everything above — a changed npdm would
also break the Self Radio FS-bit situation for no gain).

## 4. Probe stages (build when unheld; one NRO, hello-class)

Log every step's Result as hex to `settings/` via scriptSaveFile
(`audioprobe-result.txt`, plugin id `audioprobe`); each stage
runs only if the previous passed, and the file says which stage
stopped and why. ModuleId auto-stamped like every plugin here.

- **P0 — offline.** Done: this doc (§2).
- **P1 — session only.** sm: → audout:u handle → OpenAudioOut
  (default device, 48000 Hz, 2 ch) → log state → Stop/Close.
  No buffers, no sound. Then 2 min of normal play: engine,
  radio, sirens must be untouched. *Open failing with a
  device/resource Result while the game plays = R2b dead in
  plugin form; the code goes to the R1/R2 decision.*
- **P2 — generated tone.** Start → append one 0.5 s 880 Hz tone
  (generated in BSS, page-aligned static buffers ×2) → poll
  GetReleasedBuffers with WAIT(0) + deadline (never an unbounded
  block on the cooperative fiber) → GetPlayedSampleCount → Stop.
  Side-test: scriptReadFile a >64 KiB file, log bytesRead.
- **P3 — one real clip.** A PR wav ≤ 64 KiB placed in settings/;
  minimal WAV parser (PCM16 only, reject anything else with a
  logged code), resample 32→48 kHz, mono→stereo, play once
  while on foot. An audible dispatch phrase over live game
  audio = **R2b PASS**.
- **P4 — design only, separate go-ahead.** Player subsystem:
  clip table + queue, provider-vs-in-core placement, volume
  behaviour next to game audio, transcode/segmentation pipeline
  for the 64 clips over the read cap (if real), Dispatch/Backup
  event hooks. No P4 code in the probe build.

## 5. Risks pinned for build time

Raw-IPC framing must preserve x18 / TPIDR_EL0 (the host fiber
rule — the DLS svc.s stub is the template) · thread creation
from a plugin is unproven (P1/P2 first attempt stays on the
ScriptMain fiber with polled waits; a real svcCreateThread
worker is a P2 variant only if polling starves playback) ·
buffer memory must be page-aligned and immovable for the
audout session's life · priority/core for any worker stay
inside the npdm's allowed 28–59 / CPU 0–2.
