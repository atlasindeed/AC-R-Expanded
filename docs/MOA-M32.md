# M32 — ground connectivity and tower staging audit

Baseline M31 (81579bf). New portable `acr_gen1_navgraph` module builds a directed weighted graph from up to 128 caller-supplied staging candidates in engine coordinates. Original collision floor probes snap contacts within 50 units; links sample at intervals no greater than 32 horizontal units and reject unsupported samples, elevation changes over 50 per sample, or displacement corrections from the original AC box solver. Link length is bounded at 4096 units; deterministic integer costs and Dijkstra search return complete routes only. Directed edges preserve directional collision semantics. No changes to the active pilot, physics, mission scripts or original enemy AI. This is a conservative ground-link heuristic, not a proof of traversability, a generated navmesh, or a flight planner. It does not model acceleration, energy, dynamic obstacles or AC-specific movement. Callers must rebuild after geometry moves; no automatic runtime integration yet. Old imports without original collision records are rejected rather than assumed traversable.

Regression scenarios in test_gen1_stage verify solid wall rejection in the blocking direction, pass-through class handling, unsupported airborne points, disconnected levels, bounded link chaining and insufficient output capacity. Release headless suite 61/61 passed; SDL executable linked. No new gameplay victory or Windows validation.

The read-only audit tool in validation/moa-m32 uses actual US Disc 1 stage 03 collision. Of 16 route and diagnostic positions, 7 have nearby floor support, with 6 directed sampled ground links. The M31 grounded anchor is supported (area 3). External elevated staging queries at (3450,-2500,0), (0,-4875,3350), (-3350,-7250,0) have no nearby floor; a bounded 250-unit grid search within +/-1500 x/z finds nearest sampled floor candidates (1950,-2500,0), (0,-4875,1850), (-1850,-7250,0) in areas 86,89,93 respectively. These are floor support observations, not demonstrated clear or reachable landing positions. Next: clearance-aware flight transition candidates, energy feasibility, then connect graph search to bounded pilot recovery. Preserve confirmed objectives and normal input-only control.

Reproduce audit after headless build (Linux):
```
cc -std=c11 -Isrc/gen1 validation/moa-m32/audit-tower.c <build>/libacr_gen1.a <build>/libacr_core.a -o audit-tower
./audit-tower <import>/stages/03/collision.obj <import>/stages/03/collision.txt
```
