# Pullover block while driving to a dispatch callout — Report

**Candidate `7adccec6`** — SHA-256
`7adccec675f7fca3866f12891ee49d93ec2a56c855872cb0c9ecf7c3016956cd`,
1,241,088 B, ModuleId `a3086477…`. Base `65070a5c` (reproduced
byte-for-byte before editing).

**Order (2026-11-15 13:23, StarkillerVv):** "prevent pullover when
dispatch call initiated and driving to it." Built literally.

## The gate

New predicate `CalloutEnRoute()` (`src/callouts.h` declared,
`src/callouts.cpp` defined, beside `CalloutPageAvailable()`):

```cpp
bool CalloutEnRoute() {
    return g_co.state == kCoActive && g_co.scene.used &&
           !g_co.scene.arrived;
}
```

It reads the callout scene's own flags — no new tracker, no new
state. The lifecycle it reads (verified in source):

- **Accept** (`CalloutAccept`): `s = CalloutScene{}; s.used = true;`
  then `g_co.state = kCoActive;` — `arrived` is false by the funnel
  reset. Initiated = accepted, so an unaccepted offer (`kCoOffer`,
  dispatch card up) does **not** block.
- **Arrive latch** (`CalloutSceneTick500`): `s.arrived = true` at
  <25 m from the anchor. `arrived` is never cleared while the scene
  lives (no `arrived = false` anywhere except the accept funnel
  reset), so the block lifts exactly once, at arrival, and stays
  lifted for the scene's life.
- **End** (`CalloutEndScene`): scene reset, `used` false,
  state back to `kCoIdle`.

## Where it sits — both StopBegin entry points gated

There are exactly two `StopBegin` call sites in the tree; both are
gated:

1. **Auto-pullover initiation** (`src/ped_menus.cpp`, idle branch,
   phase 0) — the main path. `!CalloutEnRoute()` is a new term in
   the `ctx` conjunction, beside the universal siren-sounding gate
   (2026-11-13). While a callout is live and unarrived, `ctx` is
   false, so `s.windowUntil = 0` and the tick returns: a horn tap
   or siren blip opens no window and latches nothing. The gesture
   is consumed by the edge tracking above `ctx` (`sirenEdge` /
   `prevSiren`), so it cannot carry over and fire when the block
   lifts at arrival — the same discipline the sounding gate
   already relies on.
2. **Checkpoint detain** (`src/traffic_manager.cpp`,
   `ChkDetainPress()`) — the second entry point. A deliberate
   Detain press is refused outright at the top of the function,
   with a line: `Notify("Checkpoint - callout en route")`. In
   practice the officer is on foot at his checkpoint when he can
   press this, so this is belt-and-braces beside the auto-pullover
   gate; the refusal keeps the initiation surface closed whole.

## What did NOT change

- **A stop already live** when a callout is accepted is untouched.
  The gate sits at the two initiation sites only; nothing in the
  stop's supervision (`PulloverTick` active branch, the siren-off
  cancel, `StopEnd`) reads the callout state. A live stop runs its
  course, including its siren-off cancel.
- **The siren-sounding rule** (2026-11-13) is untouched: a stop
  still starts only while the siren is sounding (engaged + not
  muted) in both DLS modes. The new gate is an additional term on
  top of it, not a replacement.
- **Target-agnostic interaction menus** are untouched: the Vehicle
  page, Stop The Ped, and the Traffic Stop page on walk-up bind
  contacts as before — they never start a formal stop by
  themselves, and no contact/menu code reads the new predicate.
- **No callout behaviour changed**: no scene flag, deadline,
  abandon rule, blip, or choreo line was touched. The predicate
  is a pure read of the scene's existing flags.
- **No host-suite or self-test change**: the host suite extracts
  pure functions from `src/dls_mem.cpp` only (DLS decision
  functions), and this gate is a three-field state read whose
  risk is in the wiring, not in a pure computation — no battery
  can test the wiring. No self-test pin was added either: no
  callout is live at boot, so the only boot-time pin would assert
  the trivially-false case. Census and host suite are held, not
  grown.

## Gates

- Fingerprint audit: 5/5 sites equal in source, profile and game
  binary.
- Signature audit: PASS (9 settings x 20 colors unmask exactly to
  `kDlsFleet`; model→setting map consistent).
- Post-checks: PASS.
- Clean == incremental: byte-identical (SHA-256 `7adccec6…` both).
- Self-test census: **129 held** (no Check sites added/removed).
- Host suite: **182/0 held** (nothing removed/weakened).
- Diff vs base `65070a5c`: exactly 4 files — `src/callouts.h`,
  `src/callouts.cpp`, `src/ped_menus.cpp`,
  `src/traffic_manager.cpp`.

## Size note

1,241,088 B — the **same size as base `65070a5c`**. Verify by
SHA-256 before booting (`7adccec6…`, ModuleId `a3086477…`).

## Hardware rows

1. Accept a callout (manager or dispatch card), drive to it with
   the siren sounding — no traffic stop starts, no matter how
   many cars you pass or how many times you tap the horn. The
   window never opens.
2. Arrive on scene (inside 25 m) — the block lifts; a stop starts
   again as before with the siren sounding.
3. A stop live before accepting a callout is unaffected — it runs
   to its normal end, including a siren-off cancel.
4. An unaccepted offer (dispatch card up, not yet accepted) does
   not block a stop — the block starts at accept.
5. Send `stations.txt` if anything in rows 1–4 behaves otherwise.

## Deliverables

- NRO: `~/workspace/lspdnx-7adccec6.nro`
  (SHA-256 `7adccec675f7fca3866f12891ee49d93ec2a56c855872cb0c9ecf7c3016956cd`)
- Source ZIP: `~/workspace/lspdnx-src-7adccec6.zip` (75 files,
  SHA-256 `7fdeb98a5c734d373b2e265a51134d1df4c655f9deeacaba3587d7f97b737b85`,
  verified byte-identical to the tree)
- This report: `~/workspace/lspdnx-rewrite/docs/PULLOVER-BLOCK-ENROUTE-REPORT.md`
  (+ root copy `~/workspace/PULLOVER-BLOCK-ENROUTE-REPORT.md`)
