"""Blender asset authoring only; does not change or run the game."""
import bpy, math, json, hashlib
from pathlib import Path
from mathutils import Vector

OUT=Path(r'C:\gamesogong\outputs\Gemdoka_Blender_Models')
SRC=Path(r'C:\gamesogong\GSE\BaseProject_SE\SimpleGame')
OUT.mkdir(parents=True,exist_ok=True)
(OUT/'GLB').mkdir(exist_ok=True)
bpy.ops.object.select_all(action='SELECT'); bpy.ops.object.delete(use_global=False)
for c in list(bpy.data.collections):
    if c.name!='Collection' and not c.objects: bpy.data.collections.remove(c)
S=1/30
PAPER=(1,.92,.85); ROSE=(.96,.49,.73); SKIN=(.98,.79,.73); VIOLET=(.64,.43,.85)
STONE=(.61,.53,.71); WOOD=(.30,.20,.36); DARK=(.12,.09,.24); GOLD=(1,.83,.49)
materials={}; entries=[]; current=None; parts=[]; serial=0

def mat(c,e=1):
    key=tuple(c)+(e,)
    if key in materials:return materials[key]
    m=bpy.data.materials.new('MG_Color_'+str(len(materials)).zfill(3)); m.diffuse_color=(*c,1);m.use_nodes=True
    p=m.node_tree.nodes.get('Principled BSDF');p.inputs['Base Color'].default_value=(*c,1);p.inputs['Roughness'].default_value=.82
    p.inputs['Emission Color'].default_value=(*c,1);p.inputs['Emission Strength'].default_value=max(0,e-1)
    materials[key]=m;return m

def begin(name,category):
    global current,parts,serial
    current=bpy.data.collections.new(name);bpy.context.scene.collection.children.link(current);parts=[];serial=0
    current['category']=category

def geo(label,points,faces,color,e=1,bone='body'):
    global serial
    name=f'{current.name}__{label}_{serial:03d}';serial+=1
    data=bpy.data.meshes.new(name);data.from_pydata([tuple(v*S for v in p) for p in points],[],faces);data.update()
    ob=bpy.data.objects.new(name,data);current.objects.link(ob);ob.data.materials.append(mat(color,e));ob['part_id']=label;ob['bone']=bone
    # Normals are recalculated for closed volumes; intentionally thin trim is double sided in GLB.
    parts.append(ob);return ob

def block(lo,hi,c,e=1,label='Body',bone='body'):
    x,y,z=lo;X,Y,Z=hi
    # Runtime painter order permits coincident costume surfaces. Give later
    # layers a subpixel clearance so the same shapes work in a depth renderer.
    clearance=(serial+1)*.002
    x-=clearance;y-=clearance;z-=clearance;X+=clearance;Y+=clearance;Z+=clearance
    return geo(label,[(x,y,z),(X,y,z),(X,Y,z),(x,Y,z),(x,y,Z),(X,y,Z),(X,Y,Z),(x,Y,Z)],
               [(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)],c,e,bone)

def face(points,c,e=1,label='Trim'):
    return geo(label,points,[tuple(range(len(points)))],c,e)

def front(x,y,z,w,h,c,e=1,label='FrontTrim'):
    return face([(x,y,z),(x+w,y,z),(x+w,y,z+h),(x,y,z+h)],c,e,label)

def side(x,y,z,w,h,c,e=1,label='SideTrim'):
    return face([(x,y,z),(x,y+w,z),(x,y+w,z+h),(x,y,z+h)],c,e,label)

def shade(c,v):return tuple(min(1,t*v) for t in c)

def rod(a,b,r,c,e=1,label='Wand',bone='arm.L'):
    a,b=Vector(a),Vector(b);axis=(b-a).normalized();right=axis.cross(Vector((0,1,0) if abs(axis.x)>.9 else (1,0,0))).normalized();up=axis.cross(right).normalized()
    ps=[tuple((a if i<4 else b)+right*(-r if i%4 in (0,3) else r)+up*(-r if i%4<2 else r)) for i in range(8)]
    return geo(label,ps,[(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)],c,e,bone)

def limb(a,b,w,c,label,bone):
    a,b=Vector(a),Vector(b)
    for i in range(4):
        v=a.lerp(b,(i+.5)/4);block(v-Vector((w,w,w)),v+Vector((w,w,w)),c,label=label,bone=bone)

def wand(tier=0):
    hand=Vector((-18,0,27));axis=Vector((0,.12,1)).normalized();right=axis.cross(Vector((1,0,0))).normalized()
    along=lambda n:hand+axis*n
    shaft=(.96,.75,.85) if tier==0 else (.88,.84,.98)
    gem=[(.99,.60,.84),(.56,.55,.95),(.96,.43,.18),(.35,.87,.91)][tier]
    e=3.2 if tier==2 else 2.2
    for a,b,r,c,en in [(-14,34,2,shaft,1),(29,33,3,(.98,.64,.25),1),(34,43,4,gem,e),(42,46,2,gem,e)]:rod(along(a),along(b),r,c,en)
    rod(along(39)-right*8,along(39)+right*8,1.5,gem,e)
    rod(along(30)-right*5,along(26)-right*9,1.3,ROSE,label='WandRibbon')
    rod(along(30)+right*5,along(25)+right*9,1.3,ROSE,label='WandRibbon')

def clothing(tier):
    fabric={1:(.94,.72,.84),2:(.74,.69,.94),3:VIOLET}[tier]
    B=block
    if tier==2:
        B((-14,6,72),(14,10,76),fabric,label='Head_02_Tiara',bone='head');B((-3,10,70),(3,13,79),GOLD,1.3,'Head_02_Gem','head')
    else:
        for lo,hi,c,e in [((10,5,70),(18,11,76),ROSE if tier==3 else fabric,1),((18,5,70),(25,11,76),ROSE if tier==3 else fabric,1),((15,10,68),(20,13,78),GOLD,1.4)]:B(lo,hi,c,e,'Head_03_Ribbon' if tier==3 else 'Head_01_Ribbon','head')
        for s in [-1,1]: B((s*18-5,-9,65),(s*18+5,-1,70),ROSE if tier==3 else fabric,label='Head_RibbonTail',bone='head')
    for lo,hi,c,e in [((-15,-10,21),(15,10,27),PAPER,1),((-13,-9,27),(13,9,33),fabric,1),((-10.5,-7.5,33),(10.5,7.5,46),fabric,1),((-12,-8,43),(12,8,48),PAPER,1),((-8,8,37),(-1,11,43),ROSE,1),((1,8,37),(8,11,43),ROSE,1),((-2,10,38),(2,13,42),GOLD,1.3),((-2,8,27),(2,10,37),ROSE,1)]:B(lo,hi,c,e,f'Chest_0{tier}_Dress','body')
    limb((-13,0,44),(-17,0,36),3.3,PAPER,'Chest_Sleeve_L','arm.L')
    B((11.5,-4.5,35),(18.5,4.5,46.5),PAPER,label='Chest_Sleeve_R',bone='arm.R')
    for s,suffix in [(-1,'L'),(1,'R')]:
        x=s*6
        B((x-3.3,-3.3,7),(x+3.3,3.3,26.5),PAPER if tier==3 else fabric,label=f'Legs_0{tier}_{suffix}',bone=f'leg.{suffix}')
        B((x-4.3,-4.3,0),(x+4.3,7.3,8.5),ROSE if tier==3 else fabric,label=f'Feet_0{tier}_{suffix}',bone=f'leg.{suffix}')
        B((x-2,7.4,5),(x+2,8,7),PAPER,label='Feet_Trim_'+suffix,bone=f'leg.{suffix}')
    B((-21.1,-3.1,23),(-14.9,3.1,31),PAPER if tier==3 else fabric,label=f'Hands_0{tier}_L',bone='arm.L')
    B((11.7,-3.3,24.5),(18.3,3.3,33),PAPER if tier==3 else fabric,label=f'Hands_0{tier}_R',bone='arm.R')

ROLES=['Traveler','Settler','Wanderer','Guardian','Giver','Cautious','Merchant','Hunter','Raider','EnemyArcher','EnemyHexer']
def character(role,tier=0):
    player=role=='Traveler';enemy=role.startswith('Enemy');B=block
    cloth,trim,hair=VIOLET,PAPER,(.39,.28,.52)
    if player:hair=(.72,.52,.90)
    styles={'Merchant':((.74,.40,.65),GOLD,hair),'Hunter':((.28,.55,.50),(.73,.89,.69),hair),'Raider':((.49,.26,.46),ROSE,hair),'Guardian':((.43,.48,.71),trim,hair),'Giver':((.39,.61,.55),trim,hair),'Settler':((.62,.43,.67),trim,(.40,.23,.32)),'Wanderer':((.38,.46,.68),trim,hair),'EnemyArcher':((.29,.31,.48),(.91,.63,.47),hair),'EnemyHexer':((.39,.23,.58),(.71,.55,.92),hair)}
    cloth,trim,hair=styles.get(role,(cloth,trim,hair))
    for s,suf in [(-1,'L'),(1,'R')]:
        x=s*6;B((x-4,-4,0),(x+4,7,8),SKIN if player else DARK,label='Body_Foot_'+suf,bone='leg.'+suf);B((x-3,-3,8),(x+3,3,26),SKIN if player else trim,label='Body_Leg_'+suf,bone='leg.'+suf)
        if s<0 and player:
            limb((-13,0,44),(-17,0,36),2.7,SKIN,'Body_UpperArm_L','arm.L');limb((-17,0,36),(-18,0,27),2.5,SKIN,'Body_Forearm_L','arm.L')
        else:
            x=s*15;B((x-3,-4,32),(x+3,4,46),SKIN if player else cloth,label='Body_UpperArm_'+suf,bone='arm.'+suf);B((x-3,-3,25),(x+3,3,33),SKIN,label='Body_Hand_'+suf,bone='arm.'+suf)
    if player:
        for lo,hi,c in [((-10,-7,27),(10,7,47),SKIN),((-4,-4,47),(4,4,53),SKIN),((-11,-8,21),(11,8,29),(1,1,1)),((-9,-7,18),(-2,7,23),(1,1,1)),((2,-7,18),(9,7,23),(1,1,1)),((-10,-7,33),(10,7,44),(1,1,1)),((-8,-7,44),(-4,7,48),(1,1,1)),((4,-7,44),(8,7,48),(1,1,1))]:B(lo,hi,c,label='Body_00_Base')
        for s in [-1,1]:
            x=s*18;B((x-4,-9,40),(x+4,-3,70),hair,label='Hair_02_TwinTail',bone='head');B((x-3,-8,34),(x+3,-2,44),hair,label='Hair_02_TwinTailTip',bone='head')
    else:
        for lo,hi,c in [((-12,-8,21),(12,8,30),cloth),((-10,-7,30),(10,7,46),cloth),((-12,-8,43),(12,8,48),trim),((-11,-8,29),(11,8,32),DARK),((-2,8,30),(2,10,34),GOLD)]:B(lo,hi,c,label='Outfit_'+role)
    hc=cloth if enemy else hair
    for lo,hi,c,label in [((-13,-9,50),(13,9,72),hc,'Hair_00_Core'),((-11,9,52),(11,11,70),DARK if enemy else SKIN,'Face_00'),((-13,-9,71),(13,8,77),hc,'Hair_00_Crown'),((-15,-7,51),(-11,11,71),hc,'Hair_00_SideL'),((11,-7,51),(15,11,71),hc,'Hair_00_SideR'),((-11,10,68),(-3,12,73),hc,'Hair_00_BangsL'),((0,10,69),(9,12,74),hc,'Hair_00_BangsR'),((-8,11,58),(-3,13,65),trim if enemy else (.28,.15,.45),'Face_00_EyeL'),((3,11,58),(8,13,65),trim if enemy else (.28,.15,.45),'Face_00_EyeR')]:B(lo,hi,c,1.7 if enemy and 'Eye' in label else 1,label,'head')
    if not enemy:
        for lo,hi,c in [((-7,13,63),(-5,14,65),PAPER),((4,13,63),(6,14,65),PAPER),((-10,11,55),(-7,12,57),ROSE),((7,11,55),(10,12,57),ROSE)]:B(lo,hi,c,label='Face_00_Detail',bone='head')
    if role=='Merchant':
        for lo,hi,c,label,bone in [((-17,-12,73),(17,12,77),cloth,'Hat_Brim','head'),((-10,-8,77),(10,8,85),cloth,'Hat_Crown','head'),((-10,-8,78),(10,8,81),GOLD,'Hat_Band','head'),((-7,8,22),(7,10,42),PAPER,'Apron','body'),((13,-5,17),(23,5,30),WOOD,'Bag','arm.R'),((16,5,21),(20,7,26),GOLD,'Bag_Buckle','arm.R')]:B(lo,hi,c,label=label,bone=bone)
    if role in ['Hunter','EnemyArcher']:
        for lo,hi,c in [((17,3,22),(21,7,58),WOOD),((12,3,20),(18,7,26),trim),((12,3,54),(18,7,60),trim),((11,4,23),(12,5,57),PAPER)]:B(lo,hi,c,label='Bow',bone='arm.R')
    elif role=='EnemyHexer':
        for lo,hi,c in [((-19,-13,74),(19,13,78),cloth),((-10,-8,78),(10,8,87),cloth),((-5,-5,87),(5,5,94),cloth),((-2,-2,94),(2,2,99),trim)]:B(lo,hi,c,label='Hat_Witch',bone='head')
        B((16,1,10),(19,4,71),WOOD,label='Staff',bone='arm.R');B((12,-1,69),(23,7,80),VIOLET,2.2,'Staff_Orb','arm.R')
    elif role in ['Guardian','Raider']:
        B((15,1,12),(18,4,62),WOOD,label='Staff',bone='arm.R');B((11,-2,59),(22,7,68),trim,1.6,'Staff_Gem','arm.R')
    elif role in ['Giver','Settler']:
        B((12,-5,14),(23,5,26),WOOD,label='Bag',bone='arm.R');B((14,-4,26),(21,4,31),ROSE,label='Bag_Trim',bone='arm.R')
    if role in ['Wanderer','Guardian','Giver','Cautious']:B((4,9,35),(8,11,42),(.57,.90,.83),1.7,'Brooch','body')
    if player:
        if tier:clothing(tier)
        wand()

def rig():
    meshes=list(parts);arm=bpy.data.armatures.new(current.name+'__Skeleton');ob=bpy.data.objects.new(current.name+'__Rig',arm);current.objects.link(ob)
    bpy.context.view_layer.objects.active=ob;ob.select_set(True);bpy.ops.object.mode_set(mode='EDIT')
    specs={'root':((0,0,0),(0,0,10),None),'body':((0,0,25),(0,0,48),'root'),'head':((0,0,50),(0,0,77),'body'),'arm.L':((-13,0,44),(-18,0,27),'body'),'arm.R':((15,0,44),(15,0,27),'body'),'leg.L':((-6,0,26),(-6,0,2),'root'),'leg.R':((6,0,26),(6,0,2),'root')}
    for name,(a,b,parent) in specs.items():
        bone=arm.edit_bones.new(name);bone.head=Vector(a)*S;bone.tail=Vector(b)*S
        if parent:bone.parent=arm.edit_bones[parent]
    bpy.ops.object.mode_set(mode='OBJECT');ob.select_set(False)
    for mesh in meshes:
        bone=mesh['bone'];g=mesh.vertex_groups.new(name=bone);g.add(list(range(len(mesh.data.vertices))),1,'REPLACE');mod=mesh.modifiers.new('RigidSkin','ARMATURE');mod.object=ob
    # Preserve the approved block shape with rigid weights. These are editable
    # authoring clips; game pose overlays and timing still belong to integration.
    for clip,length in [('Idle',60),('Walk',30),('Run',24),('Jump',36),('TurnLeft',30),('TurnRight',30),('Cast',12)]:
        act=bpy.data.actions.new(current.name+'__'+clip);ob.animation_data_create();ob.animation_data.action=act
        for f in range(1,length+2):
            t=(f-1)/length;wave=math.sin(t*2*math.pi)
            for p in ob.pose.bones:p.location=(0,0,0);p.rotation_mode='XYZ';p.rotation_euler=(0,0,0)
            if clip in ['Walk','Run']:
                amp=(5 if clip=='Walk' else 8)*S
                for name,sign in [('leg.L',-1),('leg.R',1),('arm.L',1),('arm.R',-1)]:
                    p=ob.pose.bones[name];world=Vector((0,sign*wave*amp,max(0,sign*wave)*amp*.6 if name.startswith('leg') else 0));p.location=p.bone.matrix_local.to_3x3().inverted()@world
                ob.pose.bones['body'].location.z=abs(wave)*2*S
                ob.pose.bones['head'].rotation_euler.y=wave*.025
            elif clip=='Idle':ob.pose.bones['body'].location.z=math.sin(t*2*math.pi)*.3*S
            elif clip=='Jump':ob.pose.bones['root'].location.z=math.sin(math.pi*t)*15*S
            elif clip.startswith('Turn'):ob.pose.bones['root'].rotation_euler.z=math.radians(45)*(1 if clip=='TurnLeft' else -1)*(t*t*(3-2*t))
            elif clip=='Cast':ob.pose.bones['arm.L'].rotation_euler.x=math.sin(math.pi*t)*-1.1
            for p in ob.pose.bones:p.keyframe_insert('location',frame=f,group=p.name);p.keyframe_insert('rotation_euler',frame=f,group=p.name)
        track=ob.animation_data.nla_tracks.new();track.name=clip;strip=track.strips.new(clip,1,act);track.mute=True
    ob.animation_data.action=None
    for p in ob.pose.bones:p.location=(0,0,0);p.rotation_euler=(0,0,0)
    parts.append(ob)

def finish(animated=False,extra=None):
    global parts
    # Consolidate decorative blocks into Lego-like logical parts. Preserve
    # rigid bone ownership so limbs remain independently reusable.
    groups={}
    for ob in parts:
        key=(ob.get('part_id',ob.name).split('_')[0],ob.get('bone','body'))
        groups.setdefault(key,[]).append(ob)
    merged=[]
    for index,((label,bone),objects) in enumerate(groups.items()):
        if len(objects)==1:merged.extend(objects);continue
        verts=[];polys=[];mats=[];indices=[]
        for ob in objects:
            offset=len(verts);verts.extend(tuple(ob.matrix_world@v.co) for v in ob.data.vertices)
            for p in ob.data.polygons:
                polys.append(tuple(offset+i for i in p.vertices));m=ob.data.materials[p.material_index]
                if m not in mats:mats.append(m)
                indices.append(mats.index(m))
        name=f'{current.name}__{label}_{bone.replace(".","_")}_{index:02d}'
        data=bpy.data.meshes.new(name);data.from_pydata(verts,[],polys);data.update()
        ob=bpy.data.objects.new(name,data);current.objects.link(ob);ob['part_id']=label;ob['bone']=bone
        for m in mats:data.materials.append(m)
        for p,mi in zip(data.polygons,indices):p.material_index=mi
        for old in objects:bpy.data.objects.remove(old,do_unlink=True)
        merged.append(ob)
    parts=merged
    if animated:rig()
    bpy.ops.object.select_all(action='DESELECT')
    for o in parts:o.select_set(True)
    bpy.context.view_layer.objects.active=parts[0]
    bpy.ops.export_scene.gltf(filepath=str(OUT/'GLB'/(current.name+'.glb')),use_selection=True,export_format='GLB',export_animations=animated,export_animation_mode='NLA_TRACKS',export_force_sampling=True,export_frame_range=False,export_extras=True)
    entries.append({'id':current.name,'file':'GLB/'+current.name+'.glb','category':current['category'],'mesh_nodes':[o.name for o in parts if o.type=='MESH'],'part_indices':extra or {},'clips':['Idle','Walk','Run','Jump','TurnLeft','TurnRight','Cast'] if animated else []})

def building(chapel,variant,scale=1,lit=True):
    w=(44 if chapel else 38)*scale;d=(38 if chapel else 28)*scale;h=132 if chapel else 88;roof=66 if chapel else 48
    plaster=(.89,.80,.82);slate=[(.51,.33,.72),(.65,.36,.65),(.35,.44,.69),(.43,.29,.61)][variant%4];window=(1,.78,.39) if lit else (.54,.45,.66);light=2.3 if lit else 1
    block((-w,-d,0),(w,d,h),plaster,label='Plaster');block((-w-2,-d-2,0),(w+2,d+2,8),STONE,label='Foundation')
    for x in [-w,0,w-4]:front(x,d+.05,8,4,h-8,WOOD,label='Timber')
    for y in [-d,0,d-4]:side(w+.05,y,8,4,h-8,WOOD,label='Timber')
    front(-w,d+.08,h-8,w*2,6,WOOD);side(w+.08,-d,h-8,d*2,6,WOOD);front(-w,d+.08,48,w*2,4,WOOD);side(w+.08,-d,48,d*2,4,WOOD)
    front(-12,d+1,8,24,38,DARK,label='DoorFrame');front(-9,d+2,8,18,34,(.42,.26,.42),label='Door');front(5,d+3,23,2,3,GOLD,label='Knob');block((-15,d,0),(15,d+6,5),STONE,label='Step')
    for s in [-1,1]:
        x=s*(w-15)-6
        front(x-3,d+1,h-37,18,27,WOOD,label='WindowFrame');front(x,d+2,h-34,12,21,window,light,'Window');front(x+5,d+3,h-34,2,21,WOOD);front(x,d+3,h-25,12,2,WOOD)
        block((x-3,d+1,h-43),(x+15,d+7,h-38),WOOD,label='FlowerBox')
        for f in range(3):
            fx=x+f*5;front(fx,d+8,h-38,3,5,(.31,.53,.46),label='FlowerStem');front(fx-1,d+9,h-34,5,4,(.96,.50,.72),label='Flower')
    side(w+1,-13,h-38,26,27,WOOD);side(w+2,-10,h-35,20,21,window,light,'SideWindow');side(w+3,-1,h-35,2,21,WOOD);side(w+3,-10,h-26,20,2,WOOD)
    rx,ry=w+7,d+7
    face([(-rx,ry,h),(rx,ry,h),(0,ry,h+roof)],plaster,label='GableFront');face([(rx,-ry,h),(-rx,-ry,h),(0,-ry,h+roof)],plaster,label='GableBack');front(-2,ry+1,h,4,roof-5,WOOD)
    for s in [-1,1]:
        face([(0,-ry,h+roof),(rx*s,-ry,h),(rx*s,ry,h),(0,ry,h+roof)],shade(slate,.80 if s>0 else 1.12),label='Roof')
        for row in range(7):
            a=(row+.5)/7;b=a+.035
            face([(rx*a*s,-ry,h+roof*(1-a)+.05),(rx*b*s,-ry,h+roof*(1-b)+.05),(rx*b*s,ry,h+roof*(1-b)+.05),(rx*a*s,ry,h+roof*(1-a)+.05)],shade(slate,1.30),label='RoofTileRow')
            for tile in range(5):
                y=-ry+tile*ry*.4+(row%2)*4;n=min(.98,a+.1)
                face([(rx*a*s,y,h+roof*(1-a)+.10),(rx*n*s,y,h+roof*(1-n)+.10),(rx*n*s,y+1,h+roof*(1-n)+.10),(rx*a*s,y+1,h+roof*(1-a)+.10)],shade(slate,.67),label='RoofTileSeam')
    block((-3,-ry,h+roof-1),(3,ry,h+roof+3),shade(slate,1.25),label='Ridge');block((-w*.65,-d*.6,h+roof*.45),(-w*.65+10,-d*.6+10,h+roof*.85),STONE,label='Chimney')
    if chapel:
        block((-2,ry-4,h+roof),(2,ry,h+roof+24),GOLD,label='Spire');block((-10,ry-4,h+roof+9),(10,ry,h+roof+13),GOLD,label='SpireStar');front(-4,ry+1,h+roof+7,8,8,(.98,.53,.84),2.3,'SpireGem')

for tier in [0,3,1,2]:
    begin('MG_Player_'+['Base','RoseOutfit','TiaraOutfit','StarterOutfit'][tier],'player');character('Traveler',tier);finish(True,{'Face':0,'Hair':2,'Body':0,'Head':tier,'Chest':tier,'Legs':tier,'Hands':tier,'Feet':tier,'Weapon':0})
for role in ROLES[1:]:
    begin('MG_'+('MOB_' if role.startswith('Enemy') else 'NPC_')+role,'monster' if role.startswith('Enemy') else 'npc');character(role);finish(True,{'Face':0,'Hair':0,'Outfit':ROLES.index(role)})
begin('MG_MOB_CrystalSlime','monster')
for lo,hi,c,e in [((-14,-10,4),(14,10,30),(.37,.25,.54),1),((-18,-8,8),(18,8,23),(.43,.30,.63),1),((-10,-8,30),(10,8,39),(.54,.38,.74),1),((-8,-4,39),(-3,1,49),ROSE,1.5),((3,-3,39),(7,1,46),VIOLET,1.5),((-9,10,20),(-4,12,26),PAPER,1.5),((4,10,20),(9,12,26),PAPER,1.5),((-3,10,13),(3,12,15),DARK,1),((-15,-6,0),(-5,5,8),DARK,1),((5,-6,0),(15,5,8),DARK,1)]:block(lo,hi,c,e,label='CrystalSlime')
finish(True)
for chapel in [False,True]:
    for v in range(4):
        begin(f'MG_ENV_{"Sanctuary" if chapel else "House"}_{v:02d}','building');building(chapel,v);finish()
for v in range(4):
    begin(f'MG_ENV_Residence_{v:02d}','building');building(False,v,.55);finish()

# Nature and interactables are authored as closed block volumes: the approved
# runtime silhouettes were layered screen-space rectangles, not complete 3D meshes.
def screenblock(x,y,w,h,c,depth=8,e=1,label='Volume'):
    return block((x,-depth/2,-y-h),(x+w,depth/2,-y),c,e,label)

for blossom in [False,True]:
    begin('MG_ENV_Tree_'+('Blossom' if blossom else 'Teal'),'nature')
    screenblock(-7,-80,14,85,(.27,.18,.34),14,label='Trunk');screenblock(-3,-76,4,72,(.46,.31,.47),14.1,label='Bark')
    leaf=(.64,.41,.72) if blossom else (.18,.36,.40);light=(.84,.55,.79) if blossom else (.29,.48,.49)
    for x,y,w,h,c in [(-34,-87,66,28,leaf),(-29,-106,58,34,leaf),(-20,-119,40,27,leaf),(-32,-94,35,15,light),(-22,-112,26,14,light),(7,-91,23,13,light),(-26,-72,51,8,(.18,.24,.36))]:screenblock(x,y,w,h,c,25 if c==leaf else 25.2,label='Canopy')
    if blossom:
        for x,y,w,h,c in [(-18,-104,7,4,ROSE),(9,-97,6,4,PAPER),(-7,-77,6,4,ROSE)]:screenblock(x,y,w,h,c,25.4,label='Blossom')
    finish()
begin('MG_ENV_Rocks','nature')
for lo,hi,c in [((-11,-8,0),(8,8,17),STONE),((4,1,0),(12,9,9),shade(STONE,.74)),((-6,-5,17),(5,4,24),shade(STONE,1.1))]:block(lo,hi,c,label='Rock')
finish()
begin('MG_ENV_Wildflowers','nature')
for x,y,w,h,c in [(-12,-3,24,7,(.18,.29,.33)),(-7,-20,3,21,(.50,.81,.75)),(5,-28,3,28,(.50,.81,.75)),(-13,-13,12,4,(.29,.53,.47)),(2,-17,12,4,(.29,.53,.47)),(-12,-23,13,5,ROSE),(-8,-27,5,13,ROSE),(1,-31,13,5,(.75,.61,.96)),(5,-35,5,13,(.75,.61,.96)),(-7,-23,3,3,PAPER),(6,-31,3,3,PAPER)]:screenblock(x,y,w,h,c,4,label='Wildflower')
finish()
begin('MG_ENV_MarketStall','building')
for x,y,w,h,c in [(-35,-28,70,28,(.27,.18,.34)),(-35,-60,5,65,(.72,.65,.79)),(30,-60,5,65,(.72,.65,.79)),(-30,-29,60,5,(.72,.65,.79)),(-26,-38,13,9,(.98,.76,.47)),(-5,-40,10,11,ROSE),(13,-38,12,9,(.75,.61,.96)),(17,-42,4,4,PAPER)]:screenblock(x,y,w,h,c,20,label='Stall')
for stripe in range(8):
    c=ROSE if stripe%2 else PAPER;screenblock(-40+stripe*10,-68,10,13,c,35,label='Awning');screenblock(-40+stripe*10,-55,10,6 if stripe%2 else 9,c,35,label='AwningValance')
finish()
for active in [False,True]:
    begin('MG_ENV_CrystalPortal_'+('Active' if active else 'Inactive'),'interactable');c=(.92,.52,.90) if active else (.40,.31,.53);e=3.2 if active else 1
    for x,y,w,h in [(-26,-4,52,9),(-20,-50,7,48),(13,-50,7,48),(-23,-54,46,7)]:screenblock(x,y,w,h,(.45,.40,.60),10,label='PortalStone')
    geo('PortalCrystal',[(0,-5,49),(-9,0,31),(0,5,49),(9,0,31),(0,0,13)],[(0,1,4),(1,2,4),(2,3,4),(3,0,4),(0,3,2,1)],c,e);finish()
begin('MG_ENV_StarFountain','interactable')
def cylinder(label,r,depth,z,c,e=1):
    bpy.ops.mesh.primitive_cylinder_add(vertices=16,radius=r*S,depth=depth*S,location=(0,0,z*S));o=bpy.context.object
    for coll in list(o.users_collection):coll.objects.unlink(o)
    current.objects.link(o);o.name=current.name+'__'+label;o.data.name=o.name;o.data.materials.append(mat(c,e));parts.append(o)
cylinder('Base',31,9,0,(.72,.65,.79));cylinder('Water',27,2,5,(.32,.52,.77),1.4);block((-5,-5,5),(5,5,34),(.72,.65,.79),label='Column');cylinder('UpperBowl',18,4,34,(.72,.65,.79));cylinder('UpperWater',14,1,36,(.44,.62,.90),1.7)
screenblock(-2,-60,4,22,ROSE,4,2.2,'StarVertical');screenblock(-10,-52,20,4,ROSE,4,2.2,'StarHorizontal');screenblock(-5,-55,10,10,PAPER,4.2,2.7,'StarCenter');finish()
begin('MG_ENV_CrystalMemorial','interactable')
block((-17,-10,0),(17,10,5),shade(STONE,.8),label='Base');block((-10,-5,5),(10,5,12),STONE,label='Plinth')
geo('MemorialCrystal',[(-9,5,24),(0,5,42),(9,5,24),(0,5,11),(0,-5,24)],[(0,1,2),(0,2,3),(0,4,1),(1,4,2),(2,4,3),(3,4,0)],(.78,.58,.95),1.8);front(-2,6,20,4,12,GOLD,1.9);front(-6,6,24,12,4,GOLD,1.9);finish()

# Remaining exploration props use the same stepped silhouettes as the renderer.
begin('MG_ENV_ExplorationCamp','prop')
screenblock(-36,-3,72,8,(.27,.18,.34),25,label='CampBase')
geo('Tent',[(0,-18,57),(-34,-18,3),(34,-18,3),(0,18,57),(-34,18,3),(34,18,3)],[(0,1,2),(3,5,4),(0,3,4,1),(0,2,5,3),(1,4,5,2)],(.32,.33,.25));front(-10,18.1,3,20,25,DARK,label='TentEntrance');finish()
begin('MG_ENV_ExplorationRuins','prop')
for x,y,w,h,c in [(-54,-4,108,10,STONE),(-42,-78,17,78,STONE),(27,-59,16,59,STONE),(-46,-83,29,10,(.72,.65,.79)),(22,-64,25,10,(.72,.65,.79)),(-26,-49,18,9,STONE),(8,-34,21,8,STONE),(-17,-18,34,18,(.23,.28,.28))]:screenblock(x,y,w,h,c,18,label='Ruins')
screenblock(-2,-16,4,11,(.52,.67,.65),18.2,1.3,'Relic');finish()
begin('MG_ENV_ExplorationMeadow','nature')
screenblock(-34,-1,68,8,(.15,.22,.18),12,label='MeadowBase')
for stem in range(7):
    x=-30+stem*10;h=16+stem%3*7;screenblock(x,-h,3,h,(.28,.44,.29),3,label='Stem');screenblock(x-4,-h-5,11,6,(.56,.63,.39),3.2,label='Bloom')
finish()
for tier,name in enumerate(['Traveler','Iron','Ember','Steel']):
    begin('MG_ITEM_Wand_'+name,'equipment');wand(tier);finish()
for kind in ['StarMagic','EnemyHex','HealingPotion','ExperienceCrystal','Magnet']:
    begin('MG_ITEM_'+kind,'effect_mesh' if kind in ['StarMagic','EnemyHex'] else 'item')
    rects={
      'StarMagic':[(-8,-34,16,4,ROSE,2.2),(-2,-40,4,16,ROSE,2.2),(-4,-36,8,8,PAPER,2.7)],
      'EnemyHex':[(-7,-39,14,14,(.48,.19,.78),2),(-3,-43,6,22,(.83,.51,1),2.6),(-10,-35,20,6,(.72,.34,.94),2.1)],
      'HealingPotion':[(-4,-24,8,6,(.72,.65,.79),1),(-7,-18,14,13,(.86,.29,.33),1.8),(-1,-17,2,10,(.72,.65,.79),1),(-5,-13,10,2,(.72,.65,.79),1)],
      'ExperienceCrystal':[(-4,-25,8,20,(.97,.70,.26),2.6),(-8,-21,16,12,(.97,.70,.26),2.1),(-2,-23,4,8,(.76,.88,1),2.8)],
      'Magnet':[(-9,-25,5,19,(.65,.40,.95),2),(4,-25,5,19,(.65,.40,.95),2),(-9,-10,18,5,(.65,.40,.95),2),(-9,-27,5,5,(.72,.65,.79),1),(4,-27,5,5,(.72,.65,.79),1)]}[kind]
    for x,y,w,h,c,e in rects:screenblock(x,y,w,h,c,4+serial*.03,e,kind)
    finish()
begin('MG_MOB_StarKeeper','boss');character('EnemyHexer')
for ob in parts:
    for v in ob.data.vertices:v.co*=1.45
finish(True)

# Save a clean layout, keeping every individual asset in a named collection.
for i,entry in enumerate(entries):
    coll=bpy.data.collections[entry['id']];x=(i%7)*7;y=(i//7)*9
    for ob in coll.objects:ob.location.x+=x;ob.location.y+=y
    entry['display_offset']=[x,y,0]
    entry['triangles']=sum(sum(len(p.vertices)-2 for p in o.data.polygons) for o in coll.objects if o.type=='MESH')
    entry['source']='DarkAgeGeometry.cpp' if entry['category'] in ['player','npc','monster','building'] and 'Stall' not in entry['id'] else 'DarkAgeRenderer.cpp'
    entry['fidelity']='same block coordinates and base colors' if entry['source']=='DarkAgeGeometry.cpp' else 'screen-space silhouette reconstructed as closed 3D volumes'

scene=bpy.context.scene;scene.render.engine='CYCLES';scene.cycles.samples=24;scene.render.resolution_x=1700;scene.render.resolution_y=1250;scene.render.resolution_percentage=100
scene.render.image_settings.file_format='PNG';scene.world.color=(.18,.16,.24);scene.view_settings.view_transform='Standard'
bpy.ops.mesh.primitive_plane_add(size=200,location=(20,20,-.2));floor=bpy.context.object;floor.name='DISPLAY_Floor';floor.data.materials.append(mat((.21,.18,.28)))
def aim(ob,point):ob.rotation_euler=(Vector(point)-ob.location).to_track_quat('-Z','Y').to_euler()
bpy.ops.object.camera_add(location=(72,105,80));camera=bpy.context.object;camera.name='DISPLAY_Camera';camera.data.type='ORTHO';camera.data.ortho_scale=82;aim(camera,(20,27,0));scene.camera=camera
for loc,power,size in [((18,10,48),6000,35),((-10,28,30),4000,30),((38,35,35),5000,28)]:
    bpy.ops.object.light_add(type='AREA',location=loc);lamp=bpy.context.object;lamp.data.energy=power;lamp.data.shape='DISK';lamp.data.size=size;aim(lamp,(20,18,0))
scene.render.fps=30;scene.frame_start=1;scene.frame_end=61;scene.frame_set(1)
bpy.ops.object.select_all(action='DESELECT')
for screen in bpy.data.screens:
    for area in screen.areas:
        if area.type=='VIEW_3D':area.spaces.active.region_3d.view_perspective='CAMERA';area.spaces.active.overlay.show_overlays=False;area.spaces.active.shading.type='MATERIAL'
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'Gemdoka_CurrentStyle.blend'))
manifest={'schema':'gemdoka_blender_models_1.0','concept':'Current magical-girl game appearance preserved','units':'meters','source_units_per_meter':30,'source_forward':'+Y','source_up':'+Z','glb_up':'+Y','game_integration_changed':False,'assets':entries,'source_sha256':{n:hashlib.sha256((SRC/n).read_bytes()).hexdigest() for n in ['DarkAgeGeometry.cpp','DarkAgeRenderer.cpp','WandPose.cpp','MagicalTheme.h']}}
(OUT/'asset_manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf-8')
scene.render.filepath=str(OUT/'01_Asset_Overview.png');bpy.ops.render.render(write_still=True)
# Close-up reference for the approved starter costume and villagers.
for entry in entries:
    if entry['id']!='MG_Player_StarterOutfit':bpy.data.collections[entry['id']].hide_render=True
camera.location=(8,13,7);camera.data.ortho_scale=7;aim(camera,(7,0,1.3));scene.render.resolution_x=1200;scene.render.resolution_y=1000
scene.render.filepath=str(OUT/'02_Player_And_NPC.png');bpy.ops.render.render(write_still=True)
print('GEMDOKA_AUTHORING_COMPLETE',len(entries))
