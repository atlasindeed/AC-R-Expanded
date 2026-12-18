# M50 gameplay branch • 6 • Native acceptance runs

Branch m50-gameplay, based on the verified M50 f74e6a83dccf01cca99959a3129235cc6dbe507b. See M50-GAMEPLAY-1 through 5 for engineering notes. All source and test changes through 5 remain intact. This checkpoint adds a successful airport intercept route and repeatable end-to-end validation. The direct runs are separate chapter 21 replays using the M12 XR save. The saves already list these missions. Validate each new sortie count, success count, specific mission events and DONE, never the existing completed list.

| Mission | Evidence | Last sampled AP | Credits after settlement |
|---|---|---:|---:|
| 03 Destroy Cannon | 13 waypoints, COM 163, Toll-Keeper down and rank 29 | 2556 | 108985 |
| 06 Assist Marine Lab | Five guards and the large MT down, Barrel lost | 8211 | 125041 |
| 07 Retrieve Secret Files | 19 waypoints, lift, timed emitters, armored car destroyed, Lucky Hopper alive | 597 | 107926 |

All started at 80000 credits. A longer sprint toward x 1500 left the AC exposed and booked a loss. Ending the approach at x 3800 and transferring control to the aggressor preset intercepted the vehicle. The successful replay is a route fixture and does not teach the pilot to discover this path unassisted.

## Reproduce

Use the native Linux SDL build with original US Disc 1 data imported into its build/import directory. From the source root run the following with three unused output paths. Offscreen Mesa, Python 3 and dummy SDL audio were used. The script refuses to reuse an output folder. Timing and combat may vary. Check logs for late completion or timeout on slower computers.

```sh
python3 validation/m50-gameplay-6/replay.py build replay-03 03
python3 validation/m50-gameplay-6/replay.py build replay-06 06
python3 validation/m50-gameplay-6/replay.py build replay-07 07
```

For recovery from the supplied M50 Git checkout, fetch the update bundle with the following commands on a clean checkout. The full bundle also works as a standalone git clone source.

```sh
git fetch ../ACR-M50-Gameplay-6-update.bundle refs/heads/m50-gameplay:refs/heads/m50-gameplay 'refs/tags/moa-m50-gameplay-*:refs/tags/moa-m50-gameplay-*'
git switch m50-gameplay
```

Outstanding work includes first-time campaign gates, Fortress and Transports victories, original timing and graphics, authentic launch joints, switch behavior, sound 191, the surviving Barrel branch, Disc 2, and Windows and controller validation. No campaign-wide completion claim. Keep other newer branches separate until compared.
