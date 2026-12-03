# PFIX-2 — PF-2: ped-gone grace + booking (gone is not fled)

**Programme:** LSPDNX pursuit-endings audit fix chain (PF), fix PF-2
(audit §5; P-P4 §2 build note folded in).
**Base:** `b15176f3a8e1009e8796ab8e71dabf3c2195b62f6feccc6f79041eb78f8100ec`
(PFIX-1; reproduced byte-for-byte before the first edit).
**Candidate:** `f79af2733c7dc5eabd6d58e6bd36eb9d45a0b048e84cfbe336612af396102a7e`
· 1,359,872 B · ModuleId `663e4b61397d366244dea43b240f5b2e2e489de2`.
**Source ZIP:** `lspdnx-src-f79af273.zip`, SHA-256
`920a663960c6b27d46db7b68e8ac689d8d7c6b8656c03cd8e94532611dfd3d71` —
every file verified byte-identical to the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.**
> 1,359,872 B is now a **three-way** collision (`3f830eab` /
> `b15176f3` / this one). Only the hash tells them apart.

## Delta vs the PFIX-1 tree — exactly 1 file

- `src/backup_pursuit.cpp` — the `goneSince` stamp in
  `PursuitSuspect`; the two-beat confirmation at the Pass-1
  ped-gone gate; the Pass-3 skip for stamped suspects;
  `PursuitFileSuspectEnding` takes the PF-0 reason and skips the
  wanted write on the ped-gone path.

## The defect (convicted)

The ped-gone resolve fired on **first observation** of handle
invalidity — no grace of any kind — and filed the **full escape
package** (wanted write + session and durable lost) for a
disappearance nobody witnessed as an escape. The callout side
separates *gone* from *fled* everywhere (stage 21/22 gone book no
wanted write; the choreo vanish books outcome 0 with the card);
PC frees a non-existent suspect silently. This was the one place
the tree conflated them.

## The fix — two tiers

**Grace.** On first observation of non-existence the suspect is
stamped (`goneSince`, following the struct's existing stamp
pattern — `stillSince`, `boxedSince`, `slowSince`) and **not**
resolved. He resolves only when a later beat — one full beat on,
≥ 500 ms — still finds him gone: the tree's own two-beat
confirmation. A transient handle invalidity (one beat of
streaming churn) can no longer end a pursuit or file a record.
The stamp clears the moment the ped exists again. The stamp beat
skips that suspect's custody/death/bailed gates by construction,
and Pass 1 runs first on the confirming beat too, so no false
Arrested or Dead can slip in ahead of the delayed resolve
(P-P4 §2.4). Pass 3 also skips stamped suspects, so on a
ped+vehicle double-loss the vehicle-gone leg cannot bail a man
who no longer exists and post "Suspect bailing on foot!" for
him (the P-P4 §2.4 build note).

**Booking.** A confirmed vanish still resolves **Lost** for the
mailbox, the feed and the session count — the pursuit did lose
him — but `PursuitFileSuspectEnding` now receives the PF-0
reason and skips the **wanted write** when the reason is
`ped-gone`. The wanted flag belongs to a witnessed escape
(`no-visual`), not to an engine disappearance. The durable
outcome is unchanged (Lost still counts a durable lost — the
pursuit lost him; only the persona wanted flag is withheld).

Whether the engine actually despawns pursuit peds at range on
hardware is held by the audit — the fix does not depend on it:
the path had no guard, and both tiers are code-side.

## Gates

- Base `b15176f3` reproduced byte-for-byte before editing.
- Fingerprint audit 5/5; signature audit PASS; post-build checks
  PASS.
- Clean build == incremental build, byte-identical
  (`f79af273…` both ways).
- Host suite **182 passed, 0 failed**.
- Self-test census held (no Check call sites added/removed).
  Headline unchanged.

## Hardware rows (StarkillerVv's verdicts)

1. Force a suspect despawn at point blank (drive-off cleanup /
   streamed-out ped): **no instant ending, no wanted flag** —
   one beat later the pursuit resolves him Lost with
   `reason=ped-gone` in stations.txt, and his record carries
   no wanted write.
2. A genuine no-visual escape (30 s beyond 150 m) still files
   the wanted flag exactly as before (`reason=no-visual`).
3. On a ped+vehicle double-loss, no "Suspect bailing on foot!"
   line posts for the vanished man.
