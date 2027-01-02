"""Capture real input/trace camera behaviour with the HUD visible."""
from pathlib import Path
import hashlib
import json
import re
import subprocess
import sys
import tempfile
import time
from PIL import Image, ImageStat
from ue5_idle import wait_for_unreal_idle

PROJECT = Path(__file__).resolve().parents[1]
REPORTS = PROJECT.parent / "Reports"
EDITOR = Path.home() / "Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe"


def capture(lang):
    sizes = {"--compact": ("dx11",1024,576), "--potato": ("dx11",1280,720), "--dx12": ("dx12",1920,1080),
             "--wide": ("dx12",1680,720), "--tall": ("dx11",1280,800)}
    selected = [spec for flag,spec in sizes.items() if flag in sys.argv] or list(sizes.values())[:3]
    for api,w,h in selected:
        wait_for_unreal_idle()
        name = f"Cabinet_{api}_{w}x{h}_{lang}"
        folder = REPORTS/"VisualReview"/name
        folder.mkdir(exist_ok=True,parents=True)
        log = PROJECT/"Saved"/(name+".log")
        start = time.time()
        startup = subprocess.STARTUPINFO()
        startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
        startup.wShowWindow = 0
        with tempfile.TemporaryDirectory(dir=PROJECT/"Saved",prefix="Cabinet-") as sandbox:
            subprocess.run([EDITOR,PROJECT/"ChemistryLabUE5.uproject","-game","-"+api,
                            "-windowed","-ForceRes",f"-ResX={w}",f"-ResY={h}","-NoVSync","-NoSound",
                            "-unattended","-nop4","-nosplash","-LabVisualReview","-LabWorkReview",
                            f"-ReviewFolder={name}",f"-ReviewLanguage={lang}",f"-UserDir={sandbox}",f"-abslog={log}",
                            *(["-LabPotato"] if api=="dx11" else [])],check=True,timeout=900,startupinfo=startup)
        lines = log.read_text("utf8",errors="replace")
        assert ("LogD3D11RHI:" if api=="dx11" else "LogD3D12RHI:") in lines
        for token in ("LAB_WORK_FAIL","Ensure condition failed","Fatal error","Failed to compile Material",
                      "Could not find Glyph Index 0","REFLECTION CAPTURES NEED TO BE REBUILT"):
            assert token not in lines, (log,token)
        rows = re.findall(r"LAB_WORK (\w+) fov=([.\d]+) advance=([.\d]+) ml=([.\d]+) stream=(\d+) blur=([.\d]+)",lines)
        tier="0 scale=60.0" if api=="dx11" else "2 scale=85.0"
        assert "LAB_WORK_TIER "+tier in lines,log
        assert len(rows)==24 and "LAB_WORK_PASS" in lines,log
        results = []
        for index,(shot,fov,advance,ml,jet,blur) in enumerate(rows,1):
            path = folder/(shot+".png")
            assert shot.startswith(f"{index:02d}_") and path.stat().st_mtime>=start,path
            with Image.open(path) as image:
                assert image.size==(w,h) and ImageStat.Stat(image.convert("L")).stddev[0]>6,path
            assert float(blur)==0 and (jet=="1")== (index in (8,10,13)),shot
            results.append(dict(frame=shot,path=path.relative_to(REPORTS).as_posix(),
                                sha256=hashlib.sha256(path.read_bytes()).hexdigest(),
                                fov=float(fov),advance_cm=float(advance),volume_ml=float(ml),
                                stream=bool(int(jet)),motion_blur=float(blur)))
        assert results[0]["fov"]==45 and results[1]["fov"]==90
        assert results[7]["volume_ml"]>0 and results[7]["advance_cm"]>8 and results[12]["advance_cm"]==0
        assert results[18]["volume_ml"]==0 and results[19]["volume_ml"]>0
        assert all(abs(results[i-1]["fov"]-62)<.45 for i in (6,7,8,10,11,13,19,20,22))
        assert all(abs(results[i-1]["fov"]-50)<.45 for i in (9,18))
        assert all(abs(results[i-1]["fov"]-90)<.45 for i in (12,14,23,24))
        report = REPORTS/"Cabinet"
        report.mkdir(exist_ok=True)
        (report/(name+".json")).write_text(json.dumps(results,indent=2)+"\n","utf8")
        print("PASS",name,len(results),"frames",flush=True)
