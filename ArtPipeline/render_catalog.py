"""Blender 5.2: orthographic portraits of the actual instruments and shop wearables."""
from pathlib import Path
import json
import sys
import bpy
from mathutils import Vector as V
from math import radians

root = Path(__file__).resolve().parent
out = root / "Exports" / "Catalog"
out.mkdir(exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 20
scene.cycles.use_denoising = True
scene.render.resolution_x = scene.render.resolution_y = 512
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = 'PNG'
scene.render.image_settings.color_mode = 'RGBA'
scene.render.film_transparent = True
scene.render.dither_intensity = 0
scene.world = bpy.data.worlds.new('Softbox')
scene.world.color = (.36, .42, .53)
scene.view_settings.view_transform = 'AgX'
scene.view_settings.look = 'AgX - Medium High Contrast'
bpy.ops.object.camera_add()
camera = scene.camera = bpy.context.object
camera.data.type = 'ORTHO'
camera.data.clip_start = .001
for pos, size, power in [((-.45,-.53,.65), .66, 14), ((.56,.25,.38), .36, 11), ((-.2,.65,.2),.30,4)]:
    bpy.ops.object.light_add(type='AREA', location=pos)
    light = bpy.context.object
    light.rotation_euler = (-V(pos)).to_track_quat('-Z','Y').to_euler()
    light.data.shape = 'DISK'
    light.data.size, light.data.energy = size, power

def material(name, rgb, metal=0., gloss=.3):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    bs = m.node_tree.nodes.get('Principled BSDF')
    bs.inputs['Base Color'].default_value = (*rgb,1)
    bs.inputs['Metallic'].default_value = metal
    bs.inputs['Roughness'].default_value = gloss
    return m

chalk = material('Porcelain',(.78,.82,.86))
steel = material('Titanium',(.46,.51,.56),.83,.24)
dark = material('Ink',(.016,.028,.046))
blue = material('Cobalt',(.012,.094,.55))
teal = material('Enamel',(.005,.39,.44))
glass = material('Frost',(.32,.68,.82),.35,.13)
glass.node_tree.nodes.get('Principled BSDF').inputs['Transmission Weight'].default_value=.48
sources = {}
for stem, names in [('AlpineLab','TransferPipette Colorimeter Mortar Pestle Distiller Pullout FilterFunnel Thermometer GlassRod'),
                    ('LabBenchInstruments_UE5','MagneticHotplate AnalyticalScale TestTubeRack TestTube20'),
                    ('LabGlasswareTools_UE5','Bottle_ClearReagent_250ml Jar_WideMouthPowder_200g Cap_GL45_BlueScrew Cap_WideRibbed Flask_Erlenmeyer_250ml Burette_Titration_50ml_Stand Burette_StopcockValve Appliance_BunsenBurner Appliance_DigitalPhProbe')]:
    with bpy.data.libraries.load(str(root / (stem+'.blend'))) as (src,dst):
        dst.objects = ['SM_'+key for key in names.split()]
    for obj in dst.objects:
        sources[obj.name[3:]] = obj

parts = []
def model(name, pos=(0,0,0), rot=(0,0,0), label=None):
    obj = sources[name].copy()
    obj.data = obj.data.copy()
    scene.collection.objects.link(obj)
    obj.parent = None
    obj.location = pos
    obj.rotation_euler = tuple(map(radians,rot))
    for slot in obj.material_slots:
        key=slot.name
        slot.material = next((mat for tag,mat in [('Borosilicate',glass),('Steel',steel),('Stainless',steel),
            ('Blue',blue),('Teal',teal),('Graphite',dark),('Rubber',dark)] if tag in key),chalk)
        if 'PaperLabel' in key and label:
            m=material(label,(1,1,1))
            tex=m.node_tree.nodes.new('ShaderNodeTexImage')
            tex.image=bpy.data.images.load(str(root/'Exports'/'Labels'/f'T_Label_{label}.png'))
            m.node_tree.links.new(tex.outputs[0],m.node_tree.nodes.get('Principled BSDF').inputs[0])
            slot.material=m
        if name.startswith('Cap'): slot.material=blue
    parts.append(obj)

def shape(pos, dims, mat, radius=3, angle=0, round_part=False):
    if round_part:
        bpy.ops.mesh.primitive_cylinder_add(vertices=48,radius=.5,depth=1)
    else:
        bpy.ops.mesh.primitive_cube_add(size=1)
    obj=bpy.context.object
    obj.dimensions=V(dims)*.001
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    obj.location=V(pos)*.001
    obj.rotation_euler.y=radians(angle)
    obj.data.materials.append(mat)
    bevel=obj.modifiers.new('Chamfer','BEVEL')
    bevel.width=min(radius,min(dims)*.46)*.001
    bevel.segments=5
    parts.append(obj)

# Composite the product over the live Slate card, retaining antialiased edges.
def render(name, eye=(.46,-1,.45)):
    if '--' not in sys.argv or name in sys.argv[sys.argv.index('--')+1:]:
        bpy.context.view_layer.update()
        vertices=[o.matrix_world @ v.co for o in parts for v in o.data.vertices]
        camera.rotation_euler=(-V(eye)).to_track_quat('-Z','Y').to_euler()
        inv=camera.rotation_euler.to_matrix().inverted()
        coords=list(zip(*(inv @ v for v in vertices)))
        center=V([(max(a)+min(a))/2 for a in coords])
        camera.location=inv.inverted() @ (center+V((0,0,1.5)))
        camera.data.ortho_scale=max(max(a)-min(a) for a in coords[:2])/.78
        scene.render.filepath=str(out/('Product_'+name+'.png'))
        bpy.ops.render.render(write_still=True)
    for obj in parts: bpy.data.objects.remove(obj,do_unlink=True)
    parts.clear()

for name,source in [('Hotplate','MagneticHotplate'),('AnalyticalScale','AnalyticalScale'),('Colorimeter','Colorimeter'),('Distiller','Distiller')]:
    model(source)
    render(name,(-1,-.65,.8) if name!='Distiller' else (-.32,-1,.44))
model('TestTubeRack')
for y in (-.048, -.016, .016, .048):
    model('TestTube20',(0,y,.011))
render('Rack',(-1,-.46,.49))
model('Appliance_DigitalPhProbe')
render('PhProbe',(-.4,-1,.94))
model('Thermometer',(-.01,0,0),(0,22,0))
model('GlassRod',(.028,0,0),(0,22,0))
render('Thermometer',(-1,-.58,.48))
model('Appliance_BunsenBurner')
render('Burner',(.47,-1,.38))
model('TransferPipette',rot=(0,42,0))
render('TransferPipette')
model('Mortar')
model('Pestle',(0,0,.025),(0,23,0))
render('Mortar')
catalog = {r['id']: r['container'] for r in json.loads((root.parent/'ChemSimCore/data/reagents.json').read_text('utf-8-sig'))}

def stock(key, x=0, y=0):
    body, cap, height = {
        'powder': ('Jar_WideMouthPowder_200g', 'Cap_WideRibbed', .108),
        'clear': ('Bottle_ClearReagent_250ml', 'Cap_GL45_BlueScrew', .132),
    }[catalog[key]]
    model(body, (x,y,0), label=key)
    model(cap, (x,y,height))

for key in ['potassium-iodide','sodium-hydroxide','ammonia','lithium-chloride','calcium-chloride','glucose','water']:
    stock(key)
    render(key.replace('-','_'),(.12,-1,.22))
# Geological specimens on the same studio sweep as the rest of the cabinet.
import random
rng=random.Random(71)
for key,rgb in {
    "calcite":(.73,.69,.55),"quartz":(.75,.82,.9),"pyrite":(.67,.48,.16),
    "malachite":(.018,.46,.21),"hematite":(.25,.075,.036),"native_sulfur":(.96,.68,.012),
    "activated_carbon":(.022,.024,.027),"halite":(.99,.67,.55),"baking_soda":(.87,.88,.90),
    "eggshell":(.85,.62,.37)}.items():
    model('Jar_WideMouthPowder_200g',(.013,.012,0),label=key.replace('_','-'))
    model('Cap_WideRibbed',(.013,.012,.108))
    for i in range(13):
        size=rng.uniform(.006,.019)
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=1 if key!='malachite' else 2,radius=size)
        piece=bpy.context.object
        piece.location=(rng.uniform(-.070,.008),rng.uniform(-.072,-.038),size*.55)
        piece.scale=(1,.77,.15 if key=='eggshell' else .71)
        piece.rotation_euler.z=rng.random()*6.28
        if key=='quartz': piece.scale.z=1.6
        piece.data.materials.append(material(key,tuple(x*rng.uniform(.61,1.06) for x in rgb),.79 if key in ('pyrite','hematite') else .06))
        parts.append(piece)
    render(key,(.19,-1,.42))
model('Bottle_ClearReagent_250ml',label='vinegar')
model('Cap_GL45_BlueScrew',(0,0,.132))
render('vinegar',(.12,-1,.22))
gold=material("Brass",(.79,.48,.11),.7,.26)
for item in ("ticket","permanent"):
    shape((0,0,0),(134,6,84),gold if item=="permanent" else steel)
    shape((0,-3.6,0),(130,2,80),dark)
    shape((-44,-5,0),(19,1,80),teal if item=="ticket" else gold)
    for z in (-19,-12,17): shape((14,-5,z),(62,2,3),steel if z<0 else gold)
    shape((11,-5,5),(22,3,11),gold,2)
    render(item,(.42,-1,.62))
# The portraits use the same containers and labels as the supply cabinet.
for pack, keys in {
    "redox_kit": ("sodium-thiosulfate", "potassium-dichromate"),
    "complex_kit": ("iron-iii-chloride", "potassium-thiocyanate"),
    "organic_kit": ("phenol", "hexane"),
}.items():
    for i, key in enumerate(keys):
        stock(key, (i-.5)*.084, (.5-i)*.035)
    render(pack,(.12,-1,.22))
model('Flask_Erlenmeyer_250ml')
render('Flask')
model('Pullout')
render('Drawer',(1,-.8,.92))
model('FilterFunnel')
render('FilterFunnel',(.72,-1,.78))
model('Burette_Titration_50ml_Stand')
model('Burette_StopcockValve',(0,0,.087))
render('Burette',(.58,-1,.46))
# The desk terminal uses the very same chart as its in-room display.
shape((0,0,4),(108,70,8),dark)
shape((0,0,64),(14,9,124),steel)
shape((0,0,141),(252,14,152),dark,6)
bpy.ops.mesh.primitive_plane_add(size=1,location=(0,-.0072,.141),rotation=(radians(90),0,0))
panel=bpy.context.object
panel.scale=(.24,.14,1)
chart=material('Analysis',(1,1,1))
tex=chart.node_tree.nodes.new('ShaderNodeTexImage')
tex.image=bpy.data.images.load(str(root/'External/ModernLab/AnalysisScreen_Albedo.png'))
bs=chart.node_tree.nodes.get('Principled BSDF')
chart.node_tree.links.new(tex.outputs[0],bs.inputs['Base Color'])
chart.node_tree.links.new(tex.outputs[0],bs.inputs['Emission Color'])
bs.inputs['Emission Strength'].default_value=1.45
panel.data.materials.append(chart)
parts.append(panel)
render('Terminal',(.5,-1,.32))
# Catalog-only illustrations, in mm. Keep the palette of the in-game kit.
shape((0,0,7),(98,140,14),dark,6)
shape((0,0,16),(94,132,12),chalk)
shape((0,42,75),(34,34,122),chalk,9)
shape((0,17,132),(40,82,36),chalk,8)
shape((0,-18,59),(103,85,8),dark)
for x in [-14,0,14]:
    shape((x,-20,101),(12,12,30),steel,1,-x,True)
    shape((x,-20,94),(13,13,5),teal,1,-x,True)
for x in [-13,13]:
    shape((x,-22,166),(21,21,47),dark,2,0,True)
    shape((x,-22,184),(25,25,12),teal,2,0,True)
shape((0,-18,38),(32,32,31),steel,2,0,True)
render('Microscope',(.95,-1,.45))
shape((0,0,80),(88,43,155),chalk,12)
shape((0,-21,63),(2,2,104),steel)
for side in (-1,1):
    shape((side*55,0,106),(29,38,102),chalk,11,-side*17)
    shape((side*69,0,57),(25,33,9),teal,3,-side*17)
    shape((side*14,-22,139),(20,6,45),teal,2,side*25)
    shape((side*23,-22,50),(29,4,29),chalk,2)
for z in range(31,120,20): shape((6,-24,z),(4,4,4),dark,2)
render('Coat',(.44,-1,.22))
for s in (-1,1):
    x=s*34
    shape((x,0,46),(48,19,55),blue,9)
    shape((x,0,16),(42,22,22),blue,8)
    shape((x,0,6),(45,23,7),teal)
    for i,h in enumerate([34,44,48,41]):
        shape((x+s*(i-1.5)*12,0,67+h/2),(11,14,h),blue,5)
    shape((x-s*26,-5,53),(15,16,42),blue,7,-s*29)
render('Gloves',(.2,-1,.36))
for s in (-1,1):
    shape((s*38,0,66),(54,60,115),dark,14)
    shape((s*38,0,120),(58,62,16),teal,5)
    shape((s*38,-24,26),(59,110,44),dark,19)
    shape((s*38,-24,6),(61,112,12),teal,6)
render('Boots')
for s in (-1,1):
    shape((s*38,0,0),(73,18,56),teal,9)
    shape((s*38,-9,0),(62,13,44),glass,6)
    shape((s*70,47,10),(9,105,18),dark,4)
shape((0,0,7),(30,14,14),teal)
shape((0,92,10),(140,12,18),dark)
render('Goggles')
shape((0,0,5),(82,53,91),dark,26)
shape((0,-23,-10),(42,21,48),teal,10)
for z in range(-22,7,7): shape((0,-34,z),(26,2,3),dark)
for s in (-1,1):
    shape((s*46,-15,-10),(47,52,62),chalk,16,s*25)
    shape((s*48,-40,-10),(37,8,50),blue,4,s*25)
    shape((s*35,26,17),(7,90,13),teal)
render('Respirator')
