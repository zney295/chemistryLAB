"""Flag bright hollow rectangles in actual menu captures for human review.

Complement the cmap and Slate tests. A rectangle can be a valid character,
icon or feature of the environment. This is not an OCR or font coverage test.
"""
import json
from pathlib import Path
import re
from PIL import Image

reports=Path(__file__).resolve().parents[2]/"Reports"
phase=reports/"Phase4B"
edge=re.compile(rb"(?<!\xff)\xff{6,32}(?!\xff)")


def rectangles(file):
    with Image.open(file) as image:
        width,height=image.size
        data=image.convert("L").point([0]*143+[255]*113).tobytes()
    for top in edge.finditer(data):
        y,x=divmod(top.start(),width)
        w=top.end()-top.start()
        if x==0 or x+w>=width or y+6>=height:
            continue
        for h in range(3,min(2*w+5,42,height-y)):
            start=top.start()+h*width
            row=data[start:start+w]
            if h>=max(6,w*.75) and not row[1:-1].strip(b"\xff"):
                yield [x,y,w,h+1]
                break
            if (not row[0] or not row[-1] or data[start-1] or data[start+w] or
                    (h>3 and any(row[2:-2]))):
                break


if __name__=="__main__":
    candidates={}
    total=0
    for size in ("1920x1080","1920x1200","2560x1080","1280x720"):
        run=json.loads((phase/f"Matrix_{size}.json").read_text("utf8"))
        assert len(run["images"])==144
        for name in run["images"]:
            boxes=list(rectangles(reports/name))
            if boxes:
                candidates[name]=boxes
            total+=1
        print(size,total,len(candidates),flush=True)
    result=dict(images=total,method="Bright hollow rectangles, threshold 143, width 6 to 32 px",
                coordinates="x y width height",candidates=candidates)
    (phase/"GlyphScreen.json").write_text(json.dumps(result,indent=2),encoding="utf8")
