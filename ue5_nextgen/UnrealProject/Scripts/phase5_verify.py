"""Check the UFS payload using the build owner's UnrealPak key file and hashes."""
from pathlib import Path
from phase5_package import Edition, SHARED_DATA
from phase5_run import root, core, project, reports, engine, sha, save, game, run, snapshot
import sys,json,re,tempfile

def check_encryption(name,result,listing):
    # UE 5.9 -List omits per-entry encryption flags. Require the writer's
    # encrypted count to cover the entire unfiltered list in this single pak.
    log=(reports/(name+'UAT.log')).read_text('utf8',errors='replace')
    groups=re.findall(r'Encryption - ENABLED\s+LogPakFile: Display:\s+Files: (\d+)\s+LogPakFile: Display:\s+Index: Encrypted',log)
    listed=re.findall(r'Display: (\d+) files \(\d+ bytes\), \(0 filtered bytes\)',listing)
    assert len(groups)==len(listed)==1 and groups==listed and int(groups[0])>0
    assert result['aes_config']
    result.update(encrypted_files=int(groups[0]),listed_files=int(listed[0]),index_encrypted=True)
    for path in result['data']:
        assert f'"/{path}"' in listing or f'/Content/Data/{path}" offset:' in listing
    result['encrypted']={path:True for path in result['data']}
    save(reports/(name+'Verify.json'),result)
    print(name,'AES',groups[0],'of',listed[0],'and index')

def verify(name):
    e=Edition(name)
    folder=e.archive/'Windows'
    manifest=folder/'Manifest_UFSFiles_Win64.txt'
    paths={row.split('\t')[0] for row in manifest.read_text('utf-8-sig').splitlines()}
    assert not list(folder.rglob('*.json'))
    for ini in folder.rglob('*.ini'):
        assert 'crypto' not in ini.name.lower() and b'encryptionkey=' not in ini.read_bytes().lower()
    binary=Path(game)/'Binaries/Win64'/(game+'-Win64-Shipping.exe')
    assert all((folder/p).is_file() for p in [binary,game+'.exe','Play_Ultra_DX12.cmd','Play_Potato_DX11.cmd'])
    stage=e.lab/'Saved/StagedBuilds/Windows'
    for f in stage.rglob('*'):
        if f.is_file() and f.name!=game+'.exe':
            assert sha(f)==sha(folder/f.relative_to(stage)),f.name
    pack=folder/game/'Content/Paks'
    for ext in ('pak','ucas','utoc'): assert any(f.stat().st_size for f in pack.glob('*.'+ext))
    pak,=pack.glob('*.pak')
    settings=json.loads(e.metadata.read_text('utf-8-sig'))
    aes=all(settings.get(k) for k in ['EncryptionKey','bEnablePakIndexEncryption','bEnablePakFullAssetEncryption'])
    tool=engine/'Binaries/Win64/UnrealPak.exe'
    args=[tool,pak,'-cryptokeys='+str(e.metadata),'-unattended']
    listing=run(name+'Index',args+['-List'],240)
    datafiles={}
    with tempfile.TemporaryDirectory(dir=e.base) as scratch:
        run(name+'ReadUFS',args+['-Extract',scratch,'-Filter=**/Content/Data/*'],240)
        for f in e.data.iterdir():
            copy,=Path(scratch).rglob(f.name)
            assert sha(f)==sha(copy),f.name
            datafiles[f.name]=sha(copy)
        for filename in SHARED_DATA:
            assert datafiles[filename]==sha(project/'Content/Data'/filename),filename
        def payload(key):
            return json.loads(next(Path(scratch).rglob(key+'.json')).read_text('utf-8-sig'))
        r,c,l=map(payload,('reagents','contracts','localization'))
    source=lambda key: json.loads((core/'data'/(key+'.json')).read_text('utf8'))
    jobs=[j for j in source('contracts') if j['chapter']<=(2 if e.demo else 5)]
    hidden=set(j['id'] for j in source('contracts'))-set(j['id'] for j in jobs)
    assert c==jobs and all(not hidden.intersection(t) for t in l.values())
    assert len(l)==12 and all(set(t)==set(l['en']) and all(v.strip() for v in t.values()) for t in l.values())
    ids={x['id'] for x in r}
    assert len(ids)==(47 if e.demo else 102)
    for sub,prefix in [('Art/Labels','T_Label_'),('Materials/Labels','M_Label_')]:
        selected={Path(p).stem.removeprefix(prefix) for p in paths if p.startswith(game+'/Content/'+sub+'/') and p.endswith('.uasset')}
        assert selected==ids,(sub,selected^ids)
    art={Path(p).name for p in paths if p.startswith(game+'/Content/Art/Catalog/') and p.endswith('.uasset')}
    assert art=={p.name for p in (e.lab/'Content/Art/Catalog').glob('*.uasset')}
    assert not any('Product_'+x['id'].replace('-','_')+'.uasset' in art for x in source('reagents') if x['id'] not in ids)
    entries={f.relative_to(folder).as_posix():sha(f) for f in sorted(folder.rglob('*')) if f.is_file()}
    checksum=e.archive/'SHA256.txt'
    checksum.write_text(''.join(h+'  Windows/'+p+'\n' for p,h in entries.items()),encoding='utf8')
    for row in checksum.read_text('utf8').splitlines():
        h,p=row.split('  ',1)
        assert sha(e.archive/p)==h
    result=dict(edition=name,bytes=sum((folder/p).stat().st_size for p in entries),files=len(entries),
                binary_sha256=entries[binary.as_posix()],pak_bytes=pak.stat().st_size,sha256=sha(checksum),
                loose_json=0,catalog_images=len(art),labels=len(ids),reagents=len(r),contracts=len(c),
                chapters=sorted({j['chapter'] for j in c}),keys=len(l['en']),languages=len(l),
                data=datafiles,aes_config=bool(aes),excluded_jobs=len(hidden),
                excluded_reagents=len(source('reagents'))-len(ids),stage_matches=True)
    check_encryption(name,result,listing)
    snapshot()
if __name__=='__main__': verify(sys.argv[1])
