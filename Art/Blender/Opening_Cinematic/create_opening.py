"""Create the game's original opening from its own Blender/GLB assets.

blender --background --factory-startup --python create_opening.py -- --preview C:/new/preview.png
blender --background --factory-startup --python create_opening.py -- --render --work C:/new/render-work
"""
import argparse
import json
import math
import random
import sys
from pathlib import Path

import bpy
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[3]
ASSETS = ROOT / 'BaseProject_SE/SimpleGame/Assets'
OUTPUT = ASSETS / 'Cinematics'
FPS, FRAMES = 24, 528


def material(name, color, glow=0):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*color, 1)
    mat.use_nodes = True
    shader = mat.node_tree.nodes.get('Principled BSDF')
    shader.inputs['Base Color'].default_value = (*color, 1)
    shader.inputs['Roughness'].default_value = .82
    shader.inputs['Emission Color'].default_value = (*color, 1)
    shader.inputs['Emission Strength'].default_value = glow
    return mat


def box(name, where, size, mat):
    bpy.ops.mesh.primitive_cube_add(size=1, location=where)
    obj = bpy.context.object
    obj.name = name
    obj.scale = size
    obj.data.materials.append(mat)
    return obj


def asset(role, where, angle=0, scale=1, motion='Idle'):
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=str(ASSETS / 'Gemdoka/GLB' / (role + '.glb')))
    imported = set(bpy.data.objects) - before
    pivot = bpy.data.objects.new(role + '_cinematic', None)
    bpy.context.collection.objects.link(pivot)
    for obj in imported:
        if obj.parent not in imported:
            obj.parent = pivot
        animation = obj.animation_data
        if animation and animation.nla_tracks:
            animation.action = None
            for track in animation.nla_tracks:
                track.mute = motion.lower() not in track.name.lower()
                if not track.mute:
                    for strip in track.strips:
                        strip.repeat = 100
                        strip.frame_end = FRAMES + 1
        if obj.type == 'MESH' and 'window' in obj.name.lower() and 'frame' not in obj.name.lower():
            obj.data.materials.clear()
            obj.data.materials.append(WINDOW)
    pivot.location = where
    pivot.rotation_euler.z = angle
    pivot.scale = (scale,) * 3
    return pivot


def light(name, where, color, power, size):
    data = bpy.data.lights.new(name, 'AREA')
    data.energy, data.color, data.shape, data.size = power, color, 'DISK', size
    if hasattr(data, 'use_shadow_jitter'):
        data.use_shadow_jitter = False
    obj = bpy.data.objects.new(name, data)
    bpy.context.collection.objects.link(obj)
    obj.location = where
    obj.rotation_euler = (Vector((0, 2, 0)) - obj.location).to_track_quat('-Z', 'Y').to_euler()
    return obj


def key(obj, frame, where, target):
    obj.location = where
    obj.rotation_euler = (Vector(target) - obj.location).to_track_quat('-Z', 'Y').to_euler()
    obj.keyframe_insert(data_path='location', frame=frame)
    obj.keyframe_insert(data_path='rotation_euler', frame=frame)


def build():
    global WINDOW
    bpy.ops.object.select_all(action='SELECT')
    bpy.ops.object.delete(use_global=False)
    random.seed(20261207)
    scene = bpy.context.scene
    scene.render.engine = 'BLENDER_EEVEE'
    scene.render.resolution_x, scene.render.resolution_y = 960, 540
    scene.render.resolution_percentage = 100
    scene.render.fps = FPS
    scene.frame_start, scene.frame_end = 1, FRAMES
    scene.render.film_transparent = False
    if hasattr(scene, 'eevee') and hasattr(scene.eevee, 'taa_render_samples'):
        scene.eevee.taa_render_samples = 32
    scene.view_settings.view_transform = 'AgX'
    scene.world.use_nodes = True
    scene.world.node_tree.nodes['Background'].inputs['Color'].default_value = (.035, .025, .09, 1)
    scene.world.node_tree.nodes['Background'].inputs['Strength'].default_value = .35
    WINDOW = material('Warm windows', (1, .52, .18), 3)
    ground = material('Midnight meadow', (.055, .12, .17))
    stone = material('Lavender path', (.28, .25, .42))
    mint = material('Portal mint', (.2, .85, .75), 5)
    pink = material('Constellation pink', (1, .32, .65), 4)
    gold = material('Starlight gold', (1, .72, .25), 5)
    deep = material('Portal depth', (.075, .03, .22), .4)
    box('Meadow', (0, 3, -.14), (70, 70, .25), ground)
    for y in range(-10, 14):
        for x in [-.65, .65]:
            box('Path stones', (x + random.uniform(-.09, .09), y, .01), (1.15, .86, .06), stone)
    for role, where, angle in [
        ('MG_ENV_Sanctuary_00', (0, 9, 0), 0),
        ('MG_ENV_Residence_00', (-5, 3, 0), .12),
        ('MG_ENV_Residence_01', (5, 4, 0), -.2),
        ('MG_ENV_Residence_02', (-7, 10, 0), .12),
        ('MG_ENV_Residence_03', (7, 11, 0), -.15),
        ('MG_ENV_Tree_Blossom', (-8, -1, 0), 0),
        ('MG_ENV_Tree_Teal', (8, -1, 0), 0),
        ('MG_ENV_Tree_Blossom', (-10, 7, 0), .7),
        ('MG_ENV_Tree_Teal', (11, 6, 0), .2),
    ]:
        asset(role, where, angle)
    hero = asset('MG_Player_Base', (0, -.8, 0), 0)
    for obj in hero.children_recursive:
        if 'Hair_' in obj.name:
            obj.hide_render = True
    for part in ['Head', 'Chest', 'Legs', 'Hands', 'Feet']:
        costume = asset('MG_Madoka_' + part, (0, 0, 0))
        costume.parent = hero
    for frame, angle in [(1, 0), (144, 0), (145, math.pi), (288, math.pi), (289, 0), (FRAMES, 0)]:
        hero.rotation_euler.z = angle
        hero.keyframe_insert(data_path='rotation_euler', frame=frame)
    merchant = asset('MG_NPC_Merchant', (2.1, -.15, 0), math.pi - .6)
    hunter = asset('MG_NPC_Hunter', (-2, .4, 0), math.pi + .7)
    asset('MG_NPC_Giver', (-2.8, 2, 0), 1)
    asset('MG_NPC_Settler', (3.5, 2, 0), -.4)
    # The exchange token travels from the hunter to the merchant during the second shot.
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=1, radius=.11, location=(-2, .4, 1))
    token = bpy.context.object
    token.name = 'Shared star supply'
    token.data.materials.append(gold)
    for frame, position in [(1, (-2, .4, 1)), (145, (-2, .4, 1)), (230, (2.1, -.15, 1.25)), (288, (2.1, -.15, 1))]:
        token.location = position
        token.keyframe_insert(data_path='location', frame=frame)
    # Portal and twelve lights tie the village to the explorable world.
    for radius, mat in [(2.05, mint), (2.24, pink)]:
        bpy.ops.mesh.primitive_torus_add(major_segments=48, minor_segments=6, location=(0, 3.2, 2.35),
                                       rotation=(math.pi / 2, 0, 0), major_radius=radius, minor_radius=.045)
        ring = bpy.context.object
        ring.data.materials.append(mat)
        for frame, scale in [(1, .001), (288, .001), (342, 1), (FRAMES, 1.035)]:
            ring.scale = (scale,) * 3
            ring.keyframe_insert(data_path='scale', frame=frame)
    bpy.ops.mesh.primitive_circle_add(vertices=48, radius=1.99, fill_type='NGON',
                                     location=(0, 3.22, 2.35), rotation=(math.pi / 2, 0, 0))
    veil = bpy.context.object
    veil.data.materials.append(deep)
    for frame, scale in [(1, .001), (288, .001), (342, 1), (FRAMES, 1)]:
        veil.scale = (scale,) * 3
        veil.keyframe_insert(data_path='scale', frame=frame)
    for i in range(12):
        phase = i * math.tau / 12
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=1, radius=.11,
            location=(2.28 * math.cos(phase), 3.1, 2.35 + 2.28 * math.sin(phase)))
        star = bpy.context.object
        star.data.materials.append(gold)
        for frame, scale in [(1, .001), (300 + i * 3, .001), (324 + i * 3, 1), (FRAMES, 1)]:
            star.scale = (scale,) * 3
            star.keyframe_insert(data_path='scale', frame=frame)
    for i in range(64):
        x, y, z = random.uniform(-12, 12), random.uniform(-3, 13), random.uniform(.4, 7)
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=1, radius=random.uniform(.018, .055), location=(x, y, z))
        mote = bpy.context.object
        mote.data.materials.append(gold if i % 3 == 0 else mint if i % 3 == 1 else pink)
        mote.keyframe_insert(data_path='location', frame=1)
        mote.location.z += random.uniform(1, 2.5)
        mote.location.x += random.uniform(-1.5, 1.5)
        mote.keyframe_insert(data_path='location', frame=FRAMES)
    bpy.ops.mesh.primitive_uv_sphere_add(segments=32, ring_count=16, radius=1.6, location=(-6, 16, 10))
    bpy.context.object.data.materials.append(material('Moon pearl', (.55, .46, 1), 2))
    light('Moon key', (-5, -5, 12), (.53, .65, 1), 1900, 11)
    light('Warm village', (5, -2, 7), (1, .62, .49), 1300, 8)
    light('Mint portal rim', (0, 4, 6), (.35, 1, .85), 1200, 5)
    bpy.ops.object.camera_add()
    camera = bpy.context.object
    scene.camera = camera
    camera.data.lens = 44
    for frame, location, target in [
        (1, (16, -21, 13), (0, 3, 2.2)), (144, (11, -17, 10), (0, 3, 2)),
        (145, (6.2, -9.5, 4.3), (0, .3, 1.15)), (288, (4.2, -8.8, 3.5), (0, .3, 1.2)),
        (289, (-4.4, -7.5, 3.2), (0, 1.2, 1.8)), (432, (-2.8, -6.7, 3), (0, 1.7, 2.0)),
        (433, (7.8, -13, 7.5), (0, 3, 2)), (528, (12, -18, 11.5), (0, 4, 2.4))]:
        key(camera, frame, location, target)
    # Compositor glow is intentionally restrained so the low-poly silhouettes stay legible.
    try:
        group = bpy.data.node_groups.new('Opening starlight bloom', 'CompositorNodeTree')
        group.interface.new_socket(name='Image', in_out='OUTPUT', socket_type='NodeSocketColor')
        render = group.nodes.new('CompositorNodeRLayers')
        glow = group.nodes.new('CompositorNodeGlare')
        if hasattr(glow, 'glare_type'):
            glow.glare_type = 'FOG_GLOW'
        else:
            glow.inputs['Type'].default_value = 'Fog Glow'
            glow.inputs['Quality'].default_value = 'Medium'
        if hasattr(glow, 'threshold'):
            glow.threshold = 1.8
            glow.mix = -.85
        if 'Threshold' in glow.inputs:
            glow.inputs['Threshold'].default_value = 1.8
        if 'Strength' in glow.inputs:
            glow.inputs['Strength'].default_value = .2
        out = group.nodes.new('NodeGroupOutput')
        group.links.new(render.outputs['Image'], glow.inputs['Image'])
        group.links.new(glow.outputs['Image'], out.inputs['Image'])
        scene.compositing_node_group = group
    except (AttributeError, TypeError, RuntimeError) as failure:
        print('Opening compositor fallback:', failure)
    return scene


def encode_settings(scene, path):
    if hasattr(scene.render.image_settings, 'media_type'):
        scene.render.image_settings.media_type = 'VIDEO'
    scene.render.image_settings.file_format = 'FFMPEG'
    scene.render.ffmpeg.format = 'MPEG4'
    scene.render.ffmpeg.codec = 'H264'
    scene.render.ffmpeg.constant_rate_factor = 'HIGH'
    scene.render.ffmpeg.ffmpeg_preset = 'GOOD'
    scene.render.filepath = str(path)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--preview', type=Path)
    parser.add_argument('--preview-frame', type=int, default=350)
    parser.add_argument('--render', action='store_true')
    parser.add_argument('--work', type=Path)
    args = parser.parse_args(sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else [])
    scene = build()
    OUTPUT.mkdir(parents=True, exist_ok=True)
    scene.frame_set(args.preview_frame)
    if args.preview:
        scene.render.image_settings.file_format = 'PNG'
        scene.render.filepath = str(args.preview)
        bpy.ops.render.render(write_still=True)
    if not args.render:
        return
    assert args.work and args.work.is_absolute()
    args.work.mkdir(parents=True, exist_ok=True)
    scene.frame_set(90)
    scene.render.image_settings.file_format = 'PNG'
    scene.render.filepath = str(OUTPUT / 'OpeningPoster.png')
    bpy.ops.render.render(write_still=True)
    bpy.ops.wm.save_as_mainfile(filepath=str(Path(__file__).with_name('Opening.blend')), compress=True)
    encode_settings(scene, args.work / 'opening-silent.mp4')
    scene.render.use_sequencer = False
    bpy.ops.render.render(animation=True)
    silent_movies = list(args.work.glob('opening-silent*.mp4'))
    assert len(silent_movies) == 1, silent_movies
    # A separate edit scene muxes the existing original title score into the deliverable movie.
    edit = bpy.data.scenes.new('Opening final edit')
    bpy.context.window.scene = edit
    edit.render.resolution_x, edit.render.resolution_y = 960, 540
    edit.render.resolution_percentage = 100
    edit.render.fps = FPS
    edit.frame_start, edit.frame_end = 1, FRAMES
    sequence = edit.sequence_editor_create()
    movie = sequence.strips.new_movie('Opening pictures', str(silent_movies[0]), channel=1, frame_start=1)
    score = sequence.strips.new_sound('Original title score', str(ASSETS / 'Audio/Music/title.wav'), channel=2, frame_start=1)
    score.volume = .55
    score.keyframe_insert(data_path='volume', frame=FRAMES - 18)
    score.volume = 0
    score.keyframe_insert(data_path='volume', frame=FRAMES)
    edit.render.use_sequencer = True
    encode_settings(edit, OUTPUT / 'Opening.mp4')
    edit.render.ffmpeg.audio_codec = 'AAC'
    edit.render.ffmpeg.audio_bitrate = 160
    bpy.ops.render.render(animation=True)
    if not (OUTPUT / 'Opening.mp4').exists():
        movies = list(OUTPUT.glob('Opening*.mp4'))
        assert len(movies) == 1, movies
        movies[0].replace(OUTPUT / 'Opening.mp4')
    (OUTPUT / 'Opening.ko.srt').write_text(
        '1\n00:00:00,800 --> 00:00:05,500\n별빛이 잠든 밤, 작은 마을에 새로운 바람이 불었다.\n\n'
        '2\n00:00:06,500 --> 00:00:11,500\n누군가는 나누고, 누군가는 빼앗는다.\n\n'
        '3\n00:00:12,500 --> 00:00:17,500\n작은 선택이 세계의 내일을 바꾼다.\n\n'
        '4\n00:00:18,500 --> 00:00:21,700\n당신의 마법으로, 새로운 이야기를 시작하세요.\n', encoding='utf-8')
    (OUTPUT / 'Opening.json').write_text(json.dumps({'duration_seconds':22, 'fps':FPS, 'frames':FRAMES,
        'width':960, 'height':540, 'audio':'original game title score', 'source':'Art/Blender/Opening_Cinematic/create_opening.py'}, indent=2), encoding='utf-8')
    print('OPENING_RENDER_COMPLETE', OUTPUT)


if __name__ == '__main__':
    main()
