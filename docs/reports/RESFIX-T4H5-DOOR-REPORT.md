# RESFIX-T4H5 — The verb door opens on the release / move-in beat

**Programme:** LSPDNX resolution-fix programme, Tier-4 rank 6 (T4-H5).
**Base:** `dbedbf3473d670c9b0275748f204a8b96ea4a94995588f2ebbde601ce9628dd7`
(RESFIX-T4H1-S1).
**Candidate:** `306c0ff221fe26b5a84053bd42e3cd50bb4d0a680efe0a3213289c927021f78f`
· 1,261,568 B · ModuleId `846ce735247f9798b0b8ba3428ab86aef937127b`.
**Source ZIP:** `lspdnx-src-306c0ff2.zip`, SHA-256
`5dd9ff282aef7b7a75e9f62123113dbdcc316de9ad305278bbd6f369ae9d67ac`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,261,568 B
> is now a **seventeen-way** collision (every candidate since F-10).
> The hash is the only identity.

## Delta vs the `dbedbf34` ZIP — exactly 1 file

- `src/callouts.cpp` — one condition in the band block of
  `CalloutBuildActions`.

## The fix (Tier-4 spec T4-H5)

The door's ReleaseSlot term can never fire for the principal (the
only ReleaseSlot row in either sheet frees the hostage), so the
door was final-beat-only in practice: through beats 0–3 there was
**no mid-sheet arrest at any range** — the officer could not claim
the taker even standing on top of him while he aimed (beat 1) or
had just released the hostage (beat 3). The fix is the spec's one
condition — **not** the ReleaseSlot route:

```cpp
door = s.beatIdx + 2 >= sh.beatCount;   // was: + 1
```

The door now opens on the sheet's last **two** beats — Hostage
beat 3 (the release: the taker has given up his leverage) and Drug
beat 2 ("move in"). The ReleaseSlot route stays rejected for the
spec's mechanical reason: releasing slot 0 makes `ChoreoIssueRow`
skip the principal's own later rows and would strip his final-beat
hands-up row. The widening has no such side effect: the taker
keeps every row, and a claim during beat 3 simply registers the
ARRESTED entry early — beat 4's custody-claim advance is then
already satisfied and fires on its first tick, the sheet completes,
and the sweep owns the ending exactly as for a final-beat claim.

**Endings changed: none** — only *when* a claim can land. (The
T4-D3 Arrest Buyer row rides the same door, so it too is available
one beat earlier on the Drug sheet — the spec's door definition,
unchanged.)

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `306c0ff2…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held**.
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. **Hostage Situation**: at beat 3 (the release), the page now
   offers **Arrest** — claim the taker during the release itself;
   the sheet should complete immediately into the sweep's ending
   instead of waiting out the beat.
2. **Drug Transaction**: the door (Arrest / Arrest Buyer / Let Go)
   is available from beat 2 ("move in") onward.
