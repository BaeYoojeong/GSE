import bpy,json,math,struct
from pathlib import Path
OUT=Path(r'C:\gamesogong\outputs\Gemdoka_Blender_Models')
manifest=json.loads((OUT/'asset_manifest.json').read_text(encoding='utf-8'))
report={'assets':len(manifest['assets']),'errors':[],'glb':[],'blender_source':{},'reimport':[]}
for a in manifest['assets']:
    try:
        raw=(OUT/a['file']).read_bytes();magic,version,total=struct.unpack_from('<III',raw);assert magic==0x46546c67 and version==2 and total==len(raw)
        length=struct.unpack_from('<I',raw,12)[0];doc=json.loads(raw[20:20+length]);names={n.get('name') for n in doc['nodes']}
        assert set(a['mesh_nodes'])<=names,'missing named mesh nodes'
        clips={c.get('name') for c in doc.get('animations',[])};assert set(a['clips'])<=clips,'missing clips'
        if a['clips']:assert len(doc.get('skins',[]))>0,'missing skin'
        report['glb'].append({'id':a['id'],'meshes':len(a['mesh_nodes']),'clips':sorted(clips),'bytes':len(raw)})
    except Exception as ex:report['errors'].append({'asset':a['id'],'error':str(ex)})
colls={c.name:c for c in bpy.data.collections}
for a in manifest['assets']:
    try:
        c=colls[a['id']];meshes=[o for o in c.objects if o.type=='MESH'];assert {o.name for o in meshes}==set(a['mesh_nodes'])
        for o in meshes:
            assert all(math.isfinite(v) for p in o.data.vertices for v in p.co)
            if a['clips']:
                assert any(m.type=='ARMATURE' for m in o.modifiers)
                assert all(abs(sum(g.weight for g in v.groups)-1)<1e-5 for v in o.data.vertices)
    except Exception as ex:report['errors'].append({'source':a['id'],'error':str(ex)})
report['blender_source']={'meshes':sum(o.type=='MESH' for o in bpy.data.objects),'rigs':sum(o.type=='ARMATURE' for o in bpy.data.objects),'actions':len(bpy.data.actions),'named_asset_collections':len(manifest['assets'])}
# Reimport representative player, enemy, building, reconstructed nature, and wand.
bpy.ops.wm.read_factory_settings(use_empty=True)
for name in ['MG_Player_StarterOutfit','MG_MOB_EnemyHexer','MG_ENV_House_00','MG_ENV_Tree_Blossom','MG_ITEM_Wand_Traveler']:
    try:
        bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
        bpy.ops.import_scene.gltf(filepath=str(OUT/'GLB'/(name+'.glb')),import_pack_images=False)
        meshes=[o for o in bpy.context.scene.objects if o.type=='MESH'];assert meshes
        report['reimport'].append({'id':name,'meshes':len(meshes),'rigs':sum(o.type=='ARMATURE' for o in bpy.context.scene.objects)})
    except Exception as ex:report['errors'].append({'reimport':name,'error':str(ex)})
report['passed']=not report['errors'];(OUT/'validation_report.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
print('VALIDATION_RESULT',json.dumps({k:report[k] for k in ['assets','passed','errors','blender_source']},ensure_ascii=False))
