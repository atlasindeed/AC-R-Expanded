# AC:R 1.98 — E02: Scalable collision and the Evolution Proving Ground

Parent: E01 `a334c5363d41accb08dfe93dfceafffd8f0fdc0b`.

## Implementation
- Add optional ordered groups of 16 area/polygon bounds to extended-coordinate stages. Reject disjoint groups before detailed collision tests; preserve original order and first-hit ties. Acceleration covers native collision movement and floor/water probes, OBJ floor/ceiling and segment queries. Original stages remain unindexed. Allocation failure falls back to linear scanning. Moved areas refit affected bounds; adding OBJ polygons invalidates their derived index. The fallback cylinder push remains linear because it mutates the query position during its traversal.
- Add map 177, Evolution Proving Ground, a 27 by 27 arrangement of MoA map 4 industrial tiles, and custom mission C35 with six enemies, original-generation mechanics and a 49,500-unit fence. This is a technical demonstrator, not the final campaign or an artistic showcase. It does not require AC1 assets or new models. The recipe is source-only; regenerate from your own imported MoA data.
- Add a deterministic large-world collision test and optional tests against the imported map's geometry. The synthetic test compares indexed and linear query results, including area IDs, tie ordering, floor/ceiling, segment intersections and native correction vectors; also tests moved areas and misses.

## Verified results
- MoA Disc 1 import: 125 copied files, 90 archives, 187 parts, 388 part models, 72 skeletons, 41 stages, 43 mission units, 20 missions. Project Phantasma import: 90 archives, 49 arena opponents reported; PP stage tests also ran successfully.
- 1,600-area synthetic world: 100,000 by 100,000 units. 150,000 queries per path, initial run 2.047468s linear vs 0.269891s indexed (~7.59x). Identical checksums and individual correctness checks. This is a synthetic local-query workload, not an overall frame-rate measurement; results vary with compiler, workload and machine.
- Actual map 177 built successfully. 729 areas, 1,650 collision polygons, 59,196 rendered mesh triangles parsed by OBJ importer, 4 materials; x/z extent -50,625..50,625. Sampled native floor probes every 250 units along the central route. Native AC traversed from z=-45,000 to +45,009 in 2,630 ticks, ending x=0, y=-1. Original imported stage regression passed with MoA and available PP stages.
- Headless CMake build and 62-test regression suite. C35 is parsed and its spec built by the custom mission tests; its complete combat playthrough is not validated.

## Reproduce
With `ACR_BUILD_GAME=OFF` and `ACR_GEN2=OFF`, build normally and run CTest. Import the user's discs with `acr-import`, then `acr-kitbash <import> data/maps/acr/k177-evolution-proving-ground.toml`. Set `ACR_EVOLUTION_STAGE=<import>/stages/177` when running `test_gen1_stage` and `test_gen1_world_scale` for the optional geometry and traversal checks. Set `ACR_STAGE_DIR=<import>/stages` for the original-stage tests. Logs in `validation/evolution-e02/`.

## Limits / next work
- No graphical runtime or Windows build verified. Normal SDL configure failed due to missing desktop graphics development headers/libraries. A console-only SDL configuration is not a substitute for graphical testing; a preliminary console build was interrupted by an outdated generated target while the visual test was being added. Headless build validated separately.
- No GPU batching/culling change, no framerate claim. Renderer currently allocates full mesh capacity per material/overlay and runs an all-pairs overlay check; profile and improve these in E03. Need to audit far clipping, lighting, targeting, projectile and AI range on large maps, and verify C35 in live combat. The stage uses a sparse ground grid deliberately; it is not a dense finished city.
- Legacy model/material/area-count limits remain. Collision broad phase is ordered, not a full spatial tree; locality affects speed. No AC6-style gameplay or changes to the original simulation tick rate.
- Do not distribute imported disc assets. Source, Git bundle and offline dependencies are separate from the user's discs.
