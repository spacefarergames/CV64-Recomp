"""Stage a clean Windows player distribution, rejecting embedded-ROM executables."""
import argparse
import json
from pathlib import Path
import shutil
import struct
import re


def resource_names(executable):
    data=Path(executable).read_bytes()
    if data[:2]!=b'MZ':raise ValueError('Not a Windows executable')
    pe=struct.unpack_from('<I',data,60)[0]
    if data[pe:pe+4]!=b'PE\0\0':raise ValueError('Invalid PE header')
    sections=struct.unpack_from('<H',data,pe+6)[0]
    optional=pe+24;size=struct.unpack_from('<H',data,pe+20)[0]
    magic=struct.unpack_from('<H',data,optional)[0]
    directory=optional+(112 if magic==0x20b else 96)
    rva=struct.unpack_from('<I',data,directory+16)[0]
    if not rva:return []
    base=None
    for i in range(sections):
        header=optional+size+i*40
        virtual_size,address,raw_size,offset=struct.unpack_from('<IIII',data,header+8)
        if address<=rva<address+max(virtual_size,raw_size):base=offset+rva-address;break
    if base is None:raise ValueError('Unmapped resource directory')
    names=[]
    def visit(relative,depth=0):
        if depth>8:raise ValueError('Invalid resource recursion')
        location=base+relative
        named,ids=struct.unpack_from('<HH',data,location+12)
        for i in range(named+ids):
            name,target=struct.unpack_from('<II',data,location+16+i*8)
            if name&0x80000000:
                at=base+(name&0x7fffffff);length=struct.unpack_from('<H',data,at)[0]
                names.append(data[at+2:at+2+length*2].decode('utf-16le'))
            if target&0x80000000:visit(target&0x7fffffff,depth+1)
    visit(0)
    return names


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--game-directory',type=Path,required=True)
    parser.add_argument('--destination',type=Path,required=True)
    parser.add_argument('--texture-pack',type=Path)
    args=parser.parse_args();root=Path(__file__).resolve().parent.parent
    version=re.search(r'version_string\s*=\s*"([^"]+)"',(root/'src/main/main.cpp').read_text(encoding='utf-8')).group(1)
    game=args.game_directory.resolve();dest=args.destination.resolve()
    if dest.exists() and any(dest.iterdir()):raise ValueError('Use a fresh release staging folder')
    names=resource_names(game/'CV64Recompiled.exe')
    if 'CV64_ROM' in names:raise ValueError('Public package must not embed a ROM')
    dest.mkdir(parents=True,exist_ok=True)
    for name in ['CV64Recompiled.exe','dxcompiler.dll','dxil.dll','SDL2.dll','recompcontrollerdb.txt']:
        shutil.copy2(game/name,dest/name)
    shutil.copytree(root/'assets',dest/'assets',ignore=shutil.ignore_patterns('diffuse-source.png','__pycache__'))
    for name in ['python','upscayl']:
        shutil.copytree(game/name,dest/name,ignore=shutil.ignore_patterns('__pycache__','*.log'))
    model_names={p.name for p in (dest/'upscayl/models').iterdir() if p.is_file()}
    if model_names!={'upscayl-lite-4x.bin','upscayl-lite-4x.param'}:
        raise ValueError('Only Upscayl Lite may be bundled')
    (dest/'tools').mkdir();shutil.copy2(root/'tools/hd_textures.py',dest/'tools/hd_textures.py')
    for name in ['README.md','COPYING','RELEASE-NOTICE.md','THIRD_PARTY_NOTICES.md','recomplauncher.json','mods.default.json']:
        shutil.copy2(root/name,dest/name)
    shutil.copytree(root/'third_party_licenses',dest/'third_party_licenses')
    shutil.copytree(root/'docs',dest/'docs')
    (dest/'portable.txt').touch();(dest/'mods').mkdir();(dest/'hd').mkdir()
    for name in ['materials.json','material-overrides.json']:
        source=game/'hd'/name
        if source.exists():shutil.copy2(source,dest/'hd'/name)
    texture_pack=args.texture_pack or game/'hd/Castlevania64-HD.rtz'
    if not texture_pack.is_file():raise ValueError('Build the RTZ pack or provide --texture-pack before packaging')
    shutil.copy2(texture_pack,dest/'mods/Castlevania64-HD.rtz')
    # Runtime reads the bundled baseline automatically. Never ship player settings:
    # a launcher update would otherwise replace their mod order/preferences.
    (dest/'Launch Castlevania 64 HD Recomp.cmd').write_text('@echo off\ncd /d "%~dp0"\nstart "" "%~dp0CV64Recompiled.exe" %*\n',encoding='ascii')
    (dest/'release.json').write_text(json.dumps({'name':'Castlevania 64 HD Recomp','version':version,'source':'https://github.com/spacefarergames/CV64-Recomp/tree/v'+version,'rom_included':False,'upscaler':'upscayl-lite-4x'},indent=2))
    manifest=json.loads((dest/'recomplauncher.json').read_text(encoding='utf-8'))
    assert (dest/manifest['start']['program'][0]).is_file()
    assert (dest/manifest['prepare']['program'][0]).is_file()
    forbidden=[p for p in dest.rglob('*') if p.is_file() and p.suffix.lower() in {'.z64','.n64','.v64','.rom','.eep','.sra','.fla','.mpk'}]
    if forbidden:raise ValueError('Unexpected game/save data in release')
    print('Clean player package staged:',dest)
    print('PE resource names:',names)


if __name__=='__main__':main()
