# G4-S1J • K-17 Silt

Open index.html locally in a WebGL2 browser or load K17.blend in Blender 4.3.2. The GLB is the assembled model. Its 16 mesh nodes carry part_id and mount_id. Use mounts.json to find parent sockets. Blender assembly origins use Z up and forward −Y. GLB translations are parent-relative with Y up and forward +Z. Retain the local origin and parent when replacing a mesh. Append the K17 • SILT collection for reuse without the studio. The paint sheet is shared, so duplicate the material and image for independent edits.

The long track runs flank a single low bridge. A yaw bearing replaces the biped pelvis. The narrow optic sits between an offset projecting boom and a swept fin bank. From the rear, paired drives frame the core. Check the silhouette in side and rear views before judging paint. Flat panels share atlas cells including repeated unit numbers.

## Reproduction

From tools/foundry/keel with a new absolute output directory in OUT, run

    blender -b --factory-startup -t 2 --python-exit-code 1 -P machine.py -- "$OUT"
    blender -b "$OUT/K17.blend" -t 2 --python-exit-code 1 -P verify.py
    python3 package.py "$OUT"
    python3 test_view.py "$OUT"

The final test requires Playwright and /usr/bin/chromium. It accepts a hosted URL as a second argument. Generation overwrites files, so save manual edits separately. The inspector expects this translation-only rest hierarchy. Changing the geometry requires reviewing the triangle assertion in verify.py.

## Provenance and boundaries

The external galleries and design interview informed visual direction only. machine.py authors mesh sections, UVs, markings and paint directly in Blender and Python. No disc data, third-party meshes, downloaded textures or old Foundry meshes are inputs. The ledger records output hashes and origin, pending independent review. No release approval is implied.

12,032 triangles at inspection detail. No engine integration, game performance measurements, tread motion, interchangeable second kit, gameplay collision, or combat claims. BVH triangle surface tests sample upper parts against hull and belts and optic against shoulders, drives and rear modules in one-degree steps. They exclude mating surfaces, containment, exploded spacing and arbitrary arm poses. Existing headless tests exercise the unchanged game only.
