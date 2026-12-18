# Three combat experiments in AC:R Expanded

**Can a modern pilot make better decisions while the weapons still obey the same rules?** We tested that question at three points in a duel. First we checked when a pilot commits to a shot. Then we measured which weapon it held. Finally we followed the damage after impact.

Thanks to Hatdagger for building Armored-CoreR. The observations here are intended for technical discussion. Feedback on overlapping upstream work, differences from original hardware and useful regression cases is welcome.

## Where the work starts

[Armored-CoreR](https://github.com/Hatdagger/Armored-CoreR) is the foundation. Expanded builds on its native C engine, including the existing simulation, import, desktop and replay systems. It does not recompile the original game executable. The experiments below describe changes recorded during Expanded development. The project moved to GitHub as a source snapshot, so the exact upstream fork point and the authorship of individual changes cannot be reconstructed from Git history alone.

## 1 · A lock can expire between decision and execution

An expert pilot requests a shot while the target is locked. Before the gun fires, the target moves out of range or behind a wall. At 60 simulation steps per second and 22 weapon ticks per second, the cached lock can still be set.

The M91F experiment checks the target and muzzle path again when an eligible gun trigger executes, before charging ammunition. It leaves manual fire and bursts already in progress alone. A synthetic test starts with 200 rounds and compares the same trigger with the check off and on.

| Condition when the trigger executes | Shots with check off | Shots with check on | Rounds left with check on |
| --- | ---: | ---: | ---: |
| Target exits range | 1 | 0 | 200 |
| Target exits range between weapon ticks | 1 | 0 | 200 |
| Jam begins between weapon ticks | 1 | 0 | 200 |
| Cover appears after aim | 1 | 0 | 200 |
| Valid lock and clear path | 1 | 1 | 199 |

**For discussion** — Would you keep this check at trigger execution, or handle stale acquisition earlier in the pilot?

## 2 · Was the pilot even holding the gun?

A low overall lock rate suggested a targeting problem. In a two-map sample against modern EX300, stock and mid builds spent about 86% of their time with missiles selected. While holding guns, they had a lock roughly 73% and 79% of the time. Switching weapons kept interrupting acquisition.

M91J gave expert modern pilots a reason to retain a usable mobile gun through reload. The pilot could still switch when ammunition, energy or range made the gun unusable. The historical comparison used 30 fights per cell.

| Build against EX300 | Earlier selection | Gun preference |
| --- | ---: | ---: |
| Mid against legacy pilot | 1 win | 29 wins |
| Mid against modern pilot | 0 wins | 2 wins |
| Stock against modern pilot | 0 wins | 0 wins |

The strongest change depended on the matchup. That’s why the benchmark varies both starting sides, loadouts and opponent control modes. This result alone would be a poor reason to change weapon balance.

## 3 · A cannon with zero direct hits

In the M91N experiment, Napoleon’s timed WC-IR24 recorded **zero direct contacts and 70,415 AP of blast damage** across 12 stage-27 duels. Its shell triggers a burst. Counting direct contacts alone would make a dangerous weapon look useless.

The experiment follows the firing slot through a delayed explosion, measures AP actually removed after armor and lethal clipping, and separates self-damage. Across 48 paired native matches, the normal 79-column match CSV remained byte-identical with telemetry enabled. This checks for a change in these runs. Fidelity to the PlayStation original remains a separate question.

**For discussion** — Which measurements would help you compare a native run with behavior observed on original hardware?

## Limits and next steps

The campaign checker exercises progression, saves, retries and ladder transitions with scripted outcomes. It cannot establish that a player can complete every mission. The original standalone career prototype is a separate, unfinished effort.

It contains no executable, game assets, imported data or saves. No endorsement or permission to redistribute is assumed. Historical credits also include VanLaser for dual-analog inspiration, the AC1Recomp researchers and HexedShadowWolf for community testing.
