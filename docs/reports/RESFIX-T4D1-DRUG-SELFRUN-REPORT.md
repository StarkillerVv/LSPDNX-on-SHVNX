# RESFIX-T4D1 — Drug Transaction: the sheet no longer self-runs unattended

**Programme:** LSPDNX resolution-fix programme, Tier-4 rank 1 (T4-D1).
**Base:** `03d8a965f94a6175817e6bb5dca486ee8c72af5ee966b9204cf057279458c23c`
(RESFIX-F20 — the F-list's tip).
**Candidate:** `141cae53116d5e0cfe083b25ad74cab260bd72a5b5efcffd6037892c063f3456`
· 1,261,568 B · ModuleId `8bbd70b010bca0c48b5c5f63841adfbb082a7496`.
**Source ZIP:** `lspdnx-src-141cae53.zip`, SHA-256
`9ace27c500073cc9123a9d7442dd2a5d3f24180193c4f454cbdb1345f84061d1`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,261,568 B
> is now a **twelve-way** collision (every candidate since F-10).
> The hash is the only identity.

## Delta vs the `03d8a965` ZIP — exactly 1 file

- `src/callouts.cpp` — two data fields in `kChoreoBeatsDrug` + a
  header note.

## The fix (Tier-4 spec T4-D1)

Every Drug beat advanced on timeout (60 s + 10 s + 45 s, all
kAbortSkip): an officer who parked at 20 m and never closed watched
the meet, the exchange and the "deal is done" beat complete on
clocks, and both men then stood hands-up for a minute in front of
nobody. The two **scene rows'** `onTimeout` — beat 0's objective row
and beat 2's objective row (the scene row governs a beat's timeout
answer) — go `kAbortSkip` → **`kAbortDegrade`**:

- Beat 0: no close to 15 m within 60 s → the sheet drops to an
  ordinary A6 stage-0 scene; the meet does not "complete" unwatched.
- Beat 1 keeps Skip (its advance is the 4 s clock; the 10 s timeout
  is a formality).
- Beat 2: no close to 5 m within 45 s → degrade instead of advancing
  into the hands-up tableau. "Let it ride" survives as a real choice
  — stay close and let the deal finish, then use the door — but the
  tableau no longer plays to an absent officer.

**Ending change, stated as the spec states it:** the timered path
*into* beat 3 disappears; beat 3 is reached only by closing. The
claim ending, the Let Go ending and every outcome number are
unchanged.

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `141cae53…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held**.
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Accept **Drug Transaction**, stop ~20 m out and wait: at ~60 s
   the sheet degrades (`choreo degrade sheet=… beat=0` in
   stations.txt) into an ordinary A6 scene — the exchange must NOT
   play out to the hands-up tableau unattended.
2. Normal run: close to <15 m, watch the exchange, close to <5 m —
   beat 3's hands-up tableau and the dealer claim work as before.
