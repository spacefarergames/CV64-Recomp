"""Apply one resumable Upscayl Lite 4x pass to the committed HD pack, then rebuild its RTZ."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import time
import zipfile

import numpy as np
from PIL import Image
from hd_textures import Worker, atomic_json, png_size, process_running


def restore_coverage(source, target, smooth):
    with Image.open(source) as image:
        original=np.asarray(image.convert("RGBA"))
    with Image.open(target) as image:
        output=np.array(image.convert("RGBA"))
    height,width=original.shape[:2]
    if output.shape[:2]!=(height*4,width*4):
        raise ValueError("Upscayl output is not exactly 4x the existing HD source")
    coverage=original[:,:,3]
    if smooth and int(coverage.min())!=int(coverage.max()):
        # Match the existing HUD edge-donor policy, vectorized per source texel.
        padded=np.pad(coverage,1,mode="edge")
        best=np.full((height,width),-1,dtype=np.int16)
        donor_x=np.zeros((height,width),dtype=np.int8)
        donor_y=np.zeros((height,width),dtype=np.int8)
        best_rank=np.full((height,width),-100,dtype=np.int16)
        for dy in (-1,0,1):
            for dx in (-1,0,1):
                value=padded[1+dy:1+dy+height,1+dx:1+dx+width].astype(np.int16)
                rank=-(dx*dx+dy*dy)*16-((dy+1)*3+(dx+1))
                choose=(value>best)|((value==best)&(rank>best_rank))
                best[choose]=value[choose];best_rank[choose]=rank
                donor_x[choose]=dx;donor_y[choose]=dy
        use=(coverage<128)&(best>=128)
        ys,xs=np.indices((height,width))
        sx=np.clip((xs+donor_x)*4+2,0,width*4-1)
        sy=np.clip((ys+donor_y)*4+2,0,height*4-1)
        colors=output[sy,sx,:3].repeat(4,axis=0).repeat(4,axis=1)
        mask=use.repeat(4,axis=0).repeat(4,axis=1)
        output[:,:,:3][mask]=colors[mask]
    mode=Image.Resampling.BILINEAR if smooth else Image.Resampling.NEAREST
    output[:,:,3]=np.asarray(Image.fromarray(coverage).resize((width*4,height*4),mode))
    Image.fromarray(output).save(target,compress_level=3)


def active_game(root):
    for marker in root.glob("session-*.pid"):
        try:
            if process_running(int(marker.read_text())):
                return True
        except (OSError,ValueError):
            continue
    return False


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root",type=Path,required=True)
    parser.add_argument("--binary",type=Path,required=True)
    parser.add_argument("--models",type=Path,required=True)
    parser.add_argument("--batch-size",type=int,default=128)
    parser.add_argument("--tile",type=int,default=128)
    parser.add_argument("--jobs",default="1:1:1")
    parser.add_argument("--restore-workers",type=int,default=1)
    args=parser.parse_args()
    root=args.root.resolve();pack=root/"pack"
    job=root/"refine-lite-pass-2";job.mkdir(exist_ok=True)
    status_path=job/"progress.json"
    lock=(root/"worker.lock").open("a+")
    if os.name=="nt":
        import msvcrt
        if os.fstat(lock.fileno()).st_size==0:lock.write("0");lock.flush()
        while True:
            try:
                lock.seek(0);msvcrt.locking(lock.fileno(),msvcrt.LK_NBLCK,1);break
            except OSError:
                time.sleep(1)
    worker=Worker(root,args.binary,args.models,"upscayl-lite-4x")
    # The resumable job owns its pause policy below. A temporary test game's
    # AfterPlay setting must not make Worker.scan stop halfway through the dump.
    worker.is_playing=lambda:False
    # Reuse material classifications only for captures older than their cache.
    # New or changed captures still take the ordinary classification path.
    material_file=root/'materials.json'
    if material_file.exists():
        try:
            worker.materials=json.loads(material_file.read_text())
            cached_at=material_file.stat().st_mtime_ns
            for source in worker.dump.glob('*.v5.png'):
                stamp=source.stat().st_mtime_ns
                if source.name[:16] in worker.materials and stamp<=cached_at:
                    worker.material_stamps[source.name]=stamp
        except (OSError,ValueError):pass
    def run_lite_pausing(command,**kwargs):
        # Only our own temporary Upscayl batch is stopped. No unfinished output
        # is published, and the complete batch retries after the game closes.
        timeout=kwargs.pop("timeout",None)
        while True:
            while active_game(root) or (job/"pause").exists():
                time.sleep(.25)
            process=subprocess.Popen(command,**kwargs)
            started=time.monotonic()
            interrupted=False
            while process.poll() is None:
                if active_game(root) or (job/"pause").exists():
                    process.terminate();process.wait();interrupted=True
                    print("Refine HD: paused GPU batch for the running game",flush=True)
                    break
                if timeout and time.monotonic()-started>timeout:
                    process.terminate();process.wait();raise subprocess.TimeoutExpired(command,timeout)
                time.sleep(.25)
            if not interrupted:return subprocess.CompletedProcess(command,process.returncode)
    worker.run_upscayl=run_lite_pausing
    worker.offline_batch_size=128
    while active_game(root) or (job/"pause").exists():
        atomic_json(status_path,{"state":"paused-for-game-or-tests","model":"upscayl-lite-4x","completed":0,"updated":time.time()});time.sleep(1)
    print("Refine HD: processing newly dumped scene textures before the detail pass",flush=True)
    atomic_json(status_path,{"state":"upscaling-new-scene-captures","model":"upscayl-lite-4x","updated":time.time()})
    worker.scan(force=True)
    native={p.name[:16] for p in worker.dump.glob('*.v5.png') if p.name[:16] not in worker.raw_aliases}
    unmapped=native-set(worker.state)
    if unmapped:
        atomic_json(status_path,{"state":"failed","error":f"{len(unmapped)} dump sources still need the first Lite pass","updated":time.time()})
        raise RuntimeError('First-pass dump coverage is incomplete; restart to retry the remaining captures')
    snapshot=job/"source-manifest.json"
    if not snapshot.exists():
        atomic_json(snapshot,json.loads((pack/"rt64.json").read_text()))
        atomic_json(job/"source-state.json",worker.state)
    source_manifest=json.loads(snapshot.read_text())
    sources={texture["hashes"]["rt64"]:texture for texture in source_manifest["textures"]}
    for texture in json.loads((pack/"rt64.json").read_text())["textures"]:
        key=texture["hashes"]["rt64"]
        if key not in sources or worker.state[key].get("detailPass",1)<2:sources[key]=texture
    source_manifest["textures"]=list(sources.values())
    atomic_json(snapshot,source_manifest)
    entries=source_manifest["textures"]
    model=hashlib.sha256()
    for path in (args.binary,args.models/"upscayl-lite-4x.param",args.models/"upscayl-lite-4x.bin"):
        model.update(path.read_bytes())
    model_key=model.digest()
    def plan_texture(texture):
        key=texture["hashes"]["rt64"];source=pack/texture["path"]
        entry=worker.state.get(key)
        if entry is None:raise ValueError(f"Missing committed state for {key}")
        digest=hashlib.sha256(source.read_bytes()+model_key+b"lite-existing-hd-pass2-coverage1").hexdigest()
        relative=f"textures/{key}.{digest[:16]}.lite-pass2.png"
        target=pack/relative
        if entry.get("refinementFingerprint")==digest and target.exists() and png_size(target)==tuple(v*4 for v in png_size(source)):
            return None
        return (key,source,digest,relative,entry.get("alphaPolicy",1)==2)
    pending=[];done=0
    with ThreadPoolExecutor(max_workers=4) as planning:
        for entry in planning.map(plan_texture,entries):
            if entry is None:done+=1
            else:pending.append(entry)
    total=len(entries)
    def status(state,error=None):
        atomic_json(status_path,{"state":state,"model":"upscayl-lite-4x","input":"already-upscaled HD pack","scale":4,"total":total,"completed":done,"remaining":total-done,"updated":time.time(),"error":error})
    status("running")
    print(f"Refine HD: {total} textures; {done} already complete; Upscayl Lite 4x",flush=True)
    for begin in range(0,len(pending),max(1,args.batch_size)):
        while active_game(root) or (job/"pause").exists():
            status("paused-for-game-or-tests");time.sleep(1)
        batch=pending[begin:begin+max(1,args.batch_size)]
        with tempfile.TemporaryDirectory(prefix="batch-",dir=job) as temp:
            inputs=Path(temp)/"input";outputs=Path(temp)/"output";inputs.mkdir();outputs.mkdir()
            for key,source,*_ in batch:shutil.copy2(source,inputs/f"{key}.png")
            command=[str(args.binary),"-i",str(inputs),"-o",str(outputs),"-m",str(args.models),"-n","upscayl-lite-4x","-s","4","-t",str(args.tile),"-j",args.jobs,"-f","png"]
            with (job/"upscayl.log").open("a",encoding="utf-8") as log:
                result=run_lite_pausing(command,stdout=log,stderr=log,creationflags=subprocess.BELOW_NORMAL_PRIORITY_CLASS if os.name=="nt" else 0)
            if result.returncode:
                status("failed",f"Upscayl exit {result.returncode}");raise RuntimeError("Upscayl Lite failed; original mappings and completed batches retained")
            def prepare_output(item):
                key,source,digest,relative,smooth=item
                output=outputs/f"{key}.png"
                restore_coverage(source,output,smooth)
                output.replace(pack/relative)
                return item
            # PNG encoding and coverage restoration run in parallel, bounded by
            # output pixel count. A large atlas always runs alone.
            restore_count=max(1,min(8,args.restore_workers))
            with ThreadPoolExecutor(max_workers=restore_count) as restoring:
                group=[];pixels=0
                def publish_group(items):
                    nonlocal done
                    for key,source,digest,relative,smooth in restoring.map(prepare_output,items):
                        worker.state[key]={**worker.state[key],"path":relative,"detailPass":2,"refinementSource":str(source.relative_to(pack)).replace("\\","/"),"refinementFingerprint":digest}
                        worker.dirty=True;done+=1
                for item in batch:
                    width,height=png_size(item[1]);area=width*height*16
                    if group and (len(group)>=restore_count or pixels+area>32*1024*1024):
                        publish_group(group);group=[];pixels=0
                    group.append(item);pixels+=area
                if group:publish_group(group)
            if not worker.commit():raise RuntimeError("Could not commit texture batch; retry later")
            status("running");print(f"Refine HD: {done}/{total}",flush=True)
    status("packing")
    worker.bundle()
    with zipfile.ZipFile(root/"Castlevania64-HD.rtz") as archive:
        manifest=json.loads(archive.read("rt64.json"))
        if len(manifest["textures"])!=len(worker.state) or archive.testzip() is not None:
            raise ValueError("RTZ integrity verification failed")
    status("complete")
    print(f"Refine HD complete: {done} textures; RTZ CRC and manifest verified",flush=True)
    return 0


if __name__=="__main__":
    raise SystemExit(main())
