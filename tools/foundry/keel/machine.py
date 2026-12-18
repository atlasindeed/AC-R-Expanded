"""K-17 Silt / original hard-surface study. Blender 4.3, Z up, front -Y."""
import bpy, bmesh, math, os, sys, json, random
from pathlib import Path
from mathutils import Vector
from math import pi, sin, cos
out=Path(sys.argv[sys.argv.index('--')+1]).resolve()
out.mkdir(exist_ok=True,parents=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
sc=bpy.context.scene
root=bpy.data.collections.new('K17 • SILT')
sc.collection.children.link(root)
# Geometry in assembly coordinates. Independent group origins are the actual pivots.
groups={}
def joint(name,pos,parent=None):
    global g
    g=name
    groups[name]=dict(pivot=pos,parent=parent,v=[],f=[],m=[])
def shell(rings,paint,edge=None,ends=None):
    d=groups[g]; start=len(d['v']); n=len(rings[0])
    def face(k,ids):
        d['f'].append([start+j for j in ids]);d['m'].append(k)
    for j,ring in enumerate(rings):
        assert len(ring)==n
        d['v'].extend(ring)
        if j:
            for i in range(n):
                a=(j-1)*n+i;b=(j-1)*n+(i+1)%n
                face((edge or {}).get((j-1,i),(edge or {}).get(i,paint)),[a,b,b+n,a+n])
    face((ends or [paint,paint])[0],reversed(range(n)))
    face((ends or [paint,paint])[1],range((len(rings)-1)*n,len(rings)*n))
def loft(axis,sections,m,edge=None,ends=None,s=1):
    # station, lateral centre, height centre, width, depth, chamfer
    rings=[]
    for t,u,v,w,h,k in sections:
        a,b=w/2,h/2
        p=[(-a+k*w,-b),(a-k*w,-b),(a,-b+k*h),(a,b-k*h),(a-k*w,b),(-a+k*w,b),(-a,b-k*h),(-a,-b+k*h)]
        ring=[]
        for x,z in p:
            x+=u;z+=v
            ring.append({'y':(s*x,t,z),'z':(s*x,z,t),'x':(s*t,x,z)}[axis])
        rings.append(ring)
    shell(rings,m,edge,ends)
def Y(s,seq,m,*args):loft('y',seq,m,*args,s=s)
def Z(s,seq,m,*args):loft('z',seq,m,*args,s=s)
def block(x,y,z,w,d,h,m='D',k=.09):
    Z(1,[(z-h/2,x,y,w,d,k),(z+h/2,x,y,w,d,k)],m)
def tube(a,b,r,m,r2=None,n=10,end=None):
    a,b=Vector(a),Vector(b);ax=(b-a).normalized()
    u=ax.orthogonal().normalized();v=ax.cross(u)
    shell([[tuple(c+rr*(u*cos(i*2*pi/n)+v*sin(i*2*pi/n))) for i in range(n)] for c,rr in [(a,r),(b,r2 or r)]],m,ends=[m,end or m])
def flank(s,x,w,poly,m,outer=None):
    shell([[(s*t,y,z) for y,z in poly] for t in (x-w/2,x+w/2)],m,ends=[m,outer or m])
def hub(s,x,y,z,r):
    for off,rad,m in [(0,r,'D'),(.066,.77*r,'M'),(.088,.53*r,'K'),(.113,.31*r,'S')]:
        tube((s*(x+off),y,z),(s*(x+off+.075),y,z),rad,m,n=12)
# K17 Tidal pan. A single deep belly spans both running bands.
joint('01.Hull',(0,0,0))
Y(1,[(-2.96,0,.68,1.52,.25,.2),(-2.14,0,.74,3.12,.87,.2),(-.7,0,.79,3.45,1.07,.14),(1.92,0,.78,3.36,1.03,.16),(2.72,0,.79,2.6,.63,.16)],'D',{4:'S',0:'K'})
Y(1,[(-3.02,0,.77,1.48,.16,.15),(-2.10,0,1.03,2.64,.42,.15),(-1.03,0,1.21,2.58,.42,.22),(.56,0,1.25,2.85,.26,.15)],'B',{4:'A',0:'D',2:'S',6:'S'},['D','B'])
Y(1,[(-2.9,0,.889,.53,.08,.17),(-1.82,0,1.24,.75,.23,.19),(-1.15,0,1.345,.61,.18,.22)],'S',{4:'N'})
block(0,-2.994,.75,.68,.1,.105,'K')
for s in [-1,1]:
    # Splayed leading cheeks, countersunk lamps and rear radiator shoulders
    Y(s,[(-3.27,1.84,.84,.82,.26,.16),(-2.61,1.80,1.01,1.25,.57,.15),(-1.45,1.75,1.17,1.46,.71,.19),(-.64,1.72,1.20,1.36,.59,.14)],'A',{0:'D',1:'S',2:'B',3:'B',5:'B',6:'B'},['S','D'])
    Y(s,[(-.61,1.72,1.20,1.36,.58,.13),(.84,1.76,1.23,1.38,.67,.15),(2.51,1.87,1.15,1.16,.75,.22),(2.94,1.88,1.12,.98,.52,.19)],'B',{0:'D',2:'S',4:'A'},['D','V'])
    Y(s,[(-2.83,2.05,1.11,.25,.08,.1),(-1.51,2,1.50,.29,.10,.1),(-1.19,2,1.50,.29,.07,.1)],'R')
    block(s*1.84,-3.28,.854,.56,.07,.149,'K')
    block(s*1.84,-3.32,.86,.36,.02,.069,'L')
    block(s*1.82,1.72,1.56,.73,1.21,.045,'D')
    for j in range(7):block(s*1.82,1.24+.15*j,1.595,.65,.075,.06,'M')
    flank(s,2.32,.21,[(-2.77,.71),(-2.39,1.09),(-.89,1.30),(.61,1.33),(.24,.88),(-1.5,.81)],'S','B')
    flank(s,2.35,.19,[(.37,.88),(.78,1.33),(2.46,1.32),(2.78,.89)],'D','N')
    for j in range(3):block(s*2.44,-1.36+j*.22,1.067,.04,.093,.20,'D')
    for x in [.81,1.17]:
        tube((s*x,2.31,1.04),(s*x,2.98,1.04),.235,'S',.197,end='K')
    joint('02.Belt'+('L' if s>0 else 'R'),(s*1.828,0,.49),'01.Hull')
    path=[(-2.5,.035),(2.31,.035),(2.89,.43),(2.96,.74),(2.67,1.03),(-2.71,1.03),(-3.02,.72),(-2.96,.43)]
    flank(s,1.81,.92,path,'K')
    for a,b in zip(path,path[1:]+path[:1]):
        delta=Vector(b)-Vector(a);normal=Vector((delta.y,-delta.x)).normalized()
        pieces=max(1,round(delta.length/.28))
        for k in range(pieces):
            pt=Vector(a)+delta*(k+.5)/pieces
            flank(s,1.82,1.01,[tuple(pt+delta*q/pieces+normal*v) for q,v in [(-.43,-.067),(.43,-.067),(.43,.034),(-.43,.034)]],'D','M')
    for j in range(7):
        y=(j-3)*.79
        hub(s,2.238,y,.49+.071*(abs(j-3)==3),.387)
    g='01.Hull'
for z,r,m in [(1.32,1.39,'D'),(1.46,1.24,'M'),(1.55,1.14,'K')]:
    tube((0,0,z-.105),(0,0,z+.095),r,m,n=16)
joint('03.Yaw',(0,0,1.59),'01.Hull')
tube((0,0,1.58),(0,0,1.91),1.03,'S',.78,12)
tube((0,0,1.89),(0,0,2.16),.71,'K',.75,12)
for s in [-1,1]:
    tube((s*.78,-.48,1.68),(s*.65,-.65,2.23),.118,'M')
    tube((s*.76,-.52,1.72),(s*.68,-.6,2.04),.16,'D')
    Y(s,[(-1.19,.73,1.78,.5,.24,.22),(-.69,.93,1.94,.71,.59,.18),(.62,.81,1.90,.68,.48,.2)],'B',{4:'A',0:'D'})
# Pressure cabin, breast keel, twin inclined air wells
joint('04.Core',(0,0,2.02),'03.Yaw')
Y(1,[(-1.45,0,2.45,.84,.64,.29),(-.57,0,2.63,2.24,1.49,.23),(.51,0,2.74,2.41,1.26,.25),(1.1,0,2.66,1.53,.96,.22)],'S',{4:'B',0:'K',1:'D',7:'D'},['V','D'])
Y(1,[(-1.78,0,2.49,.5,.28,.22),(-1.45,0,2.64,1.03,.78,.25),(-.64,0,2.98,1.16,.99,.27),(.31,0,3.18,1.25,.60,.27)],'A',{0:'K',1:'S',7:'S',2:'B',6:'B',4:'B'},['D','B'])
Y(1,[(-1.812,0,2.55,.26,.117,.18),(-1.5,0,2.99,.41,.13,.18),(-.85,0,3.366,.48,.126,.16)],'R')
for s in [-1,1]:
    Y(s,[(-1.396,.832,2.974,.58,.55,.16),(-.93,.939,3.033,.86,.85,.18),(-.21,1.053,3.11,.93,1.04,.21),(.7,.98,3.02,.89,.8,.18)],'A',{0:'D',1:'S',4:'B',5:'B'},['D','V'])
    Y(s,[(-1.422,.828,2.975,.48,.466,.14),(-1.373,.828,2.975,.53,.5,.14)],'K')
    for j in range(4):
        block(s*.827,-1.435,2.82+j*.099,.419,.071,.038,'M')
    Y(s,[(-1.09,1.18,3.245,.17,.102,.17),(-.25,1.34,3.47,.236,.21,.2),(.65,1.28,3.34,.19,.17,.14)],'R')
    tube((s*1.13,0,3.04),(s*1.79,0,3.04),.421,'D',.35)
    tube((s*1.39,0,3.04),(s*1.55,0,3.04),.46,'M')
    Y(s,[(-1.44,.57,2.36,.34,.19,.2),(-.67,.9,2.46,.67,.59,.2),(.54,1.02,2.55,.52,.58,.2)],'S',{3:'B',4:'A'},['K','S'])
    for j in range(3):block(s*(.56+j*.093),-1.18+j*.15,2.42+j*.03,.16,.065,.29,'D')
# Low optical spindle with a hood rather than a humanoid face
joint('05.Optic',(0,-.22,3.43),'04.Core')
tube((0,-.22,3.38),(0,-.22,3.66),.33,'K',.27)
# Recessed sight, forward beak, split cheek guards and swept crown.
Y(1,[(-1.151,0,3.77,.28,.144,.22),(-.76,0,3.79,.72,.33,.22),(-.32,0,3.842,.91,.466,.27),(.34,0,3.93,.53,.36,.24)],'D',{0:'K',4:'B'},['K','V'])
Y(1,[(-1.232,0,3.855,.153,.052,.21),(-.935,0,3.93,.66,.136,.27),(-.444,0,4.013,.958,.307,.31),(-.081,0,4.079,.82,.302,.27),(.49,0,4.109,.318,.089,.19)],'A',{0:'K',1:'S',7:'S',4:'B'})
Y(1,[(-1.18,0,3.782,.217,.068,.15),(-1.115,0,3.79,.349,.077,.13)],'L')
Y(1,[(-1.1,0,3.682,.106,.052,.13),(-.845,0,3.68,.329,.158,.29),(-.35,0,3.668,.47,.165,.23)],'B',{0:'S'})
for s in [-1,1]:
    Y(s,[(-1.124,.129,3.793,.036,.063,.13),(-.793,.354,3.844,.076,.084,.09),(-.64,.397,3.857,.042,.036,.16)],'L')
    Y(s,[(-1.035,.18,3.721,.064,.063,.16),(-.617,.409,3.756,.154,.155,.29),(-.21,.468,3.837,.167,.261,.21),(.439,.425,4.031,.067,.069,.18)],'B',{2:'A',0:'D'})
    hub(s,.488,-.18,3.853,.125)
    if s>0:
        tube((.48,.13,3.95),(.62,.56,4.96),.047,'D',.014,6)
        tube((.48,.13,3.95),(.53,.28,4.3),.087,'R',.047,6)
for s,tag in [(1,'L'),(-1,'R')]:
    joint('06.Shoulder'+tag,(1.64*s,0,3.04),'04.Core')
    # Recessed shoulder socket underneath a single raked leading edge.
    Y(s,[(-1.147,1.864,3.135,.346,.248,.23),(-.61,2.037,3.19,1.03,.716,.24),(.127,2.188,3.22,1.113,.891,.213),(.837,2.299,3.271,.819,.585,.19),(1.331,2.438,3.388,.465,.361,.19)],'S',{0:'D',2:'V',4:'K'},['V','V'])
    # Each station is asymmetric: inboard root, raised spine, knife-edge outer lip.
    rings=[]
    for y,x,z,w,h in [(-1.324,1.695,3.183,.246,.115),(-.924,1.512,3.133,.77,.407),(-.335,1.509,3.221,1.247,.59),(.239,1.716,3.371,1.428,.607),(.849,2.012,3.539,1.385,.491),(1.593,2.69,3.822,.819,.236),(1.881,3.316,3.973,.194,.061)]:
        rings.append([(s*(x+w*u),y,z+h*v) for u,v in [(0,.04),(.76,0),(1,.243),(.96,.496),(.536,1),(.236,.909),(.035,.501)]])
    shell(rings,'A',{0:'D',1:'K',2:'B',3:'A',4:'B',5:'A',6:'S'},['B','D'])
    # Flared cheek below the overhang. The gap reveals the cooling vanes.
    Y(s,[(-.934,2.175,3.033,.123,.162,.16),(-.367,2.602,3.021,.304,.388,.21),(.298,2.862,3.092,.418,.464,.178),(.996,3.03,3.24,.278,.32,.144),(1.438,3.191,3.441,.086,.082,.18)],'B',{2:'N',4:'D',0:'S'})
    for q in range(4):
        y=.061+q*.171
        x=2.889+q*.063
        z=3.278+q*.039
        Y(s,[(y,x,z,.122,.17,.12),(y+.076,x+.026,z+.037,.137,.238,.14)],'D',{2:'M'})
    Y(s,[(-.924,2.25,3.242,.066,.092,.14),(-.339,2.733,3.456,.112,.187,.12),(.239,3.121,3.579,.116,.175,.14),(.848,3.362,3.715,.084,.127,.12),(1.45,3.447,3.868,.041,.051,.15)],'R',{0:'D'})
    tube((1.98*s,.04,3.13),(2.12*s,-.08,2.31),.319,'K',.244)
    Z(s,[(2.45,2.11,-.08,.514,.55,.17),(2.835,2.09,.02,.717,.746,.237),(3,2.05,.02,.63,.69,.2)],'S',{0:'M',2:'B'})
    for dy in [-.24,.24]:tube((s*1.84,dy,2.79),(s*1.94,dy-.11,2.346),.067,'M',n=6)
    joint('07.Elbow'+tag,(s*2.14,-.11,2.27),'06.Shoulder'+tag)
    tube((1.79*s,-.11,2.27),(2.415*s,-.11,2.27),.339,'D')
    hub(s,2.374,-.11,2.27,.283)
    # Cranked forearms provide tread clearance
    Y(s,[(-1.63,2.369,2.049,.456,.478,.21),(-1.23,2.387,2.083,.77,.694,.227),(-.62,2.277,2.16,.862,.801,.208),(-.249,2.18,2.258,.523,.56,.21)],'A',{0:'K',1:'D',2:'S',4:'B',6:'B'},['D','S'])
    Y(s,[(-1.294,2.67,2.09,.166,.26,.17),(-.78,2.665,2.124,.217,.466,.19),(-.19,2.657,2.296,.097,.183,.16)],'B',{2:'R'})
    tube((2.35*s,-1.536,2.08),(2.35*s,-1.838,2.057),.231,'M',.18,8)
    joint('08.Manipulator'+tag,(s*2.35,-1.74,2.058),'07.Elbow'+tag)
    block(s*2.35,-1.922,2.033,.503,.431,.437,'D',.177)
    for j in range(3):
        block(s*(2.202+.148*j),-2.148,2.01,.128,.184,.366,'M',.155)
        block(s*(2.202+.148*j),-2.145,1.839,.122,.241,.135,'K')
    block(s*2.105,-1.979,2.057,.164,.29,.188,'S')
    joint('09.Drive'+tag,(s*.747,.75,2.78),'04.Core')
    Y(s,[(.665,.749,2.814,.65,.69,.2),(1.13,.78,2.83,.97,1.25,.18),(1.655,.882,2.84,.79,.962,.21)],'S',{4:'A',2:'B',0:'D'},['D','V'])
    for z,r in [(2.625,.278),(3.101,.197)]:
        tube((s*.88,1.61,z),(s*.88,1.99,z),r,'M',r*1.18,10,'K')
        tube((s*.88,1.974,z),(s*.88,2.012,z),r*.78,'D',r*.77,10,'K')
        tube((s*.88,2.01,z),(s*.88,2.026,z),r*.5,'K',end='R')
    Z(s,[(3.11,.887,1.03,.38,.71,.1),(3.83,1.124,1.106,.336,.54,.17)],'D')
    hub(s,1.256,1.08,3.741,.23)
# Survey boom and asymmetric folded antenna fairing
joint('10.Boom',(-1.13,1.06,3.773),'09.DriveR')
Y(-1,[(-2.01,1.18,4.041,.372,.28,.18),(-1.68,1.18,4.049,.55,.397,.18),(.08,1.18,4.13,.65,.468,.23),(.489,1.18,4.16,.832,.737,.17),(1.98,1.18,4.177,.77,.81,.18),(2.584,1.18,4.23,.549,.562,.15)],'S',{0:'K',1:'D',4:'B',2:'N'},['K','V'])
block(-1.18,-2.023,4.04,.21,.025,.102,'L')
Y(-1,[(-.497,1.18,4.37,.28,.058,.14),(.718,1.18,4.586,.66,.199,.14),(2.508,1.18,4.518,.48,.172,.09)],'A',{2:'R'})
for j in range(5):block(-1.601,1.16+j*.155,4.165,.034,.08,.359,'D')
joint('11.Fan',(1.13,1.06,3.773),'09.DriveL')
Y(1,[(.265,1.17,3.998,.774,.574,.13),(.915,1.22,4.109,.894,.755,.19),(1.98,1.26,4.209,.7,.676,.22)],'B',{0:'D',2:'S',4:'A'},['V','D'])
for j in range(3):
    Z(1,[(4.26,1.008+.208*j,1.18,.139,.98,.16),(5.32-j*.179,1.22+.208*j,2.131,.065,.563,.09)],['A','R','S'][j])
# Recesses break up the broad rear surfaces. Short grab rails meet the deck.
g='01.Hull'
for s in [-1,1]:
    block(s*1.89,2.946,1.118,.688,.05,.296,'K')
    for j in range(3):block(s*1.89,2.982,1.022+j*.094,.65,.047,.03,'M')
    block(s*2.133,2.986,1.282,.173,.045,.052,'R')
    for j in range(3):
        flank(s,2.46,.067,[(.72+j*.5,.922),(1.14+j*.5,.922),(1.29+j*.5,1.28),(.85+j*.5,1.28)],'B','S')
    for y in [-1.69,2.32]:
        for dx in [-.23,.23]:tube((s*1.68+dx,y,1.417),(s*1.68+dx,y,1.638),.035,'D',n=6)
        tube((s*1.68-.24,y,1.638),(s*1.68+.24,y,1.638),.036,'D',n=6)
    Y(s,[(-2.558,.846,1.02,.3,.16,.17),(-1.736,1.07,1.295,.38,.19,.17),(-1.321,1.009,1.346,.419,.19,.21)],'S',{4:'V'})
    g='09.Drive'+('L' if s>0 else 'R')
    for z in [2.625,3.101]:
        for i in range(6):
            a=i*pi/3;r=.256 if z<3 else .186
            tube((s*.88+cos(a)*r,1.75,z+sin(a)*r),(s*.88+cos(a)*r*1.18,2.005,z+sin(a)*r*1.18),.031,'B',n=5)
    g='01.Hull'
g='04.Core'
Y(1,[(.843,0,2.81,.689,.859,.2),(1.479,0,2.738,.813,.841,.19),(1.713,0,2.711,.62,.718,.15)],'B',{4:'R'},['D','V'])
for j in range(5):block(0,1.728,2.493+.105*j,.525,.044,.035,'M')
g='11.Fan'
for x in (1.01,1.32):
    for z in (3.892,4.107):
        tube((x,.31,z),(x,.226,z),.102,'M',.109,8,'K')
g='10.Boom'
for j in range(3):block(-1.18,2.59,4.101+j*.124,.418,.046,.047,'M')
g='05.Optic'
# Collar rails follow the intake shoulders and taper into the drive covers.
g='04.Core'
for s in (-1,1):
    Y(s,[(-1.36,.609,3.174,.076,.109,.21),(-.908,.719,3.414,.177,.171,.2),(-.316,.764,3.562,.253,.199,.19),(.284,.701,3.547,.237,.189,.17),(.761,.712,3.383,.128,.102,.18)],'B',{0:'K',4:'A',6:'D'})
    Y(s,[(-1.619,.311,2.765,.068,.082,.18),(-1.348,.466,2.991,.182,.176,.21),(-.806,.514,3.28,.143,.2,.19),(-.532,.577,3.397,.062,.081,.19)],'S',{4:'A',3:'B'})
# Register one editable mesh per rigid part, retaining disconnected armor shells.
objects={}
for name,d in groups.items():
    me=bpy.data.meshes.new(name)
    p=Vector(d['pivot'])
    me.from_pydata([Vector(v)-p for v in d['v']],[],d['f'])
    bm=bmesh.new();bm.from_mesh(me)
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    assert all(e.is_manifold for e in bm.edges)
    bm.to_mesh(me);bm.free();me.update()
    obj=bpy.data.objects.new(name,me);root.objects.link(obj)
    objects[name]=obj
    if d['parent']:
        obj.parent=objects[d['parent']];p-=Vector(groups[d['parent']]['pivot'])
    obj.location=p
    obj['mount_id']='keel.'+name.split('.')[1].lower()
    obj['part_id']='silt.17.'+name
    obj['assembly_origin']=list(d['pivot'])
    assert len(me.polygons)==len(d['m'])
palette={'A':'b6b9af','B':'818f94','D':'313d49','M':'65717c','S':'485967','K':'141d27','R':'c64824','L':'5affcb','N':'445867','V':'202831'}
def linear(hex):
    return tuple((i/255)**2.2 for i in bytes.fromhex(hex))+(1,)
mat={}
for k,h in palette.items():
    m=bpy.data.materials.new(k);m.diffuse_color=linear(h);m.use_nodes=True
    bs=m.node_tree.nodes.get('Principled BSDF')
    bs.inputs['Base Color'].default_value=linear(h)
    bs.inputs['Roughness'].default_value=.64
    if k=='L':
        bs.inputs['Emission Color'].default_value=linear(h);bs.inputs['Emission Strength'].default_value=2
    mat[k]=m
# Original 512^2 indexed paint sheet. Shared UV islands intentionally tile.
import struct,zlib
rng=random.Random(71)
base=['859461','536843','353e37','89908b','414f3a','191d1c','bd7929','292f30']
def pixel(col,row,x,y):
    rgb=bytes.fromhex(base[row])
    noise=rng.randrange(-6,7)
    value=1.01-.21*y/64+noise/128
    if col==0: value=1+noise/208
    if col:
        border=min(x,63-x,y,63-y)
        if border<2:value=.44
        elif border==2:value=1.28 if y<47 else .78
        if border<4 and rng.random()<.13 and row in (0,1,4,6):
            rgb=(148,149,132) if rng.random()<.53 else (55,52,43)
            value=1
        if row in (0,1,4,6):
            value+=.027*sin(.17*x+sin(.32*y))+.026*cos(.27*y+.1*x)
            if y>48: value-=.12*((y-48)/16)**2
        if row==3: value+=.085*sin(y*4.5)
        for bx in (6,57):
            for by in (6,57):
                if (bx-x)**2+(by-y)**2<4:value=.31 if y<=by else 1.28
    if col in (2,3,4,6):
        y1=41+min(10,max(0,x-29))
        if y==y1:value=.41
        if y==y1+1:value=1.28
        if y>y1+1:value*=.79
        if 7<=x<=20 and 45<=y<=48:rgb=(217,146,54) if x%5<3 else (42,47,50)
        if 34<x<55 and y in (9,12,15):value=.46 if x<54-y//3 else value
    if row in (0,1,4,6) and col:
        # Runoff below fasteners, broken scrapes and polished leading edges.
        dx=min(abs(x-6),abs(x-57))
        if 7<y<39 and dx<3:value*=1-.4*(1-dx/3)*(39-y)/32
        if border==2 and (y<3 or x<3):value=1.74
        if (x*39+col*17)%97<7 and y>54 and noise>0:rgb=(122,108,86)
        if col!=5 and 3<x<24 and y in (int(44-x*.36),int(46-x*.36)) and noise>0:
            rgb=(155,151,129) if y==int(44-x*.36) else (52,49,42)
    if col==3 and 10<=x<=32 and 12<=y<=21:
        value=.32 if y in (12,21) or x in (10,32) else 1.24 if y==20 else .76
    if col==4 and 10<=x<54 and 20<=y<=34:
        value=.29 if (x+y//2)%7<4 else .77
    if col==5:
        # 17 / two cut stencil digits
        if 13<=y<48 and (19<=x<26 or 12<=x<19 and y<26 and x+y>=32 or 31<=x<53 and y<20 or 46<=x+(y-19)//3<53 and y>=20):
            if y!=31:rgb=(218,217,186) if row>1 else (45,59,69)
        if y in (51,52) and 10<x<53:rgb=(211,146,49)
    if col==6 and 8<x<28 and 10<y<32:
        rgb=(177,112,34) if x>y-7 else (193,200,195)
    if col==7:
        value=[.29,.53,1.18,1.07,.78,.64,.32,.24][y%8] if 6<x<58 else .7
    return bytes(max(0,min(255,int(v*value))) for v in rgb)
def chunk(name,data):
    return struct.pack('>I',len(data))+name+data+struct.pack('>I',zlib.crc32(name+data))
atlas=out/'K17-paint.png'
raw=b''.join(b'\0'+b''.join(pixel(x//64,y//64,x%64,y%64) for x in range(512)) for y in range(512))
atlas.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',512,512,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(raw,9))+chunk(b'IEND',b''))
img=bpy.data.images.load(str(atlas));img.pack()
paint=bpy.data.materials.new('K17 / flight enamel');paint.use_nodes=True
node=paint.node_tree.nodes.new('ShaderNodeTexImage');node.location=(-395,235);node.image=img;node.interpolation='Closest'
bs=paint.node_tree.nodes.get('Principled BSDF')
paint.node_tree.links.new(node.outputs[0],bs.inputs['Base Color'])
finishes=[]
for label,rough,metal in [('Olive enamel',.49,.08),('Parkerized steel',.48,.72),('Machined steel',.28,.89),('Rubber',.9,0),('Ochre enamel',.39,.12)]:
    material=paint.copy()
    material.name='K17 / '+label
    shader=material.node_tree.nodes.get('Principled BSDF')
    shader.inputs['Roughness'].default_value=rough
    shader.inputs['Metallic'].default_value=metal
    finishes.append(material)
finishes.append(mat['L'])
for name,obj in objects.items():
    me=obj.data;me.materials.clear()
    for finish in finishes: me.materials.append(finish)
    uv=me.uv_layers.new(name='Paint')
    for f,k in zip(me.polygons,groups[name]['m']):
        f.material_index={'D':1,'V':1,'M':2,'K':3,'R':4,'L':5}.get(k,0)
        row='ABDMSKRV'.find(k) if k in 'ABDMSKRV' else 4
        n=f.normal
        if abs(n.z)>.73:axes=(0,1)
        elif abs(n.x)>abs(n.y):axes=(1,2)
        else:axes=(0,2)
        pts=[[me.vertices[i].co[a] for i in f.vertices] for a in axes]
        dims=[max(p)-min(p) for p in pts]
        aspect=max(dims)/max(.0001,min(dims))
        tile=0 if f.area<.057 or aspect>7 else 1
        if tile and f.area>.158:
            tile=1 if n.z>.58 else (2,3,1,2,4,6)[f.index%6]
        if k=='V':tile=7
        if k=='N' and f.area>.19:tile=5
        if 'Shoulder' in name and abs(n.x)>.85 and f.area>.415 and f.center.y>0:tile=5
        for j,loop in enumerate(f.loop_indices):
            u,v=[(p[j]-min(p))/max(.000001,w) for p,w in zip(pts,dims)]
            if axes==(1,2) and n.x<0 or axes==(0,2) and n.y>0:u=1-u
            uv.data[loop].uv=((tile*64+.7+62.6*u)/512,(7*64-row*64+.7+62.6*v)/512)
    me.calc_loop_triangles()
    assert all(t.area>1.e-10 for t in me.loop_triangles)
    obj.select_set(True)
bpy.context.view_layer.objects.active=objects['01.Hull']
bpy.context.view_layer.update()
# Rest-pose contact shading, sampled just inside each face to avoid self hits.
from mathutils.bvhtree import BVHTree
verts=[];faces=[]
for obj in objects.values():
    start=len(verts)
    verts.extend(obj.matrix_world@v.co for v in obj.data.vertices)
    faces.extend([i+start for i in face.vertices] for face in obj.data.polygons)
tree=BVHTree.FromPolygons(verts,faces)
for obj in objects.values():
    me=obj.data
    layer=me.color_attributes.new(name='Patina',type='FLOAT_COLOR',domain='CORNER')
    me.color_attributes.active_color=layer
    for face in me.polygons:
        n=face.normal
        tangent=n.orthogonal().normalized()
        bitangent=n.cross(tangent)
        rays=[]
        for i in range(20):
            t=(i+.5)/20
            rays.append(n*math.sqrt(1-t)+(tangent*cos(i*2.4)+bitangent*sin(i*2.4))*math.sqrt(t))
        for j in face.loop_indices:
            p=obj.matrix_world@me.vertices[me.loops[j].vertex_index].co.lerp(face.center,.085)+n*.006
            exposure=1-sum(1-hit/.79 for ray in rays if (hit:=tree.ray_cast(p,ray,.79)[3]) is not None)/len(rays)
            shade=.16+.84*exposure**1.8
            dust=max(0,1-p.z/1.35)
            layer.data[j].color=(shade,shade*(1-.13*dust),shade*(1-.29*dust),1)
bpy.ops.export_scene.gltf(export_vertex_color='ACTIVE',filepath=str(out/'K17.glb'),export_format='GLB',use_selection=True,export_extras=True,export_yup=True)
for obj in objects.values():obj.select_set(False)
print('Triangles',sum(len(o.data.loop_triangles) for o in objects.values()))
# LOOKDEV
sc.world=bpy.data.worlds.new('Hangar')
sc.world.color=(.034,.042,.053)
sc.render.engine='CYCLES';sc.cycles.samples=16
sc.cycles.use_denoising=False;sc.cycles.max_bounces=2
sc.render.resolution_x=820;sc.render.resolution_y=720;sc.render.resolution_percentage=100
sc.view_settings.view_transform='AgX'
sc.view_settings.look='AgX - Medium High Contrast'
def aim(o,target):o.rotation_euler=(Vector(target)-o.location).to_track_quat('-Z','Y').to_euler()
def light(pos,power,size,col):
    data=bpy.data.lights.new('Panel','AREA');data.energy=power;data.shape='RECTANGLE';data.size=size*2;data.size_y=.48;data.color=col
    ob=bpy.data.objects.new('Panel',data);sc.collection.objects.link(ob);ob.location=pos;aim(ob,(0,0,2))
light((-5,-6,10),1070,2.2,(1,.905,.80))
light((6,-3,6),235,4,(1,.68,.43))
light((1,5,7),1410,1.8,(.60,.82,1))
camera=bpy.data.cameras.new('Plate');camera.type='ORTHO';camera.ortho_scale=9.35
cam=bpy.data.objects.new('Plate',camera);sc.collection.objects.link(cam);sc.camera=cam
bpy.ops.mesh.primitive_plane_add(size=200,location=(0,0,-.004))
floor=bpy.context.object;floor.name='Studio';floor.data.materials.append(mat['K'])
bpy.context.preferences.filepaths.save_version=0
for key,loc in [('hero',(7,-11,6.5)),('side',(12,0,2.53)),('rear',(-6,11,6.9)),('front',(0,-12,2.69))]:
    cam.location=loc;aim(cam,(0,-.19,2.36))
    if key=='hero':
        floor.hide_set(True)
        for screen in bpy.data.screens:
            for area in screen.areas:
                if area.type=='VIEW_3D':
                    space=area.spaces.active
                    space.overlay.show_overlays=False
                    space.shading.color_type='TEXTURE'
                    space.region_3d.view_distance=11
                    space.region_3d.view_location=(0,0,2.4)
                    space.region_3d.view_rotation=cam.rotation_euler.to_quaternion()
        bpy.ops.wm.save_as_mainfile(filepath=str(out/'K17.blend'))
    sc.render.filepath=str(out/(key+'.png'));bpy.ops.render.render(write_still=True)
