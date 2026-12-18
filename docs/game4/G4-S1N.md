# G4-S1N • wide-world collision and private master

Use game4/career. The Blender master, paint, GLB and socket manifest live under
data/foundry/silt at 211aaa9. Check SHA256SUMS there. Desktop CMake configuration
copies the three runtime files into the build tree. The native renderer does
not yet instantiate them. Rebuild the offline inspector with

    python3 tools/foundry/keel/package.py data/foundry/silt

Run in a copy to avoid modifying tracked files. The Blender generator, inspector,
and matched camera comparison are under tools/foundry/keel. The rejected first
generator's unfinished work is separately recoverable on archive/foundry-wip.
Keep these private engineering archives separate from public release staging.
No art or license approval is inferred.

## Engine 8788865

Wide-world collision now groups eight consecutive records per leaf, then
eight adjacent nodes per parent. Separate polygon and area trees preserve
input order and tie outcomes. Each leaf remembers the highest aligned subtree.
A miss skips to its exclusive end. This keeps queries allocation-free. Moving
doors and platforms use the polygon area ID bounds to skip unrelated records,
then refit affected leaves and their ancestors. Wall pushes recheck bounds
against the updated position on each leaf. Small inputs and failed allocations
use the linear solver. Non-wide maps retain linear collision. There is no
change to save formats, game balance, narrative or clock semantics.

The tree favors spatially ordered maps. Interleaved geometry or overlapping
areas can reduce pruning. On the 16,384-record fixture each tree uses 2,341
44-byte nodes on this ABI, up from 1,024 24-byte blocks. No target-console
memory or graphical frame-time measurements were made.

## Native evidence

Follow the build commands in G4-S1H.md. Run test_gen1_world_large and
test_gen1_world_scale from the build directory. The large test places
two synthetic AI pilots near x=60000 on a flat 320000 by 320000 map.
It compares a hash of both pilots' positions, ammo and AP every tick with
a linear view of the same stage. Both finished at 0 and 7700 AP with trace
4596fc2586898be6. Movement tests cover 300 relocations and returns, walls,
partial leaves and a moved area spanning distant source records.

Validation logs are in validation/game4-s1n. The three paired runs in
results.log compile the same test harness against the previous stage source
at 211aaa9 and the new implementation. Median process CPU times in ms follow.

| Work | Previous index | New index |
| --- | ---: | ---: |
| 16,384 tile AI fight | 92.945 | 56.083 |
| 16,384 tiles, 15,000 queries | 22.844 | 5.185 |
| 1,600 tiles, 150,000 queries | 47.335 | 49.855 |

The smaller case regressed by 5.3%. Timing varies with host load. The ratio
printed in each log line compares to a linear scan within that binary.
The SDL smoke uses temporary synthetic catalogs and native combat snapshots.
It exercises terminal commands and persisted state, not graphical mission
flight. Existing game modes still have imported-content dependencies.
