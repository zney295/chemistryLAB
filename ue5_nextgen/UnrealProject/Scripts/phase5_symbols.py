"""Keep the original UAT symbols in the private build directory for crash analysis."""
import sys, json
from phase5_package import Edition
from phase5_run import sha,save,reports,game,root,check,snapshot

def separate(name):
    check()
    snapshot()
    e=Edition(name)
    folder=e.archive/'Windows'
    manifest=e.archive/'SHA256.txt'
    proof=reports/(name+'Verify.json')
    result=json.loads(proof.read_text('utf8'))
    assert result['sha256']==sha(manifest)
    assert folder.resolve()==root/'Builds'/(name+'_Win64')/'Windows'
    assert e.base.resolve()==root/'Builds'/('P5D' if e.demo else 'P5F')
    before={line.split('  ',1)[1]:line.split('  ',1)[0] for line in manifest.read_text('utf8').splitlines()}
    items=[folder/game/'Binaries/Win64'/(game+'-Win64-Shipping.pdb'),folder/'Manifest_DebugFiles_Win64.txt']
    private=e.base/('Symbols-'+result['binary_sha256'][:12])
    assert not private.exists()
    for f in items:
        assert folder in f.resolve().parents and before[f.relative_to(e.archive).as_posix()]==sha(f)
    private.mkdir()
    for f in items:
        f.rename(private/f.name)
        before.pop(f.relative_to(e.archive).as_posix())
    actual={f.relative_to(e.archive).as_posix():sha(f) for f in sorted(folder.rglob('*')) if f.is_file()}
    assert before==actual and not list(folder.rglob('*.pdb')) and not list(folder.rglob('*.json'))
    manifest.rename(private/'BeforeSymbols.txt')
    manifest.write_text(''.join(h+'  '+p+'\n' for p,h in actual.items()),encoding='utf8')
    result.update(bytes=sum((e.archive/p).stat().st_size for p in actual),files=len(actual),sha256=sha(manifest),private_pdb=True)
    save(proof,result)
    print(name,result['files'],result['bytes'],result['sha256'])
if __name__=='__main__':
    for edition in sys.argv[1:]: separate(edition)
