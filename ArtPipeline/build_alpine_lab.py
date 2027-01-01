"""Furniture modules and layered alpine vegetation. Coordinates in metres."""
import random
import sys
from pathlib import Path
from math import sin, cos, tau
sys.path.insert(0, str(Path(__file__).resolve().parent))
from lab_common import C, O, active, mat, mesh, reset, save, unwrap
reset()
rng = random.Random(137)
white, steel, rubber, teal, wood, green, fern, moss = [
    mat(name, colour) for name, colour in (
        ('Ceramic', (.8,.83,.82)), ('Steel',(.4,.45,.5)), ('Graphite',(.03,.05,.07)),
        ('Teal',(.02,.4,.42)), ('Bark',(.2,.11,.07)), ('Pine',(.02,.18,.12)),
        ('Fern',(.11,.38,.22)), ('Moss',(.33,.52,.12)))]

def part(pos,size,material,r=.003):
    O.mesh.primitive_cube_add(size=1, location=pos)
    o=C.object
    o.dimensions=size
    O.object.transform_apply(location=False,rotation=False,scale=True)
    m=o.modifiers.new('Round','BEVEL')
    m.width=min(r,min(size)*.40)
    m.segments=3
    O.object.modifier_apply(modifier=m.name)
    o.data.materials.append(material)
    return o

def group(name,pieces):
    active(pieces[0])
    for p in pieces:
        p.select_set(True)
    if len(pieces)>1:
        O.object.join()
    O.object.transform_apply(location=True,rotation=True,scale=True)
    C.object.name=C.object.data.name='SM_'+name
    unwrap(C.object)

group('Pullout',[
    part((0,0,.13),(.024,.575,.26),white,.008),
    part((-.24,0,.01),(.46,.54,.02),steel),
    part((-.46,0,.08),(.02,.54,.16),white),
    *[part((-.24,y,.08),(.44,.014,.16),white) for y in (-.264,.264)],
    *[part((.033,y,.19),(.046,.019,.02),steel) for y in (-.107,.107)],
    part((.055,0,.19),(.02,.235,.022),steel,.006),
    part((.013,-.201,.187),(.005,.082,.034),teal)])
group('Casework',[
    part((-.27,0,.045),(.46,.58,.09),rubber),
    part((-.505,0,.485),(.025,.58,.79),white),
    *[part((-.26,y,.49),(.485,.02,.82),white) for y in (-.291,.291)],
    *[part((-.26,0,z),(.49,.59,.012),rubber) for z in (.085,.354,.624,.894)],
    part((-.25,0,.925),(.60,.605,.05),rubber,.008)])
group('InsetKey', [part((0,0,0),(.035,.32,.16),rubber,.01),
                    part((.018,0,0),(.005,.29,.13),teal)])
# Rounded twin modules share a flush, uninterrupted support plane. The black
# feet sit exactly at the world worktop. Raised fittings stay outside each slot.
def reagent_riser(name, length, top):
    pieces = [
        part((0,0,top-.006),(.172,length,.012),rubber,.0035),
        part((0,0,top-.015),(.169,length-.002,.006),steel,.002),
        part((-.085,0,top-.011),(.003,length-.035,.0035),teal,.001),
        part((.083,0,top+.008),(.004,length-.008,.018),steel,.001),
    ]
    for y in (-length/2+.016, length/2-.016):
        pieces += [part((0,y,.004),(.156,.022,.008),rubber,.002),
                   part((0,y,top/2-.005),(.148,.012,top-.026),steel,.003)]
    if top>.08:
        pieces.append(part((.064,0,top-.039),(.018,length-.04,.042),steel,.002))
    group(name,pieces)

reagent_riser("ReagentRiser",1.385,.14)
reagent_riser("SaltTray",.408,.05)

# Cluster geometry is batched, keeping draw calls independent of tree count.
def grove(name,count,grass=False):
    v,f,idx=[],[],[]
    def whorl(x,y,z,h,r,shade,sides,phase=0.,needles=False):
        # Alternate branch tips with deep notches around a slightly leaning trunk.
        start=len(v)
        for i in range(sides):
            angle=i*tau/sides+phase
            if needles:
                q=r*(rng.uniform(.74,1.16) if i%2 else rng.uniform(.22,.63))
                rise=rng.uniform(-.11,.18)*r + (.28*r if i%2==0 else 0)
            else:
                q,rise=r,0
            v.append((x+q*cos(angle),y+q*sin(angle),z+rise))
        v.append((x+r*rng.uniform(-.10,.10),y+r*.03,z+h))
        for i in range(sides):
            f.append((start+i,start+(i+1)%sides,start+sides))
            idx.append(shade if not needles or rng.random()<.77 else 2)
        # The two-sided foliage is open underneath, keeping the silhouette fine.
        if not needles:
            f.append(tuple(reversed(range(start,start+sides))))
            idx.append(shade)
    for _ in range(count):
        x,y=rng.uniform(-4,4),rng.uniform(-7,7)
        if grass:
            # Thin bowed blades in irregular clumps. The base is below ground.
            height=rng.uniform(.07,.34)*(.8+.27*sin(x*3+y*2))
            for i in range(4):
                a=i*1.51+rng.uniform(-.35,.35)
                h=height*rng.uniform(.5,1.1)
                w=rng.uniform(.006,.019)
                dx,dy=cos(a),sin(a)
                lean=h*rng.uniform(.12,.68)
                start=len(v)
                for t in (0.,.58):
                    for flip in (-1,1):
                        jitter=flip*w*(1-.54*t)
                        v.append((x+dx*(lean*t*t+.016)+dy*jitter,
                                  y+dy*(lean*t*t+.016)-dx*jitter,h*t-.01))
                v.append((x+dx*(lean+.016)+.024,y+dy*(lean+.016),h))
                f.extend([(start,start+1,start+3,start+2),(start+2,start+3,start+4)])
                idx.extend([2,3 if rng.random()<.82 else 2])
        else:
            h=rng.uniform(2.6,7.6)
            width=h*rng.uniform(.10,.19)
            lean=rng.uniform(-.038,.038)
            whorl(x,y,-.08,h,.019*h,0,7)
            tiers=rng.randrange(10,16)
            bottom=rng.uniform(.095,.26)
            for i in range(tiers):
                t=i/(tiers-1)
                start=bottom+(.9-bottom)*t
                spread=width*(1.-.82*t)*rng.uniform(.87,1.14)
                whorl(x+lean*h*start,y,h*start,min(h*(1-start),.18*h),
                      spread,1 if rng.random()>.18+t*.47 else 2,
                      rng.choice([16,20,24]),i*1.44,True)
    o=mesh('SM_'+name,v,f,[wood,green,fern,moss],idx)
    for poly in o.data.polygons:
        poly.use_smooth=False
    o.data.uv_layers.new(name="UVMap")
    for loop in o.data.loops:
        vert=o.data.vertices[loop.vertex_index].co
        o.data.uv_layers.active.data[loop.index].uv=(vert.x*.1+.5,vert.z*.1+vert.y*.02+.15)

grove('FirStand',24)
grove('Meadow',1450,True)
glass=mat("BorosilicateClear",(.76,.91,1.))
def lathe(profile,material,sides=48):
    vertices, faces = [], []
    for z,r in profile:
        for i in range(sides):
            vertices.append((r*cos(i*tau/sides)*.001,r*sin(i*tau/sides)*.001,z*.001))
    for j in range(len(profile)-1):
        for i in range(sides):
            a=j*sides+i
            b=j*sides+(i+1)%sides
            faces.append((a,b,b+sides,a+sides))
    return mesh("Revolved",vertices,faces,[material],[0]*len(faces))

group("FilterFunnel",[
    lathe([(0,3),(65,4),(112,47),(114,46),(66,2.7),(0,2),(0,3)],glass),
    lathe([(68,5),(109,43),(109,42),(68,4),(68,5)],white)])
group("Cylinder100",[
    lathe([(0,.5),(0,32),(5,32),(7,15),(212,15),(214,16),(214,13),
           (8,13),(8,.5),(0,.5)],glass),
    *[part((-.015,0,.008+i*.001883),(.0005,.012 if i%10==0 else .006,.00065),rubber,.0001)
      for i in range(2,101,2)],
    lathe([(208,15.1),(208,16),(211,16),(211,15.1),(208,15.1)],teal)])
for label,height in (("Column",188.3),("Cake",14)):
    O.mesh.primitive_cylinder_add(vertices=48,radius=.0128,depth=height*.001,location=(0,0,height*.0005))
    C.object.data.materials.append(glass)
    group(label,[C.object])
group("Colorimeter",[
    part((0,0,.014),(.125,.063,.028),white,.009),
    part((0,0,.028),(.099,.054,.007),rubber),
    part((-.011,0,.032),(.061,.039,.003),teal,.001),
    part((.044,0,.032),(.012,.012,.003),steel,.001),
    part((.069,0,.014),(.018,.027,.018),rubber)])
# Hand tools are authored upright and placed on their sides by the map builder.
def shaft(z0,z1,r,material,sides=48):
    edge=min(.5,(z1-z0)*.25)
    return lathe([(z0,.05),(z0,r*.8),(z0+edge,r),(z1-edge,r),(z1,r*.8),(z1,.05),(z0,.05)],material,sides)

def grip(z0,z1,r,material):
    return shaft(z0,z1,r,material,sides=96)

group("TransferPipette",[
    lathe([(0,.5),(4,1.3),(38,2.5),(66,2.5),(68,2.7),(70,3.4),
           (77,6.7),(79,7.3),(81,7.5),(109,7.5),(111,7.3),(113,6.7),
           (120,3.4),(122,2.7),(124,2.5),(194,2.5),(194,1.8),(124,1.8),
           (122,2),(120,2.7),(113,6),(111,6.6),(109,6.8),(81,6.8),(79,6.6),
           (77,6),(70,2.7),(68,2),(66,1.8),(38,1.8),(4,.6),(0,.5)],glass,sides=96),
    grip(155,156,2.7,teal),
    grip(188,201,4.7,rubber),
    lathe([(198,.1),(198,4),(201,8),(204,10.4),(208,11.6),(212,12),
           (219,12),(223,11.65),(226,11),(229,9.75),(231,8.2),(233,6),
           (234.5,3),(235,.1),(198,.1)],teal,sides=96)])
group("Thermometer",[
    grip(0,157,2.7,steel),grip(155,164,5.5,rubber),
    part((0,0,.190),(.019,.035,.057),white,.006),
    part((-.009,0,.193),(.002,.026,.024),rubber,.001),
    part((-.010,0,.193),(.001,.022,.020),teal,.0004),
    part((-.010,0,.172),(.002,.011,.009),rubber,.001),
    grip(217,220,5,teal)])
group("GlassRod",[grip(0,185,4.6,glass),grip(160,186,5.4,teal),
                  grip(155,157,4.8,steel)])

# Filter ring, bench clamp and a shallow watch glass beside the receiver.
def shifted(item,x,y):
    item.location.x+=x
    item.location.y+=y
    return item

def hoop(z, radius, material):
    O.mesh.primitive_torus_add(major_segments=48,minor_segments=10,
        major_radius=radius,minor_radius=.003,location=(0,-.07,z))
    C.object.data.materials.append(material)
    return C.object

group("FilterStand",[
    part((0,0,.008),(.22,.34,.016),rubber,.006),
    part((0,0,.017),(.208,.328,.004),white,.002),
    shifted(shaft(18,368,6,steel),-.084,-.07),
    shifted(shaft(18,36,13,rubber),-.084,-.07),
    part((-.084,-.07,.232),(.033,.03,.036),teal),
    part((-.063,-.07,.232),(.042,.009,.009),steel),
    part((-.084,-.097,.232),(.006,.04,.006),steel),
    part((-.084,-.12,.232),(.025,.008,.016),rubber),
    hoop(.232,.041,steel),
    shifted(lathe([(126,3),(193,4),(244,48),(246,47),(194,2.7),(126,2),(126,3)],glass),0,-.07),
    shifted(lathe([(196,5),(241,44),(241,43),(196,4),(196,5)],white),0,-.07),
    # Annular glass rim catches highlights on both renderers.
    shifted(lathe([(19,.2),(19,18),(21,33),(27,53),(29,56),(30.5,55),
                   (23,32),(21,16),(21,.2),(19,.2)],glass),0,.085),
    shifted(lathe([(25,51.5),(27,55),(28,55),(26,51.5),(25,51.5)],teal),0,.085)])
group("FilterDeposit",[lathe([(0,.1),(0,29),(1,28),(2,25),(4,19),(5.5,10),
                              (6,.1),(0,.1)],white)])

# Glazed slider, timber observation deck and rails. Origins match the
# authored threshold, so closed and open positions share the same floor.
oak=mat('Larch',(.32,.18,.084))
group("TerraceDoor",[
    part((0,0,1.20),(.009,1.80,2.28),glass,.002),
    *[part((0,y,1.20),(.054,.052,2.40),rubber,.004) for y in (-.925,.925)],
    *[part((0,0,z),(.055,1.82,.065),rubber,.004) for z in (.033,2.367)],
    part((0,0,.135),(.048,1.81,.143),steel),
    *[part((x,.805,1.16),(.027,.03,.60),steel,.009) for x in (-.085,.085)],
    *[part((0,.805,z),(.17,.026,.022),steel,.004) for z in (.90,1.42)],
    *[part((0,0,z),(.012,1.81,h),teal,.001) for z,h in ((.87,.025),(.93,.008))],
    *[part((0,y,1.57),(.013,.066,.066),teal,.003) for y in (-.6,-.4,-.2,0,.2,.4,.6)]])
# 4.8 x 5.2 m terrace, with an unbroken collision floor authored in the level.
deck=[]
for i in range(32):
    deck.append(part((.075+.15*i,0,-.027),(.146,5.19,.052),oak,.004))
for y in (-2.57,2.57):
    deck.append(part((2.4,y,-.135),(4.8,.045,.21),rubber))
    for x in (0.11,1.24,2.4,3.56,4.72):
        deck.append(part((x,y,.539),(.055,.055,1.08),rubber,.005))
    deck.append(part((2.4,y,1.09),(4.8,.092,.057),oak,.01))
    for z in (.18,.394,.608,.822):
        deck.append(part((2.4,y,z),(4.72,.012,.012),steel))
for y in (-1.29,0,1.29):
    deck.append(part((4.72,y,.539),(.055,.055,1.08),rubber,.005))
for z in (.18,.394,.608,.822):
    deck.append(part((4.72,0,z),(.012,5.15,.012),steel))
deck.append(part((4.72,0,1.09),(.092,5.2,.057),oak,.01))
deck.append(part((4.76,0,-.135),(.045,5.2,.21),rubber))
group("Lookout",deck)
group("GardenSeat",[
    *[part((x,y,.20),(.055,.064,.40),rubber,.004)
      for x in (-.20,.20) for y in (-.73,.73)],
    *[part((x,0,.432),(.121,1.82,.058),oak,.009) for x in (-.198,-.066,.066,.198)],
    *[part((-.235,y,.62),(.05,.065,.54),rubber) for y in (-.73,.73)],
    *[part((-.20,0,z),(.05,1.82,.102),oak,.01) for z in (.63,.756,.882)]])
# Closed, game-scale water recovery instrument. The flask and receiver
# remain individual LabVessel actors with independent liquid volumes.
from mathutils import Vector

def cylinder_between(start,end,r,material):
    a,b=Vector(start),Vector(end)
    O.mesh.primitive_cylinder_add(vertices=32,radius=r,depth=(b-a).length,location=(a+b)*.5)
    obj=C.object
    obj.rotation_euler=(b-a).to_track_quat('Z','Y').to_euler()
    obj.data.materials.append(material)
    return obj

def arc(radius,first,last,count):
    return [(42+radius*sin(first+(last-first)*i/count),radius*cos(first+(last-first)*i/count))
            for i in range(count+1)]

group("Florence",[
    lathe([(0,.1),(0,16),(3,18)]+arc(41.6,-1.08,1.27,28)+[(147,12.3),(149,14.4),
        (153,14.4),(154,10.4),(81,10.4)]+arc(39.7,1.285,-1.12,28)+[(4,14),(4,.1),(0,.1)],glass),
    lathe([(110,12.4),(110,12.9),(113,12.9),(113,12.4),(110,12.4)],teal)])
group("FlorenceFill",[lathe([(4,.1),(4,12)]+arc(39.25,-1.17,1.24,32)+
                              [(79.5,11),(79.5,.1),(4,.1)],glass)])
# Outlet and double walls, coolant stubs and knurled collars
column_start=(-.24,0,.32)
column_end=(.24,0,.206)
def path(t):
    return Vector(column_start).lerp(Vector(column_end),t)

assembly=[
    part((0,0,.01),(.704,.326,.02),rubber,.009),
    part((-.24,0,.043),(.163,.168,.046),white,.009),
    shifted(shaft(66,75,65,steel),-.24,0),
    shifted(shaft(229,244,14,rubber),-.24,0),
    shifted(shaft(243,321,5.6,glass),-.24,0),
    cylinder_between(column_start,column_end,.005,glass),
    cylinder_between(path(.115),path(.9),.021,glass),
    cylinder_between(path(.145),path(.87),.013,glass),
    cylinder_between(column_end,(.24,0,.173),.005,glass),
    part((0,.107,.037),(.215,.088,.034),white,.006),
    part((-.02,.107,.056),(.14,.064,.006),rubber,.004),
    part((-.02,.107,.06),(.125,.049,.003),teal,.002),
    shifted(shaft(51,70,16,steel),.077,.107)]
for t in (.13,.885):
    p=path(t)
    assembly.extend([cylinder_between(path(t-.015),path(t+.015),.024,teal),
        cylinder_between(p,p+Vector((0,-.063,.025)),.006,glass),
        cylinder_between(p+Vector((0,-.053,.021)),p+Vector((0,-.064,.025)),.008,rubber)])
for t in (.24,.76):
    p=path(t)
    assembly.extend([shifted(shaft(19,365,5.5,steel),p.x,-.085),
        part((p.x,-.054,p.z),(.013,.086,.013),steel),
        part((p.x,-.085,p.z),(.027,.026,.036),rubber),
        cylinder_between(path(t-.009),path(t+.009),.024,steel)])
group("Distiller",assembly)
O.mesh.primitive_uv_sphere_add(segments=18,ring_count=10,radius=.0028)
C.object.scale.z=1.38
C.object.data.materials.append(teal)
group("WaterDrop",[C.object])
# Powder preparation and tube cleaning. Separate pivots let the pestle
# move around the bowl and keep the powder attached to the scoop.
group("Mortar",[
    lathe([(0,.1),(0,39),(6,39),(7,33),(15,47),(29,58),(54,65),(62,65),
           (63,58),(52,57),(35,50),(24,36),(20,17),(20,.1),(0,.1)],white),
    lathe([(54,65.1),(54,65.6),(58,65.6),(58,65.1),(54,65.1)],teal)])
group("Pestle",[
    lathe([(0,.05),(1,9),(5,14),(11,17),(24,16),(30,12),(46,9),(147,11),
           (153,10),(155,6),(155,.05),(0,.05)],white),
    shaft(119,139,11.5,teal)])
group("Scoopula",[
    part((0,0,.021),(.002,.021,.042),steel,.0008),
    *[part((.0025,y,.021),(.006,.0015,.042),steel,.0005) for y in (-.0105,.0105)],
    part((0,0,.082),(.003,.009,.082),steel,.0007),
    grip(111,198,5.6,teal),grip(127,131,5.8,rubber)])
group("ScoopLoad",[part((0,0,.016),(.003,.016,.032),white,.001)])
bristles=[grip(1,175,1.65,steel),grip(161,235,4.4,teal)]
for i in range(15):
    a=i*1.63
    for j in range(6):
        angle=a+j*tau/6.
        z=.002+i*.0042
        bristles.append(cylinder_between((0,0,z),(.010*cos(angle),.010*sin(angle),z+.002),
                                          .00088,white if i%4 else teal))
group("TubeBrush",bristles)
save('AlpineLab','AlpineLab',smoothing='FACE')
