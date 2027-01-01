"""Independent Development gates. Run one or several named steps in order."""
import argparse
import json
import sys
import phase5_run as gates
import phase5_capture as capture
import phase5_fx_checks as effects

out = gates.root / "Reports/Phase6_Optics"
out.mkdir(exist_ok=True)
gates.reports=out


def verify_fx():
    results=[]
    for w,h in ((1920,1080),(1280,720)):
        capture.run("effects",w,h,revision="_Regression6")
        tier="dx12" if h==1080 else "dx11"
        tsv=out/f"Phase5B_{tier}_{w}x{h}_vi_Regression6.tsv"
        result=effects.measurements(tsv)
        results.append(result)
        print(tsv.name,result["failures"])
    (out/"Effects.json").write_text(json.dumps(results,indent=2),"utf8")
    assert all(r["passed"] for r in results)


def gate(step):
    gates.check()
    if step=="smoke":
        gates.smoke()
    elif step in ("gameplay","phase3","phase4a"):
        script=gates.scripts/f"ue5_check_{step}.py"
        print(gates.run(step,[sys.executable,script,"--phase6"],2600)[-400:])
    elif step=="effects":
        verify_fx()
    elif step=="banner":
        src=gates.root/"Reports/VisualReview/Phase6_Optics_dx12_1920x1080_vi/Optics_Banner.png"
        target=gates.root/"ArtPipeline/Exports/Catalog/Scene_DemoEnd.png"
        gates.shutil.copy2(src,target)
        log=out/"BannerEngine.log"
        gates.run("Banner",[gates.editor.with_name("UnrealEditor-Cmd.exe"),gates.uproject,
            "-ExecutePythonScript="+str(gates.scripts/"phase6_demo_banner.py"),
            "-unattended","-nosplash","-nop4","-abslog="+str(log)],900)
        assert "PHASE6_BANNER_PASS" in log.read_text("utf8",errors="replace")
    elif step=="shell":
        for w,h in ((1920,1080),(1280,720)):
            capture.run("shell",w,h,revision="_P6")
    elif step=="matrix":
        matrix=[]
        for w,h in ((1920,1080),(1920,1200),(2560,1080)):
            data=capture.run("matrix",w,h,revision="_P6_Matrix")
            for lang in {row["lang"] for row in data["layout"]}:
                rows=[row for row in data["layout"] if row["lang"]==lang]
                assert len(rows)==17 and all(row["labels"]>0 for row in rows)
                matrix.append(dict(lang=lang,size=[w,h],warnings=[row for row in rows if row["warnings"]]))
        assert len(matrix)==36
        (out/"Layout.json").write_text(json.dumps(matrix,ensure_ascii=False,indent=2),"utf8")
    elif step in ("sorted","avb","ultra","potato"):
        flags={"sorted":[],"avb":["--avboit"],"ultra":["--ultra"],"potato":["--potato"]}
        print(gates.run("Capture_"+step,[sys.executable,gates.scripts/"ue5_capture_visual_review.py",
                                         "--phase6",*flags[step]],1000)[-350:])
    elif step in ("bench","bench-avb"):
        suffix="" if step=="bench" else "_AVB"
        text=gates.run("Benchmark"+suffix,[sys.executable,gates.scripts/"ue5_benchmark_high.py",
                                           "--phase6",suffix],1000)
        print(text[-900:])
    else:
        raise ValueError(step)


if __name__=="__main__":
    ap=argparse.ArgumentParser()
    ap.add_argument("steps",nargs="+")
    for step in ap.parse_args().steps:
        gate(step)
