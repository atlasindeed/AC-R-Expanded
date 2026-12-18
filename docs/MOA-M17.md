# MoA M17 — required actor state guards

Baseline: M16 (`4cbe509`). Source evidence: ACG1PLUS archive `docs/research/missions/moa/specs/moa-m04.json` (0x800A3DE0–0x800A3E58 and 0x800A3F10–0x800A3F3C), `moa-m18.json` (0x800A28A8–0x800A28F0). Both explicitly test record state byte 3. Native `gone()` also returns true for an absent unit. That is unsafe for these named, required actors. Reuse the existing `deployed_destroyed` predicate to require presence, no pending deployment, and destruction. No global semantic change, since other scripts deliberately depend on legacy `destroyed` semantics.

- M04: both objective predicates and both event predicates use strict destruction. Missing hover cannot dispatch Regulon; missing Regulon cannot award the Raven credit or victory.
- M18: both named ACs must be defeated before line 114 and the paired exit-door opening.
- Synthetic regression fixtures simulate missing records by remapping record IDs to 250. Existing positive-path fixtures remain unchanged. These are defensive checks, not evidence that a record is absent from the actual disc import.
- Debug headless CMake build and CTest: 61/61 passed; see validation/moa-m17/ctest-headless.txt. Four SDL-dependent tests not run; native frontend and disc-backed playthrough not run. No additional mission victories, traversal fixes, or original fidelity certification.
