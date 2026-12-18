"""Summarize archived trials and check exact controls (run from source root)."""
import csv
from collections import defaultdict
from pathlib import Path
from statistics import mean
root = Path(__file__).resolve().parent
maps = [11, 22, 27, 33, 39]

def rows(path):
    with path.open(newline='') as f:
        return list(csv.DictReader(f))

for m in maps:
    for a, b in [(root/f'map{m}-p5.csv',root.parent/'m91k'/f'map{m}-timed-both.csv'),
                 (root/f'map{m}-auto.csv',root/f'map{m}-timed-d3-3.csv')]:
        assert len(rows(a)) == 36 and rows(a) == rows(b), (a,b)
print('180/180 M91K control rows and 180/180 final automatic-defense rows exactly reproduced')
for name in ['p5','p10','p11','p12','d1','d2','d3','d4','d5','untimed-d0-0','untimed-d3-0','timed-d0-3','timed-d3-3','auto'] + [f'foe{f}-d{d}' for f in ('0-1','8-1','5-1') for d in (0,3)]:
    group = defaultdict(list)
    for f in sorted(root.glob(f'map*-{name}.csv')):
        for r in rows(f): group[r['tier'],r['opponent']].append(r)
    print(name)
    for (tier,opponent), rr in sorted(group.items()):
        print(f'  {tier:5} {opponent:6}: {sum(r["result"]=="1" for r in rr):2}/{len(rr):2} wins, mean AP margin {mean(int(r["ap_player"])-int(r["ap_foe"]) for r in rr):+.0f}')
all_rows = [r for f in root.glob('*.csv') for r in rows(f)]
assert all(len(rows(f)) == 36 for f in root.glob('*.csv'))
assert not sum(int(r['barrel_launch_player']) for r in all_rows)
print(f'{len(all_rows)} total trials, zero player barrel-aim gun launches')
