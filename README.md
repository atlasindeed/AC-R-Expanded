# AC:R Expanded · combat and replay research

How can a pilot have a lock when it decides to fire, yet miss the lock check when the gun actually fires? This technical preview describes how we studied that question in a native C simulation of first-generation mech combat. It also explains how we measure damage when a missile, shell or blade connects several ticks after a decision.

The work builds on [Hatdagger’s Armored-CoreR](https://github.com/Hatdagger/Armored-CoreR). We implement rules in native source and compare behavior using local inputs. We do not translate the original executable into C or claim matching machine code. For recompilation and decompilation researchers, the useful comparison points are event order, input state, seed, geometry and measurable outcomes.

Read the [technical notes](TECHNICAL.md) for experiments, limitations and the match key. The small [CSV checker](check_trials.py) runs with Python 3.9+ and the standard library. To try it from this directory, create two synthetic trials in a scratch directory.

```sh
mkdir trial-example && cd trial-example
printf 'tier,stage,opponent,seed,swap,ap\nlight,1,test,1,0,92\nlight,1,test,1,1,75\n' > a.csv
printf 'tier,stage,opponent,seed,swap,ap\nlight,1,test,1,1,75\nlight,1,test,1,0,92\n' > b.csv
python3 ../check_trials.py a.csv b.csv
```

Expect `2 matched rows`. Change 92 to 91 in one file and the check should fail. Row order may vary. Every field value must agree. Use the same experimental conditions on both sides. The checker cannot infer those from the key.

This research note includes no game, engine distribution, imported data or proprietary assets. The example is synthetic. The historical results in the technical notes require access to the corresponding private development records for independent replication.

## Acknowledgments

Credit to Hatdagger for Armored-CoreR, VanLaser for dual-analog inspiration, the AC1Recomp researchers and HexedShadowWolf for community testing. Armored Core belongs to its respective rights holders. This independent work has no affiliation with or endorsement from FromSoftware or Sony.
