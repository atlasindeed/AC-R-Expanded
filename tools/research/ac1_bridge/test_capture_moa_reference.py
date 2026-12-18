import unittest
from capture_moa_reference import capture, RESIDENT, MISSION


class FakeClient:
    def __init__(self, game_id='SLUS-01030', moving=False, short=False):
        self.game_id = game_id
        self.moving = moving
        self.short = short
        self.frames = 0
        self.commands = []

    def request(self, cmd, **fields):
        self.commands.append(cmd)
        if cmd == 'overlay_loader_status':
            return {'game_id': self.game_id}
        if cmd == 'frame':
            self.frames += 1
            return {'frame': 22 + (self.frames if self.moving else 0)}
        if cmd == 'read_ram':
            n = fields['len']
            return {'addr': fields['addr'], 'len': n, 'hex': bytes(n-int(self.short)).hex()}
        raise AssertionError('non-read command')


class ReferenceCaptureTests(unittest.TestCase):
    def test_resident_only(self):
        client = FakeClient()
        result = capture(client)
        self.assertEqual(set(result['fields']), set(RESIDENT))
        self.assertNotIn('placement_state_bytes', result)
        self.assertEqual(result['frame'], 22)

    def test_mission(self):
        client = FakeClient()
        result = capture(client, 18)
        self.assertEqual(set(result['fields']), set(RESIDENT) | set(MISSION))
        self.assertEqual(len(result['placement_state_bytes']), 64)
        self.assertEqual(result['mission_slot_operator_asserted'], 18)
        self.assertEqual(set(client.commands), {'overlay_loader_status', 'frame', 'read_ram'})

    def test_frame_moved(self):
        with self.assertRaises(ValueError):
            capture(FakeClient(moving=True))

    def test_wrong_title(self):
        client = FakeClient(game_id='SCUS-94182')
        with self.assertRaises(ValueError):
            capture(client)
        self.assertEqual(client.commands, ['overlay_loader_status'])

    def test_short_read(self):
        with self.assertRaises(ValueError):
            capture(FakeClient(short=True))

    def test_bad_slot(self):
        with self.assertRaises(ValueError):
            capture(FakeClient(), 20)


if __name__ == '__main__':
    unittest.main()
