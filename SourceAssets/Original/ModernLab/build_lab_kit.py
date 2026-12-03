"""High-detail metre-scale Modern Chemistry Lab kit.
Run with: Blender 5.2 --background --python SourceAssets/Original/ModernLab/build_lab_kit.py
100% original procedural geometry and deterministic PBR textures; no external images or meshes.
Unity coordinates (X right, Y up, Z forward) map via coord((x, y, z)) -> (x, -z, y).
"""
import bpy
import bmesh
import math
import json
import numpy as np
from mathutils import Vector, Matrix, Euler
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / 'SourceAssets/Original/ModernLab'
RUNTIME = ROOT / 'Assets/ChemistryLab/Art/ModernLab'
SOURCE.mkdir(parents=True, exist_ok=True)
RUNTIME.mkdir(parents=True, exist_ok=True)

bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete(use_global=False)
scene = bpy.context.scene
scene.name = 'ChemistryLab_ModernLab_HighDetail_Metres'
scene.unit_settings.system = 'METRIC'
scene.unit_settings.scale_length = 1.0

# ---------------------------------------------------------------------------
# Material Palette (matched by name suffix in ModernLabArtIntegration.cs)
# ---------------------------------------------------------------------------
PALETTE = {
    'Ivory':          (0.87, 0.865, 0.845, 1.0),
    'Teal':           (0.07, 0.34,  0.36,  1.0),
    'Steel':          (0.76, 0.79,  0.81,  1.0),
    'DarkSteel':      (0.18, 0.21,  0.24,  1.0),
    'Chrome':         (0.90, 0.92,  0.94,  1.0),
    'Copper':         (0.80, 0.48,  0.28,  1.0),
    'Worktop':        (0.10, 0.115, 0.125, 1.0),
    'Rubber':         (0.07, 0.08,  0.09,  1.0),
    'Glass':          (0.88, 0.96,  0.98,  0.06),
    'Amber':          (0.56, 0.25,  0.06,  0.26),
    'ScrubberLiquid': (0.14, 0.72,  0.56,  0.58),
    'Diffuser':       (0.97, 0.98,  1.00,  1.0),
    'Window':         (0.78, 0.88,  0.96,  1.0),
    'Tile':           (0.78, 0.79,  0.77,  1.0),
    'Ceramic':        (0.93, 0.94,  0.92,  1.0),
    'Label':          (0.95, 0.94,  0.90,  1.0),
    'SafetyGreen':    (0.10, 0.56,  0.33,  1.0),
    'SafetyYellow':   (0.90, 0.68,  0.10,  1.0),
    'SafetyBlue':     (0.12, 0.46,  0.78,  1.0),
    'SafetyRed':      (0.82, 0.16,  0.14,  1.0),
    'Coat':           (0.92, 0.93,  0.91,  1.0),
    'Glove':          (0.24, 0.72,  0.70,  1.0),
    'HeatGlow':       (1.00, 0.38,  0.10,  1.0),
    'StatusGlow':     (0.16, 0.90,  0.56,  1.0),
    'AnalysisScreen': (0.95, 0.98,  1.00,  1.0),
    'HoodPanel':      (0.95, 0.98,  1.00,  1.0),
    'HotplateScreen': (0.95, 0.98,  1.00,  1.0),
    'ExitSign':       (0.95, 1.00,  0.96,  1.0),
}

materials = {}
for name, rgba in PALETTE.items():
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = rgba
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get('Principled BSDF')
    bsdf.inputs['Base Color'].default_value = rgba
    is_metal = name in ('Steel', 'DarkSteel', 'Chrome', 'Copper')
    bsdf.inputs['Metallic'].default_value = 0.92 if name in ('Chrome', 'Copper') else (0.82 if is_metal else 0.0)
    bsdf.inputs['Roughness'].default_value = 0.14 if name == 'Chrome' else (0.30 if is_metal else 0.52)
    materials[name] = mat

# ---------------------------------------------------------------------------
# Fast Pure-BMesh Coordinate & Module Helpers (zero bpy.ops O(N^2) overhead)
# ---------------------------------------------------------------------------
modules = {}
# module_name -> dict[mat_name, list of (bmesh.BMesh, custom_uv)]
module_bmeshes = {}

def coord(p):
    return (p[0], -p[2], p[1])

def module(name):
    empty = bpy.data.objects.new(name, None)
    scene.collection.objects.link(empty)
    modules[name] = empty
    module_bmeshes[name] = {}
    return name

def _add_part(mod, mat, bm, smooth=False, custom_uv=False, subdiv=0, keep_normals=False):
    if not keep_normals:
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    if subdiv > 0:
        # Smooth organic geometry via Catmull-Clark subdivision on a temporary mesh
        tmp_mesh = bpy.data.meshes.new('_tmp_sub')
        bm.to_mesh(tmp_mesh)
        bm.free()
        tmp_obj = bpy.data.objects.new('_tmp_sub', tmp_mesh)
        scene.collection.objects.link(tmp_obj)
        m_sub = tmp_obj.modifiers.new('Sub', 'SUBSURF')
        m_sub.levels = subdiv
        m_sub.render_levels = subdiv
        deps = bpy.context.evaluated_depsgraph_get()
        eval_obj = tmp_obj.evaluated_get(deps)
        eval_mesh = eval_obj.to_mesh()
        bm = bmesh.new()
        bm.from_mesh(eval_mesh)
        eval_obj.to_mesh_clear()
        bpy.data.objects.remove(tmp_obj, do_unlink=True)
        bpy.data.meshes.remove(tmp_mesh, do_unlink=True)
        if not keep_normals:
            bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    if smooth:
        for f in bm.faces:
            f.smooth = True
    module_bmeshes[mod].setdefault(mat, []).append((bm, custom_uv))

def new_mesh_obj(mod, name, bm, mat, smooth=True, custom_uv=False, subdiv=0, keep_normals=False):
    _add_part(mod, mat, bm, smooth=smooth, custom_uv=custom_uv, subdiv=subdiv, keep_normals=keep_normals)
    return None

def box(mod, name, pos, size, mat='Ivory', bevel=0.006, rot_unity=(0.0, 0.0, 0.0), segments=2):
    bm = bmesh.new()
    scale_m = Matrix.Diagonal((size[0], size[2], size[1], 1.0))
    bmesh.ops.create_cube(bm, size=1.0, matrix=scale_m)
    b = min(bevel, min(size) * 0.24) if bevel > 0.0 else 0.0
    if b > 1e-5:
        bmesh.ops.bevel(
            bm, geom=list(bm.edges), offset=b, offset_type='OFFSET',
            segments=segments, profile=0.5, affect='EDGES', clamp_overlap=True
        )
        # Smooth bevel strips while keeping large flat faces crisp
        for f in bm.faces:
            f.smooth = (f.calc_area() < min(size) * min(size) * 0.4)
    if rot_unity != (0.0, 0.0, 0.0):
        rx, ry, rz = [math.radians(a) for a in rot_unity]
        bmesh.ops.rotate(bm, cent=(0, 0, 0), matrix=Euler((rx, -rz, ry), 'XYZ').to_matrix(), verts=bm.verts)
    bmesh.ops.translate(bm, vec=Vector(coord(pos)), verts=bm.verts)
    _add_part(mod, mat, bm, smooth=False)
    return None

def cylinder(mod, name, pos, radius, height, mat='Steel', vertices=36, bevel=0.0015, axis='Y'):
    bm = bmesh.new()
    bmesh.ops.create_cone(
        bm, cap_ends=True, cap_tris=False, segments=vertices,
        radius1=radius, radius2=radius, depth=height
    )
    b = min(bevel, radius * 0.26, height * 0.26) if bevel > 0.0 else 0.0
    if b > 1e-5:
        cap_edges = [e for e in bm.edges if any(len(f.verts) > 4 for f in e.link_faces)]
        if cap_edges:
            bmesh.ops.bevel(
                bm, geom=cap_edges, offset=b, offset_type='OFFSET',
                segments=2, profile=0.5, affect='EDGES', clamp_overlap=True
            )
    for f in bm.faces:
        f.smooth = (len(f.verts) == 4)
    if axis == 'X':
        bmesh.ops.rotate(bm, cent=(0, 0, 0), matrix=Matrix.Rotation(math.pi * 0.5, 3, 'Y'), verts=bm.verts)
    elif axis == 'Z':
        bmesh.ops.rotate(bm, cent=(0, 0, 0), matrix=Matrix.Rotation(math.pi * 0.5, 3, 'X'), verts=bm.verts)
    bmesh.ops.translate(bm, vec=Vector(coord(pos)), verts=bm.verts)
    _add_part(mod, mat, bm, smooth=False)
    return None

def sphere(mod, name, pos, radius, mat='Steel', segments=28, rings=16, scale=(1.0, 1.0, 1.0)):
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=segments, v_segments=rings, radius=radius)
    if scale != (1.0, 1.0, 1.0):
        bmesh.ops.scale(bm, vec=(scale[0], scale[2], scale[1]), verts=bm.verts)
    bmesh.ops.translate(bm, vec=Vector(coord(pos)), verts=bm.verts)
    _add_part(mod, mat, bm, smooth=True)
    return None

def pipe(mod, name, a, b, radius=0.012, mat='Steel', vertices=24, cap_bevel=False):
    va, vb = Vector(coord(a)), Vector(coord(b))
    direction = vb - va
    if direction.length < 1e-5:
        return None
    bm = bmesh.new()
    bmesh.ops.create_cone(
        bm, cap_ends=True, cap_tris=False, segments=vertices,
        radius1=radius, radius2=radius, depth=direction.length
    )
    if cap_bevel and radius * 0.18 > 1e-5:
        cap_edges = [e for e in bm.edges if any(len(f.verts) > 4 for f in e.link_faces)]
        if cap_edges:
            bmesh.ops.bevel(
                bm, geom=cap_edges, offset=radius * 0.18, offset_type='OFFSET',
                segments=2, profile=0.5, affect='EDGES', clamp_overlap=True
            )
    for f in bm.faces:
        f.smooth = (len(f.verts) == 4)
    rot_m = direction.to_track_quat('Z', 'Y').to_matrix()
    bmesh.ops.rotate(bm, cent=(0, 0, 0), matrix=rot_m, verts=bm.verts)
    bmesh.ops.translate(bm, vec=(va + vb) * 0.5, verts=bm.verts)
    _add_part(mod, mat, bm, smooth=False)
    return None

def lathe(mod, name, pos, profile, mat='Glass', segments=64, cap_ends=False):
    bm = bmesh.new()
    rings = []
    for y, r in profile:
        ring = []
        r_safe = max(r, 0.00025)
        for i in range(segments):
            ang = 2.0 * math.pi * i / segments
            p = coord((pos[0] + r_safe * math.cos(ang), pos[1] + y, pos[2] + r_safe * math.sin(ang)))
            ring.append(bm.verts.new(p))
        rings.append(ring)
    for j in range(len(rings) - 1):
        r0, r1 = rings[j], rings[j + 1]
        for i in range(segments):
            ni = (i + 1) % segments
            bm.faces.new((r0[i], r0[ni], r1[ni], r1[i]))
    if cap_ends and len(rings) >= 2:
        c_bot = bm.verts.new(coord((pos[0], pos[1] + profile[0][0], pos[2])))
        c_top = bm.verts.new(coord((pos[0], pos[1] + profile[-1][0], pos[2])))
        for i in range(segments):
            ni = (i + 1) % segments
            bm.faces.new((c_bot, rings[0][ni], rings[0][i]))
            bm.faces.new((c_top, rings[-1][i], rings[-1][ni]))
    return new_mesh_obj(mod, name, bm, mat, smooth=True)

def catmull_rom(points, samples_per_seg=10):
    pts = [Vector(coord(p)) for p in points]
    if len(pts) < 2:
        return pts
    if len(pts) == 2:
        return [pts[0].lerp(pts[1], t / samples_per_seg) for t in range(samples_per_seg + 1)]
    ext = [pts[0] + (pts[0] - pts[1])] + pts + [pts[-1] + (pts[-1] - pts[-2])]
    out = []
    for i in range(len(pts) - 1):
        p0, p1, p2, p3 = ext[i], ext[i + 1], ext[i + 2], ext[i + 3]
        n = samples_per_seg if i < len(pts) - 2 else samples_per_seg + 1
        for s in range(n):
            t = s / samples_per_seg
            t2, t3 = t * t, t * t * t
            pos = 0.5 * (
                (2.0 * p1)
                + (-p0 + p2) * t
                + (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3) * t2
                + (-p0 + 3.0 * p1 - 3.0 * p2 + p3) * t3
            )
            out.append(pos)
    return out

def tube_curve(mod, name, points, radius=0.012, mat='Steel', segs=24, samples_per_seg=10,
               cap=True, radius_profile=None, closed=False):
    spine = catmull_rom(points, samples_per_seg)
    if len(spine) < 2:
        return None
    bm = bmesh.new()
    rings = []
    # Parallel transport frame to prevent twist artifacts
    prev_t = (spine[1] - spine[0]).normalized()
    ref = Vector((0, 0, 1)) if abs(prev_t.z) < 0.9 else Vector((1, 0, 0))
    n_vec = (ref - prev_t * ref.dot(prev_t)).normalized()
    b_vec = prev_t.cross(n_vec).normalized()

    total = len(spine)
    for idx, p in enumerate(spine):
        if idx == 0:
            t_vec = (spine[1] - spine[0]).normalized()
        elif idx == total - 1:
            t_vec = (spine[-1] - spine[-2]).normalized()
        else:
            t_vec = (spine[idx + 1] - spine[idx - 1]).normalized()
        if t_vec.length < 1e-6:
            t_vec = prev_t
        rot = prev_t.rotation_difference(t_vec)
        n_vec = (rot @ n_vec).normalized()
        b_vec = t_vec.cross(n_vec).normalized()
        prev_t = t_vec

        u = idx / max(1, total - 1)
        r = radius_profile(u) if radius_profile is not None else radius
        ring = []
        for k in range(segs):
            ang = 2.0 * math.pi * k / segs
            offset = (n_vec * math.cos(ang) + b_vec * math.sin(ang)) * r
            ring.append(bm.verts.new(p + offset))
        rings.append(ring)

    ring_count = len(rings)
    for j in range(ring_count - 1):
        r0, r1 = rings[j], rings[j + 1]
        for k in range(segs):
            nk = (k + 1) % segs
            bm.faces.new((r0[k], r0[nk], r1[nk], r1[k]))
    if closed and ring_count > 2:
        r0, r1 = rings[-1], rings[0]
        for k in range(segs):
            nk = (k + 1) % segs
            bm.faces.new((r0[k], r0[nk], r1[nk], r1[k]))
    elif cap:
        c0 = bm.verts.new(spine[0])
        c1 = bm.verts.new(spine[-1])
        for k in range(segs):
            nk = (k + 1) % segs
            bm.faces.new((c0, rings[0][nk], rings[0][k]))
            bm.faces.new((c1, rings[-1][k], rings[-1][nk]))
    return new_mesh_obj(mod, name, bm, mat, smooth=True)

def textured_quad(mod, name, center, right_vec, up_vec, width, height, mat, face_unity_dir=None):
    """Creates a flat single-sided quad with exact 0..1 UVs guaranteed to face face_unity_dir."""
    bm = bmesh.new()
    c = Vector(coord(center))
    r = Vector(coord(right_vec)).normalized() * (width * 0.5)
    u = Vector(coord(up_vec)).normalized() * (height * 0.5)
    v0 = bm.verts.new(c - r - u)
    v1 = bm.verts.new(c + r - u)
    v2 = bm.verts.new(c + r + u)
    v3 = bm.verts.new(c - r + u)
    face = bm.faces.new((v0, v1, v2, v3))
    face.normal_update()
    if face_unity_dir is not None:
        desired = Vector(coord(face_unity_dir)).normalized()
        if face.normal.dot(desired) < 0.0:
            face.normal_flip()
    uv_layer = bm.loops.layers.uv.new('UVMap')
    # Map UVs consistently by vertex projection onto (r, u) so flipping normal never mirrors image
    r_hat = Vector(coord(right_vec)).normalized()
    u_hat = Vector(coord(up_vec)).normalized()
    for loop in face.loops:
        rel = loop.vert.co - c
        u_coord = 0.5 + rel.dot(r_hat) / max(width, 1e-5)
        v_coord = 0.5 + rel.dot(u_hat) / max(height, 1e-5)
        loop[uv_layer].uv = (u_coord, v_coord)
    return new_mesh_obj(mod, name, bm, mat, smooth=False, custom_uv=True, keep_normals=True)

def curved_handle(mod, name, center, span, protrude, side_z, mat='Chrome', radius=0.0075):
    """Ergonomic C-shaped stainless pull handle with flanged mounting posts."""
    cx, cy, cz = center
    half = span * 0.5
    p0 = (cx - half, cy, cz)
    p1 = (cx - half, cy, cz + side_z * protrude * 0.85)
    p2 = (cx - half * 0.72, cy, cz + side_z * protrude)
    p3 = (cx + half * 0.72, cy, cz + side_z * protrude)
    p4 = (cx + half, cy, cz + side_z * protrude * 0.85)
    p5 = (cx + half, cy, cz)
    tube_curve(mod, name, [p0, p1, p2, p3, p4, p5], radius=radius, mat=mat, segs=18, samples_per_seg=6)
    for sx in (-half, half):
        cylinder(mod, name + '_flange', (cx + sx, cy, cz + side_z * 0.003), radius * 1.65, 0.006, 'Steel', 18, 0.001, axis='Z')

def lab_valve(mod, name, pos, face_dir, color_mat='SafetyBlue'):
    """DIN-style laboratory gas/water service valve with cross handle and serrated nozzle."""
    x, y, z = pos
    dx, dy, dz = face_dir
    # Wall rosette flange
    cylinder(mod, name + '_flange', pos, 0.024, 0.012, 'Chrome', 24, 0.002, axis='Z' if abs(dz) > 0.5 else 'X')
    # Stem body
    stem_end = (x + dx * 0.065, y + dy * 0.065, z + dz * 0.065)
    pipe(mod, name + '_stem', pos, stem_end, 0.011, 'Chrome', 20)
    # Angled hose barb nozzle
    nozzle_end = (stem_end[0] + dx * 0.045, stem_end[1] - 0.032, stem_end[2] + dz * 0.045)
    pipe(mod, name + '_nozzle', stem_end, nozzle_end, 0.0065, 'Copper', 18)
    # Top valve turret + colour-coded cross knob
    knob_pos = (stem_end[0], stem_end[1] + 0.036, stem_end[2])
    pipe(mod, name + '_turret', stem_end, knob_pos, 0.009, 'Chrome', 18)
    cylinder(mod, name + '_cap', (knob_pos[0], knob_pos[1] + 0.012, knob_pos[2]), 0.014, 0.014, color_mat, 20, 0.002)
    for ang_deg in (0, 90):
        a = math.radians(ang_deg)
        p_a = (knob_pos[0] - math.cos(a) * 0.028, knob_pos[1] + 0.010, knob_pos[2] - math.sin(a) * 0.028)
        p_b = (knob_pos[0] + math.cos(a) * 0.028, knob_pos[1] + 0.010, knob_pos[2] + math.sin(a) * 0.028)
        pipe(mod, name + '_cross', p_a, p_b, 0.0055, color_mat, 14)

def cabinet(mod, x, z, width=0.86, depth=0.77, side=1):
    box(mod, 'Cabinet carcass', (x, 0.46, z), (width, 0.77, depth), 'Ivory', 0.006)
    front = z + side * (depth * 0.5 + 0.010)
    box(mod, 'Recessed toe kick', (x, 0.075, z + side * 0.025), (width - 0.045, 0.125, depth - 0.04), 'DarkSteel', 0.003)
    for idx, (y, h) in enumerate(((0.74, 0.16), (0.50, 0.28), (0.22, 0.25))):
        box(mod, 'Drawer reveal', (x, y, front), (width - 0.028, h, 0.016), 'DarkSteel', 0.002)
        box(mod, 'Drawer face', (x, y, front + side * 0.012), (width - 0.050, h - 0.016, 0.022), 'Ivory', 0.004)
        curved_handle(mod, 'Drawer handle', (x, y + 0.025, front + side * 0.023), 0.24, 0.036, side, 'Chrome', 0.0065)
        if idx == 0:
            # Small circular cylinder lock on top drawer
            cylinder(mod, 'Drawer lock', (x + width * 0.34, y + 0.025, front + side * 0.025), 0.010, 0.006, 'Chrome', 20, 0.001, axis='Z')

# ===========================================================================
# 1. CENTRAL WORKBENCH
# ===========================================================================
m = module('Workbench')
# Main chemical-resistant epoxy resin slab with crisp bevel & subtle drip-edge under-lip
box(m, 'Resin slab', (0, 0.97, 0), (5.40, 0.08, 2.20), 'Worktop', 0.010)
box(m, 'Resin underlip', (0, 0.922, 0), (5.34, 0.020, 2.14), 'DarkSteel', 0.003)
box(m, 'Undertop support', (0, 0.895, 0), (5.26, 0.055, 2.04), 'DarkSteel', 0.004)
# Heavy-duty C-frame steel legs with threaded levelling feet & rubber pads
for x in (-2.35, 2.35):
    for z in (-0.87, 0.87):
        box(m, 'Square steel leg', (x, 0.455, z), (0.092, 0.84, 0.092), 'DarkSteel', 0.006)
        cylinder(m, 'Foot collar', (x, 0.048, z), 0.040, 0.024, 'Steel', 24, 0.002)
        cylinder(m, 'Threaded spindle', (x, 0.028, z), 0.016, 0.030, 'Chrome', 18, 0.001)
        cylinder(m, 'Levelling pad', (x, 0.012, z), 0.055, 0.020, 'Rubber', 28, 0.004)
    box(m, 'Leg cross rail', (x, 0.19, 0), (0.056, 0.052, 1.82), 'Steel', 0.004)
    box(m, 'Leg upper rail', (x, 0.83, 0), (0.062, 0.056, 1.82), 'DarkSteel', 0.004)
# Longitudinal structural tie bars
for z in (-0.87, 0.87):
    box(m, 'Long tie bar', (0, 0.84, z), (4.62, 0.045, 0.048), 'DarkSteel', 0.003)
# Under-bench drawer cabinets (4 units)
for x in (-1.67, 1.67):
    for side in (-1, 1):
        cabinet(m, x, side * 0.62, 0.92, 0.74, side)
# Architectural teal accent fascia, under-edge warm LED strip, and lab power rail
for side in (-1, 1):
    box(m, 'Teal bench fascia', (0, 0.868, side * 1.032), (5.20, 0.030, 0.018), 'Teal', 0.003)
    box(m, 'Recessed service rail', (0, 0.77, side * 1.012), (1.56, 0.096, 0.028), 'DarkSteel', 0.004)
    box(m, 'Service rail trim', (0, 0.77, side * 1.028), (1.52, 0.080, 0.008), 'Steel', 0.002)
    for x in (-0.52, 0.0, 0.52):
        box(m, 'Power socket plate', (x, 0.77, side * 1.038), (0.088, 0.068, 0.012), 'Ivory', 0.003)
        box(m, 'Socket well', (x - 0.012, 0.77, side * 1.044), (0.044, 0.044, 0.006), 'DarkSteel', 0.002)
        for dx in (-0.022, -0.002):
            box(m, 'Socket pin', (x + dx, 0.77, side * 1.048), (0.005, 0.018, 0.003), 'Rubber', 0.0)
        box(m, 'Rocker switch', (x + 0.026, 0.77, side * 1.046), (0.014, 0.024, 0.008), 'SafetyRed', 0.001)
    # Recessed under-lip accent light diffuser strip
    box(m, 'Underbench LED strip', (0, 0.906, side * 1.040), (4.80, 0.008, 0.008), 'Diffuser', 0.0)

# ===========================================================================
# 2. STARTER CHEMICAL TRAY (replaces blocky Starter Chemical Tray cube)
# ===========================================================================
m = module('StarterTray')
# Anchor placed at Central Workbench local (0, 1.01, 0.78); bottle bases sit at world y = 1.075 (local y = 0.065)
box(m, 'Starter tray chassis', (0, 0.026, 0), (2.28, 0.052, 0.44), 'DarkSteel', 0.008)
box(m, 'Starter tray top frame', (0, 0.056, 0), (2.24, 0.016, 0.40), 'Steel', 0.004)
box(m, 'Starter tray silicone pad', (0, 0.062, 0), (2.14, 0.006, 0.32), 'Teal', 0.002)
# Four recessed circular bottle locating rings matching starter bottle X positions
for bx in (-0.72, -0.24, 0.24, 0.72):
    lathe(m, 'Bottle seat ring', (bx, 0.064, 0),
          [(0.0, 0.056), (0.007, 0.056), (0.007, 0.048), (0.0, 0.048)], 'Chrome', segments=40)
# Front accent strip & side carrying handles
box(m, 'Starter front rail', (0, 0.028, 0.222), (2.06, 0.010, 0.008), 'Teal', 0.002)
for sx in (-1.145, 1.145):
    box(m, 'Starter side grip', (sx, 0.032, 0), (0.016, 0.024, 0.16), 'Chrome', 0.004)

# ===========================================================================
# 3. FUME HOOD (high-detail extraction cabinet with valves, sash pulleys, panel)
# ===========================================================================
m = module('Hood')
box(m, 'Work surface', (0, 0.97, 0), (4.50, 0.08, 1.75), 'Worktop', 0.012)
# Raised front airfoil sill (prevents spill runoff & directs laminar airflow)
box(m, 'Airfoil sill', (0, 1.018, 0.835), (4.06, 0.022, 0.075), 'Steel', 0.006)
for x in (-1.59, 0.0, 1.59):
    cabinet(m, x, 0.0, 1.35, 1.55, 1)
# Rear ceramic baffle wall with standoffs and realistic extraction louvers
box(m, 'Rear ceramic liner', (0, 1.94, -0.75), (4.04, 1.86, 0.04), 'Ceramic', 0.004)
box(m, 'Rear baffle panel', (0, 1.88, -0.69), (3.92, 1.48, 0.022), 'Ceramic', 0.004)
for x in (-1.45, -0.72, 0.0, 0.72, 1.45):
    for y in (1.16, 2.52):
        box(m, 'Rear extraction slot', (x, y, -0.678), (0.56, 0.030, 0.012), 'DarkSteel', 0.002)
        box(m, 'Slot louver', (x, y, -0.671), (0.54, 0.006, 0.016), 'Steel', 0.001)
box(m, 'Baffle vertical divider', (0, 1.88, -0.676), (0.022, 1.50, 0.010), 'Steel', 0.002)
# Structural side columns, glass sash guide tracks & counterweight cables
for x in (-2.10, 2.10):
    sign = 1 if x > 0 else -1
    box(m, 'Side column', (x, 1.99, 0.0), (0.22, 2.16, 1.75), 'Ivory', 0.010)
    box(m, 'Inner liner side', (x - sign * 0.112, 1.94, -0.05), (0.018, 1.86, 1.58), 'Ceramic', 0.002)
    box(m, 'Sash track', (x - sign * 0.125, 2.04, 0.51), (0.040, 1.92, 0.038), 'Steel', 0.003)
    pipe(m, 'Sash guide cable', (x - sign * 0.125, 1.54, 0.51), (x - sign * 0.125, 2.90, 0.51), 0.003, 'Chrome', 12)
# Service valves mounted inside right/left columns (Water Blue, Gas Yellow, Vacuum Grey)
lab_valve(m, 'Hood_Water_Valve', (-1.98, 1.30, -0.25), (1, 0, 0), 'SafetyBlue')
lab_valve(m, 'Hood_Gas_Valve', (-1.98, 1.30, 0.12), (1, 0, 0), 'SafetyYellow')
lab_valve(m, 'Hood_Vac_Valve', (1.98, 1.30, -0.25), (-1, 0, 0), 'DarkSteel')
# Header housing, digital airflow controller panel & status LED strip
box(m, 'Header housing', (0, 3.08, -0.13), (4.50, 0.46, 1.50), 'Ivory', 0.014)
box(m, 'Header teal band', (0, 2.92, 0.625), (4.26, 0.060, 0.016), 'Teal', 0.003)
box(m, 'Header status LED', (1.84, 2.92, 0.635), (0.18, 0.014, 0.008), 'StatusGlow', 0.001)
# Digital airflow controller bezel on right front pillar
box(m, 'Controller housing', (2.10, 1.72, 0.875), (0.16, 0.24, 0.028), 'DarkSteel', 0.005)
textured_quad(m, 'HoodPanelDisplay', (2.10, 1.75, 0.892), (1, 0, 0), (0, 1, 0), 0.125, 0.072, 'HoodPanel', face_unity_dir=(0, 0, 1))
for bx, bmat in ((2.06, 'StatusGlow'), (2.10, 'Steel'), (2.14, 'SafetyRed')):
    cylinder(m, 'Control btn', (bx, 1.65, 0.890), 0.010, 0.008, bmat, 18, 0.002, axis='Z')
# Tempered safety sash glass, aluminium bottom/top rails & curved chrome handle
box(m, 'Sash glass', (0, 2.08, 0.50), (3.94, 1.12, 0.006), 'Glass', 0.0)
for y in (1.52, 2.64):
    box(m, 'Sash edge frame', (0, y, 0.51), (4.02, 0.044, 0.042), 'Steel', 0.005)
curved_handle(m, 'Sash handle', (0, 1.55, 0.532), 0.78, 0.044, 1, 'Chrome', 0.010)
# Bright interior LED work light fixture
box(m, 'Interior lamp housing', (0, 2.77, -0.22), (3.70, 0.040, 0.28), 'Steel', 0.004)
box(m, 'Interior lamp diffuser', (0, 2.748, -0.22), (3.62, 0.016, 0.22), 'Diffuser', 0.002)
# Heavy-duty exhaust duct transition collar, flange bolts & overhead exhaust duct
box(m, 'Exhaust transition', (0, 3.34, -0.35), (0.86, 0.12, 0.68), 'Steel', 0.008)
cylinder(m, 'Exhaust stack', (0, 3.46, -0.35), 0.24, 0.22, 'Steel', 40, 0.004)
cylinder(m, 'Exhaust flange', (0, 3.40, -0.35), 0.28, 0.022, 'DarkSteel', 40, 0.003)
for i in range(12):
    ang = 2.0 * math.pi * i / 12
    cylinder(m, 'Flange bolt', (0.26 * math.cos(ang), 3.412, -0.35 + 0.26 * math.sin(ang)), 0.008, 0.016, 'Chrome', 10, 0.001)

# ===========================================================================
# 4. CHEMICAL STORAGE CABINETS (Left & Right with safety bars, slotted uprights, LEDs)
# ===========================================================================
for side, name in ((-1, 'StorageLeft'), (1, 'StorageRight')):
    m = module(name)
    x = side * 6.42
    box(m, 'Cabinet rear', (x, 1.55, -0.90), (0.38, 3.10, 9.20), 'Ivory', 0.008)
    box(m, 'Cabinet crown', (x - side * 0.38, 3.12, -0.90), (0.78, 0.08, 9.24), 'DarkSteel', 0.006)
    box(m, 'Cabinet plinth', (x - side * 0.36, 0.07, -0.90), (0.72, 0.14, 9.10), 'DarkSteel', 0.004)
    for row in range(4):
        y = 0.42 + row * 0.72
        box(m, 'Folded shelf', (x - side * 0.38, y, -0.90), (0.72, 0.068, 9.00), 'Steel', 0.005)
        box(m, 'Teal shelf edge', (x - side * 0.745, y, -0.90), (0.016, 0.060, 8.98), 'Teal', 0.003)
        # Anti-roll chrome safety rail along front edge of each chemical shelf
        rail_x = x - side * 0.725
        pipe(m, 'Safety guard rail', (rail_x, y + 0.088, -5.02), (rail_x, y + 0.088, 3.22), 0.006, 'Chrome', 16)
        for rz in (-4.8, -3.2, -1.6, 0.0, 1.6, 3.0):
            pipe(m, 'Guard post', (rail_x, y + 0.032, rz), (rail_x, y + 0.092, rz), 0.005, 'Chrome', 12)
        # Under-shelf recessed LED accent bar illuminating bottles below
        if row > 0:
            box(m, 'Shelf LED bar', (x - side * 0.62, y - 0.036, -0.90), (0.022, 0.008, 8.40), 'Diffuser', 0.0)
        for z in (-4.7, -3.35, -1.75, -0.15, 1.45, 2.9):
            box(m, 'Shelf bracket', (x - side * 0.36, y - 0.085, z), (0.52, 0.095, 0.026), 'DarkSteel', 0.003)
    for z in (-5.10, 3.30):
        box(m, 'Shelf end panel', (x - side * 0.38, 1.55, z), (0.74, 3.10, 0.12), 'Ivory', 0.008)
    for z in (-4.7, -3.35, -1.75, -0.15, 1.45, 2.9):
        box(m, 'Slotted upright', (x - side * 0.20, 1.58, z), (0.024, 2.94, 0.042), 'DarkSteel', 0.002)

# ===========================================================================
# 5. SINK STATION (Smooth gooseneck faucet, hot/cold levers, pegboard rack, soap pump)
# ===========================================================================
m = module('Sink')
for x in (-0.90, 0.90):
    cabinet(m, x, 0.0, 1.05, 1.95, 1)
# Worktop with recessed opening for deep stainless basin
box(m, 'Left worktop', (-1.13, 0.985, 0.0), (0.64, 0.09, 2.20), 'Worktop', 0.010)
box(m, 'Right worktop', (1.13, 0.985, 0.0), (0.64, 0.09, 2.20), 'Worktop', 0.010)
box(m, 'Front worktop', (0.0, 0.985, 0.84), (1.66, 0.09, 0.52), 'Worktop', 0.010)
box(m, 'Rear worktop', (0.0, 0.985, -0.84), (1.66, 0.09, 0.52), 'Worktop', 0.010)
# Backsplash curb on wall-facing +Z rear edge (player approaches sink from -Z)
box(m, 'Sink backsplash', (0.0, 1.09, 1.07), (2.90, 0.14, 0.05), 'Worktop', 0.006)
# Deep stainless basin & strainer drain
box(m, 'Basin bottom', (0.0, 0.76, 0.0), (1.56, 0.026, 1.14), 'Steel', 0.004)
for x in (-0.79, 0.79):
    box(m, 'Basin side X', (x, 0.87, 0.0), (0.026, 0.23, 1.16), 'Steel', 0.004)
for z in (-0.57, 0.57):
    box(m, 'Basin side Z', (0.0, 0.87, z), (1.60, 0.23, 0.026), 'Steel', 0.004)
for x in (-0.80, 0.80):
    box(m, 'Basin rolled lip X', (x, 1.036, 0.0), (0.032, 0.016, 1.20), 'Chrome', 0.005)
for z in (-0.59, 0.59):
    box(m, 'Basin rolled lip Z', (0.0, 1.036, z), (1.66, 0.016, 0.032), 'Chrome', 0.005)
cylinder(m, 'Drain rim', (0.0, 0.776, 0.0), 0.062, 0.008, 'Chrome', 32, 0.002)
cylinder(m, 'Drain recess', (0.0, 0.778, 0.0), 0.046, 0.005, 'DarkSteel', 28, 0.001)
# Smooth laboratory gooseneck faucet mounted at rear (+Z) arching forward over basin toward -Z
cylinder(m, 'Faucet deck escutcheon', (0.0, 1.040, 0.74), 0.048, 0.022, 'Chrome', 32, 0.004)
tube_curve(m, 'Gooseneck spout', [
    (0.0, 1.045, 0.74),
    (0.0, 1.28,  0.74),
    (0.0, 1.48,  0.68),
    (0.0, 1.54,  0.46),
    (0.0, 1.46,  0.24),
    (0.0, 1.33,  0.22),
], radius=0.017, mat='Chrome', segs=28, samples_per_seg=10)
# Aerator nozzle & hot/cold wing tap valves
cylinder(m, 'Faucet aerator', (0.0, 1.32, 0.22), 0.021, 0.026, 'Chrome', 28, 0.003)
for side, cmat in ((-1, 'SafetyRed'), (1, 'SafetyBlue')):
    vx = side * 0.14
    cylinder(m, 'Tap valve base', (vx, 1.052, 0.74), 0.024, 0.044, 'Chrome', 24, 0.003)
    cylinder(m, 'Tap colour cap', (vx, 1.080, 0.74), 0.014, 0.010, cmat, 20, 0.002)
    tube_curve(m, 'Tap lever', [
        (vx, 1.072, 0.74),
        (vx + side * 0.045, 1.082, 0.74),
        (vx + side * 0.095, 1.096, 0.74),
    ], radius=0.0085, mat='Chrome', segs=18, samples_per_seg=6)
# Secondary deionized-water mini spout
cylinder(m, 'DI base', (-0.42, 1.040, 0.74), 0.022, 0.018, 'Chrome', 24, 0.003)
tube_curve(m, 'DI spout', [
    (-0.42, 1.048, 0.74),
    (-0.42, 1.24,  0.72),
    (-0.42, 1.30,  0.58),
    (-0.42, 1.22,  0.49),
], radius=0.009, mat='Chrome', segs=20, samples_per_seg=8)
# Sculpted cylindrical soap dispenser with curved pump head on front-right deck
lathe(m, 'Soap bottle', (0.98, 1.030, 0.64), [
    (0.0, 0.001), (0.0, 0.042), (0.008, 0.046), (0.148, 0.046),
    (0.168, 0.032), (0.184, 0.016), (0.194, 0.016)
], 'Ceramic', segments=36)
cylinder(m, 'Soap collar', (0.98, 1.230, 0.64), 0.018, 0.020, 'Chrome', 24, 0.002)
tube_curve(m, 'Soap pump', [
    (0.98, 1.240, 0.64),
    (0.98, 1.268, 0.64),
    (0.98, 1.272, 0.59),
    (0.98, 1.258, 0.55),
], radius=0.006, mat='DarkSteel', segs=14, samples_per_seg=5)
# Compact horizontal slatted glassware drying rack (low profile so room sightlines stay completely open)
box(m, 'Drying tray frame', (-1.12, 1.055, 0.68), (0.44, 0.036, 0.52), 'DarkSteel', 0.005)
box(m, 'Drying tray base', (-1.12, 1.042, 0.68), (0.40, 0.012, 0.48), 'Teal', 0.002)
for i in range(6):
    pz = 0.48 + i * 0.08
    pipe(m, 'Drying bar', (-1.31, 1.076, pz), (-0.93, 1.076, pz), 0.0045, 'Chrome', 12)
for rx in (-1.26, -1.12, -0.98):
    for rz in (0.52, 0.68, 0.84):
        pipe(m, 'Drying pin', (rx, 1.06, rz), (rx, 1.155, rz + 0.02), 0.0045, 'Ivory', 10)

# ===========================================================================
# 6. ROOM ARCHITECTURE DETAIL (Daylight sky windows, EXIT door, overhead ducts, periodic frame)
# ===========================================================================
m = module('RoomDetail')
for x in (-6.82, 6.82):
    box(m, 'Wall skirting', (x, 0.08, 0.0), (0.036, 0.16, 11.78), 'Steel', 0.004)
    box(m, 'Service trunking', (x, 3.26, 0.0), (0.095, 0.12, 11.78), 'Ivory', 0.006)
    box(m, 'Trunking accent', (x - math.copysign(0.048, x), 3.26, 0.0), (0.010, 0.024, 11.72), 'Teal', 0.002)
box(m, 'Back skirting', (0.0, 0.08, -5.85), (13.70, 0.16, 0.036), 'Steel', 0.004)
box(m, 'Back service rail', (0.0, 3.34, -5.82), (13.66, 0.090, 0.095), 'Ivory', 0.005)
# Front daylight window wall (textured daylight sky behind architectural mullions)
box(m, 'Front lower wall', (0.0, 0.48, 5.87), (13.70, 0.96, 0.075), 'Ivory', 0.006)
box(m, 'Front upper wall', (0.0, 3.35, 5.87), (13.70, 0.30, 0.075), 'Ivory', 0.006)
for x in (-5.0, -2.5, 0.0, 2.5, 5.0):
    textured_quad(m, 'FrontSkyPanel', (x, 2.03, 5.865), (-1, 0, 0), (0, 1, 0), 2.26, 2.12, 'Window', face_unity_dir=(0, 0, -1))
    for dx in (-1.15, 1.15):
        box(m, 'Window jamb', (x + dx, 2.03, 5.82), (0.060, 2.18, 0.095), 'DarkSteel', 0.005)
    for y in (0.95, 2.05, 3.11):
        box(m, 'Window transom', (x, y, 5.82), (2.36, 0.048, 0.092), 'DarkSteel', 0.004)
    box(m, 'Window sill', (x, 0.935, 5.77), (2.42, 0.048, 0.24), 'Ceramic', 0.006)
# Back wall daylight windows flanking the fume hood (guaranteed facing +Z into lab!)
for x in (-4.68, 4.68):
    textured_quad(m, 'BackSkyPanel', (x, 2.22, -5.835), (1, 0, 0), (0, 1, 0), 2.20, 1.88, 'Window', face_unity_dir=(0, 0, 1))
    for dx in (-1.12, 1.12):
        box(m, 'Back window jamb', (x + dx, 2.22, -5.80), (0.052, 1.98, 0.068), 'DarkSteel', 0.004)
    for y in (1.25, 2.22, 3.20):
        box(m, 'Back window rail', (x, y, -5.80), (2.28, 0.048, 0.068), 'DarkSteel', 0.004)
    box(m, 'Back window sill', (x, 1.24, -5.77), (2.34, 0.040, 0.16), 'Ceramic', 0.005)
# Architectural periodic table mounting backboard frame (sits behind tiles at z=5.82)
box(m, 'Periodic board top frame', (0.0, 3.14, 5.79), (11.80, 0.045, 0.045), 'DarkSteel', 0.004)
box(m, 'Periodic board bot frame', (0.0, 0.88, 5.79), (11.80, 0.045, 0.045), 'DarkSteel', 0.004)
# Detailed laboratory safety door with hinges, lever handle, push bar, vision glass & glowing EXIT sign
box(m, 'Door leaf', (-4.50, 1.075, -5.77), (1.18, 2.15, 0.042), 'Teal', 0.005)
box(m, 'Door kick plate', (-4.50, 0.14, -5.747), (1.12, 0.24, 0.006), 'Steel', 0.002)
for x in (-5.12, -3.88):
    box(m, 'Door frame', (x, 1.10, -5.73), (0.060, 2.22, 0.095), 'DarkSteel', 0.005)
box(m, 'Door lintel', (-4.50, 2.21, -5.73), (1.32, 0.068, 0.095), 'DarkSteel', 0.005)
# Vision window with rubber gasket
box(m, 'Door vision gasket', (-4.50, 1.63, -5.744), (0.40, 0.64, 0.016), 'Rubber', 0.004)
box(m, 'Door vision panel', (-4.50, 1.63, -5.740), (0.34, 0.58, 0.010), 'Glass', 0.0)
# Hinges & lever handle + crash push bar
for hy in (0.35, 1.08, 1.85):
    cylinder(m, 'Door hinge', (-5.085, hy, -5.735), 0.010, 0.085, 'Chrome', 16, 0.002)
curved_handle(m, 'Door push bar', (-4.50, 0.96, -5.748), 0.72, 0.055, 1, 'Chrome', 0.011)
# Illuminated EXIT sign above door (guaranteed facing +Z into lab!)
box(m, 'Exit sign box', (-4.50, 2.38, -5.72), (0.42, 0.16, 0.048), 'DarkSteel', 0.005)
textured_quad(m, 'ExitSignFace', (-4.50, 2.38, -5.694), (1, 0, 0), (0, 1, 0), 0.37, 0.125, 'ExitSign', face_unity_dir=(0, 0, 1))
# Suspended ceiling grid, HVAC diffusers & exposed overhead lab stainless utility conduits
for x in range(-6, 7, 2):
    box(m, 'Ceiling T-bar X', (x, 3.488, 0.0), (0.022, 0.012, 11.75), 'Steel', 0.0)
for z in range(-5, 6, 2):
    box(m, 'Ceiling T-bar Z', (0.0, 3.488, z), (13.70, 0.012, 0.022), 'Steel', 0.0)
for x in (-3.3, 3.3):
    box(m, 'Vent surround', (x, 3.475, -3.1), (0.82, 0.026, 0.44), 'Ivory', 0.004)
    for i in range(9):
        box(m, 'Vent louvre', (x - 0.31 + i * 0.078, 3.458, -3.1), (0.018, 0.014, 0.34), 'DarkSteel', 0.002)
# Overhead stainless exhaust & utility pipes running neatly along ceiling perimeter
for px, pmat, prad in ((-5.75, 'Steel', 0.045), (-5.58, 'Copper', 0.020), (5.75, 'Steel', 0.045)):
    pipe(m, 'Ceiling utility pipe', (px, 3.36, -5.70), (px, 3.36, 5.65), prad, pmat, 22)
    for pz in (-4.5, -1.5, 1.5, 4.5):
        cylinder(m, 'Pipe clamp', (px, 3.36, pz), prad * 1.24, 0.022, 'DarkSteel', 20, 0.002, axis='Z')
        pipe(m, 'Pipe hanger', (px, 3.36 + prad, pz), (px, 3.49, pz), 0.007, 'Steel', 10)

# ===========================================================================
# 7. CEILING LED FIXTURE (replaces blocky white Ceiling Panel cubes)
# ===========================================================================
m = module('CeilingFixture')
box(m, 'Fixture outer frame', (0, 0.018, 0), (2.14, 0.044, 0.66), 'Steel', 0.006)
box(m, 'Fixture inner bezel', (0, -0.004, 0), (2.06, 0.026, 0.58), 'Ivory', 0.004)
box(m, 'Fixture LED panel', (0, -0.018, 0), (1.98, 0.010, 0.50), 'Diffuser', 0.002)
# Subtle central diffuser cross-ribs
for rx in (-0.64, 0.0, 0.64):
    box(m, 'Fixture louver rib', (rx, -0.022, 0), (0.014, 0.008, 0.50), 'Steel', 0.001)

# ===========================================================================
# 8. PREPARATION TRAY (Brushed stainless rim, teal ribbed silicone mat, bottle zone)
# ===========================================================================
m = module('PreparationTray')
box(m, 'Tray base', (0, 0.010, 0), (0.78, 0.020, 0.50), 'Steel', 0.005)
box(m, 'Teal silicone liner', (0, 0.024, 0), (0.74, 0.014, 0.46), 'Teal', 0.005)
for x in (-0.388, 0.388):
    sx = 1 if x > 0 else -1
    box(m, 'Tray rim X', (x, 0.032, 0), (0.024, 0.048, 0.51), 'Steel', 0.005)
    # Properly aligned side carrying handle along Z, protruding outward along X
    tube_curve(m, 'Tray side handle', [
        (x + sx * 0.010, 0.034, -0.08),
        (x + sx * 0.028, 0.034, -0.07),
        (x + sx * 0.030, 0.034,  0.00),
        (x + sx * 0.028, 0.034,  0.07),
        (x + sx * 0.010, 0.034,  0.08),
    ], radius=0.0045, mat='Chrome', segs=12, samples_per_seg=4)
for z in (-0.248, 0.248):
    box(m, 'Tray rim Z', (0, 0.032, z), (0.80, 0.048, 0.024), 'Steel', 0.005)
# Tactile grip ribs + centered sample target ring
for x in (-0.28, -0.20, 0.20, 0.28):
    box(m, 'Grip rib', (x, 0.032, 0), (0.006, 0.004, 0.36), 'Rubber', 0.001)
lathe(m, 'Sample target ring', (0, 0.031, 0),
      [(0.0, 0.072), (0.003, 0.072), (0.003, 0.064), (0.0, 0.064)], 'Chrome', segments=48)

# ===========================================================================
# 9. BENCH TOOLS (Beaker with spout, hex-base graduated cylinder, volumetric flask,
#    3-prong retort stand, curved safety goggles, nitrile glove dispenser box)
# ===========================================================================
m = module('BenchTools')
# 250 mL Borosilicate Beaker with lipped rim (clean single-wall + rolled lip, zero double-shell artifact)
lathe(m, 'Beaker', (2.06, 1.01, -0.48), [
    (0.0, 0.001), (0.0, 0.042), (0.006, 0.048), (0.128, 0.048),
    (0.135, 0.052), (0.138, 0.050), (0.135, 0.0465)
], 'Glass', segments=56)
for i in range(1, 6):
    box(m, 'Beaker grad', (2.06, 1.030 + i * 0.018, -0.431), (0.024 if i % 2 == 0 else 0.014, 0.0016, 0.0008), 'Label', 0.0)
# Graduated cylinder on hexagonal stability base (clean single-wall)
cylinder(m, 'Cylinder hex base', (2.38, 1.016, -0.45), 0.044, 0.012, 'Glass', vertices=6, bevel=0.002)
lathe(m, 'Graduated cylinder', (2.38, 1.020, -0.45), [
    (0.0, 0.001), (0.0, 0.021), (0.215, 0.021), (0.222, 0.024),
    (0.224, 0.022), (0.220, 0.0195)
], 'Glass', segments=48)
for i in range(1, 10):
    box(m, 'Cyl grad', (2.38, 1.040 + i * 0.019, -0.428), (0.018 if i % 2 == 0 else 0.010, 0.0015, 0.0008), 'Label', 0.0)
# Volumetric flask with ground glass stopper (clean single-wall)
lathe(m, 'Volumetric flask', (2.22, 1.01, -0.74), [
    (0.0, 0.001), (0.0, 0.036), (0.008, 0.044), (0.025, 0.048),
    (0.052, 0.042), (0.075, 0.024), (0.095, 0.011), (0.215, 0.011),
    (0.222, 0.014), (0.222, 0.010)
], 'Glass', segments=56)
lathe(m, 'Volumetric stopper', (2.22, 1.225, -0.74), [
    (0.0, 0.009), (0.016, 0.011), (0.022, 0.018), (0.030, 0.018), (0.034, 0.012), (0.034, 0.001)
], 'Teal', segments=32)
# Heavy retort stand & 3-prong clamp with bosshead thumbscrews (placed neatly at right-back)
box(m, 'Retort base', (1.96, 1.024, 0.64), (0.28, 0.026, 0.22), 'DarkSteel', 0.006)
cylinder(m, 'Retort collar', (1.96, 1.044, 0.58), 0.022, 0.020, 'Chrome', 24, 0.002)
pipe(m, 'Retort rod', (1.96, 1.04, 0.58), (1.96, 1.70, 0.58), 0.009, 'Chrome', 24, cap_bevel=True)
box(m, 'Bosshead block', (1.96, 1.48, 0.58), (0.044, 0.046, 0.040), 'DarkSteel', 0.004)
cylinder(m, 'Bosshead screw', (1.995, 1.48, 0.58), 0.012, 0.028, 'Rubber', 20, 0.002, axis='X')
pipe(m, 'Clamp arm', (1.96, 1.48, 0.58), (1.66, 1.48, 0.58), 0.007, 'Chrome', 18)
# Curved rubber-tipped 3-prong clamp jaws
for jz, jy in ((-0.032, 0.016), (-0.032, -0.016), (0.034, 0.0)):
    tube_curve(m, 'Clamp jaw', [
        (1.66, 1.48, 0.58),
        (1.62, 1.48 + jy, 0.58 + jz),
        (1.56, 1.48 + jy * 0.7, 0.58 + jz * 0.85),
        (1.53, 1.48 + jy * 0.4, 0.58 + jz * 0.42),
    ], radius=0.0045, mat='Rubber', segs=12, samples_per_seg=5)
# Curved ergonomic safety goggles (on left side of bench)
gx, gy, gz = -2.18, 1.048, -0.56
tube_curve(m, 'Goggle visor frame top', [
    (gx - 0.088, gy + 0.024, gz + 0.022),
    (gx - 0.055, gy + 0.028, gz - 0.020),
    (gx,         gy + 0.026, gz - 0.030),
    (gx + 0.055, gy + 0.028, gz - 0.020),
    (gx + 0.088, gy + 0.024, gz + 0.022),
], radius=0.008, mat='Teal', segs=16, samples_per_seg=6)
tube_curve(m, 'Goggle visor frame bot', [
    (gx - 0.088, gy - 0.020, gz + 0.022),
    (gx - 0.052, gy - 0.024, gz - 0.018),
    (gx,         gy - 0.010, gz - 0.026),
    (gx + 0.052, gy - 0.024, gz - 0.018),
    (gx + 0.088, gy - 0.020, gz + 0.022),
], radius=0.007, mat='Teal', segs=16, samples_per_seg=6)
# Curved goggle clear lens & elastic strap
bm_lens = bmesh.new()
lens_pts = [
    (gx - 0.082, gz + 0.016), (gx - 0.052, gz - 0.018), (gx, gz - 0.028),
    (gx + 0.052, gz - 0.018), (gx + 0.082, gz + 0.016)
]
top_v, bot_v = [], []
for lx, lz in lens_pts:
    top_v.append(bm_lens.verts.new(coord((lx, gy + 0.022, lz))))
    bot_v.append(bm_lens.verts.new(coord((lx, gy - 0.018, lz))))
for i in range(len(lens_pts) - 1):
    bm_lens.faces.new((bot_v[i], bot_v[i + 1], top_v[i + 1], top_v[i]))
new_mesh_obj(m, 'Goggle curved lens', bm_lens, 'Glass', smooth=True, subdiv=1)
tube_curve(m, 'Goggle strap', [
    (gx - 0.088, gy, gz + 0.022),
    (gx - 0.115, gy - 0.008, gz + 0.085),
    (gx,         gy - 0.016, gz + 0.135),
    (gx + 0.115, gy - 0.008, gz + 0.085),
    (gx + 0.088, gy, gz + 0.022),
], radius=0.005, mat='DarkSteel', segs=12, samples_per_seg=6)
# Nitrile glove dispenser box with a pulled soft teal glove (replaces blocky glove cubes!)
bx, by, bz = -1.84, 1.055, -0.64
box(m, 'Glove box body', (bx, by, bz), (0.24, 0.090, 0.135), 'Ivory', 0.006)
box(m, 'Glove box stripe', (bx, by, bz + 0.068), (0.23, 0.032, 0.004), 'Teal', 0.001)
box(m, 'Glove box slot', (bx, by + 0.046, bz), (0.125, 0.004, 0.044), 'DarkSteel', 0.002)
# Soft draped nitrile glove emerging from dispenser slot
tube_curve(m, 'Pulled glove puff', [
    (bx, by + 0.042, bz),
    (bx - 0.008, by + 0.072, bz + 0.008),
    (bx + 0.012, by + 0.092, bz + 0.022),
    (bx + 0.038, by + 0.078, bz + 0.038),
], radius=0.018, mat='Glove', segs=18, samples_per_seg=6,
           radius_profile=lambda u: 0.014 + 0.012 * math.sin(u * math.pi))

# ===========================================================================
# 10. REAGENT BOTTLE (Clean single-wall Schott Duran bottle — crystal clear, zero double-shell)
# ===========================================================================
m = module('ReagentBottle')
lathe(m, 'Bottle shell', (0, 0, 0), [
    (0.002, 0.001), (0.002, 0.036), (0.008, 0.043), (0.018, 0.0445),
    (0.196, 0.0445), (0.212, 0.041), (0.228, 0.031), (0.242, 0.0235),
    (0.274, 0.0230), (0.281, 0.0245), (0.283, 0.0215)
], 'Glass', segments=36)
# Signature laboratory blue anti-drip pouring ring
lathe(m, 'Pouring ring', (0, 0, 0), [
    (0.270, 0.0232), (0.273, 0.0256), (0.280, 0.0256), (0.282, 0.0238)
], 'SafetyBlue', segments=32)
# Ergonomic laboratory GL45 ribbed screw cap
lathe(m, 'Screw cap', (0, 0, 0), [
    (0.279, 0.0240), (0.281, 0.0265), (0.310, 0.0265),
    (0.315, 0.0240), (0.316, 0.001)
], 'DarkSteel', segments=32)
for i in range(20):
    a = 2.0 * math.pi * i / 20
    box(m, 'Cap rib', (0.0266 * math.cos(a), 0.296, 0.0266 * math.sin(a)),
        (0.0022, 0.024, 0.0022), 'Rubber', 0.0, rot_unity=(0.0, math.degrees(-a), 0.0), segments=1)

# ===========================================================================
# 10b. REACTION ERLENMEYER FLASK (64-seg single-wall borosilicate + rolled lip + mL graduations)
#      Replaces thick double-walled flask that visually read as two nested flasks.
#      Base sits at local y = -0.009 so vessel root (y=1.02) rests flush on bench top (y=1.01).
# ===========================================================================
m = module('ReactionFlask')
lathe(m, 'Erlenmeyer body', (0, -0.009, 0), [
    (0.000, 0.0010),
    (0.000, 0.0380),
    (0.004, 0.0455),
    (0.011, 0.0490),
    (0.021, 0.0495),
    (0.032, 0.0472),
    (0.056, 0.0398),
    (0.084, 0.0306),
    (0.112, 0.0216),
    (0.128, 0.0176),
    (0.136, 0.0168),
    (0.168, 0.0168),
    (0.173, 0.0182),
    (0.177, 0.0204),
    (0.180, 0.0196),
    (0.181, 0.0174),
    (0.178, 0.0156),
    (0.172, 0.0152),
], 'Glass', segments=64)
# Crisp white ceramic enamel graduation ticks hugging the outer conical wall (+Z side)
def _flask_outer_r(y_rel):
    pts = [(0.021, 0.0495), (0.032, 0.0472), (0.056, 0.0398), (0.084, 0.0306), (0.112, 0.0216)]
    for idx_p in range(1, len(pts)):
        if y_rel <= pts[idx_p][0]:
            t = (y_rel - pts[idx_p - 1][0]) / (pts[idx_p][0] - pts[idx_p - 1][0])
            return pts[idx_p - 1][1] + (pts[idx_p][1] - pts[idx_p - 1][1]) * t
    return 0.0216

for idx_g, gy_rel in enumerate((0.032, 0.052, 0.072, 0.092, 0.106)):
    r_g = _flask_outer_r(gy_rel) + 0.0005
    arc_half = 0.20 if idx_g % 2 == 0 else 0.11
    bm_tick = bmesh.new()
    segs_t = 10
    vb_t, vt_t = [], []
    for k in range(segs_t + 1):
        ang = math.pi * 0.5 + (-arc_half + 2.0 * arc_half * k / segs_t)
        vb_t.append(bm_tick.verts.new(coord((r_g * math.cos(ang), gy_rel - 0.009 - 0.0007, r_g * math.sin(ang)))))
        vt_t.append(bm_tick.verts.new(coord((r_g * math.cos(ang), gy_rel - 0.009 + 0.0007, r_g * math.sin(ang)))))
    for k in range(segs_t):
        f_t = bm_tick.faces.new((vb_t[k], vb_t[k + 1], vt_t[k + 1], vt_t[k]))
        f_t.normal_update()
        if f_t.normal.dot(Vector(coord((0, 0, 1)))) < 0.0:
            f_t.normal_flip()
    new_mesh_obj(m, f'FlaskGrad_{idx_g}', bm_tick, 'Label', smooth=True, keep_normals=True)

# ===========================================================================
# 11. HOTPLATE / MAGNETIC STIRRER (High-detail industrial lab instrument)
# ===========================================================================
m = module('Hotplate')
# Low-profile sloped die-cast housing with side cooling vents
box(m, 'Hotplate lower chassis', (0, 0.042, -0.015), (0.41, 0.078, 0.31), 'Ivory', 0.012)
box(m, 'Hotplate dark trim', (0, 0.088, -0.020), (0.40, 0.024, 0.30), 'DarkSteel', 0.006)
# Side ventilation slots
for sx in (-0.206, 0.206):
    for sz in (-0.09, -0.05, -0.01, 0.03, 0.07):
        box(m, 'Cooling vent', (sx, 0.044, sz), (0.006, 0.038, 0.016), 'DarkSteel', 0.001)
# Precision white ceramic heating plate with glowing thermal indicator ring
cylinder(m, 'Heating plate bezel', (0, 0.112, -0.028), 0.106, 0.020, 'Steel', 48, 0.004)
cylinder(m, 'Ceramic top plate', (0, 0.128, -0.028), 0.098, 0.018, 'Ceramic', 56, 0.005)
lathe(m, 'Thermal warning ring', (0, 0.1375, -0.028), [
    (0.0, 0.082), (0.002, 0.082), (0.002, 0.076), (0.0, 0.076)
], 'HeatGlow', segments=56)
# Angled ergonomic front control fascia (facing +Z)
box(m, 'Control deck', (0, 0.044, 0.155), (0.40, 0.082, 0.075), 'DarkSteel', 0.008, rot_unity=(-26.0, 0.0, 0.0))
textured_quad(m, 'HotplateLED', (0, 0.064, 0.194), (1, 0, 0), (0, 0.90, -0.44), 0.135, 0.048, 'HotplateScreen', face_unity_dir=(0, 0.44, 0.90))
# Two knurled precision metallic rotary dials (Heat & Stir) with pointer lines
for dx, ring_mat in ((-0.125, 'HeatGlow'), (0.125, 'StatusGlow')):
    cylinder(m, 'Dial ring', (dx, 0.054, 0.190), 0.026, 0.006, ring_mat, 32, 0.001, axis='Z')
    cylinder(m, 'Dial knob', (dx, 0.058, 0.204), 0.021, 0.024, 'Chrome', 32, 0.003, axis='Z')
    cylinder(m, 'Dial cap', (dx, 0.061, 0.217), 0.017, 0.004, 'DarkSteel', 28, 0.001, axis='Z')
    box(m, 'Dial pointer', (dx, 0.070, 0.219), (0.004, 0.014, 0.003), 'Ivory', 0.0005)
# Rocker power switch & rubber levelling feet
box(m, 'Power switch', (0.172, 0.030, 0.184), (0.018, 0.024, 0.012), 'SafetyRed', 0.002)
for fx in (-0.165, 0.165):
    for fz in (-0.125, 0.135):
        cylinder(m, 'Rubber foot', (fx, 0.002, fz), 0.022, 0.014, 'Rubber', 24, 0.003)
# Rear stainless temperature-probe support mast & probe clamp
cylinder(m, 'Mast socket', (0.0, 0.115, -0.158), 0.016, 0.026, 'Chrome', 20, 0.002)
pipe(m, 'Probe mast', (0.0, 0.12, -0.158), (0.0, 0.44, -0.158), 0.0065, 'Chrome', 18, cap_bevel=True)
box(m, 'Probe clamp', (0.0, 0.36, -0.158), (0.032, 0.026, 0.030), 'DarkSteel', 0.003)
pipe(m, 'Probe arm', (0.0, 0.36, -0.158), (0.0, 0.36, -0.055), 0.005, 'Chrome', 14)
pipe(m, 'Temp sensor probe', (0.0, 0.38, -0.055), (0.0, 0.22, -0.055), 0.003, 'Steel', 14)

# ===========================================================================
# 12. GAS WASH TRAIN (High-detail Dreschel scrubber bottles, bent glass tubes, pressure gauge)
# ===========================================================================
m = module('GasWashTrain')
# Stainless tray base with raised lip & twin bottle clamping collars
box(m, 'Wash train base', (0, 0.020, 0), (0.76, 0.034, 0.28), 'DarkSteel', 0.007)
box(m, 'Wash train tray top', (0, 0.039, 0), (0.72, 0.008, 0.24), 'Steel', 0.003)
# Back support frame & manifold bracket
for x in (-0.33, 0.33):
    pipe(m, 'Frame post', (x, 0.035, -0.105), (x, 0.46, -0.105), 0.009, 'Chrome', 18, cap_bevel=True)
pipe(m, 'Frame top bar', (-0.34, 0.44, -0.105), (0.34, 0.44, -0.105), 0.009, 'Chrome', 18, cap_bevel=True)
# Two detailed Dreschel borosilicate gas-washing bottles
for bx in (-0.20, 0.20):
    # Bottle clamping cradle ring
    lathe(m, 'Bottle cradle', (bx, 0.042, 0.015), [
        (0.0, 0.062), (0.016, 0.062), (0.016, 0.057), (0.0, 0.057)
    ], 'Teal', segments=40)
    # Borosilicate wash bottle shell (clean single-wall 56-segment smooth lathe)
    lathe(m, 'Wash bottle glass', (bx, 0.044, 0.015), [
        (0.002, 0.001), (0.002, 0.048), (0.010, 0.055), (0.245, 0.055),
        (0.275, 0.030), (0.320, 0.028), (0.326, 0.031), (0.326, 0.026)
    ], 'Glass', segments=56)
    # Translucent emerald alkaline scrubbing solution inside each bottle
    lathe(m, 'Scrubber solution', (bx, 0.056, 0.015), [
        (0.0, 0.001), (0.0, 0.049), (0.140, 0.049), (0.143, 0.047), (0.140, 0.001)
    ], 'ScrubberLiquid', segments=48)
    # Ground PTFE double-port head stopper & retaining clamp
    lathe(m, 'Wash stopper', (bx, 0.345, 0.015), [
        (0.0, 0.024), (0.032, 0.028), (0.044, 0.032), (0.054, 0.030), (0.056, 0.001)
    ], 'Rubber', segments=36)
    # Internal glass dip tube with porous frit diffuser cylinder at bottom
    pipe(m, 'Glass dip tube', (bx - 0.012, 0.395, 0.015), (bx - 0.012, 0.088, 0.015), 0.0055, 'Glass', 16)
    cylinder(m, 'Frit diffuser', (bx - 0.012, 0.082, 0.015), 0.011, 0.022, 'Ceramic', 20, 0.003)
    # Support collar linking bottle neck to back rail
    pipe(m, 'Neck clamp rod', (bx, 0.335, -0.105), (bx, 0.335, -0.016), 0.006, 'Chrome', 14)
    lathe(m, 'Neck clamp ring', (bx, 0.326, 0.015), [
        (0.0, 0.034), (0.016, 0.034), (0.016, 0.029), (0.0, 0.029)
    ], 'DarkSteel', segments=32)
# Smooth bent borosilicate glass & silicone interconnecting tubing
tube_curve(m, 'Interconnect glass arch', [
    (-0.188, 0.395, 0.015),
    (-0.185, 0.465, 0.015),
    (-0.08,  0.495, 0.015),
    (0.08,   0.495, 0.015),
    (0.185,  0.465, 0.015),
    (0.188,  0.395, 0.015),
], radius=0.007, mat='Glass', segs=20, samples_per_seg=8)
# Intake hose curving smoothly toward fume hood vessel
tube_curve(m, 'Hood intake tube', [
    (-0.212, 0.395, 0.015),
    (-0.225, 0.475, 0.015),
    (-0.32,  0.545, 0.025),
    (-0.46,  0.575, 0.045),
], radius=0.0085, mat='Teal', segs=20, samples_per_seg=8)
# Exhaust line curving to rear manifold
tube_curve(m, 'Exhaust return tube', [
    (0.212, 0.395, 0.015),
    (0.230, 0.470, -0.020),
    (0.290, 0.490, -0.105),
    (0.310, 0.340, -0.105),
], radius=0.0075, mat='Teal', segs=18, samples_per_seg=8)
# Precision analog pressure gauge mounted at center of back bar (facing +Z)
cylinder(m, 'Gauge body', (0.0, 0.44, -0.082), 0.048, 0.032, 'Chrome', 36, 0.004, axis='Z')
cylinder(m, 'Gauge dial face', (0.0, 0.44, -0.065), 0.041, 0.004, 'Label', 36, 0.001, axis='Z')
pipe(m, 'Gauge needle', (0.0, 0.44, -0.061), (0.022, 0.462, -0.061), 0.0025, 'SafetyRed', 10)
cylinder(m, 'Gauge glass', (0.0, 0.44, -0.060), 0.043, 0.003, 'Glass', 36, 0.0, axis='Z')
cylinder(m, 'Gauge green LED', (0.0, 0.375, -0.090), 0.008, 0.008, 'StatusGlow', 16, 0.002, axis='Z')

# ===========================================================================
# 13. PPE CABINET WITH LAB COAT, DUAL-CARTRIDGE RESPIRATOR & SAFETY GEAR
#     Front faces local -Z (matching ProceduralLabPropFactory.CreatePpeDisplay!)
# ===========================================================================
m = module('PpeLocker')
# Architectural safety locker carcass
box(m, 'Locker back', (0, 1.08, 0.155), (1.16, 2.16, 0.065), 'Ivory', 0.006)
for sx in (-0.565, 0.565):
    box(m, 'Locker side', (sx, 1.08, 0.0), (0.065, 2.16, 0.38), 'Ivory', 0.006)
box(m, 'Locker top', (0, 2.14, 0.0), (1.20, 0.075, 0.39), 'DarkSteel', 0.006)
box(m, 'Locker base', (0, 0.045, 0.0), (1.20, 0.090, 0.39), 'DarkSteel', 0.006)
# Illuminated safety status header bar
box(m, 'PPE status LED', (0, 2.10, -0.196), (0.86, 0.018, 0.012), 'StatusGlow', 0.002)
# Glass front door frame (openable showcase look) + sleek chrome handle
for fx in (-0.545, 0.545):
    box(m, 'Door stile', (fx, 1.09, -0.185), (0.042, 2.02, 0.022), 'DarkSteel', 0.004)
for fy in (0.105, 2.065):
    box(m, 'Door rail', (0, fy, -0.185), (1.12, 0.042, 0.022), 'DarkSteel', 0.004)
box(m, 'Door showcase glass', (0, 1.085, -0.185), (1.04, 1.92, 0.005), 'Glass', 0.0)
curved_handle(m, 'Locker handle', (0.495, 1.12, -0.196), 0.04, 0.034, -1, 'Chrome', 0.006)
# Upper stainless coat hanger rail & shelf
pipe(m, 'Hanger rail', (-0.52, 1.92, 0.0), (0.52, 1.92, 0.0), 0.012, 'Chrome', 20)
box(m, 'Lower gear shelf', (0, 0.48, 0.01), (1.06, 0.028, 0.32), 'Steel', 0.004)
# Sculpted draped chemical-resistant protective coat / coverall hanging on wooden/chrome hanger
tube_curve(m, 'Coat hanger', [
    (-0.24, 1.78, -0.02),
    (-0.08, 1.84, -0.02),
    (0.0,   1.91, -0.01),
    (0.08,  1.84, -0.02),
    (0.24,  1.78, -0.02),
], radius=0.008, mat='Chrome', segs=14, samples_per_seg=5)
# Lofted tailored protective coverall torso with natural fabric taper & gentle pleats
bm_coat = bmesh.new()
coat_levels = [
    (1.80, 0.14, 0.065),
    (1.74, 0.24, 0.090),
    (1.56, 0.25, 0.100),
    (1.30, 0.22, 0.095),
    (1.02, 0.24, 0.102),
    (0.68, 0.27, 0.108),
]
coat_segs = 32
coat_rings = []
for cy, rx, rz in coat_levels:
    ring = []
    for i in range(coat_segs):
        a = 2.0 * math.pi * i / coat_segs
        pleat = 1.0 + 0.045 * math.sin(a * 6.0) * (1.80 - cy)
        px = -0.14 + rx * pleat * math.cos(a)
        pz = -0.02 + rz * pleat * math.sin(a)
        ring.append(bm_coat.verts.new(coord((px, cy, pz))))
    coat_rings.append(ring)
for j in range(len(coat_rings) - 1):
    for i in range(coat_segs):
        ni = (i + 1) % coat_segs
        bm_coat.faces.new((coat_rings[j][i], coat_rings[j][ni], coat_rings[j + 1][ni], coat_rings[j + 1][i]))
new_mesh_obj(m, 'Protective suit body', bm_coat, 'SafetyYellow', smooth=True)
# Draped sleeves & collar & reflective safety bands
for sx in (-1, 1):
    tube_curve(m, 'Suit sleeve', [
        (-0.14 + sx * 0.21, 1.74, -0.02),
        (-0.14 + sx * 0.27, 1.50, -0.025),
        (-0.14 + sx * 0.29, 1.24, -0.02),
        (-0.14 + sx * 0.28, 1.02, -0.01),
    ], radius=0.058, mat='SafetyYellow', segs=20, samples_per_seg=6,
               radius_profile=lambda u: 0.062 - 0.014 * u)
    cylinder(m, 'Sleeve cuff', (-0.14 + sx * 0.28, 1.00, -0.01), 0.048, 0.032, 'DarkSteel', 24, 0.003)
box(m, 'High-vis chest stripe', (-0.14, 1.48, -0.118), (0.40, 0.042, 0.012), 'Steel', 0.003)
box(m, 'Front zipper strip', (-0.14, 1.25, -0.120), (0.024, 1.06, 0.010), 'DarkSteel', 0.002)
# Detailed Dual-Cartridge Chemical Respirator mounted on right side display bracket!
rx, ry, rz = 0.30, 1.46, -0.03
box(m, 'Respirator mount shelf', (rx, 1.32, 0.02), (0.34, 0.024, 0.28), 'Steel', 0.004)
# Contoured half/full facepiece mask & polycarbonate visor
sphere(m, 'Respirator facepiece', (rx, ry + 0.02, rz), 0.092, 'DarkSteel', 28, 18, scale=(0.95, 1.15, 0.85))
sphere(m, 'Respirator visor', (rx, ry + 0.06, rz - 0.055), 0.072, 'Glass', 24, 14, scale=(1.12, 0.72, 0.55))
cylinder(m, 'Exhale valve', (rx, ry - 0.04, rz - 0.082), 0.026, 0.024, 'Rubber', 24, 0.004, axis='Z')
# Twin angled organic-vapor / acid-gas filter cartridges with ANSI yellow bands
for sx in (-1, 1):
    cx_f = rx + sx * 0.088
    cylinder(m, 'Filter cartridge', (cx_f, ry - 0.035, rz - 0.065), 0.042, 0.048, 'DarkSteel', 28, 0.005, axis='Z')
    cylinder(m, 'Filter ANSI band', (cx_f, ry - 0.035, rz - 0.070), 0.044, 0.014, 'SafetyYellow', 28, 0.002, axis='Z')
    cylinder(m, 'Filter intake cap', (cx_f, ry - 0.035, rz - 0.090), 0.036, 0.006, 'Rubber', 24, 0.001, axis='Z')
# Safety boots neatly placed on bottom floor of cabinet
for bx in (-0.28, -0.06):
    cylinder(m, 'Boot shaft', (bx, 0.22, -0.01), 0.058, 0.24, 'Rubber', 24, 0.006)
    box(m, 'Boot vamp', (bx, 0.125, -0.065), (0.115, 0.085, 0.20), 'Rubber', 0.018)
    box(m, 'Boot sole', (bx, 0.092, -0.065), (0.122, 0.022, 0.215), 'SafetyYellow', 0.004)
# Spare nitrile gloves & face shield folded neatly on lower gear shelf
for gx_s in (0.16, 0.34):
    box(m, 'Spare glove pack', (gx_s, 0.52, -0.02), (0.14, 0.048, 0.22), 'Glove', 0.010)

# ===========================================================================
# 14. EMERGENCY SHOWER & EYEWASH STATION (ANSI green standpipe, deluge bell, eyewash bowl)
# ===========================================================================
m = module('EmergencyShower')
# Anchor at world (-5.25, 0.0, 4.95)
cylinder(m, 'Floor mounting flange', (0, 0.014, 0), 0.115, 0.026, 'DarkSteel', 32, 0.004)
for i in range(4):
    a = math.pi * 0.25 + i * math.pi * 0.5
    cylinder(m, 'Anchor bolt', (0.085 * math.cos(a), 0.030, 0.085 * math.sin(a)), 0.009, 0.014, 'Chrome', 10, 0.001)
# Vertical ANSI safety-green standpipe rising to arched deluge shower head
pipe(m, 'Main standpipe', (0, 0.02, 0), (0, 2.95, 0), 0.024, 'SafetyGreen', 28)
tube_curve(m, 'Overhead elbow', [
    (0.0, 2.90, 0.0),
    (0.0, 3.16, 0.0),
    (0.18, 3.22, -0.18),
    (0.32, 3.16, -0.32),
    (0.34, 3.04, -0.34),
], radius=0.022, mat='SafetyGreen', segs=24, samples_per_seg=8)
# High-flow deluge shower bell head
lathe(m, 'Shower deluge bell', (0.34, 2.86, -0.34), [
    (0.0, 0.135), (0.014, 0.142), (0.038, 0.128), (0.115, 0.052),
    (0.165, 0.028), (0.190, 0.026)
], 'SafetyYellow', segments=48)
cylinder(m, 'Shower spray plate', (0.34, 2.865, -0.34), 0.125, 0.008, 'Chrome', 40, 0.002)
# Rigid pull rod & triangular pull handle
pipe(m, 'Activation valve body', (0.16, 3.18, -0.16), (0.28, 3.18, -0.02), 0.018, 'Chrome', 18)
pipe(m, 'Pull rod', (0.26, 3.16, -0.04), (0.26, 1.98, -0.04), 0.0055, 'Chrome', 14)
tube_curve(m, 'Triangle pull handle', [
    (0.26, 1.98, -0.04),
    (0.34, 1.84, -0.04),
    (0.18, 1.84, -0.04),
    (0.26, 1.98, -0.04),
], radius=0.006, mat='SafetyYellow', segs=14, samples_per_seg=4)
# Integrated stainless eyewash bowl at y=1.02 facing toward lab center (+X/-Z)
pipe(m, 'Eyewash arm', (0.0, 0.96, 0.0), (0.22, 0.96, -0.22), 0.018, 'SafetyGreen', 20)
lathe(m, 'Eyewash stainless bowl', (0.22, 0.94, -0.22), [
    (0.0, 0.032), (0.035, 0.095), (0.095, 0.155), (0.112, 0.165),
    (0.116, 0.156), (0.090, 0.142), (0.030, 0.082), (0.012, 0.025)
], 'Chrome', segments=48)
# Twin eyewash aerator heads with yellow dust caps & green push flag paddle
for side in (-1, 1):
    ex = 0.22 + side * 0.055
    ez = -0.22 + side * 0.055
    pipe(m, 'Eyewash nozzle', (0.22, 0.98, -0.22), (ex, 1.055, ez), 0.008, 'Chrome', 14)
    cylinder(m, 'Dust cap', (ex, 1.066, ez), 0.016, 0.016, 'SafetyYellow', 20, 0.003)
box(m, 'Push flag paddle', (0.38, 1.07, -0.14), (0.016, 0.11, 0.11), 'SafetyGreen', 0.004)
# High-visibility green safety sign mounted beside shower
box(m, 'Safety plaque back', (-1.54, 2.55, 0.47), (0.024, 0.54, 0.54), 'SafetyGreen', 0.006)
box(m, 'Safety plaque border', (-1.525, 2.55, 0.47), (0.008, 0.48, 0.48), 'Ivory', 0.002)
box(m, 'Safety plaque inner', (-1.519, 2.55, 0.47), (0.006, 0.44, 0.44), 'SafetyGreen', 0.002)

# ===========================================================================
# 15. ANALYSIS STATION (Resin counter, Binocular Compound Microscope, UV-Vis Monitor, Analytical Balance)
#     Anchor placed at world (5.35, 0.0, -2.50); lab interior is toward -X
# ===========================================================================
m = module('AnalysisStation')
# Architectural counter & matching under-counter cabinets
box(m, 'Analysis slab', (0.0, 0.99, 0.0), (2.60, 0.08, 2.50), 'Worktop', 0.012)
box(m, 'Analysis undertop', (0.0, 0.915, 0.0), (2.48, 0.06, 2.38), 'DarkSteel', 0.004)
for sx in (-1.12, 1.12):
    for sz in (-1.08, 1.08):
        box(m, 'Analysis leg', (sx, 0.455, sz), (0.085, 0.85, 0.085), 'DarkSteel', 0.005)
        cylinder(m, 'Analysis foot', (sx, 0.014, sz), 0.048, 0.022, 'Rubber', 24, 0.003)
# Under-counter lab drawer units facing -X
for cz in (-0.56, 0.56):
    box(m, 'Analysis cab', (0.05, 0.46, cz), (2.10, 0.77, 0.96), 'Ivory', 0.006)
    for y, h in ((0.74, 0.16), (0.50, 0.28), (0.22, 0.25)):
        box(m, 'Analysis drawer', (-1.01, y, cz), (0.022, h - 0.016, 0.90), 'Ivory', 0.004)
        pipe(m, 'Analysis drawer pull', (-1.045, y + 0.025, cz - 0.12), (-1.045, y + 0.025, cz + 0.12), 0.007, 'Chrome', 16)
box(m, 'Analysis teal fascia', (-1.22, 0.875, 0.0), (0.018, 0.030, 2.42), 'Teal', 0.003)

# --- HERO PROP: BINOCULAR COMPOUND MICROSCOPE (positioned at local (-0.35, 1.03, 0.22), facing -X) ---
mx, my, mz = -0.35, 1.03, 0.22
# Sculpted cast-alloy horseshoe base
box(m, 'Microscope base main', (mx + 0.02, my + 0.026, mz), (0.26, 0.048, 0.20), 'Ivory', 0.014)
box(m, 'Microscope base trim', (mx + 0.02, my + 0.008, mz), (0.27, 0.016, 0.21), 'DarkSteel', 0.005)
# Built-in Köhler illuminator lamp & glowing condenser lens
cylinder(m, 'Illuminator housing', (mx - 0.045, my + 0.058, mz), 0.036, 0.024, 'DarkSteel', 32, 0.003)
cylinder(m, 'Illuminator LED lens', (mx - 0.045, my + 0.072, mz), 0.024, 0.006, 'Diffuser', 28, 0.001)
# Ergonomic C-curved optical spine arm
tube_curve(m, 'Microscope C-arm', [
    (mx + 0.10, my + 0.045, mz),
    (mx + 0.13, my + 0.16,  mz),
    (mx + 0.11, my + 0.29,  mz),
    (mx + 0.04, my + 0.36,  mz),
    (mx - 0.04, my + 0.36,  mz),
], radius=0.032, mat='Ivory', segs=28, samples_per_seg=10,
           radius_profile=lambda u: 0.036 - 0.008 * abs(u - 0.45))
# Dual-side coaxial coarse & fine focus knobs
for side in (-1, 1):
    cylinder(m, 'Coarse focus knob', (mx + 0.105, my + 0.145, mz + side * 0.046), 0.028, 0.022, 'DarkSteel', 28, 0.004, axis='Z')
    cylinder(m, 'Fine focus knob', (mx + 0.105, my + 0.145, mz + side * 0.064), 0.016, 0.018, 'Chrome', 24, 0.003, axis='Z')
# Mechanical XY specimen stage with glass slide & spring clips
box(m, 'Mechanical stage', (mx - 0.035, my + 0.190, mz), (0.165, 0.016, 0.155), 'DarkSteel', 0.003)
box(m, 'Glass slide', (mx - 0.040, my + 0.200, mz), (0.032, 0.003, 0.088), 'Glass', 0.0)
box(m, 'Stage vernier', (mx - 0.095, my + 0.199, mz + 0.040), (0.032, 0.008, 0.065), 'Chrome', 0.001)
cylinder(m, 'Abbe condenser', (mx - 0.045, my + 0.160, mz), 0.032, 0.040, 'DarkSteel', 28, 0.003)
# Revolving turret nosepiece with 3 colour-coded objectives (4x Red, 10x Yellow, 40x Blue)
cylinder(m, 'Revolving nosepiece', (mx - 0.045, my + 0.312, mz), 0.044, 0.022, 'DarkSteel', 32, 0.004)
for idx, (ang_deg, ring_c, length) in enumerate(((0, 'SafetyRed', 0.048), (120, 'SafetyYellow', 0.056), (240, 'SafetyBlue', 0.064))):
    a = math.radians(ang_deg)
    ox = mx - 0.045 + 0.024 * math.cos(a)
    oz = mz + 0.024 * math.sin(a)
    cylinder(m, f'Objective_{idx}', (ox, my + 0.300 - length * 0.5, oz), 0.011, length, 'Chrome', 22, 0.002)
    cylinder(m, f'ObjRing_{idx}', (ox, my + 0.282, oz), 0.0122, 0.006, ring_c, 22, 0.001)
# Siedentopf binocular prism head & dual inclined 45-degree eyepieces facing -X
box(m, 'Prism head', (mx - 0.055, my + 0.388, mz), (0.115, 0.068, 0.095), 'Ivory', 0.012, rot_unity=(0, 0, 12))
for side in (-1, 1):
    ey_start = (mx - 0.095, my + 0.402, mz + side * 0.032)
    ey_end = (mx - 0.175, my + 0.478, mz + side * 0.034)
    pipe(m, 'Eyepiece tube', ey_start, ey_end, 0.016, 'DarkSteel', 24)
    cylinder(m, 'Eyepiece rubber cup', ey_end, 0.020, 0.016, 'Rubber', 24, 0.004, axis='X')

# --- HERO PROP: UV-VIS SPECTROPHOTOMETER DISPLAY MONITOR (local (0.45, 1.03, -0.08), facing -X into lab) ---
sx_m, sy_m, sz_m = 0.45, 1.03, -0.08
box(m, 'Monitor base', (sx_m, sy_m + 0.012, sz_m), (0.28, 0.020, 0.42), 'Steel', 0.006)
tube_curve(m, 'Monitor neck', [
    (sx_m + 0.06, sy_m + 0.020, sz_m),
    (sx_m + 0.09, sy_m + 0.24,  sz_m),
    (sx_m + 0.04, sy_m + 0.46,  sz_m),
], radius=0.022, mat='Steel', segs=20, samples_per_seg=6)
box(m, 'Monitor chassis', (sx_m + 0.015, sy_m + 0.56, sz_m), (0.036, 0.72, 1.24), 'DarkSteel', 0.010)
box(m, 'Monitor bezel', (sx_m - 0.004, sy_m + 0.56, sz_m), (0.010, 0.69, 1.21), 'Rubber', 0.003)
textured_quad(m, 'SpectrumDisplay', (sx_m - 0.012, sy_m + 0.56, sz_m), (0, 0, -1), (0, 1, 0), 1.15, 0.63, 'AnalysisScreen', face_unity_dir=(-1, 0, 0))
box(m, 'Monitor power LED', (sx_m - 0.010, sy_m + 0.218, sz_m + 0.52), (0.004, 0.006, 0.022), 'StatusGlow', 0.0)

# --- HERO PROP: ANALYTICAL MICROBALANCE WITH DRAFT SHIELD (local (-0.38, 1.03, -0.68)) ---
ax, ay, az = -0.38, 1.03, -0.68
box(m, 'Balance base', (ax, ay + 0.038, az), (0.26, 0.072, 0.30), 'Ivory', 0.010)
box(m, 'Balance front bezel', (ax - 0.135, ay + 0.034, az), (0.036, 0.056, 0.24), 'DarkSteel', 0.006, rot_unity=(0, 0, 22))
box(m, 'Balance readout', (ax - 0.155, ay + 0.042, az), (0.006, 0.028, 0.14), 'StatusGlow', 0.001)
cylinder(m, 'Weighing pan', (ax + 0.01, ay + 0.088, az), 0.058, 0.010, 'Chrome', 36, 0.002)
# 3-sided borosilicate draft shield chamber
for px_b, pz_b in ((-0.10, -0.11), (-0.10, 0.11), (0.11, -0.11), (0.11, 0.11)):
    pipe(m, 'Shield pillar', (ax + px_b, ay + 0.072, az + pz_b), (ax + px_b, ay + 0.33, az + pz_b), 0.006, 'Chrome', 14)
box(m, 'Shield roof frame', (ax + 0.005, ay + 0.332, az), (0.225, 0.012, 0.235), 'DarkSteel', 0.003)
box(m, 'Shield glass left', (ax + 0.005, ay + 0.20, az - 0.112), (0.205, 0.25, 0.004), 'Glass', 0.0)
box(m, 'Shield glass right', (ax + 0.005, ay + 0.20, az + 0.112), (0.205, 0.25, 0.004), 'Glass', 0.0)
box(m, 'Shield glass front', (ax - 0.102, ay + 0.20, az), (0.004, 0.25, 0.215), 'Glass', 0.0)

# ===========================================================================
# 16. REFERENCE REAGENT BOTTLE RACK (on Analysis Bench, replaces primitive rack)
# ===========================================================================
m = module('ReagentRack')
box(m, 'Rack base', (0, 0.018, 0), (0.82, 0.032, 0.26), 'DarkSteel', 0.006)
box(m, 'Rack liner', (0, 0.036, 0), (0.78, 0.006, 0.22), 'Teal', 0.002)
for rx in (-0.39, 0.39):
    pipe(m, 'Rack post', (rx, 0.030, 0.105), (rx, 0.23, 0.105), 0.008, 'Chrome', 16)
    pipe(m, 'Rack side bar', (rx, 0.125, -0.105), (rx, 0.125, 0.105), 0.006, 'Chrome', 14)
    pipe(m, 'Rack front post', (rx, 0.030, -0.105), (rx, 0.130, -0.105), 0.007, 'Chrome', 14)
pipe(m, 'Rack back rail', (-0.395, 0.22, 0.105), (0.395, 0.22, 0.105), 0.008, 'Chrome', 16)
pipe(m, 'Rack front guard', (-0.395, 0.125, -0.105), (0.395, 0.125, -0.105), 0.006, 'Chrome', 14)
for idx in range(5):
    bx = -0.31 + idx * 0.155
    gmat = 'Amber' if idx % 2 == 0 else 'Glass'
    lathe(m, f'RefBottle_{idx}', (bx, 0.039, 0.0), [
        (0.002, 0.001), (0.002, 0.032), (0.008, 0.038), (0.145, 0.038),
        (0.168, 0.020), (0.200, 0.019), (0.205, 0.021), (0.205, 0.017)
    ], gmat, segments=40)
    cylinder(m, f'RefCap_{idx}', (bx, 0.256, 0.0), 0.022, 0.026, 'DarkSteel', 28, 0.003)
    # Curved wraparound label on reference bottle
    bm_lbl = bmesh.new()
    segs_l = 16
    r_l = 0.0392
    for j_y in (0.088, 0.155):
        pass
    bot_lv, top_lv = [], []
    for k in range(segs_l + 1):
        a = -math.pi * 0.5 + (-0.65 + 1.30 * k / segs_l)
        bot_lv.append(bm_lbl.verts.new(coord((bx + r_l * math.cos(a), 0.085, r_l * math.sin(a)))))
        top_lv.append(bm_lbl.verts.new(coord((bx + r_l * math.cos(a), 0.152, r_l * math.sin(a)))))
    for k in range(segs_l):
        bm_lbl.faces.new((bot_lv[k], bot_lv[k + 1], top_lv[k + 1], top_lv[k]))
    new_mesh_obj(m, f'RefLabel_{idx}', bm_lbl, 'Label', smooth=True)

# ===========================================================================
# 17. TEST TUBE RACK (Real circular apertures embracing the 4 approved test tubes)
#     Tube X positions: -0.18, -0.06, +0.06, +0.18; tube radius ~0.012m
# ===========================================================================
m = module('TestTubeRack')
box(m, 'Rack bottom plate', (0, 0.008, 0), (0.56, 0.016, 0.145), 'DarkSteel', 0.004)
for rx in (-0.255, 0.255):
    for rz in (-0.052, 0.052):
        pipe(m, 'Rack pillar', (rx, 0.014, rz), (rx, 0.118, rz), 0.0065, 'Chrome', 16, cap_bevel=True)
        cylinder(m, 'Rack foot pad', (rx, -0.002, rz), 0.010, 0.006, 'Rubber', 16, 0.001)
# Front and back rails forming upper frame + 4 real circular rings around tube positions
for rz in (-0.052, 0.052):
    pipe(m, 'Upper rail', (-0.26, 0.112, rz), (0.26, 0.112, rz), 0.0065, 'Chrome', 16)
    pipe(m, 'Mid rail', (-0.26, 0.060, rz), (0.26, 0.060, rz), 0.005, 'Chrome', 14)
for tx in (-0.18, -0.06, 0.06, 0.18):
    # Precision circular tube holder rings at upper & mid levels (clearance hole radius 0.0175m)
    for ry in (0.106, 0.055):
        lathe(m, 'Tube aperture ring', (tx, ry, 0.0), [
            (0.0, 0.0225), (0.011, 0.0225), (0.011, 0.0175), (0.0, 0.0175)
        ], 'Steel', segments=36)
        for rz in (-0.052, 0.052):
            pipe(m, 'Ring spoke', (tx, ry + 0.0055, math.copysign(0.021, rz)), (tx, ry + 0.0055, rz), 0.0038, 'Steel', 10)
    # Recessed silicone cushion seat on bottom plate
    lathe(m, 'Tube bottom cup', (tx, 0.015, 0.0), [
        (0.0, 0.020), (0.006, 0.020), (0.006, 0.014), (0.0, 0.014)
    ], 'Teal', segments=32)

# ===========================================================================
# 18. POV CHEMIST ARMS & ARTICULATED GLOVED HANDS (Left & Right)
#     Replaces the 1-capsule + 2-sphere primitive hands!
# ===========================================================================
def build_chemist_arm(mod_name, side):
    """side = -1 for Left Arm (thumb on +X), +1 for Right Arm (thumb on -X)."""
    m = module(mod_name)
    inward = -side  # +1 for Left Arm, -1 for Right Arm

    # 1. Tailored lab coat forearm sleeve with subtle natural fabric folds & buttoned cuff
    bm_slv = bmesh.new()
    slv_levels = [
        # (y, z, rx, rz, fold_amp)
        (-0.34, -0.14, 0.078, 0.072, 0.04),
        (-0.24, -0.09, 0.072, 0.066, 0.05),
        (-0.12, -0.04, 0.065, 0.060, 0.06),
        (-0.02,  0.00, 0.058, 0.053, 0.04),
        ( 0.06,  0.015, 0.054, 0.048, 0.02),
        ( 0.095, 0.018, 0.052, 0.045, 0.01),
    ]
    slv_segs = 32
    slv_rings = []
    for sy, sz, rx, rz, famp in slv_levels:
        ring = []
        for i in range(slv_segs):
            a = 2.0 * math.pi * i / slv_segs
            fold = 1.0 + famp * math.sin(a * 5.0 + sy * 12.0)
            px = rx * fold * math.cos(a)
            pz = sz + rz * fold * math.sin(a)
            ring.append(bm_slv.verts.new(coord((px, sy, pz))))
        slv_rings.append(ring)
    for j in range(len(slv_rings) - 1):
        for i in range(slv_segs):
            ni = (i + 1) % slv_segs
            bm_slv.faces.new((slv_rings[j][i], slv_rings[j][ni], slv_rings[j + 1][ni], slv_rings[j + 1][i]))
    new_mesh_obj(m, 'LabCoatSleeve', bm_slv, 'Coat', smooth=True, subdiv=1)
    # Stitched cuff band & small white cuff button on outer side
    cylinder(m, 'SleeveButton', (side * 0.053, 0.072, 0.012), 0.0065, 0.004, 'Ivory', 16, 0.001, axis='X')

    # 2. Beaded nitrile glove cuff & anatomical contoured palm
    lathe(m, 'GloveBeadCuff', (0.0, 0.092, 0.018), [
        (0.0, 0.045), (0.005, 0.0485), (0.010, 0.045), (0.016, 0.043)
    ], 'Glove', segments=36)

    bm_palm = bmesh.new()
    # Cross-sections from wrist (y=0.10) through palm (y=0.19) to knuckle ridge (y=0.225)
    palm_levels = [
        # (cx, y, cz, rx, rz, flat_factor)
        (0.000,         0.098, 0.018, 0.042, 0.034, 0.0),
        (inward * 0.004, 0.135, 0.022, 0.048, 0.028, 0.25),
        (inward * 0.008, 0.175, 0.025, 0.054, 0.023, 0.45),
        (inward * 0.006, 0.212, 0.026, 0.052, 0.019, 0.55),
        (inward * 0.004, 0.228, 0.026, 0.046, 0.015, 0.55),
    ]
    p_segs = 28
    p_rings = []
    for cx, py, cz, rx, rz, ff in palm_levels:
        ring = []
        for i in range(p_segs):
            a = 2.0 * math.pi * i / p_segs
            ca, sa = math.cos(a), math.sin(a)
            # Subtle superellipse flattening for realistic palm back & cup
            sx_p = math.copysign(abs(ca) ** (1.0 - ff * 0.35), ca)
            sz_p = math.copysign(abs(sa) ** (1.0 - ff * 0.25), sa)
            # Gentle cupping curve toward palm interior (+Z)
            cup = 0.006 * (1.0 - ca * ca) * ff
            ring.append(bm_palm.verts.new(coord((cx + rx * sx_p, py, cz + rz * sz_p + cup))))
        p_rings.append(ring)
    for j in range(len(p_rings) - 1):
        for i in range(p_segs):
            ni = (i + 1) % p_segs
            bm_palm.faces.new((p_rings[j][i], p_rings[j][ni], p_rings[j + 1][ni], p_rings[j + 1][i]))
    # Cap top knuckle bridge smoothly
    c_top = bm_palm.verts.new(coord((inward * 0.004, 0.233, 0.026)))
    for i in range(p_segs):
        ni = (i + 1) % p_segs
        bm_palm.faces.new((c_top, p_rings[-1][i], p_rings[-1][ni]))
    new_mesh_obj(m, 'GlovePalm', bm_palm, 'Glove', smooth=True, subdiv=1)

    # 3. Four articulated fingers (Index, Middle, Ring, Pinky) curling naturally
    # Right arm curls slightly inward to embrace held bottle gracefully
    finger_specs = [
        # (name, x_offset, length, base_r, curl_in)
        ('Index',  inward * 0.036, 0.088, 0.0115, 0.038),
        ('Middle', inward * 0.012, 0.096, 0.0120, 0.044),
        ('Ring',  -inward * 0.013, 0.088, 0.0112, 0.048),
        ('Pinky', -inward * 0.036, 0.072, 0.0098, 0.050),
    ]
    for fname, fx, flen, fr, curl in finger_specs:
        # Three-phalanx ergonomic curve curving forward & slightly inward
        pts = [
            (fx,                  0.216,               0.025),
            (fx + inward * 0.004, 0.216 + flen * 0.42, 0.028 + curl * 0.22),
            (fx + inward * 0.012, 0.216 + flen * 0.78, 0.026 + curl * 0.72),
            (fx + inward * 0.022, 0.216 + flen * 0.94, 0.014 + curl * 1.15),
        ]
        tube_curve(
            m, f'Finger_{fname}', pts, radius=fr, mat='Glove',
            segs=18, samples_per_seg=6, cap=True,
            radius_profile=lambda u, br=fr: br * (1.0 - 0.26 * u) * (0.94 + 0.08 * math.sin(u * math.pi * 3.0))
        )
        # Rounded fingertip pad
        tip = pts[-1]
        sphere(m, f'Tip_{fname}', tip, fr * 0.74, 'Glove', 14, 10)

    # 4. Opposable articulated thumb with thenar eminence pad
    thumb_pts = [
        (inward * 0.038, 0.140, 0.028),
        (inward * 0.062, 0.168, 0.042),
        (inward * 0.072, 0.198, 0.054),
        (inward * 0.066, 0.226, 0.058),
    ]
    tube_curve(
        m, 'Thumb', thumb_pts, radius=0.014, mat='Glove',
        segs=18, samples_per_seg=6, cap=True,
        radius_profile=lambda u: 0.0155 * (1.0 - 0.28 * u)
    )
    sphere(m, 'ThumbTip', thumb_pts[-1], 0.011, 'Glove', 14, 10)

build_chemist_arm('ChemistArmLeft', side=-1)
build_chemist_arm('ChemistArmRight', side=1)

# ===========================================================================
# MERGE PURE-BMESH GROUPS BY MODULE & MATERIAL + WORLD-METRE BOX UVs
# ===========================================================================
def merge_bmeshes_to_object(mod_name, mat_name, items):
    merged = bmesh.new()
    dst_uv = merged.loops.layers.uv.new('UVMap')
    uv_scale = 0.5 if mat_name == 'Tile' else (0.75 if mat_name in ('Worktop', 'Ivory') else 1.2)

    for src_bm, has_custom_uv in items:
        src_uv = src_bm.loops.layers.uv.active
        vmap = {}
        for v in src_bm.verts:
            vmap[v] = merged.verts.new(v.co)
        for f in src_bm.faces:
            try:
                nf = merged.faces.new([vmap[v] for v in f.verts])
            except ValueError:
                continue
            nf.smooth = f.smooth
            if has_custom_uv and src_uv is not None:
                for sl, dl in zip(f.loops, nf.loops):
                    dl[dst_uv].uv = sl[src_uv].uv
            else:
                n = f.normal
                ax, ay, az = abs(n.x), abs(n.y), abs(n.z)
                for dl in nf.loops:
                    co = dl.vert.co
                    if az >= ax and az >= ay:
                        dl[dst_uv].uv = (co.x * uv_scale, co.y * uv_scale)
                    elif ax >= ay and ax >= az:
                        dl[dst_uv].uv = (co.y * uv_scale, co.z * uv_scale)
                    else:
                        dl[dst_uv].uv = (co.x * uv_scale, co.z * uv_scale)
        src_bm.free()

    mesh = bpy.data.meshes.new(f'{mod_name}_{mat_name}')
    merged.to_mesh(mesh)
    merged.free()
    mesh.materials.append(materials[mat_name])

    obj = bpy.data.objects.new(f'{mod_name}_{mat_name}', mesh)
    scene.collection.objects.link(obj)
    obj.parent = modules[mod_name]
    return obj

audits = []
for name, empty in modules.items():
    for mat_name, items in module_bmeshes[name].items():
        obj = merge_bmeshes_to_object(name, mat_name, items)
        audits.append({
            'module': name,
            'material': mat_name,
            'vertices': len(obj.data.vertices),
            'polygons': len(obj.data.polygons),
            'uvSets': len(obj.data.uv_layers),
        })

print(f'GEOMETRY_READY modules={len(modules)} meshes={len(audits)} verts={sum(a["vertices"] for a in audits)}', flush=True)

# ===========================================================================
# DETERMINISTIC HIGH-RESOLUTION PROCEDURAL PBR TEXTURES (NO EXTERNAL IMAGES)
# ===========================================================================
def save_rgba_png(name, array_rgba, non_color=False):
    h, w, _ = array_rgba.shape
    img = bpy.data.images.new(name, width=w, height=h, alpha=True)
    if non_color:
        img.colorspace_settings.name = 'Non-Color'
    # Blender image buffers are bottom-to-top; flip vertically for standard top-down drawings
    img.pixels.foreach_set(np.clip(array_rgba, 0.0, 1.0).astype(np.float32).ravel())
    img.filepath_raw = str(RUNTIME / f'{name}.png')
    img.file_format = 'PNG'
    img.save()
    return img

def tileable_fbm(rng, size, octaves=(4, 16, 64, 256), weights=(0.45, 0.30, 0.16, 0.09)):
    """Fast deterministic tileable multi-octave value noise using bilinear grid upsampling."""
    acc = np.zeros((size, size), dtype=np.float32)
    coords = np.linspace(0.0, 1.0, size, endpoint=False, dtype=np.float32)
    for freq, w in zip(octaves, weights):
        grid = rng.random((freq, freq), dtype=np.float32)
        g_idx = coords * freq
        i0 = np.floor(g_idx).astype(np.int32) % freq
        i1 = (i0 + 1) % freq
        f = g_idx - np.floor(g_idx)
        f = f * f * (3.0 - 2.0 * f)
        row0 = grid[i0[:, None], i0[None, :]] * (1.0 - f[None, :]) + grid[i0[:, None], i1[None, :]] * f[None, :]
        row1 = grid[i1[:, None], i0[None, :]] * (1.0 - f[None, :]) + grid[i1[:, None], i1[None, :]] * f[None, :]
        acc += (row0 * (1.0 - f[:, None]) + row1 * f[:, None]) * w
    return acc

def height_to_normal(height, strength=1.5):
    dx = (np.roll(height, -1, axis=1) - np.roll(height, 1, axis=1)) * 0.5 * strength
    dy = (np.roll(height, -1, axis=0) - np.roll(height, 1, axis=0)) * 0.5 * strength
    nx, ny, nz = -dx, -dy, np.ones_like(height)
    inv = 1.0 / np.sqrt(nx * nx + ny * ny + nz * nz)
    out = np.empty(height.shape + (4,), dtype=np.float32)
    out[:, :, 0] = nx * inv * 0.5 + 0.5
    out[:, :, 1] = ny * inv * 0.5 + 0.5
    out[:, :, 2] = nz * inv * 0.5 + 0.5
    out[:, :, 3] = 1.0
    return out

rng = np.random.default_rng(202609)

# 1) 2K Architectural Porcelain Lab Floor Tiles (2x2 tiles per UV unit -> crisp grout & subtle stone grain)
F_SIZE = 1024
fbm_floor = tileable_fbm(rng, F_SIZE, (4, 16, 64, 128), (0.45, 0.28, 0.17, 0.10))
u_f = np.linspace(0.0, 2.0, F_SIZE, endpoint=False, dtype=np.float32)
gx, gy = np.meshgrid(u_f % 1.0, u_f % 1.0)
tile_id_x = np.floor(np.meshgrid(u_f, u_f)[0]).astype(np.int32)
tile_id_y = np.floor(np.meshgrid(u_f, u_f)[1]).astype(np.int32)
tile_var = ((tile_id_x * 7 + tile_id_y * 13) % 4 - 1.5) * 0.012
grout_w = 0.014
grout_mask = np.clip(
    np.maximum(
        1.0 - np.minimum(gx, 1.0 - gx) / grout_w,
        1.0 - np.minimum(gy, 1.0 - gy) / grout_w,
    ),
    0.0, 1.0
)
grout_smooth = grout_mask * grout_mask * (3.0 - 2.0 * grout_mask)
floor_albedo = np.ones((F_SIZE, F_SIZE, 4), dtype=np.float32)
base_tile = np.array([0.88, 0.89, 0.875], dtype=np.float32)
grout_col = np.array([0.60, 0.62, 0.62], dtype=np.float32)
for c in range(3):
    t_col = base_tile[c] + tile_var + (fbm_floor - 0.5) * 0.045
    floor_albedo[:, :, c] = t_col * (1.0 - grout_smooth) + grout_col[c] * grout_smooth
save_rgba_png('Floor_Albedo', floor_albedo)
floor_height = (1.0 - grout_smooth * 0.85) + fbm_floor * 0.06
save_rgba_png('Floor_Normal', height_to_normal(floor_height, strength=4.0), non_color=True)
floor_metal = np.zeros((F_SIZE, F_SIZE, 4), dtype=np.float32)
# Unity Standard MetallicGlossMap: R=Metallic (0.04), A=Smoothness (0.58 on porcelain tile, 0.14 in grout)
floor_metal[:, :, 0] = 0.03
floor_metal[:, :, 3] = 0.58 * (1.0 - grout_smooth) + 0.14 * grout_smooth + (fbm_floor - 0.5) * 0.06
save_rgba_png('Floor_Metallic', floor_metal, non_color=True)

# 2) 1K Chemical Epoxy Resin Worktop (deep slate micro-mineral speckle + satin smoothness)
W_SIZE = 1024
fbm_wt = tileable_fbm(rng, W_SIZE, (8, 32, 128, 256), (0.35, 0.30, 0.22, 0.13))
speck = (rng.random((W_SIZE, W_SIZE), dtype=np.float32) > 0.992).astype(np.float32) * 0.08
wt_albedo = np.ones((W_SIZE, W_SIZE, 4), dtype=np.float32)
for c, base in enumerate((0.86, 0.89, 0.91)):
    wt_albedo[:, :, c] = base + (fbm_wt - 0.5) * 0.10 + speck
save_rgba_png('Worktop_Albedo', wt_albedo)
save_rgba_png('Worktop_Normal', height_to_normal(fbm_wt, strength=1.2), non_color=True)
wt_metal = np.zeros((W_SIZE, W_SIZE, 4), dtype=np.float32)
wt_metal[:, :, 0] = 0.05
wt_metal[:, :, 3] = 0.46 + (fbm_wt - 0.5) * 0.10
save_rgba_png('Worktop_Metallic', wt_metal, non_color=True)

# 3) 1K Smooth Architectural Matte Wall Paint
P_SIZE = 1024
fbm_paint = tileable_fbm(rng, P_SIZE, (4, 16, 64, 256), (0.40, 0.25, 0.20, 0.15))
paint_albedo = np.ones((P_SIZE, P_SIZE, 4), dtype=np.float32)
for c, base in enumerate((0.985, 0.982, 0.972)):
    paint_albedo[:, :, c] = base + (fbm_paint - 0.5) * 0.024
save_rgba_png('Paint_Albedo', paint_albedo)
save_rgba_png('Paint_Normal', height_to_normal(fbm_paint, strength=0.45), non_color=True)

# 4) 1K Brushed Stainless Steel (directional micro-brush anisotropy)
S_SIZE = 1024
streaks = rng.random((S_SIZE, 16), dtype=np.float32)
streaks_full = np.repeat(streaks, S_SIZE // 16, axis=1)
fine_brush = tileable_fbm(rng, S_SIZE, (8, 32, 128), (0.2, 0.35, 0.45))
# Stretch horizontally by averaging along X
brush = 0.65 * streaks_full + 0.35 * fine_brush
brush = (brush + np.roll(brush, 2, axis=1) + np.roll(brush, -2, axis=1) + np.roll(brush, 5, axis=1)) * 0.25
steel_albedo = np.ones((S_SIZE, S_SIZE, 4), dtype=np.float32)
for c, base in enumerate((0.92, 0.94, 0.96)):
    steel_albedo[:, :, c] = base + (brush - 0.5) * 0.12
save_rgba_png('Steel_Albedo', steel_albedo)
save_rgba_png('Steel_Normal', height_to_normal(brush, strength=1.1), non_color=True)
steel_metal = np.zeros((S_SIZE, S_SIZE, 4), dtype=np.float32)
steel_metal[:, :, 0] = 0.88
steel_metal[:, :, 3] = 0.64 + (brush - 0.5) * 0.14
save_rgba_png('Steel_Metallic', steel_metal, non_color=True)

# 5) Daylight Architectural Sky Window Texture (bright sky gradient + soft clouds + warm horizon)
SW_W, SW_H = 1024, 1024
y_sky = np.linspace(0.0, 1.0, SW_H, dtype=np.float32)[:, None]
x_sky = np.linspace(0.0, 1.0, SW_W, dtype=np.float32)[None, :]
clouds = tileable_fbm(rng, SW_H, (2, 6, 16, 48), (0.48, 0.28, 0.16, 0.08))
sky_rgba = np.ones((SW_H, SW_W, 4), dtype=np.float32)
# Bottom (y=0) warm bright daylight horizon -> Top (y=1) crisp azure daylight sky
sky_r = 0.94 * (1.0 - y_sky) + 0.42 * y_sky
sky_g = 0.96 * (1.0 - y_sky) + 0.68 * y_sky
sky_b = 0.98 * (1.0 - y_sky) + 0.92 * y_sky
cloud_mask = np.clip((clouds - 0.48) * 3.0, 0.0, 1.0) * np.clip((y_sky - 0.18) * 2.2, 0.0, 1.0)
# Soft sun glow on upper-right
sun_d = np.sqrt((x_sky - 0.72) ** 2 + (y_sky - 0.66) ** 2)
sun_glow = np.exp(-sun_d * sun_d * 9.0) * 0.35
# Subtle distant campus tree/horizon silhouette along bottom 16%
horizon_line = 0.14 + 0.03 * np.sin(x_sky * 14.0) + 0.015 * np.cos(x_sky * 31.0)
foliage = (y_sky < horizon_line).astype(np.float32)
sky_rgba[:, :, 0] = np.clip(sky_r * (1.0 - cloud_mask) + 0.98 * cloud_mask + sun_glow, 0, 1) * (1 - foliage * 0.32)
sky_rgba[:, :, 1] = np.clip(sky_g * (1.0 - cloud_mask) + 0.99 * cloud_mask + sun_glow * 0.95, 0, 1) * (1 - foliage * 0.22)
sky_rgba[:, :, 2] = np.clip(sky_b * (1.0 - cloud_mask) + 1.00 * cloud_mask + sun_glow * 0.78, 0, 1) * (1 - foliage * 0.34)
save_rgba_png('SkyWindow_Albedo', sky_rgba)

# 6) UV-Vis Spectrophotometer Screen UI Texture (crisp dark scientific display)
AW, AH = 1024, 512
scr = np.zeros((AH, AW, 4), dtype=np.float32)
scr[:, :, 0] = 0.035; scr[:, :, 1] = 0.055; scr[:, :, 2] = 0.085; scr[:, :, 3] = 1.0
# Top header bar & sidebar panels
scr[AH - 54:, :, 0:3] = [0.06, 0.10, 0.15]
scr[AH - 56:AH - 54, :, 0:3] = [0.16, 0.68, 0.78]
scr[24:AH - 72, 760:AW - 24, 0:3] = [0.05, 0.08, 0.12]
# Plot grid
px0, px1, py0, py1 = 68, 730, 56, AH - 84
for gx_i in range(px0, px1 + 1, 66):
    scr[py0:py1, gx_i:gx_i + 2, 0:3] = [0.10, 0.16, 0.22]
for gy_i in range(py0, py1 + 1, 46):
    scr[gy_i:gy_i + 2, px0:px1, 0:3] = [0.10, 0.16, 0.22]
scr[py0:py0 + 3, px0:px1, 0:3] = [0.35, 0.48, 0.58]
scr[py0:py1, px0:px0 + 3, 0:3] = [0.35, 0.48, 0.58]
# Dual spectral absorption curves (Cyan Cu2+ band & Amber reference peak)
xs = np.linspace(0.0, 1.0, px1 - px0, dtype=np.float32)
curve1 = (0.10 + 0.72 * np.exp(-((xs - 0.62) / 0.12) ** 2) + 0.24 * np.exp(-((xs - 0.28) / 0.07) ** 2))
curve2 = (0.08 + 0.58 * np.exp(-((xs - 0.36) / 0.09) ** 2) + 0.34 * np.exp(-((xs - 0.78) / 0.08) ** 2))
for i, (v1, v2) in enumerate(zip(curve1, curve2)):
    x = px0 + i
    y1 = int(py0 + v1 * (py1 - py0 - 16))
    y2 = int(py0 + v2 * (py1 - py0 - 16))
    scr[py0 + 3:y1, x, 0:3] = scr[py0 + 3:y1, x, 0:3] * 0.72 + np.array([0.04, 0.24, 0.30])
    scr[max(py0, y1 - 3):min(py1, y1 + 4), x, 0:3] = [0.18, 0.90, 0.96]
    scr[max(py0, y2 - 2):min(py1, y2 + 3), x, 0:3] = [0.96, 0.68, 0.18]
# Metric cards on right panel
for idx_c, col_c in enumerate(([0.18, 0.90, 0.96], [0.96, 0.68, 0.18], [0.18, 0.88, 0.54])):
    by0 = AH - 150 - idx_c * 112
    scr[by0:by0 + 82, 780:AW - 44, 0:3] = [0.07, 0.11, 0.16]
    scr[by0 + 68:by0 + 82, 780:AW - 44, 0:3] = col_c
    # Progress gauge bar inside card
    bar_w = int((AW - 84 - 796) * (0.78 - idx_c * 0.16))
    scr[by0 + 22:by0 + 36, 796:796 + bar_w, 0:3] = col_c
save_rgba_png('AnalysisScreen_Albedo', scr)

# 7) Fume Hood Digital Airflow Panel Texture
HW, HH = 512, 256
hp = np.zeros((HH, HW, 4), dtype=np.float32)
hp[:, :, 0:3] = [0.03, 0.06, 0.08]; hp[:, :, 3] = 1.0
hp[HH - 38:, :, 0:3] = [0.06, 0.28, 0.22]
# Illuminated airflow bar-graph segments
for seg in range(10):
    x0 = 36 + seg * 44
    col = [0.12, 0.92, 0.54] if seg < 7 else ([0.95, 0.72, 0.16] if seg < 9 else [0.16, 0.22, 0.26])
    hp[46:132, x0:x0 + 32, 0:3] = col
# Digital velocity readout accent strip
hp[156:196, 36:290, 0:3] = [0.08, 0.36, 0.38]
hp[164:188, 48:240, 0:3] = [0.22, 0.96, 0.88]
hp[156:196, 320:476, 0:3] = [0.12, 0.86, 0.48]
save_rgba_png('HoodPanel_Albedo', hp)

# 8) Hotplate Dual LED Screen Texture (Red-Orange Temp + Cyan Stir RPM)
hp2 = np.zeros((256, 512, 4), dtype=np.float32)
hp2[:, :, 0:3] = [0.025, 0.035, 0.045]; hp2[:, :, 3] = 1.0
hp2[138:226, 26:244, 0:3] = [0.16, 0.05, 0.03]
hp2[154:210, 44:224, 0:3] = [0.98, 0.36, 0.12]
hp2[138:226, 268:486, 0:3] = [0.03, 0.12, 0.16]
hp2[154:210, 286:466, 0:3] = [0.16, 0.84, 0.96]
hp2[36:94, 26:486, 0:3] = [0.06, 0.09, 0.12]
hp2[52:76, 42:290, 0:3] = [0.94, 0.58, 0.16]
save_rgba_png('HotplateScreen_Albedo', hp2)

# 9) Illuminated EXIT Sign Texture (green background + crisp white geometric EXIT blocks)
ew, eh = 512, 256
ex = np.zeros((eh, ew, 4), dtype=np.float32)
ex[:, :, 0:3] = [0.06, 0.62, 0.32]; ex[:, :, 3] = 1.0
ex[14:24, 14:ew - 14, 0:3] = [0.94, 0.99, 0.96]
ex[eh - 24:eh - 14, 14:ew - 14, 0:3] = [0.94, 0.99, 0.96]
ex[14:eh - 14, 14:24, 0:3] = [0.94, 0.99, 0.96]
ex[14:eh - 14, ew - 24:ew - 14, 0:3] = [0.94, 0.99, 0.96]
# Crisp geometric E X I T letterforms
W = [0.96, 1.0, 0.97]
# E
ex[64:192, 68:90, 0:3] = W
ex[170:192, 68:142, 0:3] = W
ex[118:138, 68:132, 0:3] = W
ex[64:86, 68:142, 0:3] = W
# X
for t in range(128):
    y = 64 + t
    x1 = 166 + int(t * 0.58)
    x2 = 240 - int(t * 0.58)
    ex[y, x1:x1 + 22, 0:3] = W
    ex[y, x2:x2 + 22, 0:3] = W
# I
ex[64:192, 294:318, 0:3] = W
# T
ex[170:192, 348:442, 0:3] = W
ex[64:192, 384:406, 0:3] = W
save_rgba_png('ExitSign_Albedo', ex)

# Link main textures into Blender materials for .blend inspection
bpy.ops.object.select_all(action='SELECT')
bpy.context.preferences.filepaths.save_version = 0
for mat_name, tex_prefix in [('Worktop', 'Worktop'), ('Ivory', 'Paint'), ('Tile', 'Floor'), ('Steel', 'Steel')]:
    mat = materials[mat_name]
    nodes = mat.node_tree.nodes
    links = mat.node_tree.links
    bsdf = nodes.get('Principled BSDF')
    tex_c = nodes.new('ShaderNodeTexImage')
    tex_c.image = bpy.data.images.get(tex_prefix + '_Albedo')
    links.new(tex_c.outputs['Color'], bsdf.inputs['Base Color'])
    tex_n = nodes.new('ShaderNodeTexImage')
    tex_n.image = bpy.data.images.get(tex_prefix + '_Normal')
    nmap = nodes.new('ShaderNodeNormalMap')
    nmap.inputs['Strength'].default_value = 0.25
    links.new(tex_n.outputs['Color'], nmap.inputs['Color'])
    links.new(nmap.outputs['Normal'], bsdf.inputs['Normal'])
print('TEXTURES_READY', flush=True)

for img in bpy.data.images:
    if img.filepath_raw:
        img.pack()

bpy.ops.wm.save_as_mainfile(filepath=str(SOURCE / 'ModernLab.blend'))
bpy.ops.export_scene.fbx(
    filepath=str(RUNTIME / 'ModernLabKit.fbx'),
    use_selection=True,
    object_types={'MESH', 'EMPTY'},
    axis_forward='-Z',
    axis_up='Y',
    global_scale=1.0,
    apply_unit_scale=True,
    apply_scale_options='FBX_SCALE_UNITS',
    use_mesh_modifiers=True,
    mesh_smooth_type='FACE',
    add_leaf_bones=False,
    bake_anim=False,
)

report = {
    'version': bpy.app.version_string,
    'scene': scene.name,
    'units': 'metres',
    'unityUnitMetres': 1,
    'author': 'Chemistry Lab project original high-detail procedural artwork',
    'license': 'Project-owned original work; no third-party geometry or textures',
    'modules': list(modules),
    'meshAudit': audits,
    'rendererCount': len(audits),
    'totalVertices': sum(a['vertices'] for a in audits),
    'totalPolygons': sum(a['polygons'] for a in audits),
    'blenderFile': 'SourceAssets/Original/ModernLab/ModernLab.blend',
    'runtimeFbx': 'Assets/ChemistryLab/Art/ModernLab/ModernLabKit.fbx',
}
(SOURCE / 'provenance.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print('MODERN_LAB_BLENDER_PASS ' + json.dumps({
    'scene': scene.name,
    'modules': len(modules),
    'meshes': len(audits),
    'vertices': report['totalVertices'],
    'polygons': report['totalPolygons'],
}))
