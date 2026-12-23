"""Resumably reduce committed texture dimensions, retain alpha and rebuild a compressed RTZ."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import io
import json
import os
from pathlib import Path
import tempfile
import time
import zipfile
from PIL import Image
from hd_textures import Worker,atomic_json,png_size,process_running


def resize_texture(source, native, target, size, smooth):
    with Image.open(source) as image:
        rgba=image.convert('RGBA')
        # Some opaque native combiners intentionally ignore texture alpha.
        # Pillow premultiplies RGBA while resizing and would erase all RGB
        # when that unused alpha is zero (Reinhardt's red scarf is one case).
        if rgba.getchannel('A').getextrema()==(0,0):
            reduced=rgba.convert('RGB').resize(size,Image.Resampling.LANCZOS).convert('RGBA')
        else:
            reduced=rgba.resize(size,Image.Resampling.LANCZOS)
    with Image.open(native) as image:
        coverage=image.convert('RGBA').getchannel('A').resize(size,Image.Resampling.BILINEAR if smooth else Image.Resampling.NEAREST)
    reduced.putalpha(coverage)
    reduced.save(target,compress_level=3)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root',type=Path,required=True)
    parser.add_argument('--binary',type=Path,required=True)
    parser.add_argument('--models',type=Path,required=True)
    parser.add_argument('--factor',type=float,default=.7)
    parser.add_argument('--workers',type=int,default=3)
    parser.add_argument('--batch-size',type=int,default=128)
    args=parser.parse_args()
    if not 0<args.factor<1:parser.error('factor must be between zero and one')
    root=args.root.resolve();pack=root/'pack';job=root/f'resize-{round(args.factor*100)}';job.mkdir(exist_ok=True)
    lock=(root/'worker.lock').open('a+')
    if os.name=='nt':
        import msvcrt
        if os.fstat(lock.fileno()).st_size==0:lock.write('0');lock.flush()
        while True:
            try:lock.seek(0);msvcrt.locking(lock.fileno(),msvcrt.LK_NBLCK,1);break
            except OSError:time.sleep(.5)
    worker=Worker(root,args.binary,args.models,'upscayl-lite-4x')
    snapshot=job/'source-state.json'
    if not snapshot.exists():atomic_json(snapshot,worker.state)
    sources=json.loads(snapshot.read_text())
    # Captures completed after the first snapshot join the same resumable job.
    # Retain the original inputs for existing keys so a resume cannot resize twice.
    added=False
    for key,entry in worker.state.items():
        if key not in sources:
            source=dict(entry)
            if entry.get('resolutionScale')==args.factor and entry.get('resolutionSource'):
                source['path']=entry['resolutionSource'];source['resolutionScale']=1
            sources[key]=source;added=True
    if added:atomic_json(snapshot,sources)
    baseline=job/'baseline.json'
    if not baseline.exists():atomic_json(baseline,{'archive_bytes':(root/'Castlevania64-HD.rtz').stat().st_size})
    old_archive=json.loads(baseline.read_text())['archive_bytes']
    total=len(sources);done=0;input_pixels=0;output_pixels=0
    def status(state):atomic_json(job/'progress.json',dict(state=state,total=total,completed=done,remaining=total-done,factor=args.factor,input_pixels=input_pixels,output_pixels=output_pixels,archive_before_bytes=old_archive,updated=time.time()))
    def playing():
        for marker in root.glob('session-*.pid'):
            try:
                if process_running(int(marker.read_text())):return True
            except (OSError,ValueError):pass
        return False
    def wait():
        while playing() or (job/'pause').exists():status('paused-for-game');time.sleep(.5)
    def prepare(item,temporary):
        key,entry=item;source=pack/entry['path'];current=worker.state[key]
        # Published paths are content-versioned and immutable. A resumed pass only
        # needs the small PNG header for textures already committed from this input.
        original=current.get('resolutionOriginalSize')
        if current.get('resolutionSource')==entry['path'] and current.get('resolutionScale')==args.factor and original:
            width,height=original;size=(max(1,round(width*args.factor)),max(1,round(height*args.factor)))
            if (pack/current['path']).exists() and png_size(pack/current['path'])==size:
                return key,None,None,width*height,size[0]*size[1]
        data=source.read_bytes()
        with Image.open(io.BytesIO(data)) as image:width,height=image.size
        size=(max(1,round(width*args.factor)),max(1,round(height*args.factor)))
        fingerprint=hashlib.sha256(data+f'Lanczos-native-coverage1:{args.factor}'.encode()).hexdigest()
        relative=f'textures/{key}.{fingerprint[:16]}.size{round(args.factor*100)}.png'
        current=worker.state[key]
        if current.get('resolutionFingerprint')==fingerprint and (pack/relative).exists() and png_size(pack/relative)==size:
            return key,None,None,width*height,size[0]*size[1]
        target=temporary/(key+'.png')
        resize_texture(source,worker.dump/(key+'.v5.png'),target,size,current.get('alphaPolicy',1)==2)
        updated={**current,'path':relative,'resolutionSource':entry['path'],'resolutionOriginalSize':[width,height],
                 'resolutionScale':entry.get('resolutionScale',1)*args.factor,'resolutionFingerprint':fingerprint}
        return key,updated,target,width*height,size[0]*size[1]
    entries=list(sources.items());status('running')
    workers=max(1,min(6,args.workers))
    with ThreadPoolExecutor(max_workers=workers) as pool:
        for first in range(0,total,max(1,args.batch_size)):
            wait();batch=entries[first:first+max(1,args.batch_size)]
            with tempfile.TemporaryDirectory(prefix='batch-',dir=job) as directory:
                results=[];group=[];pixels=0
                def flush():
                    if group:results.extend(pool.map(lambda item:prepare(item,Path(directory)),group))
                for item in batch:
                    with Image.open(pack/item[1]['path']) as image:area=image.width*image.height
                    if group and (len(group)>=workers or pixels+area>16*1024*1024):flush();group=[];pixels=0;wait()
                    group.append(item);pixels+=area
                flush()
                for key,entry,temporary,old_pixels,new_pixels in results:
                    if entry is not None:temporary.replace(pack/entry['path']);worker.state[key]=entry;worker.dirty=True
                    done+=1;input_pixels+=old_pixels;output_pixels+=new_pixels
                if not worker.commit():raise RuntimeError('Texture publication deferred; restart to resume')
            status('running');print(f'Resize HD: {done}/{total}',flush=True)
    wait();status('packing');worker.bundle()
    with zipfile.ZipFile(root/'Castlevania64-HD.rtz') as archive:
        if archive.testzip() is not None:raise ValueError('Compressed RTZ CRC failed')
    status('complete');report=json.loads((job/'progress.json').read_text());report['archive_after_bytes']=(root/'Castlevania64-HD.rtz').stat().st_size;report['archive_reduction_percent']=100*(1-report['archive_after_bytes']/old_archive)
    atomic_json(job/'progress.json',report);print(json.dumps(report,indent=2),flush=True)
    return 0


if __name__=='__main__':raise SystemExit(main())
