"""Unreal editor Python: make the game's content easy to swap.

- Rebuilds M_AB_Master with texture support (BaseTexture, TextureScale, and a WorldAlignedTexture
  switch for meshes without UVs such as the generated cave).
- Creates material instances MI_Avatar, MI_Cave, MI_Rock, MI_Glowstone and puts them on the meshes.
- Creates Content/ApeBelow/Data/DA_GameContent (UABGameContent) filled with the current assets.

Run headless (editor closed):
  UnrealEditor-Cmd.exe ApeBelow.uproject -ExecutePythonScript="Tools/ArtGen/setup_content.py" -unattended -nosplash
Safe to re-run.
"""
import traceback

import unreal

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
MAT_DIR = '/Game/ApeBelow/Materials'
MASTER = MAT_DIR + '/M_AB_Master'
WAT = '/Engine/Functions/Engine_MaterialFunctions01/Texturing/WorldAlignedTexture.WorldAlignedTexture'
WHITE = '/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture'


def expr(mat, cls, x, y, **props):
    e = mel.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def build_master():
    mat = eal.load_asset(MASTER)
    if not mat:
        mat = tools.create_asset('M_AB_Master', MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(mat)
    white = eal.load_asset(WHITE)

    vc = expr(mat, unreal.MaterialExpressionVertexColor, -1100, -200)
    tint = expr(mat, unreal.MaterialExpressionVectorParameter, -1100, 0, parameter_name='Color', default_value=unreal.LinearColor(1, 1, 1, 1))
    tex_obj = expr(mat, unreal.MaterialExpressionTextureObjectParameter, -1500, 300, parameter_name='BaseTexture', texture=white)

    # UV path
    uv = expr(mat, unreal.MaterialExpressionTextureCoordinate, -1500, 550)
    scale = expr(mat, unreal.MaterialExpressionScalarParameter, -1500, 700, parameter_name='TextureScale', default_value=1.0)
    uv_mul = expr(mat, unreal.MaterialExpressionMultiply, -1250, 600)
    mel.connect_material_expressions(uv, '', uv_mul, 'A')
    mel.connect_material_expressions(scale, '', uv_mul, 'B')
    sample = expr(mat, unreal.MaterialExpressionTextureSample, -1000, 450)
    mel.connect_material_expressions(tex_obj, '', sample, 'Tex')
    mel.connect_material_expressions(uv_mul, '', sample, 'UVs')

    # World-aligned path (no UVs needed)
    wat = expr(mat, unreal.MaterialExpressionMaterialFunctionCall, -1000, 250)
    wat.set_editor_property('material_function', unreal.load_asset(WAT))
    size = expr(mat, unreal.MaterialExpressionScalarParameter, -1500, 150, parameter_name='WorldTextureSize', default_value=300.0)
    mel.connect_material_expressions(tex_obj, '', wat, 'TextureObject')
    mel.connect_material_expressions(size, '', wat, 'TextureSize')

    switch = expr(mat, unreal.MaterialExpressionStaticSwitchParameter, -700, 300, parameter_name='WorldAlignedTexture', default_value=False)
    mel.connect_material_expressions(wat, 'XYZ Texture', switch, 'True')
    mel.connect_material_expressions(sample, 'RGB', switch, 'False')

    mul1 = expr(mat, unreal.MaterialExpressionMultiply, -800, -100)
    mel.connect_material_expressions(vc, '', mul1, 'A')
    mel.connect_material_expressions(tint, '', mul1, 'B')
    mul2 = expr(mat, unreal.MaterialExpressionMultiply, -450, 0)
    mel.connect_material_expressions(mul1, '', mul2, 'A')
    mel.connect_material_expressions(switch, '', mul2, 'B')
    mel.connect_material_property(mul2, '', unreal.MaterialProperty.MP_BASE_COLOR)

    emis = expr(mat, unreal.MaterialExpressionVectorParameter, -450, 300, parameter_name='Emissive', default_value=unreal.LinearColor(0, 0, 0, 1))
    mel.connect_material_property(emis, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    rough = expr(mat, unreal.MaterialExpressionScalarParameter, -450, 450, parameter_name='Roughness', default_value=0.92)
    mel.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)

    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


def make_mi(name, parent, world_aligned):
    path = MAT_DIR + '/' + name
    mi = eal.load_asset(path)
    if not mi:
        mi = tools.create_asset(name, MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, parent)
    mel.set_material_instance_static_switch_parameter_value(mi, 'WorldAlignedTexture', world_aligned)
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi)
    return mi


def assign(mesh_path, mi):
    mesh = eal.load_asset(mesh_path)
    if not mesh:
        unreal.log_warning('missing ' + mesh_path)
        return
    for i in range(max(1, len(mesh.get_editor_property('static_materials')))):
        mesh.set_material(i, mi)
    eal.save_loaded_asset(mesh)


def main():
    master = build_master()
    mi_avatar = make_mi('MI_Avatar', master, False)
    mi_cave = make_mi('MI_Cave', master, True)
    mi_rock = make_mi('MI_Rock', master, True)
    mi_glow = make_mi('MI_Glowstone', master, False)
    for p in ('SM_GibbonTorso', 'SM_GibbonHead', 'SM_GibbonHand_L', 'SM_GibbonHand_R', 'SM_GibbonArm'):
        assign('/Game/ApeBelow/Characters/Gibbon/' + p, mi_avatar)
    assign('/Game/ApeBelow/Environment/SM_Cave', mi_cave)
    assign('/Game/ApeBelow/Environment/SM_Rock', mi_rock)
    assign('/Game/ApeBelow/Environment/SM_Stalagmite', mi_rock)
    assign('/Game/ApeBelow/Environment/SM_Glowstone', mi_glow)

    da_path = '/Game/ApeBelow/Data/DA_GameContent'
    if not eal.does_asset_exist(da_path):
        factory = unreal.DataAssetFactory()
        factory.set_editor_property('data_asset_class', unreal.ABGameContent)
        da = tools.create_asset('DA_GameContent', '/Game/ApeBelow/Data', unreal.ABGameContent, factory)
        eal.save_loaded_asset(da)
    unreal.log('SETUP_CONTENT_OK')


try:
    main()
except Exception:
    unreal.log_error('SETUP_CONTENT_FAILED\n' + traceback.format_exc())
