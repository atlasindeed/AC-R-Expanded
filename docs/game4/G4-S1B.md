# G4-S1B — Native career terminal and profile integration

Parent G4-S1A. This checkpoint implements the next playable portion of S1/S2/S3, not all of any of those milestones. Read [architecture directive v0.2](ARCHITECTURE-DIRECTIVE-v0.2.md) first: the inherited engine and assets are productive resources, not constraints. Legacy compatibility remains a separate recoverable track. The current native adapter is intentionally replaceable.

## Implemented

- Solo/offline Game IV entry through MISSIONS > GAME IV / CAREER, or `armored-corer <import-dir> --game4`. A separate fixed fixture profile uses the existing platform save directory API; original garage, economy, ladder and mission records are not its career state. Starter AC and 80,000 C are provisional test data.
- Native operations board, contract briefing, world/client-trust projection, persistent event journal, wait confirmation, debrief and pending-action recovery. Embedded versioned `fixture.g4` is synthetic, replaceable content. Game IV draws through the native renderer and uses existing menu actions. No final lore or final UX styling. Selection is by stable contract instance, not a native mission list row.
- Transactional marketplace and equipment changes (buy, sell, fit, optional parts); current component catalogue is an adapter to the imported catalogue. No campaign tick advances on a garage action. Current UI is a simple textual marketplace, not the final visual garage.
- Asset/mission capability preflight, existing native custom mission launch with a frozen build and reward policy, durable launch commit, terminal result dispatch before legacy settlement. Guard direct mission part awards and Arena fate side effects; Game IV does not call original mission settlement dispatch or the old forced-win test hook. Only nonvariant templates without pickups are admitted until the adapter can account for those consequences. The current native adapter's fixed IDs, map types, layout and expense rules are not the intended limits of the modern engine.
- Pending action recovery is explicit, technical failure does not spend fictional time or money, and a failed result save keeps a receipt candidate in memory for retry. Existing profile backup semantics retained. One fixed profile, not profile browser/migration support.
- Read-only `acr-game4-inspect` utility projects persisted world, ledger, contracts and typed journal for reproducible testing without changing the save.

## Cross-system interfaces

Terminal actions call coordinator commands. The runtime adapter loads the frozen build, verifies actual stage/model readiness, then commits launch; terminal battle facts go back through the same economic/world transaction. The current UI has no independent wallet, timers, news or political state. Future official Arena, roster, generalized objective/fate tags, authored rules, product catalogue, and recurring business should consume the same action IDs and events. Do not perpetuate legacy catalogue limits when developing those systems. The long-term direction is a generalized modern component registry and reusable objective/runtime adapters, with import conversion for the original asset library.

## Reproduction

```
cmake -S . -B build -G Ninja -DACR_BUILD_GAME=ON -DACR_GEN2=OFF -DACR_RENDER_GLES=ON -DFETCHCONTENT_SOURCE_DIR_SDL3=/path/to/SDL-release-3.2.30
cmake --build build
ctest --test-dir build --output-on-failure
build/acr-game4-check data/campaigns/game4/fixture.g4 /path/to/import
build/armored-corer /path/to/import --game4
build/acr-game4-inspect data/campaigns/game4/fixture.g4 /path/to/profile.g4save
```

Linux GCC, pinned SDL 3.2.30, OpenGL ES via Mesa software offscreen driver. Local MoA Disc 1 and PP imports are required for fixture play; no disc data distributed. For offscreen QA set `SDL_VIDEODRIVER=offscreen EGL_PLATFORM=surfaceless SDL_OPENGL_LIBRARY=/usr/lib/x86_64-linux-gnu/libGL.so.1 SDL_AUDIODRIVER=dummy LIBGL_ALWAYS_SOFTWARE=1`, use an isolated `ACR_PREF_DIR`, existing `ACR_KEYS` menu scripting, `ACR_SHOT`/`ACR_SHOT_MS` captures. Optional `ACR_GAME4_QA=1` enables normal-input mission pilot (with `ACR_MISSION_PILOT=balanced`, optional fast stepping), and scripted pause navigation. Not a production shortcut or a fabricated result.

## Outstanding

S1: content migration, profile selector and crash/power loss coverage; Windows/Android runtime untested. S2: complete imported native success/failure/abort acceptance, tagged objectives/actor outcomes, independent equipment and mission adapters, recurring instances, more expressive eligibility, insolvency recovery. S3: dedicated hub, controller hardware test, regional filters, actual news/mail (raw journal is not news), full career dimensions and license rules, visual garage. S4–S8: unchanged dependency plan, interpreted under v0.2. No final narrative choices. Current E03 scaling and control/animation/effects work remains a parallel engine track. All three prior branches retained.

## Observed release evidence

- Full graphical build passes; final configured CTest 68/68. Five fixture template asset preflights pass.
- Actual SDL profile creation, native imported C1 deployment and ordinary-input weapon use; pilot did not finish in the capture window. Camera clipped against environment in that capture; no visual polish claim.
- Relaunch after interruption: explicit UI recovery restores 80,000 C / tick 0 / no pending action, records rollback, reopens offer.
- Actual second recovery and subsequent imported C1 deliberate abort via ordinary pause-menu input: `DEBRIEF COMMITTED`, persisted action 3 as aborted, tick 1, 80,000 C, client trust -2, no pending action. Original garage save and mail hashes unchanged across final abort. The direct-start legacy disc-update notification was suppressed after early QA runs exposed repeated notification writes; normal shared startup can still create a legacy profile or perform other housekeeping, so complete process-level mode isolation is not yet established.
- Native win and timeout failure remain proven only with S1A's synthetic combat placements, not imported SDL missions. S2 gate remains open. See validation/game4-s1b for logs and screenshots.
