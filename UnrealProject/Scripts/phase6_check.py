"""Check actual review exports and geometric contracts without launching Unreal."""
import json
import math
from pathlib import Path

root = Path(__file__).resolve().parents[2]
reports = root / "Reports/Phase6_Optics"
audit = json.loads((root / "ArtPipeline/ue5_art_audit_report.json").read_text("utf-8-sig"))
assert not audit["errors"]
dims = {name: [v*100 for v in xyz] for entry in audit.values() if isinstance(entry,dict)
        for name,xyz in entry.get("dimensions_m",{}).items()}


def volume(h, ratio):
    r = 1 + (ratio-1)*h
    return h*(1+r+r*r)/(1+ratio+ratio*ratio)


def check():
    result = {}
    for kind,ratio in (("Flask250",.5),("WideDish",1),("TestTube20",1),
                       ("Beaker250",1),("StockClear",1),("StockAmber",1)):
        x,y,z = dims["SM_"+kind+"_LiquidVolume"]
        assert abs(x-y)<.01
        rows = []
        for pct in (10,25,50,75,100):
            f = pct/100
            h = (1-(1-f*(1-ratio**3))**(1/3))/(1-ratio) if ratio!=1 else f
            assert abs(volume(h,ratio)-f)<1e-6
            r = x*.5*(1+h*(ratio-1))
            rows.append(dict(fill_pct=pct,height_cm=h*z,height_fraction=h,radius_cm=r))
        result[kind] = dict(profile_cm=[0,z,x*.5,x*.5*ratio],samples=rows)
    assert math.isclose(result["Flask250"]["samples"][2]["height_fraction"],.349,abs_tol=.001)
    for tier in ("dx12_1920x1080","dx11_1280x720"):
        tag = "Phase6_Optics_"+tier+"_vi"
        data = (reports/(tag+".tsv")).read_text("utf-8-sig")
        rows = [l.split("\t") for l in data.splitlines()]
        assert len([r for r in rows if r[0]=="shot"])==20
        measurements = [list(map(float,r[1:])) for r in rows if r[0]=="volume"]
        assert len(measurements)==5
        for f,cone,cylinder in measurements:
            assert abs(volume(cone,.5)-f)<2e-6 and abs(cylinder-f)<1e-6
        optics={int(r[1]):list(map(float,r[2:7])) for r in rows if r[0]=="optical"}
        for key,(litres,h,organic,mirror,sediment) in optics.items():
            assert abs(volume(h,.5)-litres/.25)<.0001,(key,litres,h)
        assert optics[50][0]==.125 and optics[51][0]==.05
        assert optics[55][2]>.3 and optics[56][3]>.95 and optics[59][4]>0
        assert optics[61][0]==0
        surface=next(r for r in rows if r[0]=="surface" and r[1]=="30")
        assert float(surface[4])<.001 and float(surface[5])<.001
        assert ["focus","1","1"] in rows
        for image in json.loads((reports/(tag+".json")).read_text())["images"]:
            assert (root/"Reports"/image).is_file()
        result[tier]=dict(measurements=measurements,review=optics,surface=surface)
    # Keep enough runtime evidence to distinguish AVBOIT from a silently
    # unsupported permutation. Check console settings alongside the image review.
    avb = (reports/"Phase6_Optics_dx12_1920x1080_vi_AVB_Engine.log").read_text("utf8",errors="replace")
    for key in ("r.OIT.Method","r.AVBOIT.NonNanite","r.AVBOIT.RGB","r.AVBOIT.Support"):
        assert "Optics59 "+key+"=1" in avb,key
    for name in ("Phase6_Optics_dx12_1920x1080_vi","Phase6_Optics_dx12_1920x1080_vi_AVB",
                 "Phase6_Optics_dx11_1280x720_vi"):
        log=(reports/(name+"_Engine.log")).read_text("utf8",errors="replace")
        assert not any(e in log for e in ("Failed to compile Material","Fatal error",
                                          "Ensure condition failed","LogShaderCompilers: Error:"))
    (reports/"Geometry.json").write_text(json.dumps(result,indent=2)+"\n",encoding="utf8")
    print("PHASE6_GEOMETRY_PASS")


if __name__ == "__main__":
    check()
