"""Generate game prop textures with Pillow and Windows Segoe UI."""
import json
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

OUT = Path(__file__).resolve().parent / "Exports" / "Labels"
TEAL, BLUE, ORANGE, RED = "#008783", "#135caa", "#f07921", "#c52234"
PURPLE, YELLOW, AMBER = "#64388b", "#ffcf24", "#db8c0c"
INK, PAPER = "#142335", "#fffdf5"
LABELS = [
    ("water","H₂O","Distilled Water",[TEAL],[]),
    ("copper-sulfate","CuSO₄","1.0 M Aqueous",[BLUE],[]),
    ("sodium-hydroxide","NaOH","1.0 M Corrosive Base",[BLUE,ORANGE],["corrosion"]),
    ("ammonia","NH₃","25% Aqueous",[BLUE],["corrosion"]),
    ("hydrochloric-acid","HCl","37% Concentrated",[ORANGE,RED],["corrosion"]),
    ("acetic-acid","CH₃COOH","Glacial Acid",[ORANGE],["corrosion"]),
    ("silver-nitrate","AgNO₃","1.0 M Light Sensitive",[AMBER,YELLOW],["oxidizer","corrosion"]),
    ("nitric-acid","HNO₃","68% Concentrated",[RED,ORANGE],["oxidizer","corrosion"]),
    ("sodium","Na","Solid in Mineral Oil",[RED],["flame","corrosion"]),
    ("potassium","K","Solid in Mineral Oil",[RED],["flame","corrosion"]),
    ("lead-nitrate","Pb(NO₃)₂","Solid Crystals · Toxic",[PURPLE,RED],["toxic"]),
    ("potassium-iodide","KI","Solid Crystals",[TEAL,AMBER],[]),
    ("hydrogen-peroxide","H₂O₂","30% Oxidizer",[YELLOW],["oxidizer"]),
    ("ammonium-nitrate","NH₄NO₃","Solid · Endothermic",[YELLOW,TEAL],["oxidizer"]),
    ("strontium-chloride","SrCl₂","Solid · Flame Test",[TEAL],[]),
    ("barium-chloride","BaCl₂","Solid · Toxic",[PURPLE,RED],["toxic"]),
    ("lithium-chloride","LiCl","Solid · Flame Test",[RED,TEAL],[]),
    ("calcium-chloride","CaCl₂","Solid · Flame Test",[ORANGE,TEAL],[]),
    ("glucose","C₆H₁₂O₆","Solid · Glucose",[TEAL,BLUE],[]),
]
catalog = json.loads((OUT.parents[2]/"ChemSimCore/data/reagents.json").read_text("utf-8"))
legacy = {row[0] for row in LABELS}
for reagent in catalog:
    key = reagent["id"]
    if key in legacy:
        continue
    formula = reagent["formula"].translate(str.maketrans("0123456789","₀₁₂₃₄₅₆₇₈₉"))
    container = reagent["container"]
    state = {"powder":"Solid","amber":"Amber","clear":"Liquid"}[container]
    if "stock_molar" in reagent:
        state = f'{reagent["stock_molar"]:g} M  ·  aq'
    elif reagent["phase"]=="solution":
        state = f'{100*reagent["mass_fraction"]:.4g}%  ·  aq'
    if key in ("glucose","fructose"):
        state = key.capitalize()
    if reagent.get("family")=="natural": state=key.replace("-"," ").title()
    colors = {"powder":[TEAL,BLUE],"amber":[AMBER,YELLOW],"clear":[BLUE,TEAL]}[container]
    LABELS.append((key,formula,state,colors,reagent["ghs"]))
S = 4
PRINT_SIZE = (1024, 1024)


def symbol(draw, cx, kind):
    def pt(x,y):
        return (cx+x)*S,(389+y)*S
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


def render(formula, state, colors, hazards):
    im = Image.new("RGB",(512*S,512*S),PAPER)
    d = ImageDraw.Draw(im)
    for i,color in enumerate(colors):
        step = 480//len(colors)
        d.rectangle(((16+i*step)*S,16*S,(16+(i+1)*step)*S,76*S),color)
    d.rectangle((14*S,14*S,498*S-1,498*S-1),outline=INK,width=3*S)

    def center(text,y,size,font):
        while True:
            face = ImageFont.truetype(font,size*S)
            l,t,r,b = face.getbbox(text)
            if r-l <= 434*S:
                break
            size -= 1
        d.text((256*S-(l+r)//2,y*S-(t+b)//2),text,INK,font=face)

    center(formula,163 if hazards else 213,122,"segoeuib.ttf")
    center(state,265 if hazards else 332,41,"seguisb.ttf")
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
