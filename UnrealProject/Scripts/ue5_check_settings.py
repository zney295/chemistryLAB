"""Exercise the actual Slate controls and restart UE with disposable settings."""
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
from ue5_idle import wait_for_unreal_idle

root = Path(__file__).resolve().parents[1]
saved = root / "Saved"
report = root.parent / "Reports" / ("Waves" if "--waves" in sys.argv else "Phase6_3_PourVFX" if "--pour" in sys.argv else "Overnight_Phase5" if "--phase5" in sys.argv else "Phase4B" if "--phase4b" in sys.argv else "Phase4A" if "--phase4a" in sys.argv else "Phase3" if "--phase3" in sys.argv else "Phase2" if "--phase2" in sys.argv else "Phase1")
editor = Path.home() / "Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"


def run():
    report.mkdir(parents=True, exist_ok=True)
    saved.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=saved, prefix="SettingsTest-") as sandbox:
        for phase in ("Write", "Read"):
            log = saved / f"LabSettings{phase}.log"
            wait_for_unreal_idle()
            args = [editor, root / "ChemistryLabUE5.uproject", "-game", "-LabSettingsTest",
                    f"-UserDir={sandbox}", f"-GAMEUSERSETTINGSINI={sandbox}/GameUserSettings.ini",
                    "-nullrhi", "-unattended", "-nosound", "-nosplash", "-nop4", f"-abslog={log}"]
            if phase == "Read":
                args.append("-LabReadSettings")
            subprocess.run(args, timeout=600, check=True, creationflags=subprocess.CREATE_NO_WINDOW,
                           stdout=subprocess.DEVNULL)
            text = log.read_text(encoding="utf8", errors="replace")
            for line in text.splitlines():
                if "LAB_SETTINGS_DATA" in line or "Settings check failed" in line:
                    print(line, flush=True)
            if "LAB_SETTINGS_PASS" not in text or "Ensure condition failed" in text:
                raise RuntimeError(f"Check {log}")
            print("LAB_SETTINGS_PASS", phase, flush=True)
    (report / "SettingsRestart.json").write_text(json.dumps(
        {"write": "passed", "restart": "passed", "renderer": "NullRHI"}, indent=2), encoding="utf8")


if __name__ == "__main__":
    run()
