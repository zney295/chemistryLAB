"""Measure the first five visual review poses in standalone Development on DX12 High."""
import json
import re
import subprocess
import sys
import time
from pathlib import Path

from PIL import Image


def measure():
    root = Path(__file__).resolve().parents[1]
    reports = root.parent / "Reports"
    phase4 = "--phase4a" in sys.argv
    phase3 = "--phase3" in sys.argv
    folder = reports / "VisualReview" / ("Phase4A_HighBenchmark" if phase4 else "Phase3_HighBenchmark" if phase3 else "HighBenchmark")
    target = reports / ("Phase4A/Benchmark.json" if phase4 else "Phase3/BenchmarkAfter.json" if phase3 else "benchmark_high.json")
    pour="--pour" in sys.argv
    if pour:
        folder=reports/"VisualReview/Phase6_3_HighBenchmark"
        target=reports/"Phase6_3_PourVFX/benchmark_high.json"
    target.parent.mkdir(parents=True, exist_ok=True)
    folder.mkdir(parents=True, exist_ok=True)
    editor = Path.home() / "Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe"
    if "UnrealEditor" in subprocess.check_output(["tasklist", "/fo", "csv"], text=True):
        raise RuntimeError("Close Unreal Editor before running the benchmark")
    log = root / "Saved/LabHighBenchmark.log"
    from phase5_capture import pre_benchmark_gpu, gpu_idle_sample
    from ue5_idle import wait_for_unreal_idle
    wait_for_unreal_idle()
    if pour:
        log=target.with_suffix(".log")
    before=pre_benchmark_gpu("--require-idle" in sys.argv)
    print("GPU before launch",before,flush=True)
    started = time.time()
    startup = subprocess.STARTUPINFO()
    startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    startup.wShowWindow = 0
    subprocess.run([editor, root / "ChemistryLabUE5.uproject", "-game", "-dx12", "-windowed",
                    "-ResX=1920", "-ResY=1080", "-ForceRes", "-NoVSync", "-NoSound",
                    "-NoScreenMessages", "-unattended", "-nop4", "-nosplash", "-LabVisualReview",
                    "-LabHighBenchmark", *(["-LabPourPlay"] if pour else []), *(["-LabPhase4Benchmark"] if phase4 else ["-LabPhase3Benchmark"] if phase3 else []), f"-abslog={log}"], check=True, timeout=900, startupinfo=startup)
    lines = log.read_text(encoding="utf8", errors="replace")
    assert log.stat().st_mtime >= started and "LogD3D12RHI:" in lines
    assert not any(error in lines for error in ("Ensure condition failed", "Fatal error"))
    poses = []
    for name, tier, scale, count, fps, p95, worst, gpu in re.findall(
            r"LAB_BENCH (\w+) tier=(\d+) scale=([\d.]+) frames=(\d+) fps=([\d.]+) "
            r"p95_ms=([\d.]+) max_ms=([\d.]+) gpu=([^\r\n]+)", lines):
        assert int(tier) == 2 and float(scale) == 85 and int(count) == 300
        shot = folder / (name + ".png")
        with Image.open(shot) as im:
            assert im.size == (1920, 1080) and shot.stat().st_mtime >= started
        poses.append(dict(name=name, frames=int(count), fps=float(fps), p95_ms=float(p95),
                          max_ms=float(worst), screenshot=shot.relative_to(reports).as_posix()))
    assert [int(p["name"][:2]) for p in poses] == [1, 2, 3, 4, 5]
    result = dict(build="Development -game", gpu=gpu.strip(), rhi="DX12", tier="High", scale=85,
                  size=[1920, 1080], warmup_frames_per_pose=120, target_fps=60,
                  metric="Wall time between player ticks, fixed cameras, no audio. Pose 03 uses staged effects.",
                  target_p95_ms=16.67,
                  all_poses_at_target=all(p["fps"] >= 60 and p["p95_ms"] <= 16.67 for p in poses), poses=poses)
    result.update(gpu_before_launch=before,gpu_after_exit=gpu_idle_sample())
    target.write_text(json.dumps(result, indent=2) + "\n", encoding="utf8")
    print(result)
    if not result["all_poses_at_target"]:
        raise SystemExit("High DX12 missed the 60 FPS or 16.67 ms P95 gate")


if __name__ == "__main__":
    if "--phase6" in sys.argv:
        from phase5_capture import run
        run("benchmark",revision="_P6"+sys.argv[sys.argv.index("--phase6")+1])
    elif "--phase5" in sys.argv:
        from phase5_capture import run
        edition="Demo" if "--demo" in sys.argv else "Full" if "--shipping" in sys.argv else "Dev"
        w,h=(1280,720) if "--potato" in sys.argv else (1920,1080)
        run("benchmark",w,h,edition,"_Final" if "--final" in sys.argv else "")
    elif "--phase4b" in sys.argv:
        from ue5_rc_review import run
        run("benchmark",1920,1080,"--shipping" in sys.argv)
    else:
        measure()
