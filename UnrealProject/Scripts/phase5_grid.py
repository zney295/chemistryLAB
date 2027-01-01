"""Representative GPU grids. The original PNGs remain the inspection source."""
import sys
from PIL import Image,ImageDraw
from phase5_run import reports
def grid(edition,size,page,languages,width=420,columns=2):
    api='dx11' if size=='1280x720' else 'dx12'
    prefix=f'Phase5C_{edition}_matrix_{api}_{size}'
    rev='_Final' if (reports/(prefix+'_Final.json')).is_file() else ''
    source=reports.parent/'VisualReview'/(prefix+rev)
    w,h=map(int,size.split('x'))
    height=round(width*h/w)
    out=Image.new('RGB',(columns*width,((len(languages)+columns-1)//columns)*(height+18)),(8,12,18))
    draw=ImageDraw.Draw(out)
    for i,lang in enumerate(languages):
        x,y=i%columns*width,i//columns*(height+18)
        with Image.open(source/lang/(page+'.png')) as im:
            out.paste(im.convert('RGB').resize((width,height),Image.Resampling.LANCZOS),(x,y))
        draw.text((x+4,y+height+1),lang+'   /   '+page,fill='#e2c27d')
    out.save(reports/f'{edition}_{size}_{page}{rev}.jpg',quality=93)
if __name__=='__main__':
    grid(*sys.argv[1:4],sys.argv[4:] or ['vi','de','ru','tr','ja','zh-Hans'])
