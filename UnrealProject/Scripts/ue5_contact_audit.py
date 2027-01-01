"""Capture and measure the actual skinned hand at full grip and during uncapping."""
from pathlib import Path
import argparse
from bisect import bisect_right
import json
import math
import subprocess
import tempfile
import time

from PIL import Image
from ue5_idle import wait_for_unreal_idle

PROJECT=Path(__file__).resolve().parents[1]
EDITOR=Path.home()/"Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe"
REPORTS=PROJECT.parent/"Reports"
SHOTS=("06_BeakerGrip","12_CapContact","13_ToggleCap","14_CapLift","15_WideCap","16_AmberCap")


def read_pose(path):
    bones, mesh, neck, vertices = {}, [], [], []
    for line in path.read_text("utf-8").splitlines():
        row=line.split()
        if row[0]=="J":
            bones[int(row[1])]=(row[2],tuple(map(float,row[3:])))
        elif row[0]=="V":
            weights=[(int(i),int(w)) for i,w in zip(row[4::2],row[5::2])]
            vertices.append((tuple(map(float,row[1:4])),weights))
        else:
            (mesh if row[0]=="S" else neck).append(tuple(map(float,row[1:])))
    if not (bones and mesh and vertices):
        raise RuntimeError(f"Empty mesh readback {path}")
    return bones,mesh,neck,vertices


def measure(path):
    bones,mesh,neck,vertices=read_pose(path)
    # Model the complete outer envelope, including the hollow interior.
    # Measurements are in centimetres in a frame following the object.
    low,high=min(z for x,y,z in mesh),max(z for x,y,z in mesh)
    radius=max(math.hypot(x,y) for x,y,z in mesh if neck or abs(z)<3)
    # Build the actual neck profile from lathed rings. Sampling only the
    # closure would miss a pad passing through the shoulder underneath.
    rings={}
    for x,y,z in neck:
        h=round(z,3)
        rings[h]=max(rings.get(h,0), math.hypot(x,y))
    heights=sorted(rings)
    spout=max(math.hypot(x,y) for x,y,z in mesh)
    def clearance(x,y,z):
        radial=math.hypot(x,y)
        def cylinder(r,lo,hi):
            side=radial-r
            end=max(z-hi,lo-z)
            return math.hypot(max(0,side),max(0,end))+min(0,max(side,end))
        if not neck:
            # The spout projects along local +Y, outside the wall radius.
            wall=cylinder(radius,low,high)
            return min(wall,cylinder(spout,3.30,high)) if y>.70*radial else wall
        cap=cylinder(radius,low,high)
        if high-low>3:
            # The glass stopper has a narrow handle above its sealing flange.
            cap=min(cylinder(1.4,.45,high),cylinder(radius,low,.46))
        k=bisect_right(heights,z)
        if k==0 or k==len(heights):
            return cap
        a,b=heights[k-1:k+1]
        width=rings[a]+(rings[b]-rings[a])*(z-a)/(b-a)
        return min(cap,radial-width)
    groups={}
    for (x,y,z),weights in vertices:
        joint=bones[max(weights,key=lambda p:p[1])[0]][0]
        if not joint.endswith("_l" if neck else "_r"):
            continue
        name=joint.split("_")[0]
        if name not in {"index","middle","ring","pinky","thumb","hand"}:
            continue
        distance=clearance(x,y,z)
        groups[name]=min(groups.get(name,math.inf),distance)
    assert {"index","middle","ring","pinky","thumb","hand"}<=groups.keys()
    return dict(radius_cm=round(radius,4),height_cm=round(high-low,4),
                closest_mm={k:round(10*v,3) for k,v in sorted(groups.items())})


def run(potato, data_only):
    wait_for_unreal_idle()
    api,w,h=("DX11",1280,720) if potato else ("DX12",1920,1080)
    phase=REPORTS/"Waves"
    phase.mkdir(exist_ok=True)
    log=phase/f"Contact{api}.log"
    folder=REPORTS/"VisualReview"/("Waves_Hands_"+api)
    started=time.time()
    with tempfile.TemporaryDirectory(dir=PROJECT/"Saved",prefix="Contact-") as profile:
        args=[EDITOR,PROJECT/"ChemistryLabUE5.uproject","-game","-"+api.lower(),"-windowed",
              "-ForceRes",f"-ResX={w}",f"-ResY={h}","-NoVSync","-NoSound","-NoScreenMessages",
              "-unattended","-nop4","-nosplash","-LabNeonReview","-LabContactAudit",
              "-UseFixedTimeStep","-FPS=60",f"-UserDir={profile}",f"-abslog={log}"]
        if potato: args.append("-LabPotato")
        if data_only: args.append("-LabContactDataOnly")
        info=subprocess.STARTUPINFO()
        info.dwFlags |= subprocess.STARTF_USESHOWWINDOW
        info.wShowWindow=0
        subprocess.run(args,check=True,timeout=900,creationflags=subprocess.CREATE_NO_WINDOW,startupinfo=info)
    lines=log.read_text("utf8",errors="replace")
    assert ("LAB_CONTACT_TIER 0 scale=60.0" if potato else "LAB_CONTACT_TIER 2 scale=85.0") in lines
    if "LAB_CONTACT_PASS" not in lines or any(x in lines for x in (
            "LAB_CONTACT_FAIL","Ensure condition failed","Failed to compile Material","Fatal error")):
        raise RuntimeError(f"Contact fixture failed. See {log}")
    data={}
    for name in SHOTS:
        pose=PROJECT/"Saved/ContactAudit"/(name+".txt")
        assert pose.stat().st_mtime>=started
        data[name]=measure(pose)
        if not data_only:
            frame=folder/(name+".png")
            with Image.open(frame) as image:
                assert frame.stat().st_mtime>=started and image.size==(w,h)
                image.load()
        print(name,data[name],flush=True)
    (phase/f"Contact{api}.json").write_text(json.dumps(data,indent=2)+"\n",encoding="utf8")
    for name,row in data.items():
        distances=row["closest_mm"]
        contact=distances if name==SHOTS[0] else ("index","middle","thumb")
        if min(distances.values())<0 or max(distances[k] for k in contact)>1.5:
            raise RuntimeError(f"{name} failed the glove clearance check: {distances}")


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--potato",action="store_true")
    parser.add_argument("--data-only",action="store_true")
    args=parser.parse_args()
    run(args.potato,args.data_only)
