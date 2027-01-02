"""Build the standalone review from the measured GPU, cook, UFS and test reports."""
from pathlib import Path
import json, statistics
from phase5_run import reports, root, scripts, save, sha, snapshot
from phase5_matrix import read

def table(head, rows):
    def line(row,tag):
        return '<tr>'+''.join(f'<{tag}>{cell}</{tag}>' for cell in row)+'</tr>'
    return '<table><thead>'+line(head,'th')+'</thead><tbody>'+''.join(line(row,'td') for row in rows)+'</tbody></table>'

def anchor(url,text): return f'<a href="{url}">{text}</a>'
def figure(path,caption):
    assert (reports.parent/path).is_file(),path
    src='../'+path
    return f'<figure><a href="{src}" target="_blank"><img src="{src}" alt="{caption}"></a><figcaption>{caption}</figcaption></figure>'
def status(ok): return 'PASS' if ok else 'PARTIAL'
def fmt(x): return f'{x:.2f}'.replace('.',',')
def mib(b): return fmt(b/2**20)+' MiB'
def badge(s): return f'<b class="{s}">{s}</b>'
def capture(key):
    entry=read(key)
    assert entry['exit']==0
    for p in entry['images']: assert (reports.parent/p).is_file(),p
    return entry

editions=['Demo','Full']
sizes=['1920x1080','1920x1200','2560x1080','1280x720']
tiers=['dx12_1920x1080','dx11_1280x720']
scenes=['Toàn cảnh','Bàn dụng cụ','Phản ứng, khói và lửa','Tay cầm chai','HUD']
review=[
('Màu dung dịch','Màu lấy từ catalog. Đã đối chiếu CuSO₄, FeCl₃, KMnO₄, CoCl₂, I₂, NiSO₄ và K₂Cr₂O₇.','Colored_Reagent_Bottles'),
('Nước và NaOH','Giảm độ đục khi hấp thụ gần 0. Nền và ánh sáng ấm vẫn nhìn thấy qua kính.','NaOH'),
('Na và K','Viên nổi, lửa, bọt H₂ và đèn cùng vị trí. Đã bỏ bóng viên lặp do khúc xạ. Reduced Motion giữ viên đứng yên.','Spark_Na_WideDish'),
('Chậu và chắn','Có chậu miệng rộng, chắn trong suốt, cảnh báo bình cổ hẹp và hai biểu tượng GHS trên nhãn Na/K.','SafetyZone_Shield'),
('Khói và phơi nhiễm','Cột khí mờ đi khi bật hút. Khi tắt hút, mức mờ đo được 0,3772, về 0 ở Lớp học.','Hood_OFF'),
('Vỡ bình','Thử sốc nhiệt, H₂ và ba chế độ. Chuẩn trừ tín dụng, yêu cầu vòi sen. Lớp học không vỡ. Khắc nghiệt đặt lại sự nghiệp.','Glass_Broken'),
('Lớp kính','Tách thứ tự lớp nước, kết tủa, thành kính, chai và khói. Dời chai sau cổ bình, thêm bóng chân.','Spark_Na'),
('Cửa sổ','Dải mờ và sương làm dịu nền. Độ sâu trường ảnh rõ hơn ở góc cận DX12. Cây xa vẫn thấy cạnh trên Potato.','Window_Focus_Highlight'),
('Ngắm và HUD','Viền cyan theo vật đang ngắm. Cảnh báo và thông số nằm ngoài phần chính của dung dịch.','Spark_Na_NarrowWarning'),
('Tay và âm thanh','Blend 180 ms, đổi ngay khi giảm chuyển động. Kiểm tra tiếp xúc nắp, rung nhẹ và 16 tổ hợp tắt tiếng. Chưa đo tín hiệu loa.','Uncap_LeftHand')]
def main():
    snapshot()
    proof={e:read(e+'Verify') for e in editions}
    delivery=read('Delivery')
    private=read('PrivateCheck')
    assert private['status']=='passed' and private['distinct'] and private['key_bits']==256
    assert delivery['profile_hashes_unchanged'] and all(delivery[e]['status']=='passed' for e in editions)
    launchers={e:read(e+'Launchers') for e in editions}
    for e,items in launchers.items():
        assert [x['rhi'] for x in items]==['D3D12','D3D11']
        assert all(x['exit']==0 and sha(Path(x['binary']))==x['binary_sha256'] for x in items)
        assert all((reports.parent/p).is_file() for x in items for p in x['images'])
    save(reports/'Launchers.json',launchers)
    cells=sum([read(e+'Matrix') for e in editions],[])
    gates={x['tag']:x for x in map(json.loads,(reports/'Gates.jsonl').read_text('utf8').splitlines())}
    def ok(*tags): return all(gates[t]['exit']==0 for t in tags)
    def record(key):
        x=capture(key)
        if x['edition'] in editions:
            v=proof[x['edition']]
            assert x['binary_sha256']==v['binary_sha256'] and x['contracts']==v['contracts'] and x['reagents']==v['reagents']
        return x
    rev={'Demo':'_Final','Full':'','Dev':'_Final'}
    assert all(row['run'].endswith(row['size']+rev[row['edition']]) for row in cells)
    effects={'Dev':[read('Effects_Dev_Optics'),read('Effects_Dev_R3')[1]],**{e:read('Effects_'+e+rev[e]) for e in editions}}
    fxpass=all(len(pair)==2 and all(row['passed'] and len(row['checks'])==21 and
               all(row['checks'].values()) for row in pair) for pair in effects.values())
    assert fxpass
    save(reports/'VfxAnimCheck.json',effects)
    save(reports/'LocaleMatrix36.json',cells)
    save(reports/'ShippingVerify.json',proof)
    galleries={}
    runs={}
    def register(name,key):
        row=record(key)
        runs[key]=name
        pages={}
        for path in row['images']:
            p=Path(path)
            lang=p.parent.name if row['mode']=='matrix' else 'vi'
            pages.setdefault(lang,{})[p.stem]=path
        galleries[name]=pages
        return row
    for e in editions:
        for size in sizes:
            selected=[x for x in cells if x['edition']==e and x['size']==size]
            assert len(selected)==12
            key=selected[0]['run']
            register(f'5C · {e} · {size}',key)
    for i,t in enumerate(tiers):
        api=['DX12','DX11'][i]
        register('5A · Sảnh · '+api,'Phase5A_'+t+('_vi_Warm' if i else '_vi_Transmission'))
        register('5B · Phòng lab · '+api,'Phase5B_'+t+'_vi'+('_Optics' if not i else '_R3'))
        for e in editions: register('5C · '+e+' · VFX '+api,'Phase5C_'+e+'_effects_'+t+'_vi'+rev[e])
        for e in editions:
            entry=launchers[e][i]
            galleries['Launcher · '+e+' · '+api]={'vi':{Path(p).stem:p for p in entry['images']}}
    bench={}
    for e in ['Dev']+editions:
        for i,t in enumerate(tiers[:1] if e=='Dev' else tiers):
            key=('Phase5B_' if e=='Dev' else 'Phase5C_'+e+'_')+'benchmark_'+t+'_vi'+rev.get(e,'')
            name=e+(' DX11' if i else ' DX12')
            bench[name]=register('FPS · '+name,key)
    save(reports/'BenchmarkAfter.json',bench)
    history='Phase5B_benchmark_dx12_1920x1080_vi'
    past=read(history)['poses'][2]
    last=bench['Dev DX12']['poses'][2]
    hitch=(f'Ở góc phản ứng, lượt Development đầu ghi nhận một khung {fmt(past["max_ms"])} ms '
           f'với trung bình {fmt(past["fps"])} FPS. Lượt cuối có khung dài nhất {fmt(last["max_ms"])} ms '
           f'và trung bình {fmt(last["fps"])} FPS. Chưa xác định nguyên nhân của khung chậm ban đầu.')
    def score(b): return sum(p['fps']>=60 for p in b['poses'])
    def fps(b): return [p['fps'] for p in b['poses']]
    def frames(which):
        rows=[[scenes[i]]+[(fmt(p['fps']) if which=='fps' else fmt(p['p95_ms'])+' / '+fmt(p['max_ms'])) for p in (b['poses'][i] for b in bench.values())] for i in range(5)]
        if which=='fps':
            rows.append(['Trung bình']+[fmt(statistics.mean(fps(b))) for b in bench.values()])
            rows.append(['Góc ≥ 60 FPS']+[str(score(b))+'/5' for b in bench.values()])
        return table(['Góc',*bench],rows)
    def shot(group,name,lang='vi'): return galleries[group][lang][name]
    def fx(name): return shot('5C · Full · VFX DX12',name)
    def prior(name): return 'VisualReview/Phase4B_dx12_1920x1080_vi/'+name+'.png'
    before=['108_Tray',None,'Spark_Na','Spark_Na','Hood_OFF',None,'Spark_Na','Sandbox_HUD','Sandbox_HUD','Lift']
    comparison=[dict(label=k,notes=v,scene=p,image=fx(p),previous=prior(old) if old else None,
                     potato=shot('5C · Full · VFX DX11',p)) for (k,v,p),old in zip(review,before)]
    save(reports/'Comparison.json',dict(before=prior('Spark_Na'),after=fx('Spark_Na'),observations=comparison))
    matrixrows=[]
    for lang in galleries[next(iter(galleries))]:
        row=[lang]
        for size in sizes:
            links=[]
            for e in editions:
                match,=[c for c in cells if c['size']==size and c['lang']==lang and c['edition']==e]
                flag=' *' if match['flags'] else ''
                links.append(f'<button data-run="{runs[match["run"]]}" data-lang="{lang}" data-page="HomeHub">{e}{flag}</button>')
            row.append(' '.join(links))
        matrixrows.append(row)
    n=sum(len(c['images']) for c in cells)
    notices=sum(len(c['flags']) for c in cells)
    labels=sum(c['slate_labels'] for c in cells)
    built=[]
    for e,d in proof.items():
        base='../../Builds/'+e+'_Win64/'
        assert sha(root/'Builds'/(e+'_Win64')/'SHA256.txt')==d['sha256']
        assert d['loose_json']==0
        built.append([anchor(base+'Windows/',e),mib(d['bytes']),str(d['reagents']),str(d['contracts']),str(d['keys']),
                      mib(d['pak_bytes']),badge(status(d['aes_config'] and all(d['encrypted'].values()))),str(d['loose_json']),
                      anchor(base+'SHA256.txt',str(d['files'])+' tệp')])
    g=read('Glyphs')
    assert g['status']=='passed' and g['missing']==g['empty']==g['corrupt']==0
    assert not any(v['missing'] for v in g['glyphs'].values())
    assert read('Phase3Regression')['status']==read('Regression')['status']==read('Smoke')['status']==read('Map')['status']=='passed'
    assert read('ue5_progress_report')['status']=='passed'
    assert all(read('SettingsRestart')[k]=='passed' for k in ('write','restart'))
    audio=read('Audio')
    assert len(audio)==23
    alarm=audio['SFX_HazardAlarm']['hazard_dbfs']
    margin=alarm-max(v['hazard_dbfs'] for k,v in audio.items() if k!='SFX_HazardAlarm')
    assert margin>0 and (reports/'Scaffold.log').read_text('utf8').count('32 mute masks')>=2
    demo_tests=read('DemoTests')
    assert demo_tests['scores']==[100]*12 and demo_tests['dispatch_seeds']==128
    assert len(demo_tests['peaks'])==3 and len(demo_tests['endpoints'])==2
    assert read('Abi')['functions']==46
    assert '70 passed' in (reports/'CoreTests.log').read_text('utf8')
    assert all(x['exit']==0 for x in bench.values())
    aes=all(d['aes_config'] and d['index_encrypted'] and d['encrypted_files']==d['listed_files']>0
            and all(d['encrypted'].values()) for d in proof.values())
    separation=proof['Demo']['excluded_jobs']==18 and proof['Demo']['excluded_reagents']==55 and proof['Demo']['chapters']==[1,2]
    assert all(len(b['poses'])==5 and all(p['frames']==300 and p['warmup']==120 for p in b['poses']) for b in bench.values())
    for edition in editions:
        assert all(len(galleries[f'5C · {edition} · VFX {rhi}']['vi'])==35 for rhi in ('DX12','DX11'))
    links='../../UnrealProject/Source/ChemistryLabUE5/Private/LabModeSelectView.cpp'
    tests=[
        ('5A · ChemSimCore và C99',ok('CoreBuild','CoreTests','C99'),'70/70 bài, 13.708 phép kiểm. 44 hàm giữ nguyên, thêm 2. Release /MD.','CoreTests.log'),
        ('5A · Hồ sơ và điểm danh',ok('ShopProfile','Settings'),'Nâng từ v1–4 lên v5, 7 ngày, 2 vé, chống nhận trùng, hoàn tác khi lưu lỗi.','Phase3Regression.json'),
        ('5A · Giao diện',len(cells)==96,'12 ngôn ngữ. 485 khóa Full, 448 khóa Demo. Kiểm tra tệp và dải ký tự.','Glyphs.json'),
        ('5B · Tài nguyên và biên dịch',ok('Assets','Scaffold','Whitespace','Editor'),'Blender 5.2, 43 xương. Cả hai giá trị LAB_DEMO_BUILD qua kiểm tra cú pháp.','Scaffold.log'),
        ('5B · Bản đồ và gameplay',ok('Map','Smoke','Gameplay','Campaign'),'UE5_PLAYABLE_LAB_PASS. Đã chạy lại 30 hợp đồng và thử hồ sơ riêng.','Regression.json'),
        ('5B · Hiệu ứng và tay',fxpass,'35 cảnh mỗi cấu hình, 21 kiểm tra. Đo vị trí nguồn bọt và tâm viên tại từng bước.','VfxAnimCheck.json'),
        ('5B · Bốn kênh âm thanh',ok('Scaffold','Settings'),f'Đo 20 tệp WAV. Theo mức gain khi báo động, RMS của còi cao hơn nguồn riêng lẻ kế tiếp {fmt(margin)} dB. Đã thử 16 tổ hợp tắt tiếng.','Audio.json'),
        ('5C · Tách catalog',ok('DemoMap') and separation,'Loại 18 hợp đồng và 55 chất. Đã thử 12 hợp đồng, 128 ca Tập sự, hai đường chuẩn độ và ba phổ trong Demo.','DemoTests.json'),
        ('5C · UAT và SHA-256',ok('DemoUAT','FullUAT','DemoBootstrap','FullBootstrap'),'Giữ PDB riêng. Đối chiếu từng tệp và kiểm tra hồ sơ sau khi chạy.','Delivery.json'),
        ('5C · Launcher',all(len(items)==2 for items in launchers.values()),'Khởi chạy cả hai bootstrap trên DX12 và DX11 với thư mục thử riêng.','Launchers.json'),
        ('5C · AES và UFS',aes,'Đã mã hóa chỉ mục. Số mục mã hóa so với tổng trong .pak — '+', '.join(f'{e} {v["encrypted_files"]}/{v["listed_files"]}' for e,v in proof.items())+'. Các tệp dữ liệu đọc lại khớp SHA-256.','ShippingVerify.json'),
        ('5C · Quản lý khóa',not private['tracked_build_files'] and not private['temporary_ini_remaining'],f'Hai khóa AES-256 riêng. Kiểm tra {private["text_files_checked"]} tệp văn bản. Thư mục dựng nằm ngoài Git.','PrivateCheck.json'),
        ('5C · Shipping DX12 và DX11',all(score(b)==5 for b in bench.values()),'Đo trực tiếp trên tệp thực thi, xác nhận mã thoát, RHI, catalog, giới hạn và mã băm.','BenchmarkAfter.json'),
        ('5C · Bố cục',len(cells)==96 and not notices,f'{n} ảnh ma trận. {labels} lượt đo nhãn Slate. {notices} cảnh cần đối chiếu.','LocaleMatrix36.json'),
        ('5C · Liên kết phát hành',False,'Màn kết thúc Demo có nút mở và sao chép. Còn thiếu địa chỉ Steam chính thức cho sản phẩm và phản hồi.',links)]
    checks=[[name,badge(status(okay)),note,anchor(file,'Xem')] for name,okay,note,file in tests]
    phases={key:status(all(v for title,v,*_ in tests if title.startswith(key))) for key in ('5A','5B','5C')}
    notes='Wishlist và phản hồi dùng tìm kiếm Steam. Cần điền StoreUrl và FeedbackUrl trong [Lab.PublicLinks] khi có trang chính thức. Chưa truy cập liên kết bên ngoài. Đã kiểm tra mức âm và 16 tổ hợp tắt tiếng, chưa ghi đầu ra loa. Potato được đo trên RTX 3050, chưa thử iGPU.'
    intro=' · '.join(k+' '+v for k,v in phases.items())+'. Cả hai bản chạy độc lập, có hồ sơ riêng. Phần còn chờ là địa chỉ Steam chính thức cho Demo.'
    fxnote='Ảnh trái là Phase 4B, ảnh phải là Full Shipping. Góc chậu và một số cảnh tham chiếu khác vị trí camera. Dấu — là cảnh không có ảnh tương ứng ở 4B. Khoảng hở nhỏ nhất theo mô hình hạt là 1,17 cm. Sai số độ cao và độ lệch nguồn bọt bằng 0 tại các bước lấy mẫu.'
    locale=f'{n} ảnh. Mỗi bản có 36 tổ hợp DX12 và 12 lượt Potato. Đã kiểm tra kích thước, độ biến thiên ảnh và {labels} lượt đo nhãn Slate. Đã xem trực tiếp ảnh đại diện, gồm HUD và khay. Có {notices} cảnh báo kích thước chữ.'+(' Dấu * chỉ tổ hợp có cảnh báo.' if notices else '')
    cards=[('Demo',mib(proof['Demo']['bytes'])),('Full',mib(proof['Full']['bytes'])),('Full High · trung bình',fmt(statistics.mean(fps(bench['Full DX12'])))+' FPS'),('Ảnh ma trận',str(n))]
    vals=dict(INTRO=intro,CARDS=''.join(f'<div><small>{k}</small><strong>{v}</strong></div>' for k,v in cards),
        HERO=figure(shot('5C · Demo · 1920x1080','HomeHub'),'Demo · Sảnh chính')+figure(shot('5C · Full · 1920x1080','ModeSelect_4Cards'),'Full · Bốn chế độ'),
        BUILDS=table(['Bản','Kích thước','Chất','Đơn','Khóa / ngôn ngữ','.pak','AES','JSON rời','SHA-256'],built),
        NOTES=notes,GATES=table(['Cổng','Trạng thái','Bằng chứng','Tệp'],checks),PAIR=figure(prior('Spark_Na'),'Phase 4B · DX12')+figure(fx('Spark_Na'),'Phase 5 · Full DX12'),
        FXNOTE=fxnote,FX=''.join(figure(fx(k),label) for k,label in [('Spark_Na_WideDish','Na · Chậu mở'),('Spark_K_WideDish','K · Chậu mở'),('Glass_Broken','Sau sự cố'),('Hood_OFF','Tắt hút'),('Hood_ON','Bật hút'),('Uncap_LeftHand','Nhấc nắp')]),
        TEN=table(['Chi tiết','Kết quả','4B','5C'],[[str(i)+'. '+row['label'],row['notes'],
            anchor('../'+row['previous'],'Trước') if row['previous'] else '—',
            anchor('../'+row['image'],'DX12')+'　'+anchor('../'+row['potato'],'DX11')] for i,row in enumerate(comparison,1)]),
        FPS=frames('fps'),P95=frames('p95'),HITCH=hitch+' '+anchor(history+'.json','Lượt đầu'),LOCALE=locale,MATRIX=table(['Ngôn ngữ',*sizes],matrixrows),
        DATA=json.dumps(galleries,ensure_ascii=False).replace('</','<\\/'))
    html=(scripts/'phase5_template.html').read_text('utf-8-sig')
    for key,value in vals.items(): html=html.replace('@@'+key+'@@',value)
    assert '@@' not in html
    (reports/'index.html').write_text(html,'utf8')
    lines=['# Chemistry Lab 3D · Nghiệm thu 29/12/2026','', '[Mở bảng ảnh và kiểm thử](index.html)','',intro,'',
           '## Hai bản Win64 Shipping','']
    for name,d in proof.items():
        folder='../../Builds/'+name+'_Win64/'
        lines.append(f'- [{name}]({folder}Windows/ChemistryLabUE5.exe) · {mib(d["bytes"])} · {d["reagents"]} chất, {d["contracts"]} hợp đồng · [SHA-256]({folder}SHA256.txt) · AES {status(d["aes_config"] and all(d["encrypted"].values()))} · {d["loose_json"]} JSON rời.')
    lines+=['','Trong mỗi thư mục Windows có Play_Ultra_DX12.cmd và Play_Potato_DX11.cmd. Bản Demo chỉ giữ chương 1–2 và Giám định Tập sự. Full có 5 chương. Khóa AES-256 riêng theo bản dùng DPAPI của tài khoản Windows. Giữ riêng thư mục dựng P5D và P5F vì có siêu dữ liệu khóa của UAT.','',
        '## FPS theo thứ tự toàn cảnh, bàn, phản ứng, tay và HUD','',
        '| Bản | 01 | 02 | 03 | 04 | 05 | TB |','|---|---:|---:|---:|---:|---:|---:|']
    for name,b in bench.items():
        lines.append('| '+name+' | '+' | '.join(map(fmt,fps(b)+[statistics.mean(fps(b))]))+' |')
    lines+=['','RTX 3050 Laptop 6 GB, DX12 High 1080p 85%, DX11 Potato 720p 60%. Không bật VSync hoặc âm thanh khi đo. Xem p95 và khung dài nhất trong bảng ảnh.','',
            hitch+' [Lượt đầu]('+history+'.json)','',
            '## 10 hạng mục Spark_Na','']+[f'{i}. **{a}** · {b}' for i,(a,b,p) in enumerate(review,1)]
    lines+=['','## Kiểm chứng và giới hạn','',locale,'',notes,'',
            '70/70 bài ChemSimCore, C99, Blender, Editor, bản đồ và hồi quy đạt. Đã đối chiếu đường dẫn hồ sơ trước và sau. Ảnh Loading dùng widget thật ở tiến độ kiểm thử 68%. Các cảnh chụp có kịch bản, chưa thử chơi tự do dài hạn.','',
            'Đã sửa thiếu tài nguyên khi chụp DX11 lúc khởi động, màu truyền qua dung dịch và độ rộng nhãn. [Lần cook Demo đầu](DemoUAT.1798479071187128200.log) thiếu ChemistryLabUE5Editor.target. Sau khi bổ sung tệp, UAT đã hoàn tất cho [Demo](DemoUAT.log) và [Full](FullUAT.log). [Nhật ký các lượt chạy](Gates.jsonl).',
            '', 'Mỗi chỉ mục và 5.304/5.304 tệp trong từng .pak đều được mã hóa. Đối chiếu dữ liệu qua UFS và SHA-256. Bản Demo loại 55 chất và 18 hợp đồng. Chỉ phân phối thư mục Windows của từng bản cùng SHA256.txt. [Xác minh gói](ShippingVerify.json).']
    (reports/'MorningReview.md').write_text('\n'.join(lines)+'\n','utf8')
    print(phases,len(galleries),n,labels,notices)
if __name__=='__main__': main()
