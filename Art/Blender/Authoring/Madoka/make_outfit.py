import bpy,bmesh,json,math,sys
from pathlib import Path
from mathutils import Vector
OUT=Path(r'C:\gamesogong\outputs\Madoka_Outfit');OUT.mkdir(exist_ok=True)
SOURCE=Path(r'C:\gamesogong\GSE\BaseProject_SE\SimpleGame\Assets\Gemdoka\GLB\MG_Player_Modular.glb')
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=str(SOURCE))
rig=next(o for o in bpy.context.scene.objects if o.type=='ARMATURE')
if rig.animation_data:
    rig.animation_data.action=None
    for t in rig.animation_data.nla_tracks:t.mute=True
for p in rig.pose.bones:p.location=(0,0,0);p.rotation_mode='XYZ';p.rotation_euler=(0,0,0)
collection=bpy.data.collections.new('MG_Madoka_Parts');bpy.context.scene.collection.children.link(collection)
slots={k:[] for k in ['Head','Chest','Legs','Feet','Hands']};mats={};S=1/30
PINK=(.96,.48,.66);PALE=(.99,.59,.64);LIGHT=(1,.91,.86);RED=(.65,.09,.20);GOLD=(1,.71,.34);SKIN=(.98,.79,.73)
def material(c):
    if c in mats:return mats[c]
    m=bpy.data.materials.new('Madoka_'+str(len(mats)));m.diffuse_color=(*c,1);m.use_nodes=True
    p=m.node_tree.nodes.get('Principled BSDF');p.inputs['Base Color'].default_value=(*c,1);p.inputs['Roughness'].default_value=.78
    mats[c]=m;return m
def mesh(slot,label,bone,ps,fs,c):
    name=f'MG_Madoka_Parts__{label}_{bone.replace(".","_")}_{len(slots[slot]):02d}'
    d=bpy.data.meshes.new(name);d.from_pydata([tuple(x*S for x in p) for p in ps],[],fs);d.update()
    o=bpy.data.objects.new(name,d);collection.objects.link(o);d.materials.append(material(c));o['part_id']=label;o['bone']=bone;o['equipment_slot']=slot
    g=o.vertex_groups.new(name=bone);g.add(list(range(len(d.vertices))),1,'REPLACE');m=o.modifiers.new('Skin','ARMATURE');m.object=rig;slots[slot].append(o);return o
def box(slot,label,bone,a,b,c):
    x,y,z=a;X,Y,Z=b
    return mesh(slot,label,bone,[(x,y,z),(X,y,z),(X,Y,z),(x,Y,z),(x,y,Z),(X,y,Z),(X,Y,Z),(x,Y,Z)],[(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)],c)
def ellipsoid(slot,label,bone,center,radius,c,segments=10,rings=5):
    ps=[]
    for j in range(rings+1):
        a=math.pi*j/rings
        for i in range(segments):
            t=2*math.pi*i/segments
            ps.append((center[0]+radius[0]*math.sin(a)*math.cos(t),center[1]+radius[1]*math.sin(a)*math.sin(t),center[2]+radius[2]*math.cos(a)))
    fs=[]
    for j in range(rings):
        for i in range(segments):
            n=(i+1)%segments;fs.append((j*segments+i,j*segments+n,(j+1)*segments+n,(j+1)*segments+i))
    return mesh(slot,label,bone,ps,fs,c)
def prism(slot,label,bone,shape,y0,y1,c):
    ps=[(x,y,z) for y in [y0,y1] for x,z in shape];n=len(shape)
    fs=[tuple(range(n-1,-1,-1)),tuple(range(n,2*n))]+[(i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n)]
    return mesh(slot,label,bone,ps,fs,c)
def bow(slot,label,bone,x,y,z,size=1):
    for side in [-1,1]:
        prism(slot,label,bone,[(x,z),(x+side*7*size,z+5*size),(x+side*8*size,z-4*size)],y,y+2,RED)
    ellipsoid(slot,label,bone,(x,y+1,z),(2*size,1.8,2*size),PINK,8,4)

# Short coral twin tails, stepped fringe, and the red looped hair ribbons.
ellipsoid('Head','Hair','head',(0,-.6,64),(14.3,10.3,13.5),PALE,12,6)
for i,(x,w,z) in enumerate([(-10,5,67),(-5,5,69),(0,5,70),(5,5,68)]):
    prism('Head','Hair','head',[(x,75),(x+w,75),(x+w,68),(x+1,z)],10.5,12.3,PALE)
for side in [-1,1]:
    x=side*17
    ellipsoid('Head','Hair','head',(x,-1,61),(6.7,7.5,10.5),PINK,9,5)
    prism('Head','Hair','head',[(x-5,63),(x+6,62),(x+side*7,52),(x,55),(x-side*4,51)],-3,3,PALE)
    for s in [-1,1]:
        prism('Head','Head','head',[(x,72),(x+s*8,83),(x+s*7,71)],2,5.2,RED)
        prism('Head','Head','head',[(x+s*1.8,73),(x+s*6.2,80),(x+s*5.5,73)],5.25,5.6,LIGHT)
    box('Head','Head','head',(x-2,3,70),(x+2,7,75),RED)

# Bodice, contrast collar, chest bow and rounded short sleeves.
box('Chest','Chest','body',(-11,-8.6,29),(11,8.6,44),PINK)
prism('Chest','Chest','body',[(-11,44),(-8,49),(0,45),(8,49),(11,44),(8,41),(-8,41)],8.7,10.4,LIGHT)
prism('Chest','Chest','body',[(-11,32),(-8,29),(0,27),(8,29),(11,32)],8.7,9.8,RED)
box('Chest','Chest','body',(-10,-8.7,28),(10,8.7,31),LIGHT)
bow('Chest','Chest','body',0,10.6,40,.92)
ellipsoid('Chest','Chest','body',(0,13,39),(1.7,1.2,2.3),GOLD,8,4)
for side,suffix in [(-1,'L'),(1,'R')]:
    ellipsoid('Chest','Chest','arm.'+suffix,(side*14,0,42),(6,5.8,6.2),LIGHT,10,5)
    box('Chest','Chest','arm.'+suffix,(side*14-3.7,-4,35),(side*14+3.7,4,38),RED)

# Closed layered, scalloped skirt; no transparent material or texture dependency.
def skirt(label,z0,z1,r0,r1,c,scallop=0):
    n=24;ps=[]
    for ring,(z,r) in enumerate([(z0,r0),(z1,r1)]):
        for i in range(n):
            t=2*math.pi*i/n;zz=z-(scallop*(1-math.cos(t*12))*.5 if ring else 0)
            ps.append((math.cos(t)*r,math.sin(t)*r*.70,zz))
    fs=[tuple(range(n-1,-1,-1)),tuple(range(n,2*n))]+[(i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n)]
    mesh('Legs',label,'body',ps,fs,c)
skirt('Legs',29,21,11.7,21.7,LIGHT,2.5)
skirt('Legs',32,24,11.5,20.2,PINK,2)
skirt('Legs',24,22.5,20.3,20.8,RED,1.3)
for side,suffix in [(-1,'L'),(1,'R')]:
    x=side*6
    box('Legs','Legs','leg.'+suffix,(x-3.35,-3.35,7.5),(x+3.35,3.35,24.5),LIGHT)
    box('Legs','Legs','leg.'+suffix,(x-3.5,-3.5,21),(x+3.5,3.5,23.7),PINK)
    # Red shoes, small ankle straps and bows.
    box('Feet','Feet','leg.'+suffix,(x-4.35,-4.4,0),(x+4.35,7.7,5.8),RED)
    box('Feet','Feet','leg.'+suffix,(x-3.8,-4.3,4.8),(x+3.8,1.5,12.8),RED)
    box('Feet','Feet','leg.'+suffix,(x-3.6,1.6,7.5),(x+3.6,4.4,9.6),RED)
    bow('Feet','Feet','leg.'+suffix,x,4.5,12,.4)
    # Long white glove/cuff follows the original hand's rigid arm group.
    hx=-18 if side<0 else 15
    box('Hands','Hands','arm.'+suffix,(hx-3.4,-3.4,23),(hx+3.4,3.4,35.2),LIGHT)
    box('Hands','Hands','arm.'+suffix,(hx-3.65,-3.65,33.3),(hx+3.65,3.65,35.6),PINK)

# Keep all pieces as source objects with stable IDs, grouped by slot for export.
for slot,objects in list(slots.items()):
    groups={}
    for ob in objects:groups.setdefault((ob['part_id'],ob['bone']),[]).append(ob)
    combined=[]
    for index,((label,bone),group) in enumerate(groups.items()):
        bpy.ops.object.select_all(action='DESELECT')
        for ob in group:ob.select_set(True)
        bpy.context.view_layer.objects.active=group[0]
        if len(group)>1:bpy.ops.object.join()
        ob=bpy.context.view_layer.objects.active;ob.name=f'MG_Madoka_Parts__{label}_{bone.replace(".","_")}_{index:02d}';ob.data.name=ob.name;combined.append(ob)
    slots[slot]=combined
names={'Head':'마도카의 머리장식','Chest':'마도카의 상의','Legs':'마도카의 하의','Feet':'마도카의 신발','Hands':'마도카의 장갑'}
item_ids={'Head':23,'Chest':24,'Legs':25,'Feet':26,'Hands':27}
manifest={'schema':'gemdoka_outfit_1','set':'Madoka','items':[],'units':'meters','bone_rig':'same 7-bone Gemdoka rig'}
for slot,objects in slots.items():
    for ob in objects:
        bm=bmesh.new();bm.from_mesh(ob.data);bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(ob.data);bm.free();ob.data.update()
    bpy.ops.object.select_all(action='DESELECT');rig.select_set(True)
    for o in objects:o.select_set(True)
    bpy.context.view_layer.objects.active=rig
    bpy.ops.export_scene.gltf(filepath=str(OUT/('MG_Madoka_'+slot+'.glb')),use_selection=True,export_format='GLB',export_animations=True,export_animation_mode='NLA_TRACKS',export_extras=True)
    manifest['items'].append({'name':names[slot],'item_id':item_ids[slot],'slot':slot,'file':'MG_Madoka_'+slot+'.glb','mesh_nodes':[o.name for o in objects]})
for o in list(bpy.context.scene.objects):
    if o.type=='MESH' and o not in sum(slots.values(),[]):
        o.hide_render=not ('__Base_Body_' in o.name or '__Base_Face_' in o.name or '__Weapon0_' in o.name)
        o.hide_set(o.hide_render)
scene=bpy.context.scene;scene.render.engine='CYCLES';scene.cycles.samples=24;scene.render.resolution_x=1100;scene.render.resolution_y=1200;scene.render.resolution_percentage=100;scene.view_settings.view_transform='AgX'
scene.world=bpy.data.worlds.new('Madoka studio');scene.world.use_nodes=True;scene.world.node_tree.nodes.get('Background').inputs[0].default_value=(.5,.48,.48,1);scene.world.node_tree.nodes.get('Background').inputs[1].default_value=.65
bpy.ops.mesh.primitive_plane_add(size=30,location=(0,0,-.015));floor=bpy.context.object;floor.name='DISPLAY_Floor';floor.data.materials.append(material((.24,.20,.25)))
def aim(o,p):o.rotation_euler=(Vector(p)-o.location).to_track_quat('-Z','Y').to_euler()
bpy.ops.object.camera_add(location=(3,6,3));cam=bpy.context.object;cam.data.type='ORTHO';cam.data.ortho_scale=3.9;aim(cam,(0,0,1.35));scene.camera=cam
for xyz,power in [((0,3,6),450),((-4,0,4),300)]:
    bpy.ops.object.light_add(type='AREA',location=xyz);o=bpy.context.object;o.data.energy=power;o.data.size=4;aim(o,(0,0,1))
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':area.spaces.active.region_3d.view_perspective='CAMERA';area.spaces.active.overlay.show_overlays=False;area.spaces.active.shading.type='MATERIAL'
bpy.ops.object.select_all(action='DESELECT');scene.frame_set(1)
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'Madoka_Outfit.blend'))
(OUT/'outfit_manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
if '--skip-render' not in sys.argv:
    scene.render.filepath=str(OUT/'Madoka_Outfit_Preview.png');bpy.ops.render.render(write_still=True)
print('MADOKA_OUTFIT_COMPLETE',sum(len(x) for x in slots.values()))
