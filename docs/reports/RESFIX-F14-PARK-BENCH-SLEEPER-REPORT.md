# RESFIX-F14 — #19 Park Bench Sleeper: Wake Up performs the wake

**Programme:** LSPDNX resolution-fix programme, F-14 (rank 14).
**Base:** `af8038f1e82313f8ff0e0f2654470c20bc54ec5aab6c14f07693dee1a1cdad84`
(RESFIX-F13).
**Candidate:** `f7c6572ffd9fc3d81f5a6994174cdf921ebf6e0a6011e4b1ad25f258c30ec7a1`
· 1,261,568 B · ModuleId `f67ad785effe3a00a623c4e9866fbd9cf11213bc`.
**Source ZIP:** `lspdnx-src-f7c6572f.zip`, SHA-256
`555cb40c480fabe5d605c036da46e661ad3911a88183942f0e058ec95f697082`,
75 files — the basis ZIP's exact layout, every file byte-identical to
the built tree.

> ⚠ **SIZE COLLISION — verify by SHA-256, never by size.** 1,261,568 B
> is now a **five-way** collision (`57f60cee`, `6058bc3c`, `6e32a1ce`,
> `af8038f1`, this one). The hash is the only identity.

## Delta vs the `af8038f1` ZIP — exactly 1 file

- `src/callouts.cpp` — the `kCoActWake` handler + the departure-beat
  block in the scene tick.

## The fix (audit F-14)

**Wake Up** printed its claim ("You wake him - he gathers his
things and moves along.") and ended the scene; the wake itself, if
it happened at all, was a side-effect of the registry release
clearing the looping sleep anim on its way out. The verb now
performs, in its own right:

- `TASK::CLEAR_PED_TASKS(subject)` — the sleep anim task is
  cleared by the verb; he rises because he was woken.
- Events unblocked, and the **move-along is tasked**: the A1
  lone-subject build's own wander step (`TASK_WANDER_IN_AREA`, the
  `g_con.wanderArea` gate), centred ~25 m down the pavement from
  the bench so "moves along" is the literal outcome, not a mill
  around the bench.
- The notify text is unchanged — it is true now.

One deliberate deviation from the audit's letter, disclosed: the
audit says "the verb then ends the scene". Issued literally, the
ending would defeat the fix — `CalloutEndScene`'s registry release
clears scene-ped tasks **by design**, so an EndScene in the same
breath would wipe the move-along task the verb just issued and the
claim would be theatre again. The ending therefore lands on a
**short departure beat** in the scene tick (stage 1, latched by the
verb): the scene ends with the shipped `wake` reason when the
sleeper has actually moved off (> 12 m from the bench), or after
4 s if he dawdles — by then he is awake, unblocked and ambient, and
the scene's business is done either way. No other ending competes;
the wake verb remains the scene's terminator in substance.

## Gates

- Clean build: fingerprint **5/5** · signature **PASS** · post-checks
  **PASS** → `f7c6572f…`.
- Clean == incremental **byte-identical** (cmp).
- Host suite **182/0 held** · self-test census **129 held**.
- Delivered NRO's SHA-256 verified on disk; source ZIP == built tree
  (75 files, byte-identical).

## Hardware rows

1. Accept **Park Bench Sleeper**, use **Wake Up**: he rises on the
   press and walks off down the pavement; the callout ends as he
   clears the bench (`reason=wake outcome 0`) — watch that he is
   visibly up and moving before the end line, which is the whole
   point of the fix.
