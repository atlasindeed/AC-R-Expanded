"""Compare native benchmark builds locally without retaining any imports."""
import argparse
import csv
import hashlib
import json
import subprocess

parser = argparse.ArgumentParser()
parser.add_argument("baseline")
parser.add_argument("candidate")
parser.add_argument("import_root")
args = parser.parse_args()


def compare(options, expected):
    def run(binary):
        return subprocess.run([binary, args.import_root, *options], check=True,
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE)

    before = run(args.baseline)
    after = run(args.candidate)
    if before.stdout != after.stdout:
        raise SystemExit("CSV changed for " + repr(options))
    records = [json.loads(line) for line in after.stderr.splitlines() if line.startswith(b"{")]
    if records != [expected]:
        raise SystemExit(f"Unexpected configuration: {records!r}")
    rows = list(csv.reader(after.stdout.decode("ascii").splitlines()))
    if len(rows) != 1 + 12 * expected["seeds"] or any(len(row) != 79 for row in rows):
        raise SystemExit("Unexpected CSV shape")
    print(len(rows)-1, "matches", hashlib.sha256(after.stdout).hexdigest(), records[0])


defaults = dict(schema="acr-imported-arena/v1", replay_rules=48, stage=11, seconds=120,
                seeds=1, geometry="posed", objective="timed", player_policy=5,
                foe_policy=5, player_defense=6, foe_defense=6, arena=8, rank=17)
compare([], defaults)
compare("022 30 02 standin 12 0 untimed 3 0 00:01".split(),
        dict(defaults, stage=22, seconds=30, seeds=2, geometry="standin",
             objective="untimed", player_policy=12, foe_policy=0,
             player_defense=3, foe_defense=0, arena=0, rank=1))
