# EXTFIX-B6 — Store lifetime edges + mimic catch-up (X-17a/b/c + §2 mimic)

Extended-scan fix programme, build 6 of 7. Theme: records outlive the
session edges they were written under, and a mimicking driver who falls
behind catches up the way PC's does.

## Candidate

- **NRO:** `ea85b69670aa74a3026ea0153b51b56fd515fb2e398c106a8eaf620cd0384f90`
  (FULL SHA-256) · 1,155,072 B · ModuleId `f5215a19c75a27ee585533c0217cd762a5c440ca`
  · badge v0.9.4 · delivered as `~/workspace/lspdnx-ea85b696.nro`
- **Source ZIP:** `~/workspace/lspdnx-src-ea85b696.zip`
  (SHA-256 `bf8b228a0889a3bca5fe48505f51f4057bcf8d3d06512e15fcdf1b0ee3150b43`),
  76 entries — membership identical to the base ZIP, every entry
  byte-identical to the built tree, and rebuilding from the ZIP alone
  in a scratch dir reproduces the delivered NRO byte-for-byte.
- **Base:** production tip `6ad273fcaccb092743160c97725d6880003c779c116296805fad581495774bb6`
  (EXTFIX-B5). The untouched tree was clean-built first and reproduced
  `6ad273fc…` byte-for-byte before any edit.
- **Manifest diff vs the 6ad273fc ZIP — exactly 6 files:**
  `src/ped_menus.cpp`, `src/pullover.cpp`, `src/pullover.h`,
  `src/records.h`, `src/records_computelink.cpp`, `src/selftest.cpp`.
- **Size collision: NONE** — 1,155,072 B matches no previously
  delivered candidate (the recent stack sat at 1,138,688 /
  1,142,784 / 1,146,880 B). Hash-verify before SD copy as always.

## Gates

- Fingerprint audit **5/5** · signature audit **PASS** · post-checks
  **PASS** (all from build.sh, on the clean build and on the
  ZIP-rebuild).
- **Clean == incremental byte-identical** (both `ea85b696…`).
- **Census 116, delta 0** — every new pin is folded into an existing
  battery body: the X-17a/X-17b truth tables extend `RecordsSelfTest()`
  in place, and the catch-up threshold pin extends the existing
  stop-supervision `Check2` in selftest.cpp (the FleeExitGate call).
  No Check/Check1/Check2 call sites added or removed.
- **Host suite 162/0** — plainly: it exercises the pure DLS decision
  functions only; none of B6's records/pullover paths are in its
  scope. Those paths are pinned by the boot battery additions below
  and proven by the hardware rows.

## X-17a — the open vehicle card can no longer flip cars

The card cached a bare VehRec slot index and read it with only a
`used` check; `VehRecSlotFor` recycles slot 0 wholesale when the
24-record cache fills, so under ALPR-sweep pressure the open card
silently became another car's record under the original car's handle
(the one slot-index holder in the tree with no Gate-style defence).

- Selection (the `kClVehList` action) now also captures the plate
  into `CompUi.vehPlate` — the card's subject identity.
- The card read goes through a new accessor, `CompVehRecord`, shaped
  exactly like the person card's `CompSubjRecord` (the Gate D idiom:
  the subject key is re-validated at every read, never a bare cached
  index trusted):
  1. the pure decision `CompVehSlotOk` — the record under the cached
     slot must be used and still carry the plate the card opened on;
  2. the plate↔handle cross-check the audit noted was sitting unused
     beside the slot: while the card's vehicle still exists, its live
     plate must still be the card's plate. The check convicts only on
     a *successful* plate read that differs — a failed read never
     flips the card.
- On any mismatch the card renders its shipped lost-subject state —
  the existing "Vehicle record unavailable" row. No new UI copy.
- **Stated choice:** the owner seed is deliberately NOT part of the
  validation. It legitimately moves under an open card — the G-D1
  binding at selection itself writes it, and a later stop bind can
  move it again — so keying the card on it would flip honest cards.
  The plate is the record's identity key (it is `VehRecFind`'s key);
  that is the "seed" role in the person card's idiom, whose subject
  is keyed by seed the same way.

## X-17b — eviction never takes a live persona's record while a choice exists

`RecEnsure`'s eviction picked the least-recently-touched record with
no pending cases, without ever checking whether a live persona still
holds that seed — a long-session persona could outlive his durable
record, and his later writes landed nowhere (X-17c's root).

- The decision is factored pure as `RecEvictPickIn` (the
  `VehRecFindIn` shape: array + censused seed sets in, slot out).
  `RecEnsure` censuses the two blocking sets once — seeds with a
  pending case (the shipped lock, unchanged) and seeds held by a
  live persona (`used && ready` pool entries, the `RecLivePersona`
  census) — and the pick is:
  - **pass 1:** the LRU record that is neither case-locked nor
    live-held;
  - **pass 2 (forced):** if every case-free record is live-held, the
    LRU case-free record anyway — a full store must not deadlock a
    write — and the take is **logged** to stations.txt:
    `rec evict: live-held seed=<n> (store full)`;
  - **−1** only when every record carries a pending case (the
    shipped refusal; filings still fail clean).
- Ties keep the first record in array order (the shipped strict-<
  discipline — the master's corrected nuance: there is no timestamp
  beyond the touch counter).

## X-17c — RecMirrorStops re-ensures instead of dropping silently

The mirror returned on `RecFind < 0` with no ensure and no log: a
stop counted on the live persona never reached the durable record
once the record had been evicted in between.

- **Chosen: re-ensure** (the B1 X-4 discipline — a write path
  ensures — which the filings in the same file have always
  followed). The mirror carries the live persona itself, so the
  identity is byte-stable: `RecEnsure(seed, gender)`, seed the fresh
  record with the live licence/wanted exactly as `RecFileCitation` /
  `RecFileCharge` seed theirs, then write `timesStopped` on the
  normal path.
- If the store refuses (wall-to-wall pending cases), the drop is
  logged loudly instead: `rec mirror: stops dropped seed=<n>
  (store full)`. Silent loss is the only forbidden outcome, and it
  no longer exists on this path.

## §2 — mimic catch-up at >45 m

Custom Pullover's follow/mimic loops teleport the target to the
officer when separation exceeds 45 m (TrafficStopAssist.cs:451 /
:315). LSPDNX's re-issued drive loop had no catch-up: a mimicking
driver who fell behind trailed forever at the 2.5 m/s creep.

- **Decision (pure, pinned):** `MimicCatchupDue(sep)` — due strictly
  past 45.0 m from the officer **vehicle**, PC's bound; at exactly
  45 m the shipped mimic still owns the car.
- **Where it runs, and why:** inside `StopCpTick` (the CP layer's
  own supervisor), on its **per-tick** beat — not inside the 500 ms
  drive-cadence block. Two facts force this: the stopped
  abandonment in `PulloverTick` is judged per tick, and at road
  speed a 500 ms window can jump the whole bound between cadence
  beats. For the same reason the fix has a disclosed second half in
  `ped_menus.cpp`: the phase-2 abandonment re-measures the distance
  **after** the CP tick for mimic stops only (the tick-top
  measurement predates a same-frame relocation and would convict
  the crossing frame anyway). A mimic car still beyond 45 m after
  the catch-up attempt abandons exactly as shipped; every other
  mode's abandonment is byte-for-byte the shipped behaviour.
- **The landing** (the tow/insurance node-solve class): the probe
  point is the formation point itself (factored into
  `StopMimicPoint`, now the single source the drive cadence also
  issues to — pure refactor, same math); before the formation is
  captured, the probe is 8 m behind the officer vehicle (a
  following spot). `GET_CLOSEST_VEHICLE_NODE_WITH_HEADING` solves
  the road point; the node is accepted only on the officer
  vehicle's level (|dz| ≤ 4.0 m, the tow solve's band value) **and**
  with the landing itself inside 45 m of the officer vehicle — so a
  relocation can never leave the car still separated, nor repeat on
  the next tick. Node miss / no probe falls back to the formation
  point ground-snapped, heading = the officer vehicle's; a solved
  node lands with the road's own heading ("heading consistent with
  the road"). The final guard is the same for both paths: no
  landing is ever applied from beyond the catch-up distance.
- **Application** mirrors the tow relocation recipe:
  `SET_ENTITY_COORDS(…, true)`, heading write, ground-properly,
  forward speed zeroed — each behind its existing probe. The driver
  rides seated in the car; moving the vehicle moves him. `s.cpAt`
  is zeroed so the standing cadence block re-issues the shipped
  mimic from the new spot on the same tick, and the relocation logs
  one line: `cp=mimic catchup`.
- **Untouched:** everything inside 45 m (the shipped mimic is
  byte-for-byte the same behaviour), the follow mode (LSPDNX's
  mimic is the mode the scan censused; PC's follow catch-up has no
  separate LSPDNX surface beyond it), and all placement values —
  the marker's stop range stays 2.0, exactly as shipped.

## Self-test pins added (inside existing battery bodies)

- `RecordsSelfTest`: `RecEvictPickIn` — case-locked LRU never
  taken; live-held true-LRU skipped while a candidate exists;
  forced take lands on the case-free LRU and flags itself;
  wall-of-pending refuses (−1); touch ties keep array order.
  `CompVehSlotOk` — used + plate match passes; recycled plate,
  empty selection, and unused record all refuse.
- selftest.cpp's stop-supervision `Check2`: `MimicCatchupDue(45.1)`
  true, `(45.0)` and `(12.0)` false — the strict bound.

## Hardware rows

- **(a) X-17a:** open a car's record in CompuTeLink, leave the card
  open, and churn enough new vehicles (driving with ALPR running
  does it) to cycle the 24-record cache — the open card must never
  silently become a different car; worst case it shows "Vehicle
  record unavailable" instead of the wrong car's owner/paperwork.
- **(b) X-17b/c:** run a long busy session (many stops, 40+ people):
  people you are actively dealing with keep their durable records —
  stop someone, let the session churn, stop him again: his
  times-stopped count in the computer has kept counting up, never
  reset by an eviction in between.
- **(c) mimic:** start a mimic, then drive off fast and leave the
  driver far behind (>45 m) — he reappears on the road near you
  (`cp=mimic catchup` in stations.txt) and resumes mimicking,
  instead of trailing forever — and the stop does NOT end as
  abandoned while he is catching up.
