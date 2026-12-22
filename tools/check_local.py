"""Run the disc-free regression checks from any working directory."""
import argparse
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path, default=ROOT / "build-local-checks",
                        help="dedicated headless build directory")
    args = parser.parse_args()
    build = str(args.build_dir.resolve())
    commands = [
        [sys.executable, "-B", "docs/preview/check_trials.py", "validation/m91l"],
        [sys.executable, "-B", "tools/provenance/test_preview.py"],
        ["cmake", "-S", ".", "-B", build, "-DCMAKE_BUILD_TYPE=Release",
         "-DACR_BUILD_GAME=OFF", "-DACR_MOA_TEST_IMPORT="],
        ["cmake", "--build", build, "--config", "Release", "--parallel"],
        ["ctest", "--test-dir", build, "-C", "Release", "--output-on-failure"],
    ]
    for command in commands:
        result = subprocess.run(command, cwd=ROOT)
        if result.returncode:
            return result.returncode
    return 0


if __name__ == "__main__":
    sys.exit(main())
