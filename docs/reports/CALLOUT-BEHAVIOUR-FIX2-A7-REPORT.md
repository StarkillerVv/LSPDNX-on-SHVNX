# CALLOUT BEHAVIOUR FIX 2 — A7 robberies: the robber aims at the clerk from spawn

**Candidate:** `552d8cac0c69e6800a472df554c97e23a361acb3217e917ca058cf45f157fa14`
**Size:** 1,167,360 B — ⚠ **six-way size collision** at this size (`0209ead8`, `a318a62b`, `c510560a`, `c5b93184`, `e385b303`, and this `552d8cac`). SHA-256 is the only distinguisher; verify by hash before booting.
**ModuleId:** `fd3a442e7cc4022ff1f120170f2816132705c0a4` · badge v0.9.4
**Base:** `e385b3031eeddef7ae2e8447e0a1bec82aed5ffa9e9aaacfc653f26b81b30200` (Behaviour Fix 1), clean-reproduced byte-for-byte before any edit.
**Manifest diff vs the `e385b303` source ZIP:** exactly `src/callouts.cpp` + `src/callouts.h`.

## The defect (from the behaviour audit)

Audit rows #63–66 (A7 — robbery in progress): the robber stood holding a pistol,
**aiming at nothing**, until the officer's arrival fired `A7Engage`. A robbery
that is not in progress until you arrive. PC's original aims from spawn:
`Suspects[0].Tasks.AimWeaponAt(ShopKeepers[0], -1)` (Assorted Callouts,
`StoreRelated/StoreRobbery.cs:149`), keeper `PutHandsUp(-1)` (line 150).

## What changed

1. **New spawn effect `kCoFxAimAt` (14)** in the scene builder's Fx pass,
   following Fix 1's `kCoFxWanderPed` pattern. `fx.target` is the aiming ped's
   build step, `fx.iparam` the aimed-at ped's build step; the executor issues
   `TASK_AIM_GUN_AT_ENTITY(robber, clerk, -1, false)` — duration **-1**, the
   aim holds until `A7Engage` or a verb tasks the robber. The effect is
   planned on the **clerk's** step so both handles exist when it runs (the
   build creates steps in plan order; the robber is created first).
   Native verified before use, per the standing rule: dev_ng
   `commands_task.sch:2368` declares `TASK_AIM_GUN_AT_ENTITY(PED_INDEX,
   ENTITY_INDEX, INT Duration, BOOL InstantBlendToAim = FALSE)` =
   `0x636b3584208a6d73` — the exact hash the callouts TU already probes as
   `g_con.aimGun` and already calls in the choreo beats
   (`kGenAimAtPlayer` / `kGenAimAtSlot`); the effect is gated on that probe.
2. **Store Robbery In Progress (v0) and Silent Store Alarm (v2):** the robber
   now aims at the clerk from scene creation. The clerk's existing 60 s
   hands-up is unchanged.
3. **Bank Needs Assistance (v3):** the robber aims at the clerk the same way.
   **The bank guard gets the clerk's hands-up** (the §7 alternative chosen):
   the guard is deliberately **unarmed** — a documented interim (no pistol;
   an armed guard waits on the Tier A security-model verification) — so the
   aim-at-robber shape would have him aiming an empty hand. Hands-up needs no
   new machinery (`kCoFxHandsUp`, already on the clerk) and kills the
   idle-guard read: the whole staff is held at gunpoint.
4. **`A7Engage` is untouched** — the 60/40 combat/flee escalation, outcomes,
   stages, and charges are exactly as shipped. This build only changes what
   the scene looks like from accept: the robbery is visibly **in progress**.

## The one exception

**Active ATM Robbery (v1) gets no aim.** Its scene has exactly one ped — the
robber works the ATM alone; there is **no keeper entity** for an aim task to
target, and no ATM entity exists in the scene to aim at either. Per the
brief, no machinery was invented for it: the variant keeps its shipped
posture and is flagged here (and in a comment at its plan site) as the
exception. It still flags STANDS-WAITING (partial) in the audit's terms
until a future shape is chosen for it.

## Gates

- Base `e385b303` clean-reproduced byte-for-byte before editing · fingerprint
  audit **5/5** · signature audit **PASS** · post-checks **PASS**
- Clean build == incremental build **byte-identical**
  (`552d8cac…` from both routes)
- Host suite **162/0** — plainly: the suite covers the pure DLS decision
  functions only; it does not exercise callout scene planning. This build's
  proof is the hardware row below.
- Self-test census **116, delta 0** (no Check sites added or removed).
- Source ZIP rebuilt from the delivered tree; a rebuild from the extracted
  ZIP alone reproduces the NRO byte-for-byte.

## Hardware row

Accept a store robbery (or the bank, or a silent store alarm) — **from the
moment you arrive, the robber is AIMING at the clerk**: gun up, on the
keeper, for the whole approach — not standing with his pistol at his side
waiting for you. At the bank, the guard's hands are up with the clerk's.
