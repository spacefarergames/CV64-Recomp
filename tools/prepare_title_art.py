"""Prepare title artwork and a separate 2026 recomp credit; retain original notices."""
import argparse,json,subprocess
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
from prepare_hd_model_cache import prepare_cache
parser=argparse.ArgumentParser();parser.add_argument('--binary',type=Path);parser.add_argument('--models',type=Path);args=parser.parse_args()
identity=[1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1]
def quad(folder,left,bottom,right,top):
 p=Path('assets/models')/folder;p.mkdir(exist_ok=True)
 vertices=[dict(position=[x,y,0],normal=[0,0,1],uv=[u,v],joints=[1,0,0,0],weights=[1,0,0,0]) for x,y,u,v in [(left,top,0,0),(right,top,1,0),(right,bottom,1,1),(left,bottom,0,1)]]
 bones=[dict(mesh=i,parent=i-1,position=[0,0,0],inverseBind=identity) for i in range(2)]
 (p/'model.cvhd.json').write_text(json.dumps(dict(format=1,boneLocal=True,bones=bones,vertices=vertices,indices=[0,1,2,0,2,3]),separators=(',',':')));prepare_cache(p)
if args.binary:
 if not args.models:parser.error('--models is required with --binary')
 Path('assets/models/title-logo').mkdir(exist_ok=True)
 subprocess.run([str(args.binary),'-i','assets/castlevania-logo.png','-o','assets/models/title-logo/diffuse.png','-n','upscayl-lite-4x','-m',str(args.models),'-s','4','-t','128','-j','1:1:1'],check=True)
width,height=Image.open('assets/models/title-logo/diffuse.png').size
quad('title-logo',-16,2-32*height/width/2,16,2+32*height/width/2)
quad('title-credit',-170,-19,170,-11)
p=Path('assets/models/title-credit');im=Image.new('RGBA',(2048,64),(0,0,0,0));draw=ImageDraw.Draw(im);font=ImageFont.truetype('assets/InterVariable.ttf',58);text='2026 — Recomp by Spacefarer Retro Remasters';box=draw.textbbox((0,0),text,font=font);x=(2048-(box[2]-box[0]))/2;draw.text((x,1-box[1]),text,font=font,fill=(241,219,170,255),stroke_width=1);im.save(p/'diffuse.png');(p/'credit.txt').write_text(text+'\n',encoding='utf-8')
