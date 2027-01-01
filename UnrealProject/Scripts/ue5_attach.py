"""Executed only by ConnectUE.cmd in the project Editor, never on game startup."""
import os
from pathlib import Path
import runpy
import time
import unreal as ue

smoke = "-LabConnectSmoke" in ue.SystemLibrary.get_command_line().split()
try:
    root = Path(__file__).resolve().parents[1]
    source = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())).resolve()
    if source != root:
        raise RuntimeError("ConnectUE target is not this project")
    bridge = Path(os.environ["LOCALAPPDATA"]) / "codex-connect/unreal-mcp"
    runpy.run_path(str(bridge / "attach.py"))
    ue.log("LAB_CONNECT_READY")
except Exception:
    if smoke:
        ue.SystemLibrary.quit_editor()
    raise

if smoke:
    # This editor was launched solely for the connection test. No user sessions are closed.
    until = time.monotonic() + 30

    def finish(_delta):
        if time.monotonic() >= until:
            ue.unregister_slate_post_tick_callback(handle)
            ue.SystemLibrary.quit_editor()

    handle = ue.register_slate_post_tick_callback(finish)
