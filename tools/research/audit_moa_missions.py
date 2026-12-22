"""Compare all stock mission specs with a local US Disc 1 import.

Run with python3 -BI tools/research/audit_moa_missions.py IMPORT_ROOT
and optionally --log PATH for a native opening or save check. Only
structural coverage is tested. A declared film need not play in real time.
"""
import argparse
import json
from pathlib import Path
import re
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import moa_missions
import moa_stage

SPECS = Path(__file__).resolve().parents[2] / "data/missions/moa"


def radio_track(data, start, end):
    """Only decode complete general tracks containing waits and radio."""
    if start+2 > end or struct.unpack_from("<H", data, start)[0] != 0:
        return []
    at, tick, cues = start+2, 0, []
    while at+2 <= end:
        op = struct.unpack_from("<H", data, at)[0]
        if op == 0xffff:
            return cues
        if at+4 > end or op not in (0xfff0, 0x1004):
            break
        arg = struct.unpack_from("<H", data, at+2)[0]
        if op == 0xfff0:
            tick += arg
        else:
            cues.append((tick, arg))
        at += 4
    return []


def films(data):
    if not data:
        return []

    def word(at):
        return struct.unpack_from("<H", data, at)[0]

    first = word(0)
    if not first or first % 2 or first >= len(data):
        raise ValueError("bad film offset table")
    offsets = [word(i) for i in range(0, first, 2)] + [len(data)]
    result = []
    for start, end in zip(offsets, offsets[1:]):
        if start + 6 > end or end > len(data) or start + 6 + 2 * data[start + 2] > end:
            raise ValueError("bad film header")
        header = start + 6 + 2 * data[start + 2]
        # Execution order differs from storage order on some maps.
        tracks = sorted(word(i) for i in range(start+6, header, 2)) + [end]
        cues = []
        for left, right in zip(tracks, tracks[1:]):
            if not header <= left < right <= end:
                raise ValueError("bad film track offsets")
            cues.extend(radio_track(data, left, right))
        result.append((word(start + 4), cues))
    return result


def audit(root, log):
    folder = root / "unpacked/GG/COM/FDAT"
    errors = []
    total = [0, 0, 0, 0]
    print("map placements handlers events films")
    for slot in range(20):
        spec = json.loads((SPECS / f"moa-m{slot:02}.json").read_text(encoding="utf-8"))
        objects = moa_missions.objects(folder, slot)
        chunks = moa_stage.chunks((folder / f"{5*slot+4:03}.bin").read_bytes())
        records = films(chunks[5])
        durations = [ticks for ticks, _ in records]
        for cut in spec["cutscenes"]:
            n = cut["n"]
            if 0 <= n < len(records):
                listed = {(cue["tick"], cue["line"]) for cue in cut.get("radio", [])}
                for tick, line in records[n][1]:
                    if (tick, line) not in listed:
                        print(f"review {slot:02} film {n}: line {line} at {tick} outside cut radio list")
        handlers = {obj[4] for obj in objects}
        declared = [unit["type"] for unit in spec["units"]]
        cuts = [(cut["n"], cut["ticks"]) for cut in spec["cutscenes"]]
        events = [event["id"] for event in spec["events"]]
        if spec["slot"] != slot or spec["game"] != "moa":
            errors.append(f"{slot}: wrong spec identity")
        if sorted(handlers) != sorted(declared):
            errors.append(f"{slot}: placement handler mismatch")
        if sorted(cuts) != list(enumerate(durations)):
            errors.append(f"{slot}: film number or duration mismatch")
        if len(set(events)) != len(events):
            errors.append(f"{slot}: duplicate event ID")
        if log is not None:
            counts = re.findall(rf"mission map {slot:02}: (\d+) objects,", log)
            if set(counts) != {str(len(objects))}:
                errors.append(f"{slot}: missing or mismatched runtime object count")
            for rate in (22, 60):
                if not re.search(rf"^map {slot} at {rate} Hz: .*result 1$", log, re.M):
                    errors.append(f"{slot}: no successful {rate} Hz encounter")
        row = [len(objects), len(handlers), len(events), len(durations)]
        print(f"{slot:02}", *row, spec["name"])
        total = [a+b for a, b in zip(total, row)]
    print("total", *total)
    for error in errors:
        print(error, file=sys.stderr)
    return int(bool(errors))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("--log", type=Path)
    args = parser.parse_args()
    sys.exit(audit(args.root, args.log.read_text(encoding="utf-8") if args.log else None))
