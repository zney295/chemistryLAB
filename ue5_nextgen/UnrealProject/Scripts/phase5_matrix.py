"""Validate all source frames against the actual Shipping binary and layout trace."""
from collections import Counter
from pathlib import Path
from phase5_run import reports, save, sha, root, archive_for
import json, sys

def read(name):
    return json.loads((reports/(name+'.json')).read_text('utf8'))

def collect(edition,revision=''):
    binary=archive_for(edition)/'Windows/ChemistryLabUE5/Binaries/Win64/ChemistryLabUE5-Win64-Shipping.exe'
    identity=sha(binary)
    proof=read(edition+'Verify')
    assert identity==proof['binary_sha256']
    locales='en vi zh-Hans ja ko de fr es pt-BR ru pl tr'.split()
    cells=[]
    for size in ('1920x1080','1920x1200','2560x1080','1280x720'):
        api='dx11' if size=='1280x720' else 'dx12'
        key='Phase5C_'+edition+'_matrix_'+api+'_'+size+revision
        data=read(key)
        assert data['binary_sha256']==identity and data['exit']==0
        assert data['contracts']==proof['contracts'] and data['reagents']==proof['reagents']
        for lang in locales:
            frames=[p for p in data['images'] if Path(p).parent.name==lang]
            labels=[x for x in data['layout'] if x['lang']==lang]
            assert len(frames)==(19 if edition=='Demo' else 18)
            assert len({Path(p).stem for p in frames})==len(frames)
            assert all((root/'Reports'/p).is_file() for p in frames)
            assert len(labels)==len(frames)-2 and all(x['labels']>0 for x in labels)
            flags={x['page']:x['warnings'] for x in labels if x['warnings']}
            cells.append(dict(edition=edition,lang=lang,size=size,rhi=api,run=key,images=frames,
                              slate_labels=sum(x['labels'] for x in labels),flags=flags))
    print(edition,len(cells),sum(len(x['images']) for x in cells),'frames')
    print('flags',Counter(k for row in cells for k in row['flags']))
    print([(x['lang'],x['size'],x['flags']) for x in cells if x['flags']][:4])
    save(reports/(edition+'Matrix.json'),cells)
    return cells
if __name__=='__main__': collect(*sys.argv[1:])
