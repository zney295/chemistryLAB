"""Exercise settings, gravity, glass and optical materials in an isolated UE game."""
import json
import re
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from PIL import Image, ImageChops, ImageStat
from ue5_idle import wait_for_unreal_idle

root = Path(__file__).resolve().parents[1]
editor = Path.home() / "Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe"
api = "DX11" if "--potato" in sys.argv else "DX12"
width, height = (1280, 720) if api == "DX11" else (1920, 1080)
output = root.parent / "Reports/VisualReview" / ("Polish_" + api)
menus = "--menus" in sys.argv
if menus:
    output /= "Menus"
output.mkdir(parents=True, exist_ok=True)
log = root / "Saved" / ("Polish_" + api + ("_Menus" if menus else "") + ".log")
wait_for_unreal_idle()
start = time.time()
with tempfile.TemporaryDirectory(dir=root / "Saved", prefix="PolishReview-") as user:
    args = [editor, root / "ChemistryLabUE5.uproject", "-game", "-" + api.lower(), "-windowed", "-ForceRes",
            f"-ResX={width}", f"-ResY={height}", "-NoWindowBorder", "-NoSound", "-NoScreenMessages",
            "-unattended", "-nop4", "-nosplash", "-LabPotato" if api == "DX11" else "-LabUltra",
            "-ExecCmds=t.MaxFPS 30", "-LabNeonReview", "-LabPolishReview", f"-UserDir={user}", f"-abslog={log}"]
    if menus:
        args.append("-LabPolishMenus")
    subprocess.run(args, timeout=450, check=True, creationflags=subprocess.CREATE_NO_WINDOW)
lines = log.read_text(encoding="utf-8", errors="replace")
issues = [s for s in lines.splitlines() if any(token in s for token in (
    "LAB_POLISH_FAIL", "Fatal error", "Ensure condition failed", "Failed to compile Material",
    "Could not find Glyph Index 0", "LogShaderCompilers: Error:", "LogMaterial: Error:"))]
menu_pages = ("Home", "Video", "Audio", "Controls", "Access", "Cabinet", "General",
              "Journal", "Achievements", "TutorialFirst", "TutorialBurner")
expected = 12 * len(menu_pages) if menus else 18
if issues or f"LAB_POLISH_PASS frames={expected}" not in lines:
    raise RuntimeError(issues[:4] or str(log))
assert ("LogD3D11RHI:" if api == "DX11" else "LogD3D12RHI:") in lines, log
if not menus:
    assert "LAB_REDUCED_BURST_PASS" in lines, log
previews = [tuple(map(float, row)) for row in re.findall(
    r"LAB_PREVIEW y=([0-9.]+) scroll=([0-9.]+) x=([0-9.]+) w=([0-9.]+) h=([0-9.]+)", lines)]
assert len(previews) == (0 if menus else 4)
for before, after in zip(previews[::2], previews[1::2]):
    assert after[1] > before[1] + 1, ("options did not scroll", previews)
    assert all(abs(after[i]-before[i]) < .5 for i in (0, 2, 3, 4)), previews
images = re.findall(r"LAB_POLISH_FRAME ([-\w]+)", lines)
assert len(images) == len(set(images)) == expected
layout = []
if menus:
    languages = json.loads((root / "Content/Data/localization.json").read_text(encoding="utf-8"))
    assert set(images) == {f"{code}_{index}" for code in languages for index in range(len(menu_pages))}
    for name, count, flags in re.findall(r"LAB_MENU_LAYOUT ([-\w]+) (\d+)([^\r\n]*)", lines):
        code, index = name.rsplit("_", 1)
        layout.append(dict(image=name, lang=code, page=menu_pages[int(index)], labels=int(count),
                           warnings=flags.strip().split("\t") if flags.strip() else []))
    assert [row["image"] for row in layout] == images and all(row["labels"] for row in layout)
    print("Slate labels", sum(row["labels"] for row in layout),
          "bounds to review", sum(len(row["warnings"]) for row in layout))
for name in images:
    file = output / (name + ".png")
    assert file.stat().st_mtime >= start
    with Image.open(file) as frame:
        assert frame.size == (width, height) and ImageStat.Stat(frame.convert("L")).stddev[0] > 5
changes = {}
for i, (y, _, x, w, h) in enumerate(previews[::2]):
    # Exclude the heading. An unmoving but stale preview must not pass.
    rect = tuple(round(v) for v in (x, y+h*.3, x+w, y+h))
    assert 0 <= rect[0] < rect[2] <= width and 0 <= rect[1] < rect[3] <= height, rect
    pair = images[1+i*2:3+i*2]
    with Image.open(output/(pair[0]+".png")) as a, Image.open(output/(pair[1]+".png")) as b:
        delta = ImageChops.difference(a.crop(rect).convert("L"), b.crop(rect).convert("L"))
        changes[pair[0]] = sum(delta.histogram()[12:])
        assert changes[pair[0]] > 100, (pair, rect, changes)
(output / "review.json").write_text(json.dumps(dict(api=api, previews=previews, captures=images,
                                                   changed_pixels=changes, layout=layout), indent=2)+"\n")
print("LAB_POLISH_PASS", api, len(images), "frames", previews)
