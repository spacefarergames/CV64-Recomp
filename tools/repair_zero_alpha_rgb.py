"""Repair RGB lost while resizing native textures whose combiner ignores alpha."""
import argparse,hashlib,io,json,zipfile
from pathlib import Path
from PIL import Image
from resize_hd_pack import resize_texture
from hd_textures import atomic_json

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root',type=Path,required=True)
    parser.add_argument('--input-pack',type=Path,required=True)
    parser.add_argument('--output-pack',type=Path,required=True)
    parser.add_argument('--keys',type=Path,required=True)
    parser.add_argument('--report',type=Path,required=True)
    args=parser.parse_args();root=args.root;state=json.loads((root/'state.json').read_text())
    assert args.input_pack.resolve()!=args.output_pack.resolve()
    keys=set(json.loads(args.keys.read_text()));replacements={};details=[]
    with zipfile.ZipFile(args.input_pack) as source:
        manifest=json.loads(source.read('rt64.json'))
        for item in manifest['textures']:
            key=item['hashes']['rt64']
            if key not in keys:continue
            entry=state[key];original=root/'pack'/entry['resolutionSource'];native=root/'dump'/(key+'.v5.png')
            with Image.open(original) as im:
                if all(high==0 for low,high in im.convert('RGB').getextrema()):continue
            old_path=item['path']
            with Image.open(io.BytesIO(source.read(old_path))) as im:
                size=im.size
                if im.getchannel('A').getextrema()!=(0,0):continue
            fingerprint=hashlib.sha256(original.read_bytes()+b'preserve-zero-alpha-rgb-v1').hexdigest()[:16]
            relative='textures/'+key+'.'+fingerprint+'.rgb-retained.png';target=root/'pack'/relative
            resize_texture(original,native,target,size,entry.get('alphaPolicy')==2)
            with Image.open(target) as im:
                assert im.getchannel('A').getextrema()==(0,0)
                assert any(high>0 for low,high in im.convert('RGB').getextrema())
            replacements[old_path]=(relative,target);item['path']=relative
            state[key]={**entry,'path':relative,'zeroAlphaRgbPolicy':1}
            details.append({'hash':key,'path':relative,'size':list(size)})
        args.output_pack.parent.mkdir(parents=True,exist_ok=True)
        temporary=args.output_pack.with_name(args.output_pack.name+'.tmp')
        with zipfile.ZipFile(temporary,'w',zipfile.ZIP_DEFLATED,compresslevel=3,allowZip64=True) as target:
            for index,name in enumerate(source.namelist()):
                if name=='rt64.json':continue
                if name in replacements:
                    new_name,path=replacements[name];target.write(path,new_name)
                else:target.writestr(name,source.read(name))
                if index%2000==0:print('Archive entries:',index,flush=True)
            target.writestr('rt64.json',json.dumps(manifest,separators=(',',':')))
        with zipfile.ZipFile(temporary) as archive:assert archive.testzip() is None
        temporary.replace(args.output_pack)
    atomic_json(root/'state.json',state)
    live=json.loads((root/'pack/rt64.json').read_text())
    for item in live['textures']:
        if item['hashes']['rt64'] in {d['hash'] for d in details}:item['path']=state[item['hashes']['rt64']]['path']
    atomic_json(root/'pack/rt64.json',live)
    report={'state':'passed','textures':len(manifest['textures']),'zero_alpha_rgb_repaired':len(details),'repaired':details,'archive_crc':'passed','archive_bytes':args.output_pack.stat().st_size}
    args.report.write_text(json.dumps(report,indent=2));print('Repaired',len(details),'textures; pack',report['archive_bytes'],'bytes',flush=True)

if __name__=='__main__':main()
