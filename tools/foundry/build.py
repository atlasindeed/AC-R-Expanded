"""Original static mesh studies. Standard library only, Z up, front -Y."""
from pathlib import Path
import csv, json, sys, hashlib

LIMITS=dict(head=18,core=11,arms=24,legs=40,booster=14,hand=26,blade=6,
            back=60,generator=15,fcs=16,option=13)
PALETTE=dict(shell='d5d6c6',slate='526474',joint='243141',copper='e56836',
             lamp='62f5e3',ink='101b28',rim='91a2ac',gold='ffbd53')
LINES=['Kite','Breakwater','Kiln']

def mesh(slot,i):
    vertices,faces=[],[]
    line=i%3
    n=i//3
    size=[.88,1,1.15][line]
    skin=['shell','slate','copper'][line]
    stripe=['copper','gold','shell'][line]
    def plate(x,y,z,w,d,h,color='slate',taper=1,lean=0,shift=0,cut=.19):
        # Two octagonal rings with separately offset crowns.
        base=len(vertices)
        a,b=w/2,d/2
        c=min(w,d)*cut
        ring=[(-a+c,-b),(a-c,-b),(a,-b+c),(a,b-c),(a-c,b),(-a+c,b),(-a,b-c),(-a,-b+c)]
        for k in (0,1):
            r=taper if k else 1
            for u,v in ring:
                vertices.append(tuple(round(q,5) for q in (x+u*r+k*shift,y+v*r+k*lean,z+(k-.5)*h)))
        def face(*indices):
            faces.append((color,[base+j for j in indices]))
        face(*reversed(range(8)))
        face(*range(8,16))
        for j in range(8):
            k=(j+1)%8
            face(j,k,k+8,j+8)
    P=plate
    sides=(-1,1)
    if slot=='head':
        role=['split visor','rangefinder','armored brow'][line]
        w=.77*size+.045*n
        P(0,0,5.24,.48,.48,.35,'joint')
        P(0,0,5.54,w,.81,.53,skin,.74,.13)
        P(0,-.40,5.51,w*.82,.24,.22,'ink',.91,.015)
        P(0,-.526,5.53,w*(.64 if line!=1 else .23),.04,.068,'lamp')
        P(0,-.19,5.72,w*.86,.84,.14,skin,.78,.08)
        for s in sides:
            P(s*w*.48,.055,5.50,.155,.62,.34,'slate',.84,.095)
            if (n+line)%2 or s==1:
                P(s*w*.48,.18,5.77,.086,.15,.38+.1*n,stripe,.47,.13,s*.055)
        if n%3==1:
            P(0,.08,5.89,.23,.64,.23,stripe,.5,.23)
        if n%3==2:
            for s in sides:P(.38*s,-.26,5.43,.18,.59,.43,skin,.68,.11,s*.11)
        if n>=3:P(0,.42,5.64,.66,.37,.43,'slate',.7,.15)
        if line==0:P(0,-.54,5.53,.065,.07,.18,'joint')
        if line==2:P(0,-.42,5.34,.38,.25,.22,'rim',1.25,-.045)
    elif slot=='core':
        role=['interceptor','relay','bulwark'][line]
        P(0,0,3.83,1.16,1,.96,'joint',1.2)
        P(0,.02,4.56,1.61,1.28,1.02,skin,1.27,.14)
        P(0,-.59,4.49,.71,.55,.84,'slate',1.45,-.11)
        P(0,-1.05,4.68,.53,.25,.33,stripe,.76,.02)
        P(0,-1.18,4.72,.33,.032,.057,'lamp')
        for s in sides:
            P(.89*s,-.28,4.63,.65,.98,.65,skin,1.13,.18,.10*s)
            P(.83*s,-.79,4.63,.42,.12,.35,'ink')
            for k in range(3):
                P(.83*s,-.86,4.52+k*.109,.37,.06,.038,'rim')
            P(.72*s,-.34,3.96,.35,.66,.61+.06*n,stripe,.73,.06,-.13*s)
            P(1.27*s,0,4.62,.6,.64,.63,'joint')
            if line!=0:P(.88*s,.31,5.01,.38,.78,.21+.075*n,'slate',.8,.12)
            if n%2:P(.61*s,.25,5.22,.25,.75,.34,'rim',.73,.16,.12*s)
            if n>=2:P(.56*s,-.76,4.23,.24,.45,.54,skin,.78,-.13,.14*s)
            if line==2:P(.93*s,-.19,5.1,.32,.87,.51,'copper',.7,.27,.09*s)
        P(0,-.54,3.86,.6,.32,.25,'rim',1.23)
    elif slot=='arms':
        role='integrated pods' if i>=12 else ['swept','raised','heavy'][line]
        for s in sides:
            P(1.62*s,0,4.28,.56,.63,1.13,'joint',1,.11)
            P(1.65*s,0,4.81,.89*size,1.14,.64+.035*n,skin,1.18,.06,s*.18)
            P(1.72*s,-.12,5.16+.017*n,.72*size,1.1,.18,stripe,.8,.13,s*.12)
            P(1.7*s,-.589,4.84,.52,.07,.17,'ink')
            P(1.7*s,-.63,4.84,.34,.04,.055,'gold')
            P(1.69*s,-.04,3.76,.65,.73,.43,'rim')
            if line==1:P(1.99*s,.05,5.25,.19,.64,.62,skin,.66,.21,.11*s)
            if line==2:P(2.17*s,-.06,4.65,.33,.93,.92,skin,1.1,.09,-.1*s)
            if n%2:P(1.75*s,.38,4.24,.62,.61,.8,'slate',1.16,.15)
            if i<12:
                P(1.74*s,-.34,3.23,.55*size,.73,.96,skin,1.22,.27,-s*.04)
                P(1.74*s,-.51,2.69,.46,.53,.43,'joint')
                P(1.74*s,-.68,3.13,.22,.18,.55,'slate',1,.14)
            else:
                P(1.74*s,-.56,3.44,.78,1.68,.84,skin,.82)
                for j in range(line+1):
                    P(1.74*s+(j-line/2)*.22,-1.43,3.47,.2,.83,.29,'joint')
    elif slot=='legs':
        role='tracks' if i>=27 else 'quad' if i>=21 else 'reverse' if i>=14 else 'walker'
        P(0,0,3.34,1.43,1.04,.54,'joint',.88)
        P(0,-.45,3.24,.65,.56,.71,skin,1.25,.12)
        for s in sides:
            P(.68*s,-.09,3.24,.55,.92,.62,skin,.91,.12,-.08*s)
            if role=='tracks':
                P(.81*s,0,2.18,.68,1.13,2.17,'slate',.67,.2,-.23*s)
                P(1.09*s,0,.6,1.23,3.8,.98,'joint',.84,cut=.36)
                for j in range(9):P(1.09*s,(j-4)*.409,.53,1.31,.29,1.02,'ink',.95)
                P(1.09*s,0,1.27,1.29,3.59,.75,skin,.82,.25)
                P(1.09*s,-1.61,1.38,.79,.31,.2,stripe)
                P(1.09*s,.48,1.77,.88,1.37,.45+.04*n,'slate',.75)
                if line==1:P(1.59*s,.14,1.08,.39,2.49,.46,'gold',.62)
                if line==2:P(1.14*s,-1.49,1.46,1.04,1.24,.52,'slate',.8,.29)
                continue
            for q in (sides if role=='quad' else [0]):
                x=s*(1.36 if q else .68)
                y=1.32*q
                knee=y+(.52 if role=='reverse' else -.32)
                P(x,knee/2,2.58,.65*size,.74,1.23,'slate',1.1,-knee/2,(.62*s-x))
                P(x,knee,2.01,.72,.86,.54,'joint')
                P(x,knee-.39,2.07,.57,.37,.69,stripe,.87,.12)
                P(x,y,1.18,.84*size,.97,1.49,skin,.78,knee-y)
                P(x+s*.34*size,y,1.05,.26,.8,1+.027*n,'slate',.86,(knee-y)*.67)
                if role=='reverse':P(x,y+.53,1.48,.39,.58,.58,'joint',.96,.46)
                if line==2:P(x,y-.41,1.09,.58,.35,.83,'rim',1.13,.09)
                if n%2:P(x+s*.4,y+.1,1.32,.27,.66,.66,stripe,.7,.15)
                P(x,y,.53,.55,.65,.58,'joint')
                P(x,y-.24,.16,.93,1.68,.32,'ink',.94,.08)
                P(x,y-.31,.38,.89,1.49,.33,skin,.83,.21)
                P(x,y-.95,.27,.68,.23,.13,'rim')
    elif slot=='booster':
        role='vector pack'
        P(0,.91,4.34,1.28,.62,1.12,'joint')
        for s in sides:
            P(.51*s,1.2,4.54,.62*size,.72,1.21+.08*n,skin,.73,-.15)
            P(.51*s,1.27,3.88,.62,.7,.37,'rim',.68,-.06)
            P(.51*s,1.32,3.69,.43,.48,.07,'lamp')
    elif slot=='back':
        role='scanner' if 40<=i<48 else 'bridge' if i>=52 else ['cassette','rail','drum'][line]
        for s in (sides if i>=52 else [-1]):
            x=s*1.06
            P(x*.82,.84,4.98,.42,.47,1.39,'joint',.9,.18,.18*s)
            if role=='scanner':
                P(x,1,5.89,1.39*size,.27,.59,skin,.58,.075)
                P(x,.845,5.89,1.04,.06,.1,'lamp')
                P(x,1,6.26,.1,.1,.2+.025*n,'rim')
            else:
                P(x,1,5.55,.76*size,.91,.85+.022*n,skin,.89,.26)
                P(x,.59,5.57,.62,.23,.64,'ink')
                for j in range(1+n%4):
                    P(x,.44,5.33+.15*j,.46,.14,.078,stripe)
                if n%3==1:P(x,1.19,6.06,.65,.88,.53,'slate',.74,.22)
                if n%3==2:P(x,.97,5.5,.96,.56,.34,stripe,.87)
                if line==1:P(x,1.1,6.27,.36,.41,1+.035*n,'rim',.7,.23)
                if line==2:P(x+s*.4,1,5.65,.32,.8,.64,'slate',.91)
    elif slot in ('blade','hand'):
        left=slot=='blade'
        x=-2.05 if left else 1.74
        role='arc fin' if left else ['compact','long','twin'][line]
        P(x,-.54,2.87,.38,.83,.52,'joint')
        P(x,-1.02,2.8,.48*size,1.18,.55,skin,.81,.12)
        P(x,-1.32,3.08,.3,.55,.095,stripe)
        if left:P(-1.92,-.54,2.69,.47,.29,.29,'rim')
        if left:P(x,-1.47,2.18,.14,.55,1.26+.23*n,'lamp',1.4,.31)
        else:
            for j in (sides if line==2 else [0]):
                P(x+.15*j,-1.75-.05*n,2.78,.245,.67+.1*n+.64*(line==1),.29,'slate')
            P(x,-.94,2.43,.35,.5,.49,'rim',.86,-.1)
    else:
        role={'generator':'power stack','fcs':'sensor logic','option':'insert'}[slot]
        P(0,0,0,1.36,1,.58,'joint')
        P(0,0,.3,1.29,.91,.21,skin,.87)
        for k in range(2+n):P(-.48+.96*k/(1+n),0,.43,.09,.74,.125,'rim')
        for j in range(line+1):P(-.43+.19*j,-.5,0,.11,.07,.12,'lamp')
        if slot=='generator':P(0,0,-.42,1.1,.92,.38,'slate')
        if slot=='fcs':P(.43,-.44,.13,.29,.31,.3,'gold')
    return dict(role=role,line=LINES[line],v=vertices,f=faces)

def build(out):
    out.mkdir(parents=True,exist_ok=True)
    assets={}
    seen=set()
    with (out/'coverage.csv').open('w',newline='') as f:
        rows=csv.writer(f)
        rows.writerow(['slot','candidate_index','id','family','role','triangles','sha256','review'])
        for slot,count in LIMITS.items():
            for i in range(count):
                if slot=='hand' and not i or slot=='legs' and i in (15,25,29):continue
                key=f'{slot}-{i:02}'
                m=assets[key]=mesh(slot,i)
                lines=['mtllib enamel.mtl','o '+key]
                lines+=['v %g %g %g'%p for p in m['v']]
                shape=(slot,tuple(m['v']))
                if shape in seen:raise ValueError('duplicate '+key)
                seen.add(shape)
                material=None
                for color,ids in m['f']:
                    if color!=material:
                        lines.append('usemtl '+color)
                        material=color
                    lines.append('f '+' '.join(str(j+1) for j in ids))
                data=('\n'.join(lines)+'\n').encode()
                (out/(key+'.obj')).write_bytes(data)
                rows.writerow([slot,i,'study.'+key,m['line'],m['role'],sum(len(ids)-2 for _,ids in m['f']),
                               hashlib.sha256(data).hexdigest(),'candidate / needs review'])
    with (out/'enamel.mtl').open('w') as f:
        for name,rgb in PALETTE.items():
            print('newmtl',name,file=f)
            print('Kd',*(round(x/255,5) for x in bytes.fromhex(rgb)),file=f)
    viewer=Path(__file__).with_name('viewer.html').read_text()
    (out/'index.html').write_text(viewer.replace('/*MODELS*/',json.dumps(assets,separators=(',',':')))
                                   .replace('/*COLORS*/',json.dumps(PALETTE)))
    print(len(assets),'studies')
if __name__=='__main__':build(Path(sys.argv[1]))
