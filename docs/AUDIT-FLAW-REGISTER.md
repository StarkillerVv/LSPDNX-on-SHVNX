# AUDIT — Flaw Register (living)

Opened 2026-10-19 by the Phase 1 + 2 audit (Pursuit build
675,840 B, SHA256 `2aecb13a…`). Triage order:
**crash > leak > logic > cosmetic**. Classes:
VERIFIED-DEFECT (proven in source or on hardware) ·
LATENT (in source, unproven on hardware) · FIRST-USE-WATCH
(first hardware run settles it) · DOCUMENTED-DEVIATION
(known, accepted, on the record). Nothing closes on a
claim — only on a retest (prep rule); the Retest column
fills in Phase 4.

**2026-10-20 (phone yield REMOVED, build `61e1785d…`):**
the yield shipped in `2eec9c46…` (below) regressed on
hardware — the yield stuck on and the mod rendered nothing
(no welcome page, no menu). StarkillerVv's order: "Remove
that change u made.. its messy." The removal is total:
`PhoneYieldTick` + its `Run()` call, `g_phoneUp`, the
`GET_MOBILE_PHONE_RENDER_ID` probe, the stations.txt
`phone yield …` logging and the early-returns in all eight
draw roots are deleted (source census: `PhoneYield` /
`g_phoneUp` / `MOBILE_PHONE_RENDER_ID` = 0; the removal diff
is confined to those sites). The EUP stages and the fix
campaign are untouched (self-test lines + page census
verified), and `DutyPhoneTick` stands in its campaign-final
on-duty-only form. The off-duty phone-wrap quirk returns to
its pre-yield state — accepted, his call. The `2eec9c46…`
entry below is history, not a live feature.

**2026-10-20 (phone yield, build `2eec9c46…`, superseded by
the removal above):** the first fix for "LSPDNX pages render into
the phone's screen" widened `DutyPhoneTick`'s suppression to
the welcome page / menus / shell / placement / selector
(build `5ff0a9df…`). StarkillerVv rejected it within the
hour — the phone must never be suppressed outside duty;
off-duty incoming calls raising it is vanilla behaviour he
keeps. `5ff0a9df…` is REVERTED in full: the gate is the
on-duty term only (campaign-final `895d3c81…` behaviour,
verified line-for-line in source), and `SceneActive()`,
added by that build for its gate, is removed (its only
caller). The shipped fix yields OUR DRAWS instead:
`GET_MOBILE_PHONE_RENDER_ID` (registered:true; the textbook
`IS_MOBILE_PHONE_INSTANTIATED` is registered:FALSE on 2699)
is probed once and sampled per frame into `g_phoneUp`; all
eight screen-space draw roots stand down while the phone is
up. No input/state/timer change. Retest: his three cases in
MENU-CHROME.md's hardware check (phone).

**2026-10-20 (campaign items 16 + 18, final build
`895d3c81…`):** item 16 corrected this register's stale
texts in place — G-01 marked STALE (mechanism gone since
the `5e00b200` G-11 widening; closes only on the
logged-toggle retest), the CR-03 chapter brought current
(FIVE logged firings, the draws diet as shipped, W-01
CLOSED, the two-leg acceptance drive the only open item),
C-03's retired set completed to {1, 2, 7, 9}, W-04 marked
STALE/CLOSED, W-09 STALE in part, and the triage summary's
deviations count reconciled to 4. Item 18's cosmetic batch
is recorded in its own section before the triage summary.

## Crash

At the audit's close: **none verified** — no source-level
crash defect was found in the P1/P2 pass (the native surface
is fully registered, failure paths fail closed, and the one
unverified ABI shape carries defensive clamping, W-01).
**Two hardware crashes were verified afterwards**, on the
welcome-gate-fix build `d52dd013` (2026-10-19) — one root
cause, fixed the same day in the combined fix build
`5e00b200…`:

### CR-01 — Radar overspeed note dereferenced a null model name — VERIFIED (hardware), FIXED
- Evidence: Atmosphère 0x4A8, Data Abort at 0x0, RAGE main
  thread; PC `+0x33ff0` / LR `+0x33718` map (build ELF) into
  `ToolsRadarSweep` at the overspeed lock, return `+0x5b91c`
  in `ToolsTick`; the shared fault instruction traces to
  `StrBufT::Add` at main.cpp:968. The note composed
  `Add(VehicleModelName(model))` unguarded: `VehicleModelName`
  returns **nullptr for any model outside its 32-entry
  emergency-fleet table** — a legitimate answer for the
  ambient cars the radar clocks — and `Add(const char*)`
  derefs it at `while (*s)`.
- Fix: a null guard with the station log's fallback word
  ("unlisted") at the site, plus the function's contract
  comment (nullptr is legitimate; display callers must
  substitute). Retest: spawn the patrol car from the
  selector, radar on, let an overspeed lock land on an
  ambient (non-fleet) car — the feed reads "unlisted".

### CR-02 — CompuLite vehicle list dereferenced the same null — VERIFIED (hardware), FIXED
- Evidence: same crash shape, second session: PC `+0x1fd38`
  / LR `+0x1d420` map into the `kClVehList` row build in
  `CompBuildRows` immediately after the `GET_ENTITY_MODEL`
  call, via `CompGoto` / `CompuLiteTick`. Same unguarded
  `Add(VehicleModelName(...))` composition, on a record
  vehicle's model hash outside the fleet table.
- Fix: same guard, applied at **all four** unguarded display
  sites the post-crash audit found (the list row, the
  vehicle card, the radar note, the radar FLAGGED hint) —
  every other consumer in the tree already guarded.
  `grep '\.Add(VehicleModelName('` is now 0. Retest:
  CompuLite → Vehicle Lookup with ≥2 persons on record.

### CR-03 — RenderThread data abort inside the game's NVN command buffer — NOT OURS (game-side); W-01 instrumented
- Evidence: hardware crash 2026-10-19 on the combined fix
  build (`5e00b200`), ~5 min into a radar-on downtown drive:
  383 sweeps, 3 overspeed locks (stations.txt counters; his
  "alot of redflags" was corrected by him to ~3 the same
  hour), self-test passed=8 failed=0 that boot. Atmosphère
  0x4A8 Data Abort, crashed thread `[RAGE] RenderThread`,
  PC game `+0x22e9be4`, LR game `+0x2316e74`, effective
  fault address 0x11D. **No lspdnx or scripthook-nx frame
  on any of the 52 threads**; the Main Application Thread
  (the plugin's thread) was parked in `nn::os` WaitEvent.
  lspdnx's absence from the Module Info list is not
  evidence either way: ScriptHookV-NX plugins are
  raw-mapped and never register as modules — the CR-01 /
  CR-02 logs, whose traces DO convict lspdnx, list the
  same 10 modules with no lspdnx entry.
- Mechanism (CONVICTED, game-side — disassembly of
  elf_main.elf + the decomp): PC is `ldr w8, [x3, #284]`
  inside a virtual method of **rage::sga::CommandBufferNVN**
  (RTTI on the vtable at 0x7102f897c0 reads
  `N4rage3sga16CommandBufferNVNE`; the method is vtable
  slot +0x98 — a resource-bind call: mode in w1, slot
  index w2 ≤ 63, optional object in x3 whose +0x11C tag
  must read 'TNVN'). The caller (game +0x2316040, a
  render-list recording function) invokes it via `blr` at
  +0x2316e70 setting only x0/w1/w2 — **the callee's 4th
  argument is never set at that call site**; it held the
  leftover value 1, which defeats the callee's `cbz x3`
  null check, and the tag read faults at 0x1 + 0x11C =
  0x11D. Latent defect inside the game binary; no plugin
  action writes that register, the command buffer, or the
  render list. Nothing of ours to fix.
- Radar audit (the session's live system): the overspeed
  lock is a **single slot** — one lock, one flag, one blip;
  a new lock clears the old flag first (`ToolsClearFlag`
  before `ToolsAddBlip`), the tick expires it at 60 s,
  re-fire on the same vehicle is guarded by
  `lockVeh != bestVeh`. There is no flagged-car array and
  no cap to overflow. Flag/alert blips remove through the
  verified `StopRemoveBlip` + graveyard janitor; the
  session's one "blip stuck after remove" line is that
  mechanism working as designed on a pullover blip (L-02
  family, bounded). No per-frame allocation in the sweep;
  the walk is capped at 128 existence checks per sweep.
- W-01 disposition: all four `GET_ALL_VEHICLES` consumers
  (Tools enumerate + three TM sites) use the identical
  size-prefix + clamp pattern — the standard rage
  script-array convention, corroborated by shipped MG
  usage. The port's handler could not be extracted (the
  hash is not stored in the binary in plain form), so the
  ABI stays UNVERIFIED — and is now **INSTRUMENTED**:
  `ToolsEnumerate` records the raw return, the post-call
  buf[0], an over-cap count, and arms a canary word past
  the 256 handle slots; stations.txt's tools line carries
  `enum calls/maxraw/maxbuf0/over/canary`. A canary hit or
  an over-cap raw return convicts W-01; a clean
  dense-traffic session with maxraw well under 256 closes
  it. Shipped in instrumentation build `e97408cd` — that
  build is instrumentation, not a fix.
- Same build, cosmetic fix (convicted): the stations.txt
  TM line printed a stale hardcoded "/46" denominator
  from the 46-prop catalog era; it now prints the live
  `kTmCatalogCount`. The session's "valid 48/46" was
  numerator live / denominator stale — validation itself
  counted 48/48, matching the self-test.
- Second occurrence + W-01 verdict (2026-10-19, later
  the same day, instrumentation build `e97408cd`):
  identical signature — RenderThread, PC game
  `+0x22e9be4`, LR `+0x2316e74`, effective fault 0x11D,
  X3=1 — on a Strawberry Ave radar drive under the
  overpass: 127 sweeps, **0 overspeeds, 0 ALPR hits —
  the Tools systems created zero blips that session**
  (flag blip only on a lock, alert blip only on a hit;
  enumerate + read create nothing). Self-test failed=0
  again; the TM line reads valid 48/48 (literal fix
  confirmed live). The zero-blip session independently
  clears the blip path; the radar/ALPR session's only
  standing render contribution is the panel's
  rect/text draws — the same primitives DrawMenu has
  drawn every hardware session since 2026-10-17 with
  zero render crashes.
- **W-01 CLOSED** by that session's instrumentation
  (tools line: enum calls 144, maxraw 58, maxbuf0 256,
  over 0, canary 0). Against the instrumentation
  design (`ToolsEnumerate`: buf[0] := 256 pre-call as
  the size-prefix capacity, handles consumed at
  buf[1..return], canary at buf[257]): maxbuf0 = 256
  is the supplied capacity word returned UNTOUCHED —
  the handler treats buf[0] as input-only. A handler
  writing the count there caps maxbuf0 at 58 (the max
  raw return); one writing handles from buf[0] leaves
  a handle from the port's large-int handle space
  (the same file's blip handles run 9.1M–9.8M), not
  exactly 256 at the max of 144 calls. Return value =
  written count (max 58, a plausible downtown
  population; radar/ALPR behaviour correct across
  510 sweeps in two sessions), canary intact, over=0
  — the size-prefix layout the tree assumes IS the
  handler's contract. An ABI is a property of the
  handler, so the verdict covers all four consumers
  (the TM sites share the identical pattern).
  Residual: the count never approached the cap
  (58/256), so behaviour in a >256-vehicle world is
  unobserved; consumers clamp reads to the returned
  count regardless, and the enum counters stay in
  the build as the tripwire.
- Recurrence (his 17:05: "it never crashed like this
  before… this is since yesterday"): two firings in
  the project's first two sustained radar-on downtown
  drives. Radar+ALPR only reached hardware 2026-10-19
  (built 00:01; RADAR-ALPR.md still lists first-use
  hardware items), and all earlier hardware time was
  station/menu/stop work — short hops, no sustained
  free driving. Grade: **LIKELY exposure, not
  convicted** — no mechanism connects our code to the
  unset register and session 2 exonerates blips and
  locks outright, but n=2 shares "radar on" and "long
  downtown drive" equally. Discriminator: a sustained
  downtown drive of similar length with the Tools
  systems OFF (off duty, or radar+ALPR toggled off) —
  a firing there settles it as pure game/driving
  exposure. **No credible code mitigation exists**
  (nothing of ours feeds the faulting render-list
  call site); none shipped — no placebo build.
- Third + fourth logged firings (2026-10-19, later
  sessions): identical signature again, radar on,
  downtown; the radar-off discriminator drive stayed
  clean. Logged total: **four firings, all radar-on**;
  one further reported radar-on crash has no files and
  is not booked. The ON/OFF contrast now stands 4–0 on
  logged evidence, which promotes the pre-audit's S-1
  (docs/CR3-RADAR-PREAUDIT.md) from ledger entry to the
  live hypothesis: the Tools per-frame panel draws are
  the only mod activity feeding the render pipeline
  that exists exclusively in the ON state.
- **Draws-off discriminator build (2026-10-19, his
  pick 17:44)**: TEST build `e46159df…`, ModuleId
  `1ba66adf…` (745,472 B) on the optimization baseline
  `6d68b6f9`. ONE variable changed: the switch
  `kToolsDrawsOffForCr03Test` (src/main.cpp, early
  constants) is true, so ToolsTick returns before the
  ToolsDrawRadar / ToolsDrawAlpr calls while the poll,
  sweeps, scans, locks, dedupe, housekeeping, feed,
  beeps and blips run identically. stations.txt stamps
  the condition on the tools line: `draws=OFF
  (CR-03 test)`. Production stays `6d68b6f9`; restore
  = set the switch false and rebuild. Reading: a
  CR-03 firing on this build clears the draws and
  convicts pure exposure; a long clean radar-on drive
  implicates them.
- **Correction (item 16, 2026-10-20 — AUDIT-K K-05): this
  chapter's last word above is superseded in four facts.**
  (1) The logged firing total is **FIVE**, not four (the
  fifth firing is the one CR3-ACCEPTANCE.md's accounting
  rests on; the "four firings" text above and in the
  triage summary was written before it). (2) The draws-off
  discriminator run **completed clean**: 622 sweeps,
  `draws=OFF` in stations.txt, zero crash. (3) The draws
  diet has **SHIPPED** — it is not pending: the radar panel
  was replaced by the bottom-centre readout
  (`ToolsDrawRadarReadout`), radar draws **62 → 8/frame**,
  combined worst **205 → 143**, typical cruise **99 → 45**
  (docs/CR3-ACCEPTANCE.md; docs/CR3-DRAW-CENSUS.md §1 is
  the pre-diet census, now historical). (4) The test NRO
  was re-pinned: the current draws-off build on disk is
  `build/tests/lspdnx-drawsoff-cr03.nro`, 761,856 B,
  SHA256 `82d2bda5…` (not `e46159df` / 745,472 B), and the
  production switch `kToolsDrawsOffForCr03Test` is false.
  **W-01 stays CLOSED** (its verdict inside this chapter
  stands). The ONLY open CR-03 item is the **two-leg
  acceptance drive** in docs/CR3-ACCEPTANCE.md — Leg A
  (draws-on production build, stage 3, downtown, 622+
  sweeps) and Leg B (the ALPR worst-case leg) — on the
  production build, not the test NRO.
- **Firings 6–8 (2026-10-21, the EUP-park build
  `729ca9db…`): the reproducer changed.** Three more
  logged firings, all three while driving to
  Callout-Manager force-started callouts ('Taxi Driver
  Dispute', 'Trespassing - Property', 'Parking
  Dispute'; the live dispatch panel is up in all three
  screenshots, DLS stage 2 in one). Signature verified
  field-for-field against this chapter from the logs
  (`01792592847_..._2_io09.log`,
  `01792593107_..._3_j4ff.log`,
  `01792593392_..._4_pv1j.log`): Result 0x4A8
  (2168-0002), Type Data Abort, crashed thread
  `[RAGE] RenderThread`, PC game +0x22e9be4, LR
  +0x2316e74, exception address 0x11D, X[03] = 1 —
  byte-identical to firings 1–5. **The radar was NOT
  running**: the session's stations dump
  (`lspdnx-stations_23_x337.txt`) reads `alpr reads 0
  hits 0 radar overspeeds 0 sweeps 0` (self-test
  passed=8 failed=0; callouts offered 2 accepted 2 in
  that file, the third callout in an earlier boot).
  The "all radar-on" framing of the ON/OFF contrast
  above is therefore SUPERSEDED: with Tools suspended
  by CalloutBusy (and off besides), the only standing
  per-frame draw surface on the firing path was the
  live dispatch (objective) panel. The contrast that
  survives all eight firings is: sustained driving +
  a standing draw surface of ours (622-sweep draws-off
  run: none standing, clean).
- **Callout-drive draw census (parked-EUP tree,
  2026-10-21; the CR3-DRAW-CENSUS method — a text
  element = 8 HUD natives).** Active callout, menu
  closed, driving to the scene, radar/ALPR off:
  dispatch objective panel **27** (TXD check 1 + bg
  sprite/rect 1 + accent rect 1 + 3 texts × 8 = 24);
  Tools 0 (CalloutBusy suspends the whole section);
  pursuit panel 0 (no pursuit); corner-hint bar 0
  (no poster fires en route — the scene prompt posts
  only when CalloutHolds, at the scene); menus /
  CompuTeLink / selector / welcome / stop + custody
  markers 0. **Total 27 calls/frame, 100% the
  dispatch panel.** That is 18 UNDER the post-diet
  plain-cruise 45 that firings 1–5 ran at — draw
  volume does not separate the firing profiles; a
  standing surface under sustained driving does.
- **Diet shipped (2026-10-21, build `9de1bd5a…`)**:
  the accent strip rect is removed from both live
  panels (they share their construction and stack,
  so they diet together) — dispatch panel 27 → **26**,
  pursuit panel 19 → **18**; content, geometry, text
  rows and colours unchanged, the title text now sits
  on the panel background. Honest accounting: this is
  the only sanctioned cut that changes nothing shown.
  The panel's remaining 26 are 24 text natives + bg +
  the TXD check, and the TXD check is LOAD-BEARING
  per-frame (CompuTeLink releases "commonmenu" on
  close; a latched verdict would draw the gradient
  into an unloaded dict). The text block is
  irreducible without dropping the "DISPATCH" header
  element (−8 → 18, a content change) or a bespoke
  shared-state text sequence (font/centre/shadow set
  once for three BEGIN blocks — no such pattern exists
  in the tree and its state persistence is unproven
  on this port). Both are StarkillerVv's call, not
  shipped. The alternating-panels step is NOT
  triggered: the callout-drive total was already
  under the plain-cruise 45 before the diet, and no
  second panel coexists on this path.
- **Acceptance, reframed (supersedes the two-leg
  drive as the operative test)**: on the diet build,
  Manager-start 'Taxi Driver Dispute', 'Trespassing -
  Property' and 'Parking Dispute' back-to-back and
  drive to each scene — the exact 3/3 reproducer.
  Clean arrivals on all three = the dieted panel
  stands; a fourth firing returns with its log and
  the header-drop / shared-state options above go to
  StarkillerVv as his decision. The fault itself
  remains game-side (this chapter's mechanism
  verdict is untouched): our draws are the trigger
  exposure, not the defect.

## Leak

### L-01 — Pursuit roadblock cruisers: ending cleanup unverified — RESOLVED IN SOURCE (§2b build 29d5d8cd), retest = soak counts
- Evidence: PURSUIT.md documents the roadblock as two
  pursuit-crewed cruisers (a deviation: seam units can't be
  re-tasked past Backup's supervisor, so the pursuit crews
  the block itself — outside the Backup registry). The
  pursuit-owned spike strip is documented as deleted at the
  ending; no equivalent statement or registry covers the
  roadblock pair, and no cleanup site was found in this
  pass's source trace.
- Consequence if real: two cruisers (+ crews) orphaned per
  roadblock use — entity counts climb across a soak.
- Proposed fix: register the pair in the pursuit struct and
  release them in the endings funnel (all four endings),
  mirror of the strip's deletion.
- Regression guard: soak checkpoint counts (P2 watch item
  9); a PHASE11 line can't see runtime entities — the
  guard is the soak protocol itself.
- **Disposition (2026-10-19, the §2b build)**: resolved by
  construction, stronger than the proposed fix. The §2b
  engine deletes the pursuit-crewed spawn entirely — the
  deployment path contains zero CREATE_VEHICLE / CREATE_PED
  (grep-verified over the pursuit section). A deployment
  creates exactly two entity kinds, both registered in the
  pursuit struct: TM placed props by handle (`depProps[]`,
  deleted via `TmDeletePlacedAt`) and Backup-registry units
  by slot (`depSlot[]`, dismissed via `BackupDismissUnit`).
  `PursuitDeployCleanup()` walks both lists from the endings
  funnel (all four endings), the bypass despawn, the
  routed-away stand-down, and every failure path. Per this
  register's rule it closes only on the retest: the Phase 3
  soak's checkpoint counts after roadblock use.

### L-02 — Blip graveyard saturation is permanent within a session — LATENT, bounded
- Evidence: the graveyard (8 slots, PHASE3-PULLOVER §23.1)
  retries REMOVE_BLIP every 500 ms forever; a blip the game
  refuses to kill occupies its slot for the session. Bounded
  by construction (8 slots, then new stuck blips only log).
- Consequence: cosmetic at worst (a stale map blip).
- Proposed fix: none proposed — accept, or age entries out
  after N minutes. Phase 4 decides.
- Regression guard: none needed beyond the existing
  `blip stuck after remove` log line.
- **CONVICTED FIRING + REMEDY (2026-10-19, build
  f2cc87a1…)**: his stations.txt (`lspdnx-stations_35`)
  records two checkpoint stops on the same car back to
  back; the second stop's end removal was refused inside
  its tick (`blip stuck after remove` directly before its
  `end why=letgo` — StopRemoveBlip precedes StopLogEnd
  inside StopEnd), and the orphan stood next to the next
  stop's live blip: two stop blips at once, user-visible —
  above this entry's "cosmetic at worst" grade while a
  checkpoint queue keeps the released car (and its blip)
  from despawning. Two more firings sit in
  `lspdnx-stations_10`. The burst's shape was the defect:
  four removes in ONE tick share one refusal, and the
  janitor's unverified 500 ms retry had no escalation —
  a stop blip's lifetime was not bounded by its stop.
  Remedy (PHASE3-PULLOVER §23.2): an **orphan sweep at
  every StopEnd** — a second verified removal attempt on
  the ended stop's handles inside the end path, plus a
  verified walk of the whole parked set, so every later
  StopEnd re-attempts every orphan in a fresh tick;
  rescues log `blip orphan swept …`. The same build adds
  the **recycling guard** the graveyard never had:
  parked handles are raw recycled pool values, so
  creation sites un-park their fresh handle
  (`BlipGraveyardForget`) and the janitor/sweep free a
  slot whose handle now names a live stop or custody
  route blip (`BlipHandleIsLive`). The saturation bound
  itself (8 slots) is unchanged; the entry stays open
  until the soak retest runs the convicted repro clean.
- **GROUP A REMEDY (2026-10-20, build `d4db59da…`):
  audit J's J-01 and J-03 components are closed in source.
  `BlipGraveyardForget` is now called at all 11 `ADD_BLIP_*`
  creation sites (the 4 original stop/transport/route
  sites, plus the 7 missing ones: station blips,
  `ChkMakeBlip` — one site covering both home and
  temporary blips — custody entry blips, `ToolsAddBlip` —
  one site covering the radar captures and the ALPR alert
  blip — the callout scene blip, the backup unit blip and
  the pursuit suspect blip). `BlipHandleIsLive` now knows
  every live handle the tree can hold: the stop's two plus
  the custody route blip as before, and a helper defined
  after the pursuit block covering station blips, the
  checkpoint home and temporary blips, custody entry
  blips, the transport unit blip, tools captures, the flag
  mirror and the alert blip, the callout scene blip, all
  backup unit blips and the pursuit blip. `ChkClose`'s
  temporary-blip removal is routed through the verified
  `StopRemoveBlip` (retries + graveyard parking instead of
  a single faith-based remove with the field already
  zeroed). The soak retest remains this entry's own
  closing condition.

### E-01 — Dead transport prisoner never cleared — VERIFIED-DEFECT (source, AUDIT-E §8 / AUDIT-CONSOLIDATED E-01), FIXED
- Evidence: supervision's `kCustTransport` branch
  `continue`s after cuff maintenance, before the dead/gone
  clear below it, so that clear is unreachable for
  transport entries; and the transport tick's committed-
  prisoner validation walk compacted a dead/gone prisoner
  out of `g_ptx.idx[]/ped[]` without clearing his custody
  entry (`CustodyTransportFail` then iterates the new,
  compacted count and never returns him either). One of
  the 4 custody slots stayed burned and the cuffs prop
  stayed on the corpse until duty drop.
- Fix: the validation walk is the clear's home (it runs
  on the transport tick's own cadence and already holds
  the committed `idx`/`ped` pair): on a validation miss,
  before compaction, it calls
  `CustodyClearEntry(idx, false)` — the tree's own
  terminal-clear discipline (cuff prop stripped, entry
  blip removed, slot zeroed) — guarded by the walk's own
  checks (idx in range, entry still `kCustTransport`,
  ped match), so an entry already cleared or reused under
  that index is never touched. Supervision is unchanged
  (exactly one home). Survivors compact exactly as
  before; when the count empties, `CustodyTransportFail(true)`
  proceeds as before over the survivors, and Fail's own
  survivor behaviour is unchanged. (Group B audit-fix
  build `a452e521…`, 2026-10-20.) Retest: commit two
  prisoners, kill one en route / in the van — his custody
  slot frees at once (the Custody page no longer resolves
  to the corpse, no prop stays on it) and the survivor
  books normally at the dropoff.

### J-02 ⇄ E-02 — Booking guard pair orphaned — VERIFIED-DEFECT (source, AUDIT-J §3 J-02 / AUDIT-E §8 E-02), FIXED
- Evidence: `CustodyBookGuardPlace` spawns the prison
  guard into `g_book.guard`, released only by the idle
  cleanup leg of `CustodyBookTick`, which fires only
  while `g_book.guard || g_book.prisoner` is non-zero.
  `CustodyBookTeardown` — called from `CustodyTick`'s
  off-duty branch — zeroed both handles without
  releasing them and set the stage to Idle, so the
  cleanup leg could never fire afterwards: a duty drop
  during the booking Hold orphaned the guard (and, in
  the guard mode, the prisoner too — by Hold,
  `CustodyBookRecord` has already cleared his custody
  entry in handoff form, so the caller's
  `CustodyClearEntry` no longer owns him). Separately,
  both booking starts assigned the pair fields
  unconditionally, so a second booking inside the first
  pair's 60 s / 120 m keeper window overwrote its
  handles and orphaned guard + prisoner indefinitely.
- Fix: `CustodyBookTeardown` now releases the guard
  before zeroing him, with the cleanup leg's own
  discipline (`ProbeStopNatives`, the `pedDone` probe
  gate, the existence check,
  `SET_PED_AS_NO_LONGER_NEEDED`), and releases the
  prisoner the same way when the stage is `kBookHold`
  (the pair owns him then; in `kBookFadeOut` his entry
  still owns him and the caller's clear releases him —
  no double handling; a cells Hold carries no pair
  prisoner, the ring owns him). Both starts
  (`CustodyBookGuardStart`, `CustodyBookCellsStart`)
  now refuse while a previous pair is live —
  `g_book.guard || g_book.prisoner` non-zero, the
  fields the cleanup leg zeroes only on release — with
  the feed line "Booking already in progress"; an
  actively running sequence was already gated by the
  stage check above it. The booking sequence itself is
  unchanged. (Group C audit-fix build `95dc5f0f…`,
  2026-10-20.) Retest: book at a dropoff and drop duty
  inside the Hold — no guard (or prisoner) is stranded
  at the point; book two seated prisoners back-to-back
  — the second booking refuses until the first pair's
  keeper window ends, then books normally.

## Logic

### G-01 — DoorLock toggle read is group-2-only (§21.5) — STALE (mechanism gone since `5e00b200`; item 16 correction, 2026-10-20)
- **Correction (AUDIT-CONSOLIDATED §4 / AUDIT-K K-01): the
  premise below is STALE.** DoorLock's toggle reads
  `CtrlJust(kCtrlRight)` — action 190 — and the G-11 fix in
  the combined fix build `5e00b200…` widened `CtrlJust` /
  `CtrlDown` to add the group-0 read for actions 189/190
  only, so the toggle already sees groups 0+2. No
  DoorLock-specific fix ever landed and none is needed; do
  not "fix" this entry again. The only open remainder is
  the hardware proof the original entry itself named: a
  logged `doorlock` toggle line in stations.txt from an
  on-foot press (soak watch item 1), on which this entry
  closes — that call is StarkillerVv's.
- Historical evidence (as written at the audit): DoorLockTick's toggle press is
  `CtrlJust(kCtrlRight)` (main.cpp:4588ff, toggle ≈4659);
  `CtrlJust` reads group 2 only (main.cpp:1504–1506). Every
  stop-context press was moved to `StopPadJust` (groups
  0+2) by the §21.8 fix; DoorLock was deliberately left —
  and no stations.txt has ever logged a door toggle.
- Consequence: on-foot door toggles may not register (the
  same class that broke the walk-up window).
- Proposed fix: DoorLock reads its press through a
  groups-0+2 helper identical to StopPadJust (its yield
  lattice is unchanged).
- Regression guard: soak watch item 1 — a logged
  `doorlock` toggle line in stations.txt from an on-foot
  press.

### HL-LATCH-2 — Headlight toggle never reverses: fires branched on a valid-but-lying state read — FIXED (build `79d6035f…`, 2026-10-20)
- Hardware: "Once i lightup my headlight, they wont go off
  anymore, and no highbeam either" (2026-10-20 21:02, on
  the 756b40fe lineage — the group-0 press-sample fix held:
  the ON write fires and holds).
- Conviction (source): the fire functions branched on
  `GET_VEHICLE_LIGHTS_STATE`'s on-out whenever the read was
  sentinel-valid; on this port that out never reflects the
  tick's own FORCE_ON write (outs plausibly swapped — on
  carrying the beam flag — or the on-out dead to forced
  state; inseparable from source: three-way native
  verification clean, no MG call site, no plain hash table
  in the game binary). Result: tap re-fires ON forever,
  hold sees "off" and flips memory only. The tracked-state
  fallback existed but was permanently outranked by the
  valid read — the 756b40fe "correct in both worlds" claim
  covered the read-dead world, not the read-lying one.
  Stomper census clean (the two fire functions are the
  tree's only SET_VEHICLE_LIGHTS / FULLBEAM sites).
- Fix: authority swap in `HeadlightBranchState` — inside a
  binding the tracked state (the tick's own write history)
  branches; the read is bind-seed + log evidence, and the
  branch authority only when no tracked state exists.
  Writes unchanged (FORCE 1/2 + FULLBEAM, dev_ng-verified).
  Residue: a lying seed can send the first tap after a
  fresh bind the wrong way once; alternation is exact from
  the first fire on. Full text:
  docs/HEADLIGHT-STANIER-INVESTIGATION.md addendum.
- Regression guard: his hl log lines — healthy lines read
  src=tracked with write alternating OFF/ON/BEAM.

### G-02 — Booking confirm press also fires the headlight tap — VERIFIED-DEFECT (source, this audit)
- Evidence: the guard-booking prompt fires on
  `StopPadJust(kCtrlRight)` while the officer is seated at
  a dropoff (CustodyTick, main.cpp:20085–20097).
  HeadlightTick runs earlier in the same frame order
  (Run(), main.cpp:27606ff) with a gate of seated +
  menu-closed — **no custody/booking term** — so the same
  D-pad Right press classifies as a tap and toggles the
  headlights on the confirm frame.
- Consequence: headlights flip once per guard booking.
  Bounded, visible, no state corruption.
- Proposed fix: HeadlightTick yields while a booking
  prompt context holds (the CustodyDropoffContext /
  cells-context test), mirroring the CompShellOpen gate.
- Regression guard: soak watch item 3.

### G-03 — Self-test coverage gaps: DoorLock, headlight handler, stop services — REMEDIED (item 17 build `ca6af8a3…`), retest pending
- Evidence: 48 printed PHASE lines mapped in P1 §5.
  DoorLock has none — yet it binary-searches the 746-model
  catalog (main.cpp:3946), whose sortedness is an unguarded
  invariant. The headlight handler's arming (three probed
  natives) prints nothing. The tow/insurance service
  machine has no counted line (PHASE3's two lines cover
  the CP store + pullable only).
- Consequence: a generator slip or a probe regression in
  these three degrades silently — the exact failure the
  PHASE9 wart taught us to guard against.
- Proposed fix: one PHASE line each — catalog count +
  sortedness check; headlight probe state; service
  constants/dry-run — counted, printed, assigned through
  TestReport (the sweep in P1 §5 is the guard pattern).
- Regression guard: the lines themselves.
- Remedied: (Item 17 build `ca6af8a3…`, 2026-10-20 — see
  K-02 / K-03 below.) All four lines landed, counted and
  printed through TestReport: DoorLock catalog, headlight
  probe triplet, §20 service watchdog constants, and the
  LXP1–LXP13 store tags. Counted checks on a healthy boot
  76 → 80 (Check 8 + Check1 10 + Check2 58 → 62); printed
  PHASE lines 61 → 65. The file header `passed=8 failed=0`
  is unchanged by design: it counts only the stage 0–2
  `Check()` calls, and the new lines ride `Check2` like
  every other stage-3 line — their failure surface is
  their own FAIL verdict, the PHASE2 FAIL tail, and the
  boot FAILED notification. Retest: boot → selftest.txt
  reads `passed=8 failed=0`, PHASE1 PASS + PHASE2 PASS,
  and the four new lines OK.

### K-02 — Self-test weak pins: printed constants with no equality assert (AUDIT-K §1.3c) — FIXED
- Evidence: six printed/cap values were correct but
  unpinned — PHASE4 duty `points=11` rested on the
  `kDutyPoints[11]` declaration (only [4]'s coords were
  asserted); PHASE6 `persons=40 cases=48` had no assert on
  `kRecPersonCap` / `kRecCaseCap`; `kMenuPageCount == 25`
  and `kCustodyCap == 4` were asserted nowhere; the
  transport watchdog printed 18 s / 25 m behind a
  15000–20000 band and a `>` inequality; the PIT ladder
  printed 25/40 behind inequalities only.
- Fix: every pin tightened to an equality on the current
  tree's verified value, riding its existing counted line
  (no printed format changed, no count change): duty
  points gains a `sizeof(kDutyPoints)/sizeof([0]) == 11`
  term in `pointsOk`; `RecordsSelfTest` opens with the
  guard `kRecPersonCap != 40 || kRecCaseCap != 48`;
  `menuOk` gains `kMenuPageCount == 25`;
  `CustodySelfTest` opens with `kCustodyCap == 4`;
  `CustodyTransportSelfTest` asserts the watchdog window
  constant (current name `kPtxWdWindowMs`) `== 18000` and
  `kPtxFallbackRadius == 25.0f` (the `> kPtxArriveDist`
  relational term kept); `PursuitPhaseSelfTest` asserts
  `PursuitPitChancePct(2) == 25` and `(3) == 40` exactly.
  (Item 17 build `ca6af8a3…`, 2026-10-20.) Retest: the
  PHASE1 menu, PHASE4 duty, PHASE6 records, PHASE8
  custody and PHASE11 pursuit lines all read OK on the
  item-17 boot (the selftest.txt pull in the G-03 retest).

### K-03 — Self-test coverage gaps: DoorLock / headlight / service / LXP tags (AUDIT-K §1.4; register G-03's widened set) — FIXED
- Evidence: no counted PHASE line covered the DoorLock
  catalog (746 entries; `DoorModelKnown`'s binary search
  depends on strictly ascending, unique entries), the
  headlight handler's probe triplet
  (`g_p2n.lightsState / setLights / setFullbeam`), the
  §20 service machine or its G-14 watchdog constants, or
  any journaled store's LXP tag.
- Fix: four new counted lines (Check2, through TestReport,
  printed before the PHASE tails): `PHASE1 doorlock
  catalog=746 sorted unique` (`DoorLockCatalogSelfTest`:
  count == 746, declared count == real table size, every
  entry > its predecessor — native-free table walk);
  `PHASE2 headlight probes lights/set/beam`
  (`HeadlightProbesSelfTest`: calls the idempotent
  `ProbePhase2Natives()` itself — the Run() ticks also
  probe before `test.Step()` every frame — then asserts
  all three flags true); `PHASE3 service watchdog
  wd=18000 prog=5 reloc=2 backstop=120000`
  (`SvcPinsSelfTest`: `kSvcStuckMs == 18000`,
  `kSvcProgressM == 5.0f`, `kSvcMaxReloc == 2`,
  `kSvcDriveTimeoutMs == 120000`); `PHASE1 stores
  tags=13 LXP1-LXP13` (`StoreTagsSelfTest`). For the tag
  line the 13 stores' constructor literals became named
  constants (`kStoreTagDuty` … `kStoreTagLastDuty`,
  0x4C585031…39 / 0x41…44 — LXP10–13's last byte is the
  hex continuation "LXPA"…"LXPD"); every store constructor
  now passes its constant, and the test pins each constant
  to its literal, so a tag edit fails the boot test
  instead of orphaning saves. (Item 17 build
  `ca6af8a3…`, 2026-10-20.) Retest: the four lines read
  OK on the item-17 boot; any FAIL line names the drifted
  constant's subsystem.

### G-04 — Per-persona pursuit counters absent — DOCUMENTED-DEVIATION
- Evidence: pursuit stats are global counters in LXP12;
  per-persona counters need a PersonaRec layout change
  (PURSUIT.md notes the gap). The per-person record of a
  pursuit is the evading charge filed at the arrested
  ending.
- Fix path (Phase 4, optional): PersonaRec gains counters
  in a layout revision; LXP12 keeps the globals.

### G-05 — AI PIT not in v1 — DOCUMENTED-DEVIATION
- Evidence: PURSUIT.md + PR patch P1: PIT judgement exists
  for the player's contacts; AI units are tasked by
  Backup's supervisor, which the Pursuit brief forbade
  redesigning. Backup page's PIT row is a live readout.

### G-06 — Roadblock crewing deviates from the prep — SUPERSEDED (§2b build)
- Evidence: prep said "two units"; seam units can't be
  re-tasked past Backup's supervisor, so the pursuit crews
  the block itself (PURSUIT.md). Pairs with L-01.
- Superseded 2026-10-19: §2b's engine fields the block with
  Backup-pipeline units (new roadblock capability flag),
  exactly as the prep wrote — the deviation no longer
  exists. The unit is anchored at the block spot with a
  custom park point rather than re-tasked after arrival,
  which is how the supervisor conflict is avoided.

### G-07 — AI cars share the officer's DLS pattern on shared setting ids — DOCUMENTED (physics of Route B)
- Evidence: the Phase 2 write contract is global per
  setting id (13 = police+sheriff, 1 = five models). While
  a stage stands, an AI car on the same id shows the
  pattern; backup units run the stock show for their own
  engagement. This includes AI backup cruisers.
- Status: inherent to the proven mechanism; the
  per-vehicle pointer question remains an open seam (not
  a defect). Soak watch item 17 confirms and accepts, or
  reopens the question with evidence.

### G-08 — Boot self-test asserted a live-context menu term — CHECK BUG, FIXED
- Evidence: `PHASE1 menu rows=4 FAIL` on build `d52dd013`,
  every printed value correct. The `menuOk` conjunction
  included `MenuPageInMenu(14)` (the Custody page), which
  can never be true at boot: it requires the current page's
  family to match (the menu boots on page 0) and, past that
  gate, a live custody subject within 4.5 m — context, not
  shape. The page's shape is pinned by its own terms
  (`MenuFamilyOf(14)==2`, `CustodyMenuRowCount()==8`).
- Fix: the term removed; the comment records why. The check
  was wrong, not the menu. (Combined fix build `5e00b200…`.)

### G-09 — Boot self-test bounded a threshold like a percentage — CHECK BUG, FIXED
- Evidence: `PHASE6 compulite charges=255 … FAIL` and
  `… items pat=63 veh=98 FAIL` on `d52dd013` — one shared
  flag, all values correct. Offline replication of the exact
  check over the generated tables found exactly one failing
  sub-condition: charge 179 "(F)Hit and Run (Victim
  Injured)" ships `revoke_chance="500"` **in the source
  pack's own XML**, and the check demanded
  `revokeChance <= 100`. The value is a `CompRndPct`
  threshold (≥100 = certainty), faithfully ported; runtime
  behaviour was always correct. Unrelated to CR-02 (the
  tables are sound).
- Fix: the `> 100` term removed (the `suspChance ≤ 100`
  bound is kept — all 255 charges satisfy it). The check
  was wrong, not the data. (Combined fix build `5e00b200…`.)

### G-10 — Padded-Vector3 brace-init at camera call sites — VERIFIED-DEFECT, FIXED
- Evidence: the SDK's `Vector3` is padded
  (`{ float x, _padX, y, _padY, z, _padZ; }`,
  ScriptHookV-NX `include/types.h:56`). A brace aggregate
  `Vector3{a, b, c}` delivers **(a, c, 0)** — `b` lands in
  `_padX`, `z` reads the zero pad. The tree's `MakeVec`
  helper exists for exactly this and every hardware-proven
  call uses it; the camera scenes were the tree's **only**
  brace-init users — census: **5 sites**, all camera
  (locker ×2, vehicle-selector rig ×3), plus one safe
  `Vector3{}` zero value (callout teardown fallback).
  Hardware conviction (2026-10-19): the locker camera
  rendered at (452.57, 31.74, **0.0**) — sea level, "outside
  the pd, under ground" — and the selector camera lodged in
  a tree canopy; StarkillerVv's "shared rig" read closed
  when the research (§ docs/LOCKER-CAMERA-FINDINGS.md)
  showed both scenes carried the same defect class.
- Fix: the locker camera overwritten to LSPDFR's extracted
  transform (findings §6 — set once at open, MakeVec /
  game-built vectors only); the selector rig deleted whole
  (his direction — its three sites die with it). Post-fix
  census: `Vector3{` with values = **0** in the tree.
  Standing rule: compose via `MakeVec`, always.

### G-11 — D-pad Left/Right read group-2-only: every slider dead — VERIFIED-DEFECT, FIXED
- Evidence: `CtrlJust`/`CtrlDown` read group 2 only. The
  Vehicle Selector's Vehicle row never cycled on hardware
  (2026-10-19) although its handler, focus and roster were
  all correct in source; the menu and Police Locker rows
  share the identical read (`NavStep(kCtrlLeft/Right)`), and
  no hardware record exists of a 189/190 group-2 edge ever
  firing — while the same physical presses read through the
  groups-0+2 helpers (`StopPadJust`) fired reliably (duty /
  garage prompts), and group-2 Up/Down/A/B (187/188/201/
  202) are menu-proven. Refines W-09: the on-foot group-2
  question resolves **per action** — the frontend group's
  left/right edges do not reach these contexts on this
  port. DoorLock's G-01 is the same class and stays gated
  on StarkillerVv's explicit call.
- Fix: `CtrlJust`/`CtrlDown` add the group-0 read for
  actions 189/190 only; every other action keeps its
  group-2-only semantics. Retest: full roster cycle left
  AND right at the selector; Agency / Character / Inventory
  sliders in the locker. (Combined fix build `5e00b200…`.)

### G-12 — Recording prompt leaked through every input capture — VERIFIED-DEFECT (hardware), FIXED
- Evidence: his photo (2026-10-19 22:12) — the Dispatch
  menu open, and the game's own prompts under the minimap:
  "A Start Recording" / "Y Turn On Action Replay". Holding
  D-pad Down to scroll surfaced the Rockstar recording
  help: the prompt pair is driven by the INPUT_REPLAY_*
  controls (dev_ng commands_pad.sch CONTROL_ACTION enum —
  288 INPUT_REPLAY_START_STOP_RECORDING, 289 …_SECONDARY,
  302 INPUT_REPLAY_RECORD; on this pad the secondary
  control reads held with D-pad Down), and NO capture in
  the tree disabled any of them. Conviction precedent: the
  original build's own menu capture disabled exactly
  288 / 289 / 302 against the same leak (lspdnx/the original,
  `LSPDNX_MENU_CAPTURE_INPUT`); this project's capture was
  written without them.
- Fix: one shared `CaptureReplayControls()` disables the
  whole family in groups 0+2 — 170 INPUT_SAVE_REPLAY_CLIP,
  288, 289, the contiguous editor block 296–328, 349
  INPUT_REPLAY_SNAPMATIC_PHOTO (every remaining id is an
  editor-only control; disabling an unbound id is a
  no-op) — and is called by EVERY capture path: the menu
  capture (all families + the CompuTeLink shell + the
  stop/duty/scene ticks that funnel through it), both
  placement captures (StopPlaceCapture, TmPlaceCapture),
  and the welcome screen's gate frames (show / shown /
  swallow tail), which run no menu capture of their own.
  Per-frame like all captures: with no UI up, nothing
  disables them and recording is vanilla. Nav untouched —
  the menu reads the disabled-variant queries on the
  frontend ids, never the replay family. (Build
  `3da66b0b…`.) Retest: hold D-pad Down in any menu for
  several seconds — scrolls, no recording prompt; same
  with the CompuTeLink shell open.

### G-13 — Weapon wheel leaked through both placement captures; RB itself leaked after the wheel fix — VERIFIED-DEFECT (hardware), FIXED (two rounds)
- Evidence: his reports (2026-10-19 22:25 / 22:26) — in
  Scene (Traffic Manager) object placement, HOLDING LB (a
  placement modifier: rotate) opened the game's weapon
  wheel; holding RB did the same. Placement runs its own
  capture (`TmPlaceCapture`), which disables the frontend
  bumper ids (205/206) — and the wheel still opened, which
  convicts a separate action: the wheel's open action is
  INPUT_SELECT_WEAPON (37) (dev_ng commands_pad.sch
  CONTROL_ACTION enum, counted off INPUT_NEXT_CAMERA = 0
  and anchor-validated — 29/29 anchors reproduce, 37 among
  them; the tree already names 37 "(LB, weapon wheel)" and
  disables it in the menu capture). On this pad both
  bumpers' holds surface through 37.
- Fix: one shared `CaptureWeaponWheelControls()` disables
  the wheel family in groups 0+2 — 37 plus the
  wheel-internal axes/cycle ids 12 INPUT_WEAPON_WHEEL_UD,
  13 …_LR, 14 …_NEXT, 15 …_PREV (meaningless while the
  wheel never opens; INPUT_SELECT_WEAPON_* 157–165 stay
  out — direct category selects, a different feature) —
  called ONLY by the two placement captures
  (`TmPlaceCapture`, and Mark Position's `StopPlaceCapture`
  on the same defect class). Placement-scoped by design:
  the wheel works normally everywhere else. Placement's
  own input is untouched — no placement code reads the
  family; rotation reads 205/206 via CtrlJust/CtrlDown's
  disabled-aware path (already disabled in TmPlaceCapture
  today, rotation hardware-proven). (Build `7e7cbec7…`.)
  Retest: place an object, hold LB then RB for several
  seconds each — no wheel, rotation steps as before; exit
  placement — wheel vanilla.
- Second round (2026-10-20): hardware partial failure of
  the first fix — his report (02:02) "Rb while placing
  object still register in the game". The wheel half held
  (37 + internals + frontend ids were covered), but RB's
  own on-foot gameplay action was in NEITHER placement
  set: INPUT_COVER (44) (dev_ng CONTROL_ACTION enum,
  entry-counted: 44 = INPUT_COVER; the tree's constants
  name it "(RB)" and MenuCaptureInput's hardware-proven
  RB block carries it). Pressing RB on foot in placement
  reached the game as Take Cover. Census of the leak:
  RB's ids are 206 / 44 / 69 INPUT_VEH_ATTACK (drive-by
  fire) / 76 INPUT_VEH_HANDBRAKE / 90
  INPUT_VEH_FLY_YAW_RIGHT / 153
  INPUT_PARACHUTE_BRAKE_RIGHT — TmPlaceCapture covered
  only 206 + 76; StopPlaceCapture covered only 76 (it
  never carried the frontend ids at all). LB shares the
  hole by class: its ids are 205 / 37 / 58
  INPUT_THROW_GRENADE (LB tap) / 68 INPUT_VEH_AIM / 89
  INPUT_VEH_FLY_YAW_LEFT / 152 INPUT_PARACHUTE_BRAKE_LEFT
  — only 205 + 37 (TM) and 37 alone (Stop) were covered.
- Fix, second round: both placement captures now disable
  the bumpers' full alias blocks in groups 0+2, mirroring
  MenuCaptureInput's resolution — TmPlaceCapture gains
  44 / 69 / 90 / 153 / 58 / 68 / 89 / 152 (205 / 206 / 76
  / 37 already covered); StopPlaceCapture gains 205 / 206
  plus the same eight (76 / 37 already covered).
  Placement-scoped exactly like round one: the disables
  exist only on frames a placement capture runs.
  Placement input is untouched — TM rotation reads
  205/206 via CtrlJust/CtrlDown's disabled-aware path
  (IS_DISABLED_CONTROL_* group-2 reads; 205/206 were
  already disabled in TM with rotation hardware-proven,
  and none of the eight added ids is a placement read),
  and Stop placement reads no bumper id at all (A/B +
  stick axes only). Outside placement both bumpers are
  byte-identical vanilla, wheel included. (Build
  `17251f2a…`.) Retest: place an object (Scene) and a
  Mark Position marker, press/hold RB near a wall or car
  — no cover, nothing registers in-game, the preview
  still rotates on RB; same for LB (no grenade throw on
  tap); exit placement — wheel and cover vanilla.

### G-14 — Service drive-in judged by a flat clock: wedged tow truck, fabricated tow — VERIFIED-DEFECT (source), FIXED
- Evidence: the §20 service machine's enroute leg
  (StopServiceTick, baseline main.cpp:17257–17283) had NO
  progress test and NO relocate: distance to the handover
  point was compared only against the arrival radius and a
  flat 45 s timer (`kSvcDriveTimeoutMs`), whose expiry ran
  `StopServiceHandover(false)` — for the tow, no attach
  (arrived=false) and the target DELETE_VEHICLE'd in place,
  feed "Vehicle towed", while the truck sat wherever it
  wedged (spawn is 70 m behind the target in the target's
  own frame — a lot/alley the pathing cannot exit is a
  real spawn geometry). The same clock could fire on a
  slow-but-closing truck (long road detour from the spawn
  side + traffic). This is the transport machine's pre-fix
  design minus even its single relocate retry — the design
  the 2026-10-20 transport round convicted ("fired on a
  unit closing distance slowly and never on the wedged one
  until far too late"). Two lesser counts on the same
  trace: enroute never checked the target still existed
  (the Load stage did), so a vanished target still got a
  "Vehicle towed" handover at the stale point; and the
  machine wrote no stations.txt line beyond the request,
  so none of this was convictable from a log.
- Fix: the transport pattern, sized to this machine.
  Enroute now tracks best distance to the handover point;
  beating it by ≥ 5 m restarts an 18 s window
  (`kSvcStuckMs` / `kSvcProgressM` — the transport
  watchdog's own numbers). A stuck window RELOCATES the
  same truck (it carries nothing; handles stay valid;
  SET_ENTITY_COORDS + ground + heading + DRIVE_TO_COORD
  re-issue, the tree's delivery-leg relocate shape) to the
  vehicle node nearest the target (new `g_sn.nodeHead`
  probe) — at most 2 (`kSvcMaxReloc`), then one fallback
  placement at the handover point itself (or directly,
  when the nearest node is > 25 m from the car); one feed
  line per relocate ("Tow truck re-routed" / "Insurance
  re-routed"). A further stuck window falls back to the
  shipped in-place completion (the stop can never
  soft-lock), and the flat timer survives only as a 120 s
  absolute backstop. Enroute target-lost now releases +
  resets (logged). Stage lines added on the request's own
  StopLogCp channel: `stage=enroute`, `reroute n=1|2`,
  `fallback`, `handover arrived=0|1`, `fail`,
  `fail reason=responder|target`, `released`. Insurance
  shares the arrival handling (its take stays
  delete-in-place by design). (Build `78bc6999…`.)
  Retest: block the truck's path (park across its lane
  ~30 m out) → within ~18 s of no progress, "Tow truck
  re-routed" and the truck re-approaches from the target's
  road; let it through → it arrives, pauses, and departs
  with the car ON THE HOOK; stations.txt shows the
  stage/reroute/handover lines.

### H-01 — CalloutStore `hasLoaded` uninitialized — VERIFIED-DEFECT (source, AUDIT-H §H-01), FIXED
- Evidence: `bool hasLoaded;` (main.cpp:28944) — no
  initializer, and `Load()` sets it only on success. The
  sibling stores initialize it (Backup, Pursuit:
  `bool hasLoaded = false;`). CalloutStore is a `Run()`
  stack local, so the byte is indeterminate stack
  content, not BSS zero; the first `CalloutsTick`
  adoption gate (`g_calloutStore->hasLoaded`,
  main.cpp:31722) would adopt the equally indeterminate
  `loaded` record with no validation on a first or
  corrupt boot where the stack byte is nonzero. The
  audit's only uninitialized read.
- Fix: `bool hasLoaded = false;` — the sibling stores'
  own shape. (Group A audit-fix build `d4db59da…`,
  2026-10-20.) Retest: the Phase 3 soak / a first-boot
  with no valid callouts record — the adoption gate now
  provably reads false until a successful `Load()`.

### E-03 — Transport compaction inherits the removed boarder's warp state — VERIFIED-DEFECT (source, AUDIT-E §8 / AUDIT-CONSOLIDATED E-03), FIXED
- Evidence: the transport validation walk decremented
  `g_ptx.loading` only when `loading > i`. When the
  removed prisoner WAS the current boarder
  (`i == loading` in the Loading stage), the next
  prisoner shifted into his slot but `g_ptx.step`/`at`
  still described the removed prisoner's load: with his
  warp already issued (`step == 1`, `at` = the 3 s
  confirmation deadline), the shifted prisoner got no
  enter task or warp and the whole job fail-cleaned at
  the stale deadline. The same shape in Walkup: the
  driver's go-to names `ped[0]`, and compacting `ped[0]`
  away left the driver walking to the removed prisoner's
  position until the 20 s walk timeout.
- Fix: on compaction, the stale sub-state resets for the
  shifted prisoner — Loading with `i == loading`:
  `step = 0`, `at = now + kPtxEnterMs` (the fresh enter
  window the Walkup→Loading transition uses), so his
  enter/warp ladder runs from scratch; Walkup with the
  removed prisoner as the walk target (`i == 0`):
  `step = 0`, `at = now`, so the go-to re-issues to the
  new lead with a fresh walk window. Survivor index
  arithmetic is exactly as audited. (Group B audit-fix
  build `a452e521…`, 2026-10-20.) Retest: commit two
  prisoners; kill/clear the first during his Loading
  confirmation beat — the second prisoner warps in and
  the job delivers instead of failing at the old
  deadline; kill the lead during Walkup — the driver
  walks to the surviving prisoner instead.

### B-01 — `CalloutModelReady` busy-waits with `WAIT(0)` — VERIFIED-DEFECT (source, AUDIT-B §5 / AUDIT-CONSOLIDATED B-01), FIXED
- Evidence: `CalloutModelReady` requested a model and
  spun `WAIT(0)` for up to 2,000 ms per model; a scene
  build invoked it up to ~6x sequentially (plus the scene
  tow and the A5 duty-prop lambda), so accepting a callout
  could park the whole plugin for ~12 s while
  `GET_GAME_TIMER` kept running — every other machine's
  deadlines burst-fired on resume. It was the only WAIT
  outside Run's loop.
- Fix: the busy-wait is deleted; all three call paths are
  staged across ticks on one plan/executor. The planners
  (`CalloutPlanScene` — the old `CalloutBuildScene`
  transcribed branch for branch, `CalloutPlaceDutyProps`,
  `CalloutTowStart`) roll every model ONCE into a stored
  plan (the game RNG is not reproducible across passes, so
  the plan pins rolled models, positions, roles and the
  post-spawn effects), and `CalloutDriveBuild` — driven
  once at accept/arrival/tow-start and per-frame from
  `CalloutsTick` — requests one step's model at a time and
  spawns it the tick it lands, applying its effects in the
  same call, so seat-into-vehicle / weapon / health
  sequences stay atomic. Resident models complete the
  build inside the accept call, exactly as before.
  Per-model deadline 2,000 ms (the old bound): a model
  that never loads fails only its step, in the old false
  return's shape (spawn skipped, seat dependents skipped
  without requesting, later steps continue). Overall
  build deadline 20,000 ms as a backstop (above the worst
  per-step sum, 8 steps x 2 s). `CalloutSceneTick500`
  stands down while the scene/props build is in flight, so
  no arrival/interaction stage opens on a half-built
  scene; the scene is Active from the accept (registry,
  12-minute deadline, off-duty teardown unchanged) and the
  accept's tail (blip, accepted log/event, Backup seam,
  panel, "En route" feed) runs on build completion. The
  tow loads as `svcStage` 4 and completes through its old
  tail; a truck model that never loads leaves `svcStage`
  0, as the old early return did. Release discipline:
  every requested model is released at create, at its
  per-model/overall timeout, and on scene end mid-load
  (`CalloutEndScene` -> `CalloutCancelBuild`) — this also
  discharges **J-05(b)** (the old timeout return leaked
  the streaming ref); J-05(a) (partner) is untouched and
  stays open. WAIT census: `WAIT(0)` in Run's loop and
  `WAIT(100)` in its pause-menu branch only. (Group D
  audit-fix build `51e10046…`, 2026-10-20.) Retest:
  accept a callout in a cold area — no freeze, the scene
  is complete on arrival; force-start several archetypes
  incl. A5 (duty props land) and a callout tow.

### C-F2 — Manhunt (A6 v16) never flees — VERIFIED-DEFECT (source, AUDIT-C §F2), FIXED
- Evidence: the planner's `kCoFxPersonaF0` effect sets
  `s.f[0] = PersonaEnsureSlot(drv)` for v16, and the
  warrant-guarantee block in `CalloutSceneTick500` fired
  for variants 0/7/16 at `s.stage == 0`, promoting stage
  0→1 as soon as the persona readied — normally during
  the drive to the scene, before arrival. The arrival
  chase gate requires `s.stage == 0 && CalloutIsChaseDesc()`,
  so it never saw stage 0: the parked driver never fled,
  `PursuitStartFromCallout` never fired, and the skin
  degenerated into a generic talk scene.
- Fix: the guarantee block now carries
  `(s.variant != 16 || s.arrived)`. The arrival block runs
  first in the tick that sets `s.arrived`, so the chase
  gate gets first claim on stage 0 and latches the pursuit
  (stage 20, or 22 unlatched); if the chase gate's own
  conditions are not met on arrival (no driver / no
  vehicle — `CalloutChaseFlee` returns with stage still
  0), `s.arrived` is already true and the guarantee
  proceeds in that same tick, as before. Variants 0/7 are
  byte-identical in behaviour; non-Manhunt chase
  descriptors never entered this block. (Group E
  audit-fix build `4abdbd2e…`, 2026-10-20.) Retest:
  force-start Manhunt — on arrival the subject flees by
  car and the pursuit latches.

### C-F3 — A6 warrant skins dead-end at stage 3 — VERIFIED-DEFECT (source, AUDIT-C §F3), FIXED
- Evidence: `CalloutDoAction` Check ID for A6 v0: 55%
  comply → stage 2, 45% → stage 3 + `CalloutFleePed`.
  But `CalloutBuildActions` yields zero rows at stage 3
  and the scene tick's threat/outcome sweep ran only for
  A2/A7 and A4-stage-7, never A6 — the scene could only
  end via Dispatch "End current" (uncounted), >650 m
  anchor abandonment, or the 12-minute deadline.
  Descriptors 49 ("Warrant For Arrest") and 50
  ("Outstanding Arrest Warrant") are BOTH variant 0, so
  one v0 fix covers both skins.
- Fix: the existing outcome seam, extended — the
  `CalloutThreatSweep` threat predicate gains the A6 v0
  stage-3 subject, and `CalloutSceneTick500` runs the
  sweep for A6 v0 at stage 3 (the A4-stage-7 call-site
  shape). A custody claim on the fled subject ends the
  call as arrested (outcome 1), >300 m away as fled
  (outcome 2), dead as resolved (outcome 0) — the
  existing counted outcome set, no new codes, no new
  menu, all through the single `CalloutEndScene` funnel
  (whose registry walk already skips custody-claimed
  peds). (Group E audit-fix build `4abdbd2e…`,
  2026-10-20.) Retest: force-start a warrant call, Check
  ID until the flee branch — catch him and claim him via
  Custody: the callout completes as arrested; run it
  again and let him get away: the fled outcome posts.

### C-F4 — Pursuit missing from the callout busy gates — VERIFIED-DEFECT (source, AUDIT-C §F4), FIXED
- Evidence: `CalloutOfferGate` omitted `PursuitActive()`;
  the A/B offer read gate (`offerInputFree` in
  `CalloutsTick`) had the same omission; and
  `CalloutMgrActivateEntry` (Manager force-start) checked
  only on-duty + callout state. The tree already knew the
  term — the Radar/ALPR suspend predicate includes it.
  Scenario: a fled stop latches a pursuit while Available
  → an offer could post and be accepted mid-chase, and
  the Manager could force-start a second scene.
- Fix: `PursuitActive()` added to all three gates. While
  a pursuit is active, no new offer posts from the
  cadence, a pending offer cannot be answered by A/B (it
  stands down in `offerInputFree`, under the standing
  `offerBtnBlock` discipline — the B that closes a menu
  still never refuses), and Manager force-start refuses
  with the tree's usual shape: a Dispatch `Notify` line
  ("Dispatch: pursuit in progress - no call can start"),
  the page stays. Cadence, expiry and every other Manager
  behaviour unchanged. (Group E audit-fix build
  `4abdbd2e…`, 2026-10-20.) Retest: start a pursuit, then
  wait — no offer posts mid-chase and a pending offer
  cannot be answered; Manager force-start refuses.

### A-01 — Truncated probe hash killed TM's reversing filter — VERIFIED-DEFECT (source, AUDIT-A §A-01), FIXED
- Evidence: `ProbeTmNatives` probed GET_ENTITY_VELOCITY
  with the 15-hex-digit literal `0xc35fbd95659582c` — a
  value in none of dev_ng / SDK / host index, so
  `g_tmn.velocity` was false on every build and the
  obstacle scan's "not reversing away" filter (forward
  velocity component < −1.0 → skip) never executed: a
  vehicle backing away from a placed obstacle was treated
  as approaching it and could trigger the brake/slow
  reaction. Fail-safe direction (the wrapper call sits
  inside the gate), silently dead.
- Fix: the literal is now the full registered hash
  `0xc35fbd95659582c4` (dev_ng commands_entity.sch:305;
  SDK wrapper + host index agree, registered: true). The
  rest of the probe block was re-glanced — every adjacent
  literal is a full 16 digits; no other truncation.
  (Group F audit-fix build `2322e4f5…`, 2026-10-20.)
  Retest: hard to stage — place a TM obstacle and have a
  vehicle reverse away from it: no brake/slow reaction
  should fire for the reversing vehicle (weaker line
  accepted: TM obstacle reactions otherwise unchanged).

### A-02 — Orphan probe hash killed the callout HATE group pin — VERIFIED-DEFECT (source, AUDIT-A §A-02), FIXED
- Evidence: `ProbeCalloutNatives` set `g_con.combatHated`
  from `has(0x60570658b60feb9aULL)` — a hash matching no
  native in dev_ng / SDK / host index, so the flag was
  always false and `CalloutCombatPed` never ran its
  `SET_PED_RELATIONSHIP_GROUP_HASH(p, 0x2246d2a3)` HATE
  pin; only the separately (and correctly) gated
  `TASK_COMBAT_PED` executed. Callout combat peds fought
  unpinned and could lose interest sooner than designed.
- Fix: the literal is now the real SET_PED_RELATIONSHIP_
  GROUP_HASH hash `0xff4beb6cff55a013` (dev_ng
  commands_ped.sch:4912; SDK + index agree, registered:
  true). Both `CalloutCombatPed` call sites re-read after
  the fix: the pin runs under `g_con.combatHated`, the
  combat task under `g_con.combat`, as intended.
  (Group F audit-fix build `2322e4f5…`, 2026-10-20.)
  Retest: a hostile callout suspect now keeps the HATE
  pin — combat sticks instead of dropping early.

### A-03 — Callout tow attached at bone 0, not the hook (−1) — VERIFIED-DEFECT (source, AUDIT-A §A-03), FIXED
- Evidence: `CalloutTowTick` called
  `ATTACH_VEHICLE_TO_TOW_TRUCK(s.svcVeh, target, false,
  MakeVec(0.0f, 0.0f, 0.0f))` — `false` for the INT
  VehicleBoneIndex parameter is bone 0, with a zero
  offset. The tree's §20 tow documents MG's shipped
  arguments verbatim: bone −1 (the hook), offset
  (0.0, −1.5, 0.0); the callout path was the census's
  single bool-literal→INT-parameter site, so a towed
  callout car hung at the wrong point on the truck.
- Fix: the callout call now mirrors the §20 site exactly
  — `-1, MakeVec(0.0f, -1.5f, 0.0f)` — with the §20
  rationale comment carried alongside. No other argument
  or behaviour changed. (Group F audit-fix build
  `2322e4f5…`, 2026-10-20.) Retest: a callout scene tow
  hangs the car on the hook like the §20 stop tow, not
  at bone 0.

### G-F3 — DoorLock not sole authority: MRPD lobby writer fought it — VERIFIED-DEFECT (source, AUDIT-G §F-G3), FIXED
- Evidence: `ApplyMrpdDoors` (station-access section)
  called `SET_LOCKED_UNSTREAMED_IN_DOOR_OF_TYPE(...,
  locked=false, ...)` for the two MRPD lobby door models,
  and `MrpdDoorsTick` re-applied it every 1 s while the
  player was within 300 m of MRPD. DoorLock's enforcement
  re-asserts its recorded state on the same native at
  ~1 s cadence, so at MRPD the two writers alternated and
  a player's DoorLock lock never reliably won —
  contradicting his sole-authority policy (doors unlocked
  by default, first acquisition applies + records, player
  toggles win after, DoorLock only).
- Fix: `ApplyMrpdDoors` now skips the write for any door
  DoorLock has claimed. The query is a new helper in the
  DoorLock section, `DoorLockClaimed(model, x, y, z)`
  (forward-declared above `ApplyMrpdDoors`), which matches
  by DoorLock's own table key: model + coords rounded to
  0.1 (`DoorRound01`) via the existing `FindDoorEntry`.
  A claimed door — locked OR unlocked — is owned by
  DoorLock's enforcement from then on, including its
  default-unlock acquisition; doors DoorLock has never
  claimed keep the station pass's unlock assertion, so an
  untouched lobby door stays unlocked. DoorLock's own
  behaviour, both 1 s cadences, the 300 m radius and the
  door set are unchanged. (Group G audit-fix build
  `56aa7de0…`, 2026-10-20.) Retest: at MRPD, lock a lobby
  door via DoorLock — it STAYS locked while inside the
  station; unlock it — it stays unlocked; untouched lobby
  doors still passable.

### G-F1 — Snapshot `maxHealth` captured but never restored — VERIFIED-DEFECT (source, AUDIT-G §F-G1), FIXED
- Evidence: `CaptureSnapshot` reads
  `GET_ENTITY_MAX_HEALTH` into `CivSnapshot.maxHealth`,
  serialized as word 3, parsed and self-test-roundtripped
  — but neither restore path applied it:
  `SET_ENTITY_MAX_HEALTH` appeared nowhere in main.cpp,
  so `FinishRestore` / `LockerFinishRestore` set health
  against the restored model's default max and any higher
  captured health was clamped away.
- Fix: both restore paths now apply
  `ENTITY::SET_ENTITY_MAX_HEALTH(ped, g_civ.maxHealth)`
  BEFORE `SET_ENTITY_HEALTH`, on the same re-fetched ped
  handle, with the neighbouring restore calls' discipline
  (unconditional core-native calls, no probe gate — the
  native is three-way verified: SDK natives.h:3149 wrapper
  `SET_ENTITY_MAX_HEALTH(Entity, int32_t)`, hash
  `0x8fbb27c41710f120`; host native-index registered:
  true, same hash/signature; dev_ng
  commands_entity.sch:219, same hash). Guarded on
  `g_civ.maxHealth > 0`: `ParseSnapshot` validates only
  the model, so a zero word 3 (zero-padded / legacy
  record) can reach a restore, and setting a max of 0
  would be worse than the model's default. (Group G
  audit-fix build `56aa7de0…`, 2026-10-20.) Retest: a
  civilian snapshot with non-default max health (if
  stageable) — off-duty / recovery restore returns health
  against the captured max, not the model default.

### B-03 — EMS phase 1 (working) has no backstop timer — VERIFIED-DEFECT (source, AUDIT-B B-03 / AUDIT-CONSOLIDATED B-03), FIXED
- Evidence: `EmsTick` capped phase 0 at 180 s and phase 3
  at 300 s, but phase 1 had no overall timeout: in
  `EmsWorkBeat` a Treat patient whose medic is >4 m away
  (2D) gets `treatAt` pushed +2 s per beat indefinitely,
  so a penned patient with a live medic and a live
  ambulance looped phase 1 forever and `g_ems.active`
  blocked any new EMS incident.
- Fix: phase 1 now carries the same 180 s overall cap as
  phase 0 — a new constant `kEmsWorkTimeoutMs = 180000`
  in the EMS constants block (phase 0's cap is an inline
  literal there, so there was no named constant to
  reuse), checked at the head of the phase-1 branch in
  `EmsTick` as `now - e.phaseAt > kEmsWorkTimeoutMs`.
  The stamp needs no new code: `phaseAt` is already set
  on every entry into phase 1 — the phase 0 -> 1
  transition in `EmsTick` is the census's only
  `e.phase = 1` assignment, and it sets `e.phaseAt = now`
  alongside. On expiry the incident exits through phase
  0's timeout path exactly: the bare `EmsResetIncident()`
  (zone removed, patients released, incident inactive) —
  no unit is freed and no report is posted beyond that
  reset, exactly as phase 0's timeout does. The
  per-patient `treatAt` mechanics, the phase ≤1
  ambulance-loss reset, the Wait/Treat/Load per-patient
  resolutions and phase 3's 300 s timer are untouched.
  (Item 9 audit-fix build `0e56b5a4…`, 2026-10-20.)
  Retest: normal EMS incidents complete as before; a
  stuck working phase now resolves within ~3 minutes,
  freeing the incident slot for a new EMS call.

### B-04 — Felony-stop occupant exit has no timeout — VERIFIED-DEFECT (source, AUDIT-B B-04 / AUDIT-CONSOLIDATED B-04), FIXED
- Evidence: `BackupFelonyTick` stage 1 issued
  `TASK_LEAVE_VEHICLE` once per occupant (`felonyAt`
  doubling as the issued flag) and returned while he was
  in any vehicle, with no per-occupant deadline; a seated
  occupant who never exited (blocked door, task refusal —
  or the `leaveVeh` probe down, so no task was ever
  issued) stalled the felony stop for the stop's whole
  lifetime.
- Fix: a per-occupant deadline, `felonyOccDue[4]` on the
  felony state alongside `felonyOcc[4]`, stamped when the
  occupant is ordered out (the same tick branch that sets
  `felonyAt = now`, so the deadline runs even when the
  `leaveVeh` probe is down) at `now +
  kBkFelonyOccTimeoutMs` (**15,000 ms** — the machine's
  own neighbourhood scale: the boxing stage is 4 s and
  the K9 caps are 12 s; 15 s leaves a complying occupant
  ample time to exit and still bounds the stall).
  `BackupFelonyStart` zeroes the array. On expiry with
  the occupant still seated, the tick advances past him
  exactly like the existing dead/gone, custody and
  fleeing paths — feed line ("occupant did not exit -
  moving on"), `++felonyCur`, `felonyAt = 0` — and the
  stage completes when all occupants are processed. No
  custody is claimed, he is not warped out, and no new
  task is issued to him: he remains in the car under the
  normal stop. The leave task is NOT re-issued first:
  `felonyAt` doubles as the issued flag, so a re-issue
  would need a second flag + deadline pair the machine
  does not have — the backstop advances directly. Stage
  0/2, the end conditions (stop inactive / vehicle
  mismatch / speed >3), the claim flow for occupants who
  do exit, and the hands-up-last ordering rule in
  `BackupFelonyTick` are untouched. (Item 9 audit-fix
  build `0e56b5a4…`, 2026-10-20.) Retest: an occupant who
  refuses to exit no longer stalls the felony stop — the
  procedure advances past him after ~15 s and completes.

### B-05 — Pursuit roadblock deployment not cleaned up on bail — VERIFIED-DEFECT (source, AUDIT-B M18 / AUDIT-CONSOLIDATED §5 item 10), FIXED
- Evidence: `PursuitDeployTick500` returns early when the
  suspect vehicle is gone, and `PursuitBail` never called
  `PursuitDeployCleanup` — on a bail with a deployment
  rolling or set, the composition props stayed in the TM
  placed set and the deployment units stayed
  roadblock-flagged for the whole foot pursuit, cleaned
  only at `PursuitFinish`.
- Fix: `PursuitBail` calls `PursuitDeployCleanup()` as its
  first act, before the foot-pursuit setup — the same
  funnel every other deployment exit already reaches
  (endings, fail, bypass despawn, routed-away stand-down).
  The cleanup is idempotent when no deployment is active
  (it returns on `depStage == 0`), and the tick's early
  return is unchanged. (Item 10 cleanup-pack build
  `29e098ea…`, 2026-10-20.) Retest: bail with a roadblock
  deployment rolling or set — props and roadblock units
  are cleaned at the bail, not at pursuit end.

### D-F06 — Roadblock prop models released only on the success path — VERIFIED-DEFECT (source, AUDIT-D F-D06), FIXED
- Evidence: `PursuitDeployStart` requested the cone /
  barrier / strip (+ work-light at night) models in
  parallel with the drive-in; the matching
  `SET_MODEL_AS_NO_LONGER_NEEDED` calls existed only
  inside `PursuitDeployPlaceProps` (the success path).
  Every stage-1 failure and any pursuit ending while the
  deployment was still rolling (via
  `PursuitDeployCleanup`, which released no models) held
  the refs for the session, and repeated failed
  deployments stacked refcounts on the same models.
- Fix: requested-model tracking on the pursuit state —
  `depReqModels`, a bitmask (1 cone, 2 barrier, 4 strip,
  8 work light) set at request time in
  `PursuitDeployStart` (the light bit only when the night
  request is actually made). One helper,
  `PursuitDeployReleaseModels()`, releases exactly the
  flagged models and clears the flags;
  `PursuitDeployPlaceProps`' success path calls it
  instead of its four unconditional releases, and
  `PursuitDeployCleanup` — the single funnel every exit
  (finish / fail / bypass / stand-down / bail after
  B-05) already reaches — calls it first, so a failure
  or mid-roll ending releases what the success path
  would have, and no model is ever released twice.
  (Item 10 cleanup-pack build `29e098ea…`, 2026-10-20.)
  Retest: repeated failed roadblock deployments (deny /
  timeout / suspect past the block) — no model-pinning
  symptoms over a long session (indirect: session
  stability).

### D-F07 — K9 dog model requested per request, never released — VERIFIED-DEFECT (source, AUDIT-D F-D07), FIXED
- Evidence: the K9 request path in
  `BackupRequestUnitImpl` requested the shepherd model
  `0x431FC24C` per K9 request, while `BackupFreeUnit`
  released only the unit's `vehModel` / `pedModel` —
  every K9 request, including staging timeouts and
  dismissals, held the dog model ref for the session.
- Fix: `BackupFreeUnit` now releases `0x431FC24C` when
  the freed unit is a K9 unit (`u.type == kBkK9`) or
  holds a dog (`u.dog`), beside the veh/ped releases.
  Verified in source that every K9 exit funnels through
  `BackupFreeUnit`: the staged-load timeout and spawn
  failures in supervision, the dismissal release at
  range, crew-down, the EMS slot frees and
  `BackupTeardownAll` — a unit slot is reset nowhere
  else (the only other `BackupUnit()` assignment is the
  request path's fresh-slot initialisation). (Item 10
  cleanup-pack build `29e098ea…`, 2026-10-20.) Retest:
  call and dismiss K9 repeatedly — no model-pinning
  symptoms over a long session (indirect).

### J-04 — Spike strip strands at the placed-set cap, mis-flags a bystander prop — VERIFIED-DEFECT (source, AUDIT-J J-04 / row E13), FIXED
- Evidence: spike placement in `PursuitStripTick500`
  called `TmRegisterPlaced` without the before/after
  `placedCount` check every other creator performs, then
  unconditionally flagged `placed[placedCount - 1]`
  pursuit when `placedCount > 0`. At the 250 cap the
  strip object existed unregistered, the last
  pre-existing prop was wrongly pursuit-flagged (pursuit
  cleanup would delete it), and `PursuitStripCleanup`'s
  placed-set search missed, so the strip stood forever.
- Fix: the placement now mirrors `PursuitDeployProp`
  verbatim in shape — capture `placedCount` before
  registering, compare after; on no registration the
  strip is `DELETE_OBJECT`'d on the spot (through the
  same `g_tmn.deleteObj` probe guard the reference
  creator uses), nothing is flagged, `stripObj` is never
  pointed at the deleted object, and the strip stage
  resets to 0. Only an actually-registered strip is
  flagged and recorded. (Item 10 cleanup-pack build
  `29e098ea…`, 2026-10-20.) Retest: deploy a spike strip
  with a full 250-prop scene — no stranded strip, and
  no bystander prop deleted at pursuit end.

### J-05 — Two `REQUEST_MODEL` paths never release the model — VERIFIED-DEFECT (source, AUDIT-J J-05 / row R6), FIXED (a); (b) discharged by Group D
- (a) Partner: the partner toggle requested the model
  into `g_bk.partnerModel`; no
  `SET_MODEL_AS_NO_LONGER_NEEDED(partnerModel)` existed
  anywhere — not on spawn, not on the load-timeout
  stand-down, not on partner release. Fix:
  `partnerModel` is request bookkeeping only (verified:
  its sole reads are stage 1's `HAS_MODEL_LOADED` poll
  and the `CREATE_PED`; nothing re-reads it for a
  respawn), so `BackupPartnerTick` releases it
  immediately after the `CREATE_PED` call — the tree's
  dominant spawn pattern (cf. the booking guard) —
  covering success and spawn-failure alike. The
  abandonment paths release it under a stage-1 guard, so
  a model already released at spawn is never released
  twice: the load-timeout stand-down in
  `BackupPartnerTick`, a toggle-off mid-load in
  `BackupPartnerToggle`, and a mid-load
  `BackupTeardownAll`.
- (b) Callout staged loads: DISCHARGED by campaign
  Group D's planner/executor rework (see B-01): the old
  `CalloutModelReady` no longer exists (verified — the
  name survives only in a comment), and the executor's
  release discipline covers create, per-model/overall
  timeout and scene-end mid-load. Not touched by this
  pack. (Item 10 cleanup-pack build `29e098ea…`,
  2026-10-20.) Retest: toggle the partner on/off
  repeatedly, including mid-load — no model-pinning
  symptoms over a long session (indirect).

### J-06 — Garage claim drops an in-flight preview load without releasing its model — VERIFIED-DEFECT (source, AUDIT-J J-06 / row E1), FIXED
- Evidence: `GarageDeletePreview` releases
  `previewWantModel` when `previewStage == 1`;
  `GarageClaimPreview` zeroed `previewStage` /
  `previewWantModel` directly without that release, so
  a deferred swap in flight while a standing preview was
  claimed pinned one model per claim-during-swap.
- Fix: `GarageClaimPreview` releases `previewWantModel`
  under the same `previewStage == 1 && previewWantModel`
  condition, before zeroing the fields, mirroring
  `GarageDeletePreview` exactly. (Item 10 cleanup-pack
  build `29e098ea…`, 2026-10-20.) Retest: claim a preview
  mid-swap repeatedly — no model pin (indirect: session
  stability).

### D-F01 — Two Chiliad zone entries dead; Mt Chiliad summit / PalFor resolved to Blaine — VERIFIED-DEFECT (source, AUDIT-D F-D01 / AUDIT-CONSOLIDATED §5 item 11), FIXED
- Evidence: the generated zone table in
  `src/backup_tables.h` carried case-distinct duplicates
  from regions.xml — `"MTCHIL"→2 (Blaine)` sorted before
  `"MTChil"→4 (Chiliad)`, and `"PALFOR"→2` before
  `"PalFor"→4` — while the runtime compare
  (`BackupZoneEq`) is case-insensitive and
  `BackupRegionForZone` is first-match, so both zone ids
  resolved Blaine (2) in any casing and the Chiliad (SAPR)
  column was unreachable from the summit and the PalFor
  tract. Machine-checked as the only two case-insensitive
  collisions in the 96-zone table.
- Fix: implemented in the generator
  (`tools/gen_backup_tables.py`), not the emitted header,
  so a regen cannot revert it: within a case-variant
  collision group the priority winner (the region inserted
  first per the documented overlap priority — Chiliad over
  Blaine) is emitted first; every other row keeps its
  sorted position. Regenerated header diff = exactly the
  two row moves (`MTChil` above `MTCHIL`, `PalFor` above
  `PALFOR`); the row multiset and the 96-zone count are
  unchanged. Verified by simulating the case-insensitive
  first-match lookup over every spelling of all 96 zones
  (as-written / lower / upper) before and after: only the
  six spellings of the two collision groups changed,
  2 → 4; no other zone's resolution moved.
  `BackupRegionAt` (roadblock / EMS anchors) shares the
  function and inherits the fix. Regression guard:
  `BackupPickSelfTest` now also pins `MTChil→4` and
  `PalFor→4` beside the existing `CMSW` assert (asserts
  added inside the existing function — the printed
  self-test shape/counts are unchanged). (Item 11 build
  `cf876aab…`, 2026-10-20.) Retest: request backup on the
  Mt Chiliad summit and at Paleto Forest — SAPR/state
  units can arrive, not only sheriff.

### D-F02 — Surrender's "sustained 4 s stationary" neither sustained nor re-checked at trigger — VERIFIED-DEFECT (source, AUDIT-D F-D02 / AUDIT-CONSOLIDATED §5 item 11), FIXED
- Evidence: in `PursuitTick500`'s vehicle mode,
  `boxedSince` was set when boxed && speed <0.5 but
  cleared only when `!boxed` — not when the suspect moved
  while still boxed — and the trigger checked only
  `now - boxedSince >= 4000`, with no live speed/boxed
  re-check. Discontinuous stationary fragments accumulated
  toward the 4 s, and a suspect could be surrendered
  (engine off, pinned, hands-up) while driving away with
  two officer cars still within 12 m.
- Fix: `boxedSince` now resets on ANY beat that is not
  (boxed && speed <0.5) — movement at ≥0.5 m/s breaks the
  accumulation, boxed or not, mirroring `stillSince` in
  the same function — and the trigger additionally
  re-checks the live conditions (`boxed && speed < 0.5f`)
  beside the elapsed 4 s. Thresholds (0.5 m/s, 4000 ms,
  ≥2 officer vehicles within 12 m) and the surrender
  effects (engine off, pin, hands-up, claim/ending path)
  are unchanged; the bail/lost/wrecked endings and the
  phase machine are untouched. (Item 11 build
  `cf876aab…`, 2026-10-20.) Retest: box the suspect, let
  him creep/drive briefly mid-box, then hold him still —
  surrender only after a CONTINUOUS ~4 s stationary,
  never while he's moving.

### E-04 — `CustodyToStanding` never cleared the ped's current task — VERIFIED-DEFECT (source, AUDIT-E §8 E-04 / AUDIT-CONSOLIDATED §5 item 12), FIXED
- Evidence: `CustodyToStanding` detached the grab, dropped
  the blip, reset state/watch and re-presented only if
  cuffed — it issued no task clear. Two convicted exits:
  (a) Follow toggle-off / officer-enters-vehicle with an
  UNCUFFED arrested ped — `TASK_FOLLOW_TO_OFFSET_OF_ENTITY`
  was never revoked and `CustodyArrestLeg` early-returns
  on `!cuffed`, so he trailed the officer forever while
  reading standing Arrested; (b) Cancel Transport during
  Loading step 0 (enter task in flight) — the prisoner
  seated himself in the dismissed van afterwards. The
  same shape sat on `CustodyTransportFail`'s Loading path
  (both route through `CustodyToStanding`).
- Fix: `CustodyToStanding` now clears the ped's current
  task as part of the return, under the tree's standing
  discipline (`ProbeStopNatives()` + the `g_sn.clearTasks`
  probe gate — the `CustodyGrab` / `CustodyStandStill`
  shape), placed BEFORE its cuffed re-presentation so the
  cuffed idle it issues is not cleared with the old task.
  Caller census (all 12 call sites re-read): Grab
  toggle-off, Follow toggle-off, `CustodyTransportFail`,
  `CustodyTransportCancel`, the supervision Held /
  Follow officer-in-vehicle legs, the Held attach-loss
  stand-down, the Entering vehicle-gone and warp-fallback
  legs, the Seated vehicle-gone / no-longer-seated legs,
  and the no-live-officer Held sweep — none issues a task
  before the call and relies on it surviving, and none
  issues one after except through the standing owners.
  Standing self-heal verified: a detained ped's hands-up
  is re-issued by the S1 watchdog on the next scan
  (`holdAt` is zeroed by the return; the task-active,
  duration-extension and shipped-cadence branches all
  re-issue from that state), a cuffed arrested ped is
  re-presented inside the call and maintained by the
  arrest leg, an uncuffed arrested ped simply stands.
  (Item 12 behaviour-pack build `7e71495f…`,
  2026-10-20.) Retest: arrest, uncuff, Follow on →
  Follow off — he stands and does not trail you; Cancel
  Transport during the boarding beat — the prisoner
  stays standing and never seats himself in the
  dismissed van.

### E-05 — Coroner eligibility: mid-treatment deaths invisible; only the first scan-dead body reachable — VERIFIED-DEFECT (source, AUDIT-E §8 E-05 / AUDIT-CONSOLIDATED §5 item 12), FIXED (primary); multi-body remainder stands
- Evidence: `EmsBeginClearing`'s body pick is bounded by
  `!body` over patients with `cls == kEmsClsDead` — the
  first registered deceased only. Separately, a patient
  dying under treatment in `EmsWorkBeat`'s housekeeping
  incremented `deceased` and resolved Left but kept
  `cls == kEmsClsTreat`, so a lone mid-treatment death
  yielded `deceased > 0` with NO `kEmsClsDead` patient:
  no coroner was ever requested.
- Fix (primary): the housekeeping death resolution now
  sets `pat.cls = kEmsClsDead` alongside the existing
  `++e.deceased` / Left resolution, so the clearing body
  pick finds him. Every `cls` consumer was checked before
  the change: registration's initial state (scan-time
  only), the scan's own `deceased` increment (registration
  only — the housekeeping increment is the single count
  for this death, and a Left patient is never revisited,
  so no double-count), the phase-0 fire stand-down's
  treatable count (phase 0 precedes the work beat that
  can kill), the clearing body pick (the intended
  reader), and the report (composes from the `deceased`
  counter, not `cls`) — the EMS report is unchanged.
- **Remainder (known, not restructured):** multiple
  scan-dead bodies — the clearing/coroner flow is a
  single-body machine (one `coronerBody`/`coronerSlot`
  hand-off, one request per incident, the incident
  resets as the coroner chain takes over), so only the
  first dead body reaches the coroner and any further
  dead are still released at `EmsResetIncident`
  unexamined. Extending it would require queuing bodies
  and re-dispatching as the slot frees — a restructure
  of the coroner machine, deliberately not done here.
  (Item 12 behaviour-pack build `7e71495f…`,
  2026-10-20.) Retest: a patient who dies during
  treatment now gets a coroner + autopsy report.

### D-F03 — Roadblock preference loop posted a named denial per fallback type — VERIFIED-DEFECT (source, AUDIT-D F-D03 / AUDIT-CONSOLIDATED §5 item 12), FIXED
- Evidence: `PursuitDeployStart`'s per-car loop tries
  Patrol → State → K9 through the shared request path;
  each failed attempt posted its own `BackupDenyFeed`
  line although the request as a whole had not been
  denied (cap-full tap = 3 cap lines + the aggregate
  line; Patrol-empty-but-State-succeeds still told the
  player Patrol was denied).
- Fix: a `quietDeny` parameter on
  `BackupRequestUnitImpl` suppresses the three named
  denial sites (cap, no vehicle staffed, no officer
  staffed). Only `BackupRequestRoadblockUnit` — whose
  sole caller is the preference loop — passes it; the
  plain and anchored wrappers pass false, so direct menu
  requests (Assist / Pursuit / Tactical pages, panic,
  auto-dispatch, EMS anchors) keep their named denials
  byte-identical. Types tried, their order and the
  composition counts are unchanged; the aggregate
  "roadblock denied - no unit available" line on total
  failure (and nothing on success) is the loop's only
  denial voice now. (Item 12 behaviour-pack build
  `7e71495f…`, 2026-10-20.) Retest: roadblock at cap →
  exactly one denial line; roadblock with Patrol
  unstaffed but State available → the block deploys with
  NO denial line.

### D-F04 — Two package success feeds unconditional on request results — VERIFIED-DEFECT (source, AUDIT-D F-D04 / AUDIT-CONSOLIDATED §5 item 12), FIXED
- Evidence: (a) `BackupRequestPackage(true)` (Panic)
  ignored all five `BackupRequestUnit` return values,
  then always posted "Backup: PANIC - all available
  units rolling" and logged `panic 5` — at cap the player
  got five cap denials followed by a false success line.
  (b) `BackupAutoPanicDispatch`'s escalation branch
  ignored the request result and always posted
  "escalating, heavier units rolling" (and logged the
  dispatch); its base-package branch in the same function
  counted `sent` correctly.
- Fix: both paths count actual successful dispatches,
  mirroring the base branch's `sent` counting. Panic:
  `sent` counts the five requests; the success line
  (wording unchanged) posts only when `sent ≥ 1` and
  `BackupLog("panic", sent, 0)` records the true count —
  at 0 the per-request named denials are the whole
  story. Escalation: the single request's result is
  counted (1/0); the "escalating" line and its
  `autopanic` log post only when the unit actually
  rolled. The 120 s auto-panic cooldown consumption
  (the caller's, already consumed before dispatch) is
  unchanged. (Item 12 behaviour-pack build
  `7e71495f…`, 2026-10-20.) Retest: Panic at cap →
  denials only, no "all units rolling" line; auto-panic
  escalation with nothing dispatchable → no
  "escalating" line.

### G-F4 — Duty-point table divergence: PHASE4 §1 vs code vs stations.xml — OPEN, HIS DECISION (AUDIT-G F-G4 / AUDIT-CONSOLIDATED §5 item 13; tabled 2026-10-20, campaign item 13 — DO NOT ALIGN)

No code or doc change was made on this item. The three sources, verified 2026-10-20 against `src/dutyflow_tables.h` (kDutyPoints), `src/data_tables.h` (kStations) and the LSPDFR 0.4.9 `stations.xml` `<Position>` elements (in file order):

| # | Station | PHASE4-DUTYFLOW.md §1 | Code (kDutyPoints ≡ kStations) | stations.xml Position |
|---|---------|----------------------|-------------------------------|----------------------|
| 0 | Vinewood | 639.65, 8.02, 83.23 | 638.50, 1.75, 82.80 | 638.5, 1.75, 82.8 |
| 1 | La Mesa | 845.43, -1291.14, 28.26 | 826.80, -1290.00, 28.24 | 826.8, -1290, 28.24 |
| 2 | Rockford Hills | -562.97, -130.38, 38.29 | -561.65, -131.65, 38.21 | -561.65, -131.65, 38.21 |
| 3 | Vespucci | -1107.83, -844.62, 19.32 | -1108.18, -845.18, 19.32 | -1108.18, -845.18, 19.32 |
| 4 | Downtown (MRPD) | 452.57, -992.75, 30.69 (hardcoded locker) | 452.57, -992.75, 30.69, hdg 180 | 450.0654, -993.0596, 30 (entrance — doc and code agree on the hardcoded-locker exception) |
| 5 | Davis | 360.66, -1583.24, 29.29 | 360.97, -1584.70, 29.29 | 360.97, -1584.70, 29.29 |
| 6 | Sandy Shores | 1853.32, 3688.86, 34.27 | 1848.73, 3689.98, 34.27 | 1848.73, 3689.98, 34.27 |
| 7 | Paleto Bay | -449.12, 6012.51, 31.72 | -448.22, 6008.23, 31.72 | -448.22, 6008.23, 31.72 |
| 8 | (order differs) | LSIA: -798.68, -2660.81, 14.02 | Beaver Bush: 379.31, 792.06, 190.41 | Beaver Bush: 379.31, 792.06, 190.41 |
| 9 | (order differs) | Beaver Bush: 381.051, 800.989, 187.68 | LSIA: -864.61, -2408.92, 14.03 | LSIA: -864.61, -2408.92, 14.03 |
| 10 | Bolingbroke | 1855.56, 2585.94, 45.67 | 1846.49, 2585.95, 45.67 | 1846.49, 2585.95, 45.67 |

Facts: the code equals stations.xml `<Position>` verbatim for all 10 non-MRPD points, in stations.xml file order, headings included — the generator's "stations.xml Position verbatim" claim is the true one. PHASE4 §1 diverges on all 10: small offsets (~0.4–18.7 m) on eight, a ~260 m different LSIA spot plus an 8/9 index swap against both other sources. Open question for StarkillerVv: was the PHASE4 §1 table an intended DIFFERENT point set (e.g. locker/interior spots rather than station entrances), or a stale extraction? If intended, the code/generator should adopt it; if stale, PHASE4 §1 should be corrected to the code. No alignment either way until he rules.

### G-F7 — `loadoutAgency` went stale across shifts — VERIFIED-DEFECT (source, AUDIT-G F-G7 / AUDIT-CONSOLIDATED §5 item 14), FIXED (clear leg); persistence leg NOT LANDED (no spare word)
- Evidence: `FinishRestore` cleared `presetModel`/`presetIdx`
  at duty-off but not `g_core.loadoutAgency`;
  `DutyLoadoutAgency()` prefers it whenever ≥ 0, so after a
  locker shift with another agency's Inventory pick, a later
  duty-on that does not pass through the locker (SET_DUTY /
  menu at a duty point) silently resolved the stale agency's
  loadout list. `loadoutAgency` was also not persisted while
  `loadoutIdx` is.
- Fix (clear leg): `g_core.loadoutAgency = -1` now lands at
  every duty-off / snapshot-consuming restore exit, in the
  same shape as the preset clears — `FinishRestore`
  (off-duty + boot recovery), `FinishDutyOffFallback`
  (the no-snapshot duty-off), and `LockerFinishRestore`
  (the locker abort restore). `ApplyPendingAgency`'s
  pre-existing clear on an agency re-pick is unchanged.
- Persistence leg — NOT LANDED, by the item's own rule: the
  LXP1 duty record (`DutyStore`, `SavedSettings<8>`,
  schema 2) has **no free/spare word** — w0 onDuty, w1
  agency, w2 station, w3 evTotal, w4 agencyExplicit,
  w5 selAgency, w6 loadoutIdx, w7 snapshotState are all
  owned. Persisting `loadoutAgency` next to `loadoutIdx`
  would require growing the record / a layout change,
  which this item forbids (no new store, no layout bump).
  Consequently `DutyStore::Load`'s bounds check for the
  persisted `loadoutIdx` remains the standing-agency check
  (the (3)-with-standing-agency fallback): with the clear
  leg landed, a persisted index can only have been written
  for the standing agency's own shift in the normal flow;
  the owning-agency check lands if and when the record
  gains a word through a separately approved layout change.
  (Item 14 small-correctness-pack build `101c669d…`,
  2026-10-20.) Retest: locker shift with another agency's
  Inventory pick → off duty → duty-on at a point WITHOUT
  the locker → the loadout resolved is the standing
  agency's, not the stale one.

### G-F6 — Selector delivery path (b) dropped dialled extras — VERIFIED-DEFECT (source, AUDIT-G F-G6 / AUDIT-CONSOLIDATED §5 item 14), FIXED
- Evidence: path (e)'s completion (the `wantClaim` landing
  in `GarageSceneTick`) replays `SceneApplyPendingExtras`,
  and path (a) carries the extras on the claimed preview
  entity itself, but path (b) in `SceneSelectContinue`
  (his tracked vehicle already is the chosen model, preview
  not claimable) applied spec/colour/wash only — extras
  toggled in the scene were silently not applied to the
  delivered car.
- Fix: path (b) now calls `SceneApplyPendingExtras` on the
  relocated tracked vehicle, at exactly path (e)'s point in
  the sequence — after the relocation to the bay, before
  `SceneApplySpawnSpec` / `SceneApplyColor` /
  `SceneWashVehicle` / `SceneDeliverInBay`. No other path
  changes. (Item 14 build `101c669d…`, 2026-10-20.) Retest:
  tracked car already the chosen model + extras dialled in
  the scene → Select & Continue delivers the car WITH the
  extras applied.

### H-02 — `CivStore::Invalidate()` discarded Save's result — VERIFIED-DEFECT (source, AUDIT-H H-02 / AUDIT-CONSOLIDATED §5 item 14), FIXED
- Evidence: `Invalidate()` ran `(void)store.Save(w);` — a
  failed invalidate write left the consumed snapshot in the
  other journal slot, and the next boot re-restored it once,
  reverting post-duty-off appearance changes. Callers:
  `FinishRestore` + `LockerFinishRestore`.
- Fix: `Invalidate()` now checks the Save result: on failure
  it retries the same zero-record write ONCE immediately;
  if that also fails it bumps `g_civInvalidateFailures` and
  flags the station log dirty, and `SaveStationLog` prints
  `civ invalidate failed count=<n>` in stations.txt. The
  journal slot discipline on the success path is identical
  (the same SavedSettings Save of the same zero record);
  the restore flow gains no refusal or blocking path — the
  failure is reported, never propagated, because duty-off
  has already completed in memory. (Item 14 build
  `101c669d…`, 2026-10-20.) Retest: not stageable on demand
  (needs a failing SD write at the duty-off instant); the
  conviction line, if it ever fires, is the stations.txt
  line above.

### H-09 — Boot marker write was load-fatal — VERIFIED-DEFECT (source, AUDIT-H H-09 / AUDIT-CONSOLIDATED §5 item 14), FIXED
- Evidence: `Initialize()` returned
  `scriptSaveFile("initialized.bin", …)`'s result as its own
  return value; an SD hiccup at load rejected the whole
  plugin over a 4-byte witness file nothing reads.
- Fix: `Initialize()` still performs the marker write at
  the same point (after the API binds + all custom natives
  register — its evidentiary value is unchanged), but casts
  the result away and returns its normal success value
  (`true`). No logging path exists that early (stations.txt
  is composed and flushed by the Run() tick, which has not
  started), so a failed marker write is silently dropped,
  as the item allows. Nothing else in `Initialize()`
  changes. (Item 14 build `101c669d…`, 2026-10-20.) Retest:
  a boot with a full/unwritable SD is not stageable —
  accept "plugin loads normally" as the weak line.

### I-F2 — Placement sessions leaked DLS/headlight actions — VERIFIED-DEFECT (source, AUDIT-I F2 / AUDIT-CONSOLIDATED §5 item 15), FIXED
- Evidence: neither placement capture (`StopPlaceCapture`,
  `TmPlaceCapture`) disabled 189/190/74, and neither the DLS
  classifier's gate nor `HeadlightTick`'s gate carried a
  placement term — while placing from the driver's seat (the
  normal case for Mark Position; the Scene page opens in a
  car for TM), a D-pad Left tap cycled the DLS stage under
  the editor and a D-pad Right tap fired the headlight
  toggle on release.
- Route (both halves; (b) is the load-bearing one):
  (b) gate terms — both classifiers sample DISABLED-AWARE:
  the DLS classifier reads `CtrlDown(kCtrlLeft)`, which ORs
  `IS_DISABLED_CONTROL_PRESSED` (groups 2, plus group 0 for
  189/190), and `HeadlightTick` reads id 74 through its
  dedicated `IS_CONTROL_PRESSED(0,74) ||
  IS_DISABLED_CONTROL_PRESSED(0,74)` sample — so
  capture-side suppression alone could never stand either
  classifier down. Both gates now carry the placement term
  via the forward-declared predicate `PlacementActive()` =
  `g_place.active || g_tm.placing` (the tree's
  CompShellOpen() pattern; both globals live below the DLS
  section), in the gate AND in each drop-classify guard, in
  the welcome gate's own shape, so a press in flight at a
  placement open is cleared, never classified. The DLS
  classifier's LB term and tap/hold classification are
  byte-identical; `HeadlightTick` gained NO custody/booking
  term — G-02 is untouched and still open. (a) capture
  suppression — both placement captures now also disable
  189/190/74 (groups 0+2): with the headlight handler stood
  down, its every-frame disable of 74 lapses, and the
  captures keep the presses (and the vanilla headlight
  cycle) from reaching the game while the editor holds the
  pad. Neither placement consumes 189/190/74 for its own
  controls (StopPlace: A/B + stick axes; TM: LB/RB rotate,
  A/B, stick — verified in both ticks), and both editors'
  reads are disabled-aware regardless.
  (Item 15 capture-pack build `ea760ff0…`, 2026-10-20.)
  Retest: seated in the duty car, open Mark Position
  placement → tap D-pad Left/Right → DLS stage and
  headlights unchanged; same in TM placement from the
  driver's seat.

### I-F3 — MenuCaptureInput lacked melee aliases 263/264 — VERIFIED-DEFECT (source, AUDIT-I F3 / AUDIT-CONSOLIDATED §5 item 15), FIXED
- Evidence: the menu capture's B family was {202, 45, 140,
  141, 142, 80, 177} — the legacy melee aliases
  `kCtrlMeleeAttack1/2` (263/264) absent, while
  `StopComboSuppressMelee` and `TmPlaceCapture` both
  disable them alongside 140–142 on the "which alias the
  port binds is not decidable from the headers" reasoning
  (the G-13 alias-block shape).
- Fix: 263/264 added to `MenuCaptureInput`'s B family in
  the siblings' exact position — immediately after
  `kCtrlMeleeAlternate` (142) — riding the same groups 0+2
  loop; nothing else in the capture set changes.
  Contradiction flagged: MENU-CHROME.md documents this
  exclusion as deliberate — that text is corrected in
  campaign item 16, not here. (Item 15 build `ea760ff0…`,
  2026-10-20.) Retest: in any LSPDNX menu, A/B presses
  throw no melee (convictable only if the port binds
  263/264 — weak line acceptable).

### I-F8 — SceneOpen's opening frame ran no capture — VERIFIED at audit pin; ALREADY FIXED in the item-15 baseline, NO CHANGE
- Evidence: at the audit pin (`78bc6999…`) `SceneOpen` was
  the only opener not calling `MenuCaptureInput()` on its
  opening frame. In the item-15 baseline (`101c669d…`)
  `SceneOpen` already ends with `MenuCaptureInput()` as its
  last statement — the fix landed in an earlier campaign
  build between the audit pin and this item. Verified in
  the current source: `SceneOpen` (called synchronously
  from `GarageSceneTick`'s prompt half on the opener press)
  captures on the opening frame, mirroring the other
  openers. Premise collapsed for this item; no code change
  was made and none is claimed. (Recorded 2026-10-20,
  item 15 build `ea760ff0…` carries the pre-existing call
  unchanged.) Retest: Vehicle Selector opening frame → no
  INPUT_TALK blip on the opener press.

## Cosmetic

### C-01 — Stale callout-descriptor comments — VERIFIED
- Evidence: struct comment (main.cpp:21153) documents tier
  as 1/2 only; the table banner (21162–21165) says "Tiers
  2/3/4 are NOT here". Since the Pursuit build, tier 3 in
  the array IS Tier 2 (14 rows; CalloutsTableSelfTest,
  main.cpp:23851, asserts t2=14 and names it).
- Fix: comment refresh in the next build that touches the
  table. No behavioural effect.

### C-02 — `coT2` TestReport field is write-only — VERIFIED, harmless
- Evidence: P1 §5 sweep — assigned in CalloutsTableSelfTest,
  never read by the writer; the T2 count prints via
  PHASE11's `puT2`. Fix: drop the field or print it; zero
  risk either way.

### C-03 — Retired menu pages keep draw/dispatch code — census note
- Evidence: pages 1, 2, 7, 9 excluded by MenuPageInMenu; their
  arms remain as defensive defaults, commented retired at
  the gate. Deliberate; listed so nobody "discovers" them
  again.

### C-04 — Zone display names hand-transcribed — FIRST-USE-WATCH
- Evidence: callout_tables.h header: zone display names are
  "the game's zone label text", transcribed into the
  generated table (94 zones). A slip shows a wrong area
  name on the dispatch card; no functional effect.
- Guard: soak watch item 8 (three cards, three areas).

## First-use watch (hardware settles each)

| ID | Item | Settles by |
|---|---|---|
| W-01 | TM/Tools `GET_ALL_VEHICLES` ABI shape (size-prefix layout + defensive clamping; the tree's one unverified ABI) | **CLOSED 2026-10-19** by the `e97408cd` instrumentation session (see CR-03): enum calls 144, maxraw 58, maxbuf0 256 (= the supplied capacity word returned untouched — buf[0] is input-only under this handler), over 0, canary 0. The size-prefix layout is the handler's real contract; consumers clamp reads to the returned count; the enum counters stay in the build as a tripwire |
| W-02 | K9 SIT indication clipset (fallback = stand-still) | soak item 5 |
| W-03 | Dispatch card advanced-feed icon parameter (char_call911 verified present in the build's texture census; the native's picture-slot convention is the watch) | soak item 6 |
| W-04 | Y-accept surface for callout offers (fallback candidate named in CALLOUTS.md) | **STALE / CLOSED (item 16, 2026-10-20)**: the shipped offer input is **A accepts / B refuses** (his 2026-10-19 order, `CalloutsTick`'s A/B read gate); no Y surface was ever built and none remains — the fallback candidate is dead text, not a watch |
| W-05 | Headlight remainder: Stanier (13) / Interceptor (2) table path exonerated in source; if lights still self-move, the discriminators are stage-0 occurrence, civilian-car occurrence, and the session's dlsmem line (PHASE2-DLS-MEMORY headlight addendum) | soak item 10 |
| W-06 | PIT sampler thresholds (yaw >35°, speed scrub >40%, effects 25%/40%) | soak item 11 |
| W-07 | IS_VEHICLE_DRIVEABLE / GET_VEHICLE_ENGINE_HEALTH probe behaviour (fail-open by design) | soak item 12 |
| W-08 | Radar/ALPR frontend beep sounds as cues (proven menu sounds, first use as cues) | soak item 13 |
| W-09 | On-foot group-2 question beyond DoorLock: menu navigation + duty-flow prompts on foot ride the same CtrlJust family that G-01 covers for the toggle | **STALE in part (item 16, 2026-10-20)**: the Left/Right half is RESOLVED by the G-11 fix (`CtrlJust`/`CtrlDown` read group 0 for 189/190); the remaining on-foot group-2 question rides with G-01's logged-toggle retest (soak items 1–2) |

## Documented seams (not flaws — carried for completeness)

norwalksheriff `<SirenSettings>` dialect unsupported ·
per-vehicle DLS pointer question open · DoorLock vehicle
mode (10 m) unbuilt · Order In · stop passengers · taxi
service after a tow · Callouts T3 unbuilt (gate met:
Backup exists) · T4 choreography unbuilt · megaphone +
radio polish deferred to the end-of-mod pass · audio
probe on hold at StarkillerVv's call · Interaction
revision notes I1–I7 unimplemented by design.

## Item 18 — cosmetic batch + §3.3 remainder (2026-10-20, final build `895d3c8119f5be653a50ccdfd951b5ba679e8696c7ca1ff8397bf78aef0fb912`, 806,912 B, ModuleId `74d399d03b9a5f261c46ec489a0eef80315aa8b7`)

One build for all code items; fingerprint 5/5, signature
PASS, post-checks PASS, zero warnings, byte-identical
double build; TASK_ARREST_PED census 0 (source + binary);
binary strings compulink 0 / compulite 0 / computelink 8.

- **I-F5 chevrons — FIXED.** (a) `MenuRowIsSlider` page-10
  case gains row 13 (DUI Checkpoint layout). (b) Locker
  row 1 (Last Duty Outfit) gains chevrons off duty — its
  A-press behaviour is unchanged. (c) `SceneDrawPanel`'s
  slider set gains the live extra rows
  (`SceneExtraIdAtRow(i) > 0` between Siren and Color;
  latch filler rows stay inert and chevron-free).
- **D-F08 K9 SIT dict — FIXED.** `BackupK9SearchStart`
  now requests `creatures@rottweiler@amb@world_dog_sitting@base`
  through the probed `g_bkn.reqAnimDict` at search start
  (the approach is the load window), and the indication
  branch re-requests if still unloaded (the custody
  pattern) before its loaded check. The SIT plays only
  when the dict reads loaded; the stand-still fallback +
  feed are unchanged otherwise.
- **D-F12 felony row text — FIXED.** The Tactical page's
  felony value now reads "Needs a stopped car"
  (`BackupFelonyStart`'s actual gates: active stop,
  phase 2, driver seated — no backup required).
- **I-F6 sub-floor labels — FIXED.** "Call Vehicle
  Insurance" → "Vehicle Insurance" (fit 0.303),
  "Request Tow Service" → "Tow Service",
  "Responded (lifetime)" → "Responded (life)",
  "Search The Vehicle" → "Search Vehicle" — all ≥ the
  0.297 floor at the tree's own metrics. The DLS footers
  (documented MENU-CHROME compromise) and the marginal
  person-card DOB were left as ordered.
- **A-04 — FIXED.** `TASK_VEHICLE_FOLLOW`'s FollowDistance
  literal is integer `12` (was `12.0f`; no behaviour change).
- **C-F7 — FIXED.** The A2 stage-0 variant-5 (Public Peace
  Disturbance) Question/Warn/Arrest/Let Go rows are removed
  from `CalloutBuildActions`: arrival runs `CalloutA2Engage`
  first (its v5 branch sets stage 1 unconditionally) and
  the page opener (`CalloutHolds`) requires `arrived`, so
  the rows could never be shown; the stage-1 rows are the
  v5 menu. The shared DoAction handlers stay (other
  variants use them).
- **D-F11 — FIXED.** The stop-unit deploy heading square
  now gates on 3 m (`3.0f * 3.0f`), aligned with the
  arrival radius, not 9 m.
- **E-07 — FIXED.** The dead `CustodyDetachGrab(e)` call
  in `CustodyBookGuardStart` is removed and the comment
  corrected (guard context is kCustSeated; DetachGrab
  requires kCustHeld). The live cells-start call stays.
- **E-08 — FIXED.** `StopServiceTick`'s kSvcLoad
  target-loss exit now logs `fail reason=target` through
  `StopServiceLog`, in the sibling exits' format.
- **G-F9 — FIXED.** The station-blip keeper's heal branch
  now re-asserts display (`kStationBlipDisplay`) and the
  station name alongside sprite/colour/short-range,
  mirroring `CreateStationBlip`.
- **G-F10 — FIXED (comments + one prose sentence).** The
  duty-point code comments no longer call 2.5 m DoorLock's
  tolerance (DoorLock's `kDoorSameFloorZ` is 1.6 m; 2.5 m
  is the duty flow's own spec), and PHASE4-DUTYFLOW.md
  §1's prose sentence is corrected the same way. The §1
  TABLE (G-F4) is untouched.
- **G-F11 — FIXED.** The snapshot self-test roundtrip now
  compares ALL captured weapons (hash + ammo), not only
  weapon [0]; the serialization is symmetric, so the
  extended check passes on this tree.
- **H-05 — FIXED (count half).** `TmSceneSave`'s Notify
  now prints the compacted saved count `w`, not
  `placedCount`. (The read-back-verify half was out of
  scope for this item and stays as AUDIT-H records it.)
- **H-07 — FIXED.** `ToolsMenuAdjustRow` snapshots the
  six persisted Tools fields and calls `Save()` only when
  one actually changed (the clamped Radius no-op press no
  longer writes the store).
- **H-10 — FIXED (comments).** TmStore's header comment
  now lists w6 (DUI checkpoint layout + 1) and w7 (spare);
  the `chkLayout` field comment no longer calls w6 a
  "spare word".
- **Skipped: none.** Every sub-item's premise survived
  contact with the current source. Explicitly untouched
  as ordered: B-10, I-F11, F-D05/F-D13+, and G-02 (the
  booking/headlight interaction — his Phase 4 call).

Retest lines for this build ride the delivery report
(chevrons on the three row classes, K9 SIT, felony text,
the four renamed labels at full size, station blip
name/display after long sessions).

## DoorLock pairing v4 — same-model discovery + durable record link (2026-10-20, post-campaign fix build `5c103d32…`)

- **Report**: StarkillerVv, 2026-10-20 21:23 — double doors still
  lock/unlock as two independent locks on the campaign-final
  lineage.
- **Conviction**: (a) partner never found for SAME-MODEL doubles.
  The centered pair scan cannot see a second leaf of the targeted
  leaf's own model (the closest own-model object to the leaf is
  itself); v3's only same-model discovery was two probes offset
  along `GET_ENTITY_FORWARD_VECTOR` of the targeted leaf — the
  sensor family already convicted for statically-placed interior
  doors on this port (the v2 heading-gate post-mortem, see
  PHASE1-DOORPAIR2.md). Off-axis probes return the targeted leaf;
  the partner is never seen. Secondary: the pair link lived only
  in the volatile pair cache — the two session records carried no
  link, so pair unity depended on re-derivation at every press.
  (When a partner WAS found, the v3 toggle did apply + record
  both in the same tick — (c) recorded-not-applied is not the
  defect; different-model discovery is proven by his v2 log:
  GENDOOR005 at 1.6 m from the toggled GENDOOR004.)
- **Fix (pairing rule as shipped)**: qualification UNCHANGED
  (nearest qualifying catalog door, ≤ 2.4 m horizontal, same
  floor, geometry only — the 1.6 m pair vs 3.0 m nearest-single
  spacing evidence keeps the band from reaching a neighbouring
  single). Discovery: the steered probes are replaced by an
  orientation-free ring of eight own-model queries at 1.4 m
  compass offsets (partner at distance d wins its nearest ring
  center at any bearing iff d < 1.848·R — covers the full band).
  Link: reciprocal pair link written onto the two session
  records at scan completion and at every paired toggle; the
  toggle resolves the recorded link first (partner record must
  exist), scan verdict second, and applies + records the new
  state on BOTH leaves in the same tick from either leaf.
  Toggle log: one line per press naming both leaves, marked
  `src link` / `src scan`. Policy untouched (unlocked by
  default, first acquisition applies + records, DoorLock sole
  authority, G-F3 claim interplay unchanged). Gates: fingerprint
  5/5, signature PASS, post-checks PASS, byte-identical double
  build, zero warnings, TASK_ARREST_PED census 0, catalog 746
  pin intact. Retest: PHASE1-DOORPAIR2.md (v4 section).

## DoorLock pairing v5 — sweep removed, raycast fan + locked-door sphere (2026-10-21, build `b3223625…`)

- **Report**: StarkillerVv, 2026-10-21 — v4's double doors STILL
  lock separately on hardware; the v4 entry above stays as
  history (its conviction was source-side only — no v3/v4 toggle
  line ever landed in a log). His rulings: keep the native apply
  path (`ApplyDoorBoth` per leaf — "it already works great with
  the native door lock system"); NO registration model, NO
  freeze/pin (DoorGateLock mechanisms, reviewed and rejected);
  "a better solution for the double doors" + a state indicator.
  Governing prep: `docs/DOOR-V5-PREP.md`.
- **Fix as shipped**: the entire v4 pairing resolution path is
  REMOVED — the 746-model `GET_CLOSEST_OBJECT_OF_TYPE` sweep
  (`DoorPairTick` + `DoorPairSyncSweep`), the pair cache as a
  pairing input, `LinkDoorPair` reciprocal links + the record
  link fields, `PairScanFinish` adoption, `PairScanRing` (net
  ~500 lines of machinery incl. state). Pairing is now a
  RAYCAST FAN at the press on the proven shape-test sensor:
  bbox centre (`GET_MODEL_DIMENSIONS` + `GET_OFFSET_FROM_
  ENTITY_IN_WORLD_COORDS`, MakeVec only) as origin, two
  object-flagged probes +/- the leaf's right vector (heading),
  2.8 m at centre height; a catalog-model hit is the partner
  (live entity, fresh coords); both leaves applied + recorded
  in the same tick via `ApplyDoorBoth`/`RecordDoor`; no hit =
  single toggle. Re-derived every press; no stored pair state.
  The toggle log gains the per-side fan verdict (`hit
  model+coords / blocked / nr / miss`, or `fan unavailable`) so
  a failure names itself.
- **Sphere** (his spec, range amended 13:58): tracked
  `locked=true` records draw `DRAW_MARKER` type 28
  (`MARKER_SPHERE` — verified dev_ng commands_graphics.sch
  MARKER_TYPE enum; `DRAW_MARKER` 0x578727d52eacada6 verified
  SDK + host index registered), scale 0.15, white 255/255/255
  alpha 128, at the record's bbox centre, ONLY while the
  player is within `kDoorInteractRange` — the same distance as
  unlock, no separate radius (his words: "not further and
  closer, that same distance"). Unlocked/out-of-range: nothing.
  Worst-case per-frame count: 2 (both leaves of one locked
  pair, player between them); expected 1.
- **Natives verified before use** (dev_ng + SDK natives.h +
  host native-index, all registered): GET_MODEL_DIMENSIONS
  0xb38ef75835faf667, GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS
  0xcacad935c0bee14f, DRAW_MARKER 0x578727d52eacada6, shape-test
  pair (already the targeting sensor).
- **Gates**: fingerprint 5/5, signature PASS, post-checks PASS,
  byte-identical double build, zero warnings, TASK_ARREST_PED
  census 0, strings compulite/compulink 0 / computelink 8,
  brace-init census 0 in the new code. Self-test delta: NONE
  (headline passed=8, counted 76; the doorlock pin is the
  catalog invariant, 746, untouched). Retest:
  PHASE1-DOORPAIR2.md (v5 section).

## Triage summary

| Class | Count | Top items |
|---|---|---|
| Crash | 2 verified, both FIXED (combined fix build `5e00b200…`, retest pending) + 1 NOT OURS | CR-01 radar note / CR-02 CompuLite list — one null-name root; CR-03 RenderThread abort inside the game's NVN command buffer (unset argument register, game-side; eight logged firings — five on 2026-10-19 radar-on drives, three on 2026-10-21 callout drives with the radar OFF and only the dispatch panel standing; draws-off run clean at 622 sweeps; accent diet shipped (panel 27 → 26); acceptance reframed to the three-callout reproducer, see CR-03) |
| Leak | 2 | L-01 roadblock cleanup unverified; L-02 graveyard saturation (bounded) |
| Logic | 14 | G-01 DoorLock group-2 read (STALE — mechanism gone, see entry); G-02 booking/headlight double-act; G-03 coverage gaps (remedied, item 17); K-02/K-03 self-test weak pins + coverage gaps (fixed, item 17); G-08/G-09 self-test check bugs (fixed); G-10 Vector3 brace-init (fixed); G-11 group-2 Left/Right sliders (fixed); G-12 recording prompt leak (fixed); G-13 placement bumper leaks — wheel + RB cover (fixed, two rounds); G-14 service drive-in flat-clock / fabricated tow (fixed) |
| Cosmetic | 4 | C-01 stale descriptor comments |
| First-use watch | 8 | W-02…W-09 (W-01 closed 2026-10-19 via CR-03 instrumentation; Phase 3 watch list, 18 items, in AUDIT-P2 §6) |
| Documented deviations/seams | 4 | G-04…G-07 (G-06 superseded by the §2b build) |
