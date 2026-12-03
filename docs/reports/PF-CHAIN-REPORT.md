# PF CHAIN REPORT — pursuit-endings audit fixes PF-0 … PF-6

**Programme:** the three audit fix chains (StarkillerVv's order,
2026-11-16: "Build the 3 audit fix one by one"), chain 1 of 3 —
pursuits. Spec: `~/workspace/lspdnx-parity-audit/pursuit/`
(`PURSUIT-MASTER.md` + pp1–pp4, incl. the P-P4 verification
corrections).
**Stack base:** `8e67a040c7af7ee32e57963d6e871feba80e84f36d26753ae21c7240dad466e2`
(RECCAP-360 tip; reproduced byte-for-byte before the chain's
first edit).
**Chain tip:** `02740123bd0f756f0fb721675ce326ec1157a5cfb414e862d5a7e24453371967`
· 1,359,872 B · ModuleId `732332532d986fcbf19d89d72ab930ec944b3d69`.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** Every
> candidate in this chain is 1,359,872 B — a **seven-way**
> collision across the chain (`3f830eab` / `b15176f3` /
> `f79af273` / `7842b623` / `3c1e2b7d` / `137f2330` /
> `02740123`), distinct from the base's 1,355,776 B. Only the
> hash tells them apart.

## Seam reconciliation (audit basis f5fa285d → stack base 8e67a040)

The audits were specced against `f5fa285d`; the stack base is
`8e67a040` (RECCAP-360). RECCAP changed records storage only:
`backup_pursuit.cpp`, `callouts.cpp`, `pullover.cpp`,
`ped_menus.cpp`, `duty.cpp` and `api.h` are **byte-identical**
to the frozen audit tree, so every audit line number held
verbatim. `custody.cpp` / `core.cpp` / `records_computelink.cpp`
differ (RECCAP) — no PF seam lives in them; the CF chain will
reconcile its own seams when it starts.

## Every fix accounted for

| Fix | Verdict | Candidate | Report |
|---|---|---|---|
| PF-0 reason logging (12 values, 10 resolve sites + 3 global producers) | **Built** | `3f830eab` | PFIX-0-REPORT.md |
| PF-1 PUR-14 (two-beat sustain incl. boot-battery seam; GivenUp files nothing) | **Built** | `b15176f3` | PFIX-1-REPORT.md |
| PF-2 ped-gone grace + no wanted write | **Built** | `f79af273` | PFIX-2-REPORT.md |
| PF-3 surrendered-but-Lost + wreck/strip leg guards (P-P4 kill) | **Built** | `7842b623` | PFIX-3-REPORT.md |
| PF-4 death ending (`kPuEndDead = 5`, EMS re-key, `chase-dead`) | **Built** | `3c1e2b7d` | PFIX-4-REPORT.md |
| PF-5 bail blip re-point (explicit `if (s.blip)`, P-P4 §5.1) | **Built** | `137f2330` | PFIX-5-REPORT.md |
| PF-6 join passenger latch | **Built** | `02740123` | PFIX-6-REPORT.md |

No fix was stopped, and **no fix reached a decision owed**: every
shape was fully specced by the audit + its verification pass.
Not built, per the audit's own scoping (recorded, not defects):
the 30 s / 150 m no-visual escape tightening (design option —
the duration half is one constant, the visual-state half is not
fixable by constants); the refused-latch supervision gap (a
stop-system feature needing its own design, recorded for the
behaviour pool); the `PursuitDriveIssueFor` passenger drive-task
nuance (not an endings gap).

## Disclosed picks

- **PF-0 plumbing:** the reason rides the funnels as a
  **parameter** (one of the two shapes the audit names), and
  `PursuitFileSuspectEnding` receives it too, because PF-2's
  booking tier keys on it at the filing.
- **PF-2's confirmation test** is stamp + one full beat
  (`now - goneSince >= 500`, the struct's existing stamp
  pattern), equivalent to the two-beat count at the 500 ms beat
  cadence; the stamp beat also skips Pass 3 for that suspect
  (P-P4 §2.4's build note).
- **PF-4's `chase-dead`** is appended at the end of the callout
  reason enum (value 41, count 42) so all existing reason values
  keep their numbers; the self-test's count pin was updated in
  place inside its existing Check2.

## Counts and gates (whole chain)

Every candidate: previous tip reproduced byte-for-byte first;
fingerprint audit 5/5; signature audit PASS; post-build checks
PASS; clean build == incremental build byte-identical; host
suite **182 passed, 0 failed** at every step. Self-test census
held throughout — no Check call sites added or removed in
`selftest.cpp`; the only count that moved is the callout
end-reason pin **41 → 42** inside an existing check (PF-4 — the
audit's stated cost of the new `chase-dead` value), and the boot
headline is unchanged.

## Hardware rows (per fix — StarkillerVv's verdicts)

- **PF-0:** end pursuits several ways; stations.txt shows one
  `pursuit resolve reason=… ending …` per suspect and one
  `pursuit end origin=… reason=… ending …` per pursuit.
- **PF-1:** a one-beat off-duty flicker no longer ends a pursuit;
  a sustained off-duty/death ends it as a disengage — feed
  "Pursuit terminated", no wanted flag, no lost count on any
  suspect; Dispatch End still terminates immediately.
- **PF-2:** a point-blank despawn resolves Lost one beat later
  with `reason=ped-gone` and **no** wanted write; a witnessed
  no-visual escape still files wanted.
- **PF-3:** a surrendered suspect at range is never booked Lost;
  a wreck/strip surrender is never revoked by re-rolled dice
  (one surrender line, no bail after).
- **PF-4:** a dead suspect books `ending 5` / session `dead`,
  never "wrecked"; EMS still arms at the body; a stage-20 scene
  logs `chase-dead` at outcome 0.
- **PF-5:** at the bail the red mark moves from the car to the
  running man; passengers gain no blip.
- **PF-6:** a joining car's passengers latch as full suspects
  ("pursuit: passenger latched", panel count includes them) and
  can end every way a fresh passenger can.
