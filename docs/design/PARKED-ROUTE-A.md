# PARKED — Route A (natives-only DLS approximation)

Parked 2026-10-17 17:41 by StarkillerVv's decision (main chat): **Route B — probe first for real DLS (memory route).**

The build at `build/lspdnx.nro` (114,688 B, SHA256 `481567020188bd8a8380f588e76ec44952160f9ab7126c94bdd82785a9acc760`, ModuleId `77171d36dd96467948aff8e44cb0bf454b9f0b3c`) implements DLS choreography by rendering positioned lights via natives (DRAW_LIGHT_WITH_RANGE at siren-bone positions). **That mechanism is REJECTED as the lighting system.** This build:

- is NOT shipped, NOT the current plugin, and must not be presented as the lighting system;
- stays on disk as a parked reference only (parser code, carcols tables, config corpus in `dls-import/`, and `DLS-IMPORT-TEST.md` remain useful inputs to a real DLS implementation);
- must not be resumed or extended without StarkillerVv reversing this decision.

Real DLS = writing the vehicle's siren data in memory, the way PC DLS does. Whether a plugin can do that on this port is an open question, answered probe-first (see the Route B program in MEMORY.md / the probe report when it lands).

---

**Update 2026-10-18 — superseded as the install; inputs graduated.** The probe line answered the question (DLS-MEMORY.md §5q/§6, gate 4 of 4: the sequencer reads the global settings table live), and StarkillerVv gave the go for Phase 2. The current `build/lspdnx.nro` (126,976 B, SHA256 `734586d356f2221ece53fdabafcf463298d1701642d0e8522c65798736e94935`) is the **memory-backend build**: Route A's parser, carcols tables and config corpus are consumed by it unchanged, but the DRAW_LIGHT_WITH_RANGE renderer is **deleted from the source** — stage application is verified, snapshotted in-place writes into the game's siren-settings table (see PHASE2-DLS-MEMORY.md). What stays parked/rejected is only Route A's *mechanism* (natives-rendered lights); the parked NRO described above remains on disk as reference and must still not be presented or shipped as the lighting system.
