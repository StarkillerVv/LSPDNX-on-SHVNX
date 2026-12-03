# RESFIX-T4D3 — Drug Transaction: the buyer is arrestable

**Programme:** LSPDNX resolution-fix programme, Tier-4 rank 4 (T4-D3).
**Base:** `c624f53916d7e41f5bbce55f7991d7804e2416d16d792973355fa419a1ad9b7a`
(RESFIX-S2).
**Candidate:** `526fd9cb73a2511fb7e4d3e6002b1c29442aa278eb6c00176e08361ca7498b8c`
· 1,261,568 B · ModuleId `aedf0e5818768374db61388604b96f7700aa77d9`.
**Source ZIP:** `lspdnx-src-526fd9cb.zip`, SHA-256
`e1b5e31329a17c2ec5f567b9dc56451f192134637bfea23b62b0ad7e70eed40e`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,261,568 B
> is now a **fifteen-way** collision (every candidate since F-10).
> The hash is the only identity.

## Delta vs the `c624f539` ZIP — exactly 1 file

- `src/callouts.cpp` — one action id, two forward declarations, one
  door row, one handler case.

## The fix (Tier-4 spec T4-D3)

The band door offered Arrest for the principal only, and the shared
handler claims `CalloutSubjectPed()` — in the Drug sheet always the
dealer. The buyer, who just bought drugs in front of the officer,
was untouchable at every point of the callout and walked to ambient
life at the designed ending. Built exactly as spec'd, from shipped
machinery only:

- **Row**: in the band block of `CalloutBuildActions`, when the
  door is open, **Arrest Buyer** appears between Arrest and Let Go,
  gated on: the scene is the Drug sheet's shape (A6, slot 1 holding
  the Second role), slot 1's ped exists, is not struck/released,
  and has no ARRESTED custody entry yet (`ChoreoCustodyClaimed`,
  the sheet's own claim test).
- **Verb**: new action id `kCoActArrestBuyer`; its handler calls
  **`CalloutArrestPed(ChoreoSlotPed(s, 1))`** — the same
  ped-parameterised verb the principal's Arrest uses (gate, claim,
  cuffs + hands-up, EV_ARRESTED) — and deliberately does **not**
  end the scene. The claim registers in custody; the sheet
  continues; the final beat still waits on the dealer's claim
  alone.
- Ordering is safe in both directions, per spec: buyer claimed
  first → custody owns him and scene cleanup skips him when the
  dealer's claim ends the scene; dealer claimed first → the scene
  has ended and the row is gone with it.

Named residue (the spec's, not absorbed): after a *degrade*, the
buyer is a Second in a generic A6 stage-0 scene and remains
unarrestable from that page (Batch-1 X-17 class) — T4-D3 covers
the sheet's own designed path only.

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `526fd9cb…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held**.
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. **Drug Transaction**: close in to the final beat — the page now
   shows **Arrest Buyer** beside Arrest. Claim the buyer first: he
   is cuffed and custody-owned, the sheet keeps running; then
   claim the dealer — the scene ends as before, with both men in
   custody. Also check the buyer row disappears once he is claimed.
