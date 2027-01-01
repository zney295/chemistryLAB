"""Check build-key hygiene without copying any credential into a report or terminal."""
import base64
import json
from pathlib import Path
import subprocess
from phase5_run import root, reports, save

def inspect():
    patterns=set()
    private=[]
    for variant in ('P5D','P5F'):
        base=root/'Builds'/variant
        metadata=base/'Lab/Saved/Cooked/Windows/ChemistryLabUE5/Metadata/Crypto.json'
        ini=base/'Lab/Config/DefaultCrypto.ini'
        blob=base/'Shipping.dpapi'
        assert blob.is_file() and not ini.exists()
        private.extend([metadata,ini,blob])
        entry=json.loads(metadata.read_text('utf-8-sig'))['EncryptionKey']
        text=entry['Key']
        key=base64.b64decode(text,validate=True)
        assert len(key)==32 and text.encode() not in patterns
        for raw in (text,key.hex(),key.hex().upper()):
            patterns.update([raw.encode(),raw.encode('utf-16-le')])
    names=[x.relative_to(root).as_posix() for x in private]
    ignored=subprocess.check_output(['git','check-ignore','--',*names],cwd=root,timeout=20).decode().splitlines()
    assert set(ignored)==set(names)
    tracked=subprocess.check_output(['git','ls-files','--cached','--','Builds'],cwd=root,timeout=20)
    assert not tracked
    files=subprocess.check_output(['git','ls-files','-z','--cached','--others','--exclude-standard','--','.'],cwd=root,timeout=45)
    candidates={root/Path(s.decode()) for s in files.split(b'\0') if s}
    candidates.update(reports.rglob('*'))
    for edition in ('Demo','Full'):
        candidates.update((root/'Builds'/(edition+'_Win64')).rglob('*'))
    count=0
    for file in candidates:
        if not file.is_file() or file.suffix.lower() not in {
            '.json','.jsonl','.txt','.tsv','.xml','.inl','.cpp','.c','.h','.hpp','.cs','.html','.js','.py',
            '.md','.log','.ini','.config','.cfg','.ps1','.cmd','.csv','.yaml','.yml','.uproject','.toml'
        }: continue
        payload=file.read_bytes()
        if any(p in payload for p in patterns):
            raise RuntimeError('Build key found in '+str(file.relative_to(root)))
        count+=1
    assert count>100
    result=dict(status='passed',editions=2,key_bits=256,distinct=True,excluded_paths=len(ignored),
                temporary_ini_remaining=0,tracked_build_files=0,text_files_checked=count,
                scope='Git-visible project text, overnight reports and shipping text files. Excludes compiled binaries and private UAT build trees.')
    save(reports/'PrivateCheck.json',result)
    print('Checked',count,'text files. No edition key found in the checked text.')

if __name__=='__main__': inspect()
