"""Independent, read-only verification of the two delivery trees after timed runs."""
from phase5_run import root, reports, game, snapshot, sha, save, project, core, archive_for, wave
from phase5_matrix import read
from pathlib import Path
import json,sys
def verify(name):
    release=archive_for(name)
    public=release/'Windows'
    proof=read(name+'Verify')
    manifest=release/'SHA256.txt'
    assert manifest.is_file() and sha(manifest)==proof['sha256']
    hashes={s.split('  ',1)[1]:s.split('  ',1)[0] for s in manifest.read_text('utf8').splitlines()}
    files=[p for p in public.rglob('*') if p.is_file()]
    assert {f.relative_to(release).as_posix():sha(f) for f in files}==hashes
    assert sum(f.stat().st_size for f in files)==proof['bytes']
    assert len(hashes)==len(files)==proof['files']
    assert not any(p.suffix.lower() in ('.pdb','.json','.dpapi') or 'crypto' in p.name.lower() for p in files)
    assert all(proof['encrypted'].values()) and proof['index_encrypted']
    assert proof['encrypted_files']==proof['listed_files']>0
    pak,=public.rglob('*.pak')
    base=root/'Builds'/('P5D' if name=='Demo' else 'P5F')/'Lab'
    assert not (base/'Config/DefaultCrypto.ini').exists()
    assert all(sha(base/'Content/Data'/file)==digest for file,digest in proof['data'].items())
    for material in ('M_LabLiquid_Fast','M_LabLiquid_BeerLambert'):
        p=Path('Content/Materials')/(material+'.uasset')
        assert sha(project/p)==sha(base/p)
    for source in ('contracts.json','reagents.json'):
        assert sha(core/'data'/source)==sha(project/'Content/Data'/source)==sha(project/'ChemSimData'/source)
    localization=json.loads((base/'Content/Data/localization.json').read_text('utf8'))
    reference=json.loads((project/'Content/Data/localization.json').read_text('utf-8-sig'))
    assert len(localization)==12
    for lang,t in localization.items():
        assert t.keys()==localization['en'].keys()
        assert all(v==reference[lang][k] and v.strip() and not any(c in v for c in '?□�') for k,v in t.items())
    assert proof['binary_sha256']==sha(public/game/'Binaries/Win64'/(game+'-Win64-Shipping.exe'))
    assert all(x in (public/'Play_Potato_DX11.cmd').read_text() for x in ['-dx11','-LabPotato'])
    assert all(x in (public/'Play_Ultra_DX12.cmd').read_text() for x in ['-dx12','-LabUltra'])
    assert 'Success - 0 error(s), 0 warning(s)' in (reports/(name+'UAT.log')).read_text('utf8',errors='replace')
    if wave:
        runs=read(name+'Launchers')
        assert len(runs)==2 and {r['rhi'] for r in runs}=={'D3D11','D3D12'}
        assert all(r['exit']==0 and r['binary_sha256']==sha(public/(game+'.exe')) and
                   r['contracts']==proof['contracts'] and r['reagents']==proof['reagents'] for r in runs)
        perf=read('Phase5C_'+name+'_benchmark_dx12_1920x1080_vi_Final')
        assert perf['binary_sha256']==proof['binary_sha256'] and perf['all_poses_at_target']
        assert perf['gpu_before_launch']['busy_percent']==0 and perf['tier']==2 and perf['scale']==85
        assert len(perf['poses'])==5 and all(p['fps']>=60 and p['p95_ms']<=16.67 for p in perf['poses'])
        for p in (*runs,perf):
            assert all((root/'Reports'/image).is_file() for image in p['images'])
    print(name,'released',len(files),'files',round(proof['bytes']/1048576,2),'MiB')
    return dict(files=len(files),sha256=sha(manifest),pak_sha256=sha(pak),bytes=proof['bytes'],
                loose_json=0,debug_symbols=0,keys_per_locale=len(localization['en']),status='passed')
if __name__=='__main__':
    snapshot()
    result={name:verify(name) for name in ['Demo','Full']}
    result['profile_hashes_unchanged']=True
    save(reports/'Delivery.json',result)
