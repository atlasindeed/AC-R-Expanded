"""Compare two matched trial sets, or audit the private M91L CSV archive."""
import argparse
import csv
from itertools import product
from pathlib import Path

KEY = ("tier", "stage", "opponent", "seed", "swap")


def read(path):
    with path.open(newline="", encoding="utf-8") as stream:
        source = csv.DictReader(stream)
        fields = source.fieldnames or []
        if len(set(fields)) != len(fields) or not set(KEY) < set(fields):
            raise ValueError(f"{path}: need unique fields, match keys and measurements")
        rows = {}
        for row in source:
            if None in row or None in row.values():
                raise ValueError(f"{path}: ragged row")
            key = tuple(row[k] for k in KEY)
            if key in rows or any(not value.strip() for value in key):
                raise ValueError(f"{path}: duplicate or empty key")
            rows[key] = row
        if not rows:
            raise ValueError(f"{path}: empty trial set")
        return rows


def compare(left, right):
    if left.keys() != right.keys():
        raise ValueError("different match keys")
    for key, row in left.items():
        if right[key] != row:
            raise ValueError(f"measurements differ for {key}")
    return len(left)


def archive(root):
    files = {p.name: read(p) for p in root.glob("*.csv")}
    if len(files) != 82:
        raise ValueError("expected 82 CSV files")
    for name, rows in files.items():
        stage = name.split("-")[0].removeprefix("map")
        expected = set(product(("stock", "mid", "meta"), [stage], ("legacy", "modern"),
                               ("1", "2", "3"), ("0", "1")))
        if rows.keys() != expected:
            raise ValueError(f"{name}: unexpected trial grid")
        for row in rows.values():
            if len(row) != 79 or row["barrel_launch_player"] != "0":
                raise ValueError(f"{name}: check schema or barrel launches")
    pairs = sum(compare(files[f"map{m}-auto.csv"], files[f"map{m}-timed-d3-3.csv"])
                for m in (11, 22, 27, 33, 39))
    print(f"{sum(map(len, files.values()))} rows, zero player barrel launches, {pairs} matched controls")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("first", type=Path)
    parser.add_argument("second", nargs="?", type=Path)
    args = parser.parse_args()
    try:
        if args.second:
            print(compare(read(args.first), read(args.second)), "matched rows")
        else:
            archive(args.first)
    except (OSError, ValueError, KeyError, csv.Error) as error:
        parser.error(str(error))
