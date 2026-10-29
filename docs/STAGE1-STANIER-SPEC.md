# Stanier Stage 1 — the look StarkillerVv declared (2026-10-24)

Declared in the Livelights side chat with three hardware photos (Steadybar v8 session,
Stanier / setting 13, MRPD garage): **"This is what i want as stage 1 on stanier!"**

## The look
- Every siren lamp burning **steady** — lightbar, grille pair, rear deck pair, dash
  light — no visible flashing, no buzz/dip.
- **Tails OFF** — tail cluster fully dark while the emergency set burns (rear photo
  proves it: deck lamps lit, tails out).
- Heads: Auto in the capture (no beam change requested).

## The Steadybar recipe that produced it (menu photo, exact)
| Row | Value |
|---|---|
| Setting | 13 [forced] |
| Force steady | **On** (both sequence words all-ones, all 20 lamps) |
| Freeze rotators | Off |
| Rotator flags | Stock |
| Scale (all) | Default |
| F-delta | Default |
| F-start | Default |
| F-speed | **2.000** (record +0x18 := 2.0, all lamps) |
| BPM | **3520** (header +0x2C) |
| TimeMult | Default |
| Tails | **Off** (header +0x38/+0x3C := 0) |
| Heads | Auto |
| Buffer pin | Off *(in the menu photo)* |
| Pin times | Clock |
| Pin hold floats | Off |
| Silent lights | Off *(siren engaged normally)* |

Notes for the implementer:
- His earlier same-morning verdict named the all-on stack **"Steady plus buffer pin"**;
  in this captured recipe the pin reads Off. **Settled 2026-10-24 09:03 (Steadybar
  source check, at his question): the pin ships default OFF and runs only when its
  row is On — it was genuinely OFF in the Stage 1 run.** So the Stage 1 look was
  produced by the CLOCK stack alone (data + BPM 3520 + tails off, no pin). Two
  sufficient routes exist on his word: pin-based (earlier run) and clock-based
  (this capture). Livelights v8 A/Bs them (pin only / boost only / both / neither);
  its verdict will say which the editor needs — for the mod, the clock route is a
  config-only implementation, the pin route is an engine behaviour.
- Mod-side mapping sketch (implementer's call): all-ones sequences + header BPM are
  DLS-config authorable; Tails Off is the head/tail tri-state Off (see
  HEADTAIL-TRISTATE.md); F-speed (+0x18 per-record float) has no known DLS field —
  check before promising parity.
- Scope (Stanier only vs whole fleet) asked 2026-10-24, answer pending.
