"""Capture standalone GPU frames with disposable settings, one RHI at a time."""
from pathlib import Path
import subprocess
import sys
import time
import json
import re
import tempfile
from PIL import Image, ImageChops, ImageStat

root = Path(__file__).resolve().parents[1]
reports = root.parent / "Reports"
pour = "--pour" in sys.argv
cards = "--cards" in sys.argv
waves = "--waves" in sys.argv or cards
phase = reports / ("Waves" if waves else "Phase6_3_PourVFX" if pour else "Phase6_2_Playability")
phase.mkdir(exist_ok=True)
editor = Path.home() / "Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe"


def check_bottle_highlights(image):
    # Fixed 16:9 Hold Bottle / Toggle Cap camera. Whole-frame luminance can
    # hide a blown-out neck against the windows, so check each group locally.
    regions = {"front": (619,429,678,487), "riser": (990,304,1040,357),
               "right": (1121,430,1175,486), "tray": (1175,248,1203,283),
               "Na": (828,454,905,506), "K": (1354,467,1431,511),
               "clear": (540,332,937,364)}
    counts = {}
    for key, box in regions.items():
        area = image.crop(tuple(round(x*image.width/1920) for x in box)).convert("RGB")
        r, g, b = area.split()
        white = ImageChops.darker(ImageChops.darker(r, g), b)
        counts[key] = sum(white.histogram()[245:])
        # Permit thin highlights, reject broad white cores even on a single jar.
        if counts[key] > .01*area.width*area.height:
            raise ValueError(f"Bench highlight {key}: {counts[key]} near-white pixels in {area.size}")
    return counts


def capture(apis=()):
    for api, w, h in (("dx12", 1920, 1080), ("dx11", 1280, 720)):
        if apis and api not in apis:
            continue
        assert "UnrealEditor" not in subprocess.check_output(["tasklist","/fo","csv"],text=True)
        if cards and api!="dx12":
            continue
        prefix="Waves" if waves else "Phase6_3" if pour else "Phase6_2"
        tag="ModeCards" if cards else api
        folder = reports / "VisualReview" / ("Waves_ModeCards" if cards else f"{prefix}_Playability_{api}_{w}x{h}_vi")
        folder.mkdir(exist_ok=True)
        log = phase / (tag+".log")
        start=time.time()
        with tempfile.TemporaryDirectory(dir=root/"Saved",prefix="Playability-") as sandbox:
            info = subprocess.STARTUPINFO()
            info.dwFlags |= subprocess.STARTF_USESHOWWINDOW
            info.wShowWindow = 0
            subprocess.run([editor, root/"ChemistryLabUE5.uproject","-game","-"+api,
                "-windowed","-ForceRes",f"-ResX={w}",f"-ResY={h}","-NoVSync","-NoSound",
                "-NoScreenMessages","-unattended","-nop4","-nosplash","-LabVisualReview",
                "-LabPlayability",*(["-LabPourPlay"] if pour else []),"-ReviewLanguage=vi",f"-UserDir={sandbox}",f"-abslog={log}",
                *(["-LabWaveReview"] if waves else []),*(["-LabWaveCards"] if cards else []),
                *(["-LabPotato"] if api=="dx11" else [])],check=True,timeout=900,startupinfo=info)
        lines=log.read_text("utf8",errors="replace")
        assert ("LogD3D11RHI:" if api=="dx11" else "LogD3D12RHI:") in lines
        assert not any(x in lines for x in ("Ensure condition failed","Failed to compile Material","Fatal error",
                                            "Could not find Glyph Index 0"))
        shots=[line.split("LAB_PLAY ")[1] for line in lines.splitlines() if "LAB_PLAY " in line]
        assert len(shots)==(4 if cards else 13 if api=="dx11" else 12)
        if cards:
            assert [s.split()[0] for s in shots]==["Scene_"+n for n in ("Career","Special","Endless","Training")]
            assert "stream=1" in shots[-1]
        aim=re.search(r"LAB_AIM sensitivity=([.0-9]+) yaw=([.0-9]+) inspect=([.0-9]+) walk=([0-9]+) slow=([0-9]+)",lines)
        assert aim,log
        sensitivity,yaw,fine,walk,slow=map(float,aim.groups())
        assert sensitivity==1 and yaw>0 and abs(fine/yaw-.65)<.002 and (walk,slow)==(195,110)
        print(aim.group(),flush=True)
        results=[]
        for row in shots:
            print(row,flush=True)
            if not cards:
                number=int(row[:2])
                if number in (6,7,8,9,10,11,12):
                    assert "parts=0 " not in row,row
                assert ("stream=1" in row)==(number in (6,9,11,12)),row
            with Image.open(folder/(row.split()[0]+".png")) as im:
                assert im.size==(w,h) and Path(im.filename).stat().st_mtime>=start
                stat=ImageStat.Stat(im.convert("L"))
                assert stat.stddev[0]>5
                results.append(dict(frame=row,mean=round(stat.mean[0],2),
                    white_pct=round(sum(im.convert("L").histogram()[250:])*100/(w*h),3)))
                if waves and not cards and number in (4,13):
                    results[-1]["shoulder_pixels_rgb_ge245"]=check_bottle_highlights(im)
        (phase/(tag+".json")).write_text(json.dumps(results,indent=2),"utf8")


if __name__=="__main__":
    capture([arg for arg in sys.argv[1:] if not arg.startswith("--")])
