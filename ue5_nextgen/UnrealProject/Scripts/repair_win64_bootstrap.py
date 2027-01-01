"""Repair a blank UE 5.9 Win64 bootstrap when UAT reports End update resource (False/5)."""
import ctypes as ct
from pathlib import Path
import shutil
import sys
import tempfile

folder = Path(sys.argv[1]).resolve()
launcher = folder / "ChemistryLabUE5.exe"
target = r"ChemistryLabUE5\Binaries\Win64\ChemistryLabUE5-Win64-Shipping.exe"
if not (folder / target).is_file():
    raise FileNotFoundError(target)
api = ct.WinDLL("kernel32", use_last_error=True)
api.BeginUpdateResourceW.restype = ct.c_void_p
with tempfile.TemporaryDirectory(dir=folder.parent) as temp:
    copy = Path(temp) / launcher.name
    shutil.copyfile(launcher, copy)
    handle = ct.c_void_p(api.BeginUpdateResourceW(str(copy), False))
    if not handle:
        raise ct.WinError(ct.get_last_error())
    for key, value in [(201, target), (202, "ChemistryLabUE5"), (205, "")]:
        data = (value + "\0").encode("utf-16-le")
        if not api.UpdateResourceW(handle, 10, key, 0, data, len(data)):
            error = ct.get_last_error()
            api.EndUpdateResourceW(handle, True)
            raise ct.WinError(error)
    if not api.EndUpdateResourceW(handle, False):
        raise ct.WinError(ct.get_last_error())
    copy.replace(launcher)
