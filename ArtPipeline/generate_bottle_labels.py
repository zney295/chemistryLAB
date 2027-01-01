"""Generate game prop textures with Pillow and Windows Segoe UI."""
import json
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

OUT = Path(__file__).resolve().parent / "Exports" / "Labels"
TEAL, BLUE, ORANGE, RED = "#008783", "#135caa", "#f07921", "#c52234"
PURPLE, YELLOW, AMBER = "#64388b", "#ffcf24", "#db8c0c"
INK, PAPER = "#071929", "#fffdf5"
ACCENTS = {
    "water":[TEAL], "copper-sulfate":[BLUE], "sodium-hydroxide":[BLUE,ORANGE],
    "ammonia":[BLUE], "hydrochloric-acid":[ORANGE,RED], "acetic-acid":[ORANGE],
    "silver-nitrate":[AMBER,YELLOW], "nitric-acid":[RED,ORANGE], "sodium":[RED], "potassium":[RED],
    "lead-nitrate":[PURPLE,RED], "potassium-iodide":[TEAL,AMBER], "hydrogen-peroxide":[YELLOW],
    "ammonium-nitrate":[YELLOW,TEAL], "strontium-chloride":[TEAL], "barium-chloride":[PURPLE,RED],
    "lithium-chloride":[RED,TEAL], "calcium-chloride":[ORANGE,TEAL], "glucose":[TEAL,BLUE],
}
DEFAULTS = {"powder":[TEAL,BLUE],"amber":[AMBER,YELLOW],"clear":[BLUE,TEAL],"alkali":[RED]}
SUBSCRIPTS = str.maketrans("0123456789","₀₁₂₃₄₅₆₇₈₉")


def notation(row):
    # Stock molarity describes the supplied solution even when the pure solute is a solid.
    if "stock_molar" in row:
        m = row["stock_molar"]
        return (f"{m:.1f}" if float(m).is_integer() else f"{m:g}")+" M (aq)"
    if row["phase"]=="solution":
        return f'{100*row["mass_fraction"]:.4g}% (aq)'
    if row["phase"]=="liquid":
        return "(l)"
    # Distinguish structural isomers with the same condensed formula.
    return {"glucose":"Glc (s)", "fructose":"Fru (s)"}.get(row["id"],"(s)")


catalog = json.loads((OUT.parents[2]/"ChemSimCore/data/reagents.json").read_text("utf-8"))
LABELS = []
for reagent in catalog:
    key = reagent["id"]
    formula = reagent["formula"].translate(SUBSCRIPTS)
    container = reagent["container"]
    colors = ACCENTS.get(key,DEFAULTS[container])
    LABELS.append((key,formula,notation(reagent),colors,reagent["ghs"],container=="powder"))
S = 4
PRINT_SIZE = (1024, 1024)


def symbol(draw, cx, kind):
    def pt(x,y):
        return (cx+x)*S,(404+y)*S
    def poly(points,color="black"):
        draw.polygon([pt(x,y) for x,y in points],color)
    def oval(x,y,w,h,color="black"):
        draw.ellipse([pt(x-w,y-h),pt(x+w,y+h)],color)
    for r,c in [(85,"#e11626"),(73,"white")]:
        poly([(0,-r),(r,0),(0,r),(-r,0)],c)
    if kind=="toxic":
        for sign in (1,-1):
            draw.line([pt(-32,23-sign*14),pt(32,23+sign*14)],"black",8*S)
            for side in (1,-1):
                for offset in (-4,4):
                    oval(side*32,23+sign*side*14+offset,5,5)
        oval(0,-17,27,24)
        poly([(-16,-6),(16,-6),(12,12),(-12,12)])
        for x in (-11,11):
            oval(x,-13,7,8,"white")
        poly([(0,-9),(-4,0),(4,0)],"white")
        for x in (-6,0,6):
            draw.line([pt(x,6),pt(x,13)],"white",2*S)
    elif kind=="corrosion":
        for side in (-1,1):
            def tube(points,color="black"):
                poly([(x*side,y) for x,y in points],color)
            tube([(9,-40),(39,-21),(33,-11),(3,-30)])
            tube([(8,-38),(37,-20),(35,-17),(6,-35)],"white")
            oval(7*side,-35,5,6)
            tube([(37,-17),(34,-6),(31,-15)])
            oval(34*side,0,3,4)
            oval(32*side,9,2,3)
        poly([(-47,16),(-36,16),(-33,21),(-29,16),(-6,16),(-6,27),(-44,27)])
        poly([(2,20),(15,14),(26,15),(32,20),(38,15),(48,15),(40,28),(26,31),
              (16,25),(5,26)])
        poly([(16,17),(7,10),(9,7),(24,14)])
    else:
        oxidizer = kind=="oxidizer"
        def flame(points,color="black"):
            poly([(x*.84,y*.65-18) if oxidizer else (x,y) for x,y in points],color)
        flame([(-17,29),(-28,17),(-30,4),(-23,-17),(-20,-4),(-14,-11),(-10,-24),
               (-12,-44),(1,-34),(9,-20),(10,-8),(18,-16),(19,-26),(29,-4),
               (30,11),(24,23),(14,29)])
        flame([(-10,30),(-15,19),(-12,9),(-6,15),(1,4),(2,-6),(12,10),
               (15,21),(9,30)],"white")
        if oxidizer:
            oval(0,16,19,19)
            oval(0,16,12,12,"white")
        poly([(-30,33),(30,33),(30,38),(-30,38)])


def render(formula, state, colors, hazards, powder):
    im = Image.new("RGB",(512*S,512*S),PAPER)
    d = ImageDraw.Draw(im)
    for i,color in enumerate(colors):
        step = 480//len(colors)
        d.rectangle(((16+i*step)*S,16*S,(16+(i+1)*step)*S,76*S),color)
    if powder:
        d.rectangle((16*S,76*S,496*S,(247 if hazards else 315)*S),INK)
    d.rectangle((14*S,14*S,498*S-1,498*S-1),outline=INK,width=(8 if powder else 5)*S)

    def center(text,y,size,font,ink=INK):
        while True:
            face = ImageFont.truetype(font,size*S)
            l,t,r,b = face.getbbox(text)
            if r-l <= 434*S:
                break
            size -= 1
        d.text((256*S-(l+r)//2,y*S-(t+b)//2),text,ink,font=face)

    center(formula,161 if hazards else 197,139 if hazards else 162,"segoeuib.ttf",PAPER if powder else INK)
    center(state,281 if hazards else 390,56 if hazards else 70,"segoeuib.ttf")
    for i,hazard in enumerate(hazards):
        symbol(d,256+190*i-95*(len(hazards)-1),hazard)
    return im.resize(PRINT_SIZE,Image.Resampling.LANCZOS)


if __name__ == "__main__":
    font = ImageFont.truetype("segoeuib.ttf",100)
    masks = {bytes(font.getmask(c)) for c in "₂₃₄" + chr(0x378)}
    assert len(masks)==4
    OUT.mkdir(parents=True,exist_ok=True)
    contrasts = []
    for key,*args in LABELS:
        path = OUT / f"T_Label_{key}.png"
        render(*args).save(path)
        with Image.open(path) as im:
            assert im.format=="PNG" and im.size==PRINT_SIZE
            im.verify()
        with Image.open(path) as im:
            lo,hi = im.convert("L").getextrema()
            contrasts.append(hi-lo)
    assert len(contrasts)==len(LABELS)==len(catalog) and min(contrasts)>200
    print(font.path,len(contrasts),min(contrasts),max(contrasts))
