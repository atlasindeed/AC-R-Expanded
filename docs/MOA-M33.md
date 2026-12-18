# M33 — sampled flight transition candidates

Baseline M32 (`a851310`). Adds a portable, read-only `acr_gen1_navgraph_flight` API. Given two supported graph nodes and caller-supplied maximum rise, horizontal distance, drop and overhead clearance, it constructs a four-contact ascent / horizontal crossing / descent candidate. Both endpoints are re-probed to reject stale moved surfaces; feet are placed one world unit above the floor. Every leg is sampled at no more than 16 units per axis using the original directional AC box collision solver, rejecting any collision correction. Bounds protect the original signed-16-bit coordinates. Output is only written on success. No physics, mission or original enemy AI changes.

This is a geometric candidate, not a prediction of boost duration, momentum, turning, energy consumption, enemy interference, or landing success. The caller's travel limits are illustrative policy parameters, not derived equipment capabilities. The API is not wired to the active pilot or shortest-path solver yet; it does not generate arbitrary obstacle-avoiding aerial paths. Moving geometry requires reevaluation. The collision solver is directional and discretely sampled, so acceptance does not prove continuous clearance.

Tests in `test_gen1_stage` cover clear and blocked corridors, unsupported destination, insufficient rise and horizontal range, and endpoint height. Full headless suite 61/61 passed; native `armored-corer` linked. No new sustained sortie or Windows verification.

Read-only original US Disc 1 stage 03 audit (`validation/moa-m33/audit-flight.c`, `flight-audit.txt`) tested the M31 grounded anchor and the three M32 candidate landing positions. Limits: rise 4000, horizontal 5000, drop 1000; clearance 100/200/400/800. The first transition was accepted at all four clearances (rise 2600–3300, horizontal 1545, drop 100–800). The later two transitions were rejected at all four clearances. This narrows the second-bomb approach to a plausible geometric candidate but does not establish traversability in gameplay. Next: generate intermediate staging candidates and equipment-sensitive flight feasibility, then exercise normal-input recovery using candidate corridors.

Reproduce after headless build:
```
cc -std=c11 -Isrc/gen1 validation/moa-m33/audit-flight.c <build>/libacr_gen1.a <build>/libacr_core.a -o audit-flight
./audit-flight <import>/stages/03/collision.obj <import>/stages/03/collision.txt
```
