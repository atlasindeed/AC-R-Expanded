#!/usr/bin/env python3
"""Capture a paused, local MoA recomp reference snapshot without modifying guest state.

Protocol is independently implemented from the supplied AC1Recomp server's
frame/read_ram/overlay_loader_status commands. Addresses are from our own
US MoA Disc 1 research map. Operator must verify mission/overlay before using
--mission-slot. No debugger writes, stepping, pause, or input injection.
"""
import argparse
import json
from pathlib import Path
import socket
import sys

# (address, byte count, source confidence)
RESIDENT = {
    'mode': (0x8003EA2A, 1, 'tested'),
    'credits': (0x8003EA74, 4, 'tested'),
    'garage_parts': (0x80036FB0, 12, 'tested'),
    'mission_results': (0x8003EC48, 16, 'code'),
    'mission_progress': (0x8004AC50, 44, 'code'),
}
MISSION = {
    'player_xyz': (0x801E7250, 6, 'code: moa-m18 player object +8'),
    'player_ap': (0x801E73B0, 2, 'cheat-map: verify live'),
    'placements': (0x801E6748, 64 * 44, 'code'),
    'sections': (0x801CFAB0, 512 * 64, 'code'),
}
MAX_RESPONSE = 1 << 20


class Client:
    def __init__(self, sock):
        self.sock = sock
        self.reader = sock.makefile('rb')
        self.next_id = 0

    def close(self):
        self.reader.close()

    def request(self, cmd, **fields):
        if cmd not in ('frame', 'read_ram', 'overlay_loader_status'):
            raise ValueError('read-only command set')
        self.next_id += 1
        req = {'id': self.next_id, 'cmd': cmd, **fields}
        self.sock.sendall((json.dumps(req) + '\n').encode())
        line = self.reader.readline(MAX_RESPONSE + 1)
        if not line or len(line) > MAX_RESPONSE:
            raise ValueError('missing or oversized server response')
        resp = json.loads(line)
        if resp.get('id') != self.next_id or resp.get('ok') is not True:
            raise ValueError(f'unsuccessful {cmd} response')
        return resp


def capture(client, mission_slot=None):
    if mission_slot is not None and not 0 <= mission_slot < 20:
        raise ValueError('invalid MoA campaign slot')
    status = client.request('overlay_loader_status')
    game_id = str(status.get('game_id', '')).upper().replace('-', '').replace('_', '').replace('.', '')
    # The title ID alone cannot distinguish a mounted Disc 1 from Disc 2.
    if game_id != 'SLUS01030':
        raise ValueError('server does not identify the supported MoA US Disc 1 title')
    start = client.request('frame')['frame']
    fields = dict(RESIDENT)
    if mission_slot is not None:
        fields.update(MISSION)
    data = {}
    for name, (address, length, confidence) in fields.items():
        addr = f'0x{address:08X}'
        reply = client.request('read_ram', addr=addr, len=length)
        raw = bytes.fromhex(reply['hex'])
        if len(raw) != length or reply.get('len') != length or int(reply['addr'], 16) != address:
            raise ValueError(f'invalid {name} read')
        data[name] = {'address': addr, 'hex': raw.hex(), 'confidence': confidence}
    end = client.request('frame')['frame']
    if start != end:
        raise ValueError('frame advanced during snapshot; pause the reference first')
    # Keep unknown fields raw; do not invent semantics or normalize guest units.
    result = {'format': 'acr-moa-reference-snapshot/1', 'title_id': status['game_id'],
              'frame': start, 'mission_slot_operator_asserted': mission_slot,
              'disc_and_overlay_operator_asserted': mission_slot is not None,
              'fields': data,
              'note': 'Frame-stable snapshot, not atomic RAM proof. Disc and mission overlay selection must be verified by operator.'}
    if mission_slot is not None:
        raw = bytes.fromhex(data['placements']['hex'])
        result['placement_state_bytes'] = [raw[i*44] for i in range(64)]
    return result


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--port', type=int, default=4370)
    p.add_argument('--mission-slot', type=int, help='assert original US Disc 1 mission module is loaded; otherwise resident-only')
    p.add_argument('--output', type=Path, required=True)
    a = p.parse_args()
    try:
        with socket.create_connection(('127.0.0.1', a.port), timeout=10) as sock:
            client = Client(sock)
            try:
                out = capture(client, a.mission_slot)
            finally:
                client.close()
        a.output.write_text(json.dumps(out, indent=2) + '\n', encoding='utf-8')
    except (OSError, ValueError, KeyError, TypeError) as e:
        p.exit(1, f'capture failed: {e}\n')


if __name__ == '__main__':
    main()
