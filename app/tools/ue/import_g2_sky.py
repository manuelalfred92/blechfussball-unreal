r"""G2: HDRI-Himmel (Poly Haven CC0) als TextureCube + Unlit-Material M_BFSky.

Headless-Aufruf (UE 5.9):
  UnrealEditor-Cmd.exe "<uproject>" -run=pythonscript -script="<abs>\import_g2_sky.py" -unattended -nopause -nosplash

Quelle: tools/art/out/g2_sky/kloppenheim_05_puresky_8k.hdr
(tools/art/fetch_g2_sky.ps1, Poly Haven CC0, "Kloppenheim 05 (Pure Sky)";
L9 30.12.2026: 8K statt 2K, Import ergibt 4096er-Wuerfelkanten).

Ziele:
- /Game/Arena/Textures/T_SkyHDRI   (TextureCube; Interchange importiert die
  Radiance-HDR direkt als Wuerfelkarte)
- /Game/Arena/Materials/M_BFSky   (UNLIT, TwoSided; Emissive =
  SkyCube blickt in -CameraVectorWS, skaliert mit Intensity)
  Parameter: SkyCube (TextureSampleParameterCube), Intensity (Scalar 1.0), Tint.
  Die Himmelsflaeche (Box ueber der Arena) tastet die Cube-Map in Blick-
  richtung ab (Skybox-Trick); dieselbe Cube-Map nutzt die SkyLight in
  BFArena.cpp als Specified-Cubemap fuer Umgebungslicht und Reflexionen.
Fehler -> Exception + Exitcode != 0.
"""
import os

import unreal

OUT_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "art", "out")
HDR_REL = "g2_sky/kloppenheim_05_puresky_8k.hdr"
TEX_PKG = "/Game/Arena/Textures/T_SkyHDRI"
MAT_PKG = "/Game/Arena/Materials/M_BFSky"


def _set_prop(obj, name, value, label):
    try:
        obj.set_editor_property(name, value)
        return True
    except Exception as exc:
        unreal.log_warning(f"G2: Eigenschaft {name} nicht gesetzt ({label}): {exc}")
        return False


def import_cubemap():
    src = os.path.normpath(os.path.join(OUT_DIR, HDR_REL))
    if not os.path.isfile(src):
        raise RuntimeError(f"G2: HDRI fehlt: {src} (tools/art/fetch_g2_sky.ps1 ausfuehren)")
    task = unreal.AssetImportTask()
    task.filename = src
    task.destination_path = "/Game/Arena/Textures"
    task.destination_name = "T_SkyHDRI"
    task.automated = True
    task.save = True
    task.replace_existing = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    cube = unreal.load_asset(TEX_PKG)
    if cube is None:
        raise RuntimeError(f"G2: Importiert, aber nicht ladbar: {TEX_PKG}")
    if not isinstance(cube, unreal.TextureCube):
        raise RuntimeError(f"G2: T_SkyHDRI ist {cube.get_class().get_name()} statt TextureCube")
    try:
        cube.set_editor_property("srgb", False)
        cube.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
    except Exception as exc:
        unreal.log_warning(f"G2: Cubemap-Einstellungen nicht gesetzt: {exc}")
    unreal.EditorAssetLibrary.save_asset(TEX_PKG)
    disk = os.path.join(unreal.Paths.project_dir(), "Content", "Arena", "Textures", "T_SkyHDRI.uasset")
    size = os.path.getsize(disk) if os.path.isfile(disk) else 0
    unreal.log(f"G2: TextureCube importiert: {TEX_PKG} ({cube.get_path_name()}, uasset {size} Bytes)")
    return cube


def _delete_if_exists(pkg_path):
    try:
        if unreal.EditorAssetLibrary.does_asset_exist(pkg_path):
            unreal.EditorAssetLibrary.delete_asset(pkg_path)
    except Exception:
        pass


def create_sky_material(cube):
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    _delete_if_exists(MAT_PKG)
    mat = asset_tools.create_asset("M_BFSky", "/Game/Arena/Materials", unreal.Material, None)
    if mat is None:
        raise RuntimeError("G2: Material-Asset M_BFSky ist None")
    _set_prop(mat, "blend_mode", unreal.BlendMode.BLEND_OPAQUE, "M_BFSky")
    _set_prop(mat, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT, "M_BFSky")
    _set_prop(mat, "two_sided", True, "M_BFSky")

    mel = unreal.MaterialEditingLibrary

    def expr(cls, x, y):
        e = mel.create_material_expression(mat, cls, x, y)
        if e is None:
            raise RuntimeError(f"G2: Expression {cls} fehlgeschlagen")
        return e

    sample = expr(unreal.MaterialExpressionTextureSampleParameterCube, -350, 0)
    sample.set_editor_property("ParameterName", "SkyCube")
    sample.set_editor_property("Texture", cube)

    # Blickrichtung = -CameraVectorWS (CameraVector zeigt Pixel -> Kamera).
    camvec = expr(unreal.MaterialExpressionCameraVectorWS, -1000, 100)
    neg_one = expr(unreal.MaterialExpressionConstant, -1000, 260)
    neg_one.set_editor_property("R", -1.0)
    mul_dir = expr(unreal.MaterialExpressionMultiply, -700, 100)
    mel.connect_material_expressions(camvec, "", mul_dir, "A")
    mel.connect_material_expressions(neg_one, "", mul_dir, "B")

    connected = False
    for pin in ("Coordinates", "UVs", ""):
        try:
            mel.connect_material_expressions(mul_dir, "", sample, pin)
            connected = True
            unreal.log(f"G2: Cube-Sampler-Eingang verbunden ueber Pin '{pin or '(default)'}'")
            break
        except Exception as exc:
            unreal.log_warning(f"G2: Pin '{pin}' nicht verbunden: {exc}")
    if not connected:
        raise RuntimeError("G2: Kein Eingang am Cube-Sampler verbunden")

    intensity = expr(unreal.MaterialExpressionScalarParameter, -350, 220)
    intensity.set_editor_property("ParameterName", "Intensity")
    intensity.set_editor_property("DefaultValue", 1.0)

    mul_emis = expr(unreal.MaterialExpressionMultiply, -50, 60)
    mel.connect_material_expressions(sample, "RGB", mul_emis, "A")
    mel.connect_material_expressions(intensity, "", mul_emis, "B")

    tint = expr(unreal.MaterialExpressionVectorParameter, -350, 380)
    tint.set_editor_property("ParameterName", "Tint")
    tint.set_editor_property("DefaultValue", unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
    tint_mask = expr(unreal.MaterialExpressionComponentMask, -150, 420)
    tint_mask.set_editor_property("R", True)
    tint_mask.set_editor_property("G", True)
    tint_mask.set_editor_property("B", True)
    tint_mask.set_editor_property("A", False)
    mel.connect_material_expressions(tint, "", tint_mask, "")
    mul_tint = expr(unreal.MaterialExpressionMultiply, 150, 120)
    mel.connect_material_expressions(mul_emis, "", mul_tint, "A")
    mel.connect_material_expressions(tint_mask, "", mul_tint, "B")
    mel.connect_material_property(mul_tint, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    try:
        mel.recompile_material(mat)
    except Exception as exc:
        unreal.log_warning(f"G2: Recompile uebersprungen (headless): {exc}")
    unreal.EditorAssetLibrary.save_asset(MAT_PKG)
    return mat


def main():
    cube = import_cubemap()
    mat = create_sky_material(cube)
    if unreal.load_asset(TEX_PKG) is None:
        raise RuntimeError(f"G2: Abschlusspruefung: {TEX_PKG} nicht ladbar")
    if unreal.load_asset(MAT_PKG) is None:
        raise RuntimeError(f"G2: Abschlusspruefung: {MAT_PKG} nicht ladbar")
    unreal.log("G2: OK T_SkyHDRI (TextureCube) + M_BFSky (Unlit, SkyCube, Intensity)")


try:
    main()
except Exception as exc:
    unreal.log_error(f"G2 FEHLER: {exc}")
    raise
