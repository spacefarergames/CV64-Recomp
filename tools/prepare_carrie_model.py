"""Blender: --background --python tools/prepare_carrie_model.py -- SOURCE RIG DRAW OUTPUT.
The FBX supplies appearance. Native skeleton metadata supplies only animation bindings.
"""
import sys,json,math,shutil
from pathlib import Path
import bpy
from mathutils import Matrix,Vector,kdtree
args=sys.argv[sys.argv.index('--')+1:]
source,rig_path,draw_path,output=map(Path,args);output.mkdir(parents=True,exist_ok=True)
rig=json.loads(rig_path.read_text());bones=rig['bones'];rest=[None]*len(bones)
groups={};matrices={};vertices={};faces=[]
for line in draw_path.read_text().splitlines():
 q=line.split()
 if q[0]=='g':groups[int(q[1])]=int(q[2])
 elif q[0]=='m':matrices[int(q[1])]=Matrix(tuple(tuple(map(float,q[3+r*4:7+r*4])) for r in range(4))).transposed()
 elif q[0]=='v':vertices[int(q[1])]=(int(q[2]),Vector(tuple(map(float,q[3:6]))))
 elif q[0]=='f':faces.append(tuple(map(int,q[1:4])))
pose_worlds={tag&511:w for w,tag in groups.items() if tag&0xffff0000==0xc6400000 and (tag>>9)&127==rig['generation']}
native_worlds={tag&65535:w for w,tag in groups.items() if (tag>>16)&0xfff in (0x74,0x75)}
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
by_figure={b['figure']:i for i,b in enumerate(bones)};native=[[] for b in bones];native_faces=[]
for face in faces:
 points=[]
 for idx in face:
  world,p=vertices[idx];tag=groups.get(world,0);owner=(tag>>16)&0xfff;figure=tag&0xffff
  if owner not in (0x74,0x75,0x77,0x78,0x79) or figure not in by_figure:break
  bone=by_figure[figure];point=rest[bone]@p;native[bone].append(point);points.append(point)
 if len(points)==3:native_faces.append(points)
points=[p for group in native for p in group]
if len(points)<30:raise ValueError('No complete native Carrie surface in capture')
lo=Vector(tuple(min(p[k] for p in points) for k in range(3)));hi=Vector(tuple(max(p[k] for p in points) for k in range(3)));height=hi.y-lo.y
print('Native bind bounds',list(lo),list(hi),'height',height,flush=True)
for i,b in enumerate(bones):print('Bone',i,'figure',b['figure'],'parent',b['parent'],'joint',list(rest[i].translation),'surface',len(native[i]),flush=True)
bpy.ops.wm.read_factory_settings(use_empty=True);bpy.ops.import_scene.fbx(filepath=str(next(source.glob('*.fbx'))))
meshes=[o for o in bpy.context.scene.objects if o.type=='MESH'];bpy.context.view_layer.objects.active=meshes[0]
for o in meshes:o.select_set(True)
if len(meshes)>1:bpy.ops.object.join()
obj=bpy.context.view_layer.objects.active;bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
mesh=obj.data;mesh.calc_loop_triangles()
# Blender Z-up, front -Y -> CV64 Y-up, front +Z.
convert=Matrix(((lateral.x,-front.x,up.x),(lateral.y,-front.y,up.y),(lateral.z,-front.z,up.z)))
raw=[convert@v.co for v in mesh.vertices];src_lo=Vector(tuple(min(p[k] for p in raw) for k in range(3)));src_hi=Vector(tuple(max(p[k] for p in raw) for k in range(3)));scale=height/(src_hi.y-src_lo.y)
source_center=(src_hi+src_lo)/2;target_center=(hi+lo)/2
positions=[(p-source_center)*scale+target_center for p in raw]
trees={}
for i,group in enumerate(native):
 if not group:continue
 tree=kdtree.KDTree(len(group))
 for index,p in enumerate(group):tree.insert(p,index)
 tree.balance();trees[i]=tree
# Clothing and ribbon tails follow the body, rather than being pulled into a
# nearby knee. Separate left/right leg candidates prevent cross-leg weights.
import numpy as np
texture_path=next(p for p in source.glob('*.png') if p.stem.endswith('_texture'))
texture_image=bpy.data.images.load(str(texture_path),check_existing=True)
tw,th=texture_image.size;texels=np.empty(tw*th*4,dtype=np.float32);texture_image.pixels.foreach_get(texels);texels=texels.reshape(th,tw,4)
vertex_uv={}
for loop in mesh.loops:vertex_uv.setdefault(loop.vertex_index,mesh.uv_layers.active.data[loop.index].uv.copy())
hip_height=rest[1].translation.y;shoulder_height=(rest[4].translation.y+rest[7].translation.y)*.5
hem_height=hip_height*.72
# Remove the replacement tails as mesh regions, then close the attachment holes.
# Original native ribbon/strip nodes are retained by the renderer.
import bmesh
uv_layer=mesh.uv_layers.active;remove_polygons=set()
for triangle in mesh.loop_triangles:
 center=sum((positions[mesh.loops[k].vertex_index] for k in triangle.loops),Vector())/3
 uv_center=sum((uv_layer.data[k].uv for k in triangle.loops),Vector((0,0)))/3
 r,g,b,a=texels[min(th-1,max(0,int(uv_center.y*th))),min(tw-1,max(0,int(uv_center.x*tw)))]
 pink=r>.015 and r>g*1.5 and b>g*.9 and r>b*.70
 if pink and center.y<hip_height+10 and center.y>height*.12 and abs((center-target_center).dot(lateral))>height*.06:remove_polygons.add(triangle.polygon_index)
bm=bmesh.new();bm.from_mesh(mesh);bm.faces.ensure_lookup_table();bmesh.ops.delete(bm,geom=[bm.faces[i] for i in remove_polygons],context='FACES')
seen=set();components=[]
for face in list(bm.faces):
 if face in seen:continue
 todo=[face];seen.add(face);component=[]
 while todo:
  face=todo.pop();component.append(face)
  for edge in face.edges:
   for neighbor in edge.link_faces:
    if neighbor not in seen:seen.add(neighbor);todo.append(neighbor)
 components.append(component)
main=max(components,key=len)
for component in components:
 if component is not main:bmesh.ops.delete(bm,geom=component,context='FACES')
loose=[v for v in bm.verts if not v.link_faces]
if loose:bmesh.ops.delete(bm,geom=loose,context='VERTS')
filled=bmesh.ops.holes_fill(bm,edges=[e for e in bm.edges if e.is_boundary],sides=0)['faces'];uv_bm=bm.loops.layers.uv.active
flat=texels.reshape(-1,4)
def matching_uv(color):
 errors=np.sum((flat[:,:3]-np.array(color))**2,axis=1)+(flat[:,3]<.9)*1000;index=int(np.argmin(errors));return Vector(((index%tw+.5)/tw,(index//tw+.5)/th))
green_uv=matching_uv((.035,.21,.12));dark_uv=matching_uv((.015,.015,.02))
for face in filled:
 center=sum((convert@v.co for v in face.verts),Vector())/len(face.verts);center=(center-source_center)*scale+target_center;uv=green_uv if center.y>hem_height else dark_uv
 for loop in face.loops:loop[uv_bm].uv=uv
bmesh.ops.triangulate(bm,faces=list(filled));bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(mesh);bm.free();mesh.update();mesh.calc_loop_triangles()
positions=[((convert@v.co)-source_center)*scale+target_center for v in mesh.vertices]
print('Removed tail region faces',len(remove_polygons),'closed attachment faces',len(filled),flush=True)
# Separate the lower-leg envelopes slightly; neither leg borrows the other's bones.
for i,p in enumerate(positions):
 if p.y<hem_height:
  sign=1 if (p-target_center).dot(lateral)>=0 else -1
  amount=min(1,max(0,(hem_height-p.y)/12))*2
  positions[i]=p+lateral*(sign*amount)
def smooth(value,lo,hi):
 t=max(0,min(1,(value-lo)/(hi-lo)));return t*t*(3-2*t)
def skin_weights(p):
 side=(p-target_center).dot(lateral);positive=side>=0;w=np.zeros(len(bones),dtype=float)
 if p.y<hem_height+5:
  thigh,knee,foot=(10,11,12) if positive else (13,14,15)
  hip=smooth(p.y,hem_height-3,hem_height+5);upper=smooth(p.y,rest[knee].translation.y-6,rest[knee].translation.y+6);boot=1-smooth(p.y,height*.17,height*.21)
  w[1]=hip;w[thigh]=(1-hip)*upper;w[knee]=(1-hip)*(1-upper)*(1-boot);w[foot]=(1-hip)*(1-upper)*boot
 else:
  torso=smooth(p.y,hip_height-4,hip_height+12);head=smooth(p.y,rest[3].translation.y-10,rest[3].translation.y-2)
  w[1]=1-torso;w[2]=torso*(1-head);w[3]=torso*head
 # Anatomical envelopes use joint distance, never a noisy texture colour.
 if hem_height+5<p.y<rest[3].translation.y-5:
  chain=(4,5,6) if positive else (7,8,9);shoulder=rest[chain[0]].translation;direction=(rest[chain[1]].translation-shoulder).normalized();distance=(p-shoulder).dot(direction)
  perpendicular=((p-shoulder)-direction*distance).length
  arm=smooth(abs(side),abs((shoulder-target_center).dot(lateral))*.65,abs((shoulder-target_center).dot(lateral))*1.05)*(1-smooth(perpendicular,9,16))
  upper_length=(rest[chain[1]].translation-shoulder).length;fore_length=(rest[chain[2]].translation-rest[chain[1]].translation).length
  elbow=smooth(distance,upper_length-4,upper_length+4);wrist=smooth(distance,upper_length+fore_length-3,upper_length+fore_length+3)
  w*=1-arm;w[chain[0]]+=arm*(1-elbow);w[chain[1]]+=arm*elbow*(1-wrist);w[chain[2]]+=arm*elbow*wrist
 joints=np.argsort(w)[-4:][::-1].tolist();values=w[joints];values=values/values.sum();return joints,values.tolist()
weights=[skin_weights(p) for p in positions]
verts=[];indices=[];dedup={};uv_layer=mesh.uv_layers.active
for triangle in mesh.loop_triangles:
 for loop_index in triangle.loops:
  loop=mesh.loops[loop_index];i=loop.vertex_index;p=positions[i];n=convert@mesh.vertices[i].normal;uv=uv_layer.data[loop_index].uv if uv_layer else Vector((0,0));j,w=weights[i]
  key=(i,round(uv.x,7),round(uv.y,7))
  if key not in dedup:
   dedup[key]=len(verts);verts.append(dict(position=list(p),normal=list(n),uv=[uv.x,1-uv.y],joints=j,weights=w))
  indices.append(dedup[key])
export_bones=[]
for i,b in enumerate(bones):export_bones.append(dict(mesh=b['mesh'],parent=b['parent'],position=b['position'],inverseBind=[x for row in rest[i].inverted().transposed() for x in row]))
asset=dict(format=1,bones=export_bones,vertices=verts,indices=indices)
(output/'model.cvhd.json').write_text(json.dumps(asset,separators=(',',':')))
diffuse=next(p for p in source.glob('*.png') if p.stem.endswith('_texture'));shutil.copyfile(diffuse,output/'diffuse.png')
# A private rest-pose review file shows the native skeleton beside the supplied mesh.
for v,p in zip(mesh.vertices,positions):v.co=Vector((p.x,-p.z,p.y))
obj.name='HD Carrie bound appearance'
arm=bpy.data.armatures.new('Native Carrie skeleton');arm_obj=bpy.data.objects.new('Native Carrie skeleton',arm);bpy.context.collection.objects.link(arm_obj);bpy.context.view_layer.objects.active=arm_obj;obj.select_set(False);arm_obj.select_set(True);bpy.ops.object.mode_set(mode='EDIT')
for i,b in enumerate(bones):
 bone=arm.edit_bones.new(str(i));p=rest[i].translation;bone.head=(p.x,-p.z,p.y);bone.tail=bone.head+Vector((0,0,height*.03))
for i,b in enumerate(bones):
 if b['parent']>=0:arm.edit_bones[str(i)].parent=arm.edit_bones[str(b['parent'])]
bpy.ops.object.mode_set(mode='OBJECT');arm_obj.show_in_front=True
native_mesh=bpy.data.meshes.new('Native bind review');nv=[];nf=[]
for triangle in native_faces:
 start=len(nv)
 for p in triangle:
  shifted=p+lateral*height*.9;nv.append((shifted.x,-shifted.z,shifted.y))
 nf.append((start,start+1,start+2))
native_mesh.from_pydata(nv,[],nf);native_obj=bpy.data.objects.new('Native rest surface for private review',native_mesh);bpy.context.collection.objects.link(native_obj)
scene=bpy.context.scene;scene.render.engine='CYCLES';scene.cycles.device='CPU';scene.cycles.samples=16;scene.render.resolution_x=1024;scene.render.resolution_y=768;scene.render.resolution_percentage=100
scene.world=bpy.data.worlds.new('Studio');scene.world.use_nodes=True;scene.world.node_tree.nodes['Background'].inputs['Strength'].default_value=.6
review_center=target_center+lateral*height*.45
center=Vector((review_center.x,-review_center.z,review_center.y))
for offset,energy in [((2,-3,4),200),((-3,-1,2),150),((0,3,4),200)]:
 light=bpy.data.lights.new('Studio','AREA');light_obj=bpy.data.objects.new('Studio',light);scene.collection.objects.link(light_obj);light_obj.location=center+Vector(offset)*height;light.energy=energy*height*height;light.size=height*2;light_obj.rotation_euler=(center-light_obj.location).to_track_quat('-Z','Y').to_euler()
camera_data=bpy.data.cameras.new('Review');camera=bpy.data.objects.new('Review',camera_data);scene.collection.objects.link(camera);camera.location=center+Vector((front.x,-front.z,.12))*height*3;camera.rotation_euler=(center-camera.location).to_track_quat('-Z','Y').to_euler();camera_data.type='ORTHO';camera_data.ortho_scale=height*2.3;scene.camera=camera
scene.view_settings.view_transform='Standard';scene.render.filepath=str(Path.cwd()/'build/carrie-binding-review.png');bpy.ops.render.render(write_still=True)
bpy.ops.wm.save_as_mainfile(filepath=str(Path.cwd()/'build/carrie-binding-review.blend'))
print('Exported',len(verts),'vertices',len(indices)//3,'triangles to',output,flush=True)
