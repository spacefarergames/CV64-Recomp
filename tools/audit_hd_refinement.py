"""Verify dump coverage, the additional Lite pass, and the packaged RTZ."""
import argparse
import json
from pathlib import Path
import zipfile
from hd_textures import atomic_json, png_size


def audit(root, archive=False):
    state=json.loads((root/'state.json').read_text())
    aliases=json.loads((root/'raw-view-aliases.json').read_text()) if (root/'raw-view-aliases.json').exists() else {}
    native={p.name[:16]:p for p in (root/'dump').glob('*.v5.png') if p.name[:16] not in aliases}
    metadata={p.name[:16] for pattern in ('*.v5.tile.json','*.v5.frame.json') for p in (root/'dump').glob(pattern)}
    unresolved=sorted(key for key in metadata if key not in aliases and key not in native)
    unmapped=sorted(set(native)-set(state))
    incomplete=[]
    bad_dimensions=[]
    missing=[]
    for key,entry in state.items():
        target=root/'pack'/entry['path']
        if not target.exists():missing.append(key);continue
        if entry.get('detailPass',1)!=2:incomplete.append(key);continue
        source=root/'pack'/entry['refinementSource']
        if not source.exists() or png_size(target)!=tuple(max(1,round(v*4*entry.get('resolutionScale',1))) for v in png_size(source)):
            bad_dimensions.append(key)
    result=dict(decoded_sources=len(native),legacy_raw_aliases=len(aliases),mapped=len(state),
                refined=len(state)-len(incomplete)-len(missing),unresolved_metadata=unresolved,
                unmapped=unmapped,incomplete=incomplete,missing=missing,bad_dimensions=bad_dimensions)
    if archive:
        with zipfile.ZipFile(root/'Castlevania64-HD.rtz') as pack:
            manifest=json.loads(pack.read('rt64.json'))
            packaged={entry['hashes']['rt64']:entry['path'] for entry in manifest['textures']}
            result['archive_mapping_matches']=packaged=={key:entry['path'] for key,entry in state.items()}
            result['archive_crc_failure']=pack.testzip()
            result['archive_entries']=len(manifest['textures'])
        result['archive_bytes']=(root/'Castlevania64-HD.rtz').stat().st_size
    result['passed']=not any((unresolved,unmapped,incomplete,missing,bad_dimensions)) and (not archive or (result['archive_mapping_matches'] and result['archive_crc_failure'] is None))
    return result


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root',type=Path,required=True)
    parser.add_argument('--archive',action='store_true')
    parser.add_argument('--output',type=Path,required=True)
    args=parser.parse_args()
    result=audit(args.root,args.archive)
    atomic_json(args.output,result)
    print(json.dumps({key:value if not isinstance(value,list) else len(value) for key,value in result.items()},indent=2))
    raise SystemExit(0 if result['passed'] else 1)
