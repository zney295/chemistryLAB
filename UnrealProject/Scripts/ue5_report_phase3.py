"""Build the offline Phase 3 report from recorded evidence. Run after visual inspection."""
import hashlib
import json
import re
from html import escape
from pathlib import Path
from PIL import Image, ImageChops, ImageStat

ROOT = Path(__file__).resolve().parents[2]
REPORTS = ROOT / "Reports"
OUT = REPORTS / "Phase3"
SOURCE = ROOT / "UnrealProject/Source/ChemistryLabUE5"
CONFIGS = ["dx12_1920x1080_vi", "dx11_1280x720_vi", "dx12_1920x1200_de", "dx12_2560x1080_ja"]


def read(path):
    data = (OUT / path).read_bytes()
    return data.decode("utf-16" if data.startswith(b"\xff\xfe") else "utf-8-sig")


def load(path):
    return json.loads(read(path))


def write(name, data):
    (OUT / name).write_text(json.dumps(data, indent=2, ensure_ascii=False) + "\n", encoding="utf8")


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def architecture():
    old = load("Before.json")
    # Include verified new modules but never attribute a pre-existing local scratch script
    # to this phase just because the initial source inventory skipped its directory.
    paths = set(old).union(load("SourceCheck.json")["files"])
    extra = sorted(p for p in paths if p.startswith("ChemSimCore/") or p=="UnrealProject/validate_ue5_scaffold.py")
    changes = {}
    for key in sorted(paths.difference(extra)):
        p = ROOT / key
        size, sha = old.get(key, (None, None))
        if p.exists() and digest(p) != sha:
            changes[key] = dict(before_bytes=size, after_bytes=p.stat().st_size, sha256=digest(p))
    steps = load("RefactorChecks.json")
    for key in ("M6a", "M6b", "M6c", "M6d"):
        assert steps[key]["build"] == "Succeeded" and "LAB_PROGRESS_PASS" in steps[key]["checks"]
    assert (SOURCE / "Private/LabChemistCharacter.cpp").stat().st_size < 40000
    write("Architecture.json", dict(changes=changes, refactor=steps,
        scope="Before.json covers UE game source, Python scripts and localization. No original sizes recorded for ChemSimCore and the scaffold validator.",
        core=[p for p in extra if p.startswith("ChemSimCore/")],
        outside_baseline={p: dict(after_bytes=(ROOT/p).stat().st_size, sha256=digest(ROOT/p)) for p in extra},
        additive_abi=["chemsim_contract_grade", "chemsim_equation_groups", "chemsim_liquid_rgb", "chemsim_clone"],
        practice="Independent ChemSimCore snapshots. Cancel, retry and completion restore the samples.",
        modules={"LabChemistCharacter":"lifecycle", "LabChemistAutomation":"editor-only tests and capture",
                 "LabChemistInput":"bindings and input mode", "LabChemistCamera":"camera and hand pose",
                 "LabChemistInteraction":"trace, handling, tools, stations and practice"},
        profile_schema=3, automation="WITH_EDITOR · Saved/Automation"))
    return [(Path(k).name, v["before_bytes"] or "—", v["after_bytes"]) for k, v in changes.items()
            if k.endswith(".cpp") or k.endswith("localization.json")]


def benchmark():
    base, final = load("../benchmark_high.json"), load("BenchmarkAfter.json")
    assert base == load("BenchmarkBefore.json")
    for key in ["build", "gpu", "rhi", "tier", "scale", "size", "warmup_frames_per_pose", "metric"]:
        assert base[key] == final[key], key
    poses = []
    for a, b in zip(base["poses"], final["poses"], strict=True):
        assert a["name"] == b["name"] and a["frames"] == b["frames"] == 300
        poses.append(dict(name=a["name"], before_fps=a["fps"], after_fps=b["fps"],
                          delta_fps=round(b["fps"]-a["fps"], 2), before_p95_ms=a["p95_ms"],
                          after_p95_ms=b["p95_ms"], passed=b["fps"] >= 60))
    assert len(poses) == 5
    mean = lambda key: round(sum(row[key] for row in poses)/len(poses), 2)
    stats = dict(poses=poses, before_mean_fps=mean("before_fps"), after_mean_fps=mean("after_fps"),
                 passed=sum(row["passed"] for row in poses), target_fps=60)
    samples = load("BenchmarkTelemetry.json")
    stats["prelaunch_gpu_pct"] = int(samples[0]["utilization.gpu"])
    stats["telemetry_samples"] = len(samples)
    assert final["all_poses_at_target"] == (stats["passed"] == 5)
    stats["other_runs"] = {name: [p["fps"] for p in load(name)["poses"]]
                           for name in ("BenchmarkFirst.json", "BenchmarkLoaded.json", "BenchmarkBusy.json")}
    stats["controlled_comparison"] = (OUT/"BenchmarkAfter.json").read_bytes() != (OUT/"BenchmarkWithLoad/BenchmarkAfter.json").read_bytes()
    bg = load("BenchmarkWithLoad/BenchmarkBackground.json")
    stats["busy_run_mean_background_pct"] = round(sum(int(s["utilization.gpu"]) for s in bg)/len(bg), 1)
    stats["busy_run_fps"] = round(sum(stats["other_runs"]["BenchmarkBusy.json"])/5, 2)
    stats["busy_run_passed"] = sum(fps >= 60 for fps in stats["other_runs"]["BenchmarkBusy.json"])
    # Compare the same number of samples directly before each launch. Earlier samples
    # can include unrelated editor launches while waiting for a quiet interval.
    for label, history in (("busy", bg), ("current", load("BenchmarkBackground.json"))):
        window = history[-5:]
        assert len(window) == 5
        stats[label+"_prelaunch"] = dict(first=window[0]["timestamp"], last=window[-1]["timestamp"],
            gpu_pct=[int(s["utilization.gpu"]) for s in window],
            mean_gpu_pct=round(sum(int(s["utilization.gpu"]) for s in window)/5, 1),
            mean_watts=round(sum(float(s["power.draw"]) for s in window)/5, 2))
    write("Comparison.json", stats)
    return stats


def evidence():
    for name, terms in {
        "PracticeCore.log": ["Status: SUCCESS!", "PASS chemsim_abi.exe"],
        "Assets.log": ["PASS 28 RGBA", "19 PCM WAV"],
        "AgXMedia.log": ["PASS 28 RGBA", "19 PCM WAV"],
        "AudioStatic.log": ["PASS git diff --check", "PASS synchronized data", "30 functions and 22 fields",
                            "PASS UI sound gain, 7 clips x 16 mute masks x 2 hazard states, click debounce"],
        "M7practice.log": ["Result: Succeeded"],
        "AgXGameplay.log": ["Map smoke passed", "LAB_PROGRESS_PASS"],
        "Settings.log": ["LAB_SETTINGS_PASS Write", "LAB_SETTINGS_PASS Read"],
        "AgXRegression.log": ["LAB_PHASE3_PASS"],
    }.items():
        log = read(name)
        assert all(term in log for term in terms), name
    for name in ("AgXMap.json", "../ue5_smoke_report.json", "../ue5_progress_report.json",
                 "Phase3Regression.json", "SourceCheck.json", "AudioCheck.json"):
        assert load(name)["status"] == "passed", name
    sources = load("SourceCheck.json")["files"]
    for name, sha in sources.items():
        assert digest(ROOT / name) == sha, name
    groups = load("Phase3Regression.json")["groups"]
    assert all(g["status"] == "passed" for g in groups.values())
    assert groups["tutorial"]["completed_after_gameplay_events"] == 20
    glyphs = load("FontCoverage.json")
    assert glyphs["localization_sha256"] == digest(ROOT/"UnrealProject/Content/Data/localization.json")
    assert len(glyphs["locales"]) == 12 and not any(r["missing"] for r in glyphs["locales"].values())
    def core_count(metric):
        match = re.search(metric + r":\s+(\d+)\s+\|\s+(\d+) passed", read("PracticeCore.log"))
        assert match and match[1] == match[2]
        return int(match[1])
    cases, assertions = core_count("test cases"), core_count("assertions")
    loc = groups["localization"]
    return [
        ("ChemSimCore · Release", f"{cases}/{cases} · {assertions} kiểm tra · ABI C99", "PracticeCore.log"),
        ("Blender 5.2", "Khung xương, bàn tay và hoạt ảnh", "Assets.log"),
        ("Ảnh & WAV", "28 ảnh · 29 biểu tượng · 19 âm thanh", "AgXMedia.log"),
        ("Mức âm thanh", "7 hiệu ứng UI và còi cảnh báo · PCM 44,1 kHz", "AudioCheck.json"),
        ("Mã nguồn", f"{len(sources)} tệp · kiểm tra trực tiếp do thư mục chưa được Git theo dõi", "SourceCheck.json"),
        ("Scaffold & git", "Kiểm tra tĩnh, 224 trường hợp âm thanh và giới hạn nhấn liên tục", "AudioStatic.log"),
        ("UE 5.9 Editor", "Win64 Development", "M7practice.log"),
        ("Nhập bản đồ", "UE5_PLAYABLE_LAB_PASS", "AgXMap.json"),
        ("Smoke & gameplay", "Bản đồ, tương tác và thiết bị", "AgXGameplay.log"),
        ("Thực hành", "20/20 bài · khôi phục mẫu và hồ sơ", "AgXRegression.log"),
        ("Settings", "Ghi và mở lại", "SettingsRestart.json"),
        ("Hồi quy Phase 3", f'{len(groups)} nhóm · hồ sơ v1/v2 → v3', "Phase3Regression.json"),
        ("Bản địa hóa", f'{loc["keys_per_language"]} × {loc["languages"]} · {loc["missing"]} thiếu', "Phase3Regression.json"),
        ("Bộ chữ", f'{glyphs["direct_lookup_keys"]} khóa gọi trực tiếp · đủ ký tự cho 12 ngôn ngữ', "FontCoverage.json"),
    ]


def gallery():
    notes = load("ReviewNotes.json")
    captures = {}
    names = []
    for config in CONFIGS:
        items = load(f"Phase3_{config}.json")
        assert len(items) == 20
        current = [Path(item["path"]).stem for item in items]
        if not names:
            names = current
        assert names == current
        for item in items:
            path = REPORTS / item["path"]
            assert path.stat().st_size == item["bytes"]
            item["sha256"] = digest(path)
            assert notes["reviewed"][config][path.stem] == item["sha256"], path
        captures[config] = items
    write("VisualReview.json", dict(captures=captures, count=sum(map(len,captures.values())),
                                    observations=notes["observations"]))
    sources = {}
    for phase, configs in ((3, CONFIGS), (2, CONFIGS[:2])):
        for config in configs:
            key = f"Phase{phase}_{config}"
            sources[key] = {n: f"../VisualReview/{key}/{n}.png" for n in names
                            if (REPORTS / "VisualReview" / key / (n+".png")).exists()}
    return sources, notes["observations"]


def catalog():
    vi = load("../../UnrealProject/Content/Data/localization.json")["vi"]
    labels = {"Burette":vi["Burette NaOH"], "Burner":vi["Bunsen Burner"], "Flask":"Bình tam giác",
              "Rack":vi["TestTube"], "Terminal":vi["ContractDesk"], "water":"H₂O", "PhProbe":vi["Digital pH Probe"]}
    items, cards = {}, []
    for path in sorted((ROOT / "ArtPipeline/Exports/Catalog").glob("Product_*.png")):
        key = path.stem[8:]
        name = labels.get(key) or vi.get(key) or vi["Supply."+key.replace("_","-")]
        with Image.open(path) as img:
            assert img.size == (512,512) and img.mode == "RGBA"
            rgb = img.convert("RGB")
            edge = ImageStat.Stat(rgb.crop((48,3,464,28))).median
            assert edge == [16,24,36], (key,edge)
            # Estimate visible span without counting contact shadow or denoiser noise.
            red, green, blue = ImageChops.difference(rgb, Image.new("RGB",rgb.size,tuple(edge))).split()
            signal = ImageChops.lighter(ImageChops.lighter(red,green),blue)
            bounds = signal.point(lambda value: 255 if value >= 32 else 0).getbbox()
            x,y,x2,y2 = bounds
            span = round(100*max(x2-x,y2-y)/512,2)
            assert 70 <= span <= 82 and min(x,y,512-x2,512-y2)>0, (key,span)
        items[key] = dict(label=name, sha256=digest(path), edge_median_rgb=edge, bounds=bounds, max_span_pct=span)
        src = "../../ArtPipeline/Exports/Catalog/"+path.name
        cards.append(f'<a target="_blank" rel="noopener" href="{src}"><img loading="lazy" width="512" height="512" '
                     f'src="{src}" alt="{escape(name)}">{escape(name)}</a>')
    assert len(items)==28
    write("CatalogCheck.json",dict(status="passed", count=len(items), items=items,
          method="PNG median RGB over [48,3,464,28]. Largest bounding box edge above 31/255 contrast in any channel."))
    spans = [item["max_span_pct"] for item in items.values()]
    return "".join(cards), f'{len(items)} ảnh · nền #101824 · vật thể chiếm {min(spans):g}–{max(spans):g}% khung'


def main():
    stats = benchmark()
    files, checks = architecture(), evidence()
    sources, notes = gallery()
    thumbnails, framing = catalog()
    checks.append(("Ảnh Blender",framing,"CatalogCheck.json"))
    rows = [(p["name"], f'{p["before_fps"]:.2f}', f'{p["after_fps"]:.2f}', f'{p["delta_fps"]:+.2f}',
             f'{p["before_p95_ms"]:.2f}', f'{p["after_p95_ms"]:.2f}') for p in stats["poses"]]
    labels = ["Góc máy", "FPS 2", "FPS 3", "Δ FPS", "P95 2 (ms)", "P95 3 (ms)"]
    sizes = ["Tệp", "Trước (byte)", "Sau (byte)"]
    headline = f'{stats["passed"]}/5 góc đạt ≥ 60 FPS · trung bình {stats["before_mean_fps"]:.2f} → {stats["after_mean_fps"]:.2f} FPS'
    method = ("RTX 3050 Laptop 6 GB · Development -game · High DX12 · 1920 × 1080 · 85%. "
              "Mỗi góc bỏ 120 khung đầu rồi đo 300 khoảng thời gian giữa hai Tick, tắt tiếng. "
              "P95 là thời gian khung hình, càng thấp càng tốt. Trung bình cộng của năm góc. "
              "Hai lần đo diễn ra khác thời điểm nên chênh lệch còn phụ thuộc tải nền, xung và nhiệt độ GPU.")
    context = (f'GPU bận {stats["prelaunch_gpu_pct"]}% ngay trước lượt đo trong bảng. '
               f'Với tải nền đo trước khi mở Unreal trung bình {stats["busy_run_mean_background_pct"]}%, '
               f'bản cuối đạt {stats["busy_run_fps"]:.2f} FPS, {stats["busy_run_passed"]}/5 góc đạt mốc 60. '
               "Hai lượt trước khi hoàn thiện bóng và độ rộng nhãn được lưu riêng.")
    if stats["controlled_comparison"]:
        context += (f' Năm mẫu ngay trước khi chạy cho thấy tải GPU trung bình {stats["busy_prelaunch"]["mean_gpu_pct"]}% '
                    f'ở lượt bận và {stats["current_prelaunch"]["mean_gpu_pct"]}% ở lượt trong bảng. '
                    "Cả hai lượt trên bản cuối dùng cùng tệp thực thi, cấu hình và số khung hình.")
    context += " Các số đo khác thời điểm không đủ để kết luận nguyên nhân."
    limits = [
        "CuSO₄ không nằm trong 18 món bán. Tìm CuSO4 kiểm tra chuẩn hóa và danh sách rỗng. CaCl2 kiểm tra mua hàng.",
        "Giữ cơ chế mua chịu đồ bảo hộ bắt buộc. Cửa hàng yêu cầu xác nhận khoản nợ và giữ số dư ở mức không âm.",
        "Bài thực hành dùng hình dựng Blender. Các bài về nước dùng chung chuỗi cầm, mở, rót, xem và đặt.",
        "Kiểm thử thực hành gọi thao tác trên dụng cụ và trạm trong bản đồ, đặt vận tốc cho bài di chuyển và kiểm tra cờ hoàn thành sau khi khởi động lại. Chưa chơi thủ công trọn 20 bài.",
        "Đã nghe riêng từng WAV. Kiểm thử hàm phát âm thanh C++ dùng đồng hồ và thiết bị phát giả lập. Chưa nghe cân bằng âm lượng trong game.",
        "Chưa chạy 36 tổ hợp ngôn ngữ và tỉ lệ. Chưa đóng gói Shipping."
    ]
    def md_table(cols, body):
        return "\n".join("| " + " | ".join(map(str, r)) + " |" for r in [cols, ["---"]*len(cols), *body])
    features = [
        "Cửa hàng có 6 hóa chất, 7 thiết bị và 5 món bảo hộ. Tìm theo tên, mã hoặc công thức. Giá và tồn kho được lưu trước khi hiện biên nhận.",
        "12 hợp đồng dùng kết quả từ ChemSimCore. Có thể thu gọn bảng theo dõi trong chi tiết hợp đồng đang làm. Mẫu giám định tiếp tục được ẩn khi lọc sang bình khác.",
        "Sổ tay lưu lần đo gần nhất và bộ đếm theo phương trình gốc. Hồ sơ cũ chỉ hiện số đo sau khi quan sát lại. 38 thành tựu dùng ID cũ.",
        "20 bài chia 4 nhóm. H mở hướng dẫn theo phím mặc định. Khi làm lại, bỏ qua hoặc hoàn thành bài, game phục hồi mẫu từ bản sao ChemSimCore. Thông báo thành tựu hiện 3,6 giây, tối đa hai mục cùng lúc.",
        "Mô phỏng phục vụ học tập. Không dùng làm hướng dẫn thao tác hoặc an toàn phòng thí nghiệm thực tế."
    ]
    summary = ["# Chemistry Lab 3D · Phase 3", headline, method, md_table(labels, rows), context,
               "## Nội dung", "\n".join("- "+s for s in features),
               "## Kiểm thử đã đạt", "\n".join(f"- [{a}]({c}) · {b}" for a,b,c in checks),
               "## Quan sát 80 ảnh GPU", "\n".join("- "+s for s in notes),
               "## Cấu trúc", "Character giữ vòng đời nhân vật. Automation chỉ biên dịch với WITH_EDITOR. "
               "Input, Camera và Interaction dùng chung ALabChemistCharacter. Dấu — chỉ tệp mới trong phạm vi Before.json.",
               md_table(sizes, files), "## Giới hạn", "\n".join("- "+s for s in limits)]
    (OUT/"Summary.md").write_text("\n\n".join(summary)+"\n", encoding="utf8")
    def table(cols, body, benchmarks=False):
        header = "".join(f'<th scope="col">{escape(c)}</th>' for c in cols)
        def cell(i, j, v):
            value = escape(str(v))
            if benchmarks and j in (1, 2):
                frame = stats["poses"][i]["name"]
                assert (REPORTS / paths[j-1][i]).is_file()
                status = "reference" if j == 1 else "pass" if stats["poses"][i]["passed"] else "warn"
                value = (f'<a class="{status}" target="_blank" rel="noopener" href="../{escape(paths[j-1][i])}" '
                         f'title="Ảnh Phase {j+1} · {escape(frame)}">{value}</a>')
            return f"<td>{value}</td>"
        content = "".join("<tr>"+"".join(cell(i,j,v) for j,v in enumerate(row))+"</tr>" for i,row in enumerate(body))
        return f"<div class=scroll><table><thead><tr>{header}</tr></thead><tbody>{content}</tbody></table></div>"
    paths = [[p["screenshot"] for p in load(file)["poses"]] for file in ("BenchmarkBefore.json", "BenchmarkAfter.json")]
    def bullets(items):
        return "<ul>"+"".join("<li>"+escape(x)+"</li>" for x in items)+"</ul>"
    links = "".join(f'<a href="{c}"><b>{a}</b><br>{b}</a>' for a,b,c in checks)
    samples = []
    clips = load("AudioCheck.json")["clips"]
    for name, label in [("Click","Nhấn"), ("Back","Quay lại"), ("Toggle","Bật hoặc tắt"),
                        ("Purchase","Mua hàng"), ("Error","Lỗi"), ("Discovery","Khám phá"),
                        ("Achievement","Thành tựu")]:
        clip = clips["UI_" + name]
        src = f"../../ArtPipeline/Exports/Audio/UI_{name}.wav"
        assert (OUT / src).is_file()
        samples.append(f'<button class="sample" type="button" aria-label="Nghe thử {label}">'
                       f'<svg aria-hidden="true" width="18" height="18" viewBox="0 0 18 18"><path d="M4 2L16 9L4 16Z" fill="currentColor"/></svg>'
                       f'<span><b>{label}</b><br><small>{clip["duration_ms"]} ms · {clip["peak_dBFS"]} dBFS</small></span>'
                       f'</button><audio preload="none" aria-label="{label}" src="{src}"></audio>')
    menu = "".join(f'<a href="{name}">{name}</a>' for name in [
        "Summary.md","Architecture.json","Phase3Regression.json","BenchmarkAfter.json","Comparison.json","VisualReview.json"])
    template = """<!doctype html><html lang="vi"><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Chemistry Lab 3D · Phase 3</title>
<style>
*{box-sizing:border-box}body{margin:0;background:#080c12;color:#f1f5f9;font:16px/1.55 system-ui}
main{max-width:1500px;width:94%;margin:4vh auto} h1{font-size:clamp(28px,4vw,58px);margin:.3em 0;letter-spacing:-.04em}
h2{margin:2em 0 .65em}p,li{max-width:100ch;color:#bbc9dc}small,b,a{color:#22d3ee}
nav,header,.paging{display:flex;gap:10px;flex-wrap:wrap;align-items:center}a{overflow-wrap:anywhere}
.paging{max-width:100%;flex-wrap:nowrap}.paging select{min-width:0}.paging button{padding-inline:12px}
nav a,button,select,.cards a{color:inherit;font:inherit;padding:.6em 1em;background:#161f2c;border:1px solid #34475f;border-radius:7px;text-decoration:none;max-width:100%}
button,select{cursor:pointer}button:hover,a:hover,select:hover{background:#1e2b3d;color:#22d3ee}
button:disabled{opacity:.5;cursor:default}
:focus-visible{outline:2px solid #38bdf8}header{margin-bottom:14px}
#pair,.cards{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:15px}.cards{grid-template-columns:repeat(auto-fit,minmax(270px,1fr))}
figure{min-width:0;margin:0;background:#0f151e;border-radius:10px;padding:10px}
.sample{color:#e0f2fe;display:flex;align-items:center;gap:15px;text-align:left}
.sample.playing{border-color:#22d3ee;background:#1e2b3d}.sample.playing svg{color:#22d3ee}
summary{cursor:pointer;color:#22d3ee;padding:10px 0}
.catalog{display:grid;grid-template-columns:repeat(auto-fit,minmax(145px,1fr));gap:10px}
.catalog a{padding:8px;background:#101824;text-decoration:none;color:#e0f2fe;font-size:14px;text-align:center;border-radius:8px}
.catalog a:hover{outline:1px solid #38bdf8}.catalog img{height:auto}
.volume{display:flex;align-items:center;gap:12px;color:#94a3b8;margin-bottom:16px}.volume input{accent-color:#22d3ee}
.reference{color:#e0f2fe}.pass{color:#34d399}.warn{color:#fbbf24}td a{text-decoration:underline dotted;text-underline-offset:5px}
figure select{margin-bottom:10px}img{width:100%;display:block;cursor:zoom-in}
.scroll{overflow:auto}table{width:100%;border-collapse:collapse;font-variant-numeric:tabular-nums;background:#0f151e}
td,th{text-align:right;border-bottom:1px solid #253447;padding:12px;white-space:nowrap}
td:first-child,th:first-child{text-align:left}td:nth-child(3){color:#22d3ee;font-weight:600}
th,small{color:#94a3b8}tr:hover{background:#161f2c}li{margin-bottom:8px}
@media(max-width:850px){#pair{grid-template-columns:1fr}}
</style>
<main><small>CHEMISTRY LAB 3D　 /　 UE 5.9　 /　 PHASE 03</small>
<h1>Tiến trình và trải nghiệm phòng lab</h1><b>HEADLINE</b><p>METHOD</p>
<p>Nhấn số FPS để xem ảnh của từng lần đo. Mốc nghiệm thu là 60 FPS ở từng góc.</p>RESULTS
<p>CONTEXT</p><nav><a href="BenchmarkFirst.json">Lượt đầu</a><a href="BenchmarkLoaded.json">Lượt trước sửa nhãn</a>
<a href="BenchmarkBusy.json">Bản cuối khi có tải nền</a><a href="BenchmarkWithLoad/BenchmarkBackground.json">Tải nền lượt bận</a>
<a href="BenchmarkWithLoad/BenchmarkTelemetry.json">Tải GPU lượt bận</a>
<a href="BenchmarkBackground.json">Tải nền trước khi đo</a><a href="BenchmarkTelemetry.json">Tải GPU khi đo</a>
<a href="BenchmarkDetails.log">Số đo từ Unreal</a><a href="LightingCheck.json">Vùng sáng trong tủ hút</a></nav>
<h2>Đối chiếu 80 ảnh GPU</h2>
<p>Chọn cùng một cảnh trên hai cấu hình. Bốn cảnh đầu có ảnh Phase 2 ở hai cấu hình tiếng Việt. Nhấn vào ảnh để xem kích thước gốc.</p>
<header><div class="paging"><button id="prev" aria-label="Ảnh trước">←</button><select id="frame" aria-label="Góc máy"></select>
<button id="next" aria-label="Ảnh sau">→</button></div><button id="compare">Phase 2 / Phase 3</button>
<button id="tier">DX12 / DX11</button></header>
<div id="pair"></div>NOTES
<details><summary>Ảnh gốc Blender · FRAMING</summary><div class="catalog">THUMBNAILS</div></details>
<h2>Nội dung</h2>FEATURES<h2>Kiểm thử đã đạt</h2><div class="cards">LINKS</div>
<h2>Nghe thử âm thanh giao diện</h2>
<p>Bảy tệp WAV gốc trước khi áp dụng âm lượng trong game. Mức đỉnh tính bằng dBFS. Khi có cảnh báo nguy hiểm, game hạ hệ số âm lượng giao diện từ 0,58 xuống 0,16. Hàm phát áp dụng cả âm lượng tổng và âm lượng giao diện.</p>
<label class="volume">Âm lượng <input type="range" id="volume" min="0" max="100" value="50"><output id="level">50%</output></label>
<div class="cards">CLIPS</div><p id="audio-status" role="status"></p>
<h2>Kích thước mã nguồn</h2><p>Đơn vị byte. Dấu — chỉ tệp mới trong phạm vi Before.json. Phần automation được giới hạn bằng WITH_EDITOR.</p>SIZES
<h2>Phạm vi và giới hạn</h2>LIMITS<nav>MENU</nav></main>
<script>
const data=SOURCES, keys=Object.keys(data), frames=Object.keys(data[keys[0]]);
const get=id=>document.getElementById(id), scene=get('frame');
frames.forEach(n=>scene.add(new Option(n.replaceAll('_',' '),n)));
const panels=[0,1].map(i=>{
 const figure=document.createElement('figure'),pick=document.createElement('select'),link=document.createElement('a'),img=new Image();
 keys.forEach(k=>pick.add(new Option(k.replaceAll('_',' '),k)));
 pick.selectedIndex=i;pick.setAttribute('aria-label',i?'Cấu hình phải':'Cấu hình trái');
 link.target='_blank';link.rel='noopener';link.append(img);figure.append(pick,link);get('pair').append(figure);
 pick.onchange=render;return {pick,link,img};
});
function render(){
 const name=scene.value;
 panels.forEach(({pick,link,img},i)=>{
   for(const opt of pick.options)opt.disabled=!data[opt.value][name];
   if(!data[pick.value][name])pick.selectedIndex=i;
   link.href=img.src=data[pick.value][name];img.alt=name+' · '+pick.value;
 });
 get('compare').disabled=!(name in data[keys[4]]);
}
function choose(a,b){panels[0].pick.selectedIndex=a;panels[1].pick.selectedIndex=b;render()}
get('compare').onclick=()=>choose(4,0);get('tier').onclick=()=>choose(0,1);
function step(d){scene.selectedIndex=(scene.selectedIndex+d+frames.length)%frames.length;render()}
get('prev').onclick=()=>step(-1);get('next').onclick=()=>step(1);scene.onchange=render;render();
const sounds=[...document.querySelectorAll('audio')];
function volume(){
 const gain=Number(get('volume').value);
 get('level').value=gain+'%';
 sounds.forEach(sound=>sound.volume=gain/100);
}
get('volume').oninput=volume;volume();
sounds.forEach(sound=>{
 const button=sound.previousElementSibling;
 button.onclick=async()=>{
  sounds.forEach(item=>item.pause());
  sound.currentTime=0;
  try{
   await sound.play();
   get('audio-status').textContent=sound.getAttribute('aria-label')+' · '+Math.round(1000*sound.duration)+' ms';
  }catch(e){if(e.name!=='AbortError')get('audio-status').textContent='Không mở được tệp WAV.'}
 };
 sound.onplaying=()=>button.classList.add('playing');
 sound.onpause=sound.onended=()=>button.classList.remove('playing');
});
</script></html>"""
    for token, value in {"HEADLINE":headline, "METHOD":method, "RESULTS":table(labels,rows,True), "CONTEXT":context,
                         "NOTES":bullets(notes), "FEATURES":bullets(features), "LINKS":links, "CLIPS":"".join(samples),
                         "FRAMING":framing, "THUMBNAILS":thumbnails,
                         "SIZES":table(sizes,files),
                         "LIMITS":bullets(limits), "MENU":menu, "SOURCES":json.dumps(sources)}.items():
        template = template.replace(token, value)
    (OUT/"index.html").write_text(template, encoding="utf8")
    print(headline)


if __name__ == "__main__":
    main()
