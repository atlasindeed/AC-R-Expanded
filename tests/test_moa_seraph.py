"""Synthetic checks for the optional US Disc 1 reference scan."""
from pathlib import Path
import struct
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools/research"))
from audit_moa_seraph import references, selectors


class SeraphAudit(unittest.TestCase):
    def test_references(self):
        runner = 0x80093844
        index = runner >> 2 & 0x3ffffff
        data = struct.pack("<6I", runner, 2 << 26 | index, 3 << 26 | index,
                           0x1000fffc, 0x10000000, 0)
        self.assertEqual(list(references(data, runner)), [
            (runner, "pointer", runner), (runner+4, "j", runner),
            (runner+8, "jal", runner), (runner+12, "branch", runner)])
        self.assertEqual(list(references(data[4:12], 0x90000000)), [])
        with self.assertRaises(ValueError):
            list(references(b"abc", runner))

    def test_selector_changes_are_visible(self):
        base = 0x800A6C58
        data = bytearray(0x800A6DDC - base)
        for pc in (0x800A6C78, 0x800A6DD4):
            struct.pack_into("<I", data, pc-base, 3 << 26 | (0x80093844 >> 2 & 0x3ffffff))
        for offset, arg in zip((0, 20, 28, len(data)-4), (512, 513, 514, 2052)):
            struct.pack_into("<I", data, offset, 0x24040000 | arg)
        self.assertEqual([arg & 255 for _, arg in selectors(data, base)], [0, 1, 2, 4])
        data[3] = 0
        with self.assertRaisesRegex(ValueError, "instruction"):
            list(selectors(data, base))
        with self.assertRaisesRegex(ValueError, "truncated"):
            list(selectors(data[:-4], base))
        with self.assertRaisesRegex(ValueError, "calls"):
            list(selectors(bytes(len(data)), base))


if __name__ == "__main__":
    unittest.main()
