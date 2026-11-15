# v0.9.5 Badge Candidate — Report

**Date:** 2026-11-15 · **Badge-only build. No behaviour change.**

## Base

- Base candidate: `560e1b55` (Batch 2 fix programme tip — Fixes 9–14)
- Base NRO SHA-256: `560e1b551151875d9403d4397848c1fc1f61b2a19d9a74a666592cb45f6dc642`
- Base size: 1,216,512 B · ModuleId `5a1b160fda35120ed5a5572d17032a7258450bdf`
- **Reproduction: PASS.** The untouched tree clean-built to `560e1b55…` byte-for-byte
  (same SHA-256, same size, same ModuleId) before any edit was made.

## The change — exactly one source line

`src/core.cpp:1655`:

```diff
-constexpr const char* kWelcomeVersion = "v0.9.4"; // his version
+constexpr const char* kWelcomeVersion = "v0.9.5"; // his version
```

Verified by diffing the working tree against the base source ZIP
(`lspdnx-src-560e1b55.zip`): the only differing file is `src/core.cpp`, and the
only differing line is the version string above. No other source change of any
kind — no behaviour, no text, no census change. The ModuleId stamp is the only
other difference, and it is written by the build itself.

## New candidate

- NRO SHA-256: `e8c56d0edd33e07a5423baed738b25bdb31bc7a7c49327ddca8d2baa6b5ca56d`
- Size: **1,216,512 B** (same as base — a badge-only bump, as expected)
- ModuleId: `dd6d8b401a9c97857fb4f6543cf701389b8e7e96`

## Gates

- Fingerprint audit: **5/5** sites equal in source, profile and game binary
- Signature audit: **PASS** (9 settings × 20 colors unmask exactly to kDlsFleet)
- Post-checks: **PASS**
- Clean build == incremental build: **byte-identical** (both `e8c56d0e…`)
- Self-test census: **128** (Check 9 / Check1 10 / Check2 109) — holds exactly
- Host suite: **162 passed, 0 failed**

## Deliverables

- `~/workspace/lspdnx-e8c56d0e.nro`
- `~/workspace/lspdnx-src-e8c56d0e.zip` (SHA-256
  `e53611b8bd044c6b54c33039e635be1fcf64490fb683c7c1458584ba3fe89f48`;
  file list identical to the base ZIP, 76 entries)

## Statement

This is a **badge-only build**. Booting it is the same as booting `560e1b55`
except the welcome screen's version badge reads **v0.9.5**. Nothing else in the
mod changed. The repo half (FEATURES.md, CHANGELOG, README, release) follows in
the repo chat from this candidate; no repo files were touched here.
