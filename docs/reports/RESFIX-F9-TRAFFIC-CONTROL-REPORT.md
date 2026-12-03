# RESFIX-F9 — #43 Traffic Control After Crash: the tow ends it, not the stand

**Programme:** LSPDNX resolution-fix programme, F-9 (rank 9).
**Base:** `aa0baf7607f955bda438ba091f48eba37c29d7cccd615a3d6b9b1dc6198d35e3`
(RESFIX-F8).
**Candidate:** `8eeaec5f6fd2dfc714631e2ee9e4ae14d5546c78a01533546411a4a37845aa33`
· 1,257,472 B · ModuleId `dbf5cfc379c1aaca704cd93ea596c195ff1b3000`.
**Source ZIP:** `lspdnx-src-8eeaec5f.zip`, SHA-256
`79baaf771f1b77769cfe5fcd24483b52575fad72b808f8b61f66859f8bb572a9`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,257,472 B
> is now a **nine-way** collision (every candidate since FEED-Q).
> The hash is the only identity.

## Delta vs the `aa0baf76` ZIP — exactly 1 file

- `src/callouts.cpp` — the tow-completion gate, the dwell term, the
  build's dwell goal, the EndDuty outcome, the objective line.

## The fix (audit F-9)

#43's endings were a 45 s presence dwell (stand near the wreck, get
paid) and an End Traffic Duty verb that paid outcome 0 on the press.
Both are replaced by the scene's actual business:

- **The tow ends the scene.** `CalloutTowTick`'s completion gate —
  the list that closes a scene when its tow attaches (A4 v5 /
  A6 v3 / A3 v2) — gains **A5 v0**. The officer works the scene as
  shipped (Speak With Driver → Breathalyzer / Call Tow, the duty
  props, the crash driver directing traffic), calls the tow, and
  when the truck hooks the wreck the scene ends: outcome 0,
  `reason=tow-complete`.
- **The presence dwell stops being an ending for v0.** The dwell
  block's A5 term narrows to v1/v2 (they keep standing there until
  F-10/F-11 re-point their timers), and the build no longer sets
  v0's `f[3]` dwell goal. The objective line drops the countdown
  for v0: "Direct traffic until the wreck is towed".
- **End Traffic Duty is the honest manual exit:** it joins the
  speed trap at **outcome 3** (the handler's own precedent — duty
  stood down, no code-4 card), instead of paying outcome 0 over a
  wreck still on the road.

The audit's ini note stands as recorded: `TrafficControlDurationSeconds=80`
acquits a timed-duty *shape* for this descriptor, not presence
completion — the fix does not rely on it; the scene's life while the
officer works it is the props + the driver's direction work, as
shipped, and its clock is the tow truck.

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `8eeaec5f…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held**.
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Accept **Traffic Control After Crash**: standing at the scene
   past 45 s now ends nothing (no countdown in the objective).
2. Speak With Driver → **Call Tow**: when the truck hooks the
   wreck, the callout ends —
   `callout end 'Traffic Control After Crash' reason=tow-complete
   outcome 0`.
3. **End Traffic Duty** before the tow: the call closes at
   outcome 3 (stood down), not outcome 0.
