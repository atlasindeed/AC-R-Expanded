# ACRGU development instructions

Atlas directs Project AC:R Expanded (ACRGU). Game IV is an original, extensible mech game. Treat the archived legacy branch as a historical compatibility baseline, not a constraint on original-game design. Read `docs/game4/ARCHITECTURE-DIRECTIVE-v0.3.md` and the latest milestone note before changing architecture. Use only original or appropriately licensed assets for the new game; keep any local disc-derived assets, saves, and imports off GitHub. Preserve existing notices and credits.

## Workflow

- `main` is the validated baseline; use `develop` and short feature branches for changes. Open a pull request with scope, test evidence, limitations, and follow-up work.
- Preserve recoverable checkpoints and deterministic replays. Keep changes small and reviewable; update replay rules/version when simulation behavior changes.
- Do not change public saves, campaign transactions, equipment contracts, or production AI defaults silently. Test explicit controls alongside experimental policies and record seeds/configuration.
- Do not commit disc images, extracted assets, secret keys, machine-local caches, or unreviewed generated output. Do not activate upstream release or relay services for this private project.
- Original Game IV career state and settlement are separate from legacy state. Keep durable transaction IDs and typed outcomes stable; a technical launch failure is not a fictional loss.
- Support Windows desktop playtesting (portable installation on a user-chosen drive), Linux headless testing, and modern controller input. Explicitly distinguish automated test results from physical controller and desktop verification.

## Validation

From the repository root:
```sh
cmake -S . -B build-headless -DCMAKE_BUILD_TYPE=Release -DACR_BUILD_GAME=OFF
cmake --build build-headless --parallel
ctest --test-dir build-headless --output-on-failure
```

For a Windows desktop build see `Build-Local.ps1` and `docs/DEVELOPING.md`. All imported-data validation uses locally supplied content only. Record the platform, commit, test counts, replay rules and remaining limitations in milestone notes. Do not claim a test that was not executed.
