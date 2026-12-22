"""Prepare mipmapped BC3 actor atlases off-line; runtime keeps PNG as a fallback."""
from pathlib import Path
import io,struct,sys
from PIL import Image
import argparse
parser=argparse.ArgumentParser(description="Build GPU-ready actor texture mip chains")
parser.add_argument("--texture",default="diffuse")
parser.add_argument("directories",nargs="+",type=Path)
args=parser.parse_args()
if not args.texture.replace("-", "").isalnum():parser.error("Invalid texture basename")
for directory in args.directories:
    image=Image.open(directory/(args.texture+'.png')).convert('RGBA');levels=[]
    while True:
        encoded=io.BytesIO();image.save(encoded,format='DDS',pixel_format='DXT5');data=encoded.getvalue();levels.append(data)
        if image.size==(1,1):break
        image=image.resize((max(1,image.width//2),max(1,image.height//2)),Image.Resampling.LANCZOS)
    header=bytearray(levels[0][:128]);flags=struct.unpack_from('<I',header,8)[0]|0x20000;struct.pack_into('<I',header,8,flags);struct.pack_into('<I',header,28,len(levels));struct.pack_into('<I',header,108,0x1000|0x8|0x400000)
    result=bytes(header)+b''.join(x[128:] for x in levels);(directory/(args.texture+'.dds')).write_bytes(result)
    fingerprint=14695981039346656037
    for value in (directory/(args.texture+'.png')).read_bytes():fingerprint=((fingerprint^value)*1099511628211)&0xffffffffffffffff
    (directory/(args.texture+'.dds.source')).write_text(f'{fingerprint:016x}')
    print(directory,len(levels),'mips',len(result),'bytes')
