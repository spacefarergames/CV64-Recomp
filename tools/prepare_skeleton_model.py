"""Blender: SOURCE_GLB NATIVE_RIG_JSON OUTPUT. Rigid anatomical sections use native enemy bones."""
import bpy,bmesh,sys,json,math,struct
from pathlib import Path
from mathutils import Vector,Matrix
import numpy as np
source,reference,output=[Path(x).resolve() for x in sys.argv[sys.argv.index('--')+1:]];output.mkdir(parents=True,exist_ok=True)
rig=json.loads(reference.read_text());raw_bones=rig['bones'];keep=[i for i,b in enumerate(raw_bones) if b['mesh']!=0x06003c38];remap={old:i for i,old in enumerate(keep)};bones=[raw_bones[i] for i in keep]
assert len(bones)==17 and rig['character']==0xa8
bpy.ops.wm.read_factory_settings(use_empty=True);bpy.ops.import_scene.gltf(filepath=str(source));obj=max((o for o in bpy.context.scene.objects if o.type=='MESH'),key=lambda o:len(o.data.vertices));mesh=obj.data
for v in mesh.vertices:
 p=obj.matrix_world@v.co;v.co=(p.x,p.z,-p.y)
obj.matrix_world=Matrix.Identity(4);mesh.update()
# Source is an unrigged T-pose. Cut only anatomical joints; never blend a rib,
# skull or long bone between unrelated native transforms.
def region(p):
 x,y,z=p;ax=abs(x)
 if y>.665:
  return 4 if y<.745 and z>.015 and ax<.12 else 3
 if ax>.275 and y>.32:
  chain=(5,6,7) if x>0 else (8,9,10)
  return chain[0] if ax<.54 else chain[1] if ax<.79 else chain[2]
 if y<-.05 and ax>.035:
  chain=(12,13,14) if x>0 else (15,16,17)
  return chain[0] if y>-.43 else chain[1] if y>-.85 else chain[2]
 return 1 if y<.17 else 2
scale=88.0
# Native mesh coordinates: torso X=up; pelvis/legs X=down;
# skull and feet X=front, Y=down. The separate jaw retains its native hinge.
def fitted(p,b):
 x,y,z=p
 if b==1:return Vector((-(y-.17)*(19/.215),-z*scale-7,x*(11/.14)))
 if b==2:return Vector(((y-.17)*93.1,z*scale+7-(y-.17)*5.78,x*(11/.14)))
 if b in (3,4):
  q=Vector((3+(z-.02)*scale,-4-(y-.8)*scale,x*scale))
  if b==4:q-=Vector(raw_bones[4]['position'])
  return q
 if b in (5,6,7,8,9,10):
  sign=1 if b<8 else -1;part=(b-5) if b<8 else b-8;start=(.275,.54,.79)[part];length=(.54-.275,.79-.54,.952-.79)[part];native=(32,29,21)[part]
  return Vector(((sign*x-start)*native/length,-z*scale,sign*(y-.515)*scale))
 if b in (12,13,15,16):
  sign=1 if b<15 else -1;upper=b in (12,15);start=-.045 if upper else -.43;length=.385 if upper else .42;native=38.2 if upper else 41.8
  return Vector(((start-y)*native/length,-z*scale,(x-sign*.14)*scale))
 if b in (14,17):
  sign=1 if b==14 else -1
  return Vector(((z+.025)*95.0,(-.85-y)*95.0,(x-sign*.14)*95.0))
 raise ValueError(b)
# Extract the supplied atlas and auxiliary maps; runtime uses base color.
blob=source.read_bytes();length=struct.unpack_from('<I',blob,12)[0];gltf=json.loads(blob[20:20+length]);bin_start=20+length+8;material=gltf['materials'][0]
for name,texture in {'diffuse':material['pbrMetallicRoughness']['baseColorTexture']['index'],'normal':material['normalTexture']['index'],'metallic-roughness':material['pbrMetallicRoughness']['metallicRoughnessTexture']['index']}.items():
 image=gltf['images'][gltf['textures'][texture]['source']];view=gltf['bufferViews'][image['bufferView']];offset=bin_start+view.get('byteOffset',0);(output/(name+'.png')).write_bytes(blob[offset:offset+view['byteLength']])
image=bpy.data.images.load(str(output/'diffuse.png'));tw,th=image.size;pixels=np.empty(tw*th*4,dtype=np.float32);image.pixels.foreach_get(pixels);samples=pixels.reshape(th,tw,4)[::32,::32];error=np.sum((samples[:,:,:3]-np.array((.32,.28,.21)))**2,axis=2)+(samples[:,:,3]<.9)*1000;iy,ix=np.unravel_index(np.argmin(error),error.shape);cap_uv=Vector(((ix*32+.5)/tw,(iy*32+.5)/th))
# Welding restores geometric adjacency while retaining UVs per face corner.
base=bmesh.new();base.from_mesh(mesh);bmesh.ops.remove_doubles(base,verts=list(base.verts),dist=.00001);groups=base.faces.layers.int.new('native_bone');cuts=base.edges.layers.int.new('joint_cut')
for face in base.faces:face[groups]=region(face.calc_center_median())
for edge in base.edges:edge[cuts]=int(len(edge.link_faces)==2 and edge.link_faces[0][groups]!=edge.link_faces[1][groups])
vertices=[];indices=[];sections={};caps=0
for old in keep:
 if old==0:continue
 bm=base.copy();group_layer=bm.faces.layers.int['native_bone'];cut_layer=bm.edges.layers.int['joint_cut'];bmesh.ops.delete(bm,geom=[f for f in bm.faces if f[group_layer]!=old],context='FACES');uv=bm.loops.layers.uv.active
 new=bmesh.ops.holes_fill(bm,edges=[e for e in bm.edges if e.is_boundary and e[cut_layer]],sides=0)['faces'];caps+=len(new)
 for face in new:
  for loop in face.loops:loop[uv].uv=cap_uv
 bmesh.ops.triangulate(bm,faces=list(bm.faces))
 for v in bm.verts:v.co=fitted(v.co,old)
 bm.normal_update();bm.verts.index_update();count=0;dedup={}
 for face in bm.faces:
  for loop in face.loops:
   p=loop.vert.co;n=loop.vert.normal;t=loop[uv].uv;key=(loop.vert.index,round(t.x,7),round(t.y,7))
   if key not in dedup:
    dedup[key]=len(vertices);vertices.append(dict(position=list(p),normal=list(n),uv=[t.x,1-t.y],joints=[remap[old],0,0,0],weights=[1,0,0,0]))
   indices.append(dedup[key])
  count+=1
 sections[str(old)]=count;bm.free()
base.free()
# Bone-local format is explicit and cannot be accidentally used as player skin.
identity=[1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1]
export_bones=[dict(mesh=b['mesh'],parent=remap.get(raw_bones[keep[i]]['parent'],-1),position=b['position'],inverseBind=identity) for i,b in enumerate(bones)]
(output/'model.cvhd.json').write_text(json.dumps(dict(format=1,boneLocal=True,bones=export_bones,vertices=vertices,indices=indices),separators=(',',':')))
(output/'preparation.json').write_text(json.dumps(dict(source=source.name,triangles=len(indices)//3,vertices=len(vertices),nativeOwner='0xA8',sections=sections,jointCaps=caps),indent=2))
print('Exported skeleton',len(vertices),'vertices',len(indices)//3,'triangles; caps',caps,'sections',sections,flush=True)

# Always recolor from the newly extracted source; repeated exports cannot compound it.
(output/'diffuse-source.png').write_bytes((output/'diffuse.png').read_bytes())
sys.path.insert(0,str(Path(__file__).resolve().parent))
from match_skeleton_palette import match_palette
if not (output/'palette.json').exists():
 (output/'palette.json').write_bytes((Path(__file__).resolve().parent.parent/'assets/models/skeleton/palette.json').read_bytes())
match_palette(output)

# Keep the startup geometry cache in sync with this exported JSON.
sys.path.insert(0,str(Path(__file__).resolve().parent))
from prepare_hd_model_cache import prepare_cache
prepare_cache(output)
