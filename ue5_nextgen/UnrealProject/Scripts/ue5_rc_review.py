"""Capture the same fixed review route on the Editor -game or packaged RC."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import time
from PIL import Image, ImageStat

root=Path(__file__).resolve().parents[1]
reports=root.parent/"Reports"
phase=reports/"Phase4B"
archive=root.parent/"Builds/Windows-x64/Windows"
game="ChemistryLabUE5"


def gpu_idle_sample():
    # Read once outside the measured interval. Never poll the driver during a pose.
    try:
        line=subprocess.check_output(["nvidia-smi","--query-gpu=utilization.gpu,memory.used,temperature.gpu",
            "--format=csv,noheader,nounits"],text=True,timeout=8).splitlines()[0]
        return dict(zip(("busy_percent","vram_mib","temperature_c"),map(int,line.split(","))))
    except (OSError,ValueError,subprocess.SubprocessError,IndexError):
        return None


def run(mode,width,height,shipping=True):
    assert mode in ("review","benchmark","matrix")
    assert not any(x in subprocess.check_output(["tasklist","/fo","csv"],text=True).lower()
                   for x in ("unrealeditor","chemistrylabue5","automationtool","unrealbuildtool"))
    bench=mode=="benchmark"
    potato=height==720
    tier="dx11" if potato else "dx12"
    build="Shipping" if shipping else "Development"
    label=(build+"Benchmark" if bench else f"Matrix_{width}x{height}" if mode=="matrix"
           else ("" if shipping else "Dev_")+f"{tier}_{width}x{height}_vi")
    out=reports/"VisualReview"/("Phase4B_"+label)
    phase.mkdir(exist_ok=True)
    scratch=root/"Saved"/"RC"/(label+"-"+str(time.time_ns()))
    scratch.mkdir(parents=True)
    editor=Path.home()/"Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe"
    log=phase/(label+".log")
    binary=archive/game/"Binaries/Win64"/(game+"-Win64-Shipping.exe")
    cmd=([binary] if shipping else [editor,root/(game+".uproject"),"-game",f"-abslog={log}"])
    cmd.extend(["-LabRCReview","-"+tier,"-windowed","-ForceRes","-NoVSync",
                "-NoScreenMessages","-unattended","-nop4","-nosplash",f"-ResX={width}",f"-ResY={height}",
                f"-UserDir={scratch}"])
    if bench: cmd.extend(["-LabRCBenchmark","-NoSound"])
    if potato: cmd.append("-LabPotato")
    if mode=="matrix": cmd.extend(["-LabRCMatrix","-NoSound"])
    before=gpu_idle_sample() if bench else None
    start=time.time()
    info=subprocess.STARTUPINFO()
    info.dwFlags|=subprocess.STARTF_USESHOWWINDOW
    info.wShowWindow=0
    result=subprocess.run(cmd,timeout=900,startupinfo=info)
    duration=round(time.time()-start,2)
    if result.returncode: raise RuntimeError((result.returncode,cmd))
    assert not list(scratch.rglob("CrashContext.runtime-xml"))
    if not shipping:
        lines=log.read_text("utf8",errors="replace")
        assert not any(x in lines for x in ("Fatal error","Ensure condition failed","Failed to compile Material")),log
    locations=[scratch,root/"Saved/LabRC",archive/game/"Saved/LabRC",Path(os.environ["LOCALAPPDATA"])/game/"Saved/LabRC"]
    trace=next((f for base in locations for f in base.rglob("run.tsv") if f.stat().st_mtime>=start),None)
    assert trace, locations
    rows=[line.split("\t") for line in trace.read_text(encoding="utf-8-sig").splitlines()]
    rows=rows[max(i for i,row in enumerate(rows) if row[0]=="catalog"):]
    (phase/(label+".tsv")).write_text("".join("\t".join(row)+"\n" for row in rows),encoding="utf8")
    print(rows[0],rows[-1],duration,flush=True)
    assert rows[0][1:4]==["91","30","12"] and int(rows[0][-1])==int(shipping),rows[0]
    assert rows[0][4]=="D3D"+tier[2:] and int(rows[0][5])==(0 if potato else 2),rows[0]
    shots=[row for row in rows if row[0]=="shot"]
    assert len(shots)==dict(benchmark=5,matrix=144,review=42)[mode],len(shots)
    out.mkdir(exist_ok=True,parents=True)
    images=[]
    for _,idx,lang,name in shots:
        file=trace.parent/(Path() if bench else Path(lang))/(name+".png")
        with Image.open(file) as im:
            assert im.size==(width,height) and file.stat().st_mtime>=start,(file,im.size)
            assert max(ImageStat.Stat(im.convert("RGB").resize((64,36))).stddev)>4,file
        target=out/(Path(lang) if mode=="matrix" else Path())/file.name
        target.parent.mkdir(exist_ok=True)
        shutil.copy2(file,target)
        images.append(target.relative_to(reports).as_posix())
    data=dict(build=build,mode=mode,seconds=duration,exit=result.returncode,
              binary=str(cmd[0]),size=[width,height],rhi=rows[0][4],tier=int(rows[0][5]),
              scale=float(rows[0][6]),gpu=rows[0][7],reagents=91,contracts=30,locales=12,images=images)
    if shipping:
        with binary.open("rb") as stream:
            data["binary_sha256"]=hashlib.file_digest(stream,"sha256").hexdigest()
    if bench:
        data.update(gpu_before_launch=before,gpu_after_exit=gpu_idle_sample(),
                    target_fps=60,vsync=False,audio=False,
                    metric="300 game-thread frame intervals per pose after 120 warmup frames. PNG capture excluded.")
        data["poses"]=[dict(name=n,frames=300,warmup=120,fps=float(f),p95_ms=float(p),max_ms=float(m))
                       for tag,n,f,p,m in (r for r in rows if r[0]=="fps")]
        assert [p["name"] for p in data["poses"]]==[r[-1] for r in shots] and len(data["poses"])==5
        data["all_poses_at_target"]=all(p["fps"]>=60 for p in data["poses"])
        print(data["poses"])
    (phase/(label+".json")).write_text(json.dumps(data,indent=2),encoding="utf8")
    return data


if __name__=="__main__":
    ap=argparse.ArgumentParser()
    ap.add_argument("mode",choices=["review","matrix","benchmark"])
    ap.add_argument("--size",default="1920x1080")
    ap.add_argument("--dev",action="store_true")
    args=ap.parse_args()
    w,h=map(int,args.size.split("x"))
    run(args.mode,w,h,not args.dev)
