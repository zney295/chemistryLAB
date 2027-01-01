"""Assemble a local, offline dashboard from the latest Phase 4A measurements."""
import hashlib
import json
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "Reports/Phase4A"
STRICT = "--preview" not in sys.argv
PRIMARY = ("Phase4A_dx12_1920x1080_vi", "Phase4A_dx11_1280x720_vi")


def read(path, default=None):
    if not path.is_file() and not STRICT:
        return default
    return json.loads(path.read_text("utf-8-sig"))


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def assemble():
    tests = read(OUT / "Regression.json", {})
    bench = read(OUT / "Benchmark.json", {})
    measurements = read(OUT / "Measurements.json", {})
    manual = read(OUT / "VisualReview.json", {})
    catalogs = read(ROOT / "ChemSimCore/data/contracts.json")
    vi = read(ROOT / "UnrealProject/Content/Data/localization.json")["vi"]
    names = {item["id"]: vi[item["id"]] for item in catalogs}
    campaigns = measurements["campaign"]
    for item in campaigns:
        item["title"] = names[item["id"]]
    assert len(campaigns) == 30 and all(item["score"] == 100 for item in campaigns)
    assert measurements["library_sha256"] == digest(ROOT / "ChemSimCore/build/msvc_win64/ChemSimCore.dll")
    galleries = {}
    files = set()
    for path in sorted(OUT.glob("Phase4A_dx*.json")):
        images = read(path)
        galleries[path.stem] = [row["path"] for row in images]
        files.update(galleries[path.stem])
    for pose in bench.get("poses", []):
        files.add(pose["screenshot"])
    if STRICT:
        assert tests["status"] == "passed"
        assert tests["content"]["localization"]["missing"] == 0
        assert tests["content"]["localization"]["empty"] == 0
        assert tests["content"]["localization"]["corrupt"] == 0
        assert tests["content"]["localization"]["languages"] == 12
        assert tests["content"]["brief_privacy"] == "passed"
        assert tests["content"]["chapters"] == [6] * 5
        assert all(item["missing_steps_rejected"] for item in campaigns if item["chapter"] == 5)
        assert sorted(tests["game"]["dispatch"]["tiers"]) == [1, 2, 3]
        assert tests["game"]["campaign"] == [item["id"] for item in campaigns]
        assert tests["game"]["progression"] and tests["game"]["real_profile_unchanged"]
        assert tests["content"]["synced"] and tests["content"]["c99"] == "passed"
        assert tests["content"]["optical_models"] >= 18
        assert tests["content"]["chemicals"] == tests["content"]["labels"] >= 80
        assert tests["game"]["portable_uv"] and tests["game"]["dispatch"]["restart"]
        assert tests["game"]["titration"]["points"] == 401
        assert tests["game"]["migration"]["schemas"] == [1, 2, 3]
        assert read(OUT / "Assets.json")["errors"] == []
        assert read(OUT / "SettingsRestart.json")["restart"] == "passed"
        for report in ("Map", "Smoke", "Gameplay", "Phase3Regression"):
            assert read(OUT / (report + ".json"))["status"] == "passed", report
        for name in PRIMARY:
            assert len(galleries[name]) >= 19
        for resolution in ("1280x720", "1280x800", "2560x1080"):
            assert len(galleries[f"Phase4A_dx11_{resolution}_locales"]) == 12
        assert len(bench["poses"]) == 5
        assert bench["size"] == [1920, 1080] and bench["rhi"] == "DX12" and bench["tier"] == "High"
        assert bench["all_poses_at_target"] == all(p["fps"] >= 60 for p in bench["poses"])
        assert all(p["frames"] == 300 for p in bench["poses"])
        assert set(manual["files"]) == files
        for filename in files:
            record = manual["files"][filename]
            assert record["sha256"] == digest(OUT.parent / filename), filename
            assert record["note"], filename
        assert "Result: Succeeded" in (OUT / "Editor.log").read_text("utf-8-sig")
        assert "MD_DynamicRelease" in (OUT / "Directives.log").read_text("utf8")
        assert not re.search(r"MSVCRTD", (OUT / "Directives.log").read_text("utf8"))
    core_log = (OUT / "Core.log").read_text("utf-8-sig")
    if STRICT:
        assert "Status: SUCCESS!" in core_log and "tests=0 abi=0" in core_log
        assert "PASS synchronized data" in (OUT / "Scaffold.log").read_text("utf-8-sig")
    cases, checks = (int(re.search(pattern + r"\s+(\d+)", core_log)[1])
                     for pattern in ("test cases:", "assertions:"))
    data = dict(content=tests.get("content"), game=tests.get("game"), benchmark=bench,
                measurements=measurements, cases=cases, checks=checks, galleries=galleries,
                chapters=[vi["Chapter"+str(i)] for i in range(1, 6)],
                notes={k: v["note"] for k, v in manual.get("files", {}).items()},
                passed=STRICT and bench["all_poses_at_target"])
    # Inline data works over file:// in a browser without a local server.
    (OUT / "ReviewData.js").write_text("const lab = "+json.dumps(data, ensure_ascii=False,
                                     separators=(",", ":"))+";\n", "utf8")
    print("Phase4A", "verified" if STRICT else "preview", len(files), "images", len(campaigns), "contracts")


if __name__ == "__main__":
    assemble()
