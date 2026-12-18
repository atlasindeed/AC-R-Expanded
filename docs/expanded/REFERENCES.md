# External reference inputs (supplied 2026-12-11)

Keep these as independently versioned references, not blind vendored merges. Use each project's license and attribution; the discs and derived proprietary assets must remain outside Git. Exact archive SHA-256 values below pin the supplied inputs.

| Input | Role | Reuse points |
| --- | --- | --- |
| Armored-CoreR-main.zip | Native engine foundation | Existing mission spec interpreter, MoA flow, mission builder, importer, combat, Arena, rendering and save systems |
| AC1_RE-main.zip | Original AC1 source research and tools | `docs/MISSION_SYSTEM.md`, `docs/MISSION_SCRIPT_VM.md`, `docs/LEVEL_LOADING.md`, `docs/MIS_FORMAT.md`, `docs/ENTITY_AI_FRAMEWORK.md`, `docs/COMBAT_PHYSICS.md`; `tools/mission/mission_parse.py`, `mission_script.py`, `mission_geom.py`, `spawn_edit.py`; `tools/extract/extract_t.py`, `extract_fdat.py`; `re/` portable reference models |
| Armored-Core-Recomp-main.zip | AC1 static recompilation configuration | `game.toml`, `symbols.toml`, `framework_pins.txt`, `codegen_setup.c`; executable tracing/reference execution, not the unified game runtime |
| psxrecomp-master.zip | Reference execution framework | `recompiler/`, `runtime/`, `overlay_toolchain/`, `docs/`; original dynamic overlay and instruction behavior |

AC1_RE documents two separate mission VMs: a primary objective-command VM and a secondary actor-thread VM. Native importer/mission implementation must preserve both roles rather than assume that the existing MoA-style JSON objective spec alone captures every original actor thread. The source documentation distinguishes confirmed field behavior from hypotheses; preserve that distinction. Port or adapt the existing decoder/tooling where appropriate rather than rederive file formats. No code from these three auxiliary repositories has been linked or vendored during R1. Their compatibility with PP/MoA is not presumed.

## Archive checksums

```
d21d9c28254108013680999da6a4fca76b0001fde1545e1474df5e24a24e4181  Armored-CoreR-main.zip
8e16b22efa54a216ddb865237d8b5c17780b257fb582dffaba7ef1e7ca63f105  AC1_RE-main.zip
d7102757e7ac8872a7eec40b0b5e7c77febe805ad0a158c5a0eee91f6ac34f1d  Armored-Core-Recomp-main.zip
b9f66d66e1157ae3ef01bc6e99b389f8a15610dbf8d929cda3bdd04801589d13  psxrecomp-master.zip
```

## M16: pinned extended research inputs and reusable bridge

See `docs/MOA-M16.md` for the full audit, source-specific findings, licenses, external reference execution workflow, and validation. Exact supplied revisions/checksums are in `reference/ac1_re/source-manifest-m16.json`. The AC1_RE snapshot is identical to R1's. Selected MIT-licensed reference tools and behavioral models are now included under `reference/ac1_re/`; `tools/research/ac1_bridge/` contains the native project's new evidence exporter, matched-overlay callsite index generator, and read-only original MoA snapshot client. These remain independent from the playable engine; no new recompilation dependency is linked into it.
