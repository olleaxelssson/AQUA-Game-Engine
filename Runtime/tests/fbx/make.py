import bpy, sys, math
from mathutils import Euler
out=sys.argv[sys.argv.index('--')+1]
def clear():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.render.fps=30
def mat(name,color,metal,rough,image=None):
    m=bpy.data.materials.new(name); m.use_nodes=True; b=m.node_tree.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value=(*color,1); b.inputs['Metallic'].default_value=metal; b.inputs['Roughness'].default_value=rough
    if image:
        t=m.node_tree.nodes.new('ShaderNodeTexImage'); t.image=image; m.node_tree.links.new(t.outputs['Color'],b.inputs['Base Color'])
    return m
def save(name,**k):
    bpy.ops.export_scene.gltf(filepath=f'{out}/{name}.glb',export_format='GLB',export_animations=True,export_animation_mode='ACTIONS',export_yup=True,export_force_sampling=True)
    bpy.ops.export_scene.fbx(filepath=f'{out}/{name}.fbx',path_mode='COPY',embed_textures=True,bake_anim_simplify_factor=.001,add_leaf_bones=False,**k)
# A table: two materials, a polygon that is not convex, and a lid below a turned parent of another size.
clear()
img=bpy.data.images.new('checks',8,8); img.pixels=[c for y in range(8) for x in range(8) for c in ((1,.2,.1,1) if (x+y)%2 else (.1,.2,1,1))]; img.pack()
v=[(0,0,0),(2,0,0),(2,1,0),(1,.3,0),(0,1,0),(0,0,.5),(2,0,.5),(2,1,.5),(1,.3,.5),(0,1,.5)]
f=[(4,3,2,1,0),(5,6,7,8,9)]+[(i,(i+1)%5,(i+1)%5+5,i+5) for i in range(5)]
me=bpy.data.meshes.new('Slab'); me.from_pydata(v,[],f); me.uv_layers.new(name='UV')
for l in me.loops:
    p=me.vertices[l.vertex_index].co; me.uv_layers[0].data[l.index].uv=(p.x/2,p.y+p.z)
me.materials.append(mat('Red',(.8,.1,.1),0,.5)); me.materials.append(mat('Checks',(1,1,1),1,.2,img))
for i,p in enumerate(me.polygons): p.material_index=i%2
a=bpy.data.objects.new('Slab',me); bpy.context.collection.objects.link(a); a.location=(1,2,3); a.rotation_euler=(.3,.5,.7); a.scale=(1,1.5,.8)
bpy.ops.mesh.primitive_cone_add(vertices=7,radius1=.5,depth=1); c=bpy.context.object; c.name='Cone "tip"'; c.parent=a; c.location=(.5,.2,1); c.rotation_euler=(.2,0,1); c.scale=(.5,.5,2); c.data.materials.append(me.materials[0])
save('table')
bpy.ops.export_scene.fbx(filepath=f'{out}/table-z-up.fbx',axis_forward='Y',axis_up='Z',path_mode='COPY',embed_textures=True)
# A worm of three bones with two clips. What stays the same has no keys in the FBX file, for a small file: a factor above 0 does that.
clear()
bpy.ops.mesh.primitive_cylinder_add(vertices=5,radius=.2,depth=2,location=(0,0,1)); w=bpy.context.object; w.name='Worm'
bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.subdivide(number_cuts=2); bpy.ops.object.mode_set(mode='OBJECT')
bpy.ops.object.transform_apply(location=True)
w.data.materials.append(mat('Skin',(.2,.7,.3),0,.6))
bpy.ops.object.armature_add(location=(0,0,0)); r=bpy.context.object; r.name='Bones'
bpy.ops.object.mode_set(mode='EDIT'); e=r.data.edit_bones; b=e[0]; b.name='Bone.0'; b.head=(0,0,0); b.tail=(0,0,.7)
for i in range(1,3):
    n=e.new(f'Bone.{i}'); n.head=(0,0,.7*i); n.tail=(.05*i,0,.7*i+.7); n.parent=b; n.use_connect=False; b=n
bpy.ops.object.mode_set(mode='OBJECT')
for i in range(3): w.vertex_groups.new(name=f'Bone.{i}')
for p in w.data.vertices:
    t=min(max(p.co.z*1.5,0),2.999); k=int(t); u=t-k; k2=min(k+1,2)
    w.vertex_groups[k].add([p.index],1-u,'ADD'); w.vertex_groups[k2].add([p.index],u,'ADD')
w.parent=r; m=w.modifiers.new('A','ARMATURE'); m.object=r
r.rotation_euler=(0,0,.4); r.location=(.5,0,0)
r.animation_data_create()
for name,frames,amount in (('Wave',16,.6),('Nod',6,-.9)):
    act=bpy.data.actions.new(name); act.use_fake_user=True; r.animation_data.action=act
    for i in range(3):
        pb=r.pose.bones[f'Bone.{i}']; pb.rotation_mode='QUATERNION'
        for fr in range(0,frames+1,2):
            pb.rotation_quaternion=Euler((amount*math.sin(fr/frames*6.283+i*.7),.2*i*amount*fr/frames,0)).to_quaternion(); pb.keyframe_insert('rotation_quaternion',frame=fr)
            if i==0: pb.location=(0,0,.3*fr/frames); pb.keyframe_insert('location',frame=fr)
            if i==1: pb.scale=(1+.3*fr/frames,)*3; pb.keyframe_insert('scale',frame=fr)
bpy.context.scene.frame_start=0; bpy.context.scene.frame_end=16
r.animation_data.action=bpy.data.actions['Wave']; bpy.context.scene.frame_set(0)
for pb in r.pose.bones: pb.matrix_basis.identity()
r.animation_data.action=None
save('worm',bake_anim_use_all_bones=False,bake_anim_force_startend_keying=False,bake_anim_use_all_actions=True,bake_anim_use_nla_strips=False)
