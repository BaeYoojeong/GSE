import bpy,json,shutil
from pathlib import Path
OUT=Path(r'C:\gamesogong\outputs\Gemdoka_Blender_Models')
DEST=Path(r'C:\gamesogong\GSE\BaseProject_SE\SimpleGame\Assets\Gemdoka')
(DEST/'GLB').mkdir(parents=True,exist_ok=True)
manifest=json.loads((OUT/'asset_manifest.json').read_text(encoding='utf-8'))
for a in manifest['assets']:shutil.copy2(OUT/a['file'],DEST/a['file'])
collection=bpy.data.collections.new('MG_Player_Modular');bpy.context.scene.collection.children.link(collection)
base=bpy.data.collections['MG_Player_Base'];original=next(o for o in base.objects if o.type=='ARMATURE')
rig=original.copy();rig.data=original.data.copy();rig.name='MG_Player_Modular__Rig';rig.location=(0,0,0);collection.objects.link(rig)
selected=[]
def copy_parts(asset,prefix,predicate):
    for old in bpy.data.collections[asset].objects:
        if old.type!='MESH' or not predicate(old):continue
        ob=old.copy();ob.data=old.data.copy();ob.name='MG_Player_Modular__'+prefix+old.name.split('__',1)[1];ob.data.name=ob.name;ob.location=(0,0,0);collection.objects.link(ob)
        for m in ob.modifiers:
            if m.type=='ARMATURE':m.object=rig
        if not any(m.type=='ARMATURE' for m in ob.modifiers):
            g=ob.vertex_groups.new(name='arm.L');g.add(list(range(len(ob.data.vertices))),1,'REPLACE');m=ob.modifiers.new('Skin','ARMATURE');m.object=rig
        selected.append(ob)
copy_parts('MG_Player_Base','Base_',lambda o:not o['part_id'].startswith('Wand'))
for tier,asset in [(1,'RoseOutfit'),(2,'TiaraOutfit'),(3,'StarterOutfit')]:
    copy_parts('MG_Player_'+asset,f'Tier{tier}_',lambda o:o['part_id'].split('_')[0] in ['Head','Chest','Legs','Hands','Feet'])
for i,name in enumerate(['Traveler','Iron','Ember','Steel']):copy_parts('MG_ITEM_Wand_'+name,f'Weapon{i}_',lambda o:True)
addon=Path(r'C:\gamesogong\outputs\Madoka_Outfit\Madoka_Outfit.blend')
if addon.is_file():
    with bpy.data.libraries.load(str(addon),link=False) as (available,loaded):
        loaded.collections=['MG_Madoka_Parts']
    bpy.context.scene.collection.children.link(loaded.collections[0])
    copy_parts('MG_Madoka_Parts','Madoka_',lambda o:True)
bpy.ops.object.select_all(action='DESELECT')
for o in [rig]+selected:o.select_set(True)
bpy.context.view_layer.objects.active=rig
bpy.ops.export_scene.gltf(filepath=str(DEST/'GLB/MG_Player_Modular.glb'),use_selection=True,export_format='GLB',export_animations=True,export_animation_mode='NLA_TRACKS',export_force_sampling=True,export_frame_range=False,export_extras=True)
catalog={'schema':'village_assets_1.0','units':'meters','source_forward':'+Y','source_up':'+Z','npc_presets':[],'animals':[],'environment':[],'npc_library_file':'GLB/MG_Player_Modular.glb','npc_parts':[],'clips':{n:{'duration_seconds':d} for n,d in [('Idle',2),('Walk',1),('Run',.8),('Jump',1.2),('TurnLeft',1),('TurnRight',1)]}}
for a in manifest['assets']:
    group='npc_presets' if a['category'] in ['player','npc'] else 'animals' if a['category'] in ['monster','boss'] else 'environment'
    catalog[group].append({'id':a['id'],'file':a['file']})
catalog['npc_presets'].append({'id':'MG_Player_Modular','file':'GLB/MG_Player_Modular.glb'})
if addon.is_file():
    outfit=json.loads((addon.parent/'outfit_manifest.json').read_text(encoding='utf-8'))
    catalog['equipment_parts']=[dict(item,file='GLB/'+item['file']) for item in outfit['items']]
    for item in outfit['items']:
        shutil.copy2(addon.parent/item['file'],DEST/'GLB'/item['file'])
        catalog['npc_presets'].append({'id':Path(item['file']).stem,'file':'GLB/'+item['file']})
for slot,token in [('Face','Base_Face'),('Hair','Base_Hair'),('Torso','Base_Body_body'),('Outfit','Tier3_Chest_body')]:
    name=next(o.name for o in selected if token in o.name);catalog['npc_parts'].append({'slot':slot,'index':0,'mesh':name})
(DEST/'asset_manifest.json').write_text(json.dumps(catalog,ensure_ascii=False,indent=2),encoding='utf-8')
bindings={'player':'MG_Player_Modular','citizen':['MG_NPC_Cautious','MG_NPC_Hunter','MG_NPC_Merchant','MG_NPC_Raider'],'residence':[f'MG_ENV_Residence_{i:02}' for i in range(4)],'house':[f'MG_ENV_House_{i:02}' for i in range(4)],'chapel':[f'MG_ENV_Sanctuary_{i:02}' for i in range(4)],'tree':['MG_ENV_Tree_Teal','MG_ENV_Tree_Blossom'],'rubble':'MG_ENV_Rocks','herb':'MG_ENV_Wildflowers','enemy':'MG_MOB_CrystalSlime'}
contract={'schema':'ashen_asset_contract_1','bindings':bindings,'units_per_meter':30,'pose_fps':12,'root_bone':'root'}
(DEST/'RUNTIME_CONTRACT.md').write_text('# Gemdoka Blender runtime\n\n```ashen-assets\n'+json.dumps(contract,ensure_ascii=False,indent=2)+'\n```\n',encoding='utf-8')
print('RUNTIME_PACK_READY',len(manifest['assets'])+1,len(selected))
