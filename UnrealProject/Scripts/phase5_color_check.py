"""Apply changed transmission graphs and check both render paths before a new cook."""
from phase5_run import run, editor, uproject, scripts, reports, snapshot, build, static, smoke, sys
from phase5_capture import run as frames
import phase5_audit as audit
if __name__=='__main__':
    snapshot()
    audit.check_fonts()
    static()
    build()
    log=reports/'TransmissionEngine.log'
    run('Transmission',[editor.with_name('UnrealEditor-Cmd.exe'),uproject,
        '-ExecutePythonScript='+str(scripts/'phase5_transmission.py'),'-abslog='+str(log),
        '-unattended','-nosplash','-nop4'],600)
    assert 'PHASE5_TRANSMISSION_OK' in log.read_text('utf8',errors='replace')
    smoke()
    for w,h in ((1920,1080),(1280,720)): frames('shell',w,h,'Dev','_Transmission')
    snapshot()
