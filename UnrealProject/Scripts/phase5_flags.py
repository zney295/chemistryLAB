"""Show flagged Slate allocations in context, retaining a link to each original frame."""
from phase5_run import reports,root,save
from PIL import Image,ImageDraw
import sys,json,math
from pathlib import Path
def flagged(edition):
    entries=[]
    cells=json.loads((reports/(edition+'Matrix.json')).read_text('utf8'))
    for run in sorted({cell['run'] for cell in cells}):
        row=json.loads((reports/(run+'.json')).read_text('utf8'))
        for m in row['layout']:
            if not m['warnings']: continue
            path=next(p for p in row['images'] if Path(p).stem==m['page'] and Path(p).parent.name==m['lang'])
            entries.append(dict(source=path,**m))
    save(reports/(edition+'Flags.json'),entries)
    for start in range(0,len(entries),8):
        rows=entries[start:start+8]
        grid=Image.new('RGB',(1100,math.ceil(len(rows)/2)*345),'#080c12')
        draw=ImageDraw.Draw(grid)
        for i,e in enumerate(rows):
            x,y=i%2*550,i//2*345
            with Image.open(root/'Reports'/e['source']) as im:
                w,h=im.size
                box={'ModeSelect_4Cards':(.07,.45,.93,.85),'Shop_Detail':(.60,.22,.91,.88),'Career':(.45,.18,.91,.92),
                     'Settings_Access':(.36,.16,.9,.8),'Endless':(.23,.2,.9,.83)}.get(e['page'],(0,0,1,1))
                crop=im.crop(tuple(round(t*s) for t,s in zip(box,(w,h,w,h))))
                crop.thumbnail((548,320),Image.Resampling.LANCZOS)
                grid.paste(crop,(x,y))
                draw.text((x+2,y+322),f"{start+i+1}   {e['lang']}   {w}x{h}    {e['page']}",fill='#e2c27d')
        grid.save(reports/f'{edition}Flags{start//8+1}.jpg',quality=95)
    print(len(entries),'flags')
if __name__=='__main__': flagged(sys.argv[1])
