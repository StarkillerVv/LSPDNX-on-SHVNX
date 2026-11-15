# DIAG — Backup stand-down instrumentation (logging only)

**DIAGNOSTIC candidate — not a release, joins no stack.** This build
exists to convict ONE hardware defect: a Backup Code 2 (Patrol) unit
accepts the request, posts "responding", then posts
"Backup: Patrol (…) unavailable - unit stood down" and never arrives
(observed on hardware in the city, 2026-10-31). The fix scope comes
only after the log from this build names the cause.

## Candidate

| Field | Value |
|---|---|
| SHA-256 | `369e7af9b93119610e8c8d0f9d7d1f088bb64b420e15ecfd9cd8c73161ef4add` |
| Size | 991,232 B |
| ModuleId | `20964a055fccf2a1d4d387dba2a70b6671ee0876` |
| File | `~/workspace/lspdnx-369e7af9.nro` |
| Stacked on | `748260fb…` (v0.9.3, census 181) — verified on disk before the first edit |
| Source ZIP | `~/workspace/lspdnx-src-369e7af9.zip` — SHA-256 `eb43f641c76082d9502c547b4455722fa121e2271357e95f6dfc740b7af62cee`, 66 entries, integrity PASS, contents == tree |

## What changed — and what did not

**One file: `src/backup_pursuit.cpp`** (48-file manifest before/after:
exactly that one file differs; the other 47 are byte-identical).

**Every added line is a log write or a comment.** No condition, no
deadline, no state, no feed text, and no native call was added,
removed, or altered. The 6-second staged-load deadline is untouched.
The welcome badge still reads "v0.9.3". No self-test check was added:
census stays **181** (Check 9 / Check1 10 / Check2 162), boot headline
passed=8. TASK_ARREST_PED census 0.

### The added lines (complete diff vs the `748260fb` source)

```diff
@@ BackupRequestUnitImpl (after the existing "request" log line)
     BackupLog("request", type, code);
+    // DIAGNOSTIC (stand-down hunt, logging only): the resolved
+    // region/agency + picked models, so a later "stooddown"
+    // line can be read against exactly what was requested.
+    BackupLog("pick", region, agency);
+    {
+        StrBuf pline;
+        pline.Add("backup pickmodels ");
+        pline.Hex(vehModel);
+        pline.Add(" ");
+        pline.Hex(pedModel);
+        StopLogCp(pline.buf);
+    }
     return slot;
@@ BackupSpawnUnit (after the spawn point is computed, before CREATE_VEHICLE)
+    // DIAGNOSTIC (stand-down hunt, logging only): the spawn
+    // point actually used — node-resolved or the raw-offset
+    // fallback (coords x10, the DoorLock dump style) — logged
+    // BEFORE creation so a refused CREATE_VEHICLE still
+    // carries the target it was refused at.
+    {
+        StrBuf sline;
+        sline.Add("backup spawnat ");
+        sline.Num(slot);
+        sline.Add(" ");
+        sline.Num(RoundToInt(spawn.x * 10.0f));
+        sline.Add(",");
+        sline.Num(RoundToInt(spawn.y * 10.0f));
+        sline.Add(",");
+        sline.Num(RoundToInt(spawn.z * 10.0f));
+        StopLogCp(sline.buf);
+    }
     Vehicle veh = VEHICLE::CREATE_VEHICLE(u.vehModel, spawn, spawnH,
@@ BackupSpawnUnit (CREATE_VEHICLE returned 0)
+        // DIAGNOSTIC: cause 2 = CREATE_VEHICLE returned 0.
+        BackupLog("stooddown", u.type, 2);
         BackupFeedUnit(u, "unavailable - unit stood down");
@@ BackupSpawnUnit (CREATE_PED_INSIDE_VEHICLE returned 0)
+        // DIAGNOSTIC: cause 3 = CREATE_PED_INSIDE_VEHICLE
+        // returned 0 (the vehicle itself spawned).
+        BackupLog("stooddown", u.type, 3);
         BackupFeedUnit(u, "unavailable - unit stood down");
@@ BackupSuperviseUnit, kBkLoading (staged-load deadline expiry)
+                // DIAGNOSTIC (stand-down hunt, logging only):
+                // cause 1 = staged-load timeout. The loadmask
+                // line records which models were STILL not
+                // loaded at expiry (bit0 veh, bit1 ped,
+                // bit2 dog; b = slot) — that is what separates
+                // a vehicle-model stall from a ped-model stall.
+                BackupLog("stooddown", u.type, 1);
+                BackupLog("loadmask",
+                          (vehOk ? 0 : 1) | (pedOk ? 0 : 2) |
+                              (dogOk ? 0 : 4),
+                          slot);
                 BackupFeedUnit(u, "unavailable - unit stood down");
```

## How to read the log (cause-code table)

Per request, in order:

| Line | Meaning |
|---|---|
| `backup request <type> <code>` | (existing) request accepted; Patrol = type 0, Code 2 = code 2 |
| `backup pick <region> <agency>` | NEW — the region and agency the matrix resolved for this request |
| `backup pickmodels 0x… 0x…` | NEW — the vehicle model and officer model actually picked |
| `backup spawnat <slot> <x10>,<y10>,<z10>` | NEW — the spawn point used (coords ×10). Appears only once the models have loaded, right before creation. A point sitting exactly the matrix spawn distance behind where you stood, at your heading, is the raw-offset fallback (no road node was accepted); any other point is a resolved road node |
| `backup free <type> <slot>` | (existing) the slot was released |

If the unit stands down, ONE of these fires immediately before the free:

| Line | Cause |
|---|---|
| `backup stooddown <type> 1` + `backup loadmask <mask> <slot>` | **Staged-load timeout** — the models did not finish loading inside the 6 s deadline. Mask bits name what was still missing at expiry: **1 = vehicle model, 2 = officer (ped) model, 4 = dog model (K9 only)**. Mask 1 = the car model stalled; 2 = the officer model stalled; 3 = both |
| `backup stooddown <type> 2` | **CREATE_VEHICLE returned 0** — the models loaded, the game refused the vehicle creation. The `backup spawnat` line just above carries the exact point it was refused at |
| `backup stooddown <type> 3` | **CREATE_PED_INSIDE_VEHICLE returned 0** — the vehicle spawned, the officer creation was refused |

No `stooddown` line and no `spawnat` line after a `request` means the
unit is still inside its load window in the captured log; a `spawnat`
with no `stooddown` means the unit spawned (any later failure is a
different, already-logged path).

## Gates

- Incremental `./build-inc.sh`: recompiled exactly **1 unit**
  (backup_pursuit.cpp); fingerprint 5/5 + signature PASS +
  post-checks PASS.
- Clean `./build.sh`: fingerprint 5/5 + signature PASS + post-checks
  PASS; output **byte-identical** to the incremental build (`cmp`).
- Census **181** unchanged; tests NRO `82d2bda5…` preserved.
- Hardware NOT TESTED (that is the point of this build).

## Hardware row (simple words)

Boot this build, go on duty **in the city**, and call **Backup
Code 2** two or three times. Also try the **Callout Manager** once.
Then send the **full stations.txt** file (zipped if you can — the
chat upload cuts text files). The `backup pick`, `backup pickmodels`,
`backup spawnat` and `backup stooddown` lines will name exactly why
the Code 2 unit stood down, and the fix will be scoped to that cause
only.
