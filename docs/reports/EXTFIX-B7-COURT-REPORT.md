# EXTFIX-B7 — Records & Court Consequences (extended-scan fix programme, build 7 of 7, FINAL)

**Candidate:** `911233d572ea43cdf671ca06bcb24e31e072312061011ea56b4b442fad8527c8`
**Size:** 1,163,264 B · **ModuleId:** `662f79632bc863f98dfc013a8d9ffad354cd0f1f` · **Badge:** v0.9.4
**Base:** `ea85b69670aa74a3026ea0153b51b56fd515fb2e398c106a8eaf620cd0384f90` (B6) — clean-built untouched and reproduced byte-for-byte before any edit.
**Size collision: NONE** — 1,163,264 B matches no previously delivered NRO (recent line: 1,138,688 / 1,142,784 / 1,146,880 / 1,155,072 B). SHA-256 is still the identity — verify before copying to SD.
**Source ZIP:** `lspdnx-src-911233d5.zip`, SHA-256 `7b68cc67c06e39483902926aa897f23ff358fff659af587e0de8078048bdea23` — 76 entries, same membership as the B6 ZIP, every entry byte-identical to the built tree; **rebuilding from the ZIP alone reproduces the delivered NRO byte-for-byte** (verified in a scratch dir).

**Manifest diff vs the ea85b696 ZIP — exactly 8 files:** `src/records.h`, `src/records_computelink.cpp`, `src/custody.cpp`, `src/core.cpp`, `src/pullover.cpp`, `src/tools.cpp`, `src/compulite_tables.h`, `tools/gen_compulite_tables.py`.

**Gates:** fingerprint 5/5 · signature PASS · post-checks PASS · clean == incremental byte-identical · host suite **162/0** (plainly: the host suite covers the pure DLS decision functions only — B7's paths are pinned by the boot battery and proven by the hardware rows below) · census **116, delta 0** (every B7 pin lives inside the existing `RecordsSelfTest` body). Out-of-scope seams untouched as ordered: C-P2-4 (transport commit) and C-P2-5 (keeper window) are exactly as shipped; the only `custody.cpp` changes are Decision 1's increment gate and its census call.

Theme: a record has consequences that persist, expire in play time, and weigh on the next verdict. The four items are StarkillerVv's picks of 2026-11-14 (Decisions 1, 2, 3 as amended, 6); his words govern.

---

## Decision 1 — Booking counts only with a criminal charge (X-15 / C-P2-2)

*"Only count it when at least one charge is filed."*

`CustodyBookRecord` (custody.cpp) already computed `CustodyHasCharge(seed)` — but only *after* incrementing. The census now runs first, and the saturating `arrests + 1` lands only when it answers true. Everything else about booking is byte-for-byte the shipped flow: the record is still ensured, the save still runs, the journal entry, feed lines ("booked" / "No charges on file…"), guard handover and walk-in all proceed either way. Only the durable count is conditional.

The census is factored pure with the records — `RecChargeCaseCountIn(arr, cap, seed)` counts the person's LXP8 **charge cases (kind 1), any state** (pending counts: the charge is filed, which is his test — "at least one charge is filed"). Citations (kind 0) never qualify; they are the separate traffic-ticket track. `CustodyHasCharge` is now a one-line call into it, and the boot battery pins the census (charge-only counting, seed separation, seed 0).

## Decision 2 — Suspensions and revocations expire in play time

*"Expire in play time — 1 month = 10 minutes played."*

**The play clock.** `g_playClockSec` accumulates *played* seconds from `GET_GAME_TIMER` deltas in a new `PlayClockTick`, called once per `Run()` iteration after the pause-menu gate. The game timer is the "actually playing" test: it freezes while the pause menu is up (that path never reaches the tick), across loading, and through the MP transition — none of those count. A single delta over 1 s is treated as a seam (load/teleport/session edge) and dropped whole rather than counted. 1 month = **600 played seconds** (`kSuspMonthPlaySec`); a 12-month term is 2 hours of play, 24 months is 4 hours, however many sessions that spans.

**Format handling (schema).** The clock and the per-record term live inside the existing LXP7 persons payload — same tag, same store version, same 6-word stride:

- Words 241–252 remain spare; **w[253]** now carries an in-band layout marker (`kPersonsLayoutV2`); **w[255]** carries the play clock in seconds.
- Per record: s[2] repacks to `license | suspMonths<<8 | suspPrev<<24`; s[3] becomes `suspExpirySec` (the play-clock second the running term ends).
- **Migration:** every pre-B7 save has a zeroed spare region (the old pack zeroed the whole array), so the absent marker identifies a legacy payload unambiguously. Legacy unpack reads license from s[2] and months from s[3] exactly as before, with expiry unstamped. New packs always write v2. Existing saves load; nothing is wiped. (The self-test battery pins both the v2 roundtrip of the new fields and the legacy conversion.)

**Read-time evaluation (no sweep).** `RecSuspExpiredAt` / `RecSuspEvaluate` are the pure decision; `RecEvaluateSuspension(slot)` applies it, persists, and mirrors a restoration into the live persona (the verdict writer's own pattern). It is called at every licence read path: persona generation overlay (`RecOverlayPersona`), `StopBegin` for an already-live driver persona, the computer's subject record (`CompSubjRecord`) and subject list, and the ALPR consult's owner-truth derivation (`ToolsAlprFlagFor`, first consult — the per-plate flag stays rolled-once session state, as shipped). A suspension that expires mid-session therefore shows restored at the driver's next stop, and a term that ran out between sessions restores the first time anything reads the record.

**Terms.** A court consequence now stamps `suspExpirySec = now + months × 600` and captures `suspPrev`, the licence standing it restores to. The **revocation carries a term too**: the shipped code set `suspMonths = 0` on revoke, leaving nothing to count down — a revocation now rolls the charge's own `suspMin..suspMax` term (prior-scaled, per Decision 3) and records it on the case as well. **Stacking:** a new consequence *replaces* the running term (length and expiry restart from the new verdict — the shipped overwrite semantics), but the restoration standing is preserved from before the *first* active consequence, so a second verdict mid-term can never make a licence "restore" to Suspended. **Unstamped terms** (pre-B7 records, or a record carried by the pre-B7 ALPR migration shape): the term is stamped lazily at first evaluation, full length from that moment — the clock only exists from this build on — with the restoration defaulting to Valid (3), the one standing a legacy record cannot contradict. The ALPR licence migration (`VehOwnerApplyAlprState`) now carries the expiry and restoration fields with the licence, so a migrated suspension keeps its own clock.

## Decision 3 (as amended) — Court memory: priors raise odds AND punishment

*"The record matters — priors make conviction more likely" / "Priors raise punishment too."*

**Prior census (pure, `RecPriorCountIn`):** the person's *other* docket cases already decided against him — citations upheld (state 1) and charges guilty in any state (3 fine / 4 probation / 5 jail). Pending (0) and dismissed (2) never count; the case being processed is still pending when its verdict rolls, so it never counts itself.

**The curves (stated numerically, pinned in the battery):**

- **Conviction:** `85 + 3 per prior`, capped at **98**. A first offender keeps the shipped flat 85% exactly; the court can always still acquit.
- **Citation uphold:** the shipped anchor is already **100%** — priors cannot raise it further, so on citations the prior weight expresses only through the fine (below). Stated plainly: the uphold rate does not change.
- **Punishment multiplier:** `100 + 10 per prior` percent, capped at **200 (×2.00)**, applied at verdict time to the rolled magnitudes: the charge fine (after its 25–100% roll), the rolled jail term (life stays life), the rolled suspension/revocation term, and the upheld citation's fine. The tables' base values never change; probation (a chance, not a magnitude) is not scaled.

**Visibility:** `CourtResult` carries the prior count; the verdict writes one stations line — `court: verdict seed=<n> priors=<p> code=<c>` — and the court result page (the surface that already shows the verdict's reasoning) gains one line when priors > 0: `Priors on record: N — weighed in this outcome`. No other UI was added.

## Decision 6 — The revoke spike is removed

*"(F) Hit and Run (Victim Injured)" — "Use the normal felony revoke rate instead."*

**The number used is 100.** Derivation, from the table itself: revokeChance is a licence consequence, meaningful only on traffic charges (`suspChance != -1`). Among the 11 traffic **felonies**, the values are 100 ×7, 0 ×3, and the spike 500 ×1 — the modal (and majority) felony rate is **100**, which is also the rate the charge's own sibling "(F) Hit and Run (Victim Died)" carries. (Across all 124 felonies the mode is 0, but 113 of those are non-traffic charges whose revokeChance is never consumed — the consumed class is the traffic felonies.) The row at compulite_tables.h now carries 100 with a comment at the row naming the deviation; `tools/gen_compulite_tables.py` applies the same override after parsing, so a regeneration keeps it (verified: regenerated output matches the shipped header at the row and everywhere except the pre-existing hand-grown `kClOffenceCitation` tail, which predates this build and is untouched). This is a deliberate, recorded deviation from the Lucianboi dataset, per his order. The battery pins it by deriving the modal traffic-felony rate from the table at test time and asserting the row carries it — plus that no charge anywhere carries a revoke chance above 100. Guilty verdicts on this charge now revoke at the normal felony rate instead of always.

---

## Hardware rows

Booting this NRO covers the whole stack below it. For B7 itself:

- **(a) Booking count:** book a suspect with **no** charges filed — he is booked as usual, but his record's Arrests count does **not** rise. File one criminal charge against him in CompuTeLink (File Charge — a citation does **not** count), book him again — the count rises by one.
- **(b) Expiry:** get a driver suspended in court and note the term; play ~10 real minutes per suspension month (driving around counts; pause menu and loading do not); stop him again — his licence shows restored to what it was before the suspension, and the computer card agrees. A revocation behaves the same way on its own term.
- **(c) Court memory:** run a repeat offender through court — his conviction chance is visibly higher than a first timer's 85%, and his fines, jail terms and suspension lengths come out larger; a first offender's case looks exactly as it did before this build. Verdict lines in stations.txt carry `priors=`.
- **(d) Revoke spike:** "(F) Hit and Run (Victim Injured)" guilty verdicts no longer revoke every time — across several, revocation lands at the normal felony rate (the same as its Victim Died sibling).

## Notes and residuals

- The live persona carries no term fields by design: the durable record is the term's one home; restorations reach the live persona through the evaluation seams above, exactly as verdict consequences already did.
- Generation-rolled licence states (a persona born Suspended from his seed, `suspMonths = 0`) are not court terms and never expire — evaluation requires a term on record.
- ALPR stamps that write a licence state directly (flags 7–10) do not create terms; a stamp landing on a record with a live court term leaves the court's clock in charge.
