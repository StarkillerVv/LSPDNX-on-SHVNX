# RECCAP-360 — durable records caps 40/48 → 360/432

**Candidate:** `8e67a040`
**SHA-256:** `8e67a040c7af7ee32e57963d6e871feba80e84f36d26753ae21c7240dad466e2`
**Size:** 1,355,776 B — unique among all delivered NROs (no size collision)
**ModuleId:** `64e9d7425461bae3d788fe75c0186a82f9750fd7`
**Base:** `f5fa285d` — reproduced byte-for-byte with `build.sh` before the
first edit (fingerprint 5/5, signature audit PASS, post-checks PASS).
**Source ZIP:** `lspdnx-src-8e67a040.zip`, SHA-256
`5ac014e931bb4f7ec7129f938d32195e471cf4ab16ee5bfdcf0e43464017b5aa`,
verified byte-identical to the built tree (extraction + recursive diff).

## The order

StarkillerVv (2026-11-16): person records 40 → **360**, court cases
scaling at the same 1.2 ratio, 48 → **432**. Existing saves are **NOT
carried over** — his order: "We will delete every save next boot dont
worry." The lossless-migration requirement was dropped on that word;
what remains is the format bump discipline: an old-format file, if one
somehow survives, is ignored whole rather than misread.

## Caps

| Store | Before | After |
|---|---|---|
| Person records (`kRecPersonCap`) | 40 | **360** |
| Court cases (`kRecCaseCap`) | 48 | **432** (the same 1.2 ratio) |

## Format change

The SDK's `SavedSettings<Words>` is hard-capped at 256 words
(`static_assert(Words <= 256)` in `shv/settings.h`), so a single record
cannot widen. Each store is now **one logical word array carried by a
chain of 9 journaled chunk records** — the SDK's own multi-record
idiom (per-record filenames/tags), with each chunk keeping its a/b
rotation, generation counter and CRC exactly as before.

| | Before | After |
|---|---|---|
| Shape | one `SavedSettings<256>` per store | 9 × `SavedSettings<256>` chunks = one logical array of **2,304 words** |
| Tags | LXP7 `0x4C585037` / LXP8 `0x4C585038` | persons `0x4C585060`+chunk (0x60..0x68), docket `0x4C585070`+chunk (0x70..0x78) |
| Schema | 1 | **2** |
| Files | `persons-a/b.bin`, `docket-a/b.bin` | `persons0..8-a/b.bin`, `docket0..8-a/b.bin` |
| Per-file size | 1,044 B | 1,044 B (unchanged — far under the 64 KiB `scriptSaveFile` ceiling) |
| On-disk per store | 2,088 B (2 slots) | 18,792 B (9 chunks × 2 slots) |
| Persons layout | w[0] count; slot i at w[1+i·6]; marker w[253]; play clock w[255] | same field encoding; marker w[2301]; **CRC seal w[2302]**; play clock w[2303] |
| Docket layout | w[0] count; slot i at w[1+i·5]; no seal | same field encoding; **marker w[2301] + CRC seal w[2302]** added |

The seal is new and load-bearing: `Pack` writes the layout marker
(persons `kPersonsLayoutV3 = 0x4C58B810`, docket
`kDocketLayoutV2 = 0x4C58B811`) and a CRC32 over words `[0, 2302)`;
`Unpack` verifies both before decoding a single field. Save writes the
chunks in ascending order so the seal chunk (chunk 8) lands **last**;
Load requires **all 9 chunks** to read valid. A save torn by a crash,
or a mixed-generation assembly, therefore fails the seal and the store
restarts empty — refused whole, never misread field by field.

Per-record encodings are unchanged (persons 6 words, docket 5 words);
only the container widened. Words past the last slot (persons
2161..2300, docket 2161..2300) stay spare, zeroed.

**Old saves:** the pre-RECCAP files are never opened — different tags,
different filenames, different schema — and the pre-B7 legacy persons
decode that used to ride inside `RecPersonsUnpack` was removed with
the migration requirement; a marker-less payload now decodes as an
empty store at every layer. Symmetrically, a new-format save does not
load in the old build (it has no chunk files to read; after his wipe
its own LXP7/LXP8 files are gone too).

## Eviction at the new caps (unchanged rules, larger pools)

- Persons: LRU via `RecEvictPickIn`, X-17 protections intact —
  a record with a pending case is never taken, a live-held record is
  skipped while any other candidate exists, and the forced live-held
  take is still logged, never silent. The **361st** person evicts the
  least-recently-touched eligible record. Card slot revalidation
  (X-17a) untouched.
- Docket: `RecCaseAdd` unchanged — the **433rd** case evicts the
  oldest **decided** case; pending cases are never evicted, and a
  wall-to-wall-pending docket still refuses the filing clean.

## Consumer audit

Every `kRecPersonCap` / `kRecCaseCap` site and every hard-coded 40/48
in the records path was audited:

- `records.h` — caps, chunk constants, tag bases, seal markers,
  pack/unpack signatures widened to the 2,304-word arrays, scratch
  externs (`g_recStoreWords`, `g_recPackTmp`, `g_recCaseTmp`).
- `core.h` — `PersonsStore` / `DocketStore` rebuilt as the chunk
  chains (assembly, seal-last save order, all-chunks load gate).
- `core.cpp` — `StoreTagsSelfTest` (the K-03 pin) now pins the two
  chunk bases **and both chain tops** (base + chunks − 1), so a chunk
  count change that reached another store's tags fails the boot test;
  the retired LXP7/LXP8 tags stay unassigned on purpose.
- `records_computelink.cpp` — pack/unpack + seal, layout comments,
  `RecordsSelfTest` (below). `RecEnsure`'s pending-case census array
  scales with `kRecCaseCap` (432 words = 1,728 B of stack — fine).
  The CompuTeLink subject listing keeps its shipped shape at the new
  cap (a larger constant on a computer-open-time scan, not per-frame).
- `custody.cpp` — `CustodySelfTest`'s pack buffer moved to the shared
  store scratch and its output array to static storage.
- `selftest.cpp` — the report line now reads `persons=360 cases=432`.

Stack discipline: at these caps the pack/compaction arrays are
9–16 KB each, so they live in globals/statics, not on the ~64 KB
script stack. That plus the enlarged record arrays is the NRO growth:
1,261,568 → 1,355,776 B (+94,208 B).

## Self-test: census and headline unchanged

Boot self-test census stays **129**, headline **passed=8** — no Check
call sites were added or removed. Inside `RecordsSelfTest` (still one
bool), the cap assert now pins 360/432, and the dropped B7
legacy-migration block was **replaced** by a RECCAP block that runs
every boot:

- all **360** person slots and all **432** case slots pack → unpack
  intact (persons slot 42 and case slot 51 straddle the first chunk
  boundary at word 256; the last slots sit in the final chunk);
- a one-word tamper in either payload → Unpack returns 0 (CRC seal);
- a cleared persons marker → Unpack returns 0 (the old-format
  rejection at this layer).

The chunk *file* layer itself (the SDK's `scriptSaveFile` /
`scriptReadFile` journaling) cannot be exercised by the boot test
without touching the player's real files, so it is covered by the
hardware rows below, not claimed here.

## Gates

- Base `f5fa285d` reproduced byte-for-byte before editing.
- Fingerprint audit **5/5**; signature audit **PASS**; post-build
  checks **PASS**.
- Clean build (`build.sh`) == incremental build (`build-inc.sh`),
  byte-identical: both `8e67a040…6e2`.
- Host suite **182 passed, 0 failed** (DLS-only scope, untouched by
  this change; run to confirm).

## Files changed

`src/records.h`, `src/records_computelink.cpp`, `src/core.h`,
`src/core.cpp`, `src/custody.cpp`, `src/selftest.cpp` (report literal),
`src/core_types.h` (one comment). Living docs updated:
`STORAGE-LAYOUT.md` and `COMPULITE.md` store rows. `docs/AUDIT-H-STORES.md`
left as-is — it is a dated audit snapshot of the old format.

One cost to know: a store save now writes 9 chunk files with read-back
verify (~9.4 KB per store), including the play clock's 60-second
cadence save of the persons store. Expected to be imperceptible; if
any save hitch ever appears, it would show there first.

## Hardware rows (his verdicts)

1. **Clean boot on the wiped settings folder:** self-test PASS;
   `selftest.txt` shows `PHASE6 records roundtrip OK persons=360
   cases=432`; the settings folder grows the 36 chunk files
   (`persons0..8-a/b`, `docket0..8-a/b`) across the first saves.
2. **Past 40 people:** deal with more than 40 distinct drivers
   (stops / computer lookups), reboot, and confirm the 41st person is
   still on file — the stations log `records: persons N` line climbs
   past 40 toward 360.
3. **The 361st person:** at a full store the count holds at 360 and
   the least-recently-touched record is the one evicted; a person
   with a pending court case is never the victim.
4. **Docket past 48 / 432:** file more than 48 cases, reboot, all
   pending cases still listed; past 432 the oldest *decided* case is
   evicted, pending never.
5. **Suspension expiry across a reboot:** a court suspension still
   restores on its play-clock schedule (the clock now rides w[2303]
   of the chunked persons array).
6. **Stray old saves (only if a wipe is skipped):** old
   `persons-a/b.bin` / `docket-a/b.bin` files are ignored — the build
   starts with empty records and never misreads them.
