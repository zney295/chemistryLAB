import bpy, bmesh
from math import *
from mathutils import Vector as V
from pathlib import Path
D=Path(__file__).resolve().parent
E=D/'Exports'
O=bpy.ops
C=bpy.context

def reset():
    O.wm.read_factory_settings(use_empty=True)
    C.preferences.filepaths.save_version=0
    C.preferences.filepaths.file_preview_type='NONE'
    C.scene.unit_settings.system='METRIC'
    E.mkdir(exist_ok=True)

def obj(name,data=None):
    a=bpy.data.objects.new(name,data)
    C.collection.objects.link(a)
    return a

def active(a):
    O.object.select_all(action='DESELECT')
    a.select_set(True)
    C.view_layer.objects.active=a

def mat(name,color,metal=0,rough=.4):
    m=bpy.data.materials.new('MI_'+name)
    m.diffuse_color=(*color,1)
    m.metallic=metal
    m.roughness=rough
    m.use_nodes=True
    bs=m.node_tree.nodes.get('Principled BSDF')
    for key,val in [('Base Color',m.diffuse_color),('Metallic',metal),('Roughness',rough)]:
        bs.inputs[key].default_value=val
    return m

def mesh(name,v,f,materials,indices):
    m=bpy.data.meshes.new(name)
    m.from_pydata(v,[],f)
    for ma in materials: m.materials.append(ma)
    for p,i in zip(m.polygons,indices):
        p.material_index=i
        p.use_smooth=True
    bm=bmesh.new()
    bm.from_mesh(m)
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    bm.to_mesh(m)
    bm.free()
    return obj(name,m)

def unwrap(a):
    active(a)
    O.object.mode_set(mode='EDIT')
    O.mesh.select_all(action='SELECT')
    O.uv.smart_project(angle_limit=.98,island_margin=.003,margin_method='ADD')
    O.object.mode_set(mode='OBJECT')
    a.data.uv_layers.active.name='UVMap'

def save(blend,fbx,anim=False,smoothing='OFF',tangent_space=False):
    O.wm.save_as_mainfile(filepath=str(D/(blend+'.blend')))
    export_fbx(fbx,anim,smoothing,tangent_space)

def export_fbx(fbx,anim=False,smoothing='OFF',tangent_space=False):
    O.export_scene.fbx(filepath=str(E/(fbx+'.fbx')),axis_forward='-Z',axis_up='Y',
        apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',add_leaf_bones=False,
        bake_anim=anim,bake_anim_use_nla_strips=False,bake_anim_use_all_actions=True,
        bake_anim_simplify_factor=0,use_mesh_modifiers=True,mesh_smooth_type=smoothing,
        use_tspace=tangent_space)

import numpy as np
from collections import defaultdict
def overlaps(m,check,repair=False):
    uv=m.uv_layers['UVMap']
    points=np.array([l.uv[:] for l in uv.data])
    check(np.isfinite(points).all() and points.min()>=0 and points.max()<=1,'UV bounds '+str((points.min(),points.max())))
    tri=points[np.array([t.loops[:] for t in m.loop_triangles])]
    buckets=defaultdict(list)
    pairs=[]
    for i,(low,high) in enumerate(zip((tri.min(1)*128).astype(int),(tri.max(1)*128).astype(int))):
        seen=set()
        for x in range(low[0],high[0]+1):
            for y in range(low[1],high[1]+1):
                b=buckets[x,y]
                seen.update(b)
                b.append(i)
        pairs.extend((i,j) for j in seen)
    # Separating axes for both triangles, ignoring shared boundaries.
    count=0
    conflict=set()
    for k in range(0,len(pairs),25000):
        a,b=tri[np.array(pairs[k:k+25000]).T]
        edges=np.concatenate([a-np.roll(a,1,1),b-np.roll(b,1,1)],axis=1)
        normals=(edges[:,:,::-1]*[1,-1]).transpose(0,2,1)
        pa,pb=a@normals,b@normals
        mask=((pa.max(1)>pb.min(1)+1e-13)&(pb.max(1)>pa.min(1)+1e-13)).all(1)
        count+=int(mask.sum())
        if repair:
            for i in np.array(pairs[k:k+25000])[mask].ravel():
                conflict.add(m.loop_triangles[int(i)].polygon_index)
    if conflict:
        # Reproject folded quads into a padded atlas strip, preserving aspect.
        cols=80
        reserve=ceil(len(conflict)/cols)/cols+.003
        for l in uv.data: l.uv.y*=1-reserve
        for j,index in enumerate(sorted(conflict)):
            poly=m.polygons[index]
            assert len(poly.vertices)==4
            pts=[m.vertices[i].co for i in poly.vertices]
            ratio=max(.2,min(5,(pts[1]-pts[0]).length/(pts[2]-pts[1]).length))
            for i,(x,y) in zip(poly.loop_indices,[(0,0),(1,0),(1,1),(0,1)]):
                uv.data[i].uv=((j%cols+.12+.76*x*min(1,ratio))/cols,
                    1-(j//cols+.12+.76*y*min(1,1/ratio))/cols)
    return count


