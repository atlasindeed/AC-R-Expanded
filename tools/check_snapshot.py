"""Check two committed snapshots offline, without fetching or changing either."""
import argparse
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
# Leave repository policy, CI and archival evidence independent.
SHARED = (
    ".gitattributes", ".gitignore", "Build-Local.ps1", "Start-ProvingGround.ps1",
    "CMakeLists.txt", "android", "cmake", "data", "reference", "relay", "src",
    "tests", "tools", "README.md", "docs/media", "docs/game4/GEN1-PRESENTATION.md",
    "docs/game4/M91CB.md",
)


def snapshot(directory, ref):
    output = subprocess.check_output(
        ["git", "-C", str(directory), "ls-tree", "-rz", "--full-tree",
         "--end-of-options", ref, "--", *SHARED]
    )
    entries = {}
    for record in output.split(b"\0"):
        if record:
            metadata, path = record.split(b"\t", 1)
            entries[path] = metadata
    return entries


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("checkout", type=Path)
    parser.add_argument("--local-ref", default="HEAD")
    parser.add_argument("--other-ref", default="HEAD")
    args = parser.parse_args()
    left = snapshot(ROOT, args.local_ref)
    right = snapshot(args.checkout, args.other_ref)
    if b"CMakeLists.txt" not in left or b"CMakeLists.txt" not in right:
        parser.error("Both revisions must contain the engine build definition.")
    changes = 0
    for path in sorted(left.keys() | right.keys()):
        if left.get(path) != right.get(path):
            label = "only here" if path not in right else "only there" if path not in left else "changed"
            print(label, path.decode("utf-8", "backslashreplace"))
            changes += 1
    print(len(left.keys() | right.keys()), "shared paths checked,", changes, "differences")
    return int(bool(changes))


if __name__ == "__main__":
    raise SystemExit(main())
