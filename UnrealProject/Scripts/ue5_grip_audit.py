"""Capture isolated grip and action reviews using the UE 5.9 editor build."""
import argparse
import json
from pathlib import Path
import re
import subprocess
import tempfile
import time
import uuid

from PIL import Image
from ue5_idle import wait_for_unreal_idle

ROOT = Path(__file__).resolve().parents[1]
PROJECT = ROOT / "ChemistryLabUE5.uproject"
EDITOR = Path.home() / "Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe"
OUTPUT = ROOT.parent / "Reports/VisualReview/GripAudit"
TOOLS = """GraduatedPipette TransferPipette Thermometer DigitalPhProbe GlassRod
TubeBrush PowderSpatula MetalTongs AlcoholLamp BunsenBurner FilterFunnel
TestTubeClamp GasStopper Colorimeter WeighingBoat ReagentBottle PowderJar
AlkaliJar TitrationBurette""".split()


def check_capture(log, start, dimensions, tools):
    lines = log.read_text(encoding="utf-8", errors="replace")
    count = len(tools)
    expected = [f"{i:02}_{name}" for i, name in enumerate(tools, 1)]
    runs = re.findall(r"NEON_GRIP_RUN id=([0-9a-fA-F]{32})\b", lines)
    ready = re.findall(r"NEON_GRIP_READY (\w+) elapsed=", lines)
    complete = re.findall(r"NEON_GRIP_AUDIT_COMPLETE count=(\d+)", lines)
    if (len(runs) != 1 or ready != expected or complete != [str(count)] or
            any(s in lines for s in ("NEON_GRIP_AUDIT_FAIL", "Fatal error", "Ensure condition failed"))):
        raise RuntimeError(f"Incomplete or invalid grip run. Inspect {log}")
    folder = OUTPUT / runs[0]
    if sorted(p.stem for p in folder.glob("*.png")) != expected:
        raise RuntimeError(f"Unexpected screenshot set in {folder}")
    for name in expected:
        path = folder / (name + ".png")
        if path.stat().st_mtime < start:
            raise RuntimeError(f"Old frame {path}")
        with Image.open(path) as image:
            if image.format != "PNG" or image.size != dimensions:
                raise RuntimeError(f"Invalid frame format or dimensions {path}")
            image.load()
            low, high = image.convert("L").getextrema()
            if low == high:
                raise RuntimeError(f"Blank frame {path}")
    return folder


def capture(potato, reduced, actions, wide=False, reach=False):
    wait_for_unreal_idle()
    api, size = ("dx11", (1280, 720)) if potato else ("dx12", (2560 if wide else 1920, 1080))
    mode = "reach" if reach else "actions" if actions else "hold"
    tools = ["Cap", "Pour", "Drawer"] if reach else TOOLS[:5] if actions else TOOLS
    tag = f"{api}_{mode}_{'reduced' if reduced else 'normal'}"
    if wide:
        tag += "_wide"
    OUTPUT.mkdir(parents=True, exist_ok=True)
    log = OUTPUT / f"{tag}_{uuid.uuid4().hex}.log"
    (ROOT / "Saved").mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=ROOT / "Saved", prefix="GripAudit-") as profile:
        args = [EDITOR, PROJECT, "-game", "-" + api, "-windowed", "-ForceRes",
                f"-ResX={size[0]}", f"-ResY={size[1]}", "-NoWindowBorder", "-NoSound",
                "-NoScreenMessages", "-unattended", "-nop4", "-nosplash",
                "-LabPotato" if potato else "-LabUltra", "-ExecCmds=t.MaxFPS 30",
                "-LabNeonReview", "-LabGripAudit", f"-UserDir={profile}", f"-abslog={log}"]
        if reduced:
            args.append("-LabGripReduced")
        if actions:
            args.append("-LabGripActions")
        if reach:
            args.append("-LabGripReach")
        print(f"Starting {tag}, log {log}", flush=True)
        start = time.time()
        subprocess.run(args, check=True, timeout=420, creationflags=subprocess.CREATE_NO_WINDOW)
        folder = check_capture(log, start, size, tools)
    info = dict(mode=mode, api=api, size=size, reduced_motion=reduced, log=log.name,
                frames=len(tools), capture_passed=True, visual_review="pending")
    (folder / "capture.json").write_text(json.dumps(info, indent=2)+"\n", encoding="utf-8")
    print(f"Captured {info['frames']} images. Visual review pending in {folder}", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    display = parser.add_mutually_exclusive_group()
    display.add_argument("--potato", action="store_true", help="Use DX11 and 1280x720")
    display.add_argument("--wide", action="store_true", help="Check sleeve clearance on DX12 at 2560x1080")
    motion = parser.add_mutually_exclusive_group()
    motion.add_argument("--reduced", action="store_true", help="Use reduced motion")
    motion.add_argument("--reach", action="store_true", help="Capture cap, pour and drawer contact in motion")
    opts = parser.parse_args()
    if opts.reach:
        capture(opts.potato, False, False, opts.wide, reach=True)
    else:
        for do_actions in (False, True):
            capture(opts.potato, opts.reduced, do_actions, opts.wide)
