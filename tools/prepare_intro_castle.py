"""Blender: supplied castle GLB -> native intro castle coordinates."""
import bpy,sys,json,struct
from pathlib import Path
from mathutils import Matrix,Vector
source,output=[Path(x).resolve() for x in sys.argv[sys.argv.index('--')+1:]];output.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True);bpy.ops.import_scene.gltf(filepath=str(source));obj=max((o for o in bpy.context.scene.objects if o.type=='MESH'),key=lambda o:len(o.data.vertices));mesh=obj.data
for v in mesh.vertices:
 p=obj.matrix_world@v.co;v.co=(p.x,p.z,-p.y)
obj.matrix_world=Matrix.Identity(4);low=[min(v.co[k] for v in mesh.vertices) for k in range(3)];high=[max(v.co[k] for v in mesh.vertices) for k in range(3)];scale=158/(high[1]-low[1]);center=[(a+b)/2 for a,b in zip(low,high)]
for v in mesh.vertices:v.co=((v.co.x-center[0])*scale+44,(v.co.y-low[1])*scale-76,(v.co.z-center[2])*scale+2.5)
mesh.update();mesh.calc_loop_triangles();uv=mesh.uv_layers.active.data;vertices=[];indices=[];lookup={}
for tri in mesh.loop_triangles:
 for loop_index in tri.loops:
  loop=mesh.loops[loop_index];v=mesh.vertices[loop.vertex_index];t=uv[loop_index].uv;key=(loop.vertex_index,round(t.x,7),round(t.y,7))
  if key not in lookup:lookup[key]=len(vertices);vertices.append(dict(position=list(v.co),normal=list(v.normal),uv=[t.x,1-t.y],joints=[1,0,0,0],weights=[1,0,0,0]))
  indices.append(lookup[key])
identity=[1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1];bones=[dict(mesh=i,parent=i-1,position=[0,0,0],inverseBind=identity) for i in range(2)]
(output/'model.cvhd.json').write_text(json.dumps(dict(format=1,boneLocal=True,bones=bones,vertices=vertices,indices=indices),separators=(',',':')))
blob=source.read_bytes();length=struct.unpack_from('<I',blob,12)[0];gltf=json.loads(blob[20:20+length]);start=20+length+8;material=gltf['materials'][0];image=gltf['images'][gltf['textures'][material['pbrMetallicRoughness']['baseColorTexture']['index']]['source']];view=gltf['bufferViews'][image['bufferView']];offset=start+view.get('byteOffset',0);(output/'diffuse.png').write_bytes(blob[offset:offset+view['byteLength']])
(output/'preparation.json').write_text(json.dumps(dict(source=source.name,triangles=len(indices)//3,vertices=len(vertices),nativeDisplayList='0x0600fc70',nativeAsset='0x69',fitScale=scale,targetFloor=-76,targetHeight=158),indent=2));print('Castle exported',len(vertices),len(indices)//3)

# Keep the startup geometry cache in sync with this exported JSON.
sys.path.insert(0,str(Path(__file__).resolve().parent))
from prepare_hd_model_cache import prepare_cache
prepare_cache(output)
