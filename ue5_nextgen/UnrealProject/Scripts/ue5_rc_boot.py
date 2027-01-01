"""Timed release smoke through the repaired bootstrap, without the review flag."""
import ctypes as ct
from ctypes import wintypes as wt
import json
from pathlib import Path
import subprocess
import time

import psutil

from ue5_rc_review import archive,game,phase,root

api=ct.WinDLL("user32",use_last_error=True)
callback=ct.WINFUNCTYPE(wt.BOOL,wt.HWND,wt.LPARAM)
api.GetWindowThreadProcessId.argtypes=(wt.HWND,ct.POINTER(wt.DWORD))
api.GetClientRect.argtypes=(wt.HWND,ct.POINTER(wt.RECT))
api.IsHungAppWindow.argtypes=(wt.HWND,)
api.PostMessageW.argtypes=(wt.HWND,wt.UINT,wt.WPARAM,wt.LPARAM)


def launch(tier):
    assert not any(x in subprocess.check_output(["tasklist","/fo","csv"],text=True).lower()
                   for x in ("unrealeditor","chemistrylabue5","automationtool","unrealbuildtool"))
    dx="dx11" if tier=="Potato" else "dx12"
    flags=(archive/f"Play_{tier}_{dx.upper()}.cmd").read_text("ascii").split('.exe"')[-1].split()
    assert "-"+dx in flags and "-Lab"+tier in flags
    user=root/"Saved"/"RC"/f"Boot-{dx}-{time.time_ns()}"
    user.mkdir(parents=True)
    info=subprocess.STARTUPINFO()
    info.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    info.wShowWindow=0
    start=time.monotonic()
    process=psutil.Popen([archive/(game+".exe"),*flags,"-windowed","-unattended","-nosplash",
                          f"-UserDir={user}"],cwd=archive,startupinfo=info)
    child=None
    samples=[]
    while time.monotonic()-start<180 and process.poll() is None:
        if child is None:
            child=next((p for p in process.children(recursive=True)
                        if p.name().lower()==(game+"-win64-shipping.exe").lower()),None)
        if child is not None:
            windows=[]
            @callback
            def collect(hwnd,_):
                pid=wt.DWORD()
                api.GetWindowThreadProcessId(hwnd,ct.byref(pid))
                if pid.value==child.pid:
                    rect=wt.RECT()
                    if api.GetClientRect(hwnd,ct.byref(rect)) and rect.right>=800 and rect.bottom>=450:
                        windows.append((hwnd,rect.right,rect.bottom))
                return True
            api.EnumWindows(collect,0)
            if windows:
                handle,w,h=max(windows,key=lambda x:x[1]*x[2])
                if not api.IsHungAppWindow(handle):
                    samples.append(round(time.monotonic()-start,2))
                if len(samples)>12 and samples[-1]-samples[0]>=20:
                    assert api.PostMessageW(handle,0x10,0,0)
                    break
        time.sleep(.5)
    else:
        raise RuntimeError((dx,process.poll(),samples))
    code=process.wait(timeout=90)
    assert code==0 and not list(user.rglob("CrashContext.runtime-xml"))
    return dict(flags=flags,seconds=round(time.monotonic()-start,2),client=[w,h],
                first_response=samples[0],last_response=samples[-1],responsive_samples=len(samples),
                shutdown="WM_CLOSE",exit=code)


if __name__=="__main__":
    results={}
    for tier in ["Potato","Ultra"]:
        results[tier]=launch(tier)
        print(tier,results[tier],flush=True)
        (phase/"Bootstrap.json").write_text(json.dumps(results,indent=2),encoding="utf8")
