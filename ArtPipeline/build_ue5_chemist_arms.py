import sys, os
sys.path.insert(0,os.path.dirname(__file__))
from lab_common import *
reset()
rig=obj('SK_ChemistArms_Armature',bpy.data.armatures.new('Chemist'))
active(rig)
O.object.mode_set(mode='EDIT')
bones=rig.data.edit_bones
def bone(name,p,q,parent=None,deform=False):
    b=bones.new(name)
    b.head=p
    b.tail=q
    b.use_deform=deform
    if parent: b.parent=bones[parent]
    b.align_roll(V((0,0,1)))
    return name

bone('root',(0,-.55,0),(0,-.5,0))
verts,faces,slots,weights=[],[],[],[]
digits=['index','middle','ring','pinky','thumb']
def point(p,w):
    verts.append(world(p))
    weights.append(w)
    return len(verts)-1

def bridge(a,b,m,skip=()):
    for j in range(len(a)):
        if j in skip: continue
        k=(j+1)%len(a)
        faces.append((a[j],a[k],b[k],b[j]))
        slots.append(m)
def cap(a,m):
    faces.append(a)
    slots.append(m)

def blend(a,b,t):
    t=min(1,max(0,t))
    t=t*t*(3-2*t)
    return {a:1-t,b:t}

for sign,s in [(1,'_r'),(-1,'_l')]:
    def world(p):
        x,y,z=p
        return V((sign*(155+x),y,z))*.001
    def limb(name,p,q,parent,deform=True):
        return bone(name+s,world(p),world(q),parent,deform)
    clav=limb('clavicle',(-155,-500,0),(0,-500,0),'root',False)
    upper=limb('upperarm',(0,-500,0),(0,-270,0),clav,False)
    fore=limb('lowerarm',(0,-270,0),(0,0,0),upper)
    hand=limb('hand',(0,0,0),(0,91,0),fore)
    limb('ik_hand',(0,0,0),(0,35,0),hand,False)
    limb('tool_grip' if sign==1 else 'vessel_cradle',(0,75,-35),(0,99,-35),hand,False)
    rings=[]
    profile=[(-270,53,49),(-265,54,50),(-228,51,47),(-182,48,44),(-130,43,39),
             (-85,40,36),(-72,42,37),(-66,37,33),(-63,39,34),(-53,38,33),
             (-50,36,32),(-49,32,27),(-48,34,29),(-45,34,29),(-44,31,26),
             (-31,30,24),(-27,31,24),(-24,29,23),(-12,29,21),(0,30,20),
             (14,34,21),(33,41,22),(52,44,20),(72,44,17),(88,42,13)]
    for y,w,h in profile:
        ring=[]
        for i in range(20):
            a=pi*(i-4)/10
            x,z=w*sin(a),h*cos(a)
            if y>0:
                t=min(1,y/72)
                x=x*(1-t)+w*t*max(-1,min(1,(i-4 if i<=9 else 14-i)/4))
                z=z*(1-t)+h*t*(0 if i in (9,19) else 1 if i<=8 else -1)
                if x<0 and z<0: z-=7*exp(-((y-37)/25)**2)*(abs(x)/w)
            ring.append(point((x,y-(max(0,x)*.21 if y==88 else 0),z),blend(fore,hand,(y+31)/62)))
        if rings: bridge(rings[-1],ring,0 if y<=-49 else 2 if y<=-44 else 1,[18,19] if y in (33,52) else [])
        else: cap(ring,0)
        rings.append(ring)
    # Drop unused centre of the thumb opening before binding.
    borders=[ring[19]]+[point((x,86-max(x,0)*.21,0),{hand:1}) for x in (-21,0,21)]+[ring[9]]
    for j,d in enumerate(digits):
        thumb=j==4
        if thumb:
            prev=[rings[r][k] for r,k in [(-5,0),(-4,0),(-3,0),(-3,19),(-3,18),(-4,18),(-5,18),(-5,19)]]
            base=V((-36,33,-4))
            direction=V((-.71,.64,-.36)).normalized()
            side=V((.64,.71,0)).normalized()
            lengths=(32,27,22)
            radius=13
        else:
            i=j*2
            prev=[ring[i],ring[i+1],ring[i+2],borders[j+1],ring[16-i],ring[17-i],ring[18-i],borders[j]]
            x=-31.5+21*j
            base=V((x,86-max(x,0)*.21,0))
            direction=V(((j-1.4)*.045,1,-.045)).normalized()
            side=V((1,-direction.x/direction.y,0)).normalized()
            lengths=[(43,25,19),(47,28,20),(44,26,19),(36,20,16)][j]
            radius=[10,10,9.6,8.6][j]
        up=side.cross(direction).normalized()
        chain=[hand]
        start=0
        for n,L in enumerate(lengths):
            chain.append(limb(d+'_%02d'%(n+1),base+direction*start,base+direction*(start+L),chain[-1]))
            start+=L
        end=start
        keys=[(12 if thumb else 7,1.23 if thumb else 1),(19,1 if thumb else .96)]
        for k in (lengths[0],sum(lengths[:2])):
            keys.extend([(k-6,.92),(k-2,.99),(k,.91),(k+2,.98),(k+6,.87)])
        keys.extend([(end-8,.84),(end-4,.76),(end-1,.49),(end,.24)])
        for u,factor in keys:
            n=min(range(3),key=lambda n:abs(u-sum(lengths[:n])))
            w=blend(chain[n],chain[n+1],.5+(u-sum(lengths[:n]))/20)
            row=[]
            for k in range(8):
                a=(k-1)*pi/4
                row.append(point(base+direction*u+radius*factor*(side*sin(a)+up*cos(a)),w))
            bridge(prev,row,1)
            prev=row
        cap(prev,1)
O.object.mode_set(mode='OBJECT')
used=sorted(set(i for face in faces for i in face))
idx={v:i for i,v in enumerate(used)}
arm=mesh('SK_ChemistArms_UE5',[verts[i] for i in used],[[idx[i] for i in f] for f in faces],
         [mat('Cotton',(.76,.84,.9)),mat('Nitrile',(.018,.16,.44)),mat('Bead',(.014,.09,.26))],slots)
for b in rig.data.bones:
    if b.use_deform: arm.vertex_groups.new(name=b.name)
for i,v in enumerate(used):
    for key,w in weights[v].items():
        if w: arm.vertex_groups[key].add([i],w,'REPLACE')
active(arm)
mod=arm.modifiers.new('Surface','SUBSURF')
mod.levels=2
O.object.modifier_apply(modifier=mod.name)
O.object.vertex_group_normalize_all(lock_active=False)
unwrap(arm)
overlaps(arm.data,lambda ok,msg: None,repair=True)
arm.parent=rig
mod=arm.modifiers.new('Skin','ARMATURE')
mod.object=rig
mod.use_deform_preserve_volume=True
C.scene.frame_end=49
ad=rig.animation_data_create()
# Local flexion per joint (MCP, PIP, DIP), ordered as in digits.
# Calibrated against real bottle/jar cylinders (R=33-39 mm) and narrow lab tools (R=5-14 mm).
ready=((18,24,12),(22,28,14),(27,33,16),(32,38,18),(18,14,10))
poses={
    'Idle_Ready':ready,
    'Grip_ReagentBottle':((37.5,40.5,36.5),(40.0,44.0,37.0),(39.0,42.0,36.5),(36.5,36.5,36.5),(45.0,26.0,18.0)),
    'Pinch_PipetteDropper':((46.0,64.0,42.0),(52.0,70.0,46.0),(56.0,72.0,46.0),(50.0,62.0,40.0),(40.0,24.0,18.0)),
    'Turn_BuretteStopcock':((46.0,62.0,34.0),(48.0,64.0,36.0),(52.0,66.0,38.0),(56.0,68.0,40.0),(32.0,18.0,12.0)),
}
thumb_y={
    'Grip_ReagentBottle':(12.0,0.0,0.0),
    'Pinch_PipetteDropper':(-4.0,0.0,0.0),
    'Turn_BuretteStopcock':(-4.0,0.0,0.0),
}
thumb_z={
    'Grip_ReagentBottle':(14.0,-24.0,-14.0),
    'Pinch_PipetteDropper':(-18.0,-22.0,-14.0),
    'Turn_BuretteStopcock':(-32.0,-20.0,-12.0),
}
for clip,pose in poses.items():
    act=bpy.data.actions.new('Anim_'+clip)
    act.use_fake_user=True
    ad.action=act
    for frame in range(1,50):
        phase=tau*(frame-1)/48
        for b in rig.pose.bones:
            d, *parts=b.name.split('_')
            right=b.name.endswith('_r')
            turn=clip.startswith('Turn')
            breath=cos(phase+(.15 if right else .65))
            x=y=z=0
            if d=='lowerarm' and right and (clip.startswith('Grip') or clip.startswith('Pinch')):
                y=67
            if d=='hand':
                x=(-6 if right else 5)+(.72 if right and pose!=ready else 1.7)*breath
                y=(-18 if right else 14)+.55*sin(phase)
                z=-6 if right else 7
                if turn:
                    if right: y+=26*(1-cos(phase))
                    else: x-=16
            elif d in digits:
                i=digits.index(d)
                j=int(parts[0])-1
                sway=cos(phase+.32*i+.2*j+(.0 if right else .7))
                if right and pose!=ready:
                    x=-pose[i][j]+.48*sway
                    if clip.startswith('Pinch') and i in (0,4):
                        x-=1.2*(1-cos(2*phase))*(1,.6,.3)[j]
                    if i==4:
                        y=thumb_y[clip][j]
                        z=thumb_z[clip][j]
                else:
                    x=-ready[i][j]*(1 if right else .8)+1.6*sway
                    if i==4: z=(-18 if right else 14) if j==0 else 0
            b.rotation_mode='XYZ'
            b.rotation_euler=tuple(map(radians,(x,y,z)))
            b.keyframe_insert('rotation_euler',frame=frame)
    ad.action=None
for b in rig.pose.bones: b.rotation_euler=(0,0,0)
C.scene.frame_set(1)
# Preserve the authored frame. Rebuilding tangents at metre scale in the
# UE importer collapses small glove triangles to zero-length normals.
save('ChemistArms_UE5','SK_ChemistArms_UE5',True,smoothing='FACE',tangent_space=True)
