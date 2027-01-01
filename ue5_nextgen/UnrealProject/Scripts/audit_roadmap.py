"""Reconcile measurable PC roadmap targets against project data and QA artifacts."""
from collections import Counter
import json
from pathlib import Path
import re

root = Path(__file__).resolve().parents[2]
reports = root / "Reports"
project = root / "UnrealProject"


def read(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def catalog(name):
    source = read(root / "ChemSimCore/data" / name)
    assert source == read(project / "ChemSimData" / name), name
    ids = [row["id"] for row in source]
    assert len(set(ids)) == len(ids), name
    return source


def verify():
    reagents, jobs = catalog("reagents.json"), catalog("contracts.json")
    progress = (project / "Source/ChemistryLabUE5/Private/LabProgress.cpp").read_text(encoding="utf8")
    cases = progress.split("Cases[] = {", 1)[1].split("};", 1)[0]
    ids = re.findall(r'TEXT\("([^"]+)"\)', cases)
    assert ids == [job["id"] for job in jobs], "Career milestones differ from catalog order"
    assert all(job["type"] == ("forensic" if i < 3 else "synthesis") for i, job in enumerate(jobs))
    locales = read(project / "Content/Data/localization.json")
    assert len(locales) == 12
    for language, strings in locales.items():
        assert strings.keys() == locales["en"].keys(), language
        assert all(strings.get(key, "").strip() for key in ids), language
        assert "\ufffd" not in str(strings), language

    for name in ("ue5_import_report", "ue5_smoke_report", "ue5_progress_report"):
        assert read(reports / (name + ".json"))["status"] == "passed", name
    bench = read(reports / "benchmark_high.json")
    fps = [pose["fps"] for pose in bench["poses"]]
    assert len(fps) >= 5 and bench["size"] == [1920, 1080] and bench["tier"] == "High"
    gpu = read(reports / "ui_review_checks.json")
    assert gpu["status"] == "passed"
    coverage = set()
    for key, entry in gpu["captures"].items():
        api, size, language = key.split("_")
        assert entry["frames"] == 79
        x, y = map(int, size.split("x"))
        coverage.add((language, round(x/y, 2)))
    expected = {(lang, round(x/y, 2)) for lang in locales for x, y in [(16,9),(16,10),(2560,1080)]}
    assert expected <= coverage, expected - coverage

    # Manual judgements are documented item by item in roadmap_audit_vi.md.
    # Keep content fractions separate from binary delivery gates.
    content = min(len(reagents)/80, 1) + min(len(jobs)/30, 1)
    high_pass = min(fps) >= 60
    def scores(partial):
        return [(4+4*partial)/8, (6+2*partial)/8, (5+2*partial)/9,
                (content+int(high_pass))/6, partial/5]

    milestones = scores(.5)
    result = dict(
        scope="PC M1-M5, equal milestone weights. Manual scores in roadmap_audit_vi.md",
        percent_by_milestone=[round(100*v, 2) for v in milestones],
        percent_pc=round(20*sum(milestones), 2),
        percent_M1_M3=round(100*sum(milestones[:3])/3, 2),
        sensitivity_percent={str(p): round(20*sum(scores(p)), 2) for p in (.25,.5,.75)},
        reagents=len(reagents), missing_reagents=max(0,80-len(reagents)),
        contracts=Counter(job["type"] for job in jobs), missing_contracts=max(0,30-len(jobs)),
        languages=len(locales), keys=len(locales["en"]), aspect_language_pairs=len(coverage),
        gpu_sets=len(gpu["captures"]), high_1080p_fps=[min(fps),max(fps)],
        benchmark_build=bench["build"], benchmark_gpu=bench["gpu"], high_pass=high_pass)
    (reports / "roadmap_metrics.json").write_text(json.dumps(result, indent=2)+"\n", encoding="utf8")
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    verify()
