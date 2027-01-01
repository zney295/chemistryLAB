"""Blender background review of close-up silhouettes and label UVs, independent of UE."""
from pathlib import Path
import bpy
from mathutils import Vector

root = Path(__file__).resolve().parent
out = root.parent / "Reports" / "Closeups"
out.mkdir(parents=True, exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=str(root / "LabGlasswareTools_UE5.blend"))
scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.cycles.samples = 32
scene.cycles.use_denoising = True
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = "PNG"
scene.world = bpy.data.worlds.new("Studio")
scene.world.color = (.11, .14, .19)
bottle = scene.objects["SM_Bottle_ClearReagent_250ml"]
beaker = scene.objects["SM_Beaker_Griffin_250ml"]
for obj in scene.objects:
    obj.hide_render = obj not in (bottle, beaker)
ink = bpy.data.materials["MI_PaperLabel_UV"].node_tree
print_node = ink.nodes.new("ShaderNodeTexImage")
print_node.image = bpy.data.images.load(str(root / "Exports/Labels/T_Label_copper-sulfate.png"))
ink.links.new(print_node.outputs[0], ink.nodes["Principled BSDF"].inputs["Base Color"])
beaker.data.materials[beaker.data.materials.find("MI_PaperLabel_UV")] = bpy.data.materials["MI_HDPE_Translucent"]
bottle.location = (0, 0, 0)
beaker.location = (.084, .01, 0)
bpy.ops.mesh.primitive_plane_add(size=4, location=(0,0,-.0001))
floor = bpy.data.materials.new("Slate")
floor.diffuse_color = (.07,.09,.12,1)
bpy.context.object.data.materials.append(floor)
for pos, width, power in [((-.12,-.15,.14),.045,.55),((.18,.08,.15),.07,1.2),((.06,-.18,.26),.15,.6)]:
    bpy.ops.object.light_add(type="AREA", location=pos)
    lamp = bpy.context.object
    lamp.rotation_euler = (Vector((.035,0,.07))-lamp.location).to_track_quat("-Z","Y").to_euler()
    lamp.data.shape = "RECTANGLE"
    lamp.data.size = width
    lamp.data.size_y = .23
    lamp.data.energy = power
bpy.ops.object.camera_add()
cam = scene.camera = bpy.context.object
cam.data.clip_start = .001
cam.data.lens = 72
for name, target, offset, width, height in [
        ("Print", (0,-.028,.048), (.024,-.092,.01), 1200,1000),
        ("Lip", (0,0,.111), (.043,-.137,.055), 1280,1080),
        ("Glass", (.04,0,.066), (.03,-.38,.10), 1600,1400)]:
    cam.location = Vector(target)+Vector(offset)
    cam.rotation_euler = (-Vector(offset)).to_track_quat("-Z","Y").to_euler()
    scene.render.resolution_x, scene.render.resolution_y = width,height
    scene.render.filepath = str(out / (name+".png"))
    bpy.ops.render.render(write_still=True)
