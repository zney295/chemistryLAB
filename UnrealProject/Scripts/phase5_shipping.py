"""Run timed Shipping review passes sequentially, checking the exact binary and profile isolation."""
from phase5_run import reports, save, snapshot, root, sha
from phase5_capture import run
from phase5_fx_checks import measurements
import json,sys,traceback

sizes=[(1920,1080),(1280,720),(1920,1200),(2560,1080)]
def verify_fx(edition,rev=''):
    prefix='Phase5B_' if edition=='Dev' else 'Phase5C_'+edition+'_effects_'
    outputs=[measurements(reports/(prefix+t+'_vi'+rev+'.tsv')) for t in ('dx12_1920x1080','dx11_1280x720')]
    save(reports/('Effects_'+edition+rev+'.json'),outputs)
    for row in outputs: print(row['source'],row['failures'])
    assert all(row['passed'] for row in outputs)

def capture(edition,modes,revision=''):
    verification=json.loads((reports/(edition+'Verify.json')).read_text('utf8'))
    errors=[]
    for mode in modes:
        for w,h in (sizes if mode=='matrix' else sizes[:2]):
            snapshot()
            try:
                entry=run(mode,w,h,edition,revision)
                assert entry['binary_sha256']==verification['binary_sha256']
                if mode=='matrix':
                    flags=[row for row in entry['layout'] if row['warnings']]
                    print('Layout',len(entry['layout']),'flags',len(flags),str(flags[:3]),flush=True)
            except Exception as ex:
                traceback.print_exc()
                errors.append([mode,w,h,str(ex)[:400]])
            snapshot()
        if mode=='effects' and not any(row[0]==mode for row in errors):
            verify_fx(edition,revision)
    if errors:
        save(reports/(edition+'Failures.json'),errors)
        raise SystemExit(1)

if __name__=='__main__':
    edition=sys.argv[1]
    if edition=='Dev': verify_fx(edition,'_R3')
    else:
        modes=[v for v in sys.argv[2:] if v!='--final']
        capture(edition,modes or ['benchmark','effects','matrix'],'_Final' if '--final' in sys.argv else '')
