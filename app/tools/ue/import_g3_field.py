r"""G3-Nachtrag 12: Feldtextur + Bodenmaterial M_BFField importieren.

Headless-Aufruf (UE 5.9):
  UnrealEditor-Cmd.exe "<uproject>" -run=pythonscript -script="<abs>\import_g3_field.py" -unattended -nopause -nosplash

Quellen (eigene erzeugte Texturen, tools/art/gen_field_mask.ps1):
  tools/art/out/g3/T_FieldMask.png   RGBA sRGB (RGB = Zielfarbe, A = Deckung)
  tools/art/out/g3/T_FieldLed.png    RGBA sRGB (RGB = LED-Farbe, A = LED-Maske)
  tools/art/out/g3/T_FieldStripe.png Graustufen (helle Mähstreifen)

M_BFField: wie M_BFBase (Color * Tex.RGB, NormalTex, Roughness, Specular,
UVTiling) plus Feldmaske in Weltkoordinaten:
  UV2 = (WorldXY - FieldOrigin.xy) * FieldScale.xy
  BaseColor = lerp(lerp(Gras*(1+StripeBoost*FieldStripe.R), FieldMask.RGB, FieldMask.A), LedMask.RGB, LedMask.A)
  Emissive = LedMask.RGB * LedMask.A * LedIntensity
Parameter: Color, Roughness, Specular, UVTiling, Tex, NormalTex, FieldMask,
  FieldStripe, LedMask, LedIntensity, FieldOrigin, FieldScale, StripeBoost.
Fehler -> Exception + Exitcode != 0.
"""
import os

import unreal

OUT_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "art", "out")
TEX_DEST = "/Game/Arena/Textures"
MAT_DEST = "/Game/Arena/Materials"

TEXTURES = [
    ("T_FieldMask", "g3/T_FieldMask.png", "Mask"),
    ("T_FieldLed", "g3/T_FieldLed.png", "Mask"),
    ("T_FieldStripe", "g3/T_FieldStripe.png", "Stripe"),
]


def _set_prop(obj, name, value, label):
    try:
        obj.set_editor_property(name, value)
        return True
    except Exception as exc:
        unreal.log_warning(f"G3: Eigenschaft {name} nicht gesetzt ({label}): {exc}")
        return False


def import_textures():
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    imported = {}
    for asset_name, filename, kind in TEXTURES:
        src = os.path.normpath(os.path.join(OUT_DIR, filename))
        if not os.path.isfile(src):
            raise RuntimeError(f"G3: Quelltextur fehlt: {src}")
        task = unreal.AssetImportTask()
        task.filename = src
        task.destination_path = TEX_DEST
        task.destination_name = asset_name
        task.automated = True
        task.save = True
        task.replace_existing = True
        asset_tools.import_asset_tasks([task])
        pkg = f"{TEX_DEST}/{asset_name}"
        tex = unreal.load_asset(pkg)
        if tex is None:
            raise RuntimeError(f"G3: Importiert, aber nicht ladbar: {pkg}")
        try:
            tex.set_editor_property("sRGB", kind == "Mask")
            if kind == "Stripe":
                tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_GRAYSCALE)
            else:
                tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
        except Exception as exc:
            unreal.log_warning(f"G3: Textur-Einstellungen nicht gesetzt ({asset_name}): {exc}")
        # Clamp: ausserhalb des Maskenrechtecks (Feld + Saum) gilt der transparente Rand.
        for prop in ("address_x", "address_y"):
            _set_prop(tex, prop, getattr(unreal.TextureAddress, "TA_CLAMP", None), asset_name)
        unreal.EditorAssetLibrary.save_asset(pkg)
        imported[asset_name] = tex
        unreal.log(f"G3: Textur importiert: {pkg} ({kind}, {tex.get_path_name()})")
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
        raise RuntimeError(f"G3: Expression {cls} konnte nicht erzeugt werden")
    return e


def _try_normal_sampler(expr):
    enum_cls = getattr(unreal, "SamplerType", None) or getattr(unreal, "MaterialSamplerType", None)
    if enum_cls is not None and hasattr(enum_cls, "SAMPLERTYPE_NORMAL"):
        try:
            expr.set_editor_property("SamplerType", enum_cls.SAMPLERTYPE_NORMAL)
        except Exception as exc:
            unreal.log_warning(f"G3: SamplerType NORMAL nicht gesetzt: {exc}")


def create_field_material():
    pkg_path = f"{MAT_DEST}/M_BFField"
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    _delete_if_exists(pkg_path)
    try:
        mat = asset_tools.create_asset("M_BFField", MAT_DEST, unreal.Material, None)
    except Exception as exc:
        raise RuntimeError(f"G3: Material-Erzeugung fehlgeschlagen: {exc}")
    if mat is None:
        raise RuntimeError("G3: Material-Asset ist None")

    mel = unreal.MaterialEditingLibrary
    expr = lambda cls, x, y: _make_expression(mat, cls, x, y)  # noqa: E731

    color = expr(unreal.MaterialExpressionVectorParameter, -1500, -300)
    color.set_editor_property("ParameterName", "Color")
    color.set_editor_property("DefaultValue", unreal.LinearColor(1, 1, 1, 1))

    rough = expr(unreal.MaterialExpressionScalarParameter, -1500, -100)
    rough.set_editor_property("ParameterName", "Roughness")
    rough.set_editor_property("DefaultValue", 0.96)

    spec = expr(unreal.MaterialExpressionScalarParameter, -1500, 0)
    spec.set_editor_property("ParameterName", "Specular")
    spec.set_editor_property("DefaultValue", 0.06)

    uvtiling = expr(unreal.MaterialExpressionVectorParameter, -1500, -450)
    uvtiling.set_editor_property("ParameterName", "UVTiling")
    uvtiling.set_editor_property("DefaultValue", unreal.LinearColor(1, 1, 0, 0))

    # Gras: TexCoord * UVTiling -> Tex / NormalTex
    tc = expr(unreal.MaterialExpressionTextureCoordinate, -1900, -500)
    tmask = expr(unreal.MaterialExpressionComponentMask, -1750, -500)
    tmask.set_editor_property("R", True)
    tmask.set_editor_property("G", True)
    tmask.set_editor_property("B", False)
    tmask.set_editor_property("A", False)
    mel.connect_material_expressions(uvtiling, "", tmask, "")
    mul_uv = expr(unreal.MaterialExpressionMultiply, -1550, -500)
    mel.connect_material_expressions(tc, "", mul_uv, "A")
    mel.connect_material_expressions(tmask, "", mul_uv, "B")

    tex = expr(unreal.MaterialExpressionTextureSampleParameter2D, -1200, -350)
    tex.set_editor_property("ParameterName", "Tex")
    if unreal.load_asset(f"{TEX_DEST}/T_Grass_Color") is not None:
        tex.set_editor_property("Texture", unreal.load_asset(f"{TEX_DEST}/T_Grass_Color"))
    mel.connect_material_expressions(mul_uv, "", tex, "Coordinates")

    normal_tex = expr(unreal.MaterialExpressionTextureSampleParameter2D, -1200, -130)
    normal_tex.set_editor_property("ParameterName", "NormalTex")
    if unreal.load_asset(f"{TEX_DEST}/T_FlatNormal") is not None:
        normal_tex.set_editor_property("Texture", unreal.load_asset(f"{TEX_DEST}/T_FlatNormal"))
    _try_normal_sampler(normal_tex)
    mel.connect_material_expressions(mul_uv, "", normal_tex, "Coordinates")

    # GrasBase = Color * Tex.RGB
    mul_col = expr(unreal.MaterialExpressionMultiply, -950, -300)
    mel.connect_material_expressions(color, "", mul_col, "A")
    mel.connect_material_expressions(tex, "RGB", mul_col, "B")

    # Feldmaske: UV2 = (WorldXY - FieldOrigin.xy) * FieldScale.xy
    worldpos = expr(unreal.MaterialExpressionWorldPosition, -2700, 200)
    wp_mask = expr(unreal.MaterialExpressionComponentMask, -2450, 200)
    wp_mask.set_editor_property("R", True)
    wp_mask.set_editor_property("G", True)
    wp_mask.set_editor_property("B", False)
    wp_mask.set_editor_property("A", False)
    mel.connect_material_expressions(worldpos, "", wp_mask, "")

    origin = expr(unreal.MaterialExpressionVectorParameter, -2700, 350)
    origin.set_editor_property("ParameterName", "FieldOrigin")
    # P13: Originalmass (Feld + 256 uu Saum: X -5376..5376, Y -4352..4352)
    origin.set_editor_property("DefaultValue", unreal.LinearColor(-5376.0, -4352.0, 0.0, 0.0))
    origin_mask = expr(unreal.MaterialExpressionComponentMask, -2450, 350)
    origin_mask.set_editor_property("R", True)
    origin_mask.set_editor_property("G", True)
    origin_mask.set_editor_property("B", False)
    origin_mask.set_editor_property("A", False)
    mel.connect_material_expressions(origin, "", origin_mask, "")

    scale = expr(unreal.MaterialExpressionVectorParameter, -2700, 500)
    scale.set_editor_property("ParameterName", "FieldScale")
    scale.set_editor_property("DefaultValue", unreal.LinearColor(1.0 / 10752.0, 1.0 / 8704.0, 0.0, 0.0))
    scale_mask = expr(unreal.MaterialExpressionComponentMask, -2450, 500)
    scale_mask.set_editor_property("R", True)
    scale_mask.set_editor_property("G", True)
    scale_mask.set_editor_property("B", False)
    scale_mask.set_editor_property("A", False)
    mel.connect_material_expressions(scale, "", scale_mask, "")

    sub = expr(unreal.MaterialExpressionSubtract, -2200, 300)
    mel.connect_material_expressions(wp_mask, "", sub, "A")
    mel.connect_material_expressions(origin_mask, "", sub, "B")
    uv2 = expr(unreal.MaterialExpressionMultiply, -1950, 350)
    mel.connect_material_expressions(sub, "", uv2, "A")
    mel.connect_material_expressions(scale_mask, "", uv2, "B")

    field_mask = expr(unreal.MaterialExpressionTextureSampleParameter2D, -1650, 200)
    field_mask.set_editor_property("ParameterName", "FieldMask")
    if unreal.load_asset(f"{TEX_DEST}/T_FieldMask") is not None:
        field_mask.set_editor_property("Texture", unreal.load_asset(f"{TEX_DEST}/T_FieldMask"))
    mel.connect_material_expressions(uv2, "", field_mask, "Coordinates")

    field_stripe = expr(unreal.MaterialExpressionTextureSampleParameter2D, -1650, 450)
    field_stripe.set_editor_property("ParameterName", "FieldStripe")
    if unreal.load_asset(f"{TEX_DEST}/T_FieldStripe") is not None:
        field_stripe.set_editor_property("Texture", unreal.load_asset(f"{TEX_DEST}/T_FieldStripe"))
    mel.connect_material_expressions(uv2, "", field_stripe, "Coordinates")

    led_mask = expr(unreal.MaterialExpressionTextureSampleParameter2D, -1650, 700)
    led_mask.set_editor_property("ParameterName", "LedMask")
    if unreal.load_asset(f"{TEX_DEST}/T_FieldLed") is not None:
        led_mask.set_editor_property("Texture", unreal.load_asset(f"{TEX_DEST}/T_FieldLed"))
    mel.connect_material_expressions(uv2, "", led_mask, "Coordinates")

    led_intensity = expr(unreal.MaterialExpressionScalarParameter, -1450, 850)
    led_intensity.set_editor_property("ParameterName", "LedIntensity")
    led_intensity.set_editor_property("DefaultValue", 3.0)

    stripe_boost = expr(unreal.MaterialExpressionScalarParameter, -1450, 650)
    stripe_boost.set_editor_property("ParameterName", "StripeBoost")
    stripe_boost.set_editor_property("DefaultValue", 0.17)

    one = expr(unreal.MaterialExpressionConstant, -1200, 650)
    one.set_editor_property("R", 1.0)

    stripe_mul = expr(unreal.MaterialExpressionMultiply, -1200, 500)
    mel.connect_material_expressions(field_stripe, "R", stripe_mul, "A")
    mel.connect_material_expressions(stripe_boost, "", stripe_mul, "B")

    stripe_add = expr(unreal.MaterialExpressionAdd, -1000, 550)
    mel.connect_material_expressions(one, "", stripe_add, "A")
    mel.connect_material_expressions(stripe_mul, "", stripe_add, "B")

    # Gras mit Streifen = GrasBase * (1 + StripeBoost * FieldStripe.R)
    gras_stripe = expr(unreal.MaterialExpressionMultiply, -750, -150)
    mel.connect_material_expressions(mul_col, "", gras_stripe, "A")
    mel.connect_material_expressions(stripe_add, "", gras_stripe, "B")

    # BaseColor = lerp(lerp(Gras+Streifen, FieldMask.RGB, FieldMask.A), LedMask.RGB, LedMask.A)
    lerp_fill = expr(unreal.MaterialExpressionLinearInterpolate, -650, -100)
    mel.connect_material_expressions(gras_stripe, "", lerp_fill, "A")
    mel.connect_material_expressions(field_mask, "RGB", lerp_fill, "B")
    mel.connect_material_expressions(field_mask, "A", lerp_fill, "Alpha")
    lerp_led = expr(unreal.MaterialExpressionLinearInterpolate, -400, -100)
    mel.connect_material_expressions(lerp_fill, "", lerp_led, "A")
    mel.connect_material_expressions(led_mask, "RGB", lerp_led, "B")
    mel.connect_material_expressions(led_mask, "A", lerp_led, "Alpha")
    mel.connect_material_property(lerp_led, "", unreal.MaterialProperty.MP_BASE_COLOR)

    # Emissive = LedMask.RGB * LedMask.A * LedIntensity
    led_rgb_a = expr(unreal.MaterialExpressionMultiply, -900, 700)
    mel.connect_material_expressions(led_mask, "RGB", led_rgb_a, "A")
    mel.connect_material_expressions(led_mask, "A", led_rgb_a, "B")
    led_emis = expr(unreal.MaterialExpressionMultiply, -650, 750)
    mel.connect_material_expressions(led_rgb_a, "", led_emis, "A")
    mel.connect_material_expressions(led_intensity, "", led_emis, "B")
    mel.connect_material_property(led_emis, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    mel.connect_material_property(normal_tex, "RGB", unreal.MaterialProperty.MP_NORMAL)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)

    try:
        mel.recompile_material(mat)
    except Exception as exc:
        unreal.log_warning(f"G3: Recompile uebersprungen (headless): {exc}")
    unreal.EditorAssetLibrary.save_asset(pkg_path)
    return mat


def main():
    imported = import_textures()
    mat = create_field_material()
    for name, _, _ in TEXTURES:
        pkg = f"{TEX_DEST}/{name}"
        tex = unreal.load_asset(pkg)
        if tex is None or tex.get_path_name() == "":
            raise RuntimeError(f"G3: Abschlusspruefung fehlgeschlagen: {pkg}")
        disk = os.path.join(unreal.Paths.project_dir(), "Content", "Arena", "Textures", name + ".uasset")
        if not os.path.isfile(disk) or os.path.getsize(disk) <= 0:
            raise RuntimeError(f"G3: uasset fehlt/0 Byte: {disk}")
        unreal.log(f"G3: OK {pkg} ({os.path.getsize(disk)} Bytes)")
    if unreal.load_asset(f"{MAT_DEST}/M_BFField") is None:
        raise RuntimeError("G3: Material nach dem Speichern nicht ladbar: M_BFField")
    unreal.log(f"G3: OK M_BFField + Feldtexturen ({len(imported)}/3)")
    unreal.log("G3: Feld-Import abgeschlossen")


try:
    main()
except Exception as exc:
    unreal.log_error(f"G3 FEHLER: {exc}")
    raise
