#!/usr/bin/env python3
"""Check an import's original audio cues against its XA sectors (no audio exported)."""
import argparse
from collections import Counter, defaultdict
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('import_dir', type=Path)
    args = parser.parse_args()
    cues = [tuple(map(int, line.split())) for line in
            (args.import_dir / 'missions/radio-audio-moa.txt').read_text().splitlines()
            if line.strip() and not line.startswith('#')]
    voices = {voice for _, voice, _ in cues if voice >= 0}
    songs = {song for _, _, song in cues if 0 <= song < 64}
    sectors, ends, rates = Counter(), Counter(), defaultdict(set)
    for path in sorted((args.import_dir / 'disc/GG/BGM').glob('*.raw2352')):
        name = path.name.split('.')[0]
        if name.startswith('TALK'):
            base = 64 + int(name[-2:]) * 16
        elif name.startswith('CPU'):
            base = 176 + int(name[-2]) * 64 + int(name[-1]) * 16
        elif name.startswith('BGM'):
            base = int(name[-2:]) * 16
        else:
            continue
        with path.open('rb') as f:
            while sector := f.read(2352):
                if len(sector) != 2352:
                    raise ValueError(f'Truncated sector: {path}')
                if not sector[18] & 4:
                    continue
                channel = base + sector[17]
                sectors[channel] += 1
                ends[channel] += bool(sector[18] & 128)
                rates[channel].add(sector[19])
    missing = sorted((voices | songs) - sectors.keys())
    bad = sorted(v for v in voices if ends[v] != 1 or len(rates[v]) != 1 or any(c & 0x30 for c in rates[v]))
    print('Message records:', len(cues))
    print('Voice cues:', sum(v >= 0 for _, v, _ in cues), 'unique:', len(voices))
    print('BGM cues:', sum(m >= 0 for _, _, m in cues), 'unique:', sorted(songs))
    print('Missing XA channels:', missing)
    print('Voice channels with invalid EOF or coding:', bad)
    return bool(missing or bad)


if __name__ == '__main__':
    raise SystemExit(main())
