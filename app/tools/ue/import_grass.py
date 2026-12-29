r"""Rasenhalme: T_GrassHeight und Material M_BFGrass (Geometrie: BFGrass.cpp).

  UnrealEditor-Cmd.exe "<uproject>" -run=pythonscript -script="<abs>/import_grass.py" -AllowCommandletRendering -unattended -nopause -nosplash

Farbe wie M_BFField (Rasentextur, Maehstreifen und Torraeume aus field_hlsl.py),
dazu dunkler Halmfuss, helle Spitze und Zufall je Halm. T_GrassHeight und der
Kameraabstand verkuerzen die Halme im Vertexshader.
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import field_hlsl  # noqa: E402

SRC = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "art", "out", "g3"))
TEX = "/Game/Arena/Textures"
MAT = "/Game/Arena/Materials"
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def main():
    task = unreal.AssetImportTask()
    task.filename = os.path.join(SRC, "T_GrassHeight.png")
    task.destination_path = TEX
    task.destination_name = "T_GrassHeight"
    task.automated = task.save = task.replace_existing = True
    tools.import_asset_tasks([task])
    height = unreal.load_asset(f"{TEX}/T_GrassHeight")
    if height is None:
        raise RuntimeError("Rasen: T_GrassHeight fehlt")
    height.set_editor_property("srgb", False)
    height.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_GRAYSCALE)
    height.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
    height.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    # Der Vertexshader liest Stufe 0 direkt; Streaming wuerde sie verzoegern.
    height.set_editor_property("never_stream", True)
    unreal.EditorAssetLibrary.save_loaded_asset(height)

    path = f"{MAT}/M_BFGrass"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    mat = tools.create_asset("M_BFGrass", MAT, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("tangent_space_normal", False)
    mat.set_editor_property("used_with_instanced_static_meshes", True)

    def expr(cls, x, y, **values):
        e = mel.create_material_expression(mat, cls, x, y)
        for key, value in values.items():
            e.set_editor_property(key, value)
        return e

    def link(a, pin, b, target):
        if not mel.connect_material_expressions(a, pin, b, target):
            raise RuntimeError(f"Rasen: Verbindung {pin} -> {target}")

    def custom(code, inputs, kind, x, y):
        return field_hlsl.custom(unreal, mat, code, inputs, kind, x, y)

    out = unreal.CustomMaterialOutputType
    sampler = unreal.MaterialSamplerType
    world = expr(unreal.MaterialExpressionWorldPosition, -1600, 0)
    camera = expr(unreal.MaterialExpressionCameraPositionWS, -1600, 500)
    blade = expr(unreal.MaterialExpressionTextureCoordinate, -1600, 200)
    field_uv = custom("return (P.xy + float2(5376.0, 4352.0)) / float2(10752.0, 8704.0);", {"P": (world, "")}, out.CMOT_FLOAT2, -1300, 0)
    grass_uv = custom("return P.xy / 350.0;", {"P": (world, "")}, out.CMOT_FLOAT2, -1300, -250)

    def sample(name, uv, kind, y, **values):
        node = expr(unreal.MaterialExpressionTextureSample, -1000, y, texture=unreal.load_asset(f"{TEX}/{name}"), sampler_type=kind, **values)
        link(uv, "", node, "UVs")
        return node

    grass = sample("T_Grass_Color", grass_uv, sampler.SAMPLERTYPE_COLOR, -400)
    zones = custom(field_hlsl.ZONES, {"P": (world, "")}, out.CMOT_FLOAT4, -1000, -150)
    stripe = custom(field_hlsl.STRIPES, {"P": (world, "")}, out.CMOT_FLOAT1, -1000, 100)

    color = custom(
        "float3 g = Grass * float3(1.06, 1.08, 0.98) * (1.0 + 0.17 * Stripe);\n"
        "g *= lerp(float3(0.82, 0.88, 0.80), float3(1.22, 1.14, 0.95), Blade.x);\n"
        "float3 c = lerp(g, Zone.rgb * lerp(0.85, 1.12, Blade.x), Zone.a);\n"
        "return c * lerp(0.42, 1.35, saturate(Blade.y));",
        {"Grass": (grass, "RGB"), "Zone": (zones, ""), "Stripe": (stripe, ""), "Blade": (blade, "")},
        out.CMOT_FLOAT3, -600, -200)
    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(expr(unreal.MaterialExpressionConstant, -600, 50, r=0.62), "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(expr(unreal.MaterialExpressionConstant, -600, 120, r=0.22), "", unreal.MaterialProperty.MP_SPECULAR)
    # Normale fast senkrecht (Licht wie der Boden), je Halm leicht gekippt.
    normal = custom("float a = Blade.x * 6.2832; return normalize(float3(cos(a) * 0.35, sin(a) * 0.35, 1.0));", {"Blade": (blade, "")}, out.CMOT_FLOAT3, -600, 200)
    mel.connect_material_property(normal, "", unreal.MaterialProperty.MP_NORMAL)

    tall = sample("T_GrassHeight", field_uv, sampler.SAMPLERTYPE_LINEAR_GRAYSCALE, 350,
                  mip_value_mode=unreal.TextureMipValueMode.TMVM_MIP_LEVEL, const_mip_value=0)
    offset = custom(
        "float h = Tall * (1.0 - saturate((distance(P, Cam) - 700.0) / 2300.0));\n"
        "return float3(0.0, 0.0, -(P.z + 1.0) * (1.0 - h));",
        {"Tall": (tall, "R"), "P": (world, ""), "Cam": (camera, "")}, out.CMOT_FLOAT3, -600, 400)
    mel.connect_material_property(offset, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    unreal.log("RASEN IMPORT OK")


try:
    main()
except Exception as exc:
    unreal.log_error(f"RASEN FEHLER: {exc}")
    raise
