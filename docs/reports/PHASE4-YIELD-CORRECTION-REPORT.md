# PHASE 4 — YIELD CORRECTION (amendment build)

Candidate: **6be8ac4331b89abd17ccba79323c6a4681e608803199dd2c120c957bf92a865c**
Size: 1,114,112 B — ⚠ **SAME SIZE as e9838608** (the Phase 4 migration
candidate it supersedes). SHA-256 is the only distinguisher; verify it
before copying to SD. ModuleId `26437ea92c2c9e5eab6a21a6d76b6a0ed44de1c1`.
Stacked on **e9838608** (tree verified byte-identical to
`lspdnx-src-e9838608.zip` before editing; no frozen candidate touched).
Awaiting StarkillerVv's source review + hardware run; joins no stack
on delivery. Hardware NOT TESTED.

This build implements the two follow-up amendments of 2026-11-07 14:47
to the Phase 4 GO. e9838608 was built to the original dispatch wording
and is superseded on exactly these two points; everything else in the
migration stands as delivered.

## Amendment 1 — the yield basis

**The finding** (SirenEditor candidate f4ba2bd0; hardware + the game's
own source): traffic still yields with the `yield=` leg pinned Off.
`SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON` is additive-only —
`MakeWayForCarWithSiren` fires on `GetIsSirenOn() || bActAsIfHasSirenOn`,
so the flag can make a non-sirened car be treated as sirened but can
never cancel a real siren; it is reset every AI update; and siren-light
rendering reads the same `GetIsSirenOn`, so no native splits "lights
on, traffic ignores" from a running siren. The Oct 2026 LSPDNX reading
"has_siren_on off = traffic does not yield" was LSPDNX's internal
effective state, never a game-AI gate.

**What the yield leg no longer does** (declared-format configs — the
`<Stages>` path): it never drives a `SET_VEHICLE_ACT_AS_IF_HAS_SIREN_ON`
write, in either direction — no pin at 0, no pin at 1, no per-frame
re-assert. In `DlsSirenStep` a declared stage's yield demand now plans
`setActAsIf == false` unconditionally. The native is not even consulted:
a declared leg is not inert when the native is missing (the shell's
"yield legs inert" fail-log is legacy-only now), because there is no
write for it to fail dark on.

**What the yield leg still does**: it governs LSPDNX's **mod-internal
effective siren state only** — `DlsSirenEffectiveOn` and every internal
reader of it (the traffic stop's gate/baseline reads via
`DlsSirenGateState`, the mute-toggle's live base capture, and the rest).
A declared `yield="0"` stage still reads siren-off to LSPDNX's own
logic while the car stays engaged and lit; `yield="1"` / absent reads
on. The mute leg is untouched: `SET_VEHICLE_HAS_MUTED_SIRENS` works and
still writes, in both formats.

**Ownership hygiene — `actAsIfOwed`**: a legacy yield pin IS a write,
and a write this runtime issued is owed its restore even if the world
changes underneath it. The plan now carries the flag in and out:

- a legacy pin raises it; the Auto row restores it (value = the live
  engagement) exactly once and clears it — the pre-amendment behaviour;
- a **declared** stage taking over a vehicle a legacy pin wrote on
  restores that write exactly once on the first frame (same value),
  then owes nothing and never writes again — cleanup of our own
  earlier write, not a presentation pin;
- a vehicle change or the DLS-off teardown drops the owed flag with
  the pins, exactly as the pins always died with their binding (the
  game resets the flag on its own AI cadence; it was never persistent
  state).

**Comments corrected**: every comment on the declared path that claimed
an AI effect ("so game AI treats the car as siren-off", "traffic must
not yield", "AI-facing state", "the yield pin writes the ACT_AS_IF
presentation") now states the truthful basis. The stations.txt state
line keeps its shape; on a declared muted/no-yield stage its `actAsIf`
field now reads the unpinned native value (1 while engaged — nothing
was written), where e9838608 showed the pin's 0. `hasSirenOn` still
reads 0 there: it is the mod-internal state, and the line's comment
says so. The two formats' lines are now told apart by that one field.

**The legacy fence**: legacy (undeclared) files keep their bundle
mechanism bit-for-bit, including the act-as-if write. The gate is
clean: `DlsSirenStep` receives the config's own format switch
(`cfg->hasDecl`) as an input, and with `declaredFormat=false` every
row of the pre-amendment truth table is reproduced exactly — the suite
asserts the legacy rows unchanged (below), including the restore
rows. One unreachable row is named for honesty: if the native were to
vanish mid-pin (availability is boot-probed and constant, so a pin can
only exist while it stands), the old table forgot the pin whole; the
new table clears the owed flag on that same row so the forget is
identical, rather than letting a restore fire later that the old code
would not have fired.

*Signature note*: the step's `yieldPinned` input no longer decides any
row — the demand and the owed flag carry the leg's state — and is kept
for parity with the mute leg (the shell's pin-edge logging reads the
runtime's own fields). It is `(void)`-cast in the body with the reason
stated there.

## Amendment 2 — direction × steady parity pin

e9838608 already implemented the effective-delta rule
(`DlsSteadyPeakWord`: authored `phase=` when present, else stock) and
pinned a synthetic authored-delta case. This build pins the rule at
the shared-corpus level with the real Stanier numbers
(SirenEditor fix 7045a5bc; `DIRECTION-LIGHT2-DIAGNOSIS-2026-11-07.md`).

**Construction**: the boot suite now carries the REAL stock setting-13
table — header + all 20 records, transcribed **verbatim** from the
SirenEditor host harness's `kStanHeader` / `kStanRecords`
(`sireneditor/tests/host/harness.cpp`), which transcribed it from
StarkillerVv's 2026-11-07 session log (the "header 13" / "record 13 N"
dump lines). Nothing is synthesized; the transcription was verified
value-for-value against the harness (360/360 record words + 18/18
header words equal; one slip — light 19's colour word — was caught by
that check and fixed before building). Light 2's record is the
diagnosed one: stock delta 0, tail word `0x00010102` (direction byte
set → stagger count 19, odd).

**The checks** compose the embedded police default's Stage 1 (whose
items author Direction Back, `phase= 314`, on lights 1–6) against that
table, two ways — the member class (steady master on, set {1..6},
breathe on: his diagnosed state) and Stage 1 exactly as authored
(steady master off, breathe off: all six take the peak-start-only
class):

- the six composed peak words are bit-exact against the editor's
  expected words under the effective-delta rule — lights 1–6:
  `404B19C7`, **`3CF7EA04` (light 2, named)**, `404AE596`, `3B9C93CD`,
  `4049783D`, `3C027B2B`;
- every lamp's frozen angle (start + stagger × live delta, wrapped)
  lands on π within 0.01 in BOTH classes — multiplier 0.5000 follows,
  the curve being flat at its max (the suite asserts the angle; no
  libm on device);
- light 2's word is bit-exact in the as-authored class too.

Fidelity of the expected words: the retired stock-delta rule, run over
the same transcribed table, reproduces the diagnosis report's six
pre-fix words bit-for-bit (`40490FF5`, `40490FDB`, `40490FC2`,
`40C90FD9`, `40490FDB`, `4096CBE4`), and light 2's frozen angle under
it is the report's 6.2529 — so the pin discriminates exactly the
defect: under the old rule the new checks fail on light 2 (word and
angle) and light 6 (angle 1.5628).

## Census — 204 → 211 (Check 9 / Check1 10 / Check2 185 → 192)

+7 Check2, every one accounted:

- **+4** — the siren step block's amendment rows: declared yield=0
  holds internally with the act-as-if native MISSING (no write, the
  effective state reads off); declared yield=1 (no write, no mask);
  declared takeover restoring a legacy write exactly once (a two-frame
  scenario in one site: restore on frame one, silence on frame two);
  declared Auto exit restoring an outstanding write once.
- **+3** — the Stanier parity block above: member-class six peak words
  bit-exact; member-class six frozen angles; as-authored-class six
  frozen angles + light 2's bits.
- **Changed at constant count**: the 11 legacy step rows — signature
  extended (+2 inputs) and the owed column folded into the same sites'
  assertions (a legacy pin now also asserts `actAsIfOwed`, its lift
  asserts it cleared). The legacy table they assert is unchanged.

## Host execution (beyond the standing gates)

The pure functions were extracted verbatim from the built source and
run on host, because the boot suite itself executes only on his
Switch: `DlsSirenStep` passes all 16 asserted rows (10 legacy + the
declared set + the exactly-once second frame + a declared mute-still-
writes control); `DlsSteadyPeakWord` over the transcribed table
returns exactly the six pinned words, and the unauthored control
(light 2, no authored phase) returns the stock-delta word
`0x40490FDB` as it must. The boot suite asserts the same rows on
device at his next boot (headline passed=8 preserved by construction —
no phase code changed).

## Changed files — exactly 3 of 49

- `src/dls.h` — `DlsSirenPlan` gains `actAsIfOwed`; `DlsSirenStep`
  signature + contract comment; the legacy bundle field's comment
  gains the basis correction.
- `src/dls_mem.cpp` — the step's declared yield branch + owed
  bookkeeping; the shell (`DlsSirenTick`) computes the format from
  `cfg->hasDecl`, gates the yield fail-log to legacy, drops the owed
  flag on vehicle change; `DlsOffEnterInstance` threads the new
  inputs (its release guard also names the owed flag — an
  unreachable-row robustness, disclosed here); the comment
  corrections listed above. No other behaviour.
- `src/selftest.cpp` — the step-table update + 4 rows; the Stanier
  parity block + 3 checks.

## Gates

- Incremental + clean `./build.sh` **byte-identical** (`cmp` direct),
  both `6be8ac4331b89abd17ccba79323c6a4681e608803199dd2c120c957bf92a865c`.
- Fingerprint audit **5/5**; signature audit **PASS**; post-checks
  **PASS** — on both runs.
- src manifest vs the e9838608 snapshot: exactly the 3 files above;
  build scripts and `tools/` byte-identical.
- TASK_ARREST_PED census **0**. Tests NRO `82d2bda5…` preserved.

## For the hardware run — in simple words

One thing changed about how Stage 1 feels, and it is a correction,
not a new feature: **on Stage 1 the car stays silent, but traffic
WILL still move over.** The game makes traffic yield to any car whose
siren system is engaged, and no setting can change that while the
lights are running — the only way to stop traffic moving is the siren
fully off, which kills the lights too. What `yield=` now steers is
LSPDNX's own logic only (for example, how the mod itself reads your
siren state). In the stations log, a Stage 1 line now reads
`actAsIf=1 hasSirenOn=0` where the previous build showed
`actAsIf=0` — that is this correction showing, not a new fault.
Everything else from the Phase 4 delivery (keys, stages, defaults,
overrides) is unchanged.
