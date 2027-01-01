from pathlib import Path
from html import escape
import json,statistics
from decimal import Decimal, ROUND_HALF_UP
from PIL import Image
reports=Path(__file__).resolve().parents[1]
folder=reports/"Phase2"
def data(name):
    return json.loads((folder/(name+".json")).read_text(encoding="utf-8-sig"))
def path(f):
    assert f.is_file(),f
    return "../"+f.relative_to(reports).as_posix()
def link(f,label):
    return f'<a href="{path(f)}" target="_blank" rel="noopener">{escape(label)}</a>'
def rounded(x,dp=2): return float(Decimal(str(x)).quantize(Decimal(1).scaleb(-dp),rounding=ROUND_HALF_UP))
def comma(x,dp=1): return f'{rounded(x,dp):.{dp}f}'.replace('.',',')
def check_png(f,w):
    with Image.open(f) as im:
        assert im.format=='PNG' and im.size==(w,w*9//16),f
        im.verify()
photos=reports/"VisualReview"
hi=photos/"Phase2_dx12_1920x1080_vi"
lo=photos/"Phase2_dx11_1280x720_vi"
captions={1:"Toàn cảnh",2:"Bình và nhãn",3:"Phản ứng",4:"Tay FPS",5:"HUD",6:"Hiển thị",7:"Màn hình chính",8:"Sổ tay",12:"Khay muối",13:"HUD sự nghiệp",22:"Cửa sổ · Ngày",23:"Cửa sổ · Đêm",29:"Cửa sổ · Chiều",37:"Sân · Ngày",38:"Sân · Hoàng hôn",39:"Sân · Đêm",43:"Title",45:"Điều khiển",46:"Âm thanh",80:"Trợ năng"}
groups=[('Bàn và phòng',[1,2,3,4,5,12,13]),('Cửa sổ và sân',[22,29,23,37,38,39]),('Giao diện',[43,6,45,46,80,7,8])]
gallery={}
for i,text in captions.items():
    pat=f"{i:02}_*.png"
    h=next(hi.glob(pat))
    l=lo/h.name
    before=next((folder/"Before").glob(pat),None)
    if before: src="High ban đầu"
    else:
        before=next((photos/"Phase1_dx12_1920x1080_vi").glob(pat),None)
        if before: src="Phase 1 · DX12"
        else: before=next(photos.glob(pat));src="Ảnh lưu trước đây"
    check_png(h,1920);check_png(l,1280)
    gallery[i]=[text,path(before),path(h),path(l),src]
hist=data('Historical')
before=[data('Before'),data('Baseline2')]
after=[data('Final'),data('Final2')]
for test in before+after:
    assert test['gpu']==hist['gpu'] and test['warmup_frames_per_pose']==120
    assert [p['name'] for p in test['poses']]==[p['name'] for p in hist['poses']]
    assert test["rhi"]=="DX12" and test['tier']=='High' and test['scale']==85 and test['size']==[1920,1080]
    assert len(test["poses"])==5 and all(x["frames"]==300 for x in test["poses"])
    for x in test["poses"]:check_png(reports/x["screenshot"],1920)
def avg(tests,i,key='fps'):return float(statistics.mean(Decimal(str(s['poses'][i][key])) for s in tests))
rows='';passes=0;stats=[]
for i in range(5):
    b,a=avg(before,i),avg(after,i)
    first,second=(run['poses'][i]['fps'] for run in after)
    p95=avg(after,i,'p95_ms')
    diff=(a/b-1)*100
    passes+=a>=60
    mark='pass' if a>=60 else 'warn'
    stats.append(dict(name=hist['poses'][i]['name'],historical=hist['poses'][i]['fps'],before=rounded(b),after=rounded(a),change_pct=rounded(diff),p95_ms=rounded(p95),runs=[first,second],target=a>=60))
    rows+=f'<tr><td>{link(reports/after[0]["poses"][i]["screenshot"],f"0{i+1}  "+captions[i+1])}</td><td>{comma(hist["poses"][i]["fps"],2)}</td><td>{comma(b,2)}</td><td>{comma(first,2)}</td><td>{comma(second,2)}</td><td class="{mark}"><b>{comma(a,2)}</b></td><td>{comma(diff) if diff<0 else "+"+comma(diff)}%</td><td>{comma(p95)}</td></tr>'
checks=data('Smoke');progress=data('Progress')
assert checks['status']==progress['status']==data('Map')['status']=='passed'
assert data('SettingsRestart')['restart']=='passed'
assert all(val for k,val in progress.items() if k.endswith('_passed'))
assert len(checks['bench_contact_cm'])==48
assert len(checks['lit_materials'])==15 and checks["arm_tangents"]=="FBX"
assert checks["reagent_shelf"]=={"Reagent riser":8,"Salt tray":3}
assert len(checks["language_keys"])==12 and set(checks["language_keys"].values())=={254}
intro="Ánh nắng xiên qua khung cửa trên hai đảo bàn. Tám chai trên kệ sau và ba hũ trên khay bên chừa chỗ cho bình phản ứng. Chọn góc 02 để xem vị trí dụng cụ hoặc góc 04 để so sánh chất liệu tay áo và găng."
facts="Editor Win64 Development biên dịch thành công. Bản đồ đạt UE5_PLAYABLE_LAB_PASS. Smoke xác nhận 15 vật liệu nhận sáng và không tự phát sáng, hệ tiếp tuyến FBX của tay, 48 vị trí tiếp xúc, 4 đèn chữ nhật với 1 đèn đổ bóng và 254 khóa cho mỗi ngôn ngữ trong 12 ngôn ngữ. Các bài kiểm tra tiến trình, thao tác và lưu cài đặt qua hai lần khởi động đều đạt. Kiểm tra cài đặt dùng NullRHI. Ảnh GPU dùng giao diện tiếng Việt. ChemSimCore đạt 49/49, kiểm tra ABI trả về 0. Kiểm tra Blender và cấu trúc dự án đều đạt. Build có cảnh báo phụ thuộc của plugin Fab."
notes=escape((folder/"ReviewNotes.txt").read_text(encoding="utf-8-sig").strip())
out=dict(gpu=before[0]['gpu'],size=before[0]['size'],scale=85,method='Two full runs before and after, arithmetic mean by pose. 120 warm-up + 300 samples per run per pose. Values in FPS except p95 in milliseconds.',passes=passes,poses=stats)
(folder/'Comparison.json').write_text(json.dumps(out,ensure_ascii=False,indent=2)+'\n',encoding="utf-8")
menu=''.join(f'<optgroup label="{g}">'+''.join(f'<option value="{i}">{i:02} · {captions[i]}</option>' for i in ids)+'</optgroup>' for g,ids in groups)
rawlinks="".join(link(folder/(fn+'.json'),name) for fn,name in [('Before','Trước 1'),('Baseline2','Trước 2'),('Final','Sau 1'),('Final2','Sau 2'),('After','Trung gian 1'),('After2','Trung gian 2'),('Historical','Lịch sử'),('Comparison','Tổng hợp')])
proof="".join(link(folder/(fn+'.json'),name) for fn,name in [('Map','Bản đồ'),('Smoke','Smoke'),('Progress','Tiến trình'),('SettingsRestart','Lưu cài đặt')])
for filename,label in [("BuildHigh.log","Build"),("Core.log","Core"),("Assets.log","Blender"),("Scaffold.log","Scaffold")]:
    proof+=link(folder/filename,label)
for mode in (hi,lo):
    file=reports/("visual_review_"+mode.name+".json")
    shots=json.loads(file.read_text(encoding="utf8"))
    assert len(shots)==20 and {Path(s["path"]).name for s in shots}=={Path(row[2]).name for row in gallery.values()}
    proof+=link(file,"DX12" if mode==hi else "DX11")
template="""<!doctype html><html lang="vi">
<meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Chemistry Lab 3D · Duyệt Phase 2</title>
<style>
*{box-sizing:border-box}body{margin:0;background:#080c12;color:#f1f5f9;font:16px/1.6 "Segoe UI",system-ui,sans-serif}
main{margin:auto;max-width:1440px;padding:clamp(14px,4vw,54px)}h1,h2{line-height:1.18;letter-spacing:-.02em}h1{font-size:clamp(28px,4vw,44px);margin:.3em 0 .6em}h2{font-size:23px;margin:1.6em 0 .6em}
p{max-width:90ch;margin:.7em 0;color:#becbd9}small{font-weight:650;letter-spacing:.12em;text-transform:uppercase;color:#22d3ee}
a{color:#87e9f8;text-decoration-thickness:1px;text-underline-offset:4px}a:hover{color:white}b{font-weight:650}
nav,footer{display:flex;gap:12px;flex-wrap:wrap;align-items:center}footer{gap:20px;margin-top:12px;font-size:14px}nav{padding:16px 0;justify-content:space-between}
select,button{background:#161f2c;border-radius:6px;border:1px solid #35495e;color:#e0f2fe;padding:9px 16px;font:inherit;cursor:pointer}
button:hover,select:hover{background:#1e2b3d;border-color:#38bdf8}button[aria-pressed=true]{color:#071018;background:#22d3ee;border-color:#22d3ee;font-weight:600}
:focus-visible{outline:2px solid #38bdf8;outline-offset:3px}
figure{margin:0;min-width:0}figure img{width:100%;display:block;border-radius:10px;aspect-ratio:16/9;background:#0f151e}
figcaption{font-size:14px;color:#bccddd;margin-top:8px;display:flex;align-items:center;justify-content:space-between;gap:8px}
.pair{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:16px}.table{overflow:auto;border:1px solid #253447;border-radius:10px;margin-top:20px}
table{width:100%;min-width:680px;background:#0f151e;border-collapse:collapse;font-variant-numeric:tabular-nums}
td,th{text-align:right;padding:12px 16px;border-bottom:1px solid #253447}th{color:#b6c7d9;background:#161f2c}tr:last-child td{border-bottom:0}
td:first-child,th:first-child{text-align:left}.pass{color:#34d399}.warn{color:#fbbf24}
hr{margin:32px 0;border:0;border-bottom:1px solid #253447}
@media(max-width:900px){.pair{grid-template-columns:1fr}select,button{padding:7px 9px;font-size:14px}nav{gap:8px}}
</style>
<main><small>Chemistry Lab 3D &nbsp; / &nbsp; UE 5.9 &nbsp; / &nbsp; Phase 2</small>
<h1>Ánh sáng và bố cục phòng lab</h1>
<p>_LEDE_</p>
<nav><select id="shot" aria-label="Chọn góc chụp">_MENU_</select>
<div><button id="past" aria-pressed="true">Trước và sau</button> <button id="tier" aria-pressed="false">High và Potato</button></div>
<div><button id="prev" aria-label="Ảnh trước">←</button> <button id="next" aria-label="Ảnh tiếp">→</button></div></nav>
<div class="pair">
<figure><a target="_blank" rel="noopener"><img alt=""></a><figcaption><span></span><a target="_blank" rel="noopener">Ảnh gốc</a></figcaption></figure>
<figure><a target="_blank" rel="noopener"><img alt=""></a><figcaption><span></span><a target="_blank" rel="noopener">Ảnh gốc</a></figcaption></figure>
</div>
<p>Chọn một trong 20 góc chụp. Bấm vào ảnh để xem PNG ở độ phân giải gốc. Cảnh 03 dùng hiệu ứng dàn dựng cho phép đo hình ảnh. Cảnh 13 lấy số liệu từ phiên sự nghiệp thực trong game.</p>
<h2>High DX12 · _PASS_/5 góc đạt 60 FPS</h2>
<p>GeForce RTX 3050 Laptop 6 GB · 1920 × 1080 · tỉ lệ dựng hình 85% · Development chạy độc lập. Mỗi góc dùng 120 khung hình khởi động và 300 khung đo, tắt âm thanh và VSync.</p>
<div class="table"><table><thead><tr><th>Góc máy</th><th>Lịch sử</th><th>Trước</th><th>Sau 1</th><th>Sau 2</th><th>TB sau</th><th>Thay đổi</th><th>P95 sau (ms)</th></tr></thead>
<tbody>_ROWS_</tbody></table></div>
<p>Các cột FPS trước và sau là trung bình của hai lượt đo mới cho từng góc. P95 là trung bình hai giá trị phân vị 95 của thời gian khung hình. Cột lịch sử trích báo cáo cũ. Hai lượt trung gian lưu cấu hình High trước lần tinh chỉnh cuối, không tính vào trung bình. Mức tải nền trên máy có thể thay đổi giữa các lượt.</p>
<p>High dùng TAAU thay cho TSR, giảm số mẫu chiếu sáng gián tiếp và dùng lưới FBX thông thường. Lumen, bóng ảo, khúc xạ và sương thể tích vẫn hoạt động. Thay đổi FPS bao gồm cả tinh chỉnh chất lượng và ánh sáng. Mốc 60 FPS tính trên trung bình mỗi góc. P95 trên 16,67 ms cho thấy vẫn có khung hình chậm.</p><footer>_RAW_</footer>
<hr><h2>Kiểm tra vận hành</h2>
<p>_TESTS_</p><footer>_PROOF_</footer>
<h2>Ghi chú duyệt ảnh</h2><p>_NOTES_</p>
<p>Hai cấu hình được chụp trên cùng GPU. Kết quả Potato DX11 kiểm tra đường kết xuất SM5 ở 1280 × 720, tỉ lệ 60%. Chưa đo trên iGPU.</p>
</main>
<script>
const shots=_GALLERY_;
const byId=id=>document.getElementById(id), shot=byId('shot'), photos=document.querySelectorAll('figure');
let tiers=location.hash.endsWith('-tiers');
const requested=parseInt(location.hash.slice(1));shot.value=shots[requested]?requested:1;
function show(){
 const s=shots[shot.value], high='High · DX12 · 1080p', low='Potato · DX11 · 720p';
 const pairs=tiers?[[s[2],high],[s[3],low]]:[[s[1],s[4]],[s[2],high]];
 for(const [idx,[url,tag]] of pairs.entries()){
  const p=photos[idx], img=p.querySelector('img');img.src=url;img.alt=s[0]+' · '+tag;
  p.querySelector('span').textContent=tag;
  for(const a of p.querySelectorAll('a'))a.href=url;
 }
 byId('past').setAttribute('aria-pressed',String(!tiers));byId('tier').setAttribute('aria-pressed',String(tiers));
 history.replaceState(null,"",'#'+shot.value+(tiers?'-tiers':''));
}
shot.onchange=show;
byId('past').onclick=()=>{tiers=false;show()};byId('tier').onclick=()=>{tiers=true;show()};
function advance(n){shot.selectedIndex=(shot.selectedIndex+n+shot.length)%shot.length;show()}
byId('next').onclick=()=>advance(1);byId('prev').onclick=()=>advance(-1);show();
</script></html>"""
for tag,value in {"LEDE":intro,"NOTES":notes,"TESTS":facts,"PROOF":proof,"PASS":str(passes),"ROWS":rows,"MENU":menu,"RAW":rawlinks,"GALLERY":json.dumps(gallery,ensure_ascii=False)}.items():
    template=template.replace("_"+tag+"_",value)
(folder/"index.html").write_text(template,encoding="utf-8")
print(json.dumps(stats,indent=2))
