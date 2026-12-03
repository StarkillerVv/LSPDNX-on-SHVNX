# RESFIX-F1 — #88 Prison Transport: the scene ends on the booking

**Programme:** LSPDNX resolution-fix programme, F-1 (rank 1).
**Base:** `8fea8fa132e0be6b626b903f51b371dd4fbeb1efba6d9e22d80760d5770b3960`
(RESFIX-B1).
**Candidate:** `fcb20f5230941a3c2729cd6e750dcfe4c8c5b2d3bd61bff72486f36abb350208`
· 1,253,376 B · ModuleId `79d908f04fb00b42db6675f211efc1783613f1db`.
**Source ZIP:** `lspdnx-src-fcb20f52.zip`, SHA-256
`61a3a4a1b7561b730204db164b4f6f7c542e27857fee6b3b569173d82ef7eb17`,
75 files — the basis ZIP's exact layout, every file byte-identical to the
built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,253,376 B is
> now a **six-way** collision (`3c9814eb` / `185ce45f` / `7ee9e86e` /
> `6f4d8d4c` / `8fea8fa1` / this one). Only the hash tells them apart.

## Delta vs the `8fea8fa1` ZIP — exactly 1 file

- `src/callouts.cpp` — the build comment + dwell-goal removal, the page
  rows, the guard hand-over line, the claim branch, the objective lines,
  the stage-2 booking poll.

## The fix (audit F-1 + correction C-1; PC spec PrisonerTransportRequired.cs)

The convicted path is deleted for A1 v7: **Observe → stage 9 → 20 s
presence dwell → outcome 0** no longer exists for this descriptor (the
`Escort Transport` row and the build's `f[3] = 20000` dwell goal are
gone; `kCoActObserve` itself stays — #20/#59/the TSB family still use it
until their own fixes land).

The scene now plays the PC shape — the callout ends on a system state,
not a timer (PC idiom E-4: ends only when `IsPedInPrison(Suspect)`):

1. **Speak With Guard** — new hand-over line ("Bus threw a fault - he's
   yours, officer. Straight to a station.") and stage 0 → 1.
2. **Take Prisoner** (stage 1 only) — the page Arrest verb through the
   shipped funnel (`CalloutArrestPed` → `CustodyClaim(ped,
   kCustArrested)`). Per C-1 the prisoner spawns hands-up with **no
   custody entry**, so the claim is the officer's own act. On success the
   handler latches stage 2 and does **not** end the scene (the one
   change to the generic `kCoActArrest` handler: the v7 branch ahead of
   the single-subject EndScene). On failure (custody full) the verb
   speaks its refusal and the row stays for a retry.
3. **Deliver + book** — the officer works the shipped custody legs
   (grab/escort, place in his vehicle, drive to a station dropoff, the
   guard/cells hand-over) and `CustodyBookRecord` books the prisoner.
4. **End poll** (scene tick, stage 2 fork ahead of the deadline/abandon
   rules): the booking clears the entry (custody.cpp's
   `CustodyBookRecord` → `CustodyClearEntry`), so **entry-gone-after-
   claim ends the scene, outcome 1**, reason `arrest-verb`. The poll is
   held while the station booking sequence still owns the prisoner
   (`g_book.prisoner == subj && g_book.stage != 0`; stage 0 is custody's
   `kBookIdle`), so the registry release in `CalloutEndScene` never
   clears his walk-in tasks from under the hand-over. (The release's own
   custody guard — peds with a live entry are skipped — covers the
   claimed-but-not-booked window.)

Two deliberate postures, disclosed:

- **Deadline/abandon stand down at stage 2** (the chase fork's doctrine):
  the officer is *supposed* to leave the anchor with the prisoner, so
  the 650 m abandon rule and the 12-minute deadline do not run while the
  custody entry is the scene's clock. Before the claim (stages 0–1) both
  rules run as shipped. Exits at stage 2: the booking, Leave on the
  page, officer death, off-duty.
- **The end poll is the audit's own** (C-1: entry-gone-after-claim). A
  manual release from the Custody page also clears the entry, so a
  release after the claim ends the scene as outcome 1 as well — the
  poll cannot tell a release from a booking with the state the tree
  exposes (the journal's EV_BOOKED has no consumer-side peek). Named
  here rather than engineered around: the transport was the officer's
  to conclude once he took the prisoner.

The end **reason** is `arrest-verb`: the §7 enum is spec-fixed at 41
values and has no booking entry; the scene's resolution is the arrest
verb's completion. The booking itself still writes its own
`custody booked …` line, so stations.txt shows both.

Objective lines follow the stages: "Speak with the transport guard" →
"Take the prisoner from the guard" → "Deliver the prisoner to a
station." The guard, the bus driver and the bus stay dressing; the
registry release handles them at the end as before.

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `fcb20f52…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held** (no pins
  added — the fix is handler/tick logic with no pure seam to pin).
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Accept **Prison Transport**. Speak With Guard → the hand-over line;
   the page now offers **Take Prisoner** (no "Escort Transport" row).
2. Take Prisoner → "Prisoner is yours - deliver him to a station." The
   callout does **not** end. Escort him, place him in your car, drive
   to any station dropoff and complete the hand-over booking.
3. On the booking, the callout ends: stations.txt carries
   `callout end 'Prison Transport' reason=arrest-verb outcome 1` next
   to the `custody booked …` line.
4. Regression check on the old path: standing beside the bus for any
   length of time now ends nothing.
