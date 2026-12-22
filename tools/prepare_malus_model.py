"""Blender: SOURCE_GLB NATIVE_RIG_JSON OUTPUT. Rigid anatomical sections use native enemy bones."""
import bpy,bmesh,sys,json,math,struct
from pathlib import Path
from mathutils import Vector,Matrix
import numpy as np
source,reference,output=[Path(x).resolve() for x in sys.argv[sys.argv.index('--')+1:]];output.mkdir(parents=True,exist_ok=True)
rig=json.loads(reference.read_text());raw_bones=rig['bones'];keep=[0,1,2,3,4,5,6,8,9,10,17,18,19,20,21,22];remap={old:i for i,old in enumerate(keep)};bones=[raw_bones[i] for i in keep]
assert len(raw_bones)==23 and rig['character'] in (0x92,0xaf)
bpy.ops.wm.read_factory_settings(use_empty=True);bpy.ops.import_scene.gltf(filepath=str(source));obj=max((o for o in bpy.context.scene.objects if o.type=='MESH'),key=lambda o:len(o.data.vertices));mesh=obj.data
for v in mesh.vertices:
 p=obj.matrix_world@v.co;v.co=(p.x,p.z,-p.y)
obj.matrix_world=Matrix.Identity(4);mesh.update()
# Source is an unrigged T-pose. Cut only anatomical joints; never blend a rib,
# skull or long bone between unrelated native transforms.
def region(p):
 x,y,z=p;ax=abs(x)
 if y>.68:return 3
 if ax>.30 and y>.32:
  chain=(4,5,6) if x>0 else (8,9,10)
  return chain[0] if ax<.55 else chain[1] if ax<.78 else chain[2]
 if y<-.05 and ax>.035:
  chain=(17,18,19) if x>0 else (20,21,22)
  return chain[0] if y>-.47 else chain[1] if y>-.86 else chain[2]
 return 1 if y<.22 else 2
scale=95.0

def fitted(p,b):
 x,y,z=p
 if b==1:return Vector((-(y-.22)*(18/.26),-z*scale-(.22-y)*4.1,x*(9.8666667/.14)))
 if b==2:return Vector(((y-.22)*93.111111,z*scale-(y-.22)*3.333333,x*(19/.30)))
 if b==3:return Vector(((z-.02)*scale,-7.5-(y-.80)*scale,x*scale))
 if b in (4,5,6,8,9,10):
  sign=1 if b<8 else -1;part=(b-4) if b<8 else b-8;start=(.30,.55,.78)[part];length=(.25,.23,.174)[part];native=(28,24,17)[part]
  return Vector(((sign*x-start)*native/length,-z*scale,sign*(y-.52)*scale))
 if b in (17,18,20,21):
  sign=1 if b<20 else -1;upper=b in (17,20);start=-.04 if upper else -.47;length=.43 if upper else .39;native=41.933333 if upper else 46
  return Vector(((start-y)*native/length,-z*scale,(x-sign*.14)*scale))
 if b in (19,22):
  sign=1 if b==19 else -1
  return Vector(((z+.01)*scale,(-.86-y)*scale,(x-sign*.14)*scale))
 raise ValueError(b)
# Extract the supplied atlas and auxiliary maps; runtime uses base color.
blob=source.read_bytes();length=struct.unpack_from('<I',blob,12)[0];gltf=json.loads(blob[20:20+length]);bin_start=20+length+8;material=gltf['materials'][0]
for name,texture in {'diffuse':material['pbrMetallicRoughness']['baseColorTexture']['index'],'normal':material['normalTexture']['index'],'metallic-roughness':material['pbrMetallicRoughness']['metallicRoughnessTexture']['index']}.items():
 image=gltf['images'][gltf['textures'][texture]['source']];view=gltf['bufferViews'][image['bufferView']];offset=bin_start+view.get('byteOffset',0);(output/(name+'.png')).write_bytes(blob[offset:offset+view['byteLength']])
image=bpy.data.images.load(str(output/'diffuse.png'));tw,th=image.size;pixels=np.empty(tw*th*4,dtype=np.float32);image.pixels.foreach_get(pixels);samples=pixels.reshape(th,tw,4)[::32,::32];error=np.sum((samples[:,:,:3]-np.array((.19,.09,.24)))**2,axis=2)+(samples[:,:,3]<.9)*1000;iy,ix=np.unravel_index(np.argmin(error),error.shape);cap_uv=Vector(((ix*32+.5)/tw,(iy*32+.5)/th))
# Welding restores geometric adjacency while retaining UVs per face corner.
base=bmesh.new();base.from_mesh(mesh);bmesh.ops.remove_doubles(base,verts=list(base.verts),dist=.00001);groups=base.faces.layers.int.new('native_bone');cuts=base.edges.layers.int.new('joint_cut')
for face in base.faces:face[groups]=region(face.calc_center_median())
for edge in base.edges:edge[cuts]=int(len(edge.link_faces)==2 and edge.link_faces[0][groups]!=edge.link_faces[1][groups])
# Keep source-edge identities through part extraction so the cloth can bridge
# moving shoulder/neck seams rather than leaving disconnected capped pieces.
source_ids=base.verts.layers.int.new('source_vertex')
for i,v in enumerate(base.verts):v[source_ids]=i
bridge_edges=[]
for edge in base.edges:
 if len(edge.link_faces)!=2:continue
 fa,fb=edge.link_faces;a,b=fa[groups],fb[groups]
 if frozenset((a,b)) not in (frozenset((2,3)),frozenset((2,4)),frozenset((2,8))):continue
 corners=[]
 for face in (fa,fb):
  uv_layer=base.loops.layers.uv.active
  corners.append([(v[source_ids],tuple(next(l for l in face.loops if l.vert==v)[uv_layer].uv)) for v in edge.verts])
 bridge_edges.append((a,b,corners))
vertices=[];indices=[];sections={};caps=0;source_exports={}
for old in keep:
 if old==0:continue
 bm=base.copy();group_layer=bm.faces.layers.int['native_bone'];cut_layer=bm.edges.layers.int['joint_cut'];bmesh.ops.delete(bm,geom=[f for f in bm.faces if f[group_layer]!=old],context='FACES');uv=bm.loops.layers.uv.active
 new=bmesh.ops.holes_fill(bm,edges=[e for e in bm.edges if e.is_boundary and e[cut_layer]],sides=0)['faces'];caps+=len(new)
 for face in new:
  for loop in face.loops:loop[uv].uv=cap_uv
 bmesh.ops.triangulate(bm,faces=list(bm.faces))
 for v in bm.verts:v.co=fitted(v.co,old)
 bm.normal_update();bm.verts.index_update();count=0;dedup={};source_layer=bm.verts.layers.int['source_vertex']
 for face in bm.faces:
  for loop in face.loops:
   p=loop.vert.co;n=loop.vert.normal;t=loop[uv].uv;key=(loop.vert.index,round(t.x,7),round(t.y,7))
   if key not in dedup:
    dedup[key]=len(vertices);vertices.append(dict(position=list(p),normal=list(n),uv=[t.x,1-t.y],joints=[remap[old],0,0,0],weights=[1,0,0,0]))
   source_exports[(old,loop.vert[source_layer],round(t.x,7),round(t.y,7))]=dedup[key]
   indices.append(dedup[key])
  count+=1
 sections[str(old)]=count;bm.free()
bridge_count=0
for a,b,corners in bridge_edges:
 sides=[]
 for old,points in ((a,corners[0]),(b,corners[1])):
  sides.append([source_exports[(old,ident,round(uv[0],7),round(uv[1],7))] for ident,uv in points])
 # Use the first cloth island's UVs on both rims, avoiding interpolation
 # across unrelated islands in the packed atlas.
 opposite=[]
 for ia,ib in zip(sides[0],sides[1]):
  v=dict(vertices[ib]);v['uv']=vertices[ia]['uv'];opposite.append(len(vertices));vertices.append(v)
 ia,ib=sides[0];ic,id=opposite
 indices.extend((ia,ib,id,ia,id,ic));bridge_count+=2
base.free()
# Bone-local format is explicit and cannot be accidentally used as player skin.
identity=[1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1]
export_bones=[dict(mesh=b['mesh'],parent=remap.get(raw_bones[keep[i]]['parent'],-1),position=b['position'],inverseBind=identity) for i,b in enumerate(bones)]
(output/'model.cvhd.json').write_text(json.dumps(dict(format=1,boneLocal=True,bones=export_bones,vertices=vertices,indices=indices),separators=(',',':')))
(output/'preparation.json').write_text(json.dumps(dict(source=source.name,triangles=len(indices)//3,vertices=len(vertices),nativeOwner='0x92/0xAF',sections=sections,jointCaps=caps,jointBridgeTriangles=bridge_count),indent=2))
print('Exported Malus',len(vertices),'vertices',len(indices)//3,'triangles; caps',caps,'sections',sections,'bridge triangles',bridge_count,flush=True)

# Keep the startup geometry cache in sync with this exported JSON.
sys.path.insert(0,str(Path(__file__).resolve().parent))
from prepare_hd_model_cache import prepare_cache
prepare_cache(output)
