"""Blender --background --python THIS -- GLB NATIVE_RIG NATIVE_DRAW_FOLDER OUTPUT.
Fit rigid skeletal sections to reviewed native bone geometry; retain the native club.
"""
import bpy,bmesh,json,sys,struct
from pathlib import Path
from mathutils import Vector,Matrix
import numpy as np

source,reference,draws,output=[Path(p).resolve() for p in sys.argv[sys.argv.index('--')+1:]]
output.mkdir(parents=True,exist_ok=True)
rig=json.loads(reference.read_text());raw=rig['bones']
assert rig['character']==0xae and len(raw)==18
keep=[i for i in range(18) if i!=11];remap={old:i for i,old in enumerate(keep)}
figure_bones={b['figure']:i for i,b in enumerate(raw)}
points={i:[] for i in keep};hashes=set()
for path in sorted(draws.glob('draw-*.txt')):
    groups={};vertices={};textures=[]
    for line in path.read_text().splitlines():
        q=line.split()
        if q[0]=='g':groups[int(q[1])]=int(q[2])
        elif q[0]=='v':
            tag=groups.get(int(q[2]),0);bone=figure_bones.get(tag&65535)
            vertices[int(q[1])]=bone if (tag>>16)&4095==0xae else None
            if vertices[int(q[1])] in points:points[bone].append(list(map(float,q[3:6])))
        elif q[0]=='c':textures=[]
        elif q[0]=='t':textures.append(q[3].zfill(16))
        elif q[0]=='f' and any(vertices.get(int(v)) in points for v in q[1:4]):hashes.update(textures)
bounds={i:(np.min(p,axis=0),np.max(p,axis=0)) for i,p in points.items() if p}
if any(i not in bounds for i in keep[1:]):raise ValueError('Missing native body geometry')

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=str(source))
for arm in [o for o in bpy.context.scene.objects if o.type=='ARMATURE']:
    arm.data.pose_position='REST';arm.animation_data_clear()
obj=max((o for o in bpy.context.scene.objects if o.type=='MESH'),key=lambda o:len(o.data.vertices));mesh=obj.data
mapping={'Hips':1,'Spine':2,'Spine1':2,'Spine2':2,'Neck':2,'Head':3,'HeadTop_End':3,'headfront':3,
         'LeftShoulder':2,'LeftArm':5,'LeftForeArm':6,'LeftHand':7,
         'RightShoulder':2,'RightArm':8,'RightForeArm':9,'RightHand':10,
         'LeftUpLeg':12,'LeftLeg':13,'LeftFoot':14,'LeftToeBase':14,
         'RightUpLeg':15,'RightLeg':16,'RightFoot':17,'RightToeBase':17}
mapped={g.index:mapping.get(g.name.split(':')[-1],2) for g in obj.vertex_groups}
regions={}
for v in mesh.vertices:
    p=obj.matrix_world@v.co;v.co=(p.x,p.z,-p.y)
    weights={}
    for g in v.groups:weights[mapped[g.group]]=weights.get(mapped[g.group],0)+g.weight
    regions[v.index]=max(weights,key=weights.get) if weights else 2
obj.matrix_world=Matrix.Identity(4);mesh.update()
head=[v.co for v in mesh.vertices if regions[v.index]==3]
head_low=min(p.y for p in head);head_height=max(p.y for p in head)-head_low
head_front=float(np.median([p.z for p in head]))
for v in mesh.vertices:
    if regions[v.index]==3 and v.co.y<head_low+head_height*.32 and v.co.z>head_front:regions[v.index]=4

blob=source.read_bytes();length=struct.unpack_from('<I',blob,12)[0];gltf=json.loads(blob[20:20+length]);start=20+length+8
material=gltf['materials'][0];texture=material['pbrMetallicRoughness']['baseColorTexture']['index']
image=gltf['images'][gltf['textures'][texture]['source']];view=gltf['bufferViews'][image['bufferView']]
data=blob[start+view.get('byteOffset',0):start+view.get('byteOffset',0)+view['byteLength']]
(output/'diffuse-source.png').write_bytes(data)
(output/'diffuse.png').write_bytes(data)
atlas=bpy.data.images.load(str(output/'diffuse.png'));tw,th=atlas.size
pixels=np.empty(tw*th*4,dtype=np.float32);atlas.pixels.foreach_get(pixels)
sample=pixels.reshape(th,tw,4)[::32,::32];error=np.sum((sample[:,:,:3]-.5)**2,axis=2)+(sample[:,:,3]<.9)*1000
iy,ix=np.unravel_index(np.argmin(error),error.shape);cap_uv=((ix*32+.5)/tw,(iy*32+.5)/th)

base=bmesh.new();base.from_mesh(mesh);layer=base.faces.layers.int.new('bone');cuts=base.edges.layers.int.new('cut')
for face in base.faces:
    votes={}
    for v in face.verts:votes[regions[v.index]]=votes.get(regions[v.index],0)+1
    face[layer]=max(votes,key=votes.get)
bmesh.ops.remove_doubles(base,verts=list(base.verts),dist=.00001)
for edge in base.edges:edge[cuts]=int(len(edge.link_faces)==2 and edge.link_faces[0][layer]!=edge.link_faces[1][layer])

def oriented(p,bone):
    x,y,z=p
    if bone in (1,12,13,15,16):return Vector((-y,-z,x))
    if bone==2:return Vector((y,z,x))
    if bone in (3,4,14,17):return Vector((z,-y,x))
    if bone in (5,6,7):return Vector((x,-z,y))
    if bone in (8,9,10):return Vector((-x,-z,-y))
    raise ValueError(bone)

vertices=[];indices=[];sections={};cap_count=0
for bone in keep[1:]:
    bm=base.copy();group=bm.faces.layers.int['bone'];cut=bm.edges.layers.int['cut']
    bmesh.ops.delete(bm,geom=[f for f in bm.faces if f[group]!=bone],context='FACES')
    if not bm.faces:raise ValueError('No source geometry for native bone '+str(bone))
    uv=bm.loops.layers.uv.active
    caps=bmesh.ops.holes_fill(bm,edges=[e for e in bm.edges if e.is_boundary and e[cut]],sides=0)['faces'];cap_count+=len(caps)
    for face in caps:
        for loop in face.loops:loop[uv].uv=cap_uv
    bmesh.ops.triangulate(bm,faces=list(bm.faces))
    for v in bm.verts:v.co=oriented(v.co,bone)
    coords=np.array([tuple(v.co) for v in bm.verts]);lo=coords.min(axis=0);hi=coords.max(axis=0)
    native_lo,native_hi=bounds[bone];span=np.maximum(hi-lo,.00001);target_span=np.maximum(native_hi-native_lo,1)
    scale=target_span/span
    if bone in (3,4):scale[:]=float(np.median(scale))
    else:
        transverse=float(scale[2]) if bone in (14,17) else float(np.mean(scale[1:]))
        scale[1:]=np.clip(transverse,scale[0]*.6,scale[0]*1.5)
    centre=(native_lo+native_hi)*.5
    if bone in (14,17):centre[1]=native_hi[1]-span[1]*scale[1]*.5
    for v in bm.verts:v.co=Vector(tuple(centre+(np.array(v.co)-(hi+lo)*.5)*scale))
    bm.normal_update();bm.verts.index_update();dedup={};first=len(indices)
    for face in bm.faces:
        for loop in face.loops:
            t=loop[uv].uv;key=(loop.vert.index,round(t.x,7),round(t.y,7))
            if key not in dedup:
                dedup[key]=len(vertices);vertices.append(dict(position=list(loop.vert.co),normal=list(loop.vert.normal),uv=[t.x,1-t.y],joints=[remap[bone],0,0,0],weights=[1,0,0,0]))
            indices.append(dedup[key])
    sections[str(bone)]=(len(indices)-first)//3;bm.free()
base.free()
identity=[1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1]
bones=[dict(mesh=raw[i]['mesh'],parent=remap.get(raw[i]['parent'],-1),position=raw[i]['position'],inverseBind=identity) for i in keep]
(output/'model.cvhd.json').write_text(json.dumps(dict(format=1,boneLocal=True,bones=bones,vertices=vertices,indices=indices),separators=(',',':')))
sys.path.insert(0,str(Path(__file__).resolve().parent))
from prepare_hd_model_cache import prepare_cache
prepare_cache(output)
profile=json.loads((Path(__file__).resolve().parent.parent/'assets/models/skeleton/palette.json').read_text())
samples=[]
from hd_textures import read_png_rgba
for key in hashes:
    path=Path(__file__).resolve().parent.parent/'build/hd-windows/hd/dump'/(key+'.v5.png')
    if path.exists():
        w,h,data=read_png_rgba(path);rgba=np.frombuffer(data,dtype=np.uint8).reshape(-1,4);valid=(rgba[:,3]>127)&(rgba[:,:3].max(axis=1)>12)
        if valid.any():samples.append(rgba[valid,:3])
if samples:profile['targetRGB']=np.percentile(np.concatenate(samples),profile['percentiles'],axis=0).tolist()
profile['referenceHashes']=sorted(hashes);profile['description']='Native Giant Ape Skeleton body albedo; native per-part lighting is retained.'
(output/'palette.json').write_text(json.dumps(profile,indent=2))
from match_skeleton_palette import match_palette
match_palette(output)
(output/'preparation.json').write_text(json.dumps(dict(source=source.name,nativeOwner='0xAE',nativeClubRetained=True,rigidSections=sections,jointCaps=cap_count,triangles=len(indices)//3,vertices=len(vertices),nativePaletteSamples=sum(len(x) for x in samples)),indent=2))
print('Skeleton Ape exported',len(vertices),'vertices;',len(indices)//3,'triangles;',sections,flush=True)
