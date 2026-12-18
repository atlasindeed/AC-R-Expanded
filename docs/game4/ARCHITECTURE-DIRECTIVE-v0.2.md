# Game IV architecture directive — 2026-12-13

Supersedes the preservation constraints of systems-design v0.1 and G4-S0 where they conflict. The original milestone sequence, interconnected campaign requirements, narrative authority, offline loop, validation and distribution gates still apply.

Owner clarification: Game IV is an original modern first-generation-inspired game, not a historical native recreation. Existing assets and code are productive starting resources, not architectural restrictions. Preserve the source asset library (local disc import, no redistribution); use its economical geometry, textures, and recognizable aesthetic as a foundation. Refactor, generalize or replace legacy systems where they impede scalability, responsiveness, extensibility, maintainability or expressive design. Do not gratuitously replace working subsystems. Historical MoA and E02 branches remain recoverable; parity is not a release prerequisite for Game IV. Shared fixes may be backported when useful, with appropriate regression checks.

## Implementation boundary

The career coordinator owns time, consequences, persistent identities and transactions. A replaceable battle/equipment adapter currently translates imported Gen I assets and runtime outcomes. The native short mission ID, map byte, fixed slot count and original settlement formula are adapter implementation details, not campaign design contracts. Future adapters may implement different objectives, equipment registries, physics, maps, expense models and rendering while preserving the coordinator's typed result semantics and durable action IDs. Never write legacy saves, Arena records or hidden reward state as a side effect of Game IV. A technically failed launch is recoverable, not a fictional defeat.

## Roadmap amendments

- S1/S2: complete career loop and adapter; test actual imported native scenarios, not forced results. Asset compatibility is a preflight concern, not a world rule. Add stable objective/actor outcome tags before authored political/fate consequences.
- S3: operations/communications/garage through coordinator commands; keep UI free of persistent state writes outside transaction boundary. Replace transitional fixture terminal with dedicated Game IV hub when the loop stabilizes.
- S4/S5: generalized Raven identities and composable rule system, not legacy rank indices or MoA scripts.
- S6/S7: modern consort and equipment/market registries; legacy catalogue IDs are import references. Introduce stable component definitions and capability-based objective runner where necessary.
- Parallel engine track: E03 scalable rendering, E04 controls/animation, E05 effects, modular environment tooling, modern entity/AI/physics/equipment architecture where demonstrated useful. Game IV may consume the improved implementations without needing MoA fidelity.
- S8: native end-to-end acceptance and authoring freedom. Preserve recoverable checkpoints and record verified, deferred, unsupported and blocked paths honestly.
