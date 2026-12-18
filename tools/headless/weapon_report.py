"""Validate one imported arena run against its companion log and summarize by weapon."""
import argparse
import csv
import json
import sys
from collections import Counter, defaultdict

KEY = "tier stage opponent seed swap".split()
FIELDS = ["schema", *KEY, "side", "slot", "name", *(
    "ap_start ammo_start ammo_end launches children contacts direct_ap blast_ap melee_ap self_ap"
).split()]


def key(row):
    return tuple(row[k] for k in KEY)


def summarize(matches, log):
    groups = defaultdict(dict)
    totals = defaultdict(Counter)
    configs = []
    for line in log:
        if line.startswith("{"):
            configs.append(json.loads(line))
        if not line.startswith("weapon-v1,"):
            continue
        values = next(csv.reader([line], strict=True))
        if len(values) != len(FIELDS):
            raise ValueError("bad weapon row")
        row = dict(zip(FIELDS, values))
        group = groups[key(row)]
        slot = int(row["side"]), int(row["slot"])
        if slot in group or slot[0] not in (0, 1) or slot[1] < 0:
            raise ValueError(f"invalid or duplicate weapon {slot}")
        group[slot] = row
    if len(configs) != 1 or configs[0]["schema"] != "acr-imported-arena/v1":
        raise ValueError("expected one arena configuration")
    count = 0
    for match in csv.DictReader(matches):
        group = groups.pop(key(match), None)
        if not group or int(match["stage"]) != configs[0]["stage"]:
            raise ValueError(f"missing or mismatched metrics for {key(match)}")
        count += 1
        losses = [0, 0]
        for side, label in enumerate(("player", "foe")):
            rows = [r for (k, _), r in group.items() if k == side]
            if not rows or {int(r["slot"]) for r in rows} != set(range(len(rows))):
                raise ValueError(f"incomplete slots for {key(match)}")
            for field in ("ammo_start", "ammo_end"):
                if sum(int(r[field]) for r in rows) != int(match[field+"_"+label]):
                    raise ValueError(f"{field} mismatch for {key(match)}")
            for row in rows:
                stats = Counter({k: int(row[k]) for k in FIELDS[9:]})
                if min(stats.values()) < 0 or stats["ammo_end"] > stats["ammo_start"]:
                    raise ValueError("invalid counter")
                dealt = stats["direct_ap"] + stats["blast_ap"] + stats["melee_ap"]
                losses[1-side] += dealt
                losses[side] += stats["self_ap"]
                stats.update(ap=dealt, ammo=stats["ammo_start"]-stats["ammo_end"], equipped=1)
                totals[match["tier"], match["opponent"], label, row["name"]].update(stats)
        for (side, _), row in group.items():
            if int(row["ap_start"]) - int(match[("ap_player", "ap_foe")[side]]) != losses[side]:
                raise ValueError(f"unreconciled AP for {key(match)} side {side}")
    if groups or count != 12 * configs[0]["seeds"] or not count:
        raise ValueError("incomplete run")
    return totals


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("matches")
    parser.add_argument("log")
    args = parser.parse_args()
    with open(args.matches, newline="") as matches, open(args.log, errors="replace") as log:
        totals = summarize(matches, log)
    out = csv.writer(sys.stdout)
    fields = "equipped ammo launches children contacts direct_ap blast_ap melee_ap self_ap ap".split()
    out.writerow(["tier", "opponent", "side", "weapon", *fields, "contact_fraction", "ap_per_ammo"])
    for identity, stats in sorted(totals.items()):
        shots = stats["launches"] + stats["children"]
        out.writerow([*identity, *(stats[k] for k in fields),
                      stats["contacts"]/shots if shots else "",
                      stats["ap"]/stats["ammo"] if stats["ammo"] else ""])


if __name__ == "__main__":
    main()
