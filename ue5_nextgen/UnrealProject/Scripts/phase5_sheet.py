"""Review contact sheets from unaltered Phase 5 GPU captures."""
from pathlib import Path
from PIL import Image,ImageDraw
import sys, math
base=Path(__file__).resolve().parents[2]/'Reports'
def sheet(label,w,cols,names):
    source=base/'VisualReview'/label
    files=[source/(n+'.png') for n in names] if names else sorted(source.glob('*.png'))
    with Image.open(files[0]) as im: h=round(w*im.height/im.width)
    result=Image.new('RGB',(w*cols,(h+18)*math.ceil(len(files)/cols)),(10,15,24))
    draw=ImageDraw.Draw(result)
    for i,f in enumerate(files):
        x,y=(i%cols)*w,(i//cols)*(h+18)
        with Image.open(f) as im:
            result.paste(im.convert('RGB').resize((w,h),Image.Resampling.LANCZOS),(x,y))
        draw.text((x+5,y+h+2),f.stem,fill='#e2c27d')
    result.save(base/'Overnight_Phase5'/(label.replace('/','_')+'.jpg'),quality=91)
if __name__=='__main__': sheet(sys.argv[1],int(sys.argv[2]),int(sys.argv[3]),sys.argv[4:])
