"""Generate two vector-style scientific plates at print texture resolution."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
from math import cos, sin, pi
out=Path(__file__).parent/'Exports'
def font(n):
    return ImageFont.truetype('C:/Windows/Fonts/arialbd.ttf', n)
for index in range(2):
    ink, accent, paper = ('#123b49','#ce5b37','#f4f0df') if not index else ('#e9f6ef','#f3bc62','#0c3446')
    picture=Image.new('RGB',(1024,1024),paper)
    p=ImageDraw.Draw(picture)
    if index:
        p.text((55,46),'pH',ink,font(154))
    else:
        p.text((55,46),'H',ink,font(154))
        p.text((170,151),'2',ink,font(86))
        p.text((221,46),'O',ink,font(154))
    p.text((960,86),'0'+str(index+1),accent,font(70),anchor='ra')
    p.line((60,250,965,250),ink,5)
    if index:
        for i,c in enumerate('b53948 d84232 ec6528 f69434 ffc450 e7d958 a7cb67 55b381 3bb4a4 40a5bc 498bce 5872bd 7261b1 854cad a04998'.split()):
            x=62+i*60
            p.rounded_rectangle((x,380,x+52,734),20,'#'+c)
            p.text((x+26,766),str(i),ink,font(29),anchor='ma')
        p.text((62,919),'H',accent,font(58),anchor='ls')
        p.text((106,891),'+',accent,font(36),anchor='ls')
        p.text((935,919),'OH',accent,font(58),anchor='rs')
        p.text((960,891),'-',accent,font(40),anchor='rs')
    else:
        for sign in (-1,1):
            p.line((512,490,512+sign*298,721),ink,35)
        p.arc((317,295,707,685),38,142,ink,4)
        p.text((512,720),'104.5°',ink,font(39),anchor='mm')
        for x,y,r,c,t in [(512,490,144,accent,'O'),(214,721,90,ink,'H'),(810,721,90,ink,'H')]:
            p.ellipse((x-r,y-r,x+r,y+r),c)
            p.text((x,y),t,paper,font(r),anchor='mm')
        p.text((960,920),'18.015 g/mol',ink,font(48),anchor='rs')
    picture.save(out/('Plate'+str(index)+'.png'))
