"""Build the three-file technical preview locally. Never publish or grant access."""
import argparse
from hashlib import sha256
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile, ZipInfo

from audit import ROOT, gate

TECHNICAL_REVIEW = Path(__file__).with_name("preview-review.csv")
FILES = ("README.md", "TECHNICAL.md", "check_trials.py")


def package(source, destination, *, review_only=False):
    if source.is_symlink() or {p.name for p in source.iterdir()} != set(FILES):
        raise ValueError("unexpected preview directory contents")
    with TemporaryDirectory() as tmp:
        stage = Path(tmp)
        for name in FILES:
            path = source / name
            if path.is_symlink() or not path.is_file():
                raise ValueError(f"unsafe input {name}")
            (stage / name).write_bytes(path.read_bytes())
        # Technical inspection applies even to private copies. Owner approval is separate.
        gate(stage, TECHNICAL_REVIEW)
        if not review_only:
            gate(stage)
        archive = stage / "preview.zip"
        with ZipFile(archive, "x") as out:
            for name in FILES:
                out.writestr(ZipInfo(name), (stage / name).read_bytes())
        with ZipFile(archive) as check:
            if check.namelist() != list(FILES) or any(
                    check.read(name) != (stage / name).read_bytes() for name in FILES):
                raise ValueError("archive verification failed")
        data = archive.read_bytes()
        with destination.open("xb") as out:
            out.write(data)
        return sha256(data).hexdigest()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path, help="existing output directory")
    parser.add_argument("--review-only", action="store_true",
                        help="make a private candidate without release approval")
    args = parser.parse_args()
    name = "ACRGU-PRIVATE-REVIEW.zip" if args.review_only else "ACRGU-preview.zip"
    try:
        digest = package(ROOT / "docs/preview", args.directory / name, review_only=args.review_only)
    except (OSError, ValueError) as error:
        raise SystemExit(f"BLOCKED: {error}")
    print(digest, name)
