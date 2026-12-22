<div align="center">

<img src="docs/media/acrg-banner.svg" alt="Project AC:R Expanded — ACRGU native mech combat engine" width="900">

# Project AC:R Expanded

**Native mech combat. First-generation heritage. Original game development.**

[![Baseline](https://img.shields.io/badge/baseline-M91CB-385c80)](docs/game4/M91CB.md)
[![Replay rules](https://img.shields.io/badge/replay_rules-59-385c80)](#engine-and-development-status)
[![Language](https://img.shields.io/badge/language-C%2FC%2B%2B-385c80)](CMakeLists.txt)
[![SDL](https://img.shields.io/badge/SDL-3.2.30-385c80)](#build-and-quick-start)
[![Status](https://img.shields.io/badge/status-active_development-a64239)](docs/DEVELOPMENT-LOG.md)
[![Public desktop CI](https://github.com/atlasindeed/AC-R-Expanded/actions/workflows/build.yml/badge.svg?branch=main)](https://github.com/atlasindeed/AC-R-Expanded/actions/workflows/build.yml)

</div>

**A personal, native C rebuild of first-generation Armored Core for PC, with modern controls, AI pilots and a focus on single-player missions and Arena battles.**

I’m starting with *Armored Core: Master of Arena* (MoA) and working toward playable parity across the original PlayStation trilogy, including *Armored Core* (AC1) and *Project Phantasma*. The engine builds on [Armored-CoreR](https://github.com/Hatdagger/Armored-CoreR). It implements game behavior directly in C without recompiling the PlayStation executable.

**To play**, build the desktop app and import compatible data from your own disc. Disc images and local imports are excluded. **To explore without a disc**, try the [combat experiments](docs/review/README.md), including why a cannon with zero direct hits still dealt damage.

[Screenshots](#ravens-nest) · [Build and quick start](#build-and-quick-start) · [What works](#core-features) · [Project terms](#a-personal-project) · [Credits](#credits-and-provenance)

## A personal project

I work on AC:R Expanded in my own time. I share snapshots here so people can follow along. I may continue development privately, take the repository private, or stop publishing updates at any time.

If I use your work, I’ll do my best to credit you accurately. I can’t promise a reply, payment, acceptance, ongoing support, or a public release. Please read [Before you contribute](CONTRIBUTING.md) first. If that arrangement doesn’t work for you, it’s completely fine to sit this one out.

Please don’t redistribute the project without permission. Public visibility grants no additional redistribution rights beyond those already provided by applicable licenses, law, or GitHub’s terms.

## Raven’s Nest

The selected tile tilts upright at the front of the ring. Choose a section and its icon moves to the upper left before the submenu opens.

| [![Carousel with Garage selected](docs/media/nest-hub.png)](docs/media/nest-hub.png) | [![Garage with Assembly highlighted and preview on the right](docs/media/nest-garage.png)](docs/media/nest-garage.png) |
| --- | --- |
| **Hub** · Rotate through the available sections. | **Garage** · Inspect the build alongside the menu. |
| [![Ranked Arena roster in Reference Only mode](docs/media/nest-arena.png)](docs/media/nest-arena.png) | [![Loading card with a violet bar expanding from the center](docs/media/nest-loading.png)](docs/media/nest-loading.png) |
| **Arena** · Browse ranked pilots before qualifying. | **Loading** · The bar expands from the center toward both edges. |

Captured offscreen in the Linux desktop renderer without a disc import. The Garage shows placeholder geometry and the Arena uses sample pilots. Select an image for the full frame.

## Engine and development status

**ACRGU** is an extensible native mech-combat engine developed under **Project AC:R Expanded**, and the foundation for **Game IV**, an original standalone game (working title). Historical compatibility and locally imported research data remain separate from the original production target.

> [!NOTE]
> This checkpoint includes the [mission and cinematic audit](docs/game4/M91CB.md), [Raven’s Nest carousel and loading cards](docs/game4/GEN1-PRESENTATION.md) and the M92 engineering guide. Replay rules remain 59. See the [development log](docs/DEVELOPMENT-LOG.md) for release evidence.

[Game IV direction](docs/game4/ARCHITECTURE-DIRECTIVE-v0.3.md) · [Development instructions](AGENTS.md) · [Repository baseline](docs/REPOSITORY-BASELINE.md)

### Reproduce the combat experiments

[Follow a shot from the trigger to the damage report](docs/review/README.md).
The [reproduction guide](docs/review/REPRODUCE.md) starts with a disc-free
check of the retained trials and includes optional native mission tests
for people with their own local import.

## Verified baseline

| Check | Result | Evidence |
| --- | --- | --- |
| Linux desktop Release with local import | 96/96 passed | [Mission coverage](docs/game4/M91CB.md) |
| Linux headless Release | 81/81 passed | [Promotion record](docs/DEVELOPMENT-LOG.md) |
| Imported-data AI benchmarks | 2,952 recorded matches | [M91L report](docs/game4/M91L.md) |
| Imported campaign progression | Eight scripted-outcome routes passed in M91H | [M91H report](docs/game4/M91H.md) |

CI verifies compilation and the automated test suite on the migrated tree. It is not proof of physical controller behavior, graphics/audio fidelity, complete mission playthroughs, Internet services, Android or Steam Deck compatibility. The imported-data benchmark and progression results are historical milestone evidence, not disc-based tests rerun in CI.

## Engine architecture

```mermaid
flowchart TD
    H[Historical compatibility] --> E[ACRGU native engine]
    G[Game IV] --> E
    E --> C[Combat and AI]
    E --> A[Garage and arena]
    E --> M[Mission and career systems]
    E --> N[Networking and input]
```

*Conceptual subsystem overview; not a source dependency graph.*

## Core features

| Area | Current status |
| --- | --- |
| Native combat and AI | Implemented; automated combat, movement, targeting, and deterministic simulation tests. Modern controls and expert-pilot acquisition/evasion are active development areas. |
| Garage and loadouts | Raven’s Nest carousel with a hangar fallback, local assembly, equipment fitting, paint and save/build management. Up to 40 stored builds. |
| Arena and Rogue Arena | MoA ranked profiles open in Reference Only mode until sub-arena qualification. The original story gate for unranked challenges remains under review. The engine includes a local ladder and rogue runs. Imported campaign progression and duel benchmarks have been tested. Full human-play acceptance and every opponent/mode are not established. The first-generation ranking-only reference is not a playable arena. |
| Campaign and missions | Legacy mission engine, locally imported mission records and scripted progression, plus authored mission tools. Individual mission coverage varies; complete trilogy parity and autonomous end-to-end clears are not claimed. |
| Game IV | Separate, persistent career fixture and transaction rules, authoring/check tools and proving-ground combat. Original standalone campaign, assets and complete independent startup are still in development. |
| Controls | Classic, Dual Analog, Modern and keyboard/mouse code paths. Modern is currently an offline mode; online uses Dual Analog. Physical-controller testing of M91L remains pending. |
| Networking | Split-screen, LAN/direct network and rollback code present; automated rollback test passed. Live multiplayer/co-op reliability on this checkpoint has not been independently verified. Hosted lobby discovery and share-code services require a configured private relay; none is configured in the standard build. |
| Art | Original K17 editable Blender master, GLB and paint are in the authoring tree. This is an art study, not a completed independently licensed part catalog or a claim of in-game asset replacement. |

For detailed evidence and remaining gaps see the [README claim audit](docs/README-CLAIM-AUDIT-M91L.md).

## Platform compatibility

| Platform | Validation |
| --- | --- |
| Windows desktop | See the [public desktop checks](https://github.com/atlasindeed/AC-R-Expanded/actions/workflows/build.yml) for build status. Physical controllers remain unverified. |
| Linux desktop | 96/96 local tests passed |
| Linux headless | 81/81 local tests passed |
| Android | Source retained; outside current CI |
| Steam Deck | Not certified |

## Build and quick start

Run routine regressions locally with Python 3, CMake and a C toolchain.
This command checks the retained benchmark controls and preview manifest,
then builds and tests the Release headless targets. It needs no SDL or disc
data. Use a dedicated directory because the command configures a headless build.

```sh
python tools/check_local.py
```

The default output is `build-local-checks`. On Windows you can choose
another drive with `python tools/check_local.py --build-dir E:\ACRGU-checks`.

[GitHub Actions](https://github.com/atlasindeed/AC-R-Expanded/actions) builds and tests Linux and Windows on pushes and pull requests. This repository publishes source snapshots. Build locally to play.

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

## Development and roadmap

- [x] Native combat engine foundation
- [ ] Historical compatibility and mission acceptance
- [ ] Modern controls and expert-pilot AI refinement
- [ ] Game IV career and authoring framework expansion
- [ ] Independent standalone campaign and original asset production

### Documentation

| Resource | Purpose |
| --- | --- |
| [Architecture directive](docs/game4/ARCHITECTURE-DIRECTIVE-v0.3.md) | Game IV direction |
| [Development log](docs/DEVELOPMENT-LOG.md) | Snapshot validation and remaining checks |
| [M91L milestone](docs/game4/M91L.md) | Checkpoint evidence |
| [Claim audit](docs/README-CLAIM-AUDIT-M91L.md) | Verified capabilities and limitations |
| [Repository baseline](docs/REPOSITORY-BASELINE.md) | Migration and provenance |
| [AGENTS.md](AGENTS.md) | Development workflow |

### Contributing

[Technical feedback](CONTRIBUTING.md) · [Report sensitive issues privately](SECURITY.md)

- [M91L milestone report](docs/game4/M91L.md) and [current Game IV direction](docs/game4/ARCHITECTURE-DIRECTIVE-v0.3.md).
- [Issues and playtest feedback](https://github.com/atlasindeed/AC-R-Expanded/issues) — specify commit/build, platform, input device, and reproducible steps.

The original upstream documentation is preserved in the historical checkpoint for attribution and recovery, not as authoritative current instructions. No download, release or popularity metrics are claimed for ACRGU.

## Credits and provenance

The project retains the Armored-CoreR foundation from Hatdagger and the historical credits for VanLaser (dual-analog inspiration), the retired AC1Recomp research work, and HexedShadowWolf (community testing). Third-party notices remain with their respective files. See [repository baseline](docs/REPOSITORY-BASELINE.md) for migration exclusions and [architecture direction](docs/game4/ARCHITECTURE-DIRECTIVE-v0.3.md) for original-content and clearance requirements.

This development project is not affiliated with or endorsed by FromSoftware or Sony. The upstream developer has not endorsed this project or granted a project-wide redistribution license. Existing notices and rights remain with their respective holders.
