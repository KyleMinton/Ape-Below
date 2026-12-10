"""Unreal editor Python: import the generated cave art and sounds, create the master
material, and build /Game/ApeBelow/Levels/L_CaveHunt from cave_layout.json.

Run headless:
  UnrealEditor-Cmd.exe ApeBelow.uproject -ExecutePythonScript="Tools/ArtGen/build_cave_level.py" -unattended -nosplash
Source art defaults to C:/dev/Ape Below/ArtSource (override with env AB_ARTSOURCE).
Safe to re-run: assets are re-imported in place and the level is rebuilt.
"""
import json
import os
import traceback

import unreal

ART = os.environ.get('AB_ARTSOURCE', r'C:/dev/Ape Below/ArtSource')
LEVEL = '/Game/ApeBelow/Levels/L_CaveHunt'
ENV_DIR = '/Game/ApeBelow/Environment'
GIBBON_DIR = '/Game/ApeBelow/Characters/Gibbon'
AUDIO_DIR = '/Game/ApeBelow/Audio'
MAT_DIR = '/Game/ApeBelow/Materials'
MASTER = MAT_DIR + '/M_AB_Master'

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
log = unreal.log


def import_fbx(path, dest, name, collision):
    opts = unreal.FbxImportUI()
    opts.import_mesh = True
    opts.import_as_skeletal = False
    opts.import_materials = False
    opts.import_textures = False
    opts.import_animations = False
    opts.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    sm = opts.static_mesh_import_data
    sm.combine_meshes = True
    sm.auto_generate_collision = collision
    sm.generate_lightmap_u_vs = False
    sm.vertex_color_import_option = unreal.VertexColorImportOption.REPLACE
    sm.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
    task = unreal.AssetImportTask()
    task.filename = path
    task.destination_path = dest
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = False
    task.options = opts
    asset_tools.import_asset_tasks([task])
    mesh = eal.load_asset(dest + '/' + name)
    if not mesh:
        raise RuntimeError('import failed: ' + path)
    return mesh


def import_wav(path, name, looping):
    task = unreal.AssetImportTask()
    task.filename = path
    task.destination_path = AUDIO_DIR
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    asset_tools.import_asset_tasks([task])
    wav = eal.load_asset(AUDIO_DIR + '/' + name)
    if wav:
        wav.set_editor_property('looping', looping)
        eal.save_loaded_asset(wav)
    return wav


def make_master_material():
    if eal.does_asset_exist(MASTER):
        return eal.load_asset(MASTER)
    mel = unreal.MaterialEditingLibrary
    mat = asset_tools.create_asset('M_AB_Master', MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    vc = mel.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -600, 0)
    tint = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -600, 200)
    tint.set_editor_property('parameter_name', 'Color')
    tint.set_editor_property('default_value', unreal.LinearColor(1, 1, 1, 1))
    mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -300, 50)
    mel.connect_material_expressions(vc, '', mul, 'A')
    mel.connect_material_expressions(tint, '', mul, 'B')
    mel.connect_material_property(mul, '', unreal.MaterialProperty.MP_BASE_COLOR)
    emis = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -600, 400)
    emis.set_editor_property('parameter_name', 'Emissive')
    emis.set_editor_property('default_value', unreal.LinearColor(0, 0, 0, 1))
    mel.connect_material_property(emis, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    rough = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -300, 300)
    rough.set_editor_property('r', 0.92)
    mel.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


def set_material(mesh, mat):
    mats = mesh.get_editor_property('static_materials')
    for i in range(max(1, len(mats))):
        mesh.set_material(i, mat)


def spawn(cls, loc, rot=(0, 0, 0), label=None):
    actor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(*rot))
    if label:
        actor.set_actor_label(label)
    return actor


def main():
    with open(os.path.join(ART, 'Cave', 'cave_layout.json')) as f:
        layout = json.load(f)

    master = make_master_material()

    # --- meshes
    meshes = {}
    for name, coll in (('SM_Cave', False), ('SM_Rock', True), ('SM_Stalagmite', True), ('SM_Glowstone', False)):
        m = import_fbx(os.path.join(ART, 'Cave', name + '.fbx'), ENV_DIR, name, coll)
        set_material(m, master)
        meshes[name] = m
    cave_body = meshes['SM_Cave'].get_editor_property('body_setup')
    cave_body.set_editor_property('collision_trace_flag', unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    for name in ('SM_GibbonTorso', 'SM_GibbonHead', 'SM_GibbonHand_L', 'SM_GibbonHand_R', 'SM_GibbonArm'):
        m = import_fbx(os.path.join(ART, 'GibbonAvatar', 'split', name + '.fbx'), GIBBON_DIR, name, False)
        set_material(m, master)
        meshes[name] = m
    for m in meshes.values():
        eal.save_loaded_asset(m)
        b = m.get_bounding_box()
        log('MESH %s min %s max %s' % (m.get_name(), b.min, b.max))

    # --- sounds
    for name, loop in (('S_CaveAmbience', True), ('S_Slap', False), ('S_OrePickup', False), ('S_HollowBreath', True),
                       ('S_HollowStep', False), ('S_HollowHowl', False), ('S_Jumpscare', False), ('S_Heartbeat', True), ('S_Win', False)):
        import_wav(os.path.join(ART, 'Audio', name + '.wav'), name, loop)

    # --- level
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if eal.does_asset_exist(LEVEL):
        les.load_level('/Game/ApeBelow/Levels/Test_Map')
        eal.delete_asset(LEVEL)
    les.new_level(LEVEL, False)

    cave = spawn(unreal.StaticMeshActor, (0, 0, 0), label='Cave')
    cave.static_mesh_component.set_static_mesh(meshes['SM_Cave'])
    cave.static_mesh_component.set_cast_shadow(False)

    ps = layout['player_start']
    ex = layout['exit']
    yaw_to_exit = unreal.MathLibrary.find_look_at_rotation(unreal.Vector(*ps), unreal.Vector(ex[0], ex[1], ps[2])).yaw
    spawn(unreal.PlayerStart, ps, (0, yaw_to_exit, 0), 'PlayerStart')

    lift_cls = unreal.load_class(None, '/Script/ApeBelow.ABExitLift')
    ore_cls = unreal.load_class(None, '/Script/ApeBelow.ABOrePickup')
    hollow_cls = unreal.load_class(None, '/Script/ApeBelow.ABHollowApe')
    mode_cls = unreal.load_class(None, '/Script/ApeBelow.ABHuntGameMode')

    spawn(lift_cls, ex, label='ExitLift')
    colors = [(0.2, 0.85, 1.0), (0.4, 1.0, 0.5), (0.9, 0.5, 1.0), (1.0, 0.75, 0.2), (0.3, 0.6, 1.0)]
    for i, loc in enumerate(layout['ore']):
        ore = spawn(ore_cls, loc, (0, i * 67.0, 0), 'Glowstone_%d' % (i + 1))
        ore.get_component_by_class(unreal.StaticMeshComponent).set_static_mesh(meshes['SM_Glowstone'])
        ore.set_editor_property('glow_color', unreal.LinearColor(*colors[i % len(colors)], 1))

    hollow = spawn(hollow_cls, layout['monster'], (0, 180, 0), 'TheHollow')
    hollow.set_editor_property('wake_delay', 40.0)

    for i, p in enumerate(layout['props']):
        a = spawn(unreal.StaticMeshActor, p['loc'], (0, p['yaw'], 0), '%s_%02d' % (p['kind'], i))
        a.static_mesh_component.set_static_mesh(meshes['SM_Rock' if p['kind'] == 'rock' else 'SM_Stalagmite'])
        a.set_actor_scale3d(unreal.Vector(p['scale'], p['scale'], p['scale']))
        a.static_mesh_component.set_cast_shadow(False)

    for x, y, z, name in layout['fill_lights']:
        light = spawn(unreal.PointLight, (x, y, z), label='Fill_' + name)
        c = light.point_light_component
        c.set_mobility(unreal.ComponentMobility.MOVABLE)
        c.set_editor_property('intensity_units', unreal.LightUnits.UNITLESS)
        c.set_intensity(1500.0 if name == 'hub' else 800.0)
        c.set_attenuation_radius(2200.0 if name != 'lair' else 2600.0)
        c.set_cast_shadows(False)
        c.set_light_color(unreal.LinearColor(0.55, 0.65, 1.0, 1) if name != 'lair' else unreal.LinearColor(0.7, 0.3, 0.25, 1))

    fog = spawn(unreal.ExponentialHeightFog, (0, 0, 0), label='CaveFog')
    fc = fog.component
    fc.set_editor_property('fog_density', 0.06)
    fc.set_editor_property('fog_height_falloff', 0.02)
    fc.set_editor_property('fog_inscattering_luminance', unreal.LinearColor(0.004, 0.005, 0.008, 1))
    fc.set_editor_property('fog_max_opacity', 0.92)
    fc.set_editor_property('start_distance', 300.0)

    nb = layout['nav_bounds']
    nav = spawn(unreal.NavMeshBoundsVolume, nb['center'], label='NavBounds')
    nav.set_actor_scale3d(unreal.Vector(nb['extent'][0] / 100.0, nb['extent'][1] / 100.0, nb['extent'][2] / 100.0))

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    ws = world.get_world_settings()
    ws.set_editor_property('default_game_mode', mode_cls)

    les.save_current_level()
    log('L_CaveHunt built: %d glowstones, %d props' % (len(layout['ore']), len(layout['props'])))


try:
    main()
    log('BUILD_CAVE_OK')
except Exception:
    unreal.log_error('BUILD_CAVE_FAILED\n' + traceback.format_exc())
