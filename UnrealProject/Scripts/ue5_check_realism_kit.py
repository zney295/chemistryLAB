"""Run the Phase 7 standalone GPU review sequentially on DX12 and DX11 Potato."""
import csv
import json
import re
from pathlib import Path
import subprocess
import tempfile
import time

from PIL import Image, ImageDraw, ImageStat


ROOT = Path(__file__).resolve().parents[1]
REPORTS = ROOT.parent / "Reports"
PHASE = REPORTS / "Phase7_RealismKit"
EDITOR = Path.home() / "Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe"
FRAMES = (
    "01_Precipitate_Fall.png",
    "02_Funnel_HighFlow_Pour.png",
    "03_AlcoholLamp_And_ClampedTube.png",
    "04_Gas_WaterDisplacement.png",
    "05_Gas_AirDisplacement_NO2.png",
    "06_CuSO4_Conc_Low_005M.png",
    "07_CuSO4_Conc_Med_025M.png",
    "08_CuSO4_Conc_High_100M.png",
    "09_NO2_OpenAir_Onset.png",
    "10_NO2_OpenAir_Developed.png",
    "11_NO2_OpenAir_Dispersing.png",
)


def check_idle():
    listing = subprocess.check_output(["tasklist", "/fo", "csv", "/nh"], text=True, errors="replace")
    running = [row[0] for row in csv.reader(listing.splitlines())
               if row and row[0].casefold().startswith("unrealeditor")]
    if running:
        raise RuntimeError(f"Close Unreal Editor before capture: {running}")


def parse_metrics(lines):
    metrics = {}
    for line in lines.splitlines():
        if "lab_realism " not in line or "ok=1" not in line:
            continue
        parts = line.split("lab_realism ", 1)[1].split()
        shot = parts[0]
        kv = {}
        for token in parts[1:]:
            if "=" in token:
                k, v = token.split("=", 1)
                kv[k] = v
        metrics[shot] = kv
    return metrics


def make_strip(folder, names, labels, out_name):
    crops = []
    for name, label in zip(names, labels):
        with Image.open(folder / name) as im:
            w, h = im.size
            crop = im.crop((int(w * 0.28), int(h * 0.22), int(w * 0.72), int(h * 0.90))).copy()
            draw = ImageDraw.Draw(crop)
            draw.rectangle((10, 10, min(crop.width - 10, 320), 46), fill=(16, 24, 34))
            draw.text((20, 20), label, fill=(240, 248, 255))
            crops.append(crop)
    cw = max(c.width for c in crops)
    ch = max(c.height for c in crops)
    strip = Image.new("RGB", (cw * len(crops), ch), (12, 16, 22))
    for i, c in enumerate(crops):
        strip.paste(c, (i * cw, 0))
    strip.save(folder / out_name)


def check_review(folder, log, start_ns, width, height):
    if log.stat().st_mtime_ns < start_ns or not log.stat().st_size:
        raise AssertionError(f"Stale or empty log: {log}")
    text = log.read_text("utf-8", errors="replace")
    lines = text.casefold()
    for error in ("Ensure condition failed", "Failed to compile Material", "Fatal error"):
        if error.casefold() in lines:
            raise AssertionError(f"{error} in {log}")
    # A failed in-game review requests a normal exit, so the process code alone is insufficient.
    for line in lines.splitlines():
        if "lab_realism " in line and "ok=0" in line:
            raise AssertionError(f"{log}: {line}")
    metrics = parse_metrics(lines)
    required_shots = [f[:-4].casefold() for f in FRAMES]
    missing = [s for s in required_shots if s not in metrics]
    if missing:
        raise AssertionError(f"Missing LAB_REALISM ok=1 markers in {log}: {missing}")
    # Verify linear Beer-Lambert absorbance progression across 0.05 M -> 0.25 M -> 1.00 M CuSO4.
    low_a = [float(x) for x in metrics["06_cuso4_conc_low_005m"]["abs"].split(",")]
    med_a = [float(x) for x in metrics["07_cuso4_conc_med_025m"]["abs"].split(",")]
    high_a = [float(x) for x in metrics["08_cuso4_conc_high_100m"]["abs"].split(",")]
    if not (low_a[0] < med_a[0] < high_a[0]):
        raise AssertionError(f"Non-monotonic absorbance: {low_a} {med_a} {high_a}")
    if abs(med_a[0] / low_a[0] - 5.0) > 0.05 or abs(high_a[0] / med_a[0] - 4.0) > 0.05:
        raise AssertionError(f"Non-linear Beer-Lambert ratio: {low_a} {med_a} {high_a}")
    # Verify open-air NO2 does not collect into the gas trap and disperses over time.
    op09 = float(metrics["09_no2_openair_onset"]["plume"])
    op10 = float(metrics["10_no2_openair_developed"]["plume"])
    op11 = float(metrics["11_no2_openair_dispersing"]["plume"])
    if not (op09 > op10 > op11):
        raise AssertionError(f"Open-air NO2 opacity did not disperse monotonically: {op09} -> {op10} -> {op11}")
    for key in ("09_no2_openair_onset", "10_no2_openair_developed", "11_no2_openair_dispersing"):
        if float(metrics[key]["ml"]) > 1e-4 or metrics[key]["stopper"] != "0" or metrics[key]["toxic"] != "1":
            raise AssertionError(f"Invalid open-air NO2 state for {key}: {metrics[key]}")
    results = []
    for name in FRAMES:
        path = folder / name
        if path.stat().st_mtime_ns < start_ns or not path.stat().st_size:
            raise AssertionError(f"Stale or empty frame: {path}")
        with Image.open(path) as image:
            if image.format != "PNG" or image.size != (width, height):
                raise AssertionError(f"{path}: {image.format} {image.size}")
            gray = image.convert("L")
            stats = ImageStat.Stat(gray)
            if stats.mean[0] <= 5 or stats.stddev[0] <= 5:
                raise AssertionError(f"Black or blank frame: {path}")
            row = dict(frame=name, mean=round(stats.mean[0], 2),
                       white_pct=round(100 * sum(gray.histogram()[250:]) / (width * height), 3))
            shot_key = name[:-4].casefold()
            if shot_key in metrics:
                row["metrics"] = metrics[shot_key]
            results.append(row)
    make_strip(
        folder,
        ("06_CuSO4_Conc_Low_005M.png", "07_CuSO4_Conc_Med_025M.png", "08_CuSO4_Conc_High_100M.png"),
        ("CuSO4 0.05 M (120 mL)", "CuSO4 0.25 M (120 mL)", "CuSO4 1.00 M (120 mL)"),
        "CuSO4_Concentration_Strip.png",
    )
    make_strip(
        folder,
        ("09_NO2_OpenAir_Onset.png", "10_NO2_OpenAir_Developed.png", "11_NO2_OpenAir_Dispersing.png"),
        (f"NO2 Onset (op={op09:.2f})", f"NO2 Developed (op={op10:.2f})", f"NO2 Dispersing (op={op11:.2f})"),
        "NO2_OpenAir_Strip.png",
    )
    return results


def capture():
    for api, width, height in (("dx12", 1920, 1080), ("dx11", 1280, 720)):
        check_idle()
        folder = REPORTS / "VisualReview" / f"Phase7_RealismKit_{api}_{width}x{height}_vi"
        folder.mkdir(parents=True, exist_ok=True)
        PHASE.mkdir(parents=True, exist_ok=True)
        log = PHASE / f"{api}.log"
        saved = ROOT / "Saved"
        saved.mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(dir=saved, prefix="RealismKit-") as sandbox:
            info = subprocess.STARTUPINFO()
            info.dwFlags |= subprocess.STARTF_USESHOWWINDOW
            info.wShowWindow = 0
            command = [
                EDITOR, ROOT / "ChemistryLabUE5.uproject", "-game", f"-{api}", "-windowed",
                "-ForceRes", f"-ResX={width}", f"-ResY={height}", "-NoVSync", "-NoSound",
                "-NoScreenMessages", "-unattended", "-nop4", "-nosplash", "-LabVisualReview",
                "-LabRealismReview", "-ReviewLanguage=vi", f"-UserDir={sandbox}", f"-abslog={log}",
            ]
            if api == "dx11":
                command.append("-LabPotato")
            start_ns = time.time_ns()
            subprocess.run(command, check=True, timeout=900, startupinfo=info)
        results = check_review(folder, log, start_ns, width, height)
        (PHASE / f"{api}.json").write_text(json.dumps(results, indent=2) + "\n", encoding="utf-8")
        print(f"PASS {api} {width}x{height} vi ({len(results)} frames)", flush=True)


if __name__ == "__main__":
    capture()
