"""Serialized Phase 5 gates. Execute with Python 3.11+ on the build machine."""
from pathlib import Path
import os, sys, json, time, hashlib, shutil, subprocess as sp
import psutil
from xml.etree import ElementTree
root=Path(__file__).resolve().parents[2]
project=root/'UnrealProject'
scripts=project/'Scripts'
game='ChemistryLabUE5'
uproject=project/(game+'.uproject')
engine=Path.home()/'Epic Games/UE_5.9/Engine'
editor=engine/'Binaries/Win64/UnrealEditor.exe'
core=root/'ChemSimCore'
# Candidates share the cook's isolated P5D/P5F paths and can use all of the
# normal proof tools without touching a previously delivered Windows tree.
wave=os.environ.get('LAB_WAVE_RELEASE','')
if wave not in ('','candidate','published'):
    raise ValueError('LAB_WAVE_RELEASE must be candidate or published when set')
reports=root/('Reports/Waves/Shipping' if wave else 'Reports/Overnight_Phase5')
reports.mkdir(exist_ok=True,parents=True)
def archive_for(edition):
    if edition not in ('Demo','Full','Dev'):
        raise ValueError(edition)
    parent=root/'Builds'
    if wave=='candidate':
        parent=parent/'WaveCandidates'
    target=parent/(edition+'_Win64')
    if target.resolve()!=target:
        raise RuntimeError(f'Redirected release directory: {target}')
    return target
os.environ["PYTHONIOENCODING"]="utf-8"
blender=Path('C:/Program Files/Blender Foundation/Blender 5.2/blender.exe')
def sha(path):
    with path.open('rb') as handle: return hashlib.file_digest(handle,"sha256").hexdigest()
def save(path,obj):
    path.write_text(json.dumps(obj,ensure_ascii=False,indent=2)+'\n',encoding="utf8")
def check():
    cfg=ElementTree.parse(Path(os.environ["APPDATA"])/"Unreal Engine/UnrealBuildTool/BuildConfiguration.xml")
    assert cfg.find(".//{*}MaxParallelActions").text=='4' and cfg.find(".//{*}bAllowUBALocalExecutor").text=='false'
    for proc in psutil.process_iter(['name','cmdline'],ad_value=None):
        name=(proc.info['name'] or '').lower()
        if name.startswith(('unrealeditor','automationtool','unrealbuildtool','chemistrylabue5')) or (name=='dotnet.exe' and any(x.lower().endswith(('automationtool.dll','unrealbuildtool.dll')) for x in proc.info['cmdline'] or [])):
            raise RuntimeError(f'Busy {proc.pid}: {name}')
BENCH_CPU = 'Hidden process, Windows execution-speed throttling disabled, default priority and affinity'

def benchmark_qos(proc):
    """Let the hidden benchmark use the CPU scheduling available to a visible game.

    On hybrid laptops Windows can confine a hidden, silent game to efficiency
    cores. Opt out on this child only. The system power plan stays unchanged.
    """
    import ctypes as ct
    api=ct.WinDLL('kernel32',use_last_error=True)
    api.OpenProcess.restype=ct.c_void_p
    handle=ct.c_void_p(api.OpenProcess(0x0200 | 0x1000,False,proc.pid))  # SET + QUERY_LIMITED_INFORMATION
    if not handle: raise ct.WinError(ct.get_last_error())
    try:
        power_throttling=4  # PROCESS_INFORMATION_CLASS::ProcessPowerThrottling
        # PROCESS_POWER_THROTTLING_STATE v1, control EXECUTION_SPEED only, disable it.
        state=(ct.c_uint32 * 3)(1,1,0)
        args=(handle,power_throttling,ct.byref(state),ct.sizeof(state))
        if not api.SetProcessInformation(*args) or not api.GetProcessInformation(*args):
            raise ct.WinError(ct.get_last_error())
        if not state[1]&1 or state[2]&1:
            raise RuntimeError('Could not disable execution-speed throttling on benchmark child')
    finally:
        api.CloseHandle(handle)

def run(tag,cmd,timeout,cwd=root,guard=True,env=None,benchmark=False,on_start=None):
    if guard: check()
    start=time.monotonic()
    log=reports/(tag+'.log')
    if log.exists(): log.rename(log.with_suffix('.'+str(time.time_ns())+'.log'))
    print(tag,'timeout',timeout,flush=True)
    info=sp.STARTUPINFO()
    info.dwFlags|=sp.STARTF_USESHOWWINDOW
    info.wShowWindow=0
    with log.open('wb') as fp:
        proc=sp.Popen(list(map(str,cmd)),cwd=cwd,stdout=fp,stderr=sp.STDOUT,startupinfo=info,env=env)
        try:
            if benchmark: benchmark_qos(proc)
            if on_start: on_start(proc)
            code=proc.wait(timeout)
        except sp.TimeoutExpired:
            sp.run(['taskkill','/PID',str(proc.pid),'/T','/F'],timeout=30,stdout=fp,stderr=fp)
            code=-1
        except Exception:
            if proc.poll() is None:
                proc.terminate()
                proc.wait(30)
            raise
    with (reports/"Gates.jsonl").open('a',encoding="utf8") as out:
        out.write(json.dumps(dict(tag=tag,timeout=timeout,elapsed=round(time.monotonic()-start,2),exit=code,log=log.name))+'\n')
    text=log.read_text('utf8',errors='replace')
    print(tag,'exit',code,round(time.monotonic()-start,2),flush=True)
    if code: raise RuntimeError(tag+'\n'+text[-2000:])
    return text
def build_core():
    tool=Path('C:/Program Files/Microsoft Visual Studio/18/Community/VC/Auxiliary/Build/vcvars64.bat')
    b=core/'build/msvc_win64'
    cache=(b/'CMakeCache.txt').read_text()
    assert '14.38.' in cache and 'CMAKE_BUILD_TYPE:STRING=Release' in cache and 'MultiThreadedDLL' in cache
    cmd=f'call "{tool}" -vcvars_ver=14.38 && cmake --build build/msvc_win64 -j 4 && dumpbin /directives build/msvc_win64/ChemSimCore.lib'
    driver=project/'Saved/Phase5Core.cmd'
    driver.write_text('@echo off\n'+cmd+'\n',encoding='ascii')
    log=run('CoreBuild',['cmd.exe','/d','/c',driver],900,core)
    assert 'MSVCRT' in log and 'MSVCRTD' not in log
    print(run('CoreTests',[b/'chemsim_tests.exe'],180,core)[-280:])
    run('C99',[b/'chemsim_abi.exe'],90,core)
    shutil.copy2(b/'ChemSimCore.lib',core/'lib/Win64/ChemSimCore.lib')
    for f in ['reagents.json','contracts.json']:
        for d in ['ChemSimData','Content/Data']:
            if sha(core/'data'/f)!=sha(project/d/f): shutil.copy2(core/'data'/f,project/d/f)
def build():
    run('Editor',[engine/'Build/BatchFiles/Build.bat',game+'Editor','Win64','Development','-Project='+str(uproject),'-WaitMutex','-NoUBA'],1800)
def build_map():
    out=run('Map',['powershell.exe','-NoProfile','-ExecutionPolicy','Bypass','-File',scripts/'Run_UE5_ImportAndBuildMap.ps1'],1800)
    assert '"passed"' in out
    shutil.copy2(project/'Saved/ue5_import_report.json',reports/'Map.json')
    print('UE5_PLAYABLE_LAB_PASS')
def smoke():
    path=reports/'SmokeEngine.log'
    run('Smoke',[editor.with_name('UnrealEditor-Cmd.exe'),uproject,'-ExecutePythonScript='+str(scripts/'ue5_smoke_test.py'),'-unattended','-nosplash','-nop4','-abslog='+str(path)],900)
    report=root/'Reports/ue5_smoke_report.json'
    assert json.loads(report.read_text("utf-8-sig"))["status"]=="passed"
    shutil.copy2(report,reports/'Smoke.json')
def portraits():
    keys=[x["id"].replace("-","_") for x in json.loads((core/"data/reagents.json").read_text()) if x.get("family")=="natural"]
    run("Portraits",[blender,"-b","--factory-startup","--python-exit-code","1","--python",root/"ArtPipeline/render_catalog.py","--",*keys,"ticket","permanent"],1500,guard=False)
def glass():
    run('Glassware',[blender,'-b','--factory-startup','--python-exit-code','1','--python',root/'ArtPipeline/build_ue5_lab_glassware_tools.py'],600)
def assets():
    run('Assets',[blender,'-b','--factory-startup','--python-exit-code','1','--python',root/'ArtPipeline/verify_ue5_assets.py'],600)
def static():
    run('Scaffold',[sys.executable,project/'validate_ue5_scaffold.py'],240)
    run('Whitespace',['git','diff','--check','--','.'],120)
def regression(step):
    names={"gameplay":"Gameplay","settings":"Settings","phase3":"ShopProfile","phase4a":"Campaign"}
    return run(names[step],[sys.executable,scripts/("ue5_check_"+step+".py"),"--phase5"],2200)
def protected_profiles():
    candidates=[project/"Saved",Path(os.environ["LOCALAPPDATA"])/game/"Saved", root/"Builds/Windows-x64/Windows"/game/"Saved"]
    return {str(base/sub):sha(base/sub) if (base/sub).exists() else None for base in candidates for sub in ("LabUserProfile.json","Demo/LabUserProfile.json")}
def snapshot():
    file=reports/"ProtectedProfiles.json"
    if not file.is_file(): save(file,protected_profiles())
    else: assert protected_profiles()==json.loads(file.read_text("utf8")), "profile changed"
def suite():
    failures=[]
    for step in ("phase3","settings","gameplay","phase4a"):
        try:
            snapshot()
            regression(step)
            snapshot()
        except (AssertionError,RuntimeError) as error:
            failures.append(step)
            print(str(error)[-440:],flush=True)
    if failures: raise SystemExit("Regression failures: "+str(failures))

if __name__=='__main__':
    for step in sys.argv[1:]:
        if step in ("gameplay","phase3","phase4a","settings"):
            regression(step)
            continue
        dict(glass=glass,suite=suite,snapshot=snapshot,portraits=portraits,core=build_core,editor=build,map=build_map,smoke=smoke,assets=assets,static=static)[step]()
