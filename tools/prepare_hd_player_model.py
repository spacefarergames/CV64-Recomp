"""Blender: --background --python tools/prepare_hd_player_model.py -- GLB RIG DRAW OUTPUT.
Use authored GLB skin weights with the native body rig; retain native attachments.
"""
import sys,json,math,shutil
from pathlib import Path
import bpy
from mathutils import Matrix,Vector,kdtree
args=sys.argv[sys.argv.index('--')+1:]
source,rig_path,draw_path,output=[Path(p).resolve() for p in args];output.mkdir(parents=True,exist_ok=True)
rig=json.loads(rig_path.read_text());bones=rig['bones'];rest=[None]*len(bones)
carrie=rig['character'] in (0x74,0x75);owners=(0x74,0x75) if carrie else (0x70,0x71);label='carrie' if carrie else 'reinhardt'
groups={};matrices={};vertices={};faces=[]
for line in draw_path.read_text().splitlines():
 q=line.split()
 if q[0]=='g':groups[int(q[1])]=int(q[2])
 elif q[0]=='m':matrices[int(q[1])]=Matrix(tuple(tuple(map(float,q[3+r*4:7+r*4])) for r in range(4))).transposed()
 elif q[0]=='v':vertices[int(q[1])]=(int(q[2]),Vector(tuple(map(float,q[3:6]))))
 elif q[0]=='f':faces.append(tuple(map(int,q[1:4])))
pose_worlds={tag&511:w for w,tag in groups.items() if tag&0xffff0000==0xc6400000 and (tag>>9)&127==rig['generation']}
native_worlds={tag&65535:w for w,tag in groups.items() if (tag>>16)&0xfff in owners}
if rig['rootFigure'] in pose_worlds:
 root_matrix=matrices[pose_worlds[rig['rootFigure']]]
else:
 # Older research captures omitted the visual root. Recover a review-only frame
 # from the pelvis. New captures use the exact frame-owned root above.
 hip=bones[1];hip_matrix=matrices[native_worlds[hip['figure']]]
 x=Vector((hip_matrix[0][1],0,hip_matrix[2][1])).normalized()*.1
 y=Vector((0,.1,0));z=Vector((hip_matrix[0][2],0,hip_matrix[2][2])).normalized()*.1
 root_matrix=Matrix(((x.x,y.x,z.x,0),(x.y,y.y,z.y,0),(x.z,y.z,z.z,0),(0,0,0,1)))
 root_matrix.translation=hip_matrix.translation-root_matrix.to_3x3()@Vector(hip['position'])
 print('WARNING: inferred root for offline review; verify with exact-root capture',flush=True)
root_inverse=root_matrix.inverted();rest[0]=Matrix.Identity(4)
for i,b in enumerate(bones[1:],1):
 world=pose_worlds.get(b['figure'],native_worlds.get(b['figure']))
 if world is None:raise ValueError('Missing animated bone '+str(i))
 rest[i]=root_inverse@matrices[world]
# Fit the supplied shallow A-pose to an authored bind pose. The game continues
# to provide the actual articulated pose every frame.
lateral=(rest[4].translation-rest[7].translation).normalized();up=Vector((0,1,0));front=lateral.cross(up).normalized()
for chain,sign in [((4,5,6),1),((7,8,9),-1)]:
 target=lateral*(sign*math.cos(math.radians(25)))-up*math.sin(math.radians(25))
 for pivot_index,end_index,affected in [(chain[0],chain[1],chain),(chain[1],chain[2],chain[1:])]:
  pivot=rest[pivot_index].translation.copy();direction=(rest[end_index].translation-pivot).normalized()
  adjustment=Matrix.Translation(pivot)@direction.rotation_difference(target).to_matrix().to_4x4()@Matrix.Translation(-pivot)
  for i in affected:rest[i]=adjustment@rest[i]
for chain in ((10,11,12),(13,14,15)):
 for pivot_index,end_index,affected in [(chain[0],chain[1],chain),(chain[1],chain[2],chain[1:])]:
  pivot=rest[pivot_index].translation.copy();direction=(rest[end_index].translation-pivot).normalized()
  adjustment=Matrix.Translation(pivot)@direction.rotation_difference(-up).to_matrix().to_4x4()@Matrix.Translation(-pivot)
  for i in affected:rest[i]=adjustment@rest[i]
 # Boots use a stable, planted bind frame, independent of capture stride.
 foot=rest[chain[2]];translation=foot.translation.copy();x=front;y=-up;z=lateral
 rest[chain[2]]=Matrix(((x.x,y.x,z.x,0),(x.y,y.y,z.y,0),(x.z,y.z,z.z,0),(0,0,0,1)));rest[chain[2]].translation=translation

by_figure={b['figure']:i for i,b in enumerate(bones)};points=[]
for idx,(world,p) in vertices.items():
 tag=groups.get(world,0)
 if (tag>>16)&0xfff in owners and tag&65535 in by_figure:points.append(rest[by_figure[tag&65535]]@p)
lo=Vector(tuple(min(p[k] for p in points) for k in range(3)));hi=Vector(tuple(max(p[k] for p in points) for k in range(3)));height=hi.y-lo.y
print('Native bounds',list(lo),list(hi),'height',height,flush=True)
for i,m in enumerate(rest):print('Native joint',i,list(m.translation),flush=True)
bpy.ops.wm.read_factory_settings(use_empty=True);bpy.ops.import_scene.gltf(filepath=str(source))
arm=next(o for o in bpy.data.objects if o.type=='ARMATURE');arm.data.pose_position='REST';arm.animation_data_clear()
obj=max((o for o in bpy.data.objects if o.type=='MESH'),key=lambda o:len(o.data.vertices));mesh=obj.data;mesh.calc_loop_triangles()
convert=Matrix(((lateral.x,-front.x,up.x),(lateral.y,-front.y,up.y),(lateral.z,-front.z,up.z)))
raw=[convert@(obj.matrix_world@v.co) for v in mesh.vertices];slo=Vector(tuple(min(p[k] for p in raw) for k in range(3)));shi=Vector(tuple(max(p[k] for p in raw) for k in range(3)));scale=height/(shi.y-slo.y)
sc=(shi+slo)*.5;tc=(hi+lo)*.5
fit=lambda p:(convert@p-sc)*scale+tc
source_joints={b.name.split(':')[-1]:fit(arm.matrix_world@b.head_local) for b in arm.data.bones}
source_names=['Hips','Hips','Hips','Neck','LeftArm','LeftForeArm','LeftHand','RightArm','RightForeArm','RightHand','LeftUpLeg','LeftLeg','LeftFoot','RightUpLeg','RightLeg','RightFoot']
# Use the GLB's authored skin weights; only consolidate joints absent in the N64 rig.
mapping={'Hips':1,'Spine':2,'Spine1':2,'Spine2':2,'Neck':2,'Head':3,'LeftShoulder':2,'LeftArm':4,'LeftForeArm':5,'RightShoulder':2,'RightArm':7,'RightForeArm':8,'LeftUpLeg':10,'LeftLeg':11,'LeftFoot':12,'LeftToeBase':12,'RightUpLeg':13,'RightLeg':14,'RightFoot':15,'RightToeBase':15}
for name in source_joints:
 if name.startswith('LeftHand'):mapping[name]=6
 if name.startswith('RightHand'):mapping[name]=9
# Map auxiliary hair, cloth and toe joints to their nearest supported ancestor.
for bone in arm.data.bones:
 name=bone.name.split(':')[-1]
 if name in mapping:continue
 parent=bone.parent
 while parent and parent.name.split(':')[-1] not in mapping:parent=parent.parent
 mapping[name]=mapping[parent.name.split(':')[-1]] if parent else 1

# Native Carrie's animated strips are retained. Remove duplicate GLB ribbon tails.
if carrie:
 import numpy as np,bmesh
 diffuse_node=next(n for n in mesh.materials[0].node_tree.nodes if n.type=='TEX_IMAGE' and n.image and n.image.name.startswith('Image_0'))
 image=diffuse_node.image;tw,th=image.size;pixels=np.empty(tw*th*4,dtype=np.float32);image.pixels.foreach_get(pixels);pixels=pixels.reshape(th,tw,4)
 remove=set();uv_layer=mesh.uv_layers.active
 for tri in mesh.loop_triangles:
  center=sum((fit(obj.matrix_world@mesh.vertices[mesh.loops[k].vertex_index].co) for k in tri.loops),Vector())/3
  uv=sum((uv_layer.data[k].uv for k in tri.loops),Vector((0,0)))/3
  r,g,b,a=pixels[min(th-1,max(0,int(uv.y*th))),min(tw-1,max(0,int(uv.x*tw)))]
  if r>.08 and r>g*1.8 and b>g*1.3 and r>b*1.15 and center.y<source_joints['Hips'].y+height*.06 and abs((center-source_joints['Hips']).dot(lateral))>height*.045:remove.add(tri.polygon_index)
 bm=bmesh.new();bm.from_mesh(mesh);bm.faces.ensure_lookup_table();original_boundaries=set(e for e in bm.edges if e.is_boundary);bmesh.ops.delete(bm,geom=[bm.faces[i] for i in remove],context='FACES')
 filled=bmesh.ops.holes_fill(bm,edges=[e for e in bm.edges if e.is_boundary and e not in original_boundaries],sides=0)['faces'];uv_bm=bm.loops.layers.uv.active
 flat=pixels.reshape(-1,4);errors=np.sum((flat[:,:3]-np.array((.012,.014,.02)))**2,axis=1)+(flat[:,3]<.9)*1000;index=int(np.argmin(errors));fill_uv=Vector(((index%tw+.5)/tw,(index//tw+.5)/th))
 for face in filled:
  for loop in face.loops:loop[uv_bm].uv=fill_uv
 bmesh.ops.triangulate(bm,faces=list(filled));bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(mesh);bm.free();mesh.update();mesh.calc_loop_triangles()
 raw=[convert@(obj.matrix_world@v.co) for v in mesh.vertices]
 print('Duplicate GLB ribbon faces removed',len(remove),'attachment faces sealed',len(filled),flush=True)

children={4:5,5:6,7:8,8:9,10:11,11:12,13:14,14:15}
transfers=[]
for i,name in enumerate(source_names):
 source_p=source_joints[name];target_p=rest[i].translation
 linear=Matrix.Identity(3)
 if i in children or i==2:
  child=3 if i==2 else children[i];src=source_joints[source_names[child]]-source_p;dst=rest[child].translation-target_p
  direction=src.normalized();rotation=direction.rotation_difference(dst.normalized()).to_matrix()
  axial=Matrix.Identity(3);ratio=max(.5,min(2.0,dst.length/src.length))
  for r in range(3):
   for c in range(3):axial[r][c]+=(ratio-1)*direction[r]*direction[c]
  linear=rotation@axial
 transform=linear.to_4x4();transform.translation=target_p-linear@source_p;transfers.append(transform)
weights=[];positions=[];rigid_heads=[]
for v,point in zip(mesh.vertices,raw):
 accum={};hair_weight=0.0
 for group in v.groups:
  name=obj.vertex_groups[group.group].name.split(':')[-1];joint=mapping.get(name,1);accum[joint]=accum.get(joint,0)+group.weight
  if name.startswith("Bone_") and joint==3:hair_weight+=group.weight
 selected=sorted(accum.items(),key=lambda x:x[1],reverse=True)[:4]
 if not selected:selected=[(1,1)]
 total=sum(w for _,w in selected);selected=[(i,w/total) for i,w in selected]
 fitted=(point-sc)*scale+tc
 neck=source_joints['Neck'];base=source_joints['Head'].y-height*.012
 radial=abs((fitted-neck).dot(lateral))
 head_region=(radial<height*.115 and fitted.y>=base) or fitted.y>neck.y+height*.04 or (hair_weight>.25 and fitted.y>neck.y-height*.05)
 if not head_region and fitted.y<=base-height*.015 and hair_weight<.5:
  corrected={}
  for i,w in selected:corrected[2 if i==3 else i]=corrected.get(2 if i==3 else i,0)+w
  selected=list(corrected.items())
 if head_region:selected=[(3,1.0)]
 elif radial<height*.115 and fitted.y>base-height*.015:
  blend=(fitted.y-(base-height*.015))/(height*.015);merged={i:w*(1-blend) for i,w in selected};merged[3]=merged.get(3,0)+blend
  selected=sorted(merged.items(),key=lambda x:x[1],reverse=True)[:4];total=sum(w for i,w in selected);selected=[(i,w/total) for i,w in selected]
 rigid_heads.append(head_region)
 position=sum((transfers[i]@fitted*w for i,w in selected),Vector())
 positions.append(position);joints=[i for i,w in selected];values=[w for i,w in selected]
 while len(joints)<4:joints.append(0);values.append(0)
 weights.append((joints,values))
# Keep both boot soles on the native standing floor after proportion fitting.
foot_vertices=[p.y for p,(j,w) in zip(positions,weights) if sum(v for i,v in zip(j,w) if i in (12,15))>.5]
if foot_vertices:
 correction=max(-height*.07,min(height*.07,lo.y-min(foot_vertices)))
 for p,(j,w) in zip(positions,weights):p.y+=correction*sum(v for i,v in zip(j,w) if i in (12,15))
# Recompute normals on the fitted surface, including the imported coat and armour.
for v,p in zip(mesh.vertices,positions):v.co=(p.x,-p.z,p.y)
mesh.update();mesh.calc_loop_triangles()
verts=[];indices=[];dedup={};uv_layer=mesh.uv_layers.active
for triangle in mesh.loop_triangles:
 for loop_index in triangle.loops:
  loop=mesh.loops[loop_index];i=loop.vertex_index;p=positions[i];n=mesh.vertices[i].normal;n=Vector((n.x,n.z,-n.y));uv=uv_layer.data[loop_index].uv;j,w=weights[i]
  key=(i,round(uv.x,7),round(uv.y,7))
  if key not in dedup:
   dedup[key]=len(verts);verts.append(dict(position=list(p),normal=list(n),uv=[uv.x,1-uv.y],joints=j,weights=w,headRigid=rigid_heads[i]))
  indices.append(dedup[key])
export_bones=[dict(mesh=b['mesh'],parent=b['parent'],position=b['position'],inverseBind=[x for row in rest[i].inverted().transposed() for x in row]) for i,b in enumerate(bones)]
(output/'model.cvhd.json').write_text(json.dumps(dict(format=1,bones=export_bones,vertices=verts,indices=indices),separators=(',',':')))
# Extract embedded images byte-for-byte; no colour or brightness baking.
import struct
blob=source.read_bytes();length,_=struct.unpack_from('<II',blob,12);gltf=json.loads(blob[20:20+length]);bin_start=20+length+8
material=gltf['materials'][0];texture_ids={'diffuse':material['pbrMetallicRoughness']['baseColorTexture']['index'],'normal':material['normalTexture']['index'],'metallic-roughness':material['pbrMetallicRoughness']['metallicRoughnessTexture']['index']}
for name,texture in texture_ids.items():
 image=gltf['images'][gltf['textures'][texture]['source']];view=gltf['bufferViews'][image['bufferView']];offset=bin_start+view.get('byteOffset',0);(output/(name+'.png')).write_bytes(blob[offset:offset+view['byteLength']])
# Private Blender review with the extracted base-colour atlas.
for mod in list(obj.modifiers):obj.modifiers.remove(mod)
obj.matrix_world=Matrix.Identity(4)
mat=bpy.data.materials.new('Embedded base colour');mat.use_nodes=True;tex=mat.node_tree.nodes.new('ShaderNodeTexImage');tex.image=bpy.data.images.load(str(output/'diffuse.png'));mat.node_tree.links.new(tex.outputs['Color'],mat.node_tree.nodes['Principled BSDF'].inputs['Base Color']);obj.data.materials.clear();obj.data.materials.append(mat)
for o in list(bpy.data.objects):
 if o!=obj:bpy.data.objects.remove(o,do_unlink=True)
scene=bpy.context.scene;scene.render.engine='CYCLES';scene.cycles.samples=16;scene.render.resolution_x=800;scene.render.resolution_y=900;scene.render.resolution_percentage=100
scene.world=bpy.data.worlds.new('Studio');scene.world.use_nodes=True;scene.world.node_tree.nodes['Background'].inputs['Strength'].default_value=.4
center=Vector((tc.x,-tc.z,tc.y))
for offset,energy in [((2,-3,4),150),((-3,-1,2),100)]:
 data=bpy.data.lights.new('Review','AREA');light=bpy.data.objects.new('Review',data);scene.collection.objects.link(light);light.location=center+Vector(offset)*height;data.energy=energy*height*height;data.size=height*2;light.rotation_euler=(center-light.location).to_track_quat('-Z','Y').to_euler()
data=bpy.data.cameras.new('Review');camera=bpy.data.objects.new('Review',data);scene.collection.objects.link(camera);camera.location=center+Vector((front.x,-front.z,.08))*height*3;camera.rotation_euler=(center-camera.location).to_track_quat('-Z','Y').to_euler();data.type='ORTHO';data.ortho_scale=height*1.3;scene.camera=camera
scene.view_settings.view_transform='Standard';scene.render.filepath=str(Path.cwd()/('build/'+label+'-binding-review.png'));bpy.ops.render.render(write_still=True)
bpy.ops.wm.save_as_mainfile(filepath=str(Path.cwd()/('build/'+label+'-binding-review.blend')))
print('Rigid head vertices',sum(rigid_heads),flush=True)
print('Exported HD '+label,len(verts),'vertices',len(indices)//3,'triangles',flush=True)
