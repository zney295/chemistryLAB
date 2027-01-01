import sys,os,json
# Allow the same audit command from a normal Python shell and from Blender.
if __name__ == "__main__" and "bpy" not in sys.modules:
    import importlib.util, shutil, subprocess
    if importlib.util.find_spec("bpy") is None:
        blender = shutil.which("blender") or os.path.join(os.environ.get("ProgramFiles", ""),
            "Blender Foundation", "Blender 5.2", "blender.exe")
        sys.exit(subprocess.call([blender, "-b", "--factory-startup", "--python-exit-code", "1", "-P", __file__]))

sys.path.insert(0,os.path.dirname(__file__))
from lab_common import *
import numpy as np
from collections import defaultdict
report={'errors':[]}
def check(ok,label):
    if not ok: report['errors'].append(stage+' '+label)

def audit_arms():
    a=C.scene.objects['SK_ChemistArms_UE5']
    r=C.scene.objects['SK_ChemistArms_Armature']
    m=a.data
    bm=bmesh.new()
    bm.from_mesh(m)
    bad=sum(not p.is_manifold or not all(map(isfinite,p.co)) for p in bm.verts)
    unseen=set(bm.verts)
    parts=0
    while unseen:
        parts+=1
        todo=[unseen.pop()]
        while todo:
            p=todo.pop()
            for e in p.link_edges:
                q=e.other_vert(p)
                if q in unseen:
                    unseen.remove(q)
                    todo.append(q)
    check(bm.calc_volume(signed=True)>0, "outward arm normals")
    bm.free()
    deg=sum(t.area<1e-13 for t in m.loop_triangles)
    err=max(abs(sum(g.weight for g in p.groups if a.vertex_groups[g.group].name in r.data.bones)-1) for p in m.vertices)
    uv=overlaps(m,check)
    result=dict(vertices=len(m.vertices),triangles=len(m.loop_triangles),bones=len(r.data.bones),
        invalid_vertices=bad,degenerate=deg,components=parts,weight_error=err,uv_overlap_pairs=uv,length_m=a.dimensions.y,tips_m={})
    check(not bad and not deg and parts==2 and err<1e-4 and not uv,'surface or skin')
    check(.43<a.dimensions.y<.48 and len(r.data.bones)>=43,'dimensions/bones')
    for s in ('_l','_r'):
        for chain in [['root','clavicle'+s,'upperarm'+s,'lowerarm'+s,'hand'+s]]+[
            ['hand'+s]+[d+'_%02d'%i+s for i in range(1,4)] for d in ('index','middle','ring','pinky','thumb')]:
            for p,q in zip(chain,chain[1:]): check(r.data.bones[q].parent.name==p,q)
    tips=[max((v for v in m.vertices if v.co.x*sign>0),key=lambda v:v.co.y).index for sign in (-1,1)]
    ad=r.animation_data_create()
    for act in bpy.data.actions:
        ad.action=act
        def sample(frame):
            C.scene.frame_set(frame)
            ev=a.evaluated_get(C.evaluated_depsgraph_get())
            return [ev.matrix_world@ev.data.vertices[i].co for i in tips]
        dist=min((x-y).length for x,y in zip(sample(1),sample(25)))
        result['tips_m'][act.name.split('|')[-1]]=dist
        check(dist>.001,act.name)
    check(set(result['tips_m'])=={'Anim_'+n for n in ('Idle_Ready','Grip_ReagentBottle','Pinch_PipetteDropper','Turn_BuretteStopcock')},'actions')
    ad.action=None
    from mathutils import Matrix
    for b in r.pose.bones: b.matrix_basis=Matrix.Identity(4)
    C.view_layer.update()
    # Measure the narrowest diameter of the index PIP cross section.
    bone=r.pose.bones['index_02_r']
    group=a.vertex_groups[bone.name].index
    section=[v.index for v in m.vertices if any(g.group==group and abs(g.weight-.5)<.08 for g in v.groups)
             and (v.co-bone.head).length<.013]
    def diameter():
        C.view_layer.update()
        ev=a.evaluated_get(C.evaluated_depsgraph_get())
        pts=np.array([ev.data.vertices[i].co[:] for i in section])
        return float(np.linalg.svd(pts-pts.mean(0),compute_uv=False)[1])
    rest=diameter()
    bone.rotation_mode='XYZ'
    bone.rotation_euler.x=radians(-75)
    result['index_75deg_minor_axis_ratio']=diameter()/rest
    check(result['index_75deg_minor_axis_ratio']>.70,'joint collapse')
    return result

def audit_props():
    objs=C.scene.objects
    dims={}
    verts=tris=0
    closeups={}
    for o in objs:
        if not o.name.startswith('SM_'): continue
        dims[o.name]=[round(x,6) for x in o.dimensions]
        verts+=len(o.data.vertices)
        tris+=len(o.data.loop_triangles)
        # Check a complete ring at the body radius in both source and imported FBX.
        radius_mm={
            'SM_Bottle_ClearReagent_250ml':35, 'SM_Bottle_AmberNarrow_250ml':33,
            'SM_Jar_WideMouthPowder_200g':39, 'SM_Jar_AlkaliOilImmersion_150ml':33,
            'SM_Beaker_Griffin_250ml':35, 'SM_Flask_Erlenmeyer_250ml':43,
            'SM_StockClear_LiquidVolume':33.1, 'SM_StockAmber_LiquidVolume':31.1,
            'SM_Tool_GraduatedPipette_10ml':4.4, 'SM_Burette_Titration_50ml_Stand':6.8,
        }.get(o.name)
        if radius_mm:
            rings={}
            for vertex in o.data.vertices:
                x,y,z=vertex.co
                if abs(hypot(x,y)*1000-radius_mm)<.001:
                    rings.setdefault(round(z,6),set()).add(round(atan2(y,x),5))
            ring=sorted(max(rings.values(),key=len,default=set()))
            sides=96 if radius_mm<10 else 128
            check(len(ring)>=sides and max(np.diff(ring+[ring[0]+2*pi]))<=2*pi/sides+.00002,
                  'close-up silhouette '+o.name)
            closeups[o.name]=dict(sides=len(ring),triangles=len(o.data.loop_triangles))
        check(.015<max(o.dimensions)<.85 and min(o.dimensions)>.001,o.name)
        if o.name.endswith('LiquidVolume'):
            check(len(o.data.uv_layers)>=2,'meniscus')
            continue
        h=objs['UCX_'+o.name+'_00']
        check((h.matrix_world.translation-o.matrix_world.translation).length<.0001 and len(h.data.polygons)>3,'hull '+o.name)
        points=np.array([p.co[:] for p in h.data.vertices])
        normals=np.array([p.normal[:] for p in h.data.polygons])
        anchors=np.array([p.center[:] for p in h.data.polygons])
        check(np.max(points@normals.T-(anchors*normals).sum(1))<1e-5,'convexity '+o.name)
    for child,parent,z in [('Cap_AmberGroundStopper','Bottle_AmberNarrow_250ml',141),('Cap_GL45_BlueScrew','Bottle_ClearReagent_250ml',132),
        ('Cap_WideRibbed','Jar_WideMouthPowder_200g',108),('Cap_OilSeal','Jar_AlkaliOilImmersion_150ml',93),
        ('Burette_StopcockValve','Burette_Titration_50ml_Stand',87),('Burner_AirMixCollar','Appliance_BunsenBurner',45)]:
        o=objs['SM_'+child]
        check(o.parent==objs['SM_'+parent] and (o.location-V((0,0,z*.001))).length<1e-5,child)
    sockets=sum(o.name.startswith('SOCKET_') for o in objs)
    expected={
        'amber':['Bottle_AmberNarrow_250ml'],'clear':['Bottle_ClearReagent_250ml'],
        'powders':['Jar_WideMouthPowder_200g'],'oil':['Jar_AlkaliOilImmersion_150ml'],
        'safety':['WideReactionDish','WideDish_LiquidVolume','SafetyShield','GlassShards','StockClear_LiquidVolume','StockAmber_LiquidVolume'],
        'vessels':['Flask_Erlenmeyer_250ml','Beaker_Griffin_250ml','Flask250_LiquidVolume'],
        'stand':['Burette_Base','Burette_Titration_50ml_Stand'],'tools':['Tool_GraduatedPipette_10ml','Tool_SpatulaAndTongs'],
        'appliances':['Appliance_BunsenBurner','Appliance_DigitalPhProbe','Tool_ElectrodeWand']}
    for group,keys in expected.items():
        check(all('SM_'+key in dims for key in keys),group)
    for shell,inside in (("WideReactionDish","WideDish"),("Bottle_ClearReagent_250ml","StockClear"),("Bottle_AmberNarrow_250ml","StockAmber")):
        check(all(a>b for a,b in zip(dims["SM_"+shell],dims["SM_"+inside+"_LiquidVolume"])),inside+" clearance")
    check(.16<dims['SM_WideReactionDish'][0]<.17 and dims['SM_SafetyShield'][2]>.30,'safe area')
    for name, radius in (("StockClear",33.1),("StockAmber",31.1),("WideDish",79.1),("Flask250",41.0)):
        check(abs(dims["SM_"+name+"_LiquidVolume"][0]*500-radius)<.01, name+" radial overlap")
    check(sockets==22,'socket count')
    return dict(vertices=verts,triangles=tris,closeups=closeups,dimensions_m=dims,sockets=sockets,modules=list(expected),convex_hulls=len(dims)-4)

def audit_bench():
    dims = {}
    collidable = {"MagneticHotplate", "AnalyticalScale", "WeighingBoat", "TestTubeRack", "TestTube20"}
    visual = {"Meniscus", "BenchPilot", "MagneticStirBar", "WeighingBoatPowder", "TestTube20_LiquidVolume",
              "TestTube20_Sediment", "Beaker250_LiquidVolume", "Beaker250_Sediment"}
    objects = C.scene.objects
    check({o.name[3:] for o in objects if o.name.startswith("SM_")} == collidable | visual, "mesh names")
    for name in sorted(collidable | visual):
        obj = objects["SM_" + name]
        dims[obj.name] = [round(axis, 6) for axis in obj.dimensions]
        check(not any(t.area < 1e-13 for t in obj.data.loop_triangles), "degenerate " + name)
        check("UVMap" in obj.data.uv_layers and min(obj.dimensions) > 0, "surface " + name)
        hull = objects.get("UCX_" + obj.name + "_00")
        if name in collidable:
            check(hull and hull.parent == obj and len(hull.data.polygons) >= 6, "collision " + name)
        else:
            check(not hull, "visual collision " + name)
    for shell, contents in (("TestTube20", "TestTube20_LiquidVolume"),
                            ("TestTube20", "TestTube20_Sediment")):
        check(all(a > b for a, b in zip(dims["SM_" + shell], dims["SM_" + contents])), contents)
    return dict(dimensions_m=dims, convex_hulls=len(collidable))


def audit_alpine():
    expected = {"SM_"+k:v for k,v in {"Pullout":.26,"Casework":.95,"InsetKey":.16,
                "ReagentRiser":.157,"SaltTray":.067,
                "Meadow":None,"FirStand":None,"FilterFunnel":.114,"Cylinder100":.214,
                "Column":.1883,"Cake":.014,"Colorimeter":.0335,"TransferPipette":.235,
                "Thermometer":.22,"GlassRod":.186,"FilterStand":.368,"FilterDeposit":.006,"TerraceDoor":2.4,
                "Lookout":1.3585,"GardenSeat":.933,"Florence":.154,"FlorenceFill":.0755,
                "Distiller":.365,"WaterDrop":.007728,
                "Mortar":.063,"Pestle":.155,"Scoopula":.198,"ScoopLoad":.032,"TubeBrush":.234}.items()}
    parts={o.name:o for o in C.scene.objects if o.type=='MESH'}
    check(set(parts)==set(expected),"alpine mesh names "+str(set(parts)^set(expected)))
    dims={}
    for name,item in parts.items():
        m=item.data
        dims[name]=[round(n,5) for n in item.dimensions]
        check(len(m.uv_layers)>0 and len(m.materials)>0,"uv/material "+name)
        check(all(all(map(isfinite,p.co)) for p in m.vertices),"finite mesh "+name)
        check(all(tri.area>1e-14 for tri in m.loop_triangles),"degenerate triangles "+name)
        height=expected.get(name)
        if height:
            check(abs(item.dimensions.z-height)<.001,"height "+name+" "+str(item.dimensions.z))
        elif name=="SM_Meadow":
            check(len(m.loop_triangles)>12000,"meadow density")
        elif name=="SM_FirStand":
            check(5.<item.dimensions.z<9.,"forest height")
    return dict(dimensions_m=dims,triangles=sum(len(i.data.loop_triangles) for i in parts.values()))


for file,fbx,fn in [('AlpineLab','AlpineLab',audit_alpine),
                    ('ChemistArms_UE5' ,'SK_ChemistArms_UE5',audit_arms),
                    ('LabGlasswareTools_UE5','SM_LabGlasswareAndTools_UE5',audit_props),
                    ('LabBenchInstruments_UE5','SM_LabBenchInstruments_UE5',audit_bench)]:
    for path in (D/(file+'.blend'),E/(fbx+'.fbx')):
        stage=path.name
        reset()
        if path.suffix=='.blend': O.wm.open_mainfile(filepath=str(path))
        else: O.import_scene.fbx(filepath=str(path))
        C.view_layer.update()
        if fn is audit_arms and path.suffix=='.fbx':
            raw=path.read_bytes()
            for key in (b'Normal',b'Tangent',b'Binormal',b'Smoothing'):
                check(b'LayerElement'+key in raw, 'missing FBX '+key.decode())
        report[stage]=fn()
        report[stage]['bytes']=path.stat().st_size
        check(10000<path.stat().st_size<50000000,'size')
lods=report['glass_lod1']={}
base=report['SM_LabGlasswareAndTools_UE5.fbx']
for path in sorted((E/'GlassLOD1').glob('*.fbx')):
    stage=path.name
    reset()
    O.import_scene.fbx(filepath=str(path))
    C.view_layer.update()
    obj,=[o for o in C.scene.objects if o.type=='MESH']
    check(obj.name==path.stem and obj.location.length<1.e-5,'LOD origin '+path.stem)
    check(all(abs(x-y)<.00002 for x,y in zip(obj.dimensions,base['dimensions_m'][obj.name])), 'LOD dimensions '+obj.name)
    check(len(obj.data.uv_layers)>=1+int(obj.name.endswith('LiquidVolume')), 'LOD UV '+obj.name)
    triangles=len(obj.data.loop_triangles)
    check(all(t.area>1.e-14 for t in obj.data.loop_triangles),'LOD triangles '+obj.name)
    if obj.name in base['closeups']:
        check(triangles<.56*base['closeups'][obj.name]['triangles'], 'LOD reduction '+obj.name)
    if obj.name=='SM_Burette_Titration_50ml_Stand':
        ink=next(i for i,m in enumerate(obj.data.materials) if m.name=='MI_PaperLabel_UV')
        marks={round(obj.data.vertices[i].co.z,6) for p in obj.data.polygons if p.material_index==ink for i in p.vertices}
        check(len(marks)==2*501, 'LOD burette graduations')
        for p in obj.data.polygons:
            if p.material_index==ink:
                check(hypot(p.center.x,p.center.y)>.0068,'LOD tick inside bore')
    rings={}
    for vertex in obj.data.vertices:
        x,y,z=vertex.co
        rings.setdefault((round(z,6),round(hypot(x,y),6)),set()).add(round(atan2(y,x),5))
    ring=sorted(max(rings.values(),key=len))
    check(len(ring)==64 and max(np.diff(ring+[ring[0]+2*pi]))<=2*pi/64+.00002,'LOD silhouette '+obj.name)
    lods[obj.name]=dict(triangles=triangles,sides=len(ring))
check(len(lods)==10,'LOD mesh count')
images=list((E/'Textures').glob('*.png'))
check(len(images)==6 and all(tuple(bpy.data.images.load(str(p)).size)==(1024,1024) for p in images),'textures')
report['status']='FAIL' if report['errors'] else 'PASS'
(D/'ue5_art_audit_report.json').write_text(json.dumps(report,indent=2))
print(report['status'],report['errors'],report['SK_ChemistArms_UE5.fbx'])
if report['errors']: raise RuntimeError('Audit failed')


