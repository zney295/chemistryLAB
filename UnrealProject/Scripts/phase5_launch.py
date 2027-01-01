"""Check both PE bootstraps with a timed, isolated launch of the real child game."""
from phase5_capture import run
from phase5_run import snapshot,save,reports
import sys

for edition in sys.argv[1:]:
    checks=[]
    for width,height in [(1920,1080),(1280,720)]:
        snapshot()
        entry=run('shell',width,height,edition,'_Launcher',bootstrap=True)
        assert entry['exit']==0 and entry['contracts']==(12 if edition=='Demo' else 30)
        checks.append(entry)
        snapshot()
    save(reports/(edition+'Launchers.json'),checks)
