# DLS transition — feasibility check + stock-fleet cleanup (2026-10-17, evening)

Prepared after StarkillerVv's decision (20:53–20:57 UTC): **ELS dropped
entirely, stock cars only, DLS only.** This note checks what "DLS" actually
requires on this port before the plugin build commits to a mechanism, and
lists the SD-side cleanup the fleet decision implies.

## 1. How DLS v2 really drives lights — memory, not natives

Evidence from the user's own upload (`~/workspace/user/files/DLSv2.0.0.2_2_kbfu.zip`,
DLS.dll, .NET assembly — symbol/string census, 2026-10-17):

- `FindPattern`, `PatternSync`, `MemoryInit`, `Memory` / `get_MemoryAddress`
- `CVehicle_SirensDataOffset`, `CVehicle_WheelsOffset`,
  `CVehicle_IndicatorsOffset`, `CVehicle_AudVehicleAudioEntityOffset`,
  `audVehicleAudioEntity_SirenSoundsOffset`, `CWheel_BrakePressureOffset`
- `ApplySirenSettingsToEmergencyLighting`, `GetDefaultSirenSetting`,
  `ApplyDefaultSirenSettings`, `SirenApply`, `SyncSirens`

So DLS v2 pattern-scans the PC game binary, locates the CVehicle siren-data
block, and overwrites the per-light sequencer state directly in memory each
beat. The template's 32-step sequences (`TEMPLATE/default.xml`, model
`police`: Stage 1 = ids 11–14, Stage 2 adds ids 2/5/9/10, Stage 3 =
`apply_default_siren_settings="true"` + head/tail wig-wags) are applied to
that memory block — there is no native call that does this.

Cross-check on this port (census done for ELS in `ELS-VEHICLE-COMPAT.md` §1.4,
re-verified 2026-10-17 against `~/workspace/ScriptHookV-NX/include/natives.h`):
the SHVNX native surface has `SET_VEHICLE_SIREN`,
`SET_VEHICLE_HAS_MUTED_SIRENS`, `IS_VEHICLE_SIREN_ON`,
`SET_VEHICLE_INDICATOR_LIGHTS`, `SET_VEHICLE_BRAKE_LIGHTS`,
`SET_VEHICLE_TAIL_LIGHTS`, `SET_VEHICLE_LIGHTS` — and **no native that sets
an individual siren light, a sequencer, or a sirenSettings ID**. The SHVNX
SDK headers (`include/plugin.h`, `nativeCaller.h`, `script.h`) expose **no
memory / pattern-scan / module-base API** to plugins.

## 2. What that means — two honest routes

**Route A — native-only approximation (buildable today, limited).**
Stage gating with the natives that exist: off → muted lights
(`SET_VEHICLE_SIREN` + `SET_VEHICLE_HAS_MUTED_SIRENS`) → full lights +
audio at Stage 3, plus native head/tail/indicator wig-wag layers
(`SET_VEHICLE_INDICATOR_LIGHTS` two-call hazards pattern,
`SET_VEHICLE_TAIL_LIGHTS`, `SET_VEHICLE_BRAKE_LIGHTS`) stepped on the DLS
32-step sequences, and DLS XML parsing for config compatibility.
Ceiling, stated plainly: the car's own lightbar pattern is the stock
carcols sequencer — stages gate it, they do not re-choreograph the bar
per-light the way PC DLS does. This is the same class of approximation
StarkillerVv already rejected on the Stanier when it was sold as ELS —
do not re-sell it as "real DLS".

**Route B — real DLS (memory route, research first).**
Locate the CVehicle siren-data structure in the decompiled Switch binary
(`~/workspace/game_nx/out_main/`, 37,607 functions, RTTI intact) and find
how a plugin NRO — which is loaded into the game process by the host —
can reach the main module base and that offset. The host itself already
pattern-scans the main binary for its VM fingerprints (probe v5–v7 work),
so in-process scanning has precedent on this stack; whether a *plugin*
can do the same is unproven. This is a probe-first job (like the SHVNX
discovery probes), not a build-first job. If it lands, the template
sequences apply verbatim and DLS configs become real.

Recommendation: ship Route A's stage gating only if it is labeled as
gating, and run the Route B probe before promising per-light DLS
patterns. Decision is StarkillerVv's.

## 3. Config inventory — what exists today

- The upload contains **no per-car config pack**: only
  `TEMPLATE/default.xml` (written for `police`) + DLS.dll/.ini/.pdb.
  No ready-made DLS config pack for the stock fleet was found in a web
  check of lcpdfr/gta5-mods either (2026-10-17) — configs must be authored.
- Stock sirenSettings IDs already tabulated in `ELS-VEHICLE-COMPAT.md` §2:
  police/sheriff = 13, police2/sheriff2/riot/pranger = 1, police3 = 2,
  policet/policeold1/policeold2 = 5, policeb = 6, ambulance = 4,
  firetruk = 7; police4/fbi/fbi2 unknown. These IDs matter for Route B
  (which setting's sequencers a config overwrites) and are community
  reference data, not port-verified.

## 4. SD cleanup implied by "stock cars + DLS only"

The Houston replace fleet and all ELS test packs are shelved by this
decision; leaving them installed contradicts "stock cars":

- Remove the replace-pack folders from
  `atmosphere/contents/0100b00b51230000/romfs/update/switch/dlcpacks/`:
  `patchday2ng` (the proven Houston build), `patchday12ng` (all test
  variants: nodeform / collision-damage-zero / decimated-Tahoe), and any
  `patchday19ng` / `patchday4ng` leftovers.
- The five SD VCFs in `switch/gtav-scripthook/settings/`
  (`lspdnx-vcf-police.xml` … `lspdnx-vcf-fbi2.xml`) become inert once the
  ELS engine is removed from the plugin — safe to delete, no longer read.
- The collision-probe line (deformation-zero, collision-damage-zero,
  decimation) is closed by this decision — no further test installs
  needed on those packs.

## 5. Explicit unknowns

- Whether a plugin NRO can obtain the main module base / dereference
  game structures on SHVNX (Route B's blocker) — probe required.
- CVehicle siren-data offset in the Switch build — not yet located in
  the decompilation.
- Per-model siren light ID layouts (which id = which physical light)
  for stock models other than `police` — needed to author real configs
  beyond the template.
