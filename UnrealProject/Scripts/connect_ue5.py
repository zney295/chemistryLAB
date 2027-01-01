"""Opt-in local ConnectUE launcher. Never overwrite a connector or editor session."""
import argparse
import csv
import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import time

root = Path(__file__).resolve().parents[1]
project = root / "ChemistryLabUE5.uproject"
bridge = Path(os.environ["LOCALAPPDATA"]) / "codex-connect/unreal-mcp"
editor = Path.home() / "Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe"
level = "/Game/Maps/L_ChemistryLab"


def configured():
    for file in (bridge/"local.json", bridge/"live.py", bridge/"attach.py", project, editor):
        if not file.is_file():
            raise RuntimeError(f"Missing {file}")
    configured_project = Path(json.loads((bridge/"local.json").read_text("utf-8-sig"))["project"])
    if configured_project.resolve() != project.resolve():
        raise RuntimeError(f"ConnectUE is configured for another project: {configured_project}")


def check_live(expected_pid=None):
    sys.path.insert(0, str(bridge))
    try:
        import live
        state = live.execute("ue5_live", {})
    finally:
        sys.path.pop(0)
    if Path(state["project"]).resolve() != root:
        raise RuntimeError(f'Wrong Editor project: {state["project"]} (PID {state["pid"]})')
    if expected_pid is not None and state["pid"] != expected_pid:
        raise RuntimeError("Another Editor owns this connection")
    if state["map"].split(".", 1)[0] != level or state["actors"] < 1:
        raise RuntimeError(f'Unexpected map or empty scene: {state["map"]}')
    return state


def launch(smoke, port):
    apps = csv.reader(subprocess.check_output(["tasklist", "/fo", "csv", "/nh"],
                                             text=True, errors="replace").splitlines())
    if any(row and row[0].lower() in {"unrealeditor.exe", "unrealeditor-cmd.exe",
             "automationtool.exe", "unrealbuildtool.exe"} for row in apps):
        raise RuntimeError("UE is busy. Use --status to check the live project. Save and close any other Editor first.")
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", port))
    log = root / "Saved/ConnectUE.log"
    log.parent.mkdir(exist_ok=True)
    script = Path(__file__).with_name("ue5_attach.py").as_posix()
    if " " in script:
        script = f'"{script}"'
    args = [editor, project, "-NoSplash", "-NoLiveCoding", "-NoCompile", "-NoP4",
            f"-ModelContextProtocolPort={port}", f"-abslog={log}",
            f"-ExecCmds=py {script}"]
    startup = None
    if smoke:
        args.extend(["-LabConnectSmoke", "-RenderOffscreen", "-unattended", "-NoSound", "-dx11",
                     "-corelimit=3"])
        startup = subprocess.STARTUPINFO()
        startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
        startup.wShowWindow = 0
    process = subprocess.Popen(args, cwd=root, startupinfo=startup)
    print("UE 5.9", project, "PID", process.pid, flush=True)
    deadline = time.monotonic() + 300
    pulse = bridge / "pulse"
    while process.poll() is None and time.monotonic() < deadline:
        if pulse.exists() and pulse.read_text().strip() == str(process.pid):
            state = check_live(process.pid)
            print(json.dumps(state, ensure_ascii=False, indent=2))
            if smoke:
                if process.wait(timeout=180) != 0:
                    raise RuntimeError("Editor did not exit cleanly")
                lines = log.read_text(encoding="utf8", errors="replace")
                if "MCP server listener could not start" in lines or "LAB_CONNECT_READY" not in lines:
                    raise RuntimeError(f"Check {log}")
                result = dict(status="passed", port=port, live=state, exit=process.returncode)
                (root.parent / "Reports/connect_ue5.json").write_text(
                    json.dumps(result, indent=2) + "\n", encoding="utf8")
            return
        time.sleep(1)
    raise RuntimeError(f"Could not confirm the project's connection. See {log}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_mutually_exclusive_group()
    modes.add_argument("--status", action="store_true", help="Only check the current ConnectUE session")
    modes.add_argument("--smoke", action="store_true", help="Open a temporary offscreen Editor, verify and exit")
    parser.add_argument("--port", type=int, default=8059, help="UE built-in MCP port for this launch only")
    opts = parser.parse_args()
    try:
        configured()
        if opts.status:
            print(json.dumps(check_live(), ensure_ascii=False, indent=2))
        else:
            if not 1024 <= opts.port <= 65535:
                raise ValueError("Invalid port")
            launch(opts.smoke, opts.port)
    except (KeyError, ValueError, OSError, RuntimeError, subprocess.TimeoutExpired) as error:
        sys.exit(f"ConnectUE: {error}")
