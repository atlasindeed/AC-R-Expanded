# Review the evidence

[Read the short note](README.md) · [Repository overview](../../README.md) · [Desktop build](../../README.md#build-and-test)

## Start without game data

From the root of a checkout containing this guide, use Python 3.9+ to check the retained CSVs. No compiler, emulator or game installation is needed for this step.

```sh
python3 docs/preview/check_trials.py validation/m91l
```

Expected output: `2952 rows, zero player barrel launches, 180 matched controls`. The checker pairs automatic and explicit defense on five stages and compares all fields. A pass verifies agreement in the archives. The historical [comparison script](../../validation/m91l/compare.py) also expects five M91K CSVs absent from this migration.

For a live check, use a C11 compiler, CMake 3.20+, Ninja and Python 3 on Linux. Run from the repository root. No SDL, disc import or relay is needed.

```sh
cmake -S . -B build-review -G Ninja -DCMAKE_BUILD_TYPE=Release -DACR_BUILD_GAME=OFF
cmake --build build-review --parallel 3
ctest --test-dir build-review --no-tests=error --output-on-failure -R '^(gen1_battle|gen1_ai|replay|gen1_moa_flow)$'
ctest --test-dir build-review -V -R '^gen1_battle$' | grep 'M91F scenario'
```

The focused suite should pass four tests. The verbose command shows ten rows, each pair covering the same trigger with the guard off and on. For the full suite, omit the filter and verbose flag. Windows desktop instructions use [Build-Local.ps1](../../Build-Local.ps1) and SDL 3.2.30. The imported benchmark executables are POSIX-only.

## 1. Follow a single shot

Start with [the paired test](../../tests/test_gen1_battle.c#L1106-L1138). Scenario 3 puts a wall in the shot path after the pilot has acquired a lock. Check the actual launch count and ammo. Scenario 4 keeps the path clear to catch a guard that suppresses every shot.

Trace [the pilot request](../../src/gen1/acr_gen1_ai.c#L1448-L1456) to [the trigger check before payment](../../src/gen1/acr_gen1_battle.c#L2118-L2136). [M91F](../game4/M91F.md) describes the original replay rule change. This checkout uses rules 48.

## 2. Compare pilot decisions

[Weapon scoring](../../src/gen1/acr_gen1_ai.c#L532-L554) and [the eight-case test](../../tests/test_gen1_ai.c#L320-L342) show when to retain a gun and when to switch. [M91J](../game4/M91J.md) records the earlier comparison. [M91K](../game4/M91K.md) changed positioning, and [M91L](../game4/M91L.md) narrowed automatic evasion to expert modern duels. Repeating the current policies cannot reconstruct the earlier source revisions.

Optional Linux run with an existing compatible private import. Set `IMPORT` to its local root. Keep the resulting logs in the ignored build directory.

```sh
build-review/acr-imported-arena "$IMPORT" 11 120 1 posed 5 5 timed 6 6 8:17 > build-review/auto.csv 2> build-review/auto.log
build-review/acr-imported-arena "$IMPORT" 11 120 1 posed 5 5 timed 3 3 8:17 > build-review/explicit.csv 2> build-review/explicit.log
python3 docs/preview/check_trials.py build-review/auto.csv build-review/explicit.csv
```

Expect 12 pairs for this import and configuration. Each run uses seed 1, three assemblies, two foe modes and both starts. Check both process exit codes. A safety cap can decide a match by AP. The [runner](../../tools/headless/imported_arena.c) uses standing model geometry. Use identical data revisions and explicit arguments.

## 3. Follow the damage

[M91M](../game4/M91M.md) adds argument validation and run metadata. [M91N](../game4/M91N.md) adds [AP accounting](../../src/gen1/acr_gen1_battle.c#L586-L607). Both are in this checkout. To repeat the timed-shell case using the same headless build and a compatible private import, run the following.

```sh
ACR_WEAPON_METRICS=1 build-review/acr-imported-arena "$IMPORT" 27 60 1 posed 5 5 timed 0 0 8:1 > build-review/duels.csv 2> build-review/run.log
python3 tools/headless/weapon_report.py build-review/duels.csv build-review/run.log
```

Read the six foe rows for WC-IR24 across tiers and pilot modes. Compare the sum of blast AP to direct AP. The report rejects unreconciled losses.

## 4. Check progression separately

[The campaign harness](../../tools/headless/imported_campaign.c) supplies outcomes to the mission and Arena transaction code. [M91H](../game4/M91H.md) describes eight scripted routes over two imports. A later four-route run on one import omitted mission 11 and checked the transition from 18 to 19 without flying the finale. For an existing compatible import, run `build-review/acr-imported-campaign "$IMPORT"`. Passing here establishes scripted reachability and save round trips only.

For feedback, a scenario number, observed result and revision are enough. Keep original files, private paths, memory cards and personal saves local.

## Verification record

On Linux x86-64, the M91L source at `bf347cc` passed 79/79 headless Release tests in a fresh build. The four focused tests passed, with all ten trigger cases as shown in the [review note](README.md). Local import checks produced 12 matched pairs and four scripted ladder completions. A separate M91N build reproduced six WC-IR24 summary rows totaling 70,415 blast AP. The import files remain private. This review did not retest Windows desktop play or a physical controller.
