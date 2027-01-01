"""Normalize downloaded Fab Free/Personal assets into Unreal-ready FBX + PBR textures.
Run with: Blender -b --python-exit-code 1 --python ue5_nextgen/ArtPipeline/prepare_fab_assets.py
"""
import json
import math
import shutil
from pathlib import Path
import bmesh
import bpy
from mathutils import Matrix, Vector

ROOT = Path(__file__).resolve().parent
FAB = ROOT / "FabReference"
OUT = ROOT / "Exports" / "Fab"
TEX_OUT = OUT / "Textures"
OUT.mkdir(parents=True, exist_ok=True)
TEX_OUT.mkdir(parents=True, exist_ok=True)

INST = FAB / "lab_instruments_starter_fbx/Lab_Instruments_Starter/Lab_Instruments"
TRAIN = FAB / "lab_training_starter_fbx/Lab_Training_Starter"
RL_FBX = FAB / "freeresearchlabprops_fbx/FreeResearchLabProps-fbx/fbx"
RL_TEX = FAB / "freeresearchlabprops_fbx/FreeResearchLabProps-fbx/textures"
BOTELLAS = FAB / "UserGlassware/chemistry-bottles/source/botellas.blend"


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.system = "METRIC"


def import_clean(fbx_path):
    reset()
    assert fbx_path.is_file(), f"Missing Fab FBX: {fbx_path}"
    bpy.ops.import_scene.fbx(filepath=str(fbx_path))
    # Drop authored UCX hulls so we can rebuild exact post-transform hulls cleanly.
    for obj in list(bpy.data.objects):
        if obj.name.startswith("UCX_") or obj.type != "MESH":
            bpy.data.objects.remove(obj, do_unlink=True)
    meshes = [o for o in bpy.data.objects if o.type == "MESH"]
    assert meshes, f"No mesh in {fbx_path}"
    bpy.ops.object.select_all(action="DESELECT")
    for o in meshes:
        o.select_set(True)
    bpy.context.view_layer.objects.active = meshes[0]
    if len(meshes) > 1:
        bpy.ops.object.join()
    obj = bpy.context.view_layer.objects.active
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    return obj


def strip_materials(obj, drop_substrings):
    m = obj.data
    drop_idx = {
        i for i, mat in enumerate(m.materials)
        if mat and any(sub in mat.name.lower() for sub in drop_substrings)
    }
    if not drop_idx:
        return
    bm = bmesh.new()
    bm.from_mesh(m)
    faces = [f for f in bm.faces if f.material_index in drop_idx]
    bmesh.ops.delete(bm, geom=faces, context="FACES")
    bm.to_mesh(m)
    bm.free()
    # Remove unused material slots cleanly.
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.material_slot_remove_unused()


def bounds_of(obj, mat_substr=None):
    m = obj.data
    if mat_substr:
        idxs = {i for i, mt in enumerate(m.materials) if mt and mat_substr in mt.name.lower()}
        pts = [m.vertices[vi].co for p in m.polygons if p.material_index in idxs for vi in p.vertices]
    else:
        pts = [v.co for v in m.vertices]
    assert pts, f"Empty bounds for {obj.name} ({mat_substr})"
    mn = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
    mx = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
    return mn, mx


def apply_matrix(obj, mat):
    obj.data.transform(mat)
    obj.data.update()


def add_convex_hull(obj, name, flat_top_z=None):
    obj.name = name
    bm = bmesh.new()
    if flat_top_z is not None:
        # Clean box-topped hull guaranteeing a flat support surface for vessels/boats.
        mn, mx = bounds_of(obj)
        z_top = flat_top_z
        for x in (mn.x, mx.x):
            for y in (mn.y, mx.y):
                for z in (0.0, z_top):
                    bm.verts.new((x, y, z))
    else:
        for v in obj.data.vertices:
            bm.verts.new(v.co)
    bmesh.ops.convex_hull(bm, input=list(bm.verts))
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
    data = bpy.data.meshes.new(f"UCX_{name}_00")
    bm.to_mesh(data)
    bm.free()
    hull = bpy.data.objects.new(data.name, data)
    bpy.context.scene.collection.objects.link(hull)
    hull.parent = obj
    hull.display_type = "WIRE"
    hull.hide_render = True
    return hull


def export_asset(name, obj, hull=None, sockets=None, visual_only=False):
    # Always export in metric meters (scale_length=1.0) so UE5 receives true centimeters
    # instead of 0.01x tiny meshes where UE5's bRemoveDegenerates shreds OLED digits & caps.
    bpy.context.scene.unit_settings.system = "METRIC"
    bpy.context.scene.unit_settings.scale_length = 1.0
    obj.name = name
    obj.data.name = name
    extras = []
    for sname, spos in (sockets or {}).items():
        e = bpy.data.objects.new(f"SOCKET_{name}_{sname}", None)
        bpy.context.scene.collection.objects.link(e)
        e.parent = obj
        e.location = Vector(spos)
        e.empty_display_size = 0.007
        extras.append(e)
    objs = [obj] + ([hull] if hull else []) + extras
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = obj
    path = OUT / f"{name}.fbx"
    status = bpy.ops.export_scene.fbx(
        filepath=str(path),
        use_selection=True,
        axis_forward="-Z",
        axis_up="Y",
        apply_unit_scale=True,
        apply_scale_options="FBX_SCALE_ALL",
        add_leaf_bones=False,
        bake_anim=False,
        use_mesh_modifiers=True,
    )
    assert status == {"FINISHED"} and path.stat().st_size > 2000
    mn, mx = bounds_of(obj)
    info = {
        "fbx": path.name,
        "dimensions_m": [round(mx.x - mn.x, 5), round(mx.y - mn.y, 5), round(mx.z - mn.z, 5)],
        "tris": len(obj.data.loop_triangles),
        "materials": [m.name for m in obj.data.materials if m],
    }
    if visual_only:
        info["visual_only"] = True
    return info


manifest = {"assets": {}, "textures": []}

# 1. Analytical Balance (pan centered at XY=(0,0), top at exact Z=0.042m for PanHeightCm=4.2, OLED facing -X)
# Strip micro-triangle rubber feet (UE5 culls them as degenerates, shifting mesh min.z above 0 and offsetting DockBoat).
obj = import_clean(INST / "Balance_Precision_0.01g/Unreal/SM_Balance_Precision_0p01g.fbx")
strip_materials(obj, ("rubber_black",))
apply_matrix(obj, Matrix.Rotation(math.radians(-90.0), 4, "Z"))
mn_all, mx_all = bounds_of(obj)
mn_pan, mx_pan = bounds_of(obj, "stainless_steel")
pan_cx, pan_cy = (mn_pan.x + mx_pan.x) * 0.5, (mn_pan.y + mx_pan.y) * 0.5
apply_matrix(obj, Matrix.Translation((-pan_cx, -pan_cy, -mn_all.z)))
_, mx_pan2 = bounds_of(obj, "stainless_steel")
sx_sy = 0.78
sz = 0.042 / mx_pan2.z
apply_matrix(obj, Matrix.Diagonal((sx_sy, sx_sy, sz, 1.0)))
hull = add_convex_hull(obj, "SM_Fab_AnalyticalScale")
manifest["assets"]["SM_Fab_AnalyticalScale"] = export_asset("SM_Fab_AnalyticalScale", obj, hull)

# 2. Magnetic Hotplate Stirrer (strip baked beaker/liquid/stirbar; ceramic top at Z=0.050m, centered at X=+0.011m, OLED facing -X)
obj = import_clean(INST / "MagneticStirrer_Hotplate_withBeaker/Unreal/SM_MagneticStirrer_Hotplate_withBeaker.fbx")
strip_materials(obj, ("glass_clear", "buffer_liquid", "ptfe_white"))
apply_matrix(obj, Matrix.Rotation(math.radians(-90.0), 4, "Z"))
mn_all, _ = bounds_of(obj)
mn_top, mx_top = bounds_of(obj, "ceramic_top")
top_cx, top_cy = (mn_top.x + mx_top.x) * 0.5, (mn_top.y + mx_top.y) * 0.5
apply_matrix(obj, Matrix.Translation((-top_cx, -top_cy, -mn_all.z)))
_, mx_top2 = bounds_of(obj, "ceramic_top")
sx_sy = 0.90
sz = 0.050 / mx_top2.z
apply_matrix(obj, Matrix.Diagonal((sx_sy, sx_sy, sz, 1.0)))
# Match HotplateBeaker offset (+1.1 cm X relative to hotplate root)
apply_matrix(obj, Matrix.Translation((0.011, 0.0, 0.0)))
hull = add_convex_hull(obj, "SM_Fab_MagneticHotplate")
manifest["assets"]["SM_Fab_MagneticHotplate"] = export_asset("SM_Fab_MagneticHotplate", obj, hull)

# 3A. Benchtop Digital pH Meter Station (OLED 7.02 + stand + 3 buffer bottles; electrode removed so player picks up only the wand)
obj = import_clean(INST / "pHMeter_Benchtop_withElectrode/Unreal/SM_pHMeter_Benchtop_withElectrode.fbx")
strip_materials(obj, ("glass_electrode",))
apply_matrix(obj, Matrix.Rotation(math.radians(-90.0), 4, "Z"))
mn, mx = bounds_of(obj)
apply_matrix(obj, Matrix.Translation((-(mn.x + mx.x) * 0.5, -(mn.y + mx.y) * 0.5, -mn.z)))
apply_matrix(obj, Matrix.Diagonal((0.68, 0.68, 0.68, 1.0)))
hull = add_convex_hull(obj, "SM_Fab_PhMeterStation")
manifest["assets"]["SM_Fab_PhMeterStation"] = export_asset("SM_Fab_PhMeterStation", obj, hull)

# 3B. Handheld pH Electrode Probe Wand (extracted glass electrode + ergonomic handle + cyan indicator collar)
obj = import_clean(INST / "pHMeter_Benchtop_withElectrode/Unreal/SM_pHMeter_Benchtop_withElectrode.fbx")
keep_idx = {i for i, mt in enumerate(obj.data.materials) if mt and "glass_electrode" in mt.name.lower()}
bm = bmesh.new()
bm.from_mesh(obj.data)
bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.material_index not in keep_idx], context="FACES")
bm.to_mesh(obj.data)
bm.free()
bpy.context.view_layer.objects.active = obj
bpy.ops.object.material_slot_remove_unused()
mn, mx = bounds_of(obj)
apply_matrix(obj, Matrix.Translation((-(mn.x + mx.x) * 0.5, -(mn.y + mx.y) * 0.5, -mn.z)))
# Add ergonomic handle body, stainless collar, and glowing cyan indicator band at upper end.
m = obj.data
for mname in ("M_pHMeter_Benchtop_withElectrode_housing_dark",
              "M_pHMeter_Benchtop_withElectrode_stainless_steel",
              "M_pHMeter_Benchtop_withElectrode_ui_cyan"):
    mt = bpy.data.materials.get(mname) or bpy.data.materials.new(mname)
    m.materials.append(mt)
bm = bmesh.new()
bm.from_mesh(m)
def add_cyl(z0, z1, r0, r1, mat_i, segs=24):
    ring0 = [bm.verts.new((r0 * math.cos(2 * math.pi * k / segs), r0 * math.sin(2 * math.pi * k / segs), z0)) for k in range(segs)]
    ring1 = [bm.verts.new((r1 * math.cos(2 * math.pi * k / segs), r1 * math.sin(2 * math.pi * k / segs), z1)) for k in range(segs)]
    for k in range(segs):
        f = bm.faces.new((ring0[k], ring0[(k + 1) % segs], ring1[(k + 1) % segs], ring1[k]))
        f.material_index = mat_i
        f.smooth = True
    f_bot = bm.faces.new(list(reversed(ring0)))
    f_bot.material_index = mat_i
    f_top = bm.faces.new(ring1)
    f_top.material_index = mat_i
# Small flat resting guard ring at bottom (r=0.011m) + steel ferrule + ergonomic dark handle + cyan LED ring
add_cyl(0.000, 0.006, 0.011, 0.0085, 2)
add_cyl(0.085, 0.095, 0.0075, 0.0105, 2)
add_cyl(0.095, 0.148, 0.0105, 0.0115, 1)
add_cyl(0.148, 0.156, 0.0116, 0.0116, 3)
add_cyl(0.156, 0.168, 0.0115, 0.0075, 1)
bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
bm.to_mesh(m)
bm.free()
m.update()
hull = add_convex_hull(obj, "SM_Fab_DigitalPhProbe")
manifest["assets"]["SM_Fab_DigitalPhProbe"] = export_asset("SM_Fab_DigitalPhProbe", obj, hull)

# 4. Digital Lab Timer, Open Water Bath, Vacuum Pressure Pump (Belladonna Dream Unreal assets)
for key, src, yaw, scale in [
    ("SM_Fab_LabTimer", TRAIN / "Cold_Chain/LaboratoryTimer_Digital/Unreal/SM_LaboratoryTimer_Digital.fbx", -90.0, 1.0),
    ("SM_Fab_WaterBath", INST / "WaterBath_Open/Unreal/SM_WaterBath_Open.fbx", -90.0, 0.85),
    ("SM_Fab_VacuumPump", INST / "VacuumPressurePump/Unreal/SM_VacuumPressurePump.fbx", 90.0, 0.85),
]:
    obj = import_clean(src)
    apply_matrix(obj, Matrix.Rotation(math.radians(yaw), 4, "Z"))
    mn, mx = bounds_of(obj)
    apply_matrix(obj, Matrix.Translation((-(mn.x + mx.x) * 0.5, -(mn.y + mx.y) * 0.5, -mn.z)))
    if scale != 1.0:
        apply_matrix(obj, Matrix.Diagonal((scale, scale, scale, 1.0)))
    hull = add_convex_hull(obj, key)
    manifest["assets"][key] = export_asset(key, obj, hull)

# 5. Free Research Lab Props (with full 4-map PBR textures copied cleanly)
rl_props = [
    ("SM_Fab_LabChair", "SM_RL_Benches_LabChairHigh_clean", 1.0),
    ("SM_Fab_Desiccator", "SM_RL_Glassware_Desiccator_clean", 0.90),
    ("SM_Fab_WashBottles", "SM_RL_Glassware_WashBottles_clean", 1.0),
    ("SM_Fab_BottleCarrier", "SM_RL_ChemStorage_BottleCarrier_clean", 0.92),
    ("SM_Fab_LabNotebook", "SM_RL_Supplies_LabNotebook_clean", 1.0),
    ("SM_Fab_PipetteTipBoxes", "SM_RL_Supplies_PipetteTipBoxes_clean", 1.0),
    ("SM_Fab_MicrotubeRack", "SM_RL_Supplies_MicrotubeRack_clean", 1.0),
    ("SM_Fab_IceBucket", "SM_RL_Supplies_IceBucket_clean", 0.90),
    ("SM_Fab_WallEyewash", "SM_RL_Cleanroom_WallEyewash_clean", 1.0),
]
for key, stem, scale in rl_props:
    obj = import_clean(RL_FBX / f"{stem}.fbx")
    mn, mx = bounds_of(obj)
    apply_matrix(obj, Matrix.Translation((-(mn.x + mx.x) * 0.5, -(mn.y + mx.y) * 0.5, -mn.z)))
    if scale != 1.0:
        apply_matrix(obj, Matrix.Diagonal((scale, scale, scale, 1.0)))
    hull = add_convex_hull(obj, key)
    info = export_asset(key, obj, hull)
    maps = {}
    for suffix in ("BaseColor", "Metallic", "Normal", "Roughness"):
        matches = list(RL_TEX.glob(f"T_{stem}_{suffix}.*"))
        if matches:
            src_tex = matches[0]
            dst_name = f"T_{key}_{suffix}{src_tex.suffix.lower()}"
            shutil.copy2(src_tex, TEX_OUT / dst_name)
            maps[suffix] = dst_name
            manifest["textures"].append(dst_name)
    info["pbr_maps"] = maps
    manifest["assets"][key] = info

# 6. User-curated high-detail laboratory glassware (botellas.blend -> UE 5.9 double-walled optics + exact inner liquids)
if BOTELLAS.is_file():
    def load_botellas(keep_names, decimate_ratio=None):
        bpy.ops.wm.open_mainfile(filepath=str(BOTELLAS))
        keep = set(keep_names)
        for o in list(bpy.data.objects):
            if o.name not in keep:
                bpy.data.objects.remove(o, do_unlink=True)
        objs = [bpy.data.objects[n] for n in keep_names]
        bpy.ops.object.select_all(action="DESELECT")
        for o in objs:
            o.select_set(True)
        bpy.context.view_layer.objects.active = objs[0]
        if len(objs) > 1:
            bpy.ops.object.join()
        obj = bpy.context.view_layer.objects.active
        bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
        for mt in obj.data.materials:
            if mt and mt.name.lower() == "vidrio":
                mt.name = "BorosilicateClear"
        if decimate_ratio is not None and decimate_ratio < 0.99:
            mod = obj.modifiers.new("OptDecimate", "DECIMATE")
            mod.decimate_type = "COLLAPSE"
            mod.ratio = decimate_ratio
            mod.delimit = {"MATERIAL"}
            bpy.context.view_layer.objects.active = obj
            bpy.ops.object.modifier_apply(modifier=mod.name)
        bm = bmesh.new()
        bm.from_mesh(obj.data)
        bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
        bm.to_mesh(obj.data)
        bm.free()
        for p in obj.data.polygons:
            p.use_smooth = True
        obj.data.update()
        return obj

    def outer_radius_at(obj, z_target):
        """Interpolate exact outer wall radius at z_target using front (-X) silhouette rings."""
        rings = {}
        for v in obj.data.vertices:
            if v.co.x < 0.0 and abs(v.co.y) < 0.025:
                zk = round(v.co.z, 4)
                r = math.hypot(v.co.x, v.co.y)
                if zk not in rings or r > rings[zk]:
                    rings[zk] = r
        zs = sorted(rings)
        if z_target <= zs[0]:
            return rings[zs[0]]
        if z_target >= zs[-1]:
            return rings[zs[-1]]
        for z0, z1 in zip(zs, zs[1:]):
            if z0 <= z_target <= z1:
                t = (z_target - z0) / max(z1 - z0, 1e-8)
                return rings[z0] * (1.0 - t) + rings[z1] * t
        return rings[zs[-1]]

    def add_enamel_ticks(obj, tick_zs, half_h=0.00045, offset=0.00010, segs=6):
        """Add curved front-facing (-X) white enamel graduation strips with strictly outward radial normals."""
        m = obj.data
        mt = bpy.data.materials.get("PaperLabel_UV") or bpy.data.materials.new("PaperLabel_UV")
        m.materials.append(mt)
        label_idx = len(m.materials) - 1
        bm = bmesh.new()
        bm.from_mesh(m)
        uv_layer = bm.loops.layers.uv.verify()
        new_faces = []
        for idx, (z, major) in enumerate(tick_zs):
            r0 = outer_radius_at(obj, z - half_h) + offset
            r1 = outer_radius_at(obj, z + half_h) + offset
            half_arc = (0.0068 if major else 0.0036) / max(r0, 0.008)
            bot, top = [], []
            for k in range(segs + 1):
                a = math.pi + (-half_arc + 2.0 * half_arc * k / segs)
                bot.append(bm.verts.new((r0 * math.cos(a), r0 * math.sin(a), z - half_h)))
                top.append(bm.verts.new((r1 * math.cos(a), r1 * math.sin(a), z + half_h)))
            for k in range(segs):
                f = bm.faces.new((bot[k], bot[k + 1], top[k + 1], top[k]))
                f.material_index = label_idx
                f.smooth = True
                for lp in f.loops:
                    lp[uv_layer].uv = (0.5, 0.5)
                new_faces.append(f)
        bm.normal_update()
        for f in new_faces:
            c = f.calc_center_median()
            if f.normal.x * c.x + f.normal.y * c.y < 0.0:
                f.normal_flip()
        bm.normal_update()
        bm.to_mesh(m)
        bm.free()
        m.update()

    def make_revolved(name, profile_m, mat_name, meniscus_uv=False, sides=64):
        """Build a clean closed solid revolved around Z (profile_m is list of (z_m, r_m))."""
        reset()
        mesh_data = bpy.data.meshes.new(name)
        mt = bpy.data.materials.new(mat_name)
        mesh_data.materials.append(mt)
        bm = bmesh.new()
        rings = []
        for z, r in profile_m:
            if r <= 1e-6:
                rings.append([bm.verts.new((0.0, 0.0, z))])
            else:
                rings.append([bm.verts.new((r * math.cos(2.0 * math.pi * k / sides),
                                            r * math.sin(2.0 * math.pi * k / sides), z)) for k in range(sides)])
        for r0, r1 in zip(rings, rings[1:]):
            if len(r0) == 1 and len(r1) == 1:
                continue
            for k in range(sides):
                v0 = r0[k % len(r0)]
                v1 = r0[(k + 1) % len(r0)]
                v2 = r1[(k + 1) % len(r1)]
                v3 = r1[k % len(r1)]
                verts = list(dict.fromkeys((v0, v1, v2, v3)))
                if len(verts) >= 3:
                    f = bm.faces.new(verts)
                    f.material_index = 0
                    f.smooth = True
        bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
        bm.to_mesh(mesh_data)
        bm.free()
        for p in mesh_data.polygons:
            if abs(p.normal.z) > 0.99:
                p.use_smooth = False
        uv0 = mesh_data.uv_layers.new(name="UVMap")
        uv1 = mesh_data.uv_layers.new(name="Meniscus") if meniscus_uv else None
        for lp in mesh_data.loops:
            co = mesh_data.vertices[lp.vertex_index].co
            uv0.data[lp.index].uv = (0.5 + math.atan2(co.y, co.x) / (2.0 * math.pi), co.z * 10.0)
            if uv1:
                uv1.data[lp.index].uv = (0.5 + co.x / 0.09, co.z / 0.075)
        mesh_data.update()
        o = bpy.data.objects.new(name, mesh_data)
        bpy.context.scene.collection.objects.link(o)
        return o

    # 6.1 Erlenmeyer Flask 250 mL + matched inner liquid (ratio 0.500) + precipitate
    obj = load_botellas(["MatrazErlenmeyer"], decimate_ratio=0.28)
    mn, mx = bounds_of(obj)
    apply_matrix(obj, Matrix.Translation((-(mn.x + mx.x) * 0.5, -(mn.y + mx.y) * 0.5, -mn.z)))
    s = 0.141 / (mx.z - mn.z)
    apply_matrix(obj, Matrix.Diagonal((s, s, s, 1.0)))
    flask_ticks = [(0.014 + 0.0066 * k, k % 2 == 1) for k in range(10)]
    add_enamel_ticks(obj, flask_ticks)
    hull = add_convex_hull(obj, "SM_Fab_Flask250")
    manifest["assets"]["SM_Fab_Flask250"] = export_asset("SM_Fab_Flask250", obj, hull, sockets={"mouth": (0.0, 0.0, 0.141)})

    # Inner liquid: sits at offset=0.45cm, z=0..6.40cm (world 0.45..6.85cm), r_bot=0.0414 -> r_top=0.0207 (exact 0.500 ratio)
    liq = make_revolved("SM_Fab_Flask250_Liquid", [
        (0.0000, 0.0000), (0.0000, 0.0320), (0.0030, 0.0385), (0.0075, 0.0414),
        (0.0160, 0.0385), (0.0300, 0.0337), (0.0470, 0.0273), (0.0640, 0.0207), (0.0640, 0.0000),
    ], "Liquid", meniscus_uv=True)
    manifest["assets"]["SM_Fab_Flask250_Liquid"] = export_asset("SM_Fab_Flask250_Liquid", liq, visual_only=True)

    ppt = make_revolved("SM_Fab_Flask250_Precipitate", [
        (0.0000, 0.0000), (0.0000, 0.0315), (0.0030, 0.0378), (0.0080, 0.0370),
        (0.0145, 0.0240), (0.0195, 0.0105), (0.0215, 0.0000),
    ], "Precipitate")
    manifest["assets"]["SM_Fab_Flask250_Precipitate"] = export_asset("SM_Fab_Flask250_Precipitate", ppt, visual_only=True)

    # 6.2 Griffin Beaker 250 mL with authentic curved pouring spout + inner liquid + sediment
    obj = load_botellas(["Vaso de precipitado"], decimate_ratio=0.30)
    mn, mx = bounds_of(obj)
    h_raw = mx.z - mn.z
    low_pts = [v.co for v in obj.data.vertices if (v.co.z - mn.z) < 0.5 * h_raw]
    cx = (min(p.x for p in low_pts) + max(p.x for p in low_pts)) * 0.5
    cy = (min(p.y for p in low_pts) + max(p.y for p in low_pts)) * 0.5
    apply_matrix(obj, Matrix.Translation((-cx, -cy, -mn.z)))
    # Rotate +90 deg so the pouring spout points cleanly to -Y (profile visible from -X camera)
    apply_matrix(obj, Matrix.Rotation(math.radians(90.0), 4, "Z"))
    sz = 0.095 / h_raw
    sxy = sz * 1.18
    apply_matrix(obj, Matrix.Diagonal((sxy, sxy, sz, 1.0)))
    beaker_ticks = [(0.012 + 0.0072 * k, k % 2 == 1) for k in range(10)]
    add_enamel_ticks(obj, beaker_ticks)
    hull = add_convex_hull(obj, "SM_Fab_Beaker250")
    manifest["assets"]["SM_Fab_Beaker250"] = export_asset("SM_Fab_Beaker250", obj, hull, sockets={"mouth": (0.0, 0.0, 0.095)})

    liq = make_revolved("SM_Fab_Beaker250_Liquid", [
        (0.0000, 0.0000), (0.0000, 0.0235), (0.0035, 0.0276), (0.0075, 0.0280),
        (0.0725, 0.0280), (0.0725, 0.0000),
    ], "Liquid", meniscus_uv=True)
    manifest["assets"]["SM_Fab_Beaker250_Liquid"] = export_asset("SM_Fab_Beaker250_Liquid", liq, visual_only=True)

    sed = make_revolved("SM_Fab_Beaker250_Sediment", [
        (0.0000, 0.0000), (0.0000, 0.0232), (0.0035, 0.0270), (0.0085, 0.0235),
        (0.0130, 0.0120), (0.0150, 0.0000),
    ], "Precipitate")
    manifest["assets"]["SM_Fab_Beaker250_Sediment"] = export_asset("SM_Fab_Beaker250_Sediment", sed, visual_only=True)

    # 6.3 Graduated Cylinder 100 mL + inner liquid column + cake
    obj = load_botellas(["Probeta"], decimate_ratio=0.24)
    mn, mx = bounds_of(obj)
    apply_matrix(obj, Matrix.Translation((-(mn.x + mx.x) * 0.5, -(mn.y + mx.y) * 0.5, -mn.z)))
    s = 0.214 / (mx.z - mn.z)
    apply_matrix(obj, Matrix.Diagonal((s, s, s, 1.0)))
    cyl_ticks = [(0.042 + 0.0145 * k, k % 2 == 1) for k in range(11)]
    add_enamel_ticks(obj, cyl_ticks, half_h=0.00040, offset=0.00008, segs=4)
    hull = add_convex_hull(obj, "SM_Fab_Cylinder100")
    manifest["assets"]["SM_Fab_Cylinder100"] = export_asset("SM_Fab_Cylinder100", obj, hull, sockets={"mouth": (0.0, 0.0, 0.214)})

    liq = make_revolved("SM_Fab_Cylinder100_Liquid", [
        (0.0000, 0.0000), (0.0000, 0.0092), (0.1700, 0.0092), (0.1700, 0.0000),
    ], "Liquid", meniscus_uv=True, sides=40)
    manifest["assets"]["SM_Fab_Cylinder100_Liquid"] = export_asset("SM_Fab_Cylinder100_Liquid", liq, visual_only=True)

    cake = make_revolved("SM_Fab_Cylinder100_Cake", [
        (0.0000, 0.0000), (0.0000, 0.0090), (0.0090, 0.0086), (0.0120, 0.0000),
    ], "Precipitate", sides=40)
    manifest["assets"]["SM_Fab_Cylinder100_Cake"] = export_asset("SM_Fab_Cylinder100_Cake", cake, visual_only=True)

    # 6.4 Flat-bottom Florence Boiling Flask + spherical inner liquid + cake
    obj = load_botellas(["MatrazFondoPlano"], decimate_ratio=0.20)
    mn, mx = bounds_of(obj)
    apply_matrix(obj, Matrix.Translation((-(mn.x + mx.x) * 0.5, -(mn.y + mx.y) * 0.5, -mn.z)))
    s = 0.154 / (mx.z - mn.z)
    apply_matrix(obj, Matrix.Diagonal((s, s, s, 1.0)))
    hull = add_convex_hull(obj, "SM_Fab_Florence")
    manifest["assets"]["SM_Fab_Florence"] = export_asset("SM_Fab_Florence", obj, hull, sockets={"mouth": (0.0, 0.0, 0.154)})

    # Spherical liquid belly matching MatrazFondoPlano inner wall (world z=0.45..8.15cm, r_max=4.22cm)
    fl_prof = [(0.0000, 0.0000)]
    for k in range(19):
        t = k / 18.0
        z_m = t * 0.0770
        # Sphere centered at z=0.0385, R=0.0422, clipped smoothly at flat bottom and neck base
        dz = z_m - 0.0385
        r_m = math.sqrt(max(0.0, 0.0422 * 0.0422 - dz * dz))
        r_m = min(r_m, 0.0325 if t < 0.06 else (0.0170 if t > 0.96 else 0.0422))
        fl_prof.append((z_m, r_m))
    fl_prof.append((0.0770, 0.0000))
    liq = make_revolved("SM_Fab_Florence_Liquid", fl_prof, "Liquid", meniscus_uv=True)
    manifest["assets"]["SM_Fab_Florence_Liquid"] = export_asset("SM_Fab_Florence_Liquid", liq, visual_only=True)

    # 6.5 Test Tube 20 mL (fits 3.2 cm rack spacing cleanly) + inner liquid + sediment
    obj = load_botellas(["Tubo de ensayo1"], decimate_ratio=0.22)
    mn, mx = bounds_of(obj)
    apply_matrix(obj, Matrix.Translation((-(mn.x + mx.x) * 0.5, -(mn.y + mx.y) * 0.5, -mn.z)))
    sz = 0.150 / (mx.z - mn.z)
    sxy = 0.064  # exact match to Soporte Tubos rack hole scaling (OD ~2.0cm, rim ~2.38cm)
    apply_matrix(obj, Matrix.Diagonal((sxy, sxy, sz, 1.0)))
    hull = add_convex_hull(obj, "SM_Fab_TestTube20")
    manifest["assets"]["SM_Fab_TestTube20"] = export_asset("SM_Fab_TestTube20", obj, hull, sockets={"mouth": (0.0, 0.0, 0.150)})

    tt_prof = [(0.0000, 0.0000)]
    for k in range(1, 8):
        ang = (k / 7.0) * (math.pi * 0.5)
        tt_prof.append((0.0078 * (1.0 - math.cos(ang)), 0.0078 * math.sin(ang)))
    tt_prof.extend([(0.1180, 0.0078), (0.1180, 0.0000)])
    liq = make_revolved("SM_Fab_TestTube20_Liquid", tt_prof, "Liquid", meniscus_uv=True, sides=36)
    manifest["assets"]["SM_Fab_TestTube20_Liquid"] = export_asset("SM_Fab_TestTube20_Liquid", liq, visual_only=True)

    tt_sed = [(0.0000, 0.0000)]
    for k in range(1, 7):
        ang = (k / 6.0) * (math.pi * 0.5)
        tt_sed.append((0.0075 * (1.0 - math.cos(ang)), 0.0075 * math.sin(ang)))
    tt_sed.extend([(0.0135, 0.0072), (0.0155, 0.0000)])
    sed = make_revolved("SM_Fab_TestTube20_Sediment", tt_sed, "Precipitate", sides=36)
    manifest["assets"]["SM_Fab_TestTube20_Sediment"] = export_asset("SM_Fab_TestTube20_Sediment", sed, visual_only=True)

    # 6.6 Matching 4-Slot Test Tube Rack (holes at exact Y=(-4.8,-1.6,+1.6,+4.8)cm, base seat at exact Z=1.10cm)
    obj = load_botellas(["Soporte Tubos"], decimate_ratio=0.16)
    mn, mx = bounds_of(obj)
    # Center on the 4-tube centerline (x=1.250, y=0.700) and floor at z=mn.z (0.0019)
    apply_matrix(obj, Matrix.Translation((-1.250, -0.700, -mn.z)))
    apply_matrix(obj, Matrix.Rotation(math.radians(90.0), 4, "Z"))
    # Scale XY by 0.064 (0.500 -> 3.20cm exact spacing) and Z by 0.08403 (0.1309 -> 1.10cm exact seat height)
    apply_matrix(obj, Matrix.Diagonal((0.064, 0.064, 0.011 / 0.1309, 1.0)))
    hull = add_convex_hull(obj, "SM_Fab_TestTubeRack")
    manifest["assets"]["SM_Fab_TestTubeRack"] = export_asset("SM_Fab_TestTubeRack", obj, hull)

    # 6.7 Retort Ring Stand + Clamped Boiling Flask (tabletop lab dressing prop)
    obj = load_botellas(["Soporte Matraz", "Matraz de ebullición1"], decimate_ratio=0.15)
    mn, mx = bounds_of(obj)
    apply_matrix(obj, Matrix.Translation((-(mn.x + mx.x) * 0.5, -(mn.y + mx.y) * 0.5, -mn.z)))
    s = 0.34 / (mx.z - mn.z)
    apply_matrix(obj, Matrix.Diagonal((s, s, s, 1.0)))
    hull = add_convex_hull(obj, "SM_Fab_RingStandFlask")
    manifest["assets"]["SM_Fab_RingStandFlask"] = export_asset("SM_Fab_RingStandFlask", obj, hull)

(OUT / "fab_manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
print("PREPARED FAB ASSETS:", len(manifest["assets"]), "TEXTURES:", len(manifest["textures"]))
