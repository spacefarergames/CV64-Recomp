"""Prepare the supplied publisher artwork using Upscayl Lite and native fade anchors."""
import argparse
import json
from pathlib import Path
import subprocess
import numpy as np
from PIL import Image
from prepare_hd_model_cache import prepare_cache


def prepare(source, directory, width, binary, models):
    directory.mkdir(parents=True,exist_ok=True)
    image=Image.open(source).convert('RGB')
    pixels=np.asarray(image)
    # Remove screenshot margins, preserving the supplied lettering and colors.
    ys,xs=np.where(pixels.min(axis=2)<235)
    if not len(xs):raise ValueError('Logo source has no visible artwork')
    bounds=(int(xs.min()),int(ys.min()),int(xs.max())+1,int(ys.max())+1)
    cropped=image.crop(bounds)
    pixels=np.array(cropped)
    pixels[pixels.min(axis=2)>245]=255
    cropped=Image.fromarray(pixels)
    cropped.save(directory/'source.png')
    subprocess.run([str(binary),'-i',str(directory/'source.png'),'-o',str(directory/'diffuse.png'),
                    '-m',str(models),'-n','upscayl-lite-4x','-s','4','-t','128','-j','1:1:1','-f','png'],check=True)
    # Recover coverage from the white source matte. Compositing over white
    # reproduces the supplied colors, while native background fades remain
    # visible through the margins instead of exposing a bright rectangle.
    rgb=np.array(Image.open(directory/'diffuse.png').convert('RGB'),dtype=np.float32)
    minimum=rgb.min(axis=2)
    alpha=255-minimum
    color=(rgb-minimum[:,:,None])*255/np.maximum(alpha[:,:,None],1)
    rgba=np.concatenate((color,alpha[:,:,None]),axis=2)
    Image.fromarray(np.clip(np.rint(rgba),0,255).astype(np.uint8)).save(directory/'diffuse.png')
    height=width*cropped.height/cropped.width
    identity=[1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1]
    vertices=[dict(position=[x,y,0],normal=[0,0,1],uv=[u,v],joints=[1,0,0,0],weights=[1,0,0,0])
              for x,y,u,v in [(-width/2,height/2,0,0),(width/2,height/2,1,0),(width/2,-height/2,1,1),(-width/2,-height/2,0,1)]]
    bones=[dict(mesh=i,parent=i-1,position=[0,0,0],inverseBind=identity) for i in range(2)]
    (directory/'model.cvhd.json').write_text(json.dumps(dict(format=1,boneLocal=True,bones=bones,vertices=vertices,indices=[0,1,2,0,2,3]),separators=(',',':')))
    (directory/'source-info.json').write_text(json.dumps(dict(source=str(source),crop=bounds,model='upscayl-lite-4x',nativeWidth=width,nativeHeight=height),indent=2))
    prepare_cache(directory)


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--konami',type=Path,required=True)
    parser.add_argument('--kce',type=Path,required=True)
    parser.add_argument('--binary',type=Path,required=True)
    parser.add_argument('--models',type=Path,required=True)
    args=parser.parse_args()
    prepare(args.konami,Path('assets/models/konami-logo'),144,args.binary,args.models)
    prepare(args.kce,Path('assets/models/kce-logo'),176,args.binary,args.models)
