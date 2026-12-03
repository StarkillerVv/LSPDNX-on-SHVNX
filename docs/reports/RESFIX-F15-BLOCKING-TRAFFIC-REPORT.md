# RESFIX-F15 — #48 Vehicle Blocking Traffic: the tow ends it (unoccupied case only)

**Programme:** LSPDNX resolution-fix programme, F-15 (rank 15).
**Base:** `f7c6572ffd9fc3d81f5a6994174cdf921ebf6e0a6011e4b1ad25f258c30ec7a1`
(RESFIX-F14).
**Candidate:** `3d82e7a9052cc1b2d143d66701e7e5c01ee3ebe8d12f45999d1fddcc26736b43`
· 1,261,568 B · ModuleId `01c6d3a98c5e8ad95a7f26329d6de7791c74d437`.
**Source ZIP:** `lspdnx-src-3d82e7a9.zip`, SHA-256
`3552160e96378793d5b9966910280f1866c10f656f44889ac9e5931d5e3231b8`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,261,568 B
> is now a **six-way** collision (`57f60cee`, `6058bc3c`, `6e32a1ce`,
> `af8038f1`, `f7c6572f`, this one). The hash is the only identity.

## Delta vs the `f7c6572f` ZIP — exactly 1 file

- `src/callouts.cpp` — one term added to the tow-completion gate.

## The fix (audit F-15 + correction C-5)

#48's page offers Ticket Vehicle and Tow Vehicle; the ticket ended
the scene on a real record, but the tow — the disposition that
actually clears the blockage — ended nothing: the truck hooked the
car, drove off, and the scene stood until Leave/deadline. The
tow-completion gate in `CalloutTowTick` gains A5 v4's **unoccupied**
case, exactly as the same tow already ends its sibling #39:

```cpp
(s.arch == kCoArchA5 && s.variant == 4 &&
 !CalloutRolePed(kCoRoleDriver))
```

Per C-5, the occupancy qualifier is a **condition at the gate**, not
arch/variant keying: #47 is the same A5 v4 variant **with** a driver,
and its drive-off ending (Order Driver to Move On) already works —
keying on variant alone would have shadowed it with a tow ending.
The build's role registry is the occupancy fact the gate reads:
#48's build plans no Driver role at all; #47's plans a seated one,
so the qualifier separates the skins by construction. (At the
attach moment `vehs[0]` is already zeroed — it rides the hook — so
the registry, not a seat read, is the evidence available; it is
also the more durable one.)

The Ticket path is untouched.

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `3d82e7a9…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held**.
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Accept **Vehicle Blocking Traffic** (#48, the empty car): use
   **Tow Vehicle** — when the truck hooks it, the callout ends
   (`reason=tow-complete outcome 0`).
2. Regression on the sibling: on #47 (same call name family, WITH
   a driver), towing must **not** end the scene — **Order Driver
   to Move On** and its drive-off remain its endings.
