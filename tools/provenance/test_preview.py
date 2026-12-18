"""Exercise the public-facing notes and checker without any game data."""
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest import TestCase, main
from zipfile import ZipFile

from preview import FILES, ROOT, package


class PreviewTest(TestCase):
    def test_candidate(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            src = root / "source"
            src.mkdir()
            for name in FILES:
                (src / name).write_bytes((ROOT / "docs/preview" / name).read_bytes())
            first, second = root / "one.zip", root / "two.zip"
            with self.assertRaises(ValueError):
                package(src, first)
            self.assertFalse(first.exists())
            self.assertEqual(package(src, first, review_only=True),
                             package(src, second, review_only=True))
            with ZipFile(first) as archive:
                self.assertEqual(archive.namelist(), list(FILES))
                for name in FILES:
                    self.assertEqual(archive.read(name), (src / name).read_bytes())
            with self.assertRaises(FileExistsError):
                package(src, first, review_only=True)
            target = src / "README.md"
            original = target.read_bytes()
            target.write_bytes(original + b"changed")
            with self.assertRaisesRegex(ValueError, "changed"):
                package(src, root / "edited.zip", review_only=True)
            self.assertFalse((root / "edited.zip").exists())
            target.write_bytes(original)
            (src / "unexpected").write_bytes(b"extra")
            with self.assertRaises(ValueError):
                package(src, root / "extra.zip", review_only=True)


if __name__ == "__main__":
    main()
