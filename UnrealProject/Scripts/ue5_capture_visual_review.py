"""Run with Windows Python and Pillow after building the editor and map."""
import json
import re
import subprocess
import sys
import time
from pathlib import Path

from PIL import Image, ImageStat

root = Path(__file__).resolve().parents[1]
out = root.parent / "Reports/VisualReview"
editor = Path.home() / "Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe"
log = root / "Saved/VisualReview.log"
base_names = ["01_Lab_Overview", "02_Bench_Glassware_Labels", "03_Reaction_Color_Plume_Flame",
         "04_FPS_Hands_View", "05_HUD_And_Menu", "06_Menu_Open", "07_Lobby", "08_Journal", "09_Achievements", "10_Shop", "11_Career",
         "12_Supply_Jars", "13_Career_HUD", "14_Evacuation", "15_Stopcock_Closed", "16_Stopcock_Open"]
bench_names = ["17_Analytical_Scale", "18_Magnetic_Hotplate", "19_Test_Tube_Rack",
               "20_Equipment_Shop", "21_Weighing_Boat_In_Hand", "22_Alpine_Day", "23_Alpine_Night", "24_Drawers", "25_Terminal", "26_Prints", "27_LabPC", "28_OffDuty", "29_Evening", "30_AnalysisBench", "31_PrecisionTools", "32_Incident", "33_FilterStation", "34_Gravity_Filter", "35_Microscope", "36_Terrace_Door", "37_Terrace_Day", "38_Terrace_Dusk", "39_Terrace_Night", "40_Condenser", "41_Recovery_Assay", "42_Powder_Bench", "43_Title", "44_Tutorial", "45_Controls", "46_Audio", "47_Practice", "48_Protection",
               "49_Branches", "50_Active_Task", "51_Find_Water", "52_Uncap", "53_Pour", "54_Composition", "55_Place", "56_Completed"] + [f"{n+55}_Lesson_{n:02d}" for n in range(2,16)] + [
             "71_Product_Closeup", "72_Reagent_Closeup", "73_PPE_Closeup"] + [f"{n+58}_Lesson_{n:02d}" for n in range(16,21)]
bench_names.extend(["79_Equipment_Last", "80_Access"])
phase_one = "--phase1" in sys.argv
phase_two = "--phase2" in sys.argv
phase_four = "--phase4a" in sys.argv
languages = phase_four and "--locales" in sys.argv
phase_three = "--phase3" in sys.argv
bench_only = "--bench" in sys.argv
guide_only = "--guide" in sys.argv
names = (base_names + bench_names)[42:] if guide_only else bench_names if bench_only else base_names + bench_names

if sum((phase_one, phase_two, phase_three, phase_four, bench_only, guide_only)) > 1:
    raise ValueError("Choose a single review sequence")
if phase_four:
    names = ["97_Cancel","98_Journal","99_Chapters","100_MultiIon","101_Dispatch","102_Submit","103_Grade","104_UV_Permanganate","105_UV_Complex","106_Titration","107_Cabinet","108_Tray","109_Red","110_Prussian","111_Extraction","112_Shop",
             "113_Report","114_PartialGrade","115_LiveCurve"]
if languages:
    names = "en vi zh-Hans ja ko de fr es pt-BR ru pl tr".split()
if phase_three:
    names = [names[i-1] for i in (1, 2, 4, 43)] + [
        "81_Shop_Overview", "82_Shop_Detail_Search", "83_Shop_Purchase_Owned", "84_Shop_Insufficient",
        "85_Career_Overview", "86_Career_Active_Tracker", "87_Career_Submit_Success", "88_Career_Submit_Retry",
        "89_Journal_Detail", "90_Journal_Search_Fav", "91_Achievements_Grid", "92_Achievement_Toast",
        "93_Tutorial_Lesson", "94_Tutorial_Rebound_Keys", "95_Tutorial_Practice", "96_Notifications_Dialog"]
if phase_two:
    frames = [*range(1, 9), 12, 13, 22, 23, 29, 37, 38, 39, 43, 45, 46, 80]
    names = [names[i-1] for i in frames]
if phase_one:
    names = (base_names + bench_names)
    names = names[:14] + names[42:56] + names[79:]
sizes = {"--tall": (1920, 1200), "--compact": (1280, 800), "--wide": (2560, 1080), "--720p": (1280, 720)}
requested = [size for flag, size in sizes.items() if flag in sys.argv]
if len(requested) > 1:
    raise ValueError("Select one capture size")
width, height = requested[0] if requested else (1920, 1080)
dx = "dx11" if "--potato" in sys.argv else "dx12"
lang = next((s[7:] for s in sys.argv if s.startswith("--lang=")), "vi")
if lang not in json.loads((root/"Content/Data/localization.json").read_text("utf8")):
    raise ValueError(lang)
folder = f"{dx}_{width}x{height}_{lang}_guide" if guide_only else f"{dx}_{width}x{height}_{lang}_bench" if bench_only else (
    f"{dx}_{width}x{height}_{lang}" if (width, dx, lang) != (1920, "dx12", "vi") else "")
if phase_one:
    folder = f"Phase1_{dx}_{width}x{height}_{lang}"
if phase_two or phase_three or phase_four:
    folder = f"Phase{'4A' if phase_four else 3 if phase_three else 2}_{dx}_{width}x{height}_{lang}"
    if languages:
        folder = f"Phase4A_{dx}_{width}x{height}_locales"
    log = root / "Saved" / (folder + ".log")
out = out / folder

def capture():
    from ue5_idle import wait_for_unreal_idle
    wait_for_unreal_idle()
    out.mkdir(parents=True, exist_ok=True)
    start = time.time()
    startup = subprocess.STARTUPINFO()
    startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    startup.wShowWindow = 0
    subprocess.run([editor, root / "ChemistryLabUE5.uproject", "-game", f"-{dx}", *(["-LabPotato"] if dx == "dx11" else [] if phase_two or phase_three or phase_four else ["-LabUltra"]),
                    *(["-LabPhaseFourLanguages"] if languages else []),
                    f"-ReviewLanguage={lang}", *([f"-ReviewFolder={folder}"] if folder else []),
                    *(["-LabPhaseFourReview","-LabFixture=Fe3+;Pb2+","-LabPartial=Na+;Pb2+"] if phase_four else ["-LabPhaseThreeReview"] if phase_three else ["-LabPhaseTwoReview"] if phase_two else ["-LabPhaseOneReview"] if phase_one else ["-LabGuideReview"] if guide_only else ["-LabBenchReview"] if bench_only else []),
                    f"-ResX={width}", f"-ResY={height}", "-windowed", "-ForceRes", "-NoScreenMessages",
                    "-unattended", "-nop4", "-nosplash", "-LabVisualReview", "-NoSound",
                    f"-abslog={log}"],
                   startupinfo=startup, check=True, timeout=1500)
    return start


def verify(start):
    lines = log.read_text(errors="replace")
    if ("LogD3D12RHI:" if dx=="dx12" else "LogD3D11RHI:") not in lines or "Fatal error" in lines:
        raise RuntimeError(str(log))
    if "Could not find Glyph Index 0" in lines or "Ensure condition failed" in lines:
        raise RuntimeError(f"Missing glyph or runtime ensure in {log}")
    if phase_two or phase_three or phase_four:
        failures = [line for line in lines.splitlines() if
                    "Failed to compile Material" in line or "LogMaterial: Error:" in line or
                    "LogShaderCompilers: Error:" in line]
        if failures:
            raise RuntimeError(f"Shader errors in {log}: {failures[:3]}")
        expected = "tier=0 scale=60.0" if dx == "dx11" else "tier=2 scale=85.0"
        if "LAB_REVIEW " + expected not in lines:
            raise RuntimeError(f"Review requires {expected}")
    if not (bench_only or guide_only or phase_one or phase_two or phase_three or phase_four) and ("Lab review valve 0" not in lines or "Lab review valve 90" not in lines):
        raise RuntimeError("The burette did not reach both end stops")
    for frame, step in enumerate(() if phase_two or phase_three or phase_four else (0, 1, 2, 3, 4, -1), start=51):
        marker = re.search(rf"LAB_GUIDE_STAGE {frame} {step} volume=([0-9.]+)",lines)
        if not marker or (step in (3,4) and float(marker[1]) <= 0):
            raise RuntimeError(f"Guided task did not reach step {step} in frame {frame}")
    if phase_three:
        states = re.findall(r"LAB_PHASE3_FRAME (\d+) (\w+)", lines)
        if states != [(str(i), "PASS") for i in range(81, 97)]:
            raise RuntimeError(f"Phase 3 gameplay setup failed: {states}")
    if phase_four:
        states = re.findall(r"LAB_PHASE4A_FRAME (\d+) (\w+)", lines)
        if states != [(str(i), "PASS") for i in range(97, 97+len(names))]:
            raise RuntimeError(f"Phase 4A setup failed {states}")
        if languages:
            assert re.findall(r"LAB_PHASE4A_FRAME \d+ PASS language=([-\w]+)", lines) == names
    results = []
    for name in names:
        path = out / (name + ".png")
        with Image.open(path) as im:
            im.load()
            stat = ImageStat.Stat(im.convert("L"))
            if (im.format != "PNG" or im.size != (width, height) or stat.stddev[0] < 5
                    or path.stat().st_mtime < start):
                raise ValueError((path, im.size, stat.mean, stat.stddev))
            results.append(dict(path=str(path), size=im.size, bytes=path.stat().st_size,
                                mean=round(stat.mean[0], 2), std=round(stat.stddev[0], 2)))
    report = root.parent / "Reports" / ("visual_review" + ("_" + folder if folder else "") + ".json")
    if phase_three or phase_four:
        report = root.parent / ("Reports/Phase4A" if phase_four else "Reports/Phase3") / (folder + ".json")
        report.parent.mkdir(parents=True, exist_ok=True)
        for result in results:
            result["path"] = Path(result["path"]).relative_to(root.parent / "Reports").as_posix()
    report.write_text(json.dumps(results, indent=2)+"\n", encoding="utf8")
    print("PASS", len(results), "GPU captures", width, height, dx, lang)


if __name__ == "__main__":
    if "--cabinet" in sys.argv:
        from ue5_work_review import capture as work_review
        work_review(lang)
    elif "--playability" in sys.argv or "--cards" in sys.argv:
        from ue5_playability_review import capture as playability
        playability(["dx11"] if "--potato" in sys.argv else ["dx12"] if "--dx12" in sys.argv else [])
    elif "--pour" in sys.argv:
        from phase5_capture import run
        size=(1280,720) if "--potato" in sys.argv else (1920,1080)
        run("effects",*size,revision="_P63")
    elif "--phase6" in sys.argv:
        from phase5_capture import run
        suffix="_AVB" if "--avboit" in sys.argv else "_Ultra" if "--ultra" in sys.argv else ""
        if "--potato" in sys.argv:
            assert not suffix
            run("effects",1280,720,revision="_P6")
        else:
            run("effects",1920,1080,revision="_P6"+suffix)
    elif "--phase4b" in sys.argv:
        from ue5_rc_review import run
        run("matrix" if "--locales" in sys.argv else "review",width,height,"--shipping" in sys.argv)
    else:
        verify(0 if "--verify" in sys.argv else capture())
