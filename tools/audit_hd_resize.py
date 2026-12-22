"""Verify resized texture dimensions, native alpha samples and the compressed RTZ."""
import argparse
import json
from pathlib import Path
import zipfile
from PIL import Image


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root',type=Path,required=True)
    parser.add_argument('--output',type=Path,required=True)
    args=parser.parse_args();root=args.root;state=json.loads((root/'state.json').read_text())
    manifest=json.loads((root/'pack/rt64.json').read_text())
    mapping={item['hashes']['rt64']:item['path'] for item in manifest['textures']}
    assert mapping=={key:item['path'] for key,item in state.items()},'Manifest/state mismatch'
    alpha_checked=0
    keys=sorted(state)
    for index,key in enumerate(keys):
        entry=state[key];assert entry.get('resolutionScale')==.7,(key,'unresized')
        size=tuple(max(1,round(x*.7)) for x in entry['resolutionOriginalSize'])
        with Image.open(root/'pack'/entry['path']) as image:
            assert image.size==size,(key,image.size,size)
            if index%max(1,len(keys)//48)==0:
                actual=image.convert('RGBA').getchannel('A')
                with Image.open(root/'dump'/(key+'.v5.png')) as native:
                    expected=native.convert('RGBA').getchannel('A').resize(size,Image.Resampling.BILINEAR if entry.get('alphaPolicy')==2 else Image.Resampling.NEAREST)
                assert actual.tobytes()==expected.tobytes(),(key,'alpha mismatch')
                alpha_checked+=1
    archive=root/'Castlevania64-HD.rtz'
    with zipfile.ZipFile(archive) as z:
        assert json.loads(z.read('rt64.json'))==manifest,'RTZ manifest mismatch'
        assert set(z.namelist())=={'rt64.json',*mapping.values()},'RTZ entry mismatch'
        assert all(item.compress_type==zipfile.ZIP_DEFLATED for item in z.infolist()),'Non-Deflate entry'
        assert z.testzip() is None,'RTZ CRC failure'
    report=dict(state='passed',texture_count=len(state),dimensions_checked=len(state),native_alpha_samples=alpha_checked,
                refinement_pass_2=sum(entry.get('detailPass')==2 for entry in state.values()),scale=.7,
                archive_bytes=archive.stat().st_size,compression='Deflate',archive_crc='passed',manifest_state_equal=True)
    args.output.write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))


if __name__=='__main__':main()
