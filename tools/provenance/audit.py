"""Private tree inventory and fail-closed staging gate. No network or disc reads."""
from pathlib import Path
from collections import Counter
from hashlib import sha256
import argparse,csv,re,subprocess

ROOT=Path(__file__).resolve().parents[2]
REVIEW=ROOT/'tools/provenance/reviews.csv'
MARK=re.compile(rb'0x800[0-9a-f]{5}|fromsoftware|decompil|reverse.engineer',re.I)
def digest(p):return sha256(p.read_bytes()).hexdigest()

def classify(path,p):
    for folder,terms in [('reference/ac1recomp/','PolyForm Noncommercial 1.0.0 with exclusions'),
                         ('reference/ac1_re/','MIT notice, individual scope pending'),
                         ('src/third_party/cgltf/','MIT'),('src/third_party/jsmn/','MIT')]:
        if path.startswith(folder):
            return 'unverified',folder+'LICENSE',terms
    if path.startswith('generated/'):
        return 'unverified','generated directory','compare to generator and review similarity'
    if path in ('tools/foundry/build.py','tools/foundry/check.py','tools/foundry/viewer.html'):
        # Migrated and shallow checkouts can lack the historical object.
        blob=subprocess.run(['git','cat-file','blob','780fc31:'+path],cwd=ROOT,
                            stdout=subprocess.PIPE,stderr=subprocess.PIPE)
        if blob.returncode:
            return 'unverified','780fc31 unavailable','restore historical blob and verify authorship'
        if sha256(blob.stdout).hexdigest()!=digest(p):
            return 'unverified','780fc31 mismatch','review changes against historical blob'
        return 'original','780fc31','procedural study, similarity review pending'
    if path.startswith('validation/') or path.endswith(('.acrsave','.g4save')):
        return 'unverified','historical evidence','exclude from runtime'
    if path.startswith('tools/acr_import/'):
        return 'unverified','disc adapter','isolate from runtime'
    if p.suffix in ('.c','.h','.cpp','.py') and MARK.search(p.read_bytes()):
        return 'unverified','source marker','inspect implementation lineage'
    return 'unverified','no file clearance','trace authorship and terms'

def inventory(art,out):
    tracked=subprocess.check_output(['git','ls-files','-z'],cwd=ROOT).decode().split('\0')[:-1]
    files=[(name,ROOT/name) for name in tracked]
    files.extend(('generated/'+p.name,p) for p in sorted(art.iterdir()) if p.is_file())
    counts=Counter()
    with out.open('w',newline='') as f:
        w=csv.writer(f)
        w.writerow(['path','sha256','classification','evidence','review','public_release'])
        for name,p in files:
            category,source,note=classify(name,p)
            counts[source]+=1
            w.writerow([name,digest(p),category,source,note,'blocked'])
    print(len(files),'files inventoried',dict(counts))

def gate(stage,review=REVIEW):
    if not stage.is_dir() or stage.is_symlink():raise ValueError('invalid stage')
    with review.open() as f:rows=list(csv.DictReader(f))
    approved={}
    for row in rows:
        name=row['path']
        if name in approved or row['classification'] not in ('original','licensed') or not row['evidence'].strip():
            raise ValueError('invalid review '+name)
        approved[name]=row['sha256']
    seen=set()
    for p in stage.rglob('*'):
        name=p.relative_to(stage).as_posix()
        if p.is_symlink():raise ValueError('symlink '+name)
        if p.is_dir():continue
        if not p.is_file() or p.suffix.lower() in {'.bin','.cue','.iso','.chd','.7z','.acrsave','.g4save'}:
            raise ValueError('restricted input '+name)
        if name not in approved or approved[name]!=digest(p):raise ValueError('uncleared or changed '+name)
        seen.add(name)
    if not seen or seen!=set(approved):raise ValueError('empty or incomplete stage')
    print(len(seen),'reviewed files matched')

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--stage',type=Path)
    parser.add_argument('--inventory',nargs=2,type=Path)
    args=parser.parse_args()
    if args.stage:
        try:gate(args.stage)
        except ValueError as e:raise SystemExit('BLOCKED: '+str(e))
    elif args.inventory:inventory(*args.inventory)
    else:parser.error('choose --inventory ART CSV or --stage DIRECTORY')
