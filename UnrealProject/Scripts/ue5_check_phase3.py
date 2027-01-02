"""Phase 3 Slate, simulation and restart checks, using disposable UE game profiles."""
import hashlib
import json
import re
from pathlib import Path
from tempfile import TemporaryDirectory

from ue5_check_gameplay import root, reports, run


def locales():
    path = root / "Content/Data/localization.json"
    data = json.loads(path.read_text(encoding="utf-8-sig"))
    expected = set("en vi zh-Hans ja ko de fr es pt-BR ru pl tr".split())
    assert data.keys() == expected
    keys = set(data["en"])
    assert len(keys) >= 254
    uses = {"Use." + key[7:] for key in keys if key.startswith("Supply.")}
    assert len(uses) == 20 and uses <= keys
    for lang, table in data.items():
        assert table.keys() == keys, (lang, keys ^ table.keys())
        bad = [k for k, v in table.items() if not isinstance(v, str) or not v.strip()
               or any(char in v for char in "?\u25a1\ufffd")]
        assert not bad, (lang, bad)
    return dict(status="passed", languages=len(data), keys_per_language=len(keys),
                translations=sum(map(len, data.values())), missing=0, empty=0, corrupt=0)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest() if path.is_file() else None


def legacy(version):
    # Explicit old field set. Do not derive fixtures from the user's real profile.
    return dict(mode="Synthesis", credits=860, bStarted=True, schemaVersion=version,
                completedContracts=["unknown-silver"], bestScores={"unknown-silver": 96.5},
                journal=["NH3(aq) -> NH3(g)"], achievements=["Mirror", "Rainbow"],
                flameMask=127, stock={"glucose":2.5,"sodium-hydroxide":50,"redox-kit":25,
                "complex-kit":75,"organic-kit":75}, bHotplate=True, protectiveKit=15,
                bRespirator=True, language="vi", fieldOfView=88, mouseSensitivity=1.25,
                bInvertY=True, bReducedMotion=True, keys={"Reset": "T"}, graphicsTier=2,
                resolutionScale=85, mutedChannels=8, masterVolume=0.75, uiVolume=0.5,
                sfxVolume=0.25, ambienceVolume=0.5, bVSync=False, fpsLimit=90,
                displayMode=2, displayWidth=1600, displayHeight=900, health=100)


def check_legacy(before, after):
    assert after["schemaVersion"] == 5
    for key, value in before.items():
        if key == "schemaVersion":
            continue
        if key == "stock":
            assert after["stockRevision"] == 1
            assert after[key] == {"glucose":2.5, "sodium-hydroxide":2, "redox-kit":1.25,
                                  "complex-kit":3.75, "organic-kit":75, "organic-solids":2.5}
        elif isinstance(value, list):
            assert set(value) <= set(after[key]), key
        else:
            assert value == after[key], (key, value, after.get(key))
    assert after["observations"] == {} and not after["favorites"]


def check(groups):
    groups["localization"] = locales()
    saved = root / "Saved"
    real = saved / "LabUserProfile.json"
    original = digest(real)
    automation = saved / "Automation"
    automation.mkdir(parents=True, exist_ok=True)
    try:
        with TemporaryDirectory(dir=automation, prefix="P3Game-") as config:
            temp = Path(config) / "Phase3Profile.json"
            def launch(suffix, *flags):
                _, log = run("LabPhase3" + suffix, "-game", "-LabPhase3Test",
                             f"-LabPhase3Run={temp.parent.name}", f"-GAMEUSERSETTINGSINI={config}/GameUserSettings.ini", *flags)
                for line in log.splitlines():
                    if "LAB_P3_" in line or "Phase3 check failed" in line:
                        print(line.split("LogTemp: ")[-1], flush=True)
                assert "LAB_PHASE3_PASS" in log and "LAB_PHASE3_FAIL" not in log, suffix
                if suffix == "Write":
                    # Hood is verified separately during the pause/resume sequence.
                    assert "LAB_P5_ENTITLEMENTS_PASS" in log
                    assert "LAB_MOVE_PASS" in log
                    groups["special"] = dict(status="passed", days=7, tickets=2, clock="1800s", checks=["rollback","duplicate day","reversed day","sample isolation","permanent unlock","store entitlement"])
                    actions = [int(n) for n in re.findall(r"LAB_P3_PRACTICE (\d+) OK", log)]
                    assert actions == [i for i in range(1, 21) if i != 5]
                return json.loads(temp.read_text(encoding="utf-8-sig")), set(
                    re.findall(r"LAB_P3_(\w+)_PASS", log))

            for version in (1, 2, 3, 4, 5):
                temp.with_suffix(f".v{version}").write_text(json.dumps(legacy(version)), encoding="utf8")
            after, markers = launch("Write")
            assert "LEGACY" in markers
            for version in (1, 2, 3, 4, 5):
                migrated = temp.with_suffix(f".migrated{version}")
                check_legacy(legacy(version), json.loads(migrated.read_text(encoding="utf-8-sig")))
            groups["migration"] = dict(status="passed", schemas=[1, 2, 3, 4, 5], current=5, stock_revision=1,
                                       fields_checked=len(legacy(2)), legacy_observations=0)
            for group, details in {
                "shop": ["34 products", "CuSO4 / CuSO₄ normalization and real empty state",
                         "CaCl2 / CaCl₂ purchase", "single result keeps quantity", "filters and order", "duplicate click", "insufficient funds",
                         "unique equipment", "equip and remove", "save failure rollback"],
                "career": ["filters", "accept", "tracker and collapse", "retry", "grade",
                           "idempotent reward", "forensic privacy after transfer", "cancel, back and confirm"],
                "journal": ["discovery snapshot", "count", "search", "favorite", "legacy unknowns"],
                "achievements": ["59 IDs including the original 38", "progress", "unlock", "no repeat", "queue and safety"],
                "tutorial": ["20 lessons and completion events", "E to F", "key swap", "pause and resume",
                             "unsupported completion blocked", "walk alone and wrong target rejected",
                             "interrupted zoom reset", "cabinet return and reissue", "sustained RMB on water label",
                             "verified hood interaction", "restart and skip",
                             "held input released", "sample restoration", "career isolation"]
            }.items():
                assert group.upper() in markers, group
                groups[group] = dict(status="passed", checks=details)
            assert after["stock"]["calcium-chloride"] == 10 and after["bAnalyticalScale"]
            assert after["keys"]["Grab"] == "F" and after["keys"]["Hood"] == "E"
            assert after["credits"] >= 0 and after["finishedLessons"] == (1 << 20) - 1
            groups["tutorial"]["completed_after_gameplay_events"] = after["finishedLessons"].bit_count()
            assert after["favorites"] and after["observations"][after["favorites"][0]]["count"] == 1
            again, markers = launch("Read", "-LabPhase3Read")
            assert "RESTART" in markers
            assert again == after, [k for k in after if again.get(k) != after[k]]
            groups["restart"] = dict(status="passed", unchanged_fields=len(after),
                                     repeated_rewards=0, repeated_toasts=0)
    finally:
        assert original == digest(real), "Player profile changed"
        groups["isolation"] = dict(status="passed", real_profile_unchanged=True)


if __name__ == "__main__":
    report = dict(status="failed", runtime="UE 5.9 Win64 Development -game -nullrhi", groups={})
    import sys
    target = reports / ("Waves" if "--waves" in sys.argv else "Phase6_Optics" if "--phase6" in sys.argv else "Overnight_Phase5" if "--phase5" in sys.argv else "Phase4B" if "--phase4b" in sys.argv else "Phase4A") / "Phase3Regression.json"
    target.parent.mkdir(parents=True, exist_ok=True)
    try:
        check(report["groups"])
        report["status"] = "passed"
        print("LAB_PHASE3_PASS")
    finally:
        target.write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf8")
