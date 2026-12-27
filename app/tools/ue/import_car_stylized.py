r"""P12d: Texturen + Material fuer das Sichtmodell "Stylized Car" importieren.

Headless-Aufruf (UE 5.9):
  UnrealEditor-Cmd.exe "<uproject>" -run=pythonscript -script="<abs>\import_car_stylized.py" -unattended -nopause -nosplash

Quellen: tools/art/out/bf_car_stylized_{body,wheels_left,wheels_right}.png
(extrahiert von tools/art/convert_car_stylized.py aus stylized_car.glb,
Sketchfab Free Standard, Split Studios - siehe CREDITS.md).
Ziele: /Game/Cars/Textures/T_StylizedBody|T_StylizedWheelsLeft|T_StylizedWheelsRight
und /Game/Cars/M_CarStylized (Default Lit: BaseColor = Tex * Tint * Brightness,
Emissive = BaseColor * EmissiveScale, Roughness/Specular Parameter).
"""
import os
import unreal

TEXTURES = [
    ("T_StylizedBody", "bf_car_stylized_body.png"),
    ("T_StylizedWheelsLeft", "bf_car_stylized_wheels_left.png"),
    ("T_StylizedWheelsRight", "bf_car_stylized_wheels_right.png"),
]
OUT_DIR = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "art", "out"))


def log(msg):
    unreal.log("P12d: " + msg)


def import_textures():
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    imported = {}
    for asset_name, filename in TEXTURES:
        src = os.path.join(OUT_DIR, filename)
        if not os.path.isfile(src):
            raise RuntimeError(f"P12d: Quelltextur fehlt: {src}")
        task = unreal.AssetImportTask()
        task.filename = src
        task.destination_path = "/Game/Cars/Textures"
        task.destination_name = asset_name
        task.automated = True
        task.save = True
        task.replace_existing = True
        asset_tools.import_asset_tasks([task])
        pkg = f"/Game/Cars/Textures/{asset_name}"
        tex = unreal.load_asset(pkg)
        if tex is None:
            raise RuntimeError(f"P12d: Importiert, aber nicht ladbar: {pkg}")
        try:
            tex.set_editor_property("sRGB", True)
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
        except Exception as exc:
            unreal.log_warning(f"P12d: Textureinstellungen nicht gesetzt ({asset_name}): {exc}")
        unreal.EditorAssetLibrary.save_asset(pkg)
        imported[asset_name] = tex
        disk = os.path.join(unreal.Paths.project_dir(), "Content", "Cars", "Textures", asset_name + ".uasset")
        size = os.path.getsize(disk) if os.path.isfile(disk) else 0
        if size <= 0:
            raise RuntimeError(f"P12d: uasset fehlt/0 Byte: {disk}")
        log(f"OK Textur {pkg} ({size} Bytes)")
    return imported


def create_material():
    pkg_path = "/Game/Cars/M_CarStylized"
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    try:
        if unreal.EditorAssetLibrary.does_asset_exist(pkg_path):
            unreal.EditorAssetLibrary.delete_asset(pkg_path)
    except Exception:
        pass
    mat = asset_tools.create_asset("M_CarStylized", "/Game/Cars", unreal.Material, None)
    if mat is None:
        raise RuntimeError("P12d: M_CarStylized konnte nicht erzeugt werden")
    # P12d: Quelltexturen sind gebacken (unlit, inkl. Licht/Schatten) -> als
    # Unlit-Material ausgeben, damit die Lackierung originalgetreu erscheint.
    try:
        mat.set_editor_property("shading_model", unreal.ShadingModel.MSM_UNLIT)
    except Exception as exc:
        unreal.log_warning(f"P12d: ShadingModel unlit nicht gesetzt: {exc}")
    # GLB-Materialien sind doubleSided; einseitiges Material liess Teile des Autos
    # durchsichtig erscheinen (Backface-Culling). Daher beidseitig rendern.
    try:
        mat.set_editor_property("two_sided", True)
    except Exception as exc:
        unreal.log_warning(f"P12d: two_sided nicht gesetzt: {exc}")
    mel = unreal.MaterialEditingLibrary

    def expr(cls, x, y):
        e = mel.create_material_expression(mat, cls, x, y)
        if e is None:
            raise RuntimeError(f"P12d: Expression {cls} fehlgeschlagen")
        return e

    tex = expr(unreal.MaterialExpressionTextureSampleParameter2D, -500, 0)
    tex.set_editor_property("ParameterName", "Tex")
    body = unreal.load_asset("/Game/Cars/Textures/T_StylizedBody")
    if body is not None:
        tex.set_editor_property("Texture", body)

    tint = expr(unreal.MaterialExpressionVectorParameter, -500, -250)
    tint.set_editor_property("ParameterName", "Tint")
    tint.set_editor_property("DefaultValue", unreal.LinearColor(1, 1, 1, 1))

    brightness = expr(unreal.MaterialExpressionScalarParameter, -500, 250)
    brightness.set_editor_property("ParameterName", "Brightness")
    brightness.set_editor_property("DefaultValue", 3.0)

    rough = expr(unreal.MaterialExpressionScalarParameter, -500, 400)
    rough.set_editor_property("ParameterName", "Roughness")
    rough.set_editor_property("DefaultValue", 0.42)

    emis_scale = expr(unreal.MaterialExpressionScalarParameter, -500, 500)
    emis_scale.set_editor_property("ParameterName", "EmissiveScale")
    emis_scale.set_editor_property("DefaultValue", 0.12)

    # Unlit: Emissive = Tex.RGB * Tint * Brightness (gebackene Textur).
    mul1 = expr(unreal.MaterialExpressionMultiply, -200, -100)
    mel.connect_material_expressions(tex, "RGB", mul1, "A")
    mel.connect_material_expressions(tint, "", mul1, "B")
    mul2 = expr(unreal.MaterialExpressionMultiply, 0, -100)
    mel.connect_material_expressions(mul1, "", mul2, "A")
    mel.connect_material_expressions(brightness, "", mul2, "B")
    mel.connect_material_property(mul2, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    spec = expr(unreal.MaterialExpressionConstant, -300, 350)
    spec.set_editor_property("R", 0.5)
    mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)

    try:
        mel.recompile_material(mat)
    except Exception as exc:
        unreal.log_warning(f"P12d: Recompile uebersprungen (headless): {exc}")
    unreal.EditorAssetLibrary.save_asset(pkg_path)
    log("OK Material /Game/Cars/M_CarStylized")
    return mat


def main():
    import_textures()
    create_material()
    if unreal.load_asset("/Game/Cars/M_CarStylized") is None:
        raise RuntimeError("P12d: M_CarStylized nach dem Speichern nicht ladbar")
    log("Import abgeschlossen")


try:
    main()
except Exception as exc:
    unreal.log_error(f"P12d FEHLER: {exc}")
    raise
