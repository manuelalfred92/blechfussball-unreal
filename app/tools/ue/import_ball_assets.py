r"""P12k: Ball-Texturen und Material M_Ball importieren.

Quellen: tools/art/out/bf_ball_white.jpg / bf_ball_black.jpg
(tools/art/convert_ball_user.py aus dem Nutzer-ZIP "Simple soccer football"
von Smirnoff Alexander).
Ziele: /Game/Ball/Textures/T_BallWhite, T_BallBlack, /Game/Ball/M_Ball
(Lit; BaseColor = Color * Tex.RGB, Roughness/Specular als Parameter).

Headless: UnrealEditor-Cmd.exe "<uproject>" -run=pythonscript -script="<abs>\import_ball_assets.py" -unattended -nopause -nosplash
"""
import os

import unreal

OUT_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "art", "out")
TEXTURES = [
    ("T_BallWhite", "bf_ball_white.jpg"),
    ("T_BallBlack", "bf_ball_black.jpg"),
]


def _delete_if_exists(pkg_path):
    try:
        if unreal.EditorAssetLibrary.does_asset_exist(pkg_path):
            unreal.EditorAssetLibrary.delete_asset(pkg_path)
    except Exception:
        pass


def import_textures():
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    imported = {}
    for asset_name, filename in TEXTURES:
        src = os.path.normpath(os.path.join(OUT_DIR, filename))
        if not os.path.isfile(src):
            raise RuntimeError(f"P12k: Quelltextur fehlt: {src}")
        task = unreal.AssetImportTask()
        task.filename = src
        task.destination_path = "/Game/Ball/Textures"
        task.destination_name = asset_name
        task.automated = True
        task.save = True
        task.replace_existing = True
        asset_tools.import_asset_tasks([task])
        pkg = f"/Game/Ball/Textures/{asset_name}"
        tex = unreal.load_asset(pkg)
        if tex is None:
            raise RuntimeError(f"P12k: Importiert, aber nicht ladbar: {pkg}")
        try:
            tex.set_editor_property("sRGB", True)
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
        except Exception as exc:
            unreal.log_warning(f"P12k: Textureinstellungen nicht gesetzt ({asset_name}): {exc}")
        unreal.EditorAssetLibrary.save_asset(pkg)
        imported[asset_name] = tex
        unreal.log(f"P12k: Textur importiert: {pkg} ({tex.get_path_name()})")
    return imported


def create_material(imported):
    pkg_path = "/Game/Ball/M_Ball"
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    _delete_if_exists(pkg_path)
    mat = asset_tools.create_asset("M_Ball", "/Game/Ball", unreal.Material, None)
    if mat is None:
        raise RuntimeError("P12k: Material-Asset ist None")
    mel = unreal.MaterialEditingLibrary

    def expr(cls, x, y):
        e = mel.create_material_expression(mat, cls, x, y)
        if e is None:
            raise RuntimeError(f"P12k: Expression {cls} fehlgeschlagen")
        return e

    color = expr(unreal.MaterialExpressionVectorParameter, -650, -150)
    color.set_editor_property("ParameterName", "Color")
    color.set_editor_property("DefaultValue", unreal.LinearColor(1, 1, 1, 1))

    tex = expr(unreal.MaterialExpressionTextureSampleParameter2D, -350, -150)
    tex.set_editor_property("ParameterName", "Tex")
    if imported.get("T_BallWhite") is not None:
        tex.set_editor_property("Texture", imported["T_BallWhite"])

    mul_col = expr(unreal.MaterialExpressionMultiply, -50, -150)
    mel.connect_material_expressions(color, "", mul_col, "A")
    mel.connect_material_expressions(tex, "RGB", mul_col, "B")
    mel.connect_material_property(mul_col, "", unreal.MaterialProperty.MP_BASE_COLOR)

    rough = expr(unreal.MaterialExpressionScalarParameter, -350, 150)
    rough.set_editor_property("ParameterName", "Roughness")
    rough.set_editor_property("DefaultValue", 0.42)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    specular = expr(unreal.MaterialExpressionScalarParameter, -350, 250)
    specular.set_editor_property("ParameterName", "Specular")
    specular.set_editor_property("DefaultValue", 0.45)
    mel.connect_material_property(specular, "", unreal.MaterialProperty.MP_SPECULAR)

    try:
        mel.recompile_material(mat)
    except Exception as exc:
        unreal.log_warning(f"P12k: Recompile uebersprungen (headless): {exc}")
    unreal.EditorAssetLibrary.save_asset(pkg_path)
    return mat


def main():
    imported = import_textures()
    create_material(imported)
    for name, _ in TEXTURES:
        pkg = f"/Game/Ball/Textures/{name}"
        if unreal.load_asset(pkg) is None:
            raise RuntimeError(f"P12k: Textur nach Import nicht ladbar: {pkg}")
    if unreal.load_asset("/Game/Ball/M_Ball") is None:
        raise RuntimeError("P12k: M_Ball nach Import nicht ladbar")
    unreal.log("P12k: OK T_BallWhite + T_BallBlack + /Game/Ball/M_Ball")


try:
    main()
except Exception as exc:
    unreal.log_error(f"P12k FEHLER: {exc}")
    raise
