# AC:R Expanded

**Full source for review · Native C engine · M91N + M92 · Replay rules 48**

AC:R Expanded explores modern controls, targeting and AI in [Hatdagger’s Armored-CoreR](https://github.com/Hatdagger/Armored-CoreR). The engine implements combat rules in native C. It does not translate the original game executable. This repository documents work in progress for Armored Core players, engine developers and recompilation researchers.

## For Hatdagger and the Armored Core development community

Thank you, Hatdagger, for building the foundation for this project. I’m sharing the current source so you can inspect the changes, build them and judge the results yourself. I’d like to hear which parts you find useful, whether you’re comfortable with continued sharing, and whether you’d be interested in collaborating. [Open a discussion in Issues](https://github.com/atlasindeed/AC-R-Expanded/issues).

This snapshot includes the [engine](src), [desktop shell](src/platform/sdl3), [tools](tools), [tests](tests), [campaign and mission definitions](data), [original Blender study](data/foundry/silt), [milestone notes](docs/game4) and [benchmark records](validation/m91l). It excludes private development history, disc images, personal saves, local imports and signing credentials. The upstream developer has not endorsed this project or granted a project-wide redistribution license. Existing notices and rights remain with their respective holders.

## Combat research

**Can a pilot hold a lock and still waste a shot?** In a regression test, cover appears after the pilot decides to fire. The lock stays set. Checking the muzzle path at execution saves a round, and the same pilot still fires when the path is clear.

**[Explore three combat experiments](docs/review/README.md)**

| To explore | Start with |
| --- | --- |
| Why a locked pilot can waste ammunition | [Trigger check and regression test](docs/review/REPRODUCE.md#1-follow-a-single-shot) |
| How weapon choice changes a duel | [Pilot decisions and controlled trials](docs/review/REPRODUCE.md#2-compare-pilot-decisions) |
| Where each point of damage came from | [Weapon telemetry and its limits](docs/review/REPRODUCE.md#3-follow-the-damage) |
| What the campaign tests actually prove | [Progression and save checks](docs/review/REPRODUCE.md#4-check-progression-separately) |

[Run the review without disc data](docs/review/REPRODUCE.md) · [Build the desktop project](#build-and-test) · [Technical feedback](CONTRIBUTING.md) · [Security](SECURITY.md)

This tree combines [M91L](docs/game4/M91L.md), [M91M benchmark validation](docs/game4/M91M.md), [M91N damage attribution](docs/game4/M91N.md) and the M92 engineering review. The [original technical notes](TECHNICAL.md) and [standalone CSV checker](check_trials.py) remain available. Earlier commit IDs and PR numbers in milestone notes refer to the development history.

## Evidence

| Check | Recorded result | Details |
| --- | --- | --- |
| M91N Linux headless and SDL desktop tests | 81/81 and 85/85 passed | [Validation notes](docs/game4/M91N.md) |
| Native combat comparisons | 48 paired fights, byte-identical match CSVs | [Test configurations](docs/game4/M91N.md#native-comparison) |
| M91L benchmark archive | 2,952 rows including 180 matched defense controls | [Archived data](validation/m91l) |
| M91H campaign progression | Eight routes with scripted outcomes | [Coverage limits](docs/game4/M91H.md) |

See [Actions](https://github.com/atlasindeed/AC-R-Expanded/actions) for builds of this snapshot. Automated tests do not establish full campaign playability, physical controller behavior or console fidelity.

## Current functionality and limits

| Area | Current status |
| --- | --- |
| Native combat and AI | Implemented; automated combat, movement, targeting, and deterministic simulation tests. Modern controls and expert-pilot acquisition/evasion are active development areas. |
| Garage and loadouts | Local assembly, equipment fitting, paint and save/build management. Up to 40 stored builds. |
| Arena and Rogue Arena | Local imported-roster ladder and rogue-run framework present; imported campaign progression and duel benchmarks have been tested. Full human-play acceptance and every opponent/mode are not established. The first-generation ranking-only reference is not a playable arena. |
| Campaign and missions | Legacy mission engine, locally imported mission records and scripted progression, plus authored mission tools. Individual mission coverage varies; complete trilogy parity and autonomous end-to-end clears are not claimed. |
| Game IV | Separate, persistent career fixture and transaction rules, authoring/check tools and proving-ground combat. Original standalone campaign, assets and complete independent startup are still in development. |
| Controls | Classic, Dual Analog, Modern and keyboard/mouse code paths. Modern is currently an offline mode; online uses Dual Analog. Physical-controller testing of M91L remains pending. |
| Networking | Split-screen, LAN/direct network and rollback code present; automated rollback test passed. Live multiplayer/co-op reliability on this checkpoint has not been independently verified. Hosted lobby discovery and share-code services require a configured private relay; none is configured in the standard build. |
| Art | Original K17 editable Blender master, GLB and paint are in the authoring tree. This is a private art study, not a completed independently licensed part catalog or a claim of in-game asset replacement. |

For detailed evidence and remaining gaps see the [README claim audit](docs/README-CLAIM-AUDIT-M91L.md).

## Build and test

Build from source for local testing. The headless path needs no game data. Imported play requires compatible files supplied locally. Keep game files and saves out of issues, patches and CI. There is no supported release installer.

To build the core, tools and automated tests without SDL or original disc data:

```sh
cmake -S . -B build-headless -DCMAKE_BUILD_TYPE=Release -DACR_BUILD_GAME=OFF
cmake --build build-headless --parallel
ctest --test-dir build-headless --output-on-failure
```

For a Windows desktop development build, use CMake, a C/C++ toolchain and SDL 3.2.30. The [local build script](Build-Local.ps1) supports an existing SDL source tree and a user-selected build directory:

```powershell
.\Build-Local.ps1 -SDLSource 'E:\path\to\SDL-release-3.2.30' -RunTests
```

The Linux and Windows builds are CI-tested. Android source is retained, but Android is not in the current CI matrix and requires a locally provisioned signing key. Steam Deck and other devices are not certified targets for this checkpoint.

## Playtesting and data

The current historical test/playtest paths use locally supplied compatible imports. M91H tested separate imports of the two supplied US research discs; the primary campaign path uses the first disc. Keep imports separate. A clean standalone game requiring no original data is the production goal, not a current capability.

Do not commit disc images, extracted import folders or personal saves. The repo contains authored assets, research/test fixtures and source; these remain subject to the project's provenance and redistribution review. No disc images or extracted asset-cache directories are distributed here.

Windows portable preference storage uses `expanded-saves\` next to the executable when `expanded-portable.txt` is present. Otherwise, the isolated per-user folder is used. `ACR_PREF_DIR` can override that location. No upstream saves are copied automatically. Back up saves/imports before changing builds.

**Updates are manual.** The upstream auto-updater is disabled, and the upstream relay is blocked. There is no active ACRGU release/update service advertised here.

## Development

- [Engineering walkthrough](docs/review/REPRODUCE.md) and [reporting guidelines](CONTRIBUTING.md)
- [Game IV architecture](docs/game4/ARCHITECTURE-DIRECTIVE-v0.3.md) and [development practices](AGENTS.md)
- [Migration background](docs/REPOSITORY-BASELINE.md) and [provenance tooling](tools/provenance)

Some historical documents describe earlier private builds. Use this README for the current checkout.

## Credits and provenance

The development baseline retains the Armored-CoreR foundation from Hatdagger and the historical credits for VanLaser (dual-analog inspiration), the retired AC1Recomp research work, and HexedShadowWolf (community testing). Third-party notices remain with their respective files. See [repository baseline](docs/REPOSITORY-BASELINE.md) for migration exclusions and [architecture direction](docs/game4/ARCHITECTURE-DIRECTIVE-v0.3.md) for original-content and clearance requirements.

This development project is not affiliated with or endorsed by FromSoftware or Sony. Access to this repository does not establish permission to redistribute the engine or game content.
