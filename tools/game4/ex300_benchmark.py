#!/usr/bin/env python3
"""Run isolated native qualification-hall EX300 benchmarks. Python 3 stdlib only."""
import argparse
import csv
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys

# Garage slot order: core booster head arms blade hand backL backR generator FCS legs.
BUILDS = {
    'stock': ([0,0,5,1,0,1,0,40,0,0,3], 0),
    'mid': ([0,4,5,2,0,16,0,40,4,2,6], 0x188),
    'meta': ([2,7,5,7,0,25,255,255,5,4,12], 0xf88),
}
RESULT = re.compile(r'PROVING RESULT seed=(\d+) round=(\d+) policy=(\d+) result=(\d+) steps=(\d+) shots=(\d+) AP=(-?\d+)/(-?\d+)')
STATS = re.compile(r'PROVING SIDE (\d) hard_steps=(\d+) lock_steps=(\d+) stagger_steps=(\d+) quick=(\d+) switches=(\d+) min_energy=(-?\d+)/(\d+) AP=(-?\d+)/(\d+)')
FIT = re.compile(r'BENCHMARK FIT side=0 flags=0 removed=0 options=(\d+) weight=(\d+) surplus=(-?\d+) slots=(\d+)')
CONFIG = re.compile(r'BENCHMARK EX300 modern=(\d) options=(\d+) plus=(\d+) brain=(\d+) record=(\d+) player_skill=(\d+) swap=(\d)')
START = re.compile(r'BENCHMARK START side=(\d) x=(-?\d+) z=(-?\d+)')


def sha256(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest() if hasattr(hashlib, 'file_digest') else hashlib.sha256(f.read()).hexdigest()


def validate(text, mode, mask, swap, seed, check):
    if 'BENCHMARK SIM fixed weapon geometry; render-independent stepping' not in text:
        raise ValueError('Benchmark requires render-independent simulation (M85B or later)')
    config = CONFIG.findall(text)
    fit = FIT.findall(text)
    starts = START.findall(text)
    modern = int(mode == 'modern')
    expected = (modern, 4095, 9, 2 if modern else 1, 1, 100, int(swap))
    if len(config) != 1 or tuple(map(int, config[0])) != expected:
        raise ValueError('Missing or incorrect imported-opponent configuration')
    if len(fit) != 1 or int(fit[0][0]) != mask:
        raise ValueError('Missing or incorrect legal player fit')
    if not re.search(rf'PROVING GROUND map=11 fighters=2 units=0 modern=1/{modern} AP=\d+/\d+ opponent=EX300', text):
        raise ValueError('Incorrect arena or combatant configuration')
    if len(starts) != 2 or starts[0][0] != '0' or starts[1][0] != '1':
        raise ValueError('Missing spawn information')
    if check:
        if 'BENCHMARK CHECK OK' not in text or RESULT.search(text):
            raise ValueError('Preflight did not terminate correctly')
        return {'status':'preflight_passed','start0':','.join(starts[0][1:]),'start1':','.join(starts[1][1:])}
    matches = RESULT.findall(text)
    sides = STATS.findall(text)
    if len(matches) != 1 or len(sides) != 2:
        raise ValueError('Missing or duplicate settlement/side telemetry')
    got_seed, rnd, policy, result, steps, shots, p1, p2 = map(int, matches[0])
    if got_seed != seed or rnd != 1 or policy != 3 or result not in (1,2,3) or steps <= 0:
        raise ValueError('Invalid settlement')
    if [int(s[0]) for s in sides] != [0,1] or [int(s[8]) for s in sides] != [p1,p2]:
        raise ValueError('Inconsistent side telemetry')
    row = dict(status='completed', result={1:'win',2:'loss',3:'draw'}[result], steps=steps, shots=shots,
               player_ap=p1, ex300_ap=p2, margin=p1-p2)
    for prefix, side in zip(('player','ex300'), sides):
        for key, val in zip(('hard_steps','lock_steps','stagger_steps','quick','switches','min_energy','capacity','ap','max_ap'), map(int,side[1:])):
            row[f'{prefix}_{key}'] = val
    return row


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--exe',type=Path,required=True)
    p.add_argument('--import-dir',type=Path,required=True)
    p.add_argument('--out',type=Path,required=True,help='New output directory; never overwrite a prior run')
    p.add_argument('--seeds',nargs='+',type=int,default=[1,2,3])
    p.add_argument('--seconds',type=int,choices=(120,300),default=300)
    p.add_argument('--builds',nargs='+',choices=BUILDS,default=list(BUILDS))
    p.add_argument('--modes',nargs='+',choices=('legacy','modern'),default=['legacy','modern'])
    p.add_argument('--paired-starts',action='store_true',help='Repeat every seed with positions exchanged')
    policies=p.add_mutually_exclusive_group()
    policies.add_argument('--action-budget',action='store_true',help='Enable M90 combined action budget on benchmark pilot only')
    policies.add_argument('--missile-evasion',action='store_true',help='Enable M89 missile guidance prediction on benchmark pilot only')
    policies.add_argument('--ordinary-evasion',action='store_true',help='Enable M88 ordinary movement prediction on benchmark pilot only')
    policies.add_argument('--precise-threats',action='store_true',help='Enable M87 direct-fire threat discrimination on benchmark pilot only')
    policies.add_argument('--energy-policy',action='store_true',help='Enable M86 energy budgeting on the benchmark pilot only')
    p.add_argument('--preflight',action='store_true',help='Verify initialization only; one seed per build/mode/start combination')
    p.add_argument('--offscreen',action='store_true',help='Use SDL offscreen video and dummy audio (tested on Linux)')
    p.add_argument('--timeout',type=int,default=180,help='Wall time per match in seconds')
    a = p.parse_args()
    if len(set(a.seeds)) != len(a.seeds) or any(not 0 < s <= 0xffffffff for s in a.seeds) or a.timeout < 1:
        p.error('Unique nonzero uint32 seeds and positive timeout required')
    exe, assets, out = a.exe.resolve(), a.import_dir.resolve(), a.out.resolve()
    record = assets/'arena/08-master/17.toml'
    if not exe.is_file() or not record.is_file():
        p.error('Executable or EX300 import record missing')
    out.mkdir(parents=True,exist_ok=False)
    env = {k:v for k,v in os.environ.items() if not k.upper().startswith('ACR_')}
    if a.offscreen:
        env.update(SDL_VIDEODRIVER='offscreen',SDL_AUDIODRIVER='dummy')
    manifest = dict(exe_sha256=sha256(exe), record_sha256=sha256(record),
                    seconds=a.seconds, seeds=a.seeds, energy_policy=a.energy_policy, precise_threats=a.precise_threats, ordinary_evasion=a.ordinary_evasion, missile_evasion=a.missile_evasion, action_budget=a.action_budget, paired_starts=a.paired_starts,
                    builds={k:BUILDS[k] for k in a.builds}, modes=a.modes, preflight=a.preflight,
                    player_skill=100, modern_ex300_skill=100, player_human_plus=0,
                    environment='qualification hall 11', simulation='fixed model-derived weapon geometry; render-independent stepping',
                    comparison='legacy reconstructed brain vs modern utility brain; shared battle mechanics')
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    rows = []
    for build in a.builds:
        parts, mask = BUILDS[build]
        for mode in a.modes:
            for seed in (a.seeds[:1] if a.preflight else a.seeds):
                for swap in ([False,True] if a.paired_starts else [False]):
                    name = f'{build}-{mode}-{seed}-{"B" if swap else "A"}'
                    case = out/name
                    case.mkdir()
                    env['ACR_PREF_DIR'] = str(case/'scratch')
                    (case/'scratch').mkdir()
                    cmd = [str(exe),str(assets),'--proving-run','--ex300',mode,
                           '--player-build',','.join(map(str,parts)),'--benchmark-options',str(mask),
                           '--proving-seed',str(seed),'--proving-seconds',str(a.seconds),
                           '--proving-policy','both','--proving-trades','both','--proving-operations','both']
                    if a.energy_policy: cmd.append('--benchmark-energy')
                    if a.action_budget: cmd.append('--benchmark-action-budget')
                    if a.missile_evasion: cmd.append('--benchmark-missile-evasion')
                    if a.ordinary_evasion: cmd.append('--benchmark-ordinary-evasion')
                    if a.precise_threats: cmd.append('--benchmark-precise-threats')
                    if swap: cmd.append('--benchmark-swap-starts')
                    if a.preflight: cmd.append('--benchmark-check')
                    (case/'command.json').write_text(json.dumps(cmd,indent=2)+'\n')
                    row = dict(build=build,mode=mode,seed=seed,swap=swap,seconds=a.seconds,log=f'{name}/match.log')
                    with (case/'match.log').open('wb') as log:
                        try:
                            ret = subprocess.run(cmd,env=env,stdout=log,stderr=subprocess.STDOUT,timeout=a.timeout,check=False)
                            row['exit_code'] = ret.returncode
                        except subprocess.TimeoutExpired:
                            row['status']='timeout'
                        except OSError as e:
                            row.update(status='launch_failed',error=str(e))
                    if 'status' not in row:
                        if row['exit_code']:
                            row['status']='nonzero_exit'
                        else:
                            try:
                                text = (case/'match.log').read_text(errors='replace')
                                policy_expected = 5 if a.action_budget else 4 if a.missile_evasion else 3 if a.ordinary_evasion else 2 if a.precise_threats else 1 if a.energy_policy else 0
                                if f'BENCHMARK ENERGY {policy_expected}' not in text:
                                    raise ValueError('Missing energy policy confirmation')
                                row.update(validate(text,mode,mask,swap,seed,a.preflight))
                                energy_rows = re.findall(r'PROVING ENERGY side=(\d) policy=(\d) fire_suppressed=(\d+) boost_suppressed=(\d+) recharge_steps=(\d+)', text)
                                if not a.preflight and [(x[0], x[1]) for x in energy_rows] != [('0',str(policy_expected)),('1','0')]:
                                    raise ValueError('Energy policy must be enabled only on the benchmark pilot')
                                for side, accepted in re.findall(r'PROVING ORDINARY side=(\d) accepted=(\d+)', text):
                                    row[('player' if side=='0' else 'ex300')+'_ordinary_evasions']=int(accepted)
                                for side, policy, fire, boost, recharge in energy_rows:
                                    prefix = 'player' if side == '0' else 'ex300'
                                    for key, val in zip(('energy_policy','fire_suppressed','boost_suppressed','recharge_steps'), (policy,fire,boost,recharge)):
                                        row[f'{prefix}_{key}'] = int(val)
                            except ValueError as e:
                                row.update(status='invalid_log',error=str(e))
                    rows.append(row)
                    (out/'results.json').write_text(json.dumps(rows,indent=2)+'\n')
                    print(name,row['status'],row.get('result',''),flush=True)
    fields=list(dict.fromkeys(key for row in rows for key in row))
    with (out/'results.csv').open('w',newline='') as f:
        writer=csv.DictWriter(f,fieldnames=fields)
        writer.writeheader();writer.writerows(rows)
    valid='preflight_passed' if a.preflight else 'completed'
    print(f'{sum(r["status"]==valid for r in rows)}/{len(rows)} valid cases')
    return int(any(r['status']!=valid for r in rows))


if __name__ == '__main__':
    sys.exit(main())
