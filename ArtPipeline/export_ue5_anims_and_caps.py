"""Run with Blender -b --python-exit-code 1 --python export_ue5_anims_and_caps.py."""
from pathlib import Path
import hashlib
from math import acos, cos, sin, tau, degrees, hypot
import bmesh
import bpy

ROOT = Path(__file__).resolve().parent
OUT = ROOT / "Exports"
ANIMS = OUT / "Anims"
CLIPS = ("Anim_Idle_Ready", "Anim_Grip_ReagentBottle",
         "Anim_Pinch_PipetteDropper", "Anim_Turn_BuretteStopcock")
PARTS = ("SM_Cap_AmberGroundStopper", "SM_Cap_GL45_BlueScrew",
         "SM_Cap_WideRibbed", "SM_Cap_OilSeal", "SM_Burner_AirMixCollar",
         "SM_Burette_StopcockValve", "SM_Tool_ElectrodeWand")
LAYER = "SM_Flask250_PrecipitateLayer"


def export(path, objects, animated):
    bpy.ops.object.select_all(action='DESELECT')
    for obj in objects:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    status = bpy.ops.export_scene.fbx(
        filepath=str(path), use_selection=True, axis_forward='-Z', axis_up='Y',
        apply_unit_scale=True, apply_scale_options='FBX_SCALE_UNITS',
        add_leaf_bones=False, bake_anim=animated, bake_anim_use_nla_strips=False,
        bake_anim_use_all_actions=False, bake_anim_simplify_factor=0,
        use_mesh_modifiers=True, mesh_smooth_type="OFF" if animated else "FACE")
    data = path.read_bytes()
    assert status == {'FINISHED'} and data.startswith(b'Kaydara FBX Binary')
    assert len(data) > 10000
    print(path.name, len(data), hashlib.sha256(data).hexdigest())


def load_fbx(path):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    assert bpy.ops.import_scene.fbx(filepath=str(path), anim_offset=0) == {'FINISHED'}
    return bpy.context.scene.objects


def skeleton(objects):
    rig, = [o for o in objects if o.type == 'ARMATURE']
    assert len(rig.data.bones) == 43
    return rig, {b.name: b.parent.name if b.parent else None for b in rig.data.bones}


def animations():
    ANIMS.mkdir(parents=True, exist_ok=True)
    base, reference = skeleton(load_fbx(OUT / 'SK_ChemistArms_UE5.fbx'))
    # Standalone FBXs have no skin bind matrices. Measure against the skeletal mesh.
    rest = {b.name: b.parent.matrix_local.inverted() @ b.matrix_local
            for b in base.data.bones if b.parent}
    bpy.ops.wm.open_mainfile(filepath=str(ROOT / 'ChemistArms_UE5.blend'))
    scene = bpy.context.scene
    rig, bones = skeleton(scene.objects)
    assert bones == reference
    ad = rig.animation_data_create()
    print('Actions', list(bpy.data.actions.keys()), 'NLA',
          [(t.name, list(t.strips.keys())) for t in ad.nla_tracks])
    ad.use_nla = False
    for track in ad.nla_tracks:
        track.mute = True
    lengths = {}
    for name in CLIPS:
        action = bpy.data.actions[name]
        ad.action = action
        ad.action_slot = action.slots[0]
        start, end = map(int, action.frame_range)
        assert (start, end) == tuple(action.frame_range)
        scene.frame_start, scene.frame_end = start, end
        scene.frame_set(start)
        lengths[name] = end - start
        print(name, start, end)
        export(ANIMS / (name + '.fbx'), [rig], True)

    poses = set()
    for name in CLIPS:
        objects = load_fbx(ANIMS / (name + '.fbx'))
        rig, bones = skeleton(objects)
        assert bones == reference and len(objects) == 1
        take, = bpy.data.actions
        start, end = take.frame_range
        assert abs(end - start - lengths[name]) < .01
        def pose(frame):
            bpy.context.scene.frame_set(round(frame))
            return tuple(round(x, 4) for b in rig.pose.bones for row in b.matrix for x in row)
        middle = pose((start + end) / 2)
        assert middle != pose(start)
        poses.add(middle)
        assert lengths[name] == 48
        joints = [b for b in rig.pose.bones if b.name.endswith('_r') and
                  b.name.split('_')[0] in ('index','middle','ring','pinky','thumb','hand')]
        angles = {b.name: [] for b in joints}
        rotations = {b.name: [] for b in joints}
        gaps = []
        for frame in range(49):
            bpy.context.scene.frame_set(round(start)+frame)
            for b in joints:
                rotations[b.name].append(b.matrix.to_quaternion())
                local = b.parent.matrix.inverted() @ b.matrix
                delta = rest[b.name].inverted() @ local
                angles[b.name].append(tuple(map(degrees,delta.to_euler('XYZ'))))
            gaps.append(1000*(rig.pose.bones['index_03_r'].tail-rig.pose.bones['thumb_03_r'].tail).length)
        print(name, start, end, 'tip distance mm', min(gaps), max(gaps),
              'wrist roll range', max(y for x,y,z in angles['hand_r'])-min(y for x,y,z in angles['hand_r']))
        if 'Grip' in name:
            curls = [-x for key, rows in angles.items() if not key.startswith(('hand','thumb'))
                     for x,y,z in rows]
            drift = max(max(axis)-min(axis) for rows in angles.values() for axis in zip(*rows))
            print('Grip flexion', min(curls), max(curls), 'max local axis drift', drift)
            # q and -q represent the same rotation. Measure the shortest arc.
            peak = max(degrees(2*acos(min(1.,abs(a.dot(b)))))
                       for samples in rotations.values()
                       for i,a in enumerate(samples) for b in samples[:i])
            print('Grip peak armature-space rotation difference', peak)
            assert min(curls)>35 and drift<5 and peak<5
    assert len(poses) == len(CLIPS)


def precipitate(scene):
    n = 48
    verts = [(r*cos(tau*i/n), r*sin(tau*i/n), z)
             for r,z in ((.037,.003),(.031,.028)) for i in range(n)]
    faces = [(i,(i+1)%n,n+(i+1)%n,n+i) for i in range(n)]
    faces.extend([tuple(reversed(range(n))),tuple(range(n,2*n))])
    mesh = bpy.data.meshes.new(LAYER)
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    uv = mesh.uv_layers.new(name='UVMap')
    for p in mesh.polygons:
        p.use_smooth = p.index < n
        for j,loop in enumerate(p.loop_indices):
            if p.index < n:
                coord = ((p.index + (j in (1,2)))/n, .02+.12*(j>=2))
            else:
                x,y,_ = verts[mesh.loops[loop].vertex_index]
                coord = (.25+.5*(p.index-n)+6*x, .5+6*y)
            uv.data[loop].uv = coord
    layer = bpy.data.objects.new(LAYER,mesh)
    scene.collection.objects.link(layer)
    return layer


def check_labels(objects):
    count = 0
    for obj in objects:
        if not obj.name.startswith(('SM_Bottle_', 'SM_Jar_')): continue
        m = obj.data
        columns = {}
        for p in m.polygons:
            if 'PaperLabel_UV' not in m.materials[p.material_index].name: continue
            assert p.normal.y < 0
            for i in p.loop_indices:
                x,y,z = m.vertices[m.loops[i].vertex_index].co
                u,v = m.uv_layers.active.data[i].uv
                assert abs(v-(z-.032)/.032)<1e-5
                columns.setdefault(round(x,6),set()).add(round(u,6))
            count += 1
        assert [columns[x] for x in sorted(columns)] == [{i/16} for i in range(17)]
    assert count == 64
    print('Verified label quads',count)


def caps():
    bpy.ops.wm.open_mainfile(filepath=str(ROOT / 'LabGlasswareTools_UE5.blend'))
    scene = bpy.context.scene
    check_labels(scene.objects)
    copies = [precipitate(scene)]
    for part in PARTS:
        source = scene.objects[part]
        hulls = [o for o in scene.objects if o.name.startswith('UCX_' + part + '_')]
        print(part, 'hulls', [o.name for o in hulls])
        pivot = source.matrix_world.translation.copy()
        for obj in [source, *hulls]:
            world = obj.matrix_world.copy()
            world.translation -= pivot
            name = obj.name
            obj.name = 'source_' + name
            clone = obj.copy()
            clone.name = name
            clone.parent = None
            clone.matrix_world = world
            scene.collection.objects.link(clone)
            copies.append(clone)
    bpy.context.view_layer.update()
    names = {o.name for o in copies}
    path = OUT / 'SM_LabCapsAndParts_UE5.fbx'
    export(path, copies, False)
    objects = load_fbx(path)
    assert set(objects.keys()) == names
    assert all(o.type == 'MESH' and not o.parent and o.data.polygons for o in objects)
    assert all(objects[n].location.length < 1e-6 for n in PARTS)
    layer = objects[LAYER]
    assert layer.location.length < 1e-6
    bm = bmesh.new()
    bm.from_mesh(layer.data)
    assert len(bm.verts)==96 and all(e.is_manifold and e.is_contiguous for e in bm.edges)
    assert bm.calc_volume(signed=True)>0
    for z,r in ((.003,.037),(.028,.031)):
        assert sum(abs(v.co.z-z)<1e-6 and abs(hypot(v.co.x,v.co.y)-r)<1e-6 for v in bm.verts)==48
    bm.free()
    check_labels(load_fbx(OUT / 'SM_LabGlasswareAndTools_UE5.fbx'))
    print('Verified models', sorted(names))


if __name__ == "__main__":
    import sys
    if "--parts-only" not in sys.argv:
        animations()
    caps()
