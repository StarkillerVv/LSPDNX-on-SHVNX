# BLIP-DUTYCAR-56 — duty-car blip sprite 57 → 56

**Candidate:** `a318a62be2c1d5d709606898588ccbd2eb0933f061143bb16162aff4af8073bb`
· 1,167,360 B · ModuleId `331c03a37f6b559ee42c0040f855e39e7149a3a8` · badge v0.9.4
· stacked on `0209ead839ad85a813cde17fc719dab8988c7aa32e9f77b7a106a177f33dc96e`

⚠ **Size collision:** 1,167,360 B is the SAME size as the base
`0209ead8` (a two-way collision at this size among delivered
candidates) — SHA-256 is the only distinguisher. Verify the hash
before copying to SD.

## The change (his pick, 2026-11-14 15:12)

The officer's duty-car blip — the mark on his own car while he is
on duty and on foot (blip-variety row N3, `DutyCarBlipTick`) —
wore sprite **57** (RADAR_TRACE_COP_PLAYER). It now wears sprite
**56** (COP_PATROL), his number.

Exactly one file changed: `src/menu.cpp`, one call site:

```cpp
BlipSetSprite(g_dutyCarBlip, 56); // COP_PATROL (his pick
// 2026-11-14, was 57 RADAR_TRACE_COP_PLAYER; shares the
// sprite with the K9 handler's mark by his choice)
```

Everything else about the mark is as shipped: colour 3, lifetime
(created/removed on the duty-lock tick's transitions only, rides
the locked duty vehicle, swap re-marks the new car), range, and
the first-use readback proof — `BlipSetSprite` still routes
through `BlipVerifySprite`, so the first time the mark is created
each session, stations.txt logs `blip sprite 56 ok` (or a
MISMATCH line if the game disagrees).

**Sprite sharing, noted as ordered:** sprite 56 is also the K9
handler unit's mark (`backup_pursuit.cpp`, COP_PATROL). The duty
car and a K9 handler now wear the same icon. That is his pick,
left as-is deliberately.

## Binary delta

The delivered NRO differs from the base NRO in exactly **21
bytes**: the 20-byte ModuleId stamp (which hashes the file) and
the single sprite immediate in the compiled call. Nothing else
moved.

## Gates

- Base discipline: untouched tree clean-built first, reproduced
  `0209ead8…` byte-for-byte before any edit.
- Fingerprint audit **5/5** · signature audit **PASS** ·
  post-build checks **PASS** (clean and incremental runs).
- **Clean == incremental byte-identical** (`a318a62b…` both ways).
- Host suite **162 passed / 0 failed** — plainly: the host suite
  covers the pure DLS decision functions only; this change lives
  in menu.cpp and is pinned by the boot battery's sprite readback
  line and proven by the hardware row below.
- Boot self-test census **116** (Check 9 / Check1 10 / Check2 97),
  delta 0 — no self-test bodies touched, none needed for a
  one-constant change.
- Manifest diff vs the `0209ead8` source ZIP: **exactly 1 file**
  (`src/menu.cpp`); membership identical (76 files).
- Rebuilding from the delivered source ZIP alone reproduces the
  delivered NRO byte-for-byte (scratch-dir verified).

## Deliverables

- NRO: `~/workspace/lspdnx-a318a62b.nro` —
  SHA-256 `a318a62be2c1d5d709606898588ccbd2eb0933f061143bb16162aff4af8073bb`
- Source ZIP: `~/workspace/lspdnx-src-a318a62b.zip` —
  SHA-256 `24b04424db9c527080b0ffc9577951ef435251233aaec0b18fe736a7f394d0cc`

## Hardware row

Go on duty, step out of your car on foot — your car's map blip
is the 56 icon (COP_PATROL), and stations.txt logs
`blip sprite 56 ok`.
