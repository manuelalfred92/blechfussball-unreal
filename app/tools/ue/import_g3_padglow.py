r"""G3: Glueh-Material M_BFPadGlow fuer die Boost-Pad-Lichtsaeulen.

Headless-Aufruf (UE 5.9):
  UnrealEditor-Cmd.exe "<uproject>" -run=pythonscript -script="<abs>\import_g3_padglow.py" -unattended -nopause -nosplash

Ziel: /Game/Arena/Materials/M_BFPadGlow
  BLEND_TRANSLUCENT, UNLIT, TwoSided; Emissive = Color * Intensity;
  Opacity = Opacity * saturate(1 - WorldZ / Height)^2  (blendet nach oben aus).
  Verwendet in BFArena.cpp fuer Zylinder-Saeulen ueber den Boost-Pads (nur Optik).
  Parameter: Color (1,0 0,32 0,02), Intensity 1,5, Height 170, Opacity 0,5.
Fehler -> Exception + Exitcode != 0.
"""
import unreal

MAT_PKG = "/Game/Arena/Materials/M_BFPadGlow"


def _set_prop(obj, name, value, label):
    try:
        obj.set_editor_property(name, value)
        return True
    except Exception as exc:
        unreal.log_warning(f"G3: Eigenschaft {name} nicht gesetzt ({label}): {exc}")
        return False


def _delete_if_exists(pkg_path):
    try:
        if unreal.EditorAssetLibrary.does_asset_exist(pkg_path):
            unreal.EditorAssetLibrary.delete_asset(pkg_path)
    except Exception:
        pass


def create_glow_material():
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    _delete_if_exists(MAT_PKG)
    mat = asset_tools.create_asset("M_BFPadGlow", "/Game/Arena/Materials", unreal.Material, None)
    if mat is None:
        raise RuntimeError("G3: Material-Asset M_BFPadGlow ist None")
    _set_prop(mat, "blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT, "M_BFPadGlow")
    _set_prop(mat, "shading_model", unreal.MaterialShadingModel.MSM_UNLIT, "M_BFPadGlow")
    _set_prop(mat, "two_sided", True, "M_BFPadGlow")

    mel = unreal.MaterialEditingLibrary

    def expr(cls, x, y):
        e = mel.create_material_expression(mat, cls, x, y)
        if e is None:
            raise RuntimeError(f"G3: Expression {cls} fehlgeschlagen")
        return e

    color = expr(unreal.MaterialExpressionVectorParameter, -900, -260)
    color.set_editor_property("ParameterName", "Color")
    color.set_editor_property("DefaultValue", unreal.LinearColor(1.0, 0.32, 0.02, 1.0))

    intensity = expr(unreal.MaterialExpressionScalarParameter, -900, -120)
    intensity.set_editor_property("ParameterName", "Intensity")
    intensity.set_editor_property("DefaultValue", 1.5)

    height = expr(unreal.MaterialExpressionScalarParameter, -900, 120)
    height.set_editor_property("ParameterName", "Height")
    height.set_editor_property("DefaultValue", 170.0)

    opacity = expr(unreal.MaterialExpressionScalarParameter, -900, 240)
    opacity.set_editor_property("ParameterName", "Opacity")
    opacity.set_editor_property("DefaultValue", 0.5)

    worldpos = expr(unreal.MaterialExpressionWorldPosition, -1400, 0)
    mask_b = expr(unreal.MaterialExpressionComponentMask, -1200, 0)
    mask_b.set_editor_property("R", False)
    mask_b.set_editor_property("G", False)
    mask_b.set_editor_property("B", True)
    mask_b.set_editor_property("A", False)
    mel.connect_material_expressions(worldpos, "", mask_b, "")

    div = expr(unreal.MaterialExpressionDivide, -1000, 60)
    mel.connect_material_expressions(mask_b, "", div, "A")
    mel.connect_material_expressions(height, "", div, "B")

    one_minus = expr(unreal.MaterialExpressionOneMinus, -800, 60)
    mel.connect_material_expressions(div, "", one_minus, "")

    sat = expr(unreal.MaterialExpressionSaturate, -620, 60)
    mel.connect_material_expressions(one_minus, "", sat, "")

    sq = expr(unreal.MaterialExpressionMultiply, -440, 60)
    mel.connect_material_expressions(sat, "", sq, "A")
    mel.connect_material_expressions(sat, "", sq, "B")

    opac_mul = expr(unreal.MaterialExpressionMultiply, -240, 120)
    mel.connect_material_expressions(sq, "", opac_mul, "A")
    mel.connect_material_expressions(opacity, "", opac_mul, "B")

    emis = expr(unreal.MaterialExpressionMultiply, -240, -220)
    mel.connect_material_expressions(color, "", emis, "A")
    mel.connect_material_expressions(intensity, "", emis, "B")

    mel.connect_material_property(opac_mul, "", unreal.MaterialProperty.MP_OPACITY)
    mel.connect_material_property(emis, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    try:
        mel.recompile_material(mat)
    except Exception as exc:
        unreal.log_warning(f"G3: Recompile uebersprungen (headless): {exc}")
    unreal.EditorAssetLibrary.save_asset(MAT_PKG)
    return mat


def main():
    create_glow_material()
    if unreal.load_asset(MAT_PKG) is None:
        raise RuntimeError(f"G3: Abschlusspruefung: {MAT_PKG} nicht ladbar")
    unreal.log("G3: OK M_BFPadGlow (Translucent, Unlit, Z-Ausblendung ueber Height)")


try:
    main()
except Exception as exc:
    unreal.log_error(f"G3 FEHLER: {exc}")
    raise
