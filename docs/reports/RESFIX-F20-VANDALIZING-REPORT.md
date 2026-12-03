# RESFIX-F20 — #61 Vandalizing: the witnessed offence gets its Cite row

**Programme:** LSPDNX resolution-fix programme, F-20 (rank 20 — the
F-list's last entry).
**Base:** `eb3ccbac18d4dcf0454f83052262dffcd425ceb840adabbd6632508a53b2b181`
(RESFIX-F19).
**Candidate:** `03d8a965f94a6175817e6bb5dca486ee8c72af5ee966b9204cf057279458c23c`
· 1,261,568 B · ModuleId `b336d10f47e4668274c4fd5ada854f212f6feb10`.
**Source ZIP:** `lspdnx-src-03d8a965.zip`, SHA-256
`27444a00cf790c4cbbe795fffe30b63e99dfcf2651cec7febc07b9f8d978ae3f`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,261,568 B
> is now an **eleven-way** collision (every candidate since F-10).
> The hash is the only identity.

## Delta vs the `eb3ccbac` ZIP — exactly 2 files

- `src/callouts.cpp` — the Cite row on the A6 page + the vandalism
  branch in the `kCoActCite` pick.
- `src/selftest.cpp` — the graffiti pick pinned in the boot battery
  (folded into the existing K-1 Check2; census unchanged).

## The fix (audit F-20 + correction C-6)

#61's officer watches a man vandalize a car; the shipped page
offered Question / Check ID / (warrant arrest) / Let Go — outcome 0
could only be earned by releasing him **recordless**, because the
Cite row a citation needs did not exist and (C-6) the pick behind
the verb could not have filed the right record anyway: Build 1's
repaired fallback would have filed *Disturbing the Peace* for a
graffiti offence. Both halves are in:

- **The row**: at stage ≥ 1 (after Question), the A6 page gains
  **Cite - Graffiti** — #57's poaching-row idiom exactly.
- **The pick**: `kCoActCite` gains a dedicated **A6 v1** branch,
  ahead of the fallback — `CalloutFindCitation("Graffiti",
  "594.8")` → **"Graffiti (PEN § 594.8)"** (`kClCitations` idx 2).
  The branch is pinned in the boot battery beside the K-1 pins, so
  the table entry can never silently vanish from under the verb.

Filing succeeds → "Citation filed in CompuTeLink." + the scene ends
(`reason=cite-filed`, outcome 0) — the first record-backed ending
#61 has.

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `03d8a965…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held**.
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Accept **Vandalizing**, Question him, then **Cite - Graffiti**:
   "Citation filed in CompuTeLink." and the callout ends
   (`reason=cite-filed outcome 0`); the record in CompuTeLink reads
   **Graffiti (PEN § 594.8)** — not Disturbing the Peace.
