"""Capture hardware frames from an isolated UE session. No real player saves."""
import phase5_run as gates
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
phase=gates.reports
game="ChemistryLabUE5"


def gpu_idle_sample():
    # Read once outside the measured interval. Never poll the driver during a pose.
    try:
        line=subprocess.check_output(["nvidia-smi","--query-gpu=utilization.gpu,memory.used,temperature.gpu",
            "--format=csv,noheader,nounits"],text=True,timeout=8).splitlines()[0]
        return dict(zip(("busy_percent","vram_mib","temperature_c"),map(int,line.split(","))))
    except (OSError,ValueError,subprocess.SubprocessError,IndexError):
        return None


def pre_benchmark_gpu(require_idle=False):
    """Take a fresh sample just before launch and keep driver polling out of the run."""
    before=gpu_idle_sample()
    if require_idle or os.environ.get("LAB_BENCH_IDLE")=="1":
        for _ in range(30):
            if before and before["busy_percent"]==0:
                break
            time.sleep(2)
            before=gpu_idle_sample()
        else:
            raise RuntimeError(f"Idle GPU baseline unavailable: {before}")
    return before


def run(mode,width=1920,height=1080,edition='Dev',revision='',bootstrap=False):
    assert mode in ("review","shell","benchmark","matrix","effects")
    assert edition in ("Dev","Full","Demo")
    shipping=edition!="Dev"
    archive=gates.archive_for(edition)/"Windows"
    bench=mode=="benchmark"
    potato=height==720
    tier="dx11" if potato else "dx12"
    build="Shipping" if shipping else "Development"
    step=("5A" if mode=="shell" else "5B") if not shipping else "5C_"+edition
    label="Phase"+step+"_"+(mode+"_" if mode in ("matrix","benchmark","review") or (shipping and mode=="effects") else "")+f"{tier}_{width}x{height}"+("_vi" if mode!="matrix" else "")+revision
    out=reports/"VisualReview"/(("Waves_" if gates.wave else "")+label)
    pour=revision.startswith("_P63")
    phase6=revision.startswith("_P6")
    phase=reports/"Phase6_Optics" if phase6 else gates.reports
    if phase6:
        label=("Phase6_"+("Bench" if bench else "Shell" if mode in ("matrix","shell") else "Optics")+f"_{tier}_{width}x{height}_vi"+revision[3:])
        out=reports/"VisualReview"/label
        if pour:
            phase=reports/"Phase6_3_PourVFX"
            label="Phase6_3_"+("Bench" if bench else "PourVFX")+f"_{tier}_{width}x{height}_vi"+revision[4:]
            out=reports/"VisualReview"/label
        gates.reports=phase
    phase.mkdir(exist_ok=True)
    scratch=root/"Saved"/"Phase5"/(label+"-"+str(time.time_ns()))
    scratch.mkdir(parents=True)
    editor=Path.home()/"Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe"
    log=phase/(label+"_Engine.log")
    binary=archive/game/"Binaries/Win64"/(game+"-Win64-Shipping.exe")
    if bootstrap:
        assert shipping and mode=="shell"
        binary=archive/(game+".exe")
    cmd=([binary] if shipping else [editor,root/(game+".uproject"),"-game",f"-abslog={log}"])
    cmd.extend(["-LabRCReview","-"+tier,"-windowed","-ForceRes","-NoVSync",
                "-NoScreenMessages","-unattended","-nop4","-nosplash",f"-ResX={width}",f"-ResY={height}",
                f"-UserDir={scratch}"])
    if bench: cmd.extend(["-LabRCBenchmark","-NoSound"])
    if potato: cmd.append("-LabPotato")
    if mode=="matrix": cmd.extend(["-LabRCMatrix","-NoSound"])
    if mode in ("matrix","shell"): cmd.extend(["-Lab5Shell"])
    wave_samples=gates.wave and mode in ("matrix","shell") and not phase6
    if wave_samples: cmd.append("-LabWaveSamples")
    if mode=="effects": cmd.extend(["-Lab5FX"])
    if phase6:
        if mode=="effects": cmd.append("-LabPourReview" if pour else "-LabOptics")
        if mode in ("shell","matrix"): cmd.append("-LabOpticsShell")
        if "AVB" in revision: cmd.append("-LabAVB")
        if "Ultra" in revision: cmd.append("-LabOpticsUltra")
    from ue5_idle import wait_for_unreal_idle
    wait_for_unreal_idle()
    matrix_input=None
    if wave_samples and shipping and mode=="matrix":
        from phase5_matrix_input import select_classroom
        matrix_input=select_classroom
    before=pre_benchmark_gpu() if bench else None
    start=time.time()
    gates.run(label,cmd,900,cwd=archive if bootstrap else gates.root,benchmark=bench,on_start=matrix_input)
    duration=round(time.time()-start,2)
    assert not list(scratch.rglob("CrashContext.runtime-xml"))
    if not shipping:
        lines=log.read_text("utf8",errors="replace")
        assert not any(x in lines for x in ("Fatal error","Ensure condition failed","Failed to compile Material",
                                            "Could not find Glyph Index 0")),log
    locations=[scratch]
    trace=next((f for base in locations for f in base.rglob("run.tsv") if f.stat().st_mtime>=start),None)
    assert trace, locations
    rows=[line.split("\t") for line in trace.read_text(encoding="utf-8-sig").splitlines()]
    rows=rows[max(i for i,row in enumerate(rows) if row[0]=="catalog"):]
    (phase/(label+".tsv")).write_text("".join("\t".join(row)+"\n" for row in rows),encoding="utf8")
    print(rows[0],rows[-1],duration,flush=True)
    nreagents,ncontracts=(102,30) if edition!="Demo" else (json.loads((phase/"DemoData.json").read_text())["reagents"],12)
    assert rows[0][1:4]==[str(nreagents),str(ncontracts),"12"] and int(rows[0][-1])==int(shipping),rows[0]
    assert rows[0][4]=="D3D"+tier[2:] and int(rows[0][5])==(0 if potato else 3 if phase6 and "Ultra" in revision else 2),rows[0]
    if shipping:
        assert rows[1]==(['limits','2','1'] if edition=='Demo' else ['limits','5','3'])
    shots=[row for row in rows if row[0]=="shot"]
    if mode in ("shell","matrix"):
        essential={"Loading","HomeHub","ModeSelect_4Cards","DailyCheckin","ShopGrid_Gold","Settings_GoldFrame","SpecialLab_Minerals","Career","Sandbox_HUD","UV_Vis","Titration","Endless"}
        if edition=="Demo" or phase6: essential.add("DemoEnd")
        essential.add("SpecialLab_Tray")
        langs=set(r[2] for r in shots)
        assert [r[1:] for r in rows if r[0]=="pass"]==[["1","1800","0","-1"]]*len(langs)
        assert [r[1:] for r in rows if r[0]=="mineral"]==[["1","calcite"]]*len(langs)
        assert [int(r[1]) for r in rows if r[0]=="edition"]==[int(edition=="Demo")]*len(langs)
        assert len(langs)==(12 if mode=="matrix" else 1)
        for lang in langs: assert not essential-set(r[3] for r in shots if r[2]==lang),lang
        assert len(shots)==len(langs)*len(set(r[3] for r in shots))
    else:
        assert len(shots)==dict(benchmark=5,review=42,effects=(7 if potato else 6) if pour else (15 if revision=="_P6_Before" else 20) if phase6 else 35)[mode],len(shots)
    if pour and mode=="effects":
        assert float(rows[0][6])==(60 if potato else 85),rows[0]
        events={int(r[1]):r for r in rows if r[0]=="pour"}
        assert set(events)==set(range(70,76 if potato else 75)),events
        for fx,row in events.items():
            _,_,age,tail,quiet,spray,foam,tint=row
            assert float(age)>.16 and float(foam)>0,row
            assert int(quiet)==int(fx==74) and int(spray)==int(fx not in (72,74)),row
            assert abs(float(tail)-(.074 if fx==73 else -1.))<.001,row
        assert events[70][-1]!=events[71][-1]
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
    data=dict(build=build,mode=mode,seconds=duration,exit=0,edition=edition,
              binary=str(cmd[0]),size=[width,height],rhi=rows[0][4],tier=int(rows[0][5]),
              scale=float(rows[0][6]),gpu=rows[0][7],reagents=nreagents,contracts=ncontracts,locales=12,images=images)
    data["layout"]=[{"lang":r[1],"page":r[2],"labels":int(r[3]),"warnings":r[4:]} for r in rows if r[0]=="layout"]
    if wave_samples:
        strings=json.loads((root/"Content/Data/localization.json").read_text("utf-8-sig"))
        indicators={r[1]:r[3] for r in rows if r[0]=="indicator" and r[2]=="4"}
        assert indicators=={lang:strings[lang]["Dye4"] for lang in langs},indicators
        copper={r[1]:list(map(float,r[2:])) for r in rows if r[0]=="copper"}
        assert set(copper)==langs and all(c[:3]==[380,750,750] and c[3]>0 for c in copper.values()),copper
        data.update(indicators=indicators,copper_nm_au=copper)
    if matrix_input:
        profile=json.loads((trace.parent/"ReviewProfile.json").read_text("utf-8-sig"))
        assert profile["bClassroom"] and profile["health"]==100
        assert not profile["bNeedsShower"] and not profile["bSafetyPenalty"]
        curves=sorted((r[1],int(r[2]),int(r[3])) for r in rows if r[0]=="curve")
        assert curves==sorted((lang,page,n) for lang in langs for page,n in [(10,371),(11,401)]),curves
        data.update(classroom=profile["bClassroom"],health=profile["health"],curves=curves)
    if shipping:
        if gates.wave:
            # The archive moves from WaveCandidates to Builds after verification.
            data["binary"]=binary.relative_to(archive.parent).as_posix()
        with binary.open("rb") as stream:
            data["binary_sha256"]=hashlib.file_digest(stream,"sha256").hexdigest()
    if bench:
        data.update(gpu_before_launch=before,gpu_after_exit=gpu_idle_sample(),cpu_scheduling=gates.BENCH_CPU,
                    target_fps=60,vsync=False,audio=False,
                    metric="300 game-thread frame intervals per pose after 120 warmup frames. PNG capture excluded.")
        data["poses"]=[dict(name=n,frames=300,warmup=120,fps=float(f),p95_ms=float(p),max_ms=float(m))
                       for tag,n,f,p,m in (r for r in rows if r[0]=="fps")]
        assert [p["name"] for p in data["poses"]]==[r[-1] for r in shots] and len(data["poses"])==5
        data["target_p95_ms"]=16.67
        data["all_poses_at_target"]=all(p["fps"]>=60 and p["p95_ms"]<=16.67 for p in data["poses"])
        print(data["poses"])
    (phase/(label+".json")).write_text(json.dumps(data,indent=2),encoding="utf8")
    return data


if __name__=="__main__":
    ap=argparse.ArgumentParser()
    ap.add_argument("mode",choices=["review","shell","matrix","benchmark","effects"])
    ap.add_argument("edition",choices=["Demo","Full","Dev"])
    ap.add_argument("sizes",nargs="*",default=["1920x1080","1280x720"])
    ap.add_argument("--revision",default="")
    args=ap.parse_args()
    for size in args.sizes:
        w,h=map(int,size.split("x"))
        run(args.mode,w,h,args.edition,args.revision)
