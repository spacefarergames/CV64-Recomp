"""Capture the native level catalog in isolated portable fixtures; never touches installed saves."""
import collections
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import time

import numpy as np
from PIL import Image,ImageDraw
import zstandard


def hashes(directory):
    return {p.name[:16] for p in directory.glob("*.json") if re.match(r"^[0-9a-f]{16}\.",p.name)}


def preview(file,destination):
    if not file.exists():return {"frames":0,"nonblack":0}
    items=[];old=None;total_frames=0
    with file.open("rb") as stream:
        while True:
            header=stream.read(40)
            if len(header)!=40:break
            magic,width,height,index,count,dropped,present,ms=struct.unpack("<6I2Q",header)
            if magic==0x5a465452:
                extra=stream.read(8)
                if len(extra)!=8:break
                size,delta=struct.unpack("<2I",extra);data=stream.read(size)
                if len(data)!=size:break
                pixels=np.frombuffer(zstandard.ZstdDecompressor().decompress(data,max_output_size=width*height*3),dtype=np.uint8)
                if delta:pixels=pixels+old
            else:
                data=stream.read(width*height*3)
                if len(data)!=width*height*3:break
                pixels=np.frombuffer(data,dtype=np.uint8)
            old=pixels.copy();total_frames+=1
            if int(pixels.max())>16:items.append((pixels.reshape(height,width,3).copy(),ms))
    if items:
        Image.fromarray(items[len(items)//2][0]).save(destination)
    return {"frames":total_frames,"nonblack":len(items),"preview":str(destination) if items else None}


def main():
    project=Path(__file__).resolve().parents[1]
    catalog=json.loads((project/"build/scene-capture-catalog.json").read_text())
    output=project/"build/scene-texture-capture";output.mkdir(exist_ok=True)
    stage=project/"build/carrie-native-stage"
    dump=project/"build/hd-windows/hd/dump"
    settings=project/"build/hd-windows/graphics.json";saved=settings.read_bytes()
    stage_settings=stage/"graphics.json";saved_stage=stage_settings.read_bytes()
    initial=hashes(dump)
    try:results=json.loads((output/"progress.json").read_text())["results"]
    except (OSError,ValueError,KeyError):results=[]
    pwsh=shutil.which("pwsh") or shutil.which("powershell")
    shutil.copytree(project/"assets",stage/"assets",dirs_exist_ok=True)
    def publish():
        (output/"progress.json").write_text(json.dumps({"total":len(catalog),"completed":len(results),"new_texture_hashes":len(hashes(dump)-initial),"results":results},indent=2))
    try:
        for index,entry in enumerate(catalog):
            if index<len(results) and results[index]["loaded"]:continue
            if index<len(results) and entry["map"]==28 and not results[index]["loaded"]:
                entry={**entry,"kind":"gameplay","seconds":12}
            name=f"capture-{index:02d}-map{entry['map']:02d}-spawn{entry['spawn']}-"+("night" if entry['night'] else "day")
            run=project/"build"/("sweep-"+name);run.mkdir(exist_ok=True)
            (run/"scenes.txt").write_text(f"0 {entry['map']} {entry['spawn']} 1 {entry['character']}\n")
            (run/"input.txt").write_text("2500 8000 0100 0 0\n4000 4250 4000 0 0\n6000 6250 8000 0 0\n" if entry['kind']=="gameplay" else "")
            env=os.environ.copy()
            for key in ["CV64_HD_TEST_UI","CV64_HD_TEST_FADE","CV64_HD_UI_INTERPOLATION_TRACE","CV64_HD_UI_TRACE","CV64_MODEL_RESEARCH_ALL_ACTORS","CV64_HD_TEST_NIGHT","CV64_HD_TEST_INTRO","CV64_HD_TEST_CREDITS"]:env.pop(key,None)
            env.update({"CV64_HD_TEST_60HZ":"1","CV64_HD_TEST_EXIT_DIRECT":"1","CV64_HD_TEST_REUSE_ASSETS":"1","CV64_HD_TEST_NO_RESEARCH":"1","CV64_HD_TEST_CAPTURE_EVERY":"60"})
            if entry['night']:env["CV64_HD_TEST_NIGHT"]="1"
            if entry['kind']=="intro":env["CV64_HD_TEST_INTRO"]="1"
            if entry['kind']=="credits":env["CV64_HD_TEST_CREDITS"]="1"
            print(f"Scene {index+1}/{len(catalog)}: {entry['name']} (map {entry['map']} spawn {entry['spawn']})",flush=True)
            started=time.monotonic()
            with (run/"supervisor.log").open("w") as log:
                result=subprocess.run([pwsh,"-NoProfile","-File",str(project/"build/run-orbit-test.ps1"),"-Name",name,"-Seconds",str(entry['seconds'])],cwd=project,env=env,stdout=log,stderr=log,timeout=entry['seconds']+100)
            text=(run/"stderr.log").read_text(errors="replace") if (run/"stderr.log").exists() else ""
            visual=preview(run/"frames/frames.bin",output/(name+".png"))
            ready=f"CV64 scene ready: map={entry['map']} spawn={entry['spawn']}" in text
            loaded=result.returncode==0 and visual['nonblack']>1 and (ready or entry['kind']!="gameplay")
            record={**entry,"run":str(run),"loaded":loaded,"native_ready":ready,"elapsed":round(time.monotonic()-started,2),**visual}
            if index<len(results):results[index]=record
            else:results.append(record)
            publish()
            print(f"  {'loaded' if loaded else 'NEEDS RETRY'}; {visual['nonblack']} visible captures; new hashes {len(hashes(dump)-initial)}",flush=True)
    finally:
        settings.write_bytes(saved);stage_settings.write_bytes(saved_stage)
    images=[row for row in results if row.get('preview')]
    sheet=Image.new("RGB",(1000,((len(images)+3)//4)*165),'#14171f');draw=ImageDraw.Draw(sheet)
    for i,row in enumerate(images):
        image=Image.open(row['preview']);image.thumbnail((250,140));x=i%4*250;y=i//4*165;sheet.paste(image,(x,y));draw.text((x+4,y+142),f"{row['map']:02d}: {row['name'][:28]}",fill="white")
    sheet.save(output/"contact-sheet.jpg")
    failures=[row for row in results if not row['loaded']]
    print(f"Scene sweep complete: {len(results)-len(failures)}/{len(results)} loaded; {len(hashes(dump)-initial)} new texture hashes",flush=True)
    return 1 if failures else 0


if __name__=="__main__":raise SystemExit(main())
