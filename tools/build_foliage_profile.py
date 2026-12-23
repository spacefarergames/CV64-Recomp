"""Build a complete material profile from every current HD-pack entry, off-line."""
import argparse,collections,json
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from PIL import Image,ImageDraw
from hd_textures import classify_material,atomic_json

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root',type=Path,required=True)
    parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--review',type=Path,required=True)
    parser.add_argument('--workers',type=int,default=8)
    args=parser.parse_args();root=args.root;args.review.mkdir(parents=True,exist_ok=True)
    manifest=json.loads((root/'pack/rt64.json').read_text());entries=manifest['textures']
    old=json.loads((root/'materials.json').read_text())
    curated=json.loads(Path('assets/hd-material-overrides.json').read_text())
    def inspect(item):
        key=item['hashes']['rt64'];path=root/'pack'/item['path']
        with Image.open(path) as source:
            original_size=source.size
            # Analyze a bounded view, never enlarge thumbnails back onto the GPU.
            image=source.convert('RGBA');image.thumbnail((64,64),Image.Resampling.BOX)
            pixels=image.tobytes();kind=classify_material(image.width,image.height,pixels)
            # Larger framebuffer/title sheets are never environment surfaces.
            native=root/'dump'/(key+'.v5.png')
            if native.exists():
                with Image.open(native) as reference:
                    if min(reference.size)<16 or max(reference.size)>128:kind='none'
        fallback=old.get(key,'none')
        if kind=='none' and fallback in ('turf','leaves','tree'):kind=fallback
        return key,curated.get(key,kind),kind,image,original_size
    profile={};changes=[];counts=collections.Counter();failures=[];candidates=[]
    with ThreadPoolExecutor(max_workers=max(1,min(args.workers,16))) as pool:
        for index,result in enumerate(pool.map(inspect,entries),1):
            key,kind,automatic,image,size=result;profile[key]=kind;counts[kind]+=1
            if kind!=old.get(key,'none') and kind in ('turf','leaves','tree'):
                changes.append({'hash':key,'kind':kind,'old':old.get(key,'none'),'size':list(size)});candidates.append((key,kind,image.copy()))
            if index%1000==0:print('Foliage profile:',index,'/',len(entries),flush=True)
    atomic_json(args.output,profile)
    (args.review/'candidates.json').write_text(json.dumps(changes,indent=2))
    for start in range(0,len(candidates),96):
        group=candidates[start:start+96];sheet=Image.new('RGB',(960,((len(group)+7)//8)*104),'#24282e');draw=ImageDraw.Draw(sheet)
        for i,(key,kind,image) in enumerate(group):
            x=i%8*120;y=i//8*104;image.thumbnail((90,70));sheet.paste(image,(x+15,y),image.getchannel('A'));draw.text((x+2,y+72),str(start+i)+' '+kind,fill='white');draw.text((x+2,y+86),key[:14],fill='white')
        sheet.save(args.review/('candidates-'+str(start//96)+'.jpg'),quality=95)
    report={'entries':len(profile),'counts':dict(counts),'candidate_changes':len(changes),'source':'complete current HD pack','reviewed_overrides':len(curated)}
    (args.review/'summary.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2),flush=True)

if __name__=='__main__':main()
