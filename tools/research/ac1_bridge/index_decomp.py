#!/usr/bin/env python3
"""Index original AC1 decompilation evidence by overlay, not address alone."""
import argparse
import collections
import hashlib
import json
from pathlib import Path
import re

SYMBOLS = {
    'func_8004C318': 'commit mission result/progress',
    'func_8008A0B0': 'primary objective command',
    'func_8008A80C': 'objective step / intro progression',
    'func_8008C2FC': 'actor-thread set activation',
    'func_80078CFC': 'spawn template',
    'func_80078D78': 'despawn template',
    'func_800529F0': 'sound cue',
    'func_800835E8': 'damage routing',
    'func_8007A334': 'segment hitscan',
    'func_80073714': 'target acquisition',
}
# Original project uses brace-at-end-of-line C definitions and address symbols.
DEF = re.compile(r'^\s*(?:[\w*]+\s+)+(?P<name>func_[0-9A-Fa-f]{8})\s*\([^;]*\)\s*\{')
CALL = re.compile(r'\b(func_[0-9A-Fa-f]{8})\s*\(')


def index(root):
    path = root / 'progress/report.json'
    raw = path.read_bytes()
    report = json.loads(raw)
    units = []
    totals = collections.Counter()
    for unit in report['units']:
        meta = unit.get('metadata', {})
        if 'missions' not in meta.get('progress_categories', []):
            continue
        source = meta['source_path']
        funcs = {f['name']: f for f in unit['functions']}
        matches = {n for n, f in funcs.items() if f.get('fuzzy_match_percent') == 100}
        callers = []
        owner = None
        for line, text in enumerate((root / source).read_text(encoding='utf-8').splitlines(), 1):
            m = DEF.match(text)
            if m:
                owner = m['name']
                continue
            if text.startswith('}') or 'INCLUDE_ASM' in text:
                owner = None
            if owner not in matches:
                continue
            for sym in CALL.findall(text):
                if sym not in SYMBOLS:
                    continue
                callers.append({'line': line, 'caller': owner, 'callee': sym})
                totals[sym] += 1
        measures = unit['measures']
        units.append({'overlay': unit['name'].split('/')[0], 'source': source,
                      'function_count': measures['total_functions'],
                      'matched_count': measures['matched_functions'],
                      'indexed_match_count': len(matches), 'calls': callers})
    return {'format': 'acr-ac1-decomp-index/1', 'report_sha256': hashlib.sha256(raw).hexdigest(),
            'source_revision': 'user-supplied snapshot; see references manifest',
            'symbols': SYMBOLS, 'units': units, 'matched_caller_hits': dict(totals),
            'limitation': 'textual calls inside report-matched C definitions only; indirect calls, unmatched functions and macros may be omitted. Addresses are overlay-local.'}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('root', type=Path)
    p.add_argument('--output', type=Path)
    a = p.parse_args()
    result = json.dumps(index(a.root), indent=2) + '\n'
    if a.output:
        a.output.write_text(result, encoding='utf-8')
    else:
        print(result, end='')


if __name__ == '__main__':
    main()
