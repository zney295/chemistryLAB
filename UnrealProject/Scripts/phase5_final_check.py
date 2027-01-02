"""Independent, read-only verification of the two delivery trees after timed runs."""
from phase5_run import root, reports, game, snapshot, sha, save, project, core, archive_for, wave
from phase5_matrix import read, collect, verify_reviewed_wraps
from phase5_fx_checks import measurements
from pathlib import Path
import argparse, json, subprocess

def check_reference(revision):
    """Allow a pinned checkout while the live editor project moves ahead."""
    ref=root/'Builds/P5F/Reference'
    assert ref.is_dir() and ref.resolve()==ref
    def git(*args,payload=None):
        return subprocess.check_output(['git',*args],input=payload,cwd=root).decode('utf8')
    commit=git('rev-parse','--verify','--end-of-options',revision+'^{commit}').strip()
    paths=['UnrealProject/'+p for p in ['Source','Config','Shaders','Content','ChemSimData',game+'.uproject']]
    paths+=['ChemSimCore/include','ChemSimCore/data']
    tracked={}
    for row in git('ls-tree','-r','-z',commit,'--',*paths).split('\0'):
        if row:
            entry,path=row.split('\t',1)
            tracked[path]=entry.split()[-1]
    actual={p.relative_to(ref).as_posix() for path in paths
            for p in ([(ref/path)] if (ref/path).is_file() else (ref/path).rglob('*')) if p.is_file()}
    assert tracked and actual==tracked.keys(),actual^tracked.keys()
    payload=''.join(str(ref/path)+'\n' for path in tracked).encode('utf8')
    hashes=git('hash-object','--stdin-paths',payload=payload).splitlines()
    assert hashes==list(tracked.values()),'Reference inputs differ from Git'
    print('Verified',len(hashes),'authoring files at',commit)
    return ref,dict(commit=commit,tracked_inputs=len(hashes))

def verify_wave(name,release,base,proof):
    # A successful cook alone cannot establish whether it used the refreshed assets.
    art=Path('Content/Art')
    sources=sorted((root/'ArtPipeline/Exports/GlassLOD1').glob('*.fbx'))
    assets=[art/'Glassware'/('SM_LabGlasswareAndTools_UE5_'+p.stem+'.uasset') for p in sources]
    assets.extend(art/'Catalog'/('Scene_'+card+'.uasset') for card in ('Career','Endless','Special','Training'))
    assert len(sources)==10
    for path in [*assets,Path('Config/DefaultGame.ini'),Path('Config/DefaultEngine.ini'),Path(game+'.uproject')]:
        assert sha(project/path)==sha(base/path),path
    # Three fallback meshes have fitted Fab replacements in the current map.
    # Require the actual runtime set in UFS, independent of the source copy.
    smoke=json.loads((root/'Reports/ue5_smoke_report.json').read_text('utf-8-sig'))
    assert smoke['status']=='passed'
    assert smoke["built_reflection_captures"]==1 and smoke["bench_reagents"]==0
    assert smoke["cabinet"]=={"clear":16,"amber":3,"powder":81,"alkali":2}
    live={mesh for mesh,count in smoke['glass_lod_components'].items() if count}
    manifest=(release/'Windows/Manifest_UFSFiles_Win64.txt').read_text('utf-8-sig')
    cooked={line.split('\t')[0] for line in manifest.splitlines()}
    required={f'{game}/{p.as_posix()}' for p in assets if p.stem in live or p.stem.startswith('Scene_')}
    assert len(required)==len(live)+4 and required<=cooked,required-cooked
    # Compare the real cook input to the authoring assets. The Demo level
    # intentionally differs because its cabinet has a shorter list of labels.
    cabinet=json.loads((base/'Content/Data/reagents.json').read_text('utf-8-sig'))
    containers={key:0 for key in ("clear","amber","powder","alkali")}
    inputs=[Path("Content/Art/Alpine/AlpineLab_SM_Pullout.uasset"),
            Path("Content/Maps/L_ChemistryLab_BuiltData.uasset")]
    level=Path("Content/Maps/L_ChemistryLab.umap")
    assert f"{game}/{level.as_posix()}" in cooked
    if name=="Full": inputs.append(level)
    for row in cabinet:
        kind=row["container"]
        containers[kind]+=1
        assert (row["phase"]=="solid")== (kind in ("powder","alkali")) == (row["mass_fraction"]==0)
        assert "supplied_phase" not in row and "stock_molar" not in row
        inputs.extend([art/"Labels"/("T_Label_"+row["id"]+".uasset"),
                       Path("Content/Materials/Labels")/("M_Label_"+row["id"]+".uasset")])
    assert all(containers.values()) and sum(containers.values())==proof['labels']
    for path in inputs:
        assert sha(project/path)==sha(base/path),path
        assert f"{game}/{path.as_posix()}" in cooked,path
    assert sha(core/'lib/Win64/ChemSimCore.lib')==sha(base.parent/'ChemSimCore/lib/Win64/ChemSimCore.lib')
    for path in (project/'Source').rglob('*'):
        if path.is_file(): assert sha(path)==sha(base/path.relative_to(project)),path
    launcher=sha(release/'Windows'/(game+'.exe'))
    runs=read(name+'Launchers')
    assert len(runs)==2 and {r['rhi'] for r in runs}=={'D3D11','D3D12'}
    assert all(r['exit']==0 and r['binary_sha256']==launcher and
               r['contracts']==proof['contracts'] and r['reagents']==proof['reagents'] for r in runs)
    effects=[]
    for renderer,tier,scale in [('dx12_1920x1080',2,85),('dx11_1280x720',0,60)]:
        perf=read('Phase5C_'+name+'_benchmark_'+renderer+'_vi_Final')
        assert perf['binary_sha256']==proof['binary_sha256'] and perf['all_poses_at_target']
        assert perf['gpu_before_launch']['busy_percent']==0 and perf['tier']==tier and perf['scale']==scale
        assert len(perf['poses'])==5 and all(p['frames']==300 and p['warmup']==120 and
               p['fps']>=60 and p['p95_ms']<=16.67 for p in perf['poses'])
        runs.append(perf)
        key='Phase5C_'+name+'_effects_'+renderer+'_vi_Final'
        fx=read(key)
        assert fx['binary_sha256']==proof['binary_sha256'] and fx['exit']==0 and len(fx['images'])==35
        assert fx['tier']==tier and fx['scale']==scale
        runs.append(fx)
        effects.append(measurements(reports/(key+'.tsv')))
    assert all(row['passed'] for row in effects)
    assert json.loads(json.dumps(effects))==read('Effects_'+name+'_Final')
    for run in runs:
        assert sha(release/run['binary'])==run['binary_sha256']
        assert all((root/'Reports'/image).is_file() for image in run['images'])
    cells=collect(name,'_Final')
    assert len(cells)==48
    reviewed=verify_reviewed_wraps(name,proof['binary_sha256'],cells,project)
    if wave=='published':
        launches=json.loads((root/'Reports/shipping_smoke.json').read_text('utf-8-sig'))
        timed=[r for r in launches if r['edition']==name]
        assert len(timed)==2 and {(r['tier'],r['api']) for r in timed}=={('Ultra','-dx12'),('Potato','-dx11')}
        assert all(r['responsive'] and r['seconds']>=16 and r['exit']==r['bootstrapExit']==0 and
                   r['binary_sha256']==proof['binary_sha256'] and r['bootstrap_sha256']==launcher for r in timed)
    return dict(cabinet=containers,bench_reagents=0,built_reflections=1,glass_meshes=len(sources),live_meshes_in_ufs=len(live),mode_cards=4,
                layout_cells=len(cells),layout_warnings=sum(len(c['flags']) for c in cells),reviewed_wraps=reviewed,
                matrix_classroom=True,effects_checks=sum(len(row['checks']) for row in effects),
                frames=sum(len(cell['images']) for cell in cells),labels=sum(cell['slate_labels'] for cell in cells))

def combined_manifest():
    # Preserve each archive's manifest. The combined file resolves from Builds/.
    lines=[]
    for name in ('Demo','Full'):
        release=archive_for(name)
        assert release.parent==root/'Builds'
        for line in (release/'SHA256.txt').read_text('utf8').splitlines():
            digest,path=line.split('  ',1)
            lines.append(f'{digest}  {release.name}/{path}\n')
    path=root/'Reports/SHA256.txt'
    path.write_bytes(''.join(lines).encode('utf8'))
    return dict(files=len(lines),sha256=sha(path),relative_to='Builds')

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
    review=verify_wave(name,release,base,proof) if wave else {}
    print(name,'verified',len(files),'files',round(proof['bytes']/1048576,2),'MiB')
    return dict(files=len(files),sha256=sha(manifest),pak_sha256=sha(pak),bytes=proof['bytes'],
                loose_json=0,debug_symbols=0,keys_per_locale=len(localization['en']),status='passed',**review)
if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--source-revision',help='Check Builds/P5F/Reference against the specified Git revision')
    args=cli.parse_args()
    snapshot()
    if args.source_revision:
        reference,source=check_reference(args.source_revision)
        project,core=reference/'UnrealProject',reference/'ChemSimCore'
    result={name:verify(name) for name in ['Demo','Full']}
    if args.source_revision: result['source']=source
    result['profile_hashes_unchanged']=True
    if wave=='published': result['manifest']=combined_manifest()
    save(reports/'Delivery.json',result)
