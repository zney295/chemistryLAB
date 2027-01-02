"""Select Classroom through the first Accessibility page of a Shipping matrix."""
import ctypes as ct
from ctypes import wintypes as wt
import json
from pathlib import Path
import time

from phase5_run import project


def select_classroom(proc):
    # The matrix reuses one lab. Each return from titration to Career would
    # penalize this same profile for the preceding locale's corrosive sample.
    required = {"-LabRCMatrix", "-LabRCReview", "-Lab5Shell", "-LabWaveSamples", "-unattended"}
    scratch, = [Path(arg.split("=", 1)[1]).resolve() for arg in proc.args if arg.startswith("-UserDir=")]
    if not required.issubset(proc.args) or scratch.parent != project / "Saved/Phase5":
        raise RuntimeError("Expected a disposable matrix session")
    review = scratch / "Saved/LabRC"
    previous = review / "en/Settings_GoldFrame.png"
    deadline = time.monotonic() + 120
    while not previous.exists():
        if proc.poll() is not None or time.monotonic() >= deadline:
            raise RuntimeError("Matrix did not reach Settings")
        time.sleep(.01)

    user = ct.WinDLL("user32", use_last_error=True)
    user.GetWindowThreadProcessId.argtypes = (wt.HWND, ct.POINTER(wt.DWORD))
    user.GetClassNameW.argtypes = (wt.HWND, wt.LPWSTR, ct.c_int)
    user.PostMessageW.argtypes = (wt.HWND, wt.UINT, wt.WPARAM, wt.LPARAM)
    windows = []

    def owned(hwnd):
        pid = wt.DWORD()
        user.GetWindowThreadProcessId(hwnd, ct.byref(pid))
        return pid.value == proc.pid and proc.poll() is None

    @ct.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)
    def collect(hwnd, _):
        if owned(hwnd):
            name = ct.create_unicode_buffer(128)
            user.GetClassNameW(hwnd, name, len(name))
            if name.value == "UnrealWindow":
                windows.append(hwnd)
        return True

    user.EnumWindows(collect, 0)
    hwnd, = windows
    # Allow Slate to enter Access during its >=100 ms review interval.
    time.sleep(.045)
    profile = json.loads((review / "ReviewProfile.json").read_text("utf-8-sig"))
    if profile["bClassroom"] or (review / "en/Settings_Access.png").exists():
        raise RuntimeError("Unexpected initial settings or missed Accessibility page")
    # Back, five settings tabs, Defaults, Apply, Classroom, Enter. Only post
    # to our own hidden game window. Never send input to the active desktop.
    for key in [9] * 9 + [13]:
        scan = (user.MapVirtualKeyW(key, 0) << 16) | 1
        for message, bits in ((0x100, scan), (0x101, scan | 0xc0000000)):
            if not owned(hwnd) or not user.PostMessageW(hwnd, message, key, bits):
                raise RuntimeError("Could not select Classroom in the matrix window")
