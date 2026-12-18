import struct
import unittest
from audit_stream import audit


def fixture(ops):
    # Offset table, set header, thread offset, thread header, instructions.
    blob = struct.pack('<6H', 2, 0, 1, 0, 10, 0) + ops
    empty = [0] * 20
    empty[3] = -1
    rows = [empty[:] for _ in range(256)]
    rows[255][3] = 2  # resource class zero is still an occupied record
    rows[255][11] = 3600
    spawn = b''.join(struct.pack('<20h', *r) for r in rows)
    chunks = [b'\x01\x00'] * 13
    chunks[4] = blob
    chunks[12] = spawn
    return b''.join(struct.pack('<I', len(c)) + c for c in chunks) + bytes(4)


class AuditTests(unittest.TestCase):
    def test_roundtrip_and_record_255(self):
        out = audit(fixture(struct.pack('<5H', 0x1003, 255, 0x100a, 0x100, 0xffff)))
        self.assertTrue(out['actor_thread_roundtrip'])
        self.assertEqual([p['record_id'] for p in out['placements']], [255])
        self.assertEqual(out['placements'][0]['hp'], 3600)
        self.assertEqual(out['op_counts']['set_result'], 1)

    def test_tail_mask_not_mislabeled_noop(self):
        out = audit(fixture(struct.pack('<4H', 0x13, 0xfff0, 1, 0xffff)))
        self.assertEqual(out['unresolved_opcodes'], ['0x0013'])
        self.assertEqual(out['op_counts']['tail_mask_unresolved'], 1)

    def test_missing_end(self):
        with self.assertRaises(ValueError):
            audit(fixture(struct.pack('<2H', 0x1003, 2)))

    def test_truncated_variable_opcode(self):
        with self.assertRaises(ValueError):
            audit(fixture(struct.pack('<3H', 15, 10, 0xffff)))

    def test_truncated_spawn_table(self):
        with self.assertRaises(ValueError):
            audit(fixture(struct.pack('<H', 0xffff))[:-50])


if __name__ == '__main__':
    unittest.main()
