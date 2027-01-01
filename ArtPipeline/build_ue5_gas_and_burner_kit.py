"""Blender 5.2: build and round-trip the static gas collection and burner kit.

Run with blender -b --python-exit-code 1 --python build_ue5_gas_and_burner_kit.py.
All profiles and attachment coordinates below are millimetres. Mesh vertices,
object locations and the FBX audit use metres. No other asset pack is loaded.
"""
from math import cos, pi, radians, sin, tau
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree


ROOT = Path(__file__).resolve().parent
FBX = ROOT / "Exports" / "SM_LabRealismKit_UE5.fbx"
MM = 0.001
LAMP = "SM_Tool_AlcoholLamp"
SNUFFER = "SM_Cap_AlcoholSnuffer"
CLAMP = "SM_Tool_TestTubeClamp"
STOPPER = "SM_Stopper_DeliveryTube"
TROUGH = "SM_Station_PneumaticTrough"
WATER = "SM_Trough_WaterVolume"
JAR = "SM_Vessel_GasJar"
PLATE = "SM_Cap_GlassPlate"
GAS = "SM_GasJar_GasVolume"
GLASS = "BorosilicateClear"
SIZES = {
    LAMP: (76, 76, 105), SNUFFER: (32, 32, 38), CLAMP: (165, 32, 16),
    STOPPER: (244, 36, 183), TROUGH: (260, 160, 110), WATER: (247, 147, 102),
    JAR: (68, 68, 180), PLATE: (80, 80, 3), GAS: (59, 59, 172),
}
SLOTS = {
    LAMP: (GLASS, "BrassCollar", "CottonWick", "AlcoholFuel"),
    SNUFFER: (GLASS,), CLAMP: ("WoodClamp", "BrushedBrass"),
    STOPPER: ("RubberStopper", GLASS), TROUGH: (GLASS, "GlazedPorcelain"),
    WATER: ("Liquid",), JAR: (GLASS, "GroundGlass"), PLATE: (GLASS,), GAS: ("Liquid",),
}
SOCKETS = {
    LAMP: {"flame": (0, 0, 105), "cap": (0, 0, 80)},
    CLAMP: {"tube": (70.5, 0, 8)},
    STOPPER: {"outlet": (222, 0, 18)},
}
MOUNTS = {SNUFFER: (LAMP, 80), WATER: (TROUGH, 6.5), PLATE: (JAR, 180), GAS: (JAR, 6.5)}


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.context.preferences.filepaths.file_preview_type = 'NONE'
    units = bpy.context.scene.unit_settings
    units.system = 'METRIC'
    units.scale_length = 1.0


def material(name, rgb, roughness, metal=0, ior=None):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*rgb, 1)
    mat.roughness = roughness
    mat.metallic = metal
    inputs = mat.node_tree.nodes.get("Principled BSDF").inputs
    inputs["Base Color"].default_value = mat.diffuse_color
    inputs["Roughness"].default_value = roughness
    inputs["Metallic"].default_value = metal
    if ior:
        inputs["Transmission Weight"].default_value = .98
        inputs["IOR"].default_value = ior


def materials():
    material(GLASS, (.91, .98, 1), .07, ior=1.47)
    material("GroundGlass", (.83, .92, .95), .42, ior=1.47)
    material("BrassCollar", (.78, .45, .13), .24, .91)
    material("CottonWick", (.87, .76, .55), .85)
    material("AlcoholFuel", (.80, .94, 1), .06, ior=1.36)
    material("WoodClamp", (.56, .25, .085), .44)
    material("BrushedBrass", (.67, .39, .14), .31, .88)
    material("RubberStopper", (.015, .018, .023), .61)
    material("GlazedPorcelain", (.91, .89, .81), .21)
    material("Liquid", (.67, .89, .99), .055, ior=1.333)


def link(name, data=None, parent=None, at=(0, 0, 0)):
    obj = bpy.data.objects.new(name, data)
    bpy.context.collection.objects.link(obj)
    obj.parent = parent
    obj.location = Vector(at) * MM
    return obj


def unwrap(obj):
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(angle_limit=.96, margin_method='ADD', island_margin=.002)
    bpy.ops.object.mode_set(mode='OBJECT')
    mesh = obj.data
    mesh.uv_layers.active.name = "UVMap"
    if obj.name in (WATER, GAS):
        # UV1.x spans the vessel. UV1.y is the fill coordinate, independent of UV0 seams.
        w, _, h = SIZES[obj.name]
        uv = mesh.uv_layers.new(name="Meniscus", do_init=False)
        for loop in mesh.loops:
            x, _, z = mesh.vertices[loop.vertex_index].co / MM
            uv.data[loop.index].uv = (max(0, min(1, .5 + x / w)), max(0, min(1, z / h)))
        mesh.uv_layers.active_index = 0


def circle(z, r, count, center=(0, 0), flutes=0):
    if not r:
        return [(*center, z)]
    row = []
    for i in range(count):
        a = i * tau / count
        radius = r - (i % 2) * flutes
        row.append((center[0] + radius*cos(a), center[1] + radius*sin(a), z))
    return row


def rounded_rect(z, x, y, r):
    # Half extents. Matching angular samples keep all offset corners concentric.
    row = []
    for j, (sx, sy) in enumerate(((1, 1), (-1, 1), (-1, -1), (1, -1))):
        for k in range(9):
            a = (j + k/8) * pi/2
            row.append((sx*(x-r) + r*cos(a), sy*(y-r) + r*sin(a), z))
    return row


class Part:
    def __init__(self, name):
        self.name = name
        self.points, self.faces, self.slots = [], [], []

    def loft(self, rows, slot=0, *, loop=False, caps=False):
        rings = []
        for row in rows:
            rings.append(list(range(len(self.points), len(self.points) + len(row))))
            self.points.extend(row)
        if loop:
            rings.append(rings[0])
        for k, (a, b) in enumerate(zip(rings, rings[1:])):
            for i in range(max(len(a), len(b))):
                # A single vertex at a pole gives a fan without collapsed quads.
                face = (a[(i-1) % len(a)], a[i % len(a)], b[i % len(b)], b[(i-1) % len(b)])
                self.faces.append(tuple(dict.fromkeys(face)))
                self.slots.append(slot(k) if callable(slot) else slot)
        if caps:
            self.faces.extend([rings[0][::-1], rings[-1]])
            self.slots.extend([slot, slot])

    def turn(self, profile, slot=0, *, n=64, center=(0, 0), loop=False, flutes=0):
        max_r = max(r for z, r in profile)
        self.loft([circle(z, r, n, center, flutes if r == max_r else 0)
                   for z, r in profile], slot, loop=loop)

    def rect(self, profile):
        rows = [rounded_rect(*p) for p in profile]
        self.loft([[(0, 0, profile[0][0])], *rows, [(0, 0, profile[-1][0])]])

    def finish(self, at=(0, 0, 0), bevel=0):
        mesh = bpy.data.meshes.new(self.name)
        mesh.from_pydata([Vector(p)*MM for p in self.points], [], self.faces)
        for key in SLOTS[self.name]:
            mesh.materials.append(bpy.data.materials[key])
        for face, slot in zip(mesh.polygons, self.slots):
            face.material_index = slot
        bm = bmesh.new()
        bm.from_mesh(mesh)
        bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
        bm.normal_update()
        if bevel:
            edges = [e for e in bm.edges if e.link_faces[0].material_index == 0
                     and e.calc_face_angle() > radians(35)]
            bmesh.ops.bevel(bm, geom=edges, offset=bevel*MM, segments=3, profile=.5)
            # Remove coplanar bevel subdivisions before triangulating the concave jaws.
            bmesh.ops.dissolve_limit(bm, angle_limit=radians(.25),
                                     verts=list(bm.verts), edges=list(bm.edges))
            bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4])
            bm.normal_update()
        for f in bm.faces:
            f.smooth = abs(f.normal.z) < .99999
        for e in bm.edges:
            e.smooth = e.calc_face_angle() < radians(44)
        bm.to_mesh(mesh)
        bm.free()
        mesh.update()
        parent = None
        if self.name in MOUNTS:
            owner, z = MOUNTS[self.name]
            parent, at = bpy.data.objects[owner], (0, 0, z)
        obj = link(self.name, mesh, parent, at)
        unwrap(obj)
        for suffix, point in SOCKETS.get(self.name, {}).items():
            socket = link(f"SOCKET_{self.name}_{suffix}", parent=obj, at=point)
            socket.empty_display_size = .005
        return obj


def collision(owner, cloud):
    """One low-resolution convex proxy, independent of the render tessellation."""
    name = f"UCX_{owner.name}_00"
    bm = bmesh.new()
    for p in cloud:
        bm.verts.new(Vector(p)*MM)
    bmesh.ops.convex_hull(bm, input=list(bm.verts))
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context='VERTS')
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
    data = bpy.data.meshes.new(name)
    bm.to_mesh(data)
    bm.free()
    hull = link(name, data, owner)
    hull.display_type = 'WIRE'
    hull.hide_render = True
    unwrap(hull)
    hull.hide_set(True)


def circular_proxy(owner, profile):
    # Circumscribe the round sections with sixteen tangent planes.
    points = []
    for z, radius in profile:
        for i in range(16):
            a = (i + .5)*tau/16
            r = radius/cos(pi/16)
            points.append((r*cos(a), r*sin(a), z))
    collision(owner, points)


def box_proxy(owner):
    w, d, h = SIZES[owner.name]
    collision(owner, [(x, y, z) for x in (-w/2, w/2) for y in (-d/2, d/2) for z in (0, h)])


def burner():
    lamp = Part(LAMP)
    # Recessed foot, rounded reservoir, rolled shoulder and open neck.
    lamp.turn([(1.2, 0), (1.2, 20), (0, 25), (0, 28), (.7, 30), (3, 32),
               (7, 34.5), (14, 36.7), (22, 37.8), (30, 38), (38, 37.4),
               (45, 35.8), (51, 33), (56, 29), (60, 24), (64, 17),
               (66, 15), (68, 14), (71, 14), (72, 15), (74, 15), (75, 14),
               (75, 11.5), (67, 11.5), (64, 13), (62, 16), (58, 23),
               (54, 27.5), (49, 31), (44, 33.5), (38, 35), (30, 35.6),
               (22, 35.4), (14, 34.3), (8, 32), (5, 29), (4, 25), (4, 0)])
    # Knurled flange supports the bell. The locating step has 0.25 mm radial play.
    lamp.turn([(69, 3.2), (69, 11.3), (75, 11.3), (75, 15.6), (75.6, 16.5),
               (79.4, 16.5), (80, 15.7), (80, 13.25), (83, 13.25), (84, 12.5),
               (84, 8), (85, 6), (87, 5), (95, 5), (95.6, 5.5), (97, 5.5),
               (97.5, 5), (97.5, 3.2)], 1, n=96, loop=True, flutes=.52)
    # A twisted, six-lobed cotton cord continues into the fuel.
    wick = []
    for z, r in [(9, 3), (96, 3)] + [(97+i*.5, 3.02) for i in range(16)] + [(105, 2.7)]:
        ring = []
        for i in range(36):
            a = i*tau/36
            radius = r + .13*cos(6*a - z*1.7)
            ring.append((radius*cos(a), radius*sin(a), z))
        wick.append(ring)
    lamp.loft(wick, 2, caps=True)
    lamp.turn([(4.3, 0), (4.3, 25), (5.3, 28.8), (8.2, 31.8), (14, 34),
               (22, 35.1), (30, 35.3), (37, 34.7), (36.4, 34), (36, 32), (36, 0)], 3)
    circular_proxy(lamp.finish((-245, 15, 0)),
                   [(0, 32), (14, 38), (40, 38), (57, 31), (80, 17), (105, 4)])

    cap = Part(SNUFFER)
    cap.turn([(31, 0), (30, 7), (28, 10), (25, 12), (22, 12.6), (6, 13), (4, 13.5),
              (0, 13.5), (0, 15.3), (.7, 16), (3, 16), (4, 15.5), (5, 15),
              (22, 14.6), (25, 14.1), (28, 13), (30, 11.5), (32, 8.5),
              (33, 5), (34, 4.8), (35, 6), (37, 6), (38, 5), (38, 0)])
    circular_proxy(cap.finish(), [(0, 16), (24, 16), (32, 12), (38, 6)])


def clamp():
    tool = Part(CLAMP)
    # Long handles narrow at the pivot. The paired recesses clear a 20 mm tube.
    side = [(-82.5, 8), (-80, 7), (-69, 6.8), (-42, 6.2), (9, 4.8),
            (14, 5.6), (20, 6), (26, 5.6), (32, 3), (54, 2), (59.4, 2)]
    for i in range(25):
        a = radians(166 - 152*i/24)
        side.append((70.5 + 10.1*cos(a), 10.1*sin(a)))
    side.extend([(82.5, 2.45), (82.5, 9), (80, 12.5), (76, 15), (71, 16),
                 (65, 15.5), (57, 14), (39, 12.6), (22, 13), (0, 13.5),
                 (-40, 15), (-69, 16), (-78, 15), (-82.5, 13)])
    for sign in (-1, 1):
        tool.loft([[(x, sign*y, z) for x, y in side] for z in (.4, 15.6)], caps=True)
        for x, y in ((-65, 11), (44, 7.8)):
            tool.turn([(0, 0), (0, 1.65), (.4, 2), (15.6, 2), (16, 1.65), (16, 0)],
                      1, center=(x, sign*y), n=16)
    # Exposed torsion spring wrapped around a shouldered brass pin.
    tool.turn([(0, 0), (0, 4), (.25, 4.5), (.25, 7.4), (.55, 7.7), (1.45, 7.7),
               (1.75, 7.4), (1.75, 3), (14.25, 3), (14.25, 7.4), (14.55, 7.7),
               (15.45, 7.7), (15.75, 7.4), (15.75, 4.5), (16, 4), (16, 0)],
              1, center=(20, 0), n=32)
    coil = []
    for i in range(111):
        a = -pi/2 + i*tau/20
        coil.append([(20 + (4.6 + .87*cos(t))*cos(a), (4.6 + .87*cos(t))*sin(a),
                      3 + i/11 + .87*sin(t)) for t in (j*tau/10 for j in range(10))])
    for sign, z in ((-1, 3), (1, 13)):
        row = [(-6, sign*(6.2 + .87*cos(j*tau/10)), z + .87*sin(j*tau/10)) for j in range(10)]
        if sign < 0:
            coil.insert(0, row)
        else:
            coil.append(row)
    tool.loft(coil, 1, caps=True)
    box_proxy(tool.finish((-165, -92, 0), bevel=.4))


def delivery():
    stopper = Part(STOPPER)
    # Tapered seating section spans the existing 28 mm bore and 30-34 mm necks.
    stopper.turn([(110, 4.1), (110, 13.3), (111, 13.8), (136, 17.2),
                  (137, 18), (141, 18), (142, 17), (142, 4.1)], loop=True)
    # Centreline in XZ, with tangent angles from +X. A continuous lumen stays
    # open through the plug, both elbows and the upturned outlet under the shelf.
    path = [(0, 98, pi/2), (0, 161, pi/2)]
    for i in range(1, 13):
        a = i*pi/24
        path.append((18 - 18*cos(a), 161 + 18*sin(a), pi/2 - a))
    path.append((112, 179, 0))
    for i in range(1, 13):
        a = i*pi/24
        path.append((112 + 18*sin(a), 161 + 18*cos(a), -a))
    path.append((130, 22, -pi/2))
    for i in range(1, 13):
        a = i*pi/24
        path.append((148 - 18*cos(a), 22 - 18*sin(a), a - pi/2))
    path.append((212, 4, 0))
    for i in range(1, 13):
        a = i*pi/24
        path.append((212 + 10*sin(a), 14 - 10*cos(a), a))
    path.append((222, 18, pi/2))
    rows = []
    for radius, sections in ((4, path), (2.65, reversed(path))):
        for x, z, a in sections:
            rows.append([(x - sin(a)*radius*cos(t), radius*sin(t), z + cos(a)*radius*cos(t))
                         for t in (i*tau/24 for i in range(24))])
    stopper.loft(rows, 1, loop=True)
    # In the assembly the underside sits 3 mm above the trough floor.
    obj = stopper.finish((-160, 35, 8))
    outline = [(-18, 94), (-18, 146), (-5, 183), (122, 183), (135, 172),
               (226, 23), (226, 0), (130, 0)]
    collision(obj, [(x, y, z) for x, z in outline for y in (-18, 18)])


def trough():
    shell = Part(TROUGH)
    shell.rect([(0, 127, 77, 10), (.8, 129, 79, 12), (3, 130, 80, 13),
                (108.8, 130, 80, 13), (110, 128.8, 78.8, 11.8),
                (110, 126.2, 76.2, 9.2), (108.8, 125, 75, 8),
                (7, 125, 75, 8), (5, 123, 73, 6)])
    # Porcelain beehive with a central vent, flat jar seat and a side entry
    # facing the delivery tube. The open sector leaves room for the elbow.
    shell.turn([(34, 32), (34, 41), (35, 42), (41, 42), (42, 41),
                (42, 9), (41, 8), (39, 8), (37, 10), (36, 28)],
               1, loop=True, center=(12, 0))
    wall = [(5, 39), (5, 46), (6.5, 47), (9, 47), (11, 45),
            (30, 41), (34.2, 40.8), (34.2, 33), (29, 34)]
    rows = []
    for i in range(65):
        a = radians(198 + i*324/64)
        rows.append([(12 + r*cos(a), r*sin(a), z) for z, r in wall])
    shell.loft(rows, 1, caps=True)
    box_proxy(shell.finish((50, 35, 0)))

    water = Part(WATER)
    water.rect([(0, 122, 72, 5), (1.5, 123.5, 73.5, 6.5),
                (102, 123.5, 73.5, 6.5), (101.35, 122.8, 72.8, 5.8),
                (101, 121, 71, 4)])
    water.finish()


def jar():
    shell = Part(JAR)
    shell.turn([(1, 0), (1, 23), (0, 27), (0, 30), (.7, 32), (2, 33.4),
                (4, 34), (169, 34), (171, 33.4), (173, 33.4), (174, 34),
                (179.6, 34), (180, 33.6), (180, 31.4), (179.6, 31),
                (7, 31), (5, 29), (5, 0)], lambda k: int(10 <= k <= 13), n=80)
    circular_proxy(shell.finish((250, 35, 0)), [(0, 34), (180, 34)])
    gas = Part(GAS)
    gas.turn([(0, 0), (0, 28), (1.5, 29.5), (172, 29.5),
              (171.4, 29), (171, 27), (171, 0)], n=80)
    gas.finish()
    plate = Part(PLATE)
    plate.rect([(0, 39.5, 39.5, 2.5), (.5, 40, 40, 3),
                (2.5, 40, 40, 3), (3, 39.5, 39.5, 2.5)])
    box_proxy(plate.finish())


def check_surface(obj):
    mesh = obj.data
    mesh.calc_loop_triangles()
    assert all(t.area > 1e-13 for t in mesh.loop_triangles), f"{obj.name} degenerate"
    layers = ["UVMap", "Meniscus"] if obj.name in (WATER, GAS) else ["UVMap"]
    assert list(mesh.uv_layers.keys()) == layers, (obj.name, mesh.uv_layers.keys())
    for layer in mesh.uv_layers:
        coords = np.array([loop.uv[:] for loop in layer.data])
        assert coords.min() >= 0 and coords.max() <= 1, (obj.name, coords.min(), coords.max())
        if layer.name == "Meniscus":
            h = SIZES[obj.name][2]*MM
            assert all(abs(coords[l.index, 1] - mesh.vertices[l.vertex_index].co.z/h) < 1e-5
                       for l in mesh.loops), obj.name
    bm = bmesh.new()
    bm.from_mesh(mesh)
    assert all(v.is_manifold for v in bm.verts), obj.name
    assert all(e.is_contiguous for e in bm.edges), obj.name
    assert bm.calc_volume(signed=True) > 0, obj.name
    # Check each connected shell too, so a large reservoir cannot mask a reversed wick.
    unseen = set(bm.faces)
    shell = {}
    components = 0
    while unseen:
        components += 1
        queue = [unseen.pop()]
        origin = queue[0].verts[0].co
        volume6 = 0
        while queue:
            face = queue.pop()
            shell[face.index] = components
            pts = [v.co - origin for v in face.verts]
            volume6 += sum(pts[0].dot(a.cross(b)) for a, b in zip(pts[1:], pts[2:]))
            for edge in face.edges:
                for neighbor in edge.link_faces:
                    if neighbor in unseen:
                        unseen.remove(neighbor)
                        queue.append(neighbor)
        assert volume6 > 0, (obj.name, components, volume6)
    # Embedded pins can meet wood, but no shell may fold back through itself.
    bm.faces.ensure_lookup_table()
    tree = BVHTree.FromBMesh(bm)
    for a, b in tree.overlap(tree):
        if a < b and shell[a] == shell[b]:
            assert set(bm.faces[a].verts).intersection(bm.faces[b].verts), (obj.name, a, b)
    bm.free()
    if obj.name.startswith("UCX_"):
        assert components == 1 and 4 <= len(mesh.vertices) <= 255, obj.name
        assert obj.parent and obj.name == f"UCX_{obj.parent.name}_00" and obj.location.length < 1e-6
        normals = np.array([p.normal[:] for p in mesh.polygons])
        anchors = np.array([p.center[:] for p in mesh.polygons])
        for part in (obj, obj.parent):
            verts = np.array([v.co[:] for v in part.data.vertices])
            excess = np.max(verts @ normals.T - (anchors*normals).sum(axis=1))
            assert excess < 1e-6, (obj.name, part.name, "convex hull", excess)


def audit():
    bpy.context.view_layer.update()
    objects = bpy.context.scene.objects
    sockets = {f"SOCKET_{key}_{label}": (key, point)
               for key, labels in SOCKETS.items() for label, point in labels.items()}
    hulls = {f"UCX_{key}_00" for key in SIZES if key not in (WATER, GAS)}
    expected = set(SIZES) | hulls | set(sockets)
    assert len(SIZES) == 9 and len(hulls) == 7 and len(sockets) == 4
    assert set(objects.keys()) == expected, set(objects.keys()) ^ expected
    for obj in objects:
        if obj.name in sockets:
            key, point = sockets[obj.name]
            assert obj.type == 'EMPTY' and obj.parent == objects[key], obj.name
            assert (obj.location - Vector(point)*MM).length < 1e-6, obj.name
        else:
            assert obj.type == 'MESH' and (obj.scale - Vector((1, 1, 1))).length < 1e-5, obj.name
            check_surface(obj)
    for key, size in SIZES.items():
        obj = objects[key]
        assert abs(min(v.co.z for v in obj.data.vertices)) < 1e-6, (key, "pivot")
        assert (obj.dimensions - Vector(size)*MM).length < 1e-6, (key, obj.dimensions[:])
        if key in MOUNTS:
            owner, z = MOUNTS[key]
            assert obj.parent == objects[owner] and (obj.location - Vector((0, 0, z*MM))).length < 1e-6
        slots = tuple(m.name for m in obj.data.materials)
        assert slots == SLOTS[key], (key, slots)
        assert {f.material_index for f in obj.data.polygons} == set(range(len(slots))), key
        dims = tuple(round(x*100, 4) for x in obj.dimensions)
        children = [c.name for c in obj.children if c.name in hulls or c.name in sockets]
        print(key, dims, "cm,", len(obj.data.loop_triangles), "tris,", slots, children)


def main():
    reset()
    materials()
    burner()
    clamp()
    delivery()
    trough()
    jar()
    audit()
    bpy.ops.object.select_all(action='DESELECT')
    for area in bpy.context.screen.areas:
        if area.type == 'VIEW_3D':
            view = area.spaces.active
            view.overlay.show_overlays = False
            view.shading.color_type = 'MATERIAL'
            view.clip_start = .001
            view.region_3d.view_location = (0, 0, .075)
            view.region_3d.view_distance = .8
            view.region_3d.view_rotation = Vector((.25, -1, .6)).to_track_quat('Z', 'Y')
    FBX.parent.mkdir(exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT / "LabRealismKit_UE5.blend"))
    result = bpy.ops.export_scene.fbx(
        filepath=str(FBX), axis_forward='-Z', axis_up='Y', apply_unit_scale=True,
        apply_scale_options='FBX_SCALE_ALL', add_leaf_bones=False, bake_anim=False,
        use_mesh_modifiers=True, mesh_smooth_type='FACE', object_types={'MESH', 'EMPTY'}
    )
    assert result == {'FINISHED'}
    reset()
    result = bpy.ops.import_scene.fbx(filepath=str(FBX))
    assert result == {'FINISHED'}
    print("FBX round-trip:", FBX)
    audit()
    print("PASS: 9 static meshes, 7 convex hulls, 4 sockets, 2 Meniscus layers, 0 degenerate triangles")


if __name__ == "__main__":
    main()
