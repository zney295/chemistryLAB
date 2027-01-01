import os,sys
sys.path.insert(0,os.path.dirname(__file__))
from lab_common import *
import numpy as np
import runpy
ONLY_LOD=sys.argv[sys.argv.index("--lod-only")+1] if "--lod-only" in sys.argv else None
LOD1=globals().get("LOD1", False) or bool(ONLY_LOD)
reset()
materials=[mat('BorosilicateClear',(.74,.93,1),0,.09),mat('BorosilicateAmber',(.38,.105,.018),0,.16),
           mat('HDPE_Translucent',(.88,.93,.94)),mat('StainlessBrushed',(.48,.55,.61),.9,.27),
           mat('PTFE_Valve',(.91,.94,.95)),mat('PaperLabel_UV',(.98,.97,.88)),
           mat('BluePolymer',(.015,.086,.44)),mat('Graphite',(.025,.038,.052)),mat('LCD',(.22,.48,.42)),
           mat('Silicone',(.52,.047,.024)),mat('Liquid',(.11,.49,.72))]
for i in (0,1,2,10):
    bs=materials[i].node_tree.nodes.get('Principled BSDF')
    bs.inputs['Transmission Weight'].default_value=.55 if i==2 else .97
    bs.inputs['IOR'].default_value=1.33 if i==10 else 1.47

tex=E/'Textures'
tex.mkdir(exist_ok=True)
rng=np.random.default_rng(451)
y,x=np.mgrid[:1024,:1024]
noise=rng.normal(size=x.shape)
for name,height,rough in [('Nitrile',noise*.06,.41),('Cotton',.19*np.sin(x*pi/4)*np.cos(y*pi/4)+noise*.025,.73),
                          ('StainlessBrushed',rng.normal(size=(1024,1))*.085+noise*.012,.3)]:
    if LOD1: break
    dx,dy=[np.roll(height,1,k)-np.roll(height,-1,k) for k in (1,0)]
    normal=np.stack((dx,-dy,np.ones_like(dx)),axis=-1)
    normal=.5+.5*normal/np.linalg.norm(normal,axis=-1,keepdims=True)
    for kind,rgb in [('Normal_DX',normal),('Roughness',np.repeat((rough+height*.35)[:,:,None],3,axis=2))]:
        im=bpy.data.images.new(name+kind,1024,1024,alpha=False)
        im.colorspace_settings.name='Non-Color'
        im.pixels.foreach_set(np.dstack((rgb,np.ones_like(dx))).astype('f').ravel())
        im.filepath_raw=str(tex/('T_'+name+'_'+kind+'.png'))
        im.file_format='PNG'
        im.save()

# Authored rings keep wall thickness, graduations and wet overlaps at both
# distances. At 250 px diameter the 64-sided LOD has 0.15 px radial error.
GLASS_SIDES=64 if LOD1 else 128
v,f,mi=[],[],[]
hull_skip=set()
def face(row,m):
    f.append(row)
    mi.append(m)
def lathe(profile,m=0,p=(0,0,0),axis=(0,0,1),n=48,ribs=0,closed=False,spout=False):
    rot=V((0,0,1)).rotation_difference(V(axis).normalized())
    rings=[]
    for z,r in profile:
        row=[]
        for j in range(n if r else 1):
            a=2*pi*j/n
            radius=r+(ribs if j%2 and r>=max(t[1] for t in profile) else 0)+(max(0,cos(a))**45*max(0,z-81)*.65 if spout else 0)
            # Keep collision independent of render tessellation.
            if r and n>=64 and n%32==0 and not ribs and j%(n//32):
                hull_skip.add(len(v))
            row.append(len(v))
            v.append((V(p)+rot@V((radius*cos(a),radius*sin(a),z)))*.001)
        rings.append(row)
    if closed:rings.append(rings[0])
    for a,b in zip(rings,rings[1:]):
        for i in range(n):
            face(list(dict.fromkeys([a[i%len(a)],a[(i+1)%len(a)],b[(i+1)%len(b)],b[i%len(b)]])),m)

def rod(a,b,r,m=3,n=20):
    d=V(b)-V(a)
    lathe([(0,0),(0,r),(d.length,r),(d.length,0)],m,a,d,n)
def box(p,size,m,angle=0):
    base=len(v)
    for z in (-1,1):
        for x,y in [(-1,-1),(1,-1),(1,1),(-1,1)]:
            a,b=x*size[0]/2,y*size[1]/2
            v.append((V(p)+V((a*cos(angle)-b*sin(angle),a*sin(angle)+b*cos(angle),z*size[2]/2)))*.001)
    for row in [(0,1,2,3),(4,5,6,7)]+[(i,(i+1)%4,(i+1)%4+4,i+4) for i in range(4)]:
        face([base+i for i in row],m)
def finish(key,loc,parent=None,sockets=None):
    name='SM_'+key
    ids=sorted(set(mi))
    a=mesh(name,v,f,[materials[i] for i in ids],[ids.index(i) for i in mi])
    if 5 in ids:
        # Open label/graduation strips have no closed volume; force outward radial normals.
        label_idx=ids.index(5)
        bm=bmesh.new()
        bm.from_mesh(a.data)
        bm.normal_update()
        flipped=False
        for face_bm in bm.faces:
            if face_bm.material_index!=label_idx: continue
            c=face_bm.calc_center_median()
            if face_bm.normal.x*c.x+face_bm.normal.y*c.y<0:
                face_bm.normal_flip()
                flipped=True
        if flipped:
            bm.normal_update()
            bm.to_mesh(a.data)
            a.data.update()
        bm.free()
    a.parent=parent
    a.location=V(loc)*.001
    unwrap(a)
    for poly in a.data.polygons:
        if abs(poly.normal.z)>.999 or (ids[poly.material_index] in (7,2,6,8) and poly.area>.0001): poly.use_smooth=False
    if key.endswith('LiquidVolume'):
        uv=a.data.uv_layers.new(name='Meniscus')
        max_z=max(p.z for p in v) if v else .075
        span=max_z if key.startswith('Stock') else .075
        for l in a.data.loops:
            p=v[l.vertex_index]
            uv.data[l.index].uv=(max(0.,min(1.,.5+p.x/.09)),max(0.,min(1.,p.z/max(.001,span))))
    else:
        bm=bmesh.new()
        cloud=sorted(set(tuple(pt) for index,pt in enumerate(v) if index not in hull_skip))
        if key=='Burette_Titration_50ml_Stand':
            # Simple pickup hull around tube and spindle, excluding the sliding arms.
            cloud=[(x*.001,y*.001,z*.001) for x in (-10,10) for y in (-10,10) for z in (50,708)]
        if key=='Tool_SpatulaAndTongs':
            # Use the tool outline to avoid slivers around the round handles.
            cloud=[(x*.001,y*.001,z*.001) for y in (-6,6)
                   for x,z in [(-5,0),(49,0),(64,12),(64,120),(72,148),(72,180),(-5,180)]]
        for co in cloud: bm.verts.new(co)
        res=bmesh.ops.convex_hull(bm,input=list(bm.verts))
        bmesh.ops.delete(bm,geom=[pt for pt in bm.verts if not pt.link_faces],context='VERTS')
        data=bpy.data.meshes.new('UCX_'+name+'_00')
        bm.to_mesh(data)
        bm.free()
        hull=obj(data.name,data)
        hull.parent=a
        hull.display_type='WIRE'
        hull.hide_render=True
    for label,pos in (sockets or {}).items():
        e=obj('SOCKET_'+name+'_'+label)
        e.parent=a
        e.location=V(pos)*.001
        e.empty_display_size=.007
    hull_skip.clear()
    v.clear()
    f.clear()
    mi.clear()
    return a

def fill(z):
    return {'Liquid':(0,0,3),'Meniscus':(0,0,z)}
stock_profiles=[]
for i,(key,cap,r,h,neck,shoulder,m) in enumerate([
 ('Bottle_AmberNarrow_250ml','AmberGroundStopper',33,141,15,85,1),
 ('Bottle_ClearReagent_250ml','GL45_BlueScrew',35,132,21,78,0),
 ('Jar_WideMouthPowder_200g','WideRibbed',39,108,34,84,2),
 ('Jar_AlkaliOilImmersion_150ml','OilSeal',33,93,28,68,1)]):
    # Roll the exterior only. Preserve the four CPU/shader stock slabs.
    if i<2:
        slope=(r-2-neck)/(h-19-shoulder-6)
        shoulder_path=[(shoulder-3,r),(shoulder,r-.15),(shoulder+3,r-.8),
                       (shoulder+6,r-2),(h-23,neck+4*slope),(h-21,neck+2.2*slope),
                       (h-19,neck+.8*slope),(h-17,neck+.15*slope),(h-15,neck)]
        inner=[(shoulder,r-2),(shoulder+6,r-4),(h-19,neck-2)]
    else:
        shoulder_path=[(shoulder,r),(shoulder+1,r-.3),(h-20,neck+.4),(h-19,neck)]
        inner=[(z,rad-2) for z,rad in shoulder_path]
    lathe([(0,0),(0,r-4),(.35,r-2.3),(1.35,r-.85),(3,r-.18),(5,r),
           *shoulder_path,(h-3,neck),(h-2,neck+.85),(h-1.5,neck+1),
           (h-.65,neck+1),(h-.2,neck+.8),(h,neck+.35),(h,neck-1.45),
           (h-.18,neck-1.85),(h-.6,neck-2),*reversed(inner),(6,r-2),(4.5,r-2.6),
           (4,r-4),(4,0)],m,n=GLASS_SIDES)
    if i<2:
        stock_profiles.append([(5,0),(5,r-1.9),*((z,rad+.1) for z,rad in inner),
                               (h-2.5,neck-1.9),(h-2.5,0)])
    # Wrap label around the body with a small print clearance.
    label_mm=42 if i==2 else 34
    for j in range(17):
        angle=(j/16-.5)*label_mm/r
        for z in (48-label_mm/2,48+label_mm/2):
            v.append(V(((r+.16)*sin(angle),-(r+.16)*cos(angle),z))*.001)
        if j:
            k=len(v)-4
            face([k,k+2,k+3,k+1],5)
    if i:
        for z in (h-12,h-7):
            lathe([(z,neck-.3),(z+1,neck+1.4),(z+2,neck-.3)],m,n=GLASS_SIDES,closed=True)
        if i==1:
            lathe([(h-17,20),(h-17,23.5),(h-16.8,23.85),(h-16.5,24),
                   (h-14.5,24),(h-14.15,23.85),(h-14,23.5),(h-14,20)],6,n=GLASS_SIDES,closed=True)
    a=finish(key,(i*135,0,0),sockets=fill(shoulder))
    # UV0 spans the complete print, increasing right and up from -Y.
    data=a.data
    for poly in data.polygons:
        if data.materials[poly.material_index] != materials[5]: continue
        for loop in poly.loop_indices:
            x,y,z=data.vertices[data.loops[loop].vertex_index].co
            u=round((atan2(x,-y)*r/label_mm+.5)*16)/16
            data.uv_layers.active.data[loop].uv=(u,round((z*1000-48)/label_mm+.5))
    if i==0:
        lathe([(-22,0),(-22,10),(0,13),(0,17),(5,17),(7,10),(20,14),(23,12),(23,0)],1)
    else:
        lathe([(0,0),(0,neck+1.6),(-14,neck+1.6),(-14,neck+3),(4,neck+3),(4,0)],6 if i==1 else 7,n=112,ribs=.85)
    finish('Cap_'+cap,(0,0,h),a)

for i,key in enumerate(['Flask_Erlenmeyer_250ml','Beaker_Griffin_250ml']):
    profile=[(0,0),(0,39),(3.2,43),(110,16),(137,16),(138,16.35),(139,17.65),(139.7,18),(140.4,17.8),(141,17),(141,14.6),(140.4,14),(110,14),(3.2,40.9),(3.2,0)] if not i else [(0,0),(0,32),(4,35),(90,35),(91,35.3),(93,36.8),(93.8,37),(94.6,36.7),(95,36),(95,33.6),(94.5,33),(3.2,33),(3.2,0)]
    lathe(profile,spout=bool(i),n=GLASS_SIDES)
    for j in range(1,11):
        z=3.2+(7.26*j if i else 162.3*(1-(1-.0875*j)**(1/3)))
        r=35 if i else 43-(z-3.2)*27/106.8
        width=13 if j%2==0 else 7
        half=width/(2*r)
        angles=[pi-half]+[pi+k*2*pi/GLASS_SIDES for k in range(-GLASS_SIDES//8,GLASS_SIDES//8+1) if -half<k*2*pi/GLASS_SIDES<half]+[pi+half]
        for idx,ang in enumerate(angles):
            phase=(ang-pi)%(2*pi/GLASS_SIDES)-pi/GLASS_SIDES
            scale=cos(pi/GLASS_SIDES)/cos(min(abs(phase),pi/GLASS_SIDES))
            for zz in (z-.45,z+.45):
                radius=35 if i else 43-(zz-3.2)*27/106.8
                rr=radius*scale+.06
                v.append(V((rr*cos(ang),rr*sin(ang),zz))*.001)
            if idx:
                k=len(v)-4
                face([k,k+2,k+3,k+1],5)
    a=finish(key,(i*145,200,0),sockets=fill(64))
    if not i:
        lathe([(0,0),(0,41),(81.15,20.5),(81.15,0)],10,n=GLASS_SIDES)
        finish('Flask250_LiquidVolume',(0,0,0),a)

# Independent bench foot. The two clamps slide with the graduated tube.
box((-113,0,7),(94,166,14),7)
rod((-103,0,14),(-103,0,840),6)
finish('Burette_Base',(450,230,0))
for z in (270,580):
    rod((-103,0,z),(0,0,z),5)
    for x in (-103,0): lathe([(-9,8),(-9,13),(9,13),(9,8)],3,(x,0,z),closed=True)
lathe([(50,1),(75,3),(96,3),(110,6.8),(701,6.8),(708,9),(708,7),(700,5.35),(110,5.35),(76,1.5),(50,.6)],0,n=64 if LOD1 else 96,closed=True)
def tube_tick(radius,z,width,height):
    # Preserve all 501 graduations. A chord <= 1.5 mm keeps the midpoint
    # outside the 6.8 mm tube, even with just 0.06 mm of ink clearance.
    segments=ceil(width/1.5) if LOD1 and radius==6.8 else 8
    for k in range(segments+1):
        angle=(k/segments-.5)*width/radius
        for zz in (z-height/2,z+height/2):
            v.append(V(((radius+.06)*sin(angle),-(radius+.06)*cos(angle),zz))*.001)
        if k:
            base=len(v)-4
            face([base,base+2,base+3,base+1],5)

for j in range(501):
    tube_tick(6.8,675-j*1.112,6 if j%10==0 else 4 if j%5==0 else 2,.19)
rod((0,-10,87),(0,10,87),8,4)
a=finish('Burette_Titration_50ml_Stand',(450,230,0),sockets={'Liquid':(0,0,119),'Meniscus':(0,0,675),'Outlet':(0,0,50)})
rod((0,-16,0),(0,12,0),4,6)
box((0,-17,0),(36,6,7),6)
finish('Burette_StopcockValve',(0,0,87),a)
lathe([(0,.8),(25,4.4),(300,4.4),(314,3),(314,2),(300,3.6),(25,3.6),(0,.4)],n=96,closed=True)
for j in range(101): tube_tick(4.4,35+j*2.45,5 if j%10==0 else 2,.32)
lathe([(305,2),(305,6),(319,6),(322,9.4),(326,12.6),(330,14),(337,14.6),(347,14.6),(354,14),(359,12),(363,8.8),(365,5),(366,0)],9,n=96)
finish('Tool_GraduatedPipette_10ml',(570,200,0),sockets={'Liquid':(0,0,35),'Meniscus':(0,0,280)})
rod((0,0,33),(0,0,155),2.5)
box((0,0,17),(10,1.6,34),3)
box((0,0,167),(7,2,25),3)
for s in (-1,1):
    path=[(40+s*x,s*2,z) for x,z in [(5,0),(19,15),(21,29),(0,74),(-16,150)]]
    for a,b in zip(path,path[1:]): rod(a,b,2)
    lathe([(-2,12),(-2,16),(2,16),(2,12)],3,(40-s*16,s*2,164),(0,1,0),closed=True)
rod((40,-6,74),(40,6,74),4)
finish('Tool_SpatulaAndTongs',(650,200,0),sockets={'Grip':(0,0,98)})
lathe([(0,0),(0,39),(6,39),(14,17),(36,11),(46,8),(152.6,8),(153,7.65),(153,6.35),(152.6,6),(42,6),(38,0)],3,n=96)
rod((0,0,23),(51,0,23),4)
for x in range(27,49,6): lathe([(0,4),(0,6),(5,4)],3,(x,0,23),(1,0,0),closed=True)
a=finish('Appliance_BunsenBurner',(590,0,0),sockets={'Flame':(0,0,153)})
lathe([(0,8),(0,10),(24,10),(24,8)],3,closed=True)
for s in (-1,1): rod((0,s*9,12),(0,s*10.2,12),4,7)
finish('Burner_AirMixCollar',(0,0,45),a)
box((0,0,20),(142,105,40),2)
box((0,10,41),(110,55,3),7)
box((0,10,43),(100,45,2),8)
for x in (-36,0,36): rod((x,-32,40),(x,-32,44),8,6)
for x in (-20,0,20):
    for y in (-12,12): box((x,10+y,44.2),(12,2,.5),7)
    for y in (-6,6):
        for t in (-6,6): box((x+t,10+y,44.2),(2,12,.5),7)
box((-20,10,44.2),(12,2,.5),7)
rod((-10,22,44),(-10,22,44.5),1.5,7)
a=finish('Appliance_DigitalPhProbe',(820,0,0),sockets={'Cable':(60,45,40)})
lathe([(0,0),(2,4),(9,4),(10,6),(115,6),(115,0)],0)
rod((0,0,102),(0,0,153),9,7)
finish('Tool_ElectrodeWand',(94,0,0),a,{'Sensor':(0,0,2)})
# 0.1 mm radial overlap into the wet wall; extend smoothly up into shoulder and neck
# so liquid visually reaches the spout lip during 102 deg pours.
lathe(stock_profiles[1],10,n=GLASS_SIDES)
finish('StockClear_LiquidVolume',(980,0,0))
lathe(stock_profiles[0],10,n=GLASS_SIDES)
finish('StockAmber_LiquidVolume',(1080,0,0))

lathe([(0,0),(0,76),(1,79),(4,82),(42,82),(44,83),(45,83),(46,82),(46,80),(45,79),
       (7,79),(4.5,77),(4,73),(4,0)],n=96)
finish('WideReactionDish',(980,250,0),sockets={'Mouth':(0,0,46)})
lathe([(4.6,0),(4.6,77),(7,79.1),(43,79.1),(43,0)],10,n=96)
finish('WideDish_LiquidVolume',(1180,250,0))

# The plate faces down the X axis, with a clear field and two braced feet.
box((0,0,166),(5,344,300),0)
for side in (-1,1):
    box((0,side*149,4),(113,34,8),7)
    box((0,side*149,18),(21,29,24),3)
    box((0,side*170,168),(8,5,298),3)
    for x in (-41,41): rod((x,side*149,8),(x,side*149,11),4,3)
box((0,0,316),(7,344,3),3)
finish('SafetyShield',(1420,250,0))

# A local fracture state. Thick radial shell fragments and scattered splinters
# stay within a bounded footprint. No physics bodies are spawned at impact.
shards=np.random.default_rng(502)
lathe([(0,0),(0,34),(2,38),(5,38),(5,36),(3,34),(3,0)],n=64)
# Broken walls follow one irregular crack around the base. Sections of the
# front wall are missing and the lip of each break has a visible thickness.
angles=np.cumsum(shards.uniform(.5,1.65,34))
angles=angles*2*pi/angles[-1]
height=[]
for a in angles:
    level=6+33*(.5+.5*cos(a+.35))**1.45
    height.append(max(5.1,level+shards.uniform(-8,9)))
for j in range(len(angles)):
    if j in (13,14,15,19,20,24,29): continue
    a,b=angles[j-1],angles[j]
    low,high=height[j-1],height[j]
    k=len(v)
    for rad in (36,38):
        for theta,z in [(a,4),(b,4),(b,high),(a,low)]:
            r=rad-max(0,z-12)*.28
            v.append(V((r*cos(theta),r*sin(theta),z))*.001)
    for row in [(0,3,2,1),(4,5,6,7)]+[(i,(i+1)%4,(i+1)%4+4,i+4) for i in range(4)]:
        face([k+i for i in row],0)
# Irregular curved slivers in small groups, with several resting on the base.
for j in range(30):
    a=shards.uniform(0,2*pi)
    r=shards.uniform(47,75) if j>5 else shards.uniform(7,21)
    k=len(v)
    width=shards.uniform(1.6,6)
    length=shards.uniform(3.2,13.7)
    lean=shards.uniform(.3,5.2)
    twist=shards.uniform(-1.7,1.7)
    thickness=shards.uniform(.65,1.42)
    outline=[(-length*.54,-width*.91,0),(length*.77,-width*.57,lean*.6),(length,.36*width,lean),
             (-length*.75,width,0)] if j%3 else [(-length*.54,-width*.91,0),(length,0,lean),(-length*.75,width,0)]
    n=len(outline)
    for z in (0,thickness):
        for u,w,h in outline:
            x=r+u*cos(twist)-w*sin(twist)
            y=u*sin(twist)+w*cos(twist)
            v.append(V((x*cos(a)-y*sin(a),x*sin(a)+y*cos(a),z+h+(3 if j<=5 else 0)))*.001)
    for row in [tuple(reversed(range(n))),tuple(range(n,2*n))]+[(i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n)]:
        face([k+i for i in row],0)
finish('GlassShards',(1640,250,0))
if not LOD1:
    save('LabGlasswareTools_UE5','SM_LabGlasswareAndTools_UE5',smoothing='FACE')
    runpy.run_path(__file__,init_globals={"LOD1":True})
else:
    folder=E/'GlassLOD1'
    folder.mkdir(exist_ok=True)
    keys=('Bottle_ClearReagent_250ml','Bottle_AmberNarrow_250ml','Jar_WideMouthPowder_200g',
                'Jar_AlkaliOilImmersion_150ml','Beaker_Griffin_250ml','Flask_Erlenmeyer_250ml',
                'StockClear_LiquidVolume','StockAmber_LiquidVolume','Flask250_LiquidVolume',
                'Burette_Titration_50ml_Stand')
    if ONLY_LOD and ONLY_LOD not in keys:
        raise ValueError(ONLY_LOD)
    for key in (ONLY_LOD,) if ONLY_LOD else keys:
        obj_lod=bpy.data.objects['SM_'+key]
        obj_lod.parent=None
        obj_lod.location=(0,0,0)
        active(obj_lod)
        C.view_layer.update()
        O.export_scene.fbx(filepath=str(folder/(obj_lod.name+'.fbx')),use_selection=True,
            axis_forward='-Z',axis_up='Y',apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',
            bake_anim=False,use_mesh_modifiers=True,mesh_smooth_type='FACE')
