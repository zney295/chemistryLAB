"""Assemble the offline RC evidence from checked binaries and fresh captures."""
from pathlib import Path
import hashlib
import json
import statistics
from PIL import Image,ImageStat

root=Path(__file__).resolve().parents[2]
reports=root/"Reports"
out=reports/"Phase4B"
archive=root/"Builds/Windows-x64/Windows"
locales="en vi zh-Hans ja ko de fr es pt-BR ru pl tr".split()
sizes=["1920x1080","1920x1200","2560x1080"]
pages=["Title","Sandbox_HUD","Shop","Settings"]+["Career"+str(i) for i in range(1,6)]+["Endless","UV_Vis","Titration"]


def load(name):
    return json.loads((out/(name+".json")).read_text("utf-8-sig"))


def rows(name,tag):
    fields=[row.split("\t") for row in (out/(name+".tsv")).read_text("utf8").splitlines()]
    return [row[1:] for row in fields if row[0]==tag]


def save(name,data):
    (out/(name+".json")).write_text(json.dumps(data,ensure_ascii=False,indent=2)+"\n",encoding="utf8")


def digest(file):
    with file.open("rb") as handle:
        return hashlib.file_digest(handle,"sha256").hexdigest()


def rendered_vfx(label):
    """Measure the final image at the fixed cameras in LabRCReview.cpp."""
    folder=reports/"VisualReview"/("Phase4B_"+label)
    def sample(name,rect):
        with Image.open(folder/(name+".png")) as im:
            w,h=im.size
            box=tuple(round(x*s) for x,s in zip(rect,(w,h,w,h)))
            return im.crop(box).convert("RGB"),box[0]
    def center(name,top,bottom):
        # Neutral hood wall behind NO2. Ignore grey pixels and the vent.
        im,left=sample(name,(.31,top,.69,bottom))
        total=moment=0
        for y in range(im.height):
            for x in range(im.width):
                r,g,b=im.getpixel((x,y))
                weight=max(0,r-max(g,b)-9)
                total+=weight
                moment+=weight*(left+x)
        assert total>0,(name,top)
        return round(moment/total,2)
    hood={}
    for state in ("OFF","ON"):
        name="Hood_"+state
        high=center(name,.13,.29)
        low=center(name,.49,.57)
        hood[state]=dict(upper_x_px=high,lower_x_px=low,lean_px=round(high-low,2))
    hood["additional_left_px"]=round(hood["OFF"]["lean_px"]-hood["ON"]["lean_px"],2)
    assert hood["additional_left_px"]>10,(label,hood)
    colors={}
    for ion in ("Na","K","Cu","Sr","Ba","Li","Ca"):
        # One strip on either side of the blue core, away from the nozzle.
        left,_=sample("Flame_"+ion,(.46,.6,.472,.74))
        right,_=sample("Flame_"+ion,(.528,.6,.54,.74))
        colors[ion]=[round((a+b)/2,1) for a,b in zip(ImageStat.Stat(left).mean,ImageStat.Stat(right).mean)]
    import itertools,math
    separation=min(math.dist(a,b) for a,b in itertools.combinations(colors.values(),2))
    assert separation>5,(label,colors)
    return dict(hood=hood,flame_rim_srgb=colors,minimum_rgb_distance=round(separation,2))


def matrix(resolutions=sizes):
    groups=[]
    for size in resolutions:
        key="Matrix_"+size
        run=load(key)
        assert run["build"]=="Shipping" and run["exit"]==0
        assert run["size"]==list(map(int,size.split("x")))
        assert run["rhi"]==("D3D11" if size=="1280x720" else "D3D12")
        captures=rows(key,"shot")
        for lang in locales:
            observed=[view for _,code,view in captures if lang==code]
            assert observed==pages
            data=[dict(view=view,labels=int(count),flags=flags) for code,view,count,*flags in rows(key,"layout") if lang==code]
            assert len(data)==11
            files=[img for img in run["images"] if f"/{lang}/" in img]
            assert len(files)==len(pages)
            groups.append(dict(language=lang,size=size,layout=data,
                               images={path:digest(reports/path) for path in files}))
    result=dict(groups=len(groups),screens=sum(len(g["images"]) for g in groups),
                labels=sum(entry["labels"] for g in groups for entry in g["layout"]),
                candidates=sum(len(entry["flags"]) for g in groups for entry in g["layout"]),
                method="Slate desired versus allocated size, 3 px tolerance. Inspect flags for wrapping, scrolling and clipping.",
                fonts=load("Glyphs"),cases=groups)
    if resolutions==sizes:
        result["potato"]=matrix(["1280x720"])
        if (out/"GlyphScreen.json").exists():
            scan=load("GlyphScreen")
            assert scan["images"]==result["screens"]+result["potato"]["screens"]
            result["screen_scan"]=dict(file="GlyphScreen.json",flagged_screens=len(scan["candidates"]))
        reviewed=load("ReviewNotes")
        result["review"]=reviewed["matrix"]
        findings=reviewed["visual_review"]
        assert findings["labels_measured"]==result["labels"]+result["potato"]["labels"]
        assert sorted((c["size"],c["language"],entry["view"]) for c in groups+result["potato"]["cases"]
                      for entry in c["layout"] for flag in entry["flags"])==sorted(tuple(row[:3]) for row in findings["reviewed_wraps"])
        result["visual_review"]=findings
        save("LocaleMatrix36",result)
    return result


def performance():
    previous=load("../Phase4A/Benchmark")
    result={}
    for name in ("Development","Shipping"):
        data=load(name+"Benchmark")
        assert data["rhi"]=="D3D12" and data["scale"]==85 and data["tier"]==2 and data["size"]==[1920,1080]
        data["pass_count"]=sum(p["fps"]>=60 for p in data["poses"])
        data["mean"]=round(statistics.mean(p["fps"] for p in data["poses"]),2)
        data["minimum"]=min(p["fps"] for p in data["poses"])
        result[name]=data
    comparison=[]
    for i,p in enumerate(previous["poses"]):
        values={k:v["poses"][i]["fps"] for k,v in result.items()}
        comparison.append(dict(view=p["name"],old_development=p["fps"],**values,
                               delta_dev_fps=round(values["Development"]-p["fps"],2)))
    extra=[name+".json" for name in ("DevelopmentWarmRun","DevelopmentSharedGPU","ShippingSharedGPU")
           if (out/(name+".json")).exists()]
    save("Comparison",dict(note="Phase 4A used staged mesh effects only. Phase 4B includes active Niagara emitters. GPU load can vary.",poses=comparison,other_runs=extra))
    save("BenchmarkAfter",result)
    return result,comparison


def shipping():
    manifest=reports/"SHA256.txt"
    paths={line[66:]:line[:64] for line in manifest.read_text("utf8").splitlines()}
    assert paths.keys()=={f.relative_to(archive).as_posix() for f in archive.rglob("*") if f.is_file()}
    assert not any(Path(key).name.lower() in ("contracts.json","reagents.json","localization.json") for key in paths)
    for key,sha in paths.items():
        assert digest(archive/key)==sha,key
    primary="ChemistryLabUE5/Binaries/Win64/ChemistryLabUE5-Win64-Shipping.exe"
    suite=["ShippingBenchmark"]+["Matrix_"+size for size in sizes+["1280x720"]]
    assert all(load(tag)["binary_sha256"]==paths[primary] for tag in suite)
    names=["dx12_1920x1080_vi","dx11_1280x720_vi"]
    runs=[load(name) for name in names]
    vfx={}
    for key,run in zip(names,runs):
        assert run["build"]=="Shipping" and run["exit"]==0 and run["reagents"]==91 and run["contracts"]==30
        assert run["binary_sha256"]==paths[primary]
        assert [int(row[-1]) for row in rows(key,"curve")]==[371,401]
        checks={tag:rows(key,tag) for tag in ("hood","vapor","fill","bubbles","spark","flame","hand","pose","layout","emitter","fade")}
        assert len(checks["hood"])==2 and all(float(x[1])>0 and x[2]=="1" for x in checks["hood"])
        assert len(checks["flame"])==7 and len({tuple(x[1:4]) for x in checks["flame"]})==7
        assert all(float(x[-2])>0 and x[-1]=="1" for x in checks["flame"])
        assert len(checks["spark"])==3 and all(float(x[1])>0 and x[-1]=="1" for x in checks["spark"])
        assert float(checks["bubbles"][0][0])>0 and checks["bubbles"][0][-1]=="1"
        assert len(checks["hand"])==10 and checks["hand"][5][1]=="0.000"
        assert {int(x[1]) for x in checks["pose"]}=={0,1,2,3}
        assert all(x[-1]=="1" for x in checks["pose"])
        probes=checks["emitter"]
        assert len(probes)==19 and all(x[3]==str(int(run["tier"]==0)) and x[6]=="1" for x in probes),probes
        empty,hood_off,hood_on,foam,sodium,potassium,*flames=probes[:13]
        dry,steam,chlorine,ammonia,quiet,steady=probes[13:]
        assert dry[1:3]==["empty","0"] and float(dry[4])==0 and float(dry[5])<=.001
        assert float(quiet[5])<.5 and float(quiet[4])<float(sodium[4]) and float(steady[5])==0
        vapors=checks["vapor"]
        assert len(vapors)==4 and vapors[0][-1]=="0" and all(v[-1]=="1" and float(v[-2])>.001 for v in vapors[1:])
        # Core starts mist above 92 C. The separate boiling bubble ramp starts
        # above 98 C. This capture verifies the mist, including its RGB.
        assert float(vapors[1][1])>92 and list(map(float,vapors[1][2:5]))==[.84,.92,1.]
        assert float(vapors[2][3])>float(vapors[2][4])
        assert float(vapors[3][2])>.7
        assert empty[1]=="empty" and empty[2]=="0" and float(empty[4])==0 and float(empty[5])<=.001
        assert float(hood_off[5])==0 and float(hood_on[5])>0
        assert float(foam[5])==0 and all(0<float(p[5])<=1 for p in (sodium,potassium))
        assert all(x[2]=="1" and float(x[4])>0 for x in probes[1:] if x[1]!="empty")
        assert len(flames)==7 and all(row[1]=="flame" for row in flames)
        assert len(checks["fill"])==4 and all(0<float(x[1]) and 0<float(x[2])<=1 and x[-1]=="1" for x in checks["fill"])
        fades=checks["fade"]
        assert any(f[2]=="1" and float(f[3])==1 for f in fades)
        assert any(f[2]=="0" and 0<float(f[3])<1 for f in fades)
        checks["images"]={img:digest(reports/img) for img in run["images"]}
        checks["rendered"]=rendered_vfx(key)
        vfx[key]=checks
    slow,fast=(vfx[n]["emitter"][1:] for n in names)
    assert all(float(lo[4])<float(hi[4]) for hi,lo in zip(slow,fast) if hi[1]!="empty")
    save("VfxAnimCheck",dict(runs=vfx,units=dict(emitter="stage, type, active, fast path, Hz, opacity/suction/spark fraction/flame motion, parameters valid",
         fade="stage, frame, reduced, normalized transition time, elapsed ms from step start",
         vapor="stage, temperature C, R, G, B, opacity, active",hood="stage, opacity, active",flame="stage, R, G, B, intensity, active",
         spark="stage, remaining seconds, active",hand="stage, reach, twist, arms scale, knuckle, cap center"),
         fade_seconds=.18,reduced_seconds=0,rig=load("Assets")["SK_ChemistArms_UE5.fbx"]))
    pak=(out/"Pak.log").read_text("utf16")
    assert all("PASS in pak "+name+".json" in pak for name in ["reagents","contracts","localization"])
    boot=load("Bootstrap")
    for key in ("Potato","Ultra"):
        assert boot[key]["exit"]==0 and boot[key]["last_response"]-boot[key]["first_response"]>=19.99
    result=dict(files=len(paths),binary_sha256=paths[primary],checked_runs=names+suite,bytes=sum((archive/p).stat().st_size for p in paths),sha256=digest(manifest),
                pak=pak.splitlines(),loose_catalogs=[],bootstrap=boot,smoke=runs)
    result["window_checks"]=[]
    for size in ("1280x720","1920x1080"):
        if (out/f"Heartbeat_{size}.json").exists():
            heartbeat=load("Heartbeat_"+size)
            assert heartbeat["count"]==heartbeat["responses"] and heartbeat["samples"][-1][0]>=20
            result["window_checks"].append(heartbeat)
    save("ShippingVerify",result)
    return result


if __name__=="__main__":
    grid=matrix()
    perf,compare=performance()
    pkg=shipping()
    notes=load("ReviewNotes")
    details=(f'{pkg["files"]} tệp đã được xác minh SHA-256. UnrealPak trích xuất đúng từng byte ba tệp JSON trong Content/Data. '
             'Không có bản JSON danh mục rời trong thư mục phát hành. UFS đóng gói dữ liệu và không cung cấp tính bí mật bằng mã hóa. '
             'Hai lượt chạy trực tiếp ghi nhận 91 thuốc thử và 30 hợp đồng. ')
    info=(f'{grid["screens"]} ảnh Shipping DX12, 12 màn hình mỗi tổ hợp. Bổ sung {grid["potato"]["screens"]} ảnh Potato DX11, đủ cả 12 ngôn ngữ ở 720p. '
          f'Đã kiểm tra {grid["labels"]+grid["potato"]["labels"]:,} lượt hiển thị nhãn Slate trong menu và 4.884 bản dịch. '
          +notes["matrix"])
    vfx=load("VfxAnimCheck")["runs"]
    high,low=(vfx[k]["emitter"] for k in ("dx12_1920x1080_vi","dx11_1280x720_vi"))
    stats=[
        f'Bình rỗng phát 0 hạt/giây. Lực hút chuyển từ {float(high[1][5]):g} sang {float(high[2][5]):g}. Khói phát {float(high[2][4]):g} hạt/giây ở High và {float(low[2][4]):g} ở Potato.',
        f'Bọt trong mẫu H₂O₂ có tốc độ phát {float(high[3][4]):.1f} hạt/giây ở High và {float(low[3][4]):.1f} ở Potato. Tia Na/K được chụp tại cùng mốc trong xung 480 ms.',
        f'Bảy bộ giá trị RGB khác nhau. Tốc độ phát hạt là {float(high[6][4]):g} ở High và {float(low[6][4]):g} ở Potato, tính theo giây.',
        'Tay trái tiến tới nắp trong 200 ms. SFX_CapUnscrew bắt đầu khi chạm. Các ảnh lấy mẫu từng pha của thao tác Q.',
        'Nhãn AU và pH dịch lên 5 px. Đã giảm tương phản họa tiết hạt ở khay cấp phát.',
        'Ảnh từ các màn hình thật qua kịch bản chạy tự động trong tệp Shipping.']
    displacement=[v["rendered"]["hood"]["additional_left_px"] for v in vfx.values()]
    stats[0]+=f' Đỉnh luồng khói lệch thêm {displacement[0]} px về trái ở DX12 và {displacement[1]} px ở DX11, so với chân luồng khói.'
    mix=load("Audio")
    alarm=mix["SFX_HazardAlarm"]["hazard_dbfs"]
    margin=alarm-max(a["hazard_dbfs"] for key,a in mix.items() if key!="SFX_HazardAlarm")
    audio=(f'Đã đo {len(mix)} WAV gốc và kiểm tra 4 thanh âm lượng cùng 4 nút tắt tiếng sau khởi động lại. '
           f'Khi có nguy hiểm, mức RMS tính theo gain mặc định của cảnh báo cao hơn nguồn thường lớn nhất {margin:.1f} dB. '
           'Giá trị này so sánh từng nguồn riêng lẻ trước khi trộn đầu ra.')
    data=dict(stats=stats,audio=audio,perf=perf,compare=compare,mib=round(pkg["bytes"]/1048576,1),count=grid["groups"],locales=locales,
              pages=pages,sizes=sizes+["1280x720"],notes=notes["limits"],matrixinfo=info,details=details)
    data["coverage"]={case["size"]+"/"+case["language"]:dict(
        images=len(case["images"]),labels=sum(x["labels"] for x in case["layout"]),
        flags=[x["view"] for x in case["layout"] if x["flags"]])
        for case in grid["cases"]+grid["potato"]["cases"]}
    template=Path(__file__).with_name("phase4b_template.html").read_text("utf8")
    (out/"index.html").write_text(template.replace("__RC_DATA__",json.dumps(data,ensure_ascii=False)),encoding="utf8")
    print(grid["groups"],grid["screens"],grid["labels"],grid["candidates"],pkg["bytes"],compare)
