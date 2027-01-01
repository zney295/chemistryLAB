"""Generate the local comparison from completed Development runs."""
from pathlib import Path
import json
import statistics

root = Path(__file__).resolve().parents[2]
report = root / "Reports/Phase6_Optics"
dx = "dx12_1920x1080_vi"
lo = "dx11_1280x720_vi"
scenes = [
    ("Water_Clear","Nước · 125 mL","Quan sát nền qua thân bình, đường khum và vệt sáng sát đáy."),
    ("Water_50mL","Nước · 50 mL","Cùng một camera, đổi thể tích nước xuống 50 mL."),
    ("BeerLambert_Depth","CuSO₄","So sánh mép mỏng với phần lõi có quãng đường truyền lớn hơn."),
    ("Permanganate","KMnO₄","Dung dịch hấp thụ mạnh, đặc biệt ở kênh lục."),
    ("Thiocyanate","[Fe(SCN)]²⁺","Đối chiếu phần lõi đậm và vùng truyền sáng ở mép."),
    ("TwoPhase_Extraction","I₂ / hexane","Mặt phân cách tính từ thể tích pha dưới. Quan sát lớp hữu cơ phía trên."),
    ("SilverMirror","Gương bạc Tollens","Quan sát độ phủ bạc và phản chiếu của môi trường."),
    ("SparkNa_WideDish","Na + H₂O · chậu rộng","Kiểm tra số viên Na, bọt H₂ và vị trí tiếp xúc với nước. Hạt thay đổi theo thời gian."),
    ("GlassOverlap_Sorting","Góc dọc bàn","Để xem hai vật chồng trực tiếp, chọn Sorted / AVBOIT rồi mở góc xuyên chai."),
    ("ColoredBottles_Caustics","FeCl₃ và KMnO₄","Quan sát đường sáng theo thành chai và màu trên mặt bàn."),
    ("Cobalt","CoCl₂ và I₂","Đối chiếu nhãn, độ trong và màu dung dịch."),
    ("Nickel","NiSO₄","Kiểm tra lớp kính và màu xanh ở mép."),
    ("Dichromate","K₂Cr₂O₇","Kiểm tra màu cam và vùng phản chiếu."),
    ("Precipitate","Kết tủa","Theo dõi vùng tán xạ và lớp lắng sát đáy."),
    ("Potato_DX11","Cùng góc · CuSO₄","Chọn DX11 / DX12 để đối chiếu cùng góc giữa hai cấu hình."),
    ("Overlap_Close","Góc xuyên chai","Đường ngắm xuyên qua bình phản ứng và chai CuSO₄ phía sau.",True),
    ("Empty","Bình rỗng","Kiểm tra mặt thoáng và tụ quang khi thể tích bằng 0.",True),
    ("Focus","Viền ngắm","Kiểm tra đường viền cyan ngoài thành bình khi ngắm.",True),
    ("Banner","Toàn cảnh cận bàn","Khung hình dùng để duyệt banner kết thúc Demo.",True),
    ("Night","Ban đêm","Kiểm tra vệt tụ quang khi ánh sáng trực tiếp giảm.",True),
]
names = ["Toàn phòng","Bàn kính","Phản ứng","Tay FPS","HUD và menu"]


def read(file):
    return json.loads((report/file).read_text("utf-8-sig"))


def main():
    runs = {suffix or "Sorted":read("Phase6_Bench_"+dx+suffix+".json")
            for suffix in ("_Before","_Control","","_AVB")}
    runs["Phase5Dev"]=read("../Overnight_Phase5/Phase5B_benchmark_dx12_1920x1080_vi_Final.json")
    for run in runs.values():
        assert run["scale"]==85 and len(run["poses"])==5 and "3050" in run["gpu"]
    comparisons={k:[] for k in ("Phase5Dev","_Before","_Control")}
    for idx,name in enumerate(names):
        b,v=(runs[key]["poses"][idx] for key in ("Sorted","_AVB"))
        for key,items in comparisons.items():
            a=runs[key]["poses"][idx]
            assert a["name"]==b["name"]==v["name"]
            items.append([name,a["fps"],a["p95_ms"],b["fps"],round(b["fps"]-a["fps"],2),
                         b["p95_ms"],round(b["p95_ms"]-a["p95_ms"],2),v["fps"],v["p95_ms"]])
    rows=comparisons["Phase5Dev"]
    summaries={key:dict(mean_fps=round(statistics.mean(p["fps"] for p in r["poses"]),2),
                        at_target=sum(p["fps"]>=60 for p in r["poses"]),
                        highest_pose_p95_ms=max(p["p95_ms"] for p in r["poses"]))
               for key,r in runs.items()}
    verdict=(f'Sorted đạt {summaries["Sorted"]["at_target"]}/5 góc ≥ 60 FPS. '
             f'AVBOIT đạt {summaries["_AVB"]["at_target"]}/5. '
             'Δ tính so với mốc Development đã chọn. '
             'Tải GPU nền thay đổi giữa các lượt, nên Δ bao gồm ảnh hưởng của môi trường.')
    data=dict(rows=rows,comparisons=comparisons,verdict=verdict,scenes=[["Optics_"+s[0],*s[1:]] for s in scenes])
    for scene in data["scenes"]:
        key=scene[0]
        for group in [dx,lo,dx+"_AVB",dx+"_Ultra"]+([] if len(scene)==4 else [dx+"_Before",lo+"_Before"]):
            file=root/"Reports/VisualReview"/("Phase6_Optics_"+group)/(key+".png")
            assert file.is_file(),file
    comparison=dict(summary=summaries,runs=runs,rows=rows,baseline="Phase5Dev",comparisons=comparisons,
                    columns=["pose","before_fps","before_p95_ms","sorted_fps","delta_fps","sorted_p95_ms",
                             "delta_p95_ms","avboit_fps","avboit_p95_ms"],note=verdict)
    (report/"BenchmarkComparison.json").write_text(json.dumps(comparison,indent=2,ensure_ascii=False)+"\n","utf8")
    html=Path(__file__).with_name("phase6_template.html").read_text("utf8")
    (report/"index.html").write_text(html.replace("__DATA__",json.dumps(data,ensure_ascii=False)),"utf8")
    print(verdict,rows)


if __name__=="__main__":
    main()
