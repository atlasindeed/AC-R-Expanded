# Project AC:R Expanded development log

## Shared desktop checkpoint

The [Garage and Arena updates](game4/GEN1-PRESENTATION.md) now share the
carousel transition. Ranked MoA profiles can be inspected before qualification.
The original unranked story gate remains open for research. Replay rules stay at 59.

Linux Release passed 81/81 headless checks and 96/96 desktop checks with
a local US MoA Disc 1 import. The README captures use the software renderer
without imports. Physical controller and console comparisons remain open.

Development continues on develop. Public snapshots are promoted explicitly.
Compare committed files offline with `python3 tools/check_snapshot.py /path/to/other/checkout`.
The check covers build inputs, code, tests, tools, the README and its media.
Repository workflows, historical notes and local imports are outside that comparison.

## M91CB · Mission playback and Raven’s Nest

The [mission review](game4/M91CB.md) covers 20 maps and 29 film
definitions. Eleven of the twelve previously flagged radio cues
are accounted for. The fifth Seraph film still lacks a confirmed
trigger. The [Raven’s Nest menu](game4/GEN1-PRESENTATION.md) opens by
default. Set `ACR_NEST_HUB=0` before launch for the hangar fallback.

Linux x86-64 Release passed 96/96 desktop tests with a local US Disc 1
import, 81/81 headless tests and two synthetic film checks. Replay
rules remain 59. Windows, live audio and controller testing remain open.

The public checkout also passed 81/81 headless tests independently. Commit IDs in the mission notes refer to the development repository.
