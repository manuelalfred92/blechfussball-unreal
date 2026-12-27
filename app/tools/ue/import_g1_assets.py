r"""G1b: CC0-PBR-Texturen + Master-Material M_BFBase + M_ArenaGlass importieren.

Headless-Aufruf (UE 5.9):
  UnrealEditor-Cmd.exe "<uproject>" -run=pythonscript -script="<abs>\import_g1_assets.py" -unattended -nopause -nosplash

Quelle: tools/art/out/g1_pbr/*.jpg/.png (tools/art/fetch_g1_pbr.ps1, ambientCG CC0)
und tools/art/out/g2_pbr/Grass005_*, Metal038_* (tools/art/fetch_g2_textures.ps1, ambientCG CC0).
Material M_BFBase: BaseColor = Color * Tex.RGB, Normal = NormalTex.RGB,
  Roughness = Roughness * RoughTex.G, UV = TexCoord * UVTiling.xy an alle
  drei TextureSamples. Parameter: Color (Vector), UVTiling (Vector),
  Tex / NormalTex / RoughTex (TextureSampleParameter2D), Roughness (Scalar).
Material M_ArenaGlass: transluzent, Color / Opacity / Roughness / Specular.
Fehler -> Exception + Exitcode != 0.
"""
import os

import unreal

# (Asset-Name, Quelldateiname relativ zu out\, Art) - Art steuert sRGB/Komprimierung.
# G2 (27.12.): Rasen Grass005 und Metall Metal038 (ambientCG CC0) statt
# Grass002/Metal006; Beton bleibt Concrete037.
TEXTURES = [
    ("T_Grass_Color", "g2_pbr/Grass005_Color.jpg", "Color"),
    ("T_Grass_Normal", "g2_pbr/Grass005_NormalGL.jpg", "Normal"),
    ("T_Grass_Rough", "g2_pbr/Grass005_Roughness.jpg", "Rough"),
    ("T_Metal_Color", "g2_pbr/Metal038_Color.jpg", "Color"),
    ("T_Metal_Normal", "g2_pbr/Metal038_NormalGL.jpg", "Normal"),
    ("T_Metal_Rough", "g2_pbr/Metal038_Roughness.jpg", "Rough"),
    ("T_Concrete_Color", "g1_pbr/Concrete037_Color.jpg", "Color"),
    ("T_Concrete_Normal", "g1_pbr/Concrete037_NormalGL.jpg", "Normal"),
    ("T_Concrete_Rough", "g1_pbr/Concrete037_Roughness.jpg", "Rough"),
    ("T_White", "g1_pbr/T_White.png", "White"),
    ("T_FlatNormal", "g1_pbr/T_FlatNormal.png", "FlatNormal"),
]
OUT_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "art", "out")


def _set_prop(obj, name, value, label):
    try:
        obj.set_editor_property(name, value)
        return True
    except Exception as exc:
        unreal.log_warning(f"G1b: Eigenschaft {name} nicht gesetzt ({label}): {exc}")
        return False


def _compression_for(kind):
    if kind in ("Normal", "FlatNormal"):
        return unreal.TextureCompressionSettings.TC_NORMALMAP
    if kind == "Rough":
        try:
            return unreal.TextureCompressionSettings.TC_GRAYSCALE
        except Exception:
            unreal.log_warning("G1b: TC_GRAYSCALE fehlt - Rough nutzt TC_DEFAULT")
            return unreal.TextureCompressionSettings.TC_DEFAULT
    return unreal.TextureCompressionSettings.TC_DEFAULT


def import_textures():
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    imported = {}
    for asset_name, filename, kind in TEXTURES:
        src = os.path.normpath(os.path.join(OUT_DIR, filename))
        if not os.path.isfile(src):
            raise RuntimeError(f"G1b: Quelltextur fehlt: {src}")
        task = unreal.AssetImportTask()
        task.filename = src
        task.destination_path = "/Game/Arena/Textures"
        task.destination_name = asset_name
        task.automated = True
        task.save = True
        task.replace_existing = True
        # UE 5.9/Interchange: Rueckgabewert kann leer sein, obwohl das Asset
        # importiert wurde - daher Erfolg nur ueber load_asset pruefen.
        asset_tools.import_asset_tasks([task])
        pkg = f"/Game/Arena/Textures/{asset_name}"
        tex = unreal.load_asset(pkg)
        if tex is None:
            raise RuntimeError(f"G1b: Importiert, aber nicht ladbar: {pkg}")
        try:
            tex.set_editor_property("sRGB", kind in ("Color", "White"))
            tex.set_editor_property("compression_settings", _compression_for(kind))
        except Exception as exc:
            unreal.log_warning(f"G1b: Textur-Einstellungen nicht gesetzt ({asset_name}): {exc}")
        unreal.EditorAssetLibrary.save_asset(pkg)
        imported[asset_name] = tex
        unreal.log(f"G1b: Textur importiert: {pkg} ({kind}, {tex.get_path_name()})")
    return imported


def _delete_if_exists(pkg_path):
    try:
        if unreal.EditorAssetLibrary.does_asset_exist(pkg_path):
            unreal.EditorAssetLibrary.delete_asset(pkg_path)
    except Exception:
        pass


def _make_expression(mat, cls, x, y):
    e = unreal.MaterialEditingLibrary.create_material_expression(mat, cls, x, y)
    if e is None:
        raise RuntimeError(f"G1b: Expression {cls} konnte nicht erzeugt werden")
    return e


def _try_normal_sampler(expr):
    for enum_cls in (getattr(unreal, "SamplerType", None), getattr(unreal, "MaterialSamplerType", None)):
        if enum_cls is not None and hasattr(enum_cls, "SAMPLERTYPE_NORMAL"):
            try:
                expr.set_editor_property("SamplerType", enum_cls.SAMPLERTYPE_NORMAL)
                unreal.log("G1b: NormalTex als Normal-Sampler markiert")
                return
            except Exception as exc:
                unreal.log_warning(f"G1b: SamplerType NORMAL nicht gesetzt: {exc}")
                return
    unreal.log_warning("G1b: Kein SamplerType-Enum gefunden - NormalTex ohne Normal-Sampler")


def create_material(imported):
    pkg_path = "/Game/Arena/Materials/M_BFBase"
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    _delete_if_exists(pkg_path)
    try:
        mat = asset_tools.create_asset("M_BFBase", "/Game/Arena/Materials", unreal.Material, None)
    except Exception as exc:
        raise RuntimeError(f"G1b: Material-Erzeugung fehlgeschlagen: {exc}")
    if mat is None:
        raise RuntimeError("G1b: Material-Asset ist None")

    mel = unreal.MaterialEditingLibrary
    expr = lambda cls, x, y: _make_expression(mat, cls, x, y)  # noqa: E731

    color = expr(unreal.MaterialExpressionVectorParameter, -650, -150)
    color.set_editor_property("ParameterName", "Color")
    color.set_editor_property("DefaultValue", unreal.LinearColor(1, 1, 1, 1))

    rough = expr(unreal.MaterialExpressionScalarParameter, -650, 50)
    rough.set_editor_property("ParameterName", "Roughness")
    rough.set_editor_property("DefaultValue", 0.85)

    uvtiling = expr(unreal.MaterialExpressionVectorParameter, -650, -350)
    uvtiling.set_editor_property("ParameterName", "UVTiling")
    uvtiling.set_editor_property("DefaultValue", unreal.LinearColor(1, 1, 0, 0))

    tex = expr(unreal.MaterialExpressionTextureSampleParameter2D, -250, -150)
    tex.set_editor_property("ParameterName", "Tex")
    if imported.get("T_White") is not None:
        tex.set_editor_property("Texture", imported["T_White"])

    normal_tex = expr(unreal.MaterialExpressionTextureSampleParameter2D, -250, 50)
    normal_tex.set_editor_property("ParameterName", "NormalTex")
    if imported.get("T_FlatNormal") is not None:
        normal_tex.set_editor_property("Texture", imported["T_FlatNormal"])
    _try_normal_sampler(normal_tex)

    rough_tex = expr(unreal.MaterialExpressionTextureSampleParameter2D, -250, 250)
    rough_tex.set_editor_property("ParameterName", "RoughTex")
    if imported.get("T_White") is not None:
        rough_tex.set_editor_property("Texture", imported["T_White"])

    # UV = TexCoord * UVTiling.xy -> an alle drei TextureSamples.
    tc = expr(unreal.MaterialExpressionTextureCoordinate, -950, -350)
    mask = expr(unreal.MaterialExpressionComponentMask, -800, -350)
    mask.set_editor_property("R", True)
    mask.set_editor_property("G", True)
    mask.set_editor_property("B", False)
    mask.set_editor_property("A", False)
    mel.connect_material_expressions(uvtiling, "", mask, "")
    mul_uv = expr(unreal.MaterialExpressionMultiply, -500, -350)
    mel.connect_material_expressions(tc, "", mul_uv, "A")
    mel.connect_material_expressions(mask, "", mul_uv, "B")
    for sample in (tex, normal_tex, rough_tex):
        mel.connect_material_expressions(mul_uv, "", sample, "Coordinates")

    # BaseColor = Color * Tex.RGB
    mul_col = expr(unreal.MaterialExpressionMultiply, -50, -150)
    mel.connect_material_expressions(color, "", mul_col, "A")
    mel.connect_material_expressions(tex, "RGB", mul_col, "B")
    mel.connect_material_property(mul_col, "", unreal.MaterialProperty.MP_BASE_COLOR)

    # Normal = NormalTex.RGB
    mel.connect_material_property(normal_tex, "RGB", unreal.MaterialProperty.MP_NORMAL)

    # Roughness = Roughness * RoughTex.G
    g_mask = expr(unreal.MaterialExpressionComponentMask, -50, 250)
    g_mask.set_editor_property("R", False)
    g_mask.set_editor_property("G", True)
    g_mask.set_editor_property("B", False)
    g_mask.set_editor_property("A", False)
    mel.connect_material_expressions(rough_tex, "", g_mask, "")
    mul_rough = expr(unreal.MaterialExpressionMultiply, 150, 250)
    mel.connect_material_expressions(rough, "", mul_rough, "A")
    mel.connect_material_expressions(g_mask, "", mul_rough, "B")
    mel.connect_material_property(mul_rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    # G1c: Metallic/Specular/EmissiveScale (PBR-Metall, matter Rasen, Boost-Pads).
    metallic = expr(unreal.MaterialExpressionScalarParameter, -600, 350)
    metallic.set_editor_property("ParameterName", "Metallic")
    metallic.set_editor_property("DefaultValue", 0.0)
    mel.connect_material_property(metallic, "", unreal.MaterialProperty.MP_METALLIC)

    specular = expr(unreal.MaterialExpressionScalarParameter, -600, 450)
    specular.set_editor_property("ParameterName", "Specular")
    specular.set_editor_property("DefaultValue", 0.5)
    mel.connect_material_property(specular, "", unreal.MaterialProperty.MP_SPECULAR)

    emissive_scale = expr(unreal.MaterialExpressionScalarParameter, -600, 550)
    emissive_scale.set_editor_property("ParameterName", "EmissiveScale")
    emissive_scale.set_editor_property("DefaultValue", 0.0)
    mul_emis = expr(unreal.MaterialExpressionMultiply, -50, 550)
    mel.connect_material_expressions(color, "", mul_emis, "A")
    mel.connect_material_expressions(emissive_scale, "", mul_emis, "B")
    mel.connect_material_property(mul_emis, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    try:
        mel.recompile_material(mat)
    except Exception as exc:
        unreal.log_warning(f"G1b: Recompile uebersprungen (headless): {exc}")
    unreal.EditorAssetLibrary.save_asset(pkg_path)
    return mat


def create_glass_material():
    pkg_path = "/Game/Arena/Materials/M_ArenaGlass"
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    _delete_if_exists(pkg_path)
    try:
        mat = asset_tools.create_asset("M_ArenaGlass", "/Game/Arena/Materials", unreal.Material, None)
    except Exception as exc:
        raise RuntimeError(f"G1b: Glas-Material-Erzeugung fehlgeschlagen: {exc}")
    if mat is None:
        raise RuntimeError("G1b: Glas-Material-Asset ist None")

    _set_prop(mat, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT, "M_ArenaGlass")
    try:
        _set_prop(mat, "shading_model", unreal.ShadingModel.MSM_DEFAULT_LIT, "M_ArenaGlass")
    except Exception as exc:
        unreal.log_warning(f"G1b: ShadingModel nicht gesetzt: {exc}")
    _set_prop(mat, "two_sided", True, "M_ArenaGlass")

    mel = unreal.MaterialEditingLibrary
    expr = lambda cls, x, y: _make_expression(mat, cls, x, y)  # noqa: E731

    color = expr(unreal.MaterialExpressionVectorParameter, -400, -150)
    color.set_editor_property("ParameterName", "Color")
    color.set_editor_property("DefaultValue", unreal.LinearColor(0.58, 0.74, 0.84, 1))

    opacity = expr(unreal.MaterialExpressionScalarParameter, -400, -50)
    opacity.set_editor_property("ParameterName", "Opacity")
    opacity.set_editor_property("DefaultValue", 0.05)

    rough = expr(unreal.MaterialExpressionScalarParameter, -400, 50)
    rough.set_editor_property("ParameterName", "Roughness")
    rough.set_editor_property("DefaultValue", 0.03)

    specular = expr(unreal.MaterialExpressionScalarParameter, -400, 150)
    specular.set_editor_property("ParameterName", "Specular")
    specular.set_editor_property("DefaultValue", 1.0)

    # G1c: echtes Glas - Fresnel erhoeht Deckung/Reflexion zum Rand hin.
    fresnel = expr(unreal.MaterialExpressionFresnel, -800, 250)
    try:
        fresnel.set_editor_property("Exponent", 4.0)
        fresnel.set_editor_property("BaseReflectFraction", 0.04)
    except Exception as exc:
        unreal.log_warning(f"G1b: Fresnel-Properties nicht gesetzt: {exc}")
    fresnel_scale = expr(unreal.MaterialExpressionConstant, -800, 400)
    fresnel_scale.set_editor_property("R", 0.55)
    fresnel_mul = expr(unreal.MaterialExpressionMultiply, -550, 300)
    mel.connect_material_expressions(fresnel, "", fresnel_mul, "A")
    mel.connect_material_expressions(fresnel_scale, "", fresnel_mul, "B")
    add_opacity = expr(unreal.MaterialExpressionAdd, -200, 100)
    mel.connect_material_expressions(opacity, "", add_opacity, "A")
    mel.connect_material_expressions(fresnel_mul, "", add_opacity, "B")

    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(add_opacity, "", unreal.MaterialProperty.MP_OPACITY)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(specular, "", unreal.MaterialProperty.MP_SPECULAR)

    try:
        mel.recompile_material(mat)
    except Exception as exc:
        unreal.log_warning(f"G1b: Glas-Recompile uebersprungen (headless): {exc}")
    unreal.EditorAssetLibrary.save_asset(pkg_path)
    return mat


def main():
    imported = import_textures()
    mat = create_material(imported)
    glass = create_glass_material()
    # Abschlusspruefung: alle Texturen + beide Materialien vorhanden/ladbar.
    for name, _, _ in TEXTURES:
        pkg = f"/Game/Arena/Textures/{name}"
        tex = unreal.load_asset(pkg)
        if tex is None or tex.get_path_name() == "":
            raise RuntimeError(f"G1b: Abschlusspruefung fehlgeschlagen: {pkg}")
        disk = os.path.join(unreal.Paths.project_dir(), "Content", "Arena", "Textures", name + ".uasset")
        if not os.path.isfile(disk) or os.path.getsize(disk) <= 0:
            raise RuntimeError(f"G1b: uasset fehlt/0 Byte: {disk}")
        unreal.log(f"G1b: OK {pkg} ({os.path.getsize(disk)} Bytes)")
    for pkg in ("/Game/Arena/Materials/M_BFBase", "/Game/Arena/Materials/M_ArenaGlass"):
        if unreal.load_asset(pkg) is None:
            raise RuntimeError(f"G1b: Material nach dem Speichern nicht ladbar: {pkg}")
        unreal.log(f"G1b: OK Material {pkg}")
    unreal.log(f"G1b: OK M_BFBase + M_ArenaGlass (PBR-Texturen: {len(imported)}/11)")
    unreal.log("G1b: Import abgeschlossen")


try:
    main()
except Exception as exc:
    unreal.log_error(f"G1b FEHLER: {exc}")
    raise
