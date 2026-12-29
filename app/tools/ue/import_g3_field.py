r"""Bodenmaterial M_BFField erzeugen (Rasentextur + berechnete Feldzeichnung).

  UnrealEditor-Cmd.exe "<uproject>" -run=pythonscript -script="<abs>/import_g3_field.py" -AllowCommandletRendering -unattended -nopause -nosplash

Linien, Torraeume und Maehstreifen kommen aus field_hlsl.py (Weltposition).
Parameter: Color, Roughness, Specular, UVTiling, Tex, NormalTex, LedIntensity,
  StripeBoost.
Fehler -> Exception + Exitcode != 0.
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import field_hlsl  # noqa: E402

TEX_DEST = "/Game/Arena/Textures"
MAT_DEST = "/Game/Arena/Materials"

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

    # Feldzeichnung aus der Weltposition (field_hlsl.py)
    worldpos = expr(unreal.MaterialExpressionWorldPosition, -2100, 400)
    out = unreal.CustomMaterialOutputType

    def field(code, kind, y):
        return field_hlsl.custom(unreal, mat, code, {"P": (worldpos, "")}, kind, -1750, y)

    def split(node, y):
        rgb = expr(unreal.MaterialExpressionComponentMask, -1500, y)
        alpha = expr(unreal.MaterialExpressionComponentMask, -1500, y + 100)
        for name in "RGBA":
            rgb.set_editor_property(name, name != "A")
            alpha.set_editor_property(name, name == "A")
        for target in (rgb, alpha):
            if not mel.connect_material_expressions(node, "", target, ""):
                raise RuntimeError("G3: Feldzeichnung nicht verbunden")
        return rgb, alpha

    zone_rgb, zone_a = split(field(field_hlsl.ZONES, out.CMOT_FLOAT4, 200), 200)
    led_rgb, led_a = split(field(field_hlsl.LINES, out.CMOT_FLOAT4, 700), 700)
    field_stripe = field(field_hlsl.STRIPES, out.CMOT_FLOAT1, 450)

    led_intensity = expr(unreal.MaterialExpressionScalarParameter, -1450, 850)
    led_intensity.set_editor_property("ParameterName", "LedIntensity")
    led_intensity.set_editor_property("DefaultValue", 3.0)

    stripe_boost = expr(unreal.MaterialExpressionScalarParameter, -1450, 650)
    stripe_boost.set_editor_property("ParameterName", "StripeBoost")
    stripe_boost.set_editor_property("DefaultValue", 0.17)

    one = expr(unreal.MaterialExpressionConstant, -1200, 650)
    one.set_editor_property("R", 1.0)

    stripe_mul = expr(unreal.MaterialExpressionMultiply, -1200, 500)
    mel.connect_material_expressions(field_stripe, "", stripe_mul, "A")
    mel.connect_material_expressions(stripe_boost, "", stripe_mul, "B")

    stripe_add = expr(unreal.MaterialExpressionAdd, -1000, 550)
    mel.connect_material_expressions(one, "", stripe_add, "A")
    mel.connect_material_expressions(stripe_mul, "", stripe_add, "B")

    # Gras mit Streifen = GrasBase * (1 + StripeBoost * FieldStripe.R)
    gras_stripe = expr(unreal.MaterialExpressionMultiply, -750, -150)
    mel.connect_material_expressions(mul_col, "", gras_stripe, "A")
    mel.connect_material_expressions(stripe_add, "", gras_stripe, "B")

    # BaseColor = Gras+Streifen, darueber Torraeume, darueber Linien
    lerp_fill = expr(unreal.MaterialExpressionLinearInterpolate, -650, -100)
    mel.connect_material_expressions(gras_stripe, "", lerp_fill, "A")
    mel.connect_material_expressions(zone_rgb, "", lerp_fill, "B")
    mel.connect_material_expressions(zone_a, "", lerp_fill, "Alpha")
    lerp_led = expr(unreal.MaterialExpressionLinearInterpolate, -400, -100)
    mel.connect_material_expressions(lerp_fill, "", lerp_led, "A")
    mel.connect_material_expressions(led_rgb, "", lerp_led, "B")
    mel.connect_material_expressions(led_a, "", lerp_led, "Alpha")
    mel.connect_material_property(lerp_led, "", unreal.MaterialProperty.MP_BASE_COLOR)

    # Emissive = Linienfarbe * Deckung * LedIntensity
    led_rgb_a = expr(unreal.MaterialExpressionMultiply, -900, 700)
    mel.connect_material_expressions(led_rgb, "", led_rgb_a, "A")
    mel.connect_material_expressions(led_a, "", led_rgb_a, "B")
    led_emis = expr(unreal.MaterialExpressionMultiply, -650, 750)
    mel.connect_material_expressions(led_rgb_a, "", led_emis, "A")
    mel.connect_material_expressions(led_intensity, "", led_emis, "B")
    mel.connect_material_property(led_emis, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    mel.connect_material_property(normal_tex, "RGB", unreal.MaterialProperty.MP_NORMAL)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)

    mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_asset(pkg_path)
    return mat


def main():
    create_field_material()
    if unreal.load_asset(f"{MAT_DEST}/M_BFField") is None:
        raise RuntimeError("G3: Material nach dem Speichern nicht ladbar: M_BFField")
    unreal.log("G3: Bodenmaterial OK")

try:
    main()
except Exception as exc:
    unreal.log_error(f"G3 FEHLER: {exc}")
    raise
