# TONE-MUTE FIX — mute wins over every tone state

**Candidate `6f96fdb5`** — on base `5f6c5fad` (reproduced byte-for-byte before editing; fingerprint 5/5, signature audit pass, incremental == clean, post_checks PASS).

- SHA-256: `6f96fdb56bc34e7e25fac1c190e9f9272c2dcf3ea64719edd46c4e5f41efc650`
- Size: **1,306,624 B — ⚠️ SIZE COLLISION, three-way**: exactly the size of the base `5f6c5fad` AND of `9937c53c`. SHA-256 is the only distinguisher — verify the hash before booting.
- ModuleId: `f20498ae46ff42c4e88dab2905a6e193dc78a4cc`
- Source ZIP: `lspdnx-src-6f96fdb5.zip` (SHA-256 `1a28dc63…`, contents diff-verified against the tree)
- Diff vs base confined to 4 files: `src/dls.h`, `src/dls_mem.cpp`, `tools/host-suite/extract.py`, `tools/host-suite/batteries.cpp.inc`. `selftest.cpp` byte-identical — census **129 held**.
- Host suite: **323 passed, 0 failed** (304 + 19 new mute-gate checks).
- Tooling flag (same as the last two cycles): `candidate.sh` aborted at its stale hardcoded "182 passed" grep after the suite printed 323/0; its remaining copy/ZIP/verify steps were completed manually exactly as the script performs them.

## His report

"If you are on an other tone than wail, and you try to mute or cycle to a muted stage, you'll still be able to hear the sound."

## Diagnosis

**1. How mute is effected today — and why it works on Wail.**
Both mute paths land in ONE place: the vehicle's muted-sirens flag, written by the native `SET_VEHICLE_HAS_MUTED_SIRENS`. The manual path flips the stored latent `g_dlsMutedLatent` and writes it once at the toggle's firing (`DlsDleftFireHold`, dls_mem.cpp:2583–2587); the stage path resolves the stage's `mute=` pin and `DlsSirenTick` asserts the resolved value to the vehicle every frame (`DlsSirenStep` dls_mem.cpp:3177+, the write at :3410). In the game, that flag gates `GetIsSirenAudioOn()` (`VehicleFlags.h:38`: `!bSirenMutedByScript && …`), which `UpdateSiren` folds into its local `isSirenOn` (vehicleaudioentity.cpp:10051). The **SLOW** case — Wail — stops on it: `if(!isSirenOn)` stops the loop and drops to OFF (:10074+). That is the whole of mute's reach, and it is why muting on Wail works.

**2. How a burst asserts itself, and the exact mechanism that lets it sound through a mute.**
A burst entry is one-shot (counter written, FAST slot re-pointed, deadline armed), but the assertion is **per-frame**: while a burst lives, `DlsToneTick` re-asserts the audio entity's horn bit every tick (`if (rt.asserting && sounding) DlsToneSetBit(true)`, dls_mem.cpp:4822), against the game's per-frame StopHorn clear. On the game side, the **FAST** case of `UpdateSiren` (vehicleaudioentity.cpp:10159) has exactly one exit: `if(!IsHornOn() || isIceVan)` (:10161) — drop to SLOW. **It never reads `isSirenOn`.** Every non-Wail tone (Wail 2, Yelp, Yelp 2, Priority) is a FAST/WARNING child held up by that horn bit, so the FAST loop plays straight through any mute: the mute flag is written, honoured by SLOW, and simply never consulted by the state the burst lives in. The mod side completes the picture: neither mute path ever told the tone runtime anything — no reset, no release reached `DlsToneRt`, and the tick's `sounding` test (state == 2, dls_mem.cpp:4698) stays true because the burst's own assertion holds the machine at FAST. The burst was self-sustaining through the mute by construction.

**3. The burst timer / auto-revert interaction, before the fix.**
The deadline check ran regardless of mute (dls_mem.cpp:4674 — "the deadline is set at ENTRY and runs through mute gaps"). So a Yelp/Yelp 2/Priority burst muted mid-burst kept sounding until its deadline (up to ~8 s), and only then reverted — landing, incidentally, on a silent Wail, because the expiry's release clears the bit and the SLOW loop that follows is the one the flag gates. **Wail 2 has no deadline at all** (rest tone): muted, it sounded forever. A pending entry (tap armed, re-entry wait) was likewise untouched by mute.

## The fix

One gate in `DlsToneTick`, standing after validation/surface checks and ahead of every entry/assert block in the tick (dls_mem.cpp:4577), over two new pures (dls.h declarations; definitions dls_mem.cpp:3754 / :3765):

- `DlsToneMutedEff(mutePinned, muteValue, manualMuted)` — the effective mute, resolved exactly as the siren runtime resolves it for its own state lines: a stage's `mute=` pin governs over the manual latent **in both directions** (forced-on mutes, forced-off unmutes); unpinned, the latent is the mute. The tri-state precedence is unchanged — this is its existing resolution, read from the siren runtime's same-frame state (`DlsTick` runs the D-pad classifier, then `DlsSirenTick`, then `DlsToneTick`, dls_mem.cpp:5992 / :6077 / :6083 in the base numbering), so a stage entered this frame — or a toggle fired this frame — cancels on this frame.
- `DlsToneMuteStep(mutedEff, tone, asserting, pending)` — cancel iff muted AND live, live being the tick's own definition (the one the siren-off gate uses): selection not Wail, or a burst asserting, or an entry pending.

On cancel, the shell performs `DlsToneReset("muted")` (dls_mem.cpp:4283) — the same full release every other tone ending uses: horn bit cleared once, press counter restored to 0, a re-pointed FAST slot restored to its loaded value, selection back to Wail. Consequences, by construction:

- **Immediate and final.** The FAST loop's only support was the horn bit; the release drops it, the machine falls to SLOW, and the SLOW loop is the one the mute flag gates — silence from the next tick at the latest, for as long as the mute holds.
- **No re-assertion.** After the release nothing is asserting or pending, and the gate stands ahead of the entry blocks, so an entry a tap arms under a stage pin dies on the first tick before it can enter.
- **Auto-revert lands silent.** A cancelled burst has no deadline left to fire; expiry at Wail is the step's no-op. Wail 2's deadline-free assertion dies with the same release.
- **Leaving mute is untouched.** Unmute (hold-Down toggle, a stage forcing mute off, a pin lifting to Auto) simply stops the gate from firing; the selection stands at Wail, which sounds again through the ordinary SLOW path. The muted tap still unmutes back at Wail through its own pre-existing branch.

One deliberate consequence to name: a tap pressed while a **stage pin** holds the car muted still steps the selection and posts its feed line (the tap's mute branch covers the manual latent only, as before), and the gate then cancels that step's entry on the same frame, landing back on Wail — under a forced mute the ladder cannot advance, which is the ordered semantics ("mute cancels the burst; selection returns to Wail, muted"). Also: a sounding L3 hold tone is tone state too — mute cancels it like any burst, and the hold re-arms only on a fresh press after the mute lifts (the release clears the hold's arm state, as every final release does).

## Deliberately not touched

The tone ladder order and burst durations; the L3 hold redesign (500 ms arm, hold-contrast map) and its tick blocks; the D-pad Down tap/hold classification; the mute tri-state precedence and `DlsSirenStep`/`DlsSirenTick` (the flag writes are byte-identical); the muted-tap unmute path; `DlsToneStep`, `DlsToneRelease`, `DlsToneReset` themselves. Nothing outside the siren tone/mute seam.

## Hardware check (plain words)

Boot `6f96fdb5` (verify the SHA-256 — it shares its size with the base). On any car: tap D-pad Down to **Yelp**, let it sound, then **hold D-pad Down to mute mid-burst → the sound stops at once** and stays stopped; hold again to unmute → plain Wail. Same test starting **Yelp 2** and **Priority**, and once on **Wail 2** (the one that used to sound through mute forever). Then the stage path: start Yelp, and **cycle D-pad Left into a stage whose config forces mute on → silence the same way**. Wail mute/unmute behaves exactly as before.
