"""Build one isolated Phase 5 edition at a time. No live data or previous archives are modified."""
import argparse, os, shutil, subprocess as sp, sys, time, json
from phase5_run import root, core, project, editor, engine, scripts, game, reports, save, sha, run, check, snapshot
from prepare_demo_data import export, PUBLIC
from phase5_run import archive_for

# Content/Data is excluded from the bulk copy to keep Full catalogs out of Demo.
# LabFont selects these faces only if both fonts and their license ship together.
SHARED_DATA=('Lucide-LICENSE.txt','BeVietnamPro-OFL.txt','BeVietnamPro-Regular.ttf','BeVietnamPro-Bold.ttf')

class Edition:
    def __init__(self,name):
        assert name in ('Demo','Full')
        self.name=name
        self.demo=name=='Demo'
        self.base=root/'Builds'/('P5D' if self.demo else 'P5F')
        self.lab=self.base/'Lab'
        self.up=self.lab/(game+'.uproject')
        self.archive=archive_for(name)
        self.ini=self.lab/'Config/DefaultCrypto.ini'
        self.data=self.lab/'Content/Data'
        self.env=dict(os.environ,LAB_DEMO_BUILD=str(int(self.demo)))
        self.metadata=self.lab/'Saved/Cooked/Windows'/game/'Metadata/Crypto.json'

    def prepare(self):
        check()
        snapshot()
        self.base.mkdir(exist_ok=True)
        assert self.base.resolve()==self.base and self.lab.resolve()==self.lab
        sp.run(['git','check-ignore','-q',self.ini],cwd=root,check=True,timeout=10)
        account=sp.check_output(['whoami'],text=True,timeout=10).strip()
        sp.run(['icacls',self.base,'/inheritance:r','/grant:r',account+':(OI)(CI)F','*S-1-5-18:(OI)(CI)F'],check=True,timeout=20)
        assert not self.ini.exists()
        for d in ['include','lib/Win64']:
            shutil.copytree(core/d,self.base/'ChemSimCore'/d,dirs_exist_ok=True)
        for d in ['Source','Config','Shaders','Content']:
            ignore=shutil.ignore_patterns('Developers','Collections','Data') if d=='Content' else shutil.ignore_patterns('DefaultCrypto.ini')
            shutil.copytree(project/d,self.lab/d,dirs_exist_ok=True,ignore=ignore)
        shutil.copy2(project/self.up.name,self.up)
        self.data.mkdir(exist_ok=True)
        for name in SHARED_DATA:
            shutil.copy2(project/'Content/Data'/name,self.data)
        if self.demo: export(self.data)
        else:
            for f in (project/'Content/Data').glob('*.json'):
                if f.name!='localization.json': assert sha(f)==sha(core/'data'/f.name)==sha(project/'ChemSimData'/f.name)
                shutil.copy2(f,self.data)
        for p in self.data.glob('*.json'):
            if p.name!='localization.json':
                (self.lab/'ChemSimData').mkdir(exist_ok=True)
                shutil.copy2(p,self.lab/'ChemSimData')
        out=self.lab/'Binaries/Win64'
        out.mkdir(exist_ok=True,parents=True)
        for f in (project/'Binaries/Win64').glob('UnrealEditor*'):
            if f.is_file() and f.suffix!='.pdb': shutil.copy2(f,out)
        if self.demo:
            log=reports/'DemoLevel.log'
            run('DemoMap',[editor.with_name('UnrealEditor-Cmd.exe'),self.up,
                '-ExecutePythonScript='+str(scripts/'phase5_demo_map.py'),'-abslog='+str(log),
                '-unattended','-nosplash','-nop4','-nullrhi'],600,env=self.env)
            assert 'DEMO_MAP_OK' in log.read_text('utf8',errors='replace')
            # Discard only the unreferenced private assets in the disposable copy.
            for row in json.loads((core/'data/reagents.json').read_text('utf8')):
                k=row['id']
                if k in PUBLIC: continue
                for folder,stem in [('Art/Labels','T_Label_'+k),('Materials/Labels','M_Label_'+k),('Art/Catalog','Product_'+k.replace('-','_'))]:
                    f=self.lab/'Content'/folder/(stem+'.uasset')
                    assert self.lab.resolve() in f.resolve().parents
                    f.unlink(missing_ok=True)
        print(self.name,'prepared',flush=True)

    def package(self,resume_cook=False):
        check()
        snapshot()
        free=shutil.disk_usage(root).free/2**30
        assert free>25 and not self.archive.exists() and not self.ini.exists()
        print(self.name,'GiB free',round(free,2),flush=True)
        receipt=project/'Binaries/Win64'/(game+'Editor.target')
        shutil.copy2(receipt,self.lab/'Binaries/Win64'/receipt.name)
        if resume_cook:
            assert (self.lab/'Binaries/Win64'/(game+'-Win64-Shipping.target')).exists()
            assert (self.base/'Shipping.dpapi').exists()
        candidate=self.base/('Archive'+str(time.time_ns()))
        try:
            run(self.name+'Key',['powershell.exe','-NoProfile','-ExecutionPolicy','Bypass','-File',scripts/'phase5_key.ps1',self.base.name],45)
            run(self.name+'UAT',[engine/'Build/BatchFiles/RunUAT.bat','BuildCookRun','-project='+str(self.up),
                '-noP4','-ubtargs=-NoUBA','-platform=Win64','-clientconfig=Shipping','-nocompileeditor',
                '-cook','-allmaps','-skipbuild' if resume_cook else '-build','-stage','-pak','-iostore','-compressed','-archive',
                '-archivedirectory='+str(candidate),'-unattended','-utf8output'],5400,env=self.env)
        finally:
            self.ini.unlink(missing_ok=True)
        package=candidate/'Windows' if (candidate/'Windows').is_dir() else candidate
        assert (package/(game+'.exe')).exists()
        run(self.name+'Bootstrap',[sys.executable,scripts/'repair_win64_bootstrap.py',package],90)
        for name,args in [('Ultra_DX12','-dx12 -LabUltra'),('Potato_DX11','-dx11 -LabPotato -ResX=1280 -ResY=720')]:
            (package/('Play_'+name+'.cmd')).write_text('@echo off\nstart "" "%~dp0'+game+'.exe" '+args+'\n',encoding='ascii')
        self.archive.mkdir(parents=True)
        package.rename(self.archive/'Windows')
        save(reports/(self.name+'Cook.json'),dict(free_gib=free,variant=self.env['LAB_DEMO_BUILD'],source=sha(self.up)))
        snapshot()

if __name__=='__main__':
    cli=argparse.ArgumentParser()
    cli.add_argument('edition',choices=['Demo','Full'])
    cli.add_argument('steps',nargs='+',choices=['prepare','package','resume_cook'])
    args=cli.parse_args()
    e=Edition(args.edition)
    for step in args.steps:
        if step=='resume_cook': e.package(resume_cook=True)
        else: getattr(e,step)()
