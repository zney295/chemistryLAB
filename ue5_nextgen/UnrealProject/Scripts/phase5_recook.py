"""Recook a data/material-only change. Keep the prior Demo for comparison."""
import shutil
from phase5_run import *
from phase5_package import Edition
from prepare_demo_data import export
from phase5_verify import verify

def refresh():
    check()
    snapshot()
    e=Edition('Demo')
    prior=e.base/'PreTransmission'
    current=e.archive
    assert not prior.exists() and current.resolve()==root/'Builds/Demo_Win64'
    assert e.base.resolve()==root/'Builds/P5D' and current.is_dir()
    for file in (project/'Source').rglob('*'):
        if file.is_file(): assert sha(file)==sha(e.lab/file.relative_to(project)),file
    assert sha(core/'lib/Win64/ChemSimCore.lib')==sha(e.base/'ChemSimCore/lib/Win64/ChemSimCore.lib')
    assert not (e.lab/'Config/DefaultCrypto.ini').exists()
    verify_before=json.loads((reports/'DemoVerify.json').read_text('utf8'))
    assert verify_before['sha256']==sha(current/'SHA256.txt')
    assert verify_before['binary_sha256']==sha(e.lab/'Binaries/Win64'/f'{game}-Win64-Shipping.exe')
    older=reports/'Demo_PreTransmission'
    older.mkdir(exist_ok=True)
    for file in reports.glob('Demo*.*'):
        if file.is_file(): shutil.copy2(file,older/file.name)
    for f in ('M_LabLiquid_BeerLambert.uasset','M_LabLiquid_Fast.uasset'):
        path=project/'Content/Materials'/f
        target=e.lab/'Content/Materials'/f
        assert sha(path)!=sha(target),f
        shutil.copy2(path,target)
    export(e.data)
    for f in ['contracts.json','reagents.json']:
        assert sha(e.data/f)==verify_before['data'][f]
    current.rename(prior)
    try:
        e.package(resume_cook=True)
        verify('Demo')
    except BaseException:
        if not current.exists(): prior.rename(current)
        raise
if __name__=='__main__': refresh()
