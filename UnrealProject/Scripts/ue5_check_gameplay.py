"""Run map and real game-instance checks sequentially on UE 5.9 Win64."""
import json
import subprocess
import time
from pathlib import Path
from ue5_idle import wait_for_unreal_idle

root = Path(__file__).resolve().parents[1]
reports = root.parent / "Reports"
editor = Path.home() / "Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
project = root / "ChemistryLabUE5.uproject"


def run(name, *args):
    wait_for_unreal_idle()
    log = root / "Saved" / f"{name}.log"
    start = time.time()
    proc = subprocess.run([editor, project, *args, "-nullrhi", "-unattended", "-nosound",
                           "-nosplash", "-nop4", f"-abslog={log}"],
                          timeout=600, creationflags=subprocess.CREATE_NO_WINDOW,
                          stdout=subprocess.DEVNULL)
    if proc.returncode or log.stat().st_mtime < start:
        raise RuntimeError(f"{name} failed ({proc.returncode}), see {log}")
    lines = log.read_text(encoding="utf8", errors="replace")
    if "Ensure condition failed" in lines or "Fatal error" in lines:
        raise RuntimeError(f"Runtime issue, see {log}")
    return start, lines


if __name__ == "__main__":
    import sys
    if "--pour" in sys.argv:
        reports = reports / "Phase6_3_PourVFX"
    elif "--phase6" in sys.argv:
        reports = reports / "Phase6_Optics"
    elif "--phase5" in sys.argv:
        reports = reports / "Overnight_Phase5"
    if not {"--phase5","--phase6","--pour"}.intersection(sys.argv):
        report = reports / "ue5_smoke_report.json"
        if "--resume-progress" in sys.argv:
            # A busy editor can interrupt a run after map smoke. Never reuse a
            # report from before the last import, rebuild or smoke script change.
            inputs = [root / "Binaries/Win64/UnrealEditor-ChemistryLabUE5.dll",
                      root / "Content/Maps/L_ChemistryLab.umap",
                      root / "Saved/ue5_import_report.json", root / "Scripts/ue5_smoke_test.py"]
            start = max(p.stat().st_mtime for p in inputs)
        else:
            start, _ = run("LabMapSmoke", f"-ExecutePythonScript={root / 'Scripts/ue5_smoke_test.py'}")
        if report.stat().st_mtime < start or json.loads(report.read_text())["status"] != "passed":
            raise RuntimeError(report)
        print("Map smoke passed", flush=True)
    else:
        assert json.loads((reports/"Smoke.json").read_text("utf-8-sig"))["status"]=="passed"
    start, log = run("LabProgressTest", "-game", "-LabProgressTest")
    profile = root / "Saved/Automation/LabUserProfile.json"
    ok = "LAB_PROGRESS_PASS" in log and "LAB_PROGRESS_FAIL" not in log and profile.stat().st_mtime >= start
    data = json.loads(profile.read_text(encoding="utf-8-sig")) if ok else {}
    ok = ok and data.get("credits") == 0 and len(data.get("journal", [])) == 7
    ok = ok and "NH3(aq) -> NH3(g)" in data.get("journal", [])
    ok = ok and data.get("health") == 100 and data.get("flameMask") == 127
    ok = ok and {"Mirror","Rainbow"} <= set(data.get("achievements", []))
    v3 = "LAB_CHEMSIM_V3_PASS" in log
    ok = ok and v3
    paging = "LAB_LESSON_PAGING_PASS" in log
    grid = "LAB_GRID_PASS" in log
    task_rows = "LAB_TASK_ROWS_PASS" in log
    purchases = "LAB_SHOP_BUY_PASS" in log
    context_guide = paging and "LAB_CONTEXT_PASS" in log
    tutorial = context_guide and "LAB_TUTORIAL_PASS" in log
    collectors = "LAB_COLLECTOR_PASS" in log
    bench = tutorial and collectors and "LAB_BENCH_PASS" in log
    instruments = "LAB_INSTRUMENTS_PASS" in log
    cabinets = "LAB_CABINETS_PASS" in log
    assay = "LAB_ASSAY_PASS" in log and data.get("bTransferPipette") and data.get("bColorimeter")
    recovery = "LAB_FILTER_PASS" in log and data.get("bMicroscope")
    terrace = "LAB_TERRACE_PASS" in log
    distillation = "LAB_DISTILL_PASS" in log and data.get("bDistiller")
    powder = "LAB_POWDER_PASS" in log and data.get("bMortar")
    ok = ok and powder and distillation and terrace and recovery and assay and cabinets and bench and instruments and data.get("bAnalyticalScale") and data.get("bHotplate")
    ok = ok and task_rows and purchases and grid and abs(data.get("stock",{}).get("glucose", 0) - 1.849) < 1e-8
    ok = ok and abs(data.get("stock",{}).get("sodium-hydroxide", 0) - 3.6) < 1e-7
    result = dict(status="passed" if ok else "failed", bench_passed=bench, tutorial_passed=tutorial, context_guide_passed=context_guide, lesson_paging_passed=paging,
                  instruments_passed=instruments, cabinets_passed=cabinets, assay_passed=assay, recovery_passed=recovery, terrace_passed=terrace, distillation_passed=distillation, powder_passed=powder, profile=data)
    result["chemsim_v3_passed"] = v3
    result["task_rows_passed"] = task_rows
    result["sink_and_collector_passed"] = collectors
    result["shop_grid_passed"] = grid
    result["shop_purchases_passed"] = purchases
    (reports/"ue5_progress_report.json").write_text(json.dumps(result, indent=2)+"\n", encoding="utf8")
    if not ok:
        raise RuntimeError("See Saved/LabProgressTest.log")
    print("LAB_PROGRESS_PASS")
