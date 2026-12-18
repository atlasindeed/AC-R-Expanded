#!/usr/bin/env python3
"""Read-only AC1 mission evidence exporter. Not a PP/MoA decoder or VM executor."""
import argparse
import collections
import hashlib
import json
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / 'reference/ac1_re/tools/mission'))
import mission_parse as mp
import mission_script as ms


def audit(data):
    chunks = []
    for i, off, n, stop in mp.walk_chunks(data):
        if stop:
            if n != 0:
                raise ValueError(f'truncated chunk {i}')
            break
        chunks.append({'index': i, 'offset': off+4, 'size': n})
    if len(chunks) < 13:
        raise ValueError('AC1 stream requires chunks 0 through 12')
    if chunks[12]['size'] != 256 * 40:
        raise ValueError('unexpected AC1 spawn table size')
    blob = ms.get_script_blob(data)
    if not blob or len(blob) < 2 or len(blob) % 2:
        raise ValueError('invalid actor-thread blob')
    first, = struct.unpack_from('<H', blob)
    if first < 2 or first % 2 or first > len(blob):
        raise ValueError('invalid set-offset table')
    # Validate bounds before using upstream's editable round-trip decoder.
    for offset in struct.unpack_from('<' + 'H'*(first//2), blob):
        if offset == 0:
            continue  # documented sentinel slot
        if offset < first or offset % 2 or offset+6 > len(blob):
            raise ValueError('invalid script set offset')
        count, = struct.unpack_from('<H', blob, offset+2)
        end = offset+6+2*count
        if end > len(blob):
            raise ValueError('truncated thread table')
        for thread in struct.unpack_from('<'+'H'*count, blob, offset+6):
            if thread < first or thread % 2 or thread+4 > len(blob):
                raise ValueError('invalid thread offset')
            pc = thread+2
            for _ in range(4096):
                if pc+2 > len(blob):
                    raise ValueError('unterminated thread')
                op, = struct.unpack_from('<H', blob, pc)
                if op == 15 and pc+4 > len(blob):
                    raise ValueError('truncated variable opcode')
                length = ms.op_total_len(blob, pc)
                if length < 2 or pc+length > len(blob):
                    raise ValueError('truncated opcode')
                pc += length
                if op == 0xffff:
                    break
            else:
                raise ValueError('thread instruction limit exceeded')
    model = ms.parse(blob)
    if ms.assemble(model) != blob:
        raise ValueError('actor-thread byte round-trip mismatch')
    sets = []
    counts = collections.Counter()
    unresolved = set()
    for s in model.sets:
        threads = []
        for t in s.threads:
            ops = []
            for o in t.ops:
                name = o.name
                # Upstream parser predates the low-opcode tail-mask correction.
                if o.is_noop and o.opcode < 0x20:
                    name = 'tail_mask_unresolved'
                    unresolved.add(f'0x{o.opcode:04X}')
                elif o.is_noop:
                    unresolved.add(f'0x{o.opcode:04X}')
                counts[name] += 1
                ops.append({'offset': o.offset, 'opcode': f'0x{o.opcode:04X}',
                            'name': name, 'operands': o.operands, 'raw': o.raw.hex()})
            threads.append({'offset': t.offset, 'header': t.hdr, 'ops': ops})
        sets.append({'offset': s.offset, 'flags': s.flags, 'extra': s.extra, 'threads': threads})
    placements = []
    for slot, hw in mp.spawn_records(data):
        if not mp.empty_record(hw):
            placements.append({'record_id': slot, 'xyz': list(hw[:3]),
                               'block_dispatch_type': hw[3], 'rotation': hw[5],
                               'resource_class': hw[7], 'hp': hw[11], 'raw_halfwords': list(hw)})
    return {'format': 'acr-ac1-mission-evidence/1', 'title': 'AC1',
            'sha256': hashlib.sha256(data).hexdigest(), 'chunks': chunks,
            'placements': placements, 'sets': sets, 'op_counts': dict(sorted(counts.items())),
            'unresolved_opcodes': sorted(unresolved), 'actor_thread_roundtrip': True,
            'objective_logic': 'separate even FDAT entry; not inferred from actor threads'}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('stream', type=Path, help='extracted AC1 odd FDAT entry (not PP/MoA)')
    p.add_argument('--output', type=Path)
    a = p.parse_args()
    try:
        result = json.dumps(audit(a.stream.read_bytes()), indent=2) + '\n'
    except (OSError, ValueError, struct.error, IndexError) as e:
        p.exit(1, f'audit failed: {e}\n')
    if a.output:
        a.output.write_text(result, encoding='utf-8')
    else:
        print(result, end='')


if __name__ == '__main__':
    main()
