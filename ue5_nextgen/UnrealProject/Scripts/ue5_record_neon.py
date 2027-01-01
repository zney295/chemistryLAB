"""Record a dedicated -game review window (Windows Graphics Capture + PyAV)."""
import ctypes as ct
from ctypes import wintypes as wt
from fractions import Fraction
from pathlib import Path
import subprocess
import sys
import tempfile
import time

import av
from windows_capture import WindowsCapture

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT.parent / "Reports/PlaytestVideo_Fix"
EDITOR = Path.home() / "Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe"
USER = ct.windll.user32
USER.SetProcessDPIAware()


def window(pid, w, h):
    matches = []

    @ct.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)
    def visit(hwnd, _):
        owner, rect = wt.DWORD(), wt.RECT()
        USER.GetWindowThreadProcessId(hwnd, ct.byref(owner))
        if owner.value == pid and USER.IsWindowVisible(hwnd):
            USER.GetClientRect(hwnd, ct.byref(rect))
            if rect.right == w and rect.bottom == h:
                matches.append(hwnd)
        return True

    USER.EnumWindows(visit, 0)
    return matches[0] if matches else None


def record(proc, path, w, h):
    end = time.monotonic() + 420
    while proc.poll() is None and time.monotonic() < end:
        hwnd = window(proc.pid, w, h)
        if hwnd:
            break
        time.sleep(.025)
    else:
        raise RuntimeError("Review viewport unavailable")
    capture = WindowsCapture(cursor_capture=False, draw_border=False, window_hwnd=hwnd)
    start = last = None
    count = 0
    errors = []
    with av.open(str(path), "w") as movie:
        video = movie.add_stream("h264_nvenc", rate=30)
        video.codec_context.width, video.codec_context.height, video.codec_context.pix_fmt = w, h, "yuv420p"
        video.codec_context.time_base = Fraction(1, 90000)
        video.codec_context.options = {"preset": "p4", "cq": "15", "rc": "vbr", "b": "0", "bf": "0"}
        video.time_base = Fraction(1, 90000)

        @capture.event
        def on_frame_arrived(frame, control):
            nonlocal start, last, count
            try:
                if frame.width < w or frame.height < h:
                    return
                if start is None:
                    start = frame.timespan
                    wall = time.time()
                    path.with_suffix(".start").write_text(str(wall), encoding="ascii")
                    print("Capture", proc.pid, hwnd, frame.width, frame.height, wall, flush=True)
                pts = round((frame.timespan - start) * .009)
                if last is not None and pts - last < 1450:
                    return
                last = pts
                x = (frame.width-w)//2
                y = max(0, frame.height-h-x)
                sample = av.VideoFrame.from_ndarray(frame.frame_buffer[y:y+h, x:x+w], format="bgra")
                sample.pts, sample.time_base = pts, video.time_base
                for packet in video.encode(sample):
                    movie.mux(packet)
                count += 1
            except Exception as exc:
                errors.append(str(exc))
                control.stop()

        @capture.event
        def on_closed():
            pass

        handle = capture.start_free_threaded()
        try:
            proc.wait(timeout=420)
        finally:
            if not handle.is_finished():
                handle.stop()
            for packet in video.encode():
                movie.mux(packet)
    if errors or proc.returncode or count < 50:
        raise RuntimeError((errors, proc.returncode, count))
    print(path, count, last/90000, flush=True)


def run(api, continuous=False, stills=False):
    tasks = subprocess.check_output(["tasklist", "/fo", "csv"], text=True)
    if any(name in tasks for name in ("UnrealEditor", "AutomationTool", "UnrealBuildTool")):
        raise RuntimeError("Wait for the current Unreal task")
    w, h = (1920, 1080) if api == "dx12" else (1280, 720)
    dest = OUT / "Review/GPU" if stills else OUT / "Review/Continuous" if continuous else OUT
    dest.mkdir(exist_ok=True, parents=True)
    log = dest / (api + ".log")
    with tempfile.TemporaryDirectory(dir=ROOT / "Saved", prefix="NeonReview-") as sandbox:
        args = [EDITOR, ROOT / "ChemistryLabUE5.uproject", "-game", "-" + api, "-windowed",
                "-ForceRes", f"-ResX={w}", f"-ResY={h}", "-WinX=0", "-WinY=0", "-NoWindowBorder",
                "-NoSound", "-NoScreenMessages", "-unattended", "-nop4", "-nosplash", "-LabNeonReview",
                "-LabUltra" if api == "dx12" else "-LabPotato", "-ExecCmds=t.MaxFPS 30",
                f"-UserDir={sandbox}", f"-abslog={log}"]
        if continuous:
            args.append("-LabNeonContinuous")
        if stills:
            args.append("-LabNeonStills")
            log.with_suffix(".start").write_text(str(time.time()), encoding="ascii")
            subprocess.run(args, timeout=420, creationflags=subprocess.CREATE_NO_WINDOW, check=True)
            if "NEON_STILLS_COMPLETE frames=4" not in log.read_text("utf-8", errors="replace"):
                raise RuntimeError("Incomplete GPU capture")
            print(api, "GPU readback complete", flush=True)
            return
        proc = subprocess.Popen(args, creationflags=subprocess.CREATE_NO_WINDOW)
        try:
            record(proc, dest / (api + ".mp4"), w, h)
        finally:
            if proc.poll() is None:
                proc.terminate()
                proc.wait()
    if "NEON_COMPLETE" not in log.read_text("utf-8", errors="replace"):
        raise RuntimeError("Incomplete timeline")


if __name__ == "__main__":
    for target in [arg for arg in sys.argv[1:] if arg != "--continuous"] or ("dx12", "dx11"):
        assert target in ("dx12", "dx11")
        run(target, "--continuous" in sys.argv)
        if "--continuous" not in sys.argv:
            run(target, stills=True)
