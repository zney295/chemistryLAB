"""Exercise saved reflection data in a fresh editor and its PIE play world."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import time
import traceback


def verify_pie():
    from ue5_idle import wait_for_unreal_idle
    wait_for_unreal_idle()
    project = Path(__file__).resolve().parents[1]
    editor = Path.home() / "Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
    rhi = "dx12" if "--dx12" in sys.argv else "dx11"
    log = project / "Saved" / ("CabinetPIE_" + rhi + ".log")
    start = time.time()
    info = subprocess.STARTUPINFO()
    info.dwFlags |= subprocess.STARTF_USESHOWWINDOW
    info.wShowWindow = 0
    with tempfile.TemporaryDirectory(dir=project/"Saved",prefix="CabinetPIE-") as user:
        subprocess.run([editor,project/"ChemistryLabUE5.uproject",f"-ExecutePythonScript={Path(__file__).resolve()}",
                        f"-UserDir={user}",f"-abslog={log}","-unattended","-nop4","-nosplash","-NoSound","-"+rhi],
                       check=True,timeout=1200,startupinfo=info)
    lines = log.read_text("utf8",errors="replace")
    assert log.stat().st_mtime >= start and "LAB_PIE_REFLECTIONS_PASS" in lines,log
    assert ("LogD3D12RHI:" if rhi=="dx12" else "LogD3D11RHI:") in lines,log
    assert all(key not in lines for key in ("Ensure condition failed","Fatal error","LogPython: Error:",
               "REFLECTION CAPTURES NEED TO BE REBUILT","Failed to compile Material")),log
    counts = [line.split("LAB_REFLECTIONS world=")[1] for line in lines.splitlines() if "LAB_REFLECTIONS world=" in line]
    assert len(counts)>=2 and all(line.endswith("built=1 unbuilt=0") for line in counts),counts
    report = project.parent/"Reports/Cabinet"
    report.mkdir(parents=True,exist_ok=True)
    (report/f"PIE_{rhi}.json").write_text(json.dumps(dict(rhi=rhi,frames=90,worlds=counts),indent=2)+"\n","utf8")
    print("PIE PASS",rhi,counts)


try:
    import unreal as ue
except ModuleNotFoundError:
    if __name__ != "__main__":
        raise
    verify_pie()
    sys.exit(0)

editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
started = time.monotonic()
frames = 0
stopping = False


def finish():
    ue.unregister_slate_post_tick_callback(callback)
    ue.EditorPythonScripting.set_keep_python_script_alive(False)


def tick(_dt):
    global frames, stopping
    try:
        if time.monotonic()-started > 180:
            raise RuntimeError("PIE did not complete in time")
        if stopping:
            if not levels.is_in_play_in_editor():
                ue.log("LAB_PIE_REFLECTIONS_PASS")
                finish()
            return
        if not levels.is_in_play_in_editor():
            return
        world = editor.get_game_world()
        if not world or not ue.GameplayStatics.get_player_pawn(world,0):
            return
        frames += 1
        if frames < 90:
            return
        if not ue.LabSimSubsystem.build_lab_reflections(world,False):
            raise RuntimeError("Missing reflection data in play world")
        stopping = True
        levels.editor_request_end_play()
    except Exception:
        ue.log_error(traceback.format_exc())
        finish()


if not levels.load_level("/Game/Maps/L_ChemistryLab"):
    raise RuntimeError("Lab map missing")
if not ue.LabSimSubsystem.build_lab_reflections(editor.get_editor_world(),False):
    raise RuntimeError("Reflection data missing on editor reload")
levels.editor_request_begin_play()
ue.EditorPythonScripting.set_keep_python_script_alive(True)
callback = ue.register_slate_post_tick_callback(tick)
