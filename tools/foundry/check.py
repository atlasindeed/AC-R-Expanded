"""Run against a fresh build directory. Verify manifests and closed convex shells."""
import csv,hashlib,math,sys
from pathlib import Path
from collections import Counter

def check(root):
    rows=list(csv.DictReader((root/'coverage.csv').open()))
    assert len(rows)==len(set(r['id'] for r in rows))==239
    assert len(list(root.glob('*.obj')))==len(rows)
    total=0
    for row in rows:
        data=(root/(row['id'].split('.')[1]+'.obj')).read_bytes()
        assert hashlib.sha256(data).hexdigest()==row['sha256']
        vertices=[]
        directed=Counter()
        triangles=0
        for line in data.decode().splitlines():
            op,*args=line.split()
            if op=='v':
                point=tuple(map(float,args))
                assert len(point)==3 and all(math.isfinite(x) for x in point)
                vertices.append(point)
            if op!='f':continue
            face=[int(x)-1 for x in args]
            assert len(set(face))==len(face) and min(face)>=0 and max(face)<len(vertices)
            directed.update(zip(face,face[1:]+face[:1]))
            for j in range(2,len(face)):
                a,b,c=(vertices[face[k]] for k in (0,j-1,j))
                u=[b[k]-a[k] for k in range(3)]
                v=[c[k]-a[k] for k in range(3)]
                assert sum((u[k]*v[k-1]-u[k-1]*v[k])**2 for k in range(3))>1e-14
                triangles+=1
        assert all(n==directed[b,a]==1 for (a,b),n in directed.items())
        assert 0<triangles==int(row['triangles'])
        total+=triangles
    print(len(rows),'closed-component meshes;',total,'triangles across library')
    print(dict(Counter(r['slot'] for r in rows)))
if __name__=='__main__':check(Path(sys.argv[1]))
