# PUR-14 GUARD — point-blank pursuit termination fix (weekend fix #1)

Built 2026-11-13 on StarkillerVv's approval (parity audit MASTER §1,
prep `~/workspace/lspdnx-parity-audit/WEEKEND-FIX-PREP.md` §1).

## Candidate

- **SHA-256:** `03aff3dd16100c1ee4beb46302dc325849254baf01c292e5000b3dcb6148000d`
- **Size:** 1,089,536 B
- **ModuleId:** `0a2a1e3113f2e30610ffb148acef619195983410`
- **Base:** `666acac1` (v0.9.4 candidate) — the untouched tree
  clean-built first and reproduced it byte-for-byte before any edit.
- ⚠ **Size collision:** 1,089,536 B is now shared by FIVE delivered
  NROs in `~/workspace` — `114ef1bf`, `c597a358` (closed
  takeover-era), `32d63cf0`, `666acac1`, and this `03aff3dd`.
  The SHA-256 is the only identity.

## The defect

`src/callouts.cpp:957` fires `PursuitEndFromCallout()` whenever ANY
chase-linked callout scene (stage ≥ 20) ends, and the callee finished
ANY active pursuit as `kPuEndGivenUp` — no check that the pursuit
belonged to that scene. A stop-born pursuit could be killed
point-blank by an unrelated callout scene ending (the
"terminated for nothing" report).

## The change (guard only — exactly one function)

`src/backup_pursuit.cpp`, `PursuitEndFromCallout()`:

```cpp
void PursuitEndFromCallout() {
    if (g_pu.active && g_pu.origin == kPuOriginCallout)
        PursuitFinish(kPuEndGivenUp);
}
```

Field spelling verified against the tree (`g_pu.origin`,
`kPuOriginCallout`) — identical to the prep's form. The guard lives
in the callee, so the one caller (and any future caller) is safe.

Linkage evidence (grep, built tree):
- `PursuitStart` latches the origin: `u.origin = origin;`
  (backup_pursuit.cpp:5484), and refuses to latch while a pursuit
  is active — pursuits are a singleton, so origin is a sufficient
  linkage check; no ped/scene matching needed.
- Stop-born: `PursuitStartFromStop` → `PursuitStart(ped, veh,
  kPuOriginStop, …)` (:5557).
- Callout-born: `PursuitStartFromCallout` → `PursuitStart(ped, veh,
  kPuOriginCallout, -1)` (:5567).

Preserved behaviour: a callout-born pursuit whose scene ends
externally (officer down / off-duty / dispatch cancel) still closes
as given-up, per the PURSUIT.md comment at callouts.cpp:950-956.

Out of scope, deliberately NOT done: the optional stations-log
"pursuit end why=…" line was offered separately and not taken — no
such line exists in this build (grep-verified absent). callouts.cpp
is untouched.

## Desk verification

- `PursuitFinish(kPuEndGivenUp)` call sites in the built tree:
  exactly **3**, as the prep required —
  backup_pursuit.cpp:5879 (inside `PursuitEndFromCallout`, now
  origin-gated), :6885 and :6889 (the pursuit-tick off-duty /
  officer-dead exits, untouched). (The enum declaration and the
  `PursuitFinish` switch case are not call sites.)
- Manifest diff vs the `666acac1` source ZIP: file list identical
  (74 files); contents differ in exactly one file,
  `src/backup_pursuit.cpp`. Source ZIP verified byte-identical to
  the built tree file by file.

## Gates

- Base reproduction: clean build of the untouched tree ==
  `666acac1…` byte-for-byte ✓
- Fingerprint audit: **5/5** · Signature audit: **PASS** ·
  Post-checks: **PASS** (clean and incremental)
- Clean == incremental: **byte-identical** (incremental recompiled
  exactly one unit: backup_pursuit.cpp)
- Host suite: **160 passed / 0 failed** (unchanged)
- Self-test census: **112** (Check 9 / Check1 10 / Check2 93),
  unchanged — logic-only guard, as expected

## Hardware proof rows (his boot — source-proven ≠ hardware-proven)

- **(a)** A stop-born pursuit is live while an unrelated callout
  scene ends → the pursuit **survives** (no given-up close).
- **(b)** A callout-born pursuit whose scene is cancelled → the
  pursuit **ends as given-up**, exactly as before this build.

## Deliverables

- `~/workspace/lspdnx-03aff3dd.nro` — SHA-256 above, verified on disk
- `~/workspace/lspdnx-src-03aff3dd.zip` — SHA-256
  `2330e5daaec2973aaa07ef4e64dbe11071521e1a7f941e3ab17af11934add89e`,
  74 files, byte-identical to the built tree
