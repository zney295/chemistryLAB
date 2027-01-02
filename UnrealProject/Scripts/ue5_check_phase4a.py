"""Phase 4A. Read-only content checks and isolated UE Development game sessions."""
import ctypes as ct
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

from PIL import Image
from ue5_check_gameplay import root, reports, run
from ue5_check_phase3 import digest, locales

out = reports / ("Waves" if "--waves" in sys.argv else "Phase6_Optics" if "--phase6" in sys.argv else "Overnight_Phase5" if "--phase5" in sys.argv else "Phase4B" if "--phase4b" in sys.argv else "Phase4A")
core = root.parent / "ChemSimCore"
assets = root.parent / "ArtPipeline/Exports"


def check_content():
    catalogs = {}
    for name in ("reagents", "contracts"):
        data = (core / "data" / (name + ".json")).read_bytes()
        assert (root / "ChemSimData" / (name + ".json")).read_bytes() == data
        assert (root / "Content/Data" / (name + ".json")).read_bytes() == data
        rows = json.loads(data)
        catalogs[name] = {row["id"]: row for row in rows}
        assert len(rows) == len(catalogs[name])
    reagents, jobs = catalogs.values()
    assert len(reagents) == 102 and len(jobs) == 30
    # Only solvent and prepared liquid references belong in the volume field.
    by_key = {**{v["formula"]: v for v in reagents.values()}, **reagents}
    for job in jobs.values():
        for key, ml in job["setup_ml"].items():
            assert ml > 0 and by_key[key.removesuffix("-1M")]["phase"] != "solid", (job["id"],key)
        for key, grams in job.get("setup_g", {}).items():
            assert grams > 0 and reagents[key]["phase"] == "solid", (job["id"],key)
    legacy_jobs = {"unknown-acid", "unknown-silver", "unknown-iron", "schweizer",
                   "golden-rain", "neutral-salt", "glucose-standard", "glucose-dilution",
                   "fine-glucose", "salt-standard", "brine-recovery", "chalk-filter"}
    assert legacy_jobs <= jobs.keys() and all(not jobs[k].get("unlock") for k in legacy_jobs)
    assert all(job.get("unlock",0)==(job["chapter"]-1)*3
               for key,job in jobs.items() if key not in legacy_jobs)
    assert all(sum(job["chapter"] == ch for job in jobs.values()) == 6 for ch in range(1, 6))
    assert all(job["multi"] and 2 <= len(job["answers"]) <= 3 and job["required"] & 4
               for job in jobs.values() if job["chapter"] == 5)
    optics = {}
    for key, row in reagents.items():
        assert row["molar_mass"] > 0 and row["density"] > 0 and row["species"]
        assert {"phase","container","ghs","pka","solubility","optics"} <= row.keys()
        for field in ("optics","products"):
            for species,model in row.get(field,{}).items():
                assert optics.setdefault(species,model)==model, species
                colors,bands=model
                assert len(colors)==3 and min(colors)>=0 and bands, species
                assert all(peak>0 and sigma>0 and epsilon>0 for peak,sigma,epsilon in bands)
        assert "stock_molar" not in row and "supplied_phase" not in row
        assert (row["phase"] == "solid") == (row["container"] in ("powder","alkali")) == (row["mass_fraction"] == 0)
        with Image.open(assets / "Labels" / f"T_Label_{key}.png") as image:
            assert image.size == (1024, 1024) and image.format == "PNG" and image.mode == "RGB", key
            image.verify()
    catalog = assets / "Catalog"
    products = sorted(catalog.glob("Product_*.png"))
    assert len(products) == 44 and len(list(catalog.glob("*.png"))) == 107
    assert all(catalog / f"Product_{kit}_kit.png" in products for kit in ("redox", "complex", "organic"))
    for product in products:
        with Image.open(product) as image:
            assert image.size == (512, 512) and image.format == "PNG" and image.mode == "RGBA", product
            # All four edges must be fully transparent, including antialiased corners.
            alpha = image.getchannel("A")
            assert alpha.getextrema() == (0, 255), product
            left, top, right, bottom = alpha.getbbox()
            assert min(left, top, image.width-right, image.height-bottom) >= 4, product
    header = (core / "include/chemsim/chemsim_c_api.h").read_text("utf8")
    original = header[:header.index("/* Phase 4A.")] + header[header.rindex("#ifdef __cplusplus"):]
    baseline = json.loads((reports / "Phase4A/abi-baseline.json").read_text("utf8"))
    assert hashlib.sha256(original.encode()).hexdigest() == baseline["sha256"]
    build = core / "build/msvc_win64"
    cache = (build/"CMakeCache.txt").read_text("utf8")
    assert "/MSVC/14.38." in cache and "CMAKE_BUILD_TYPE:STRING=Release" in cache
    assert re.search(r"CMAKE_MSVC_RUNTIME_LIBRARY:[A-Z]+=MultiThreadedDLL",cache)
    assert (core / "lib/Win64/ChemSimCore.lib").read_bytes() == (build / "ChemSimCore.lib").read_bytes()
    tests = subprocess.check_output([build / "chemsim_tests.exe"], cwd=core, text=True,timeout=180)
    subprocess.run([build / "chemsim_abi.exe"], cwd=core, check=True,timeout=90)
    assert "Status: SUCCESS!" in tests
    dll = ct.CDLL(str(build / "ChemSimCore.dll"))
    dll.chemsim_create.restype = ct.c_void_p
    sim = ct.c_void_p(dll.chemsim_create(str(core/"data").encode()))
    assert sim
    try:
        buf = ct.create_string_buffer(32768)
        assert not dll.chemsim_contract_list_json_utf8(sim,buf,len(buf))
        public = json.loads(buf.value)
        assert len(public) == 30 and not any({"answers","setup_ml","setup_g","test_product"} & j.keys() for j in public)
        for tier in range(1,4):
            assert not dll.chemsim_endless_generate(sim,ct.c_uint64(721054),tier,1,buf,len(buf))
            assert json.loads(buf.value).keys() == {"tier","budget","case","volume_ml","methods"}
            assert dll.chemsim_vessel_get_composition_json_utf8(sim,1,buf,len(buf)) != 0
            assert buf.value == b""
            assert dll.chemsim_vessel_reset(sim,2,ct.c_double(25))
            assert dll.chemsim_filter_ml(sim,1,sim,2,ct.c_double(5))
            assert dll.chemsim_vessel_get_composition_json_utf8(sim,2,buf,len(buf)) != 0
            assert buf.value == b""
    finally:
        dll.chemsim_destroy(sim)
    subprocess.run([sys.executable,core/"tests/phase4a_measurements.py", *sys.argv[1:]],cwd=core,check=True)
    measured = json.loads((out/"Measurements.json").read_text("utf8"))
    assert len(measured["campaign"])==len(jobs)
    assert all(case["score"]==100 for case in measured["campaign"])
    assert all(case["missing_steps_rejected"] for case in measured["campaign"] if case["chapter"]==5)
    return dict(chemicals=len(reagents),labels=len(reagents),products=len(products),kits=3,chapters=[6]*5,contracts=len(jobs),
                compiler="MSVC 14.38", runtime="Release /MD", legacy_jobs=len(legacy_jobs),
                optical_models=len(optics), campaign_executed=len(measured["campaign"]),
                localization=locales(),tests=tests.strip().splitlines()[-3:],c99="passed",
                legacy_header_sha256=baseline["sha256"], synced=True, brief_privacy="passed")


def exercise():
    saved = root / "Saved"
    original = digest(saved / "LabUserProfile.json")
    automation = saved / "Automation"
    automation.mkdir(parents=True,exist_ok=True)
    with TemporaryDirectory(dir=automation,prefix="P3Game-") as config:
        args = ("-game","-LabPhase4Test",f"-LabPhase3Run={Path(config).name}",
                f"-GAMEUSERSETTINGSINI={config}/GameUserSettings.ini")
        # Use the exact same user actions as the native test. Only this
        # isolated editor profile sees the playback, never the game catalog.
        sys.path.insert(0, str(core / "tests"))
        from phase4a_measurements import measure
        playback = []
        expected = [job["id"] for job in measure(playback)["campaign"]]
        (Path(config)/"Phase4Inputs.json").write_text(json.dumps(playback,ensure_ascii=False),"utf8")
        # Fixed player input for a regression seed. No runtime answer lookup.
        _,log = run("LabPhase4Write",*args,"-LabAnswer1=Na+","-LabAnswer2=Li+;Co2+",
                    "-LabAnswer3=Fe3+;Pb2+")
        for line in log.splitlines():
            if "LAB_P4_" in line or "Phase4A failed" in line:
                print(line,flush=True)
        assert "LAB_PHASE4A_PASS" in log
        assert "LAB_P4_CABINET_PASS materials=102 tray=E hand=E pipette=5" in log
        assert "LAB_P4_PORTABLE_PASS" in log and "LAB_P4_LOCK_PASS" in log
        assert re.findall(r"LAB_P4_DONE ([a-z0-9-]+)", log) == expected
        assert all(f"LAB_P4_{name}_PASS" in log for name in ("CAMPAIGN","DISPATCH","CABINET"))
        scans = {name:dict(nm=float(nm),au=float(au)) for name,nm,au in
                 re.findall(r"LAB_P4_SCAN (\w+) ([.\d]+) ([.\d]+)",log)}
        assert scans["water"]["au"] < 1e-5 and scans["CuSO4"]["nm"] > 650
        assert abs(scans["KMnO4"]["nm"]-525)<5 and abs(scans["KSCN"]["nm"]-480)<5
        points,endpoint,slope = re.search(r"LAB_P4_CURVE (\d+) ([.\d]+) ([.\d]+)",log).groups()
        assert int(points)==401 and abs(float(endpoint)-10)<.06 and float(slope)>30
        _,restart=run("LabPhase4Restart",*args,"-LabPhase4Read")
        assert "LAB_PHASE4A_PASS" in restart and "LAB_P4_RESTART_PASS" in restart
        profile=json.loads((Path(config)/"Phase3Profile.json").read_text("utf-8-sig"))
        assert profile["completedContracts"]==expected
        assert all(profile["bestScores"][job]==100 for job in expected)
        assert profile["schemaVersion"]==5 and profile["dispatchStreak"]==3 and profile["rankXp"]==600
    assert original==digest(saved / "LabUserProfile.json")
    migrations=json.loads((out/"Phase3Regression.json").read_text("utf8"))
    assert migrations["groups"]["migration"]["schemas"]==[1,2,3,4,5]
    assert migrations["groups"]["migration"]["stock_revision"]==1
    return dict(spectra=scans, portable_uv=True, titration=dict(points=int(points),ml=float(endpoint),slope=float(slope)),
                campaign=profile["completedContracts"], progression=True, dispatch=dict(tiers=[1,2,3],wrong=True,
                streak=profile["dispatchStreak"],xp=profile["rankXp"],best=profile["dispatchBest"],restart=True),
                cabinet=dict(slots=8,labels=102,alkali_swap=True,capped=True,restock=True,debit=True,trace=True,pickup=True,feed=True,jar=True,pipette_ml=5),
                migration=migrations["groups"]["migration"], real_profile_unchanged=True)


if __name__=="__main__":
    result={"status":"failed"}
    try:
        result["content"]=check_content()
        result["game"]=exercise()
        result["status"]="passed"
        print("LAB_PHASE4A_PASS")
    finally:
        (out/"Regression.json").write_text(json.dumps(result,ensure_ascii=False,indent=2)+"\n","utf8")
