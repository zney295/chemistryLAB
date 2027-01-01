"""Author the physical equipment and small-volume glassware for the UE lab."""
import sys
from math import cos, pi, sin
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from lab_common import C, D, O, active, mat, mesh, reset, save, unwrap

reset()
steel = mat("StainlessBrushed", (.46, .53, .56), .85, .26)
body = mat("Graphite", (.045, .062, .076))
trim = mat("BluePolymer", (.025, .08, .22))
glass = mat("BorosilicateClear", (.74, .93, 1), 0, .09)
ceramic = mat("Ceramic", (.89, .90, .86))
display = mat("Rubber", (.015, .024, .029))
liquid = mat("Liquid", (.32, .65, .8))
print_ink = mat("PaperLabel", (.89, .91, .87))
pilot = mat("StatusGlow", (.04, .9, .7))


def box(location, size, material, bevel=0):
    O.mesh.primitive_cube_add(size=1, location=[axis * .001 for axis in location])
    part = C.object
    part.dimensions = [axis * .001 for axis in size]
    O.object.transform_apply(location=False, rotation=False, scale=True)
    if bevel:
        beveler = part.modifiers.new("Machined edges", "BEVEL")
        beveler.width = bevel * .001
        beveler.segments = 3
        O.object.modifier_apply(modifier=beveler.name)
    part.data.materials.append(material)
    return part


def turned(profile, material, at=(0, 0, 0), axis="z", sides=64):
    vertices, faces, rows = [], [], []
    for height, radius in profile:
        row = []
        for index in range(sides if radius else 1):
            angle = 2 * pi * index / sides
            offset = (radius * cos(angle), radius * sin(angle), height)
            if axis == "x":
                offset = (offset[2], offset[0], offset[1])
            row.append(len(vertices))
            vertices.append(tuple((origin + delta) * .001 for origin, delta in zip(at, offset)))
        rows.append(row)
    for lower, upper in zip(rows, rows[1:]):
        for index in range(sides):
            loop = [ring[i % len(ring)] for ring, i in
                    ((lower, index), (lower, index+1), (upper, index+1), (upper, index))]
            faces.append(list(dict.fromkeys(loop)))
    result = mesh("Turned part", vertices, faces, [material], [0] * len(faces))
    for face in result.data.polygons:
        face.use_smooth = abs(face.normal.z if axis == "z" else face.normal.x) < .995
    return result


def disc(radius, thickness, at, material, axis="z", sides=64):
    return turned([(0, 0), (0, radius-1), (1, radius),
                   (thickness-1, radius), (thickness, radius-1), (thickness, 0)],
                  material, at, axis, sides)


def assemble(name, parts, hull=None):
    active(parts[0])
    for part in parts:
        part.select_set(True)
    if len(parts) > 1:
        O.object.join()
    obj = C.object
    O.object.transform_apply(location=True, rotation=True, scale=True)
    obj.name = obj.data.name = "SM_" + name
    unwrap(obj)
    if hull:
        position, size = hull
        collider = box(position, size, body)
        O.object.transform_apply(location=True, rotation=True, scale=True)
        collider.name = collider.data.name = f"UCX_{obj.name}_00"
        collider.parent = obj
        collider.display_type = "WIRE"
        collider.hide_render = True
    return obj


hotplate = assemble("MagneticHotplate", [
    box((0, 0, 3), (197, 183, 6), display, 2),
    box((0, 0, 21), (218, 202, 34), body, 5),
    box((4, 0, 37), (205, 194, 12), steel, 4),
    disc(68, 8, (11, 0, 42), ceramic),
    box((-109, -22, 22), (3, 70, 14), display, 1),
    disc(10, 9, (-115, 37, 21), trim, "x", 24),
    disc(10, 9, (-115, 65, 21), trim, "x", 24),
    *[box((x, 101, 16), (3, 1.4, 9), display, .4) for x in range(31, 82, 7)],
], ((0, 0, 22), (218, 194, 44)))
scale = assemble("AnalyticalScale", [
    box((0, 0, 3), (159, 143, 6), display, 2),
    box((0, 0, 17), (179, 160, 27), body, 4),
    box((0, 0, 30), (173, 156, 5), trim, 2),
    disc(55, 8, (0, 0, 34), steel),
    box((-89, 0, 18), (3, 61, 13), display, 1),
    box((-85, 43, 30), (13, 20, 4), ceramic, 1),
], ((0, 0, 21), (176, 156, 42)))
boat = assemble("WeighingBoat", [turned([
    (0, 0), (0, 18), (1.2, 20), (6, 28), (6, 26.5), (2.2, 19), (2.2, 0),
], ceramic, sides=16)], ((0, 0, 3), (45, 45, 6)))
powder = assemble("WeighingBoatPowder", [
    turned([(0, 0), (0, 13), (1, 12), (2, 9), (3.2, 3), (3.4, 0)], print_ink, sides=24),
])
light = assemble("BenchPilot", [disc(2.5, 2.4, (0, 0, 0), pilot, "x", 16)])
bar = assemble("MagneticStirBar", [box((0, 0, 1.7), (24, 3.4, 3.4), ceramic, 1.4)])

tube_centers = (-48, -16, 16, 48)
collar = box((0, 0, 45), (44, 144, 6), trim, 2)
for center in tube_centers:
    O.mesh.primitive_cylinder_add(vertices=32, radius=.0101, depth=.02, location=(0, center*.001, .045))
    cutter = C.object
    active(collar)
    hole = collar.modifiers.new("Tube aperture", "BOOLEAN")
    hole.operation = "DIFFERENCE"
    hole.object = cutter
    O.object.modifier_apply(modifier=hole.name)
    O.object.select_all(action="DESELECT")
    cutter.select_set(True)
    O.object.delete()
rack = assemble("TestTubeRack", [
    box((0, 0, 4), (54, 155, 8), body, 2),
    collar,
    *[box((0, side * 68, 24), (39, 6, 36), trim, 1) for side in (-1, 1)],
    *[disc(11, 3, (0, center, 8), display, sides=24) for center in tube_centers],
], ((0, 0, 4), (54, 155, 8)))
tube = assemble("TestTube20", [
    turned([(0, 0), (1.3, 4.6), (3.5, 7.2), (6.8, 8.6), (9.5, 9.1), (126, 9.1),
            (127.7, 9.8), (129.5, 9.8), (130, 9), (129.2, 8.15),
            (9.5, 8.15), (6.8, 7.7), (3.5, 5.7), (1.5, 0)], glass),
    *[box((-9.1, 0, z), (.18, width, .38), print_ink)
      for z, width in ((33, 4), (57, 6), (81, 4), (105, 6))],
], ((0, 0, 64.5), (17, 17, 129)))
tube_liquid = assemble("TestTube20_LiquidVolume", [
    turned([(0, 0), (1.3, 4.8), (4.8, 7.6), (8, 8.23), (96, 8.23), (96, 0)], liquid),
])
tube_sediment = assemble("TestTube20_Sediment", [disc(7.4, 9, (0, 0, 0), ceramic)])
beaker_liquid = assemble("Beaker250_LiquidVolume", [
    turned([(0, 0), (0, 33.1), (72.6, 33.1), (72.6, 0)], liquid),
])
beaker_sediment = assemble("Beaker250_Sediment", [disc(32.5, 16, (0, 0, 0), ceramic)])

# Up-facing disk, quadratic capillary rise over the last 6% of the radius.
cap = assemble("Meniscus", [turned([(1.2 * (i/8)**2, 47 + 3*i/8)
                                     for i in range(8, -1, -1)] + [(0, 0)], liquid, sides=96)])
for loop in cap.data.loops:
    pt = cap.data.vertices[loop.vertex_index].co
    cap.data.uv_layers.active.data[loop.index].uv = (.5 + pt.x*10, .5 + pt.y*10)

save("LabBenchInstruments_UE5", "SM_LabBenchInstruments_UE5", smoothing="FACE")
layout = {
    hotplate: (0, 0, 0), bar: (.011, 0, .053), light: (-.116, .01, .022),
    scale: (0, .23, 0), boat: (0, .23, .042), powder: (0, .23, .0443),
    rack: (0, .44, 0), tube: (0, .392, .011),
    tube_liquid: (0, .392, .013), tube_sediment: (0, .424, .013),
    beaker_liquid: (0, .64, 0), beaker_sediment: (0, .74, 0),
}
for obj, location in layout.items():
    obj.location = location
O.wm.save_mainfile()
