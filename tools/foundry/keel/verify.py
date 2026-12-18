import bpy, math
from mathutils.bvhtree import BVHTree
path=bpy.path.abspath('//K17.glb')
objects={o.name:o for o in bpy.context.scene.objects if 'part_id' in o}
assert len(objects)==16
def tree(o):
    # The first 20 optic vertices form the mating spindle (two rings).
    start=20 if o.name=='05.Optic' else 0
    return BVHTree.FromPolygons([o.matrix_world@v.co for v in o.data.vertices],
                                [p.vertices[:] for p in o.data.polygons if min(p.vertices)>=start])
for shoulder in ('06.ShoulderL','06.ShoulderR'):
    for other in ('10.Boom','11.Fan','09.DriveL','09.DriveR'):
        assert not tree(objects[shoulder]).overlap(tree(objects[other])),(shoulder,other)
print('Shoulder to rear equipment checks passed')
for joint,limit,a,b in [('03.Yaw',36,('06','07','08','09','04'),('01','02')),('05.Optic',48,('05',),('04','06','09','10','11'))]:
    fixed={n:tree(o) for n,o in objects.items() if n.startswith(b)}
    hits={}
    for angle in range(-limit,limit+1):
        objects[joint].rotation_euler.z=math.radians(angle)
        bpy.context.view_layer.update()
        for name,o in objects.items():
            if name.startswith(a):
                moving=tree(o)
                for n,t in fixed.items():
                    if moving.overlap(t): hits.setdefault((name,n),[]).append(angle)
    print(joint,'sampled degrees',-limit,limit,'surface intersections',hits)
    assert not hits
    objects[joint].rotation_euler.z=0
    bpy.context.view_layer.update()
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=path)
parts=[o for o in bpy.context.scene.objects if o.type=='MESH']
assert len(parts)==16 and all('part_id' in o and o.data.uv_layers and o.active_material for o in parts)
count=sum(len(o.data.loop_triangles) for o in parts)
assert count==12812
print('GLB roundtrip passed',len(parts),count)
