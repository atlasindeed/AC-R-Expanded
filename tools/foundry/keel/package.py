"""Build an offline inspector for the translation-only K17 Blender export."""
import base64,struct,json,sys
from pathlib import Path
root=Path(sys.argv[1])
blob=(root/'K17.glb').read_bytes()
magic,version,size,n,kind=struct.unpack_from('<4s4I',blob)
assert (magic,version,size,kind)==(b'glTF',2,len(blob),0x4e4f534a)
doc=json.loads(blob[20:20+n])
nodes=doc['nodes']
parents={j:i for i,node in enumerate(nodes) for j in node.get('children',[])}
mounts=[]
total=0
for i,node in enumerate(nodes):
    assert not set(node)&{'scale','rotation','matrix'}
    m=node['extras'].copy()
    m['parent']=nodes[parents[i]]['extras']['mount_id'] if i in parents else None
    m['glb_translation']=node.get('translation',[0,0,0])
    m['triangles']=0
    for prim in doc['meshes'][node['mesh']]['primitives']:
        idx=doc['accessors'][prim['indices']]
        assert idx['componentType']==5123 and idx['count']%3==0
        m['triangles']+=idx['count']//3
        assert all(doc['accessors'][prim['attributes'][a]]['componentType']==5126 for a in ['POSITION','NORMAL','TEXCOORD_0'])
    total+=m['triangles'];mounts.append(m)
assert len(set(m['mount_id'] for m in mounts))==len(nodes)
assert all('byteStride' not in v for v in doc['bufferViews'])
(root/'mounts.json').write_text(json.dumps(mounts,indent=2))
html=Path(__file__).with_name('inspect.html').read_text()
(root/'index.html').write_text(html.replace('@GLB@',base64.b64encode(blob).decode()))
print(len(nodes),'rigid nodes,',total,'triangles')
