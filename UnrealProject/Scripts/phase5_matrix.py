"""Validate all source frames against the actual Shipping binary and layout trace."""
from collections import Counter
from pathlib import Path
from PIL import Image
from phase5_run import reports, save, sha, root, project, archive_for, wave
import json, sys

def read(name):
    return json.loads((reports/(name+'.json')).read_text('utf8'))

def verify_special_paragraph(image,notes,authoring):
    """Measure both lines against the full-width button in the same Slate column."""
    strings=json.loads((authoring/'Content/Data/localization.json').read_text('utf-8-sig'))
    assert ' '.join(notes['lines'])==strings['vi']['SpecialInfo']
    with Image.open(image) as shot:
        assert shot.size==(1920,1200)
        px=shot.load()
        columns=range(947,1536)  # Includes both gutters of the light panel.
        button=[x for x in columns if px[x,590][0]<80 and px[x,590][2]>140]
        left,right=min(button),max(button)
        assert [left,right]==notes['column_x_px']
        lines=[]
        for band in (range(452,487),range(487,520)):
            xs,ys=zip(*((x,y) for y in band for x in columns if px[x,y][0]<245))
            assert left<=min(xs) and max(xs)<right
            lines.append([min(xs),min(ys),max(xs),max(ys)])
        assert lines==notes['text_bounds_px'] and lines[0][3]+1<lines[1][1]
        assert right-max(row[2] for row in lines)==notes['right_margin_px']>0

def verify_reviewed_wraps(edition,identity,cells,authoring=project):
    """Keep the raw Slate flags. A changed warning, frame or build needs fresh inspection."""
    flagged=[]
    for cell in cells:
        for page,warnings in cell['flags'].items():
            assert (cell['lang'],cell['size'],page)==('vi','1920x1200','SpecialLab'),cell
            frame,=[f for f in cell['images'] if Path(f).stem==page]
            flagged.append(dict(image=frame,sha256=sha(root/'Reports'/frame),warnings=warnings))
    if not flagged: return 0
    # As in the Phase 4B visual review, check the actual line breaks. The
    # review is authored after inspecting the PNGs, never by the capture job.
    notes=read('LayoutReview')
    review=notes[edition]
    assert review['binary_sha256']==identity and flagged==review['reviewed_wraps'],flagged
    for row in flagged:
        verify_special_paragraph(root/'Reports'/row['image'],notes,authoring)
    print(edition,len(flagged),'Slate warnings matched individually reviewed frames')
    return len(flagged)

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
        if wave:
            assert data['classroom'] and data['health']==100
            assert data['curves']==sorted([lang,p,n] for lang in locales for p,n in [(10,371),(11,401)])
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
