r"""G3: Masken-Material M_BFNet fuer das Tornetz (bf_goal_net.obj).

Headless-Aufruf (UE 5.9):
  UnrealEditor-Cmd.exe "<uproject>" -run=pythonscript -script="<abs>\import_g3_net.py" -unattended -nopause -nosplash

Ziel: /Game/Arena/Materials/M_BFNet
  BLEND_MASKED, TwoSided, DefaultLit; BaseColor = Color, OpacityMask = Netz.
  Netzmaske ohne Textur (prozedural im Material):
    TexCoord * Tiles -> Frac -> |x-0.5| je Kanal, Maximum m = max(|u-0.5|, |v-0.5|)
    Maske = saturate((m - (0.5 - Thread)) * Sharpness)
    -> 1 an den Zellraendern (Faden), 0 in der Zelle (Loch).
  Parameter: Color (0.80, 0.82, 0.85), Tiles (4.0), Thread (0.06), Sharpness (60),
             Roughness (0.55), Specular (0.35).
  UV des Netzes = Rasterzelle (i, j) aus tools/art/gen_goal_net.py (50 cm); Tiles 4
  ergibt ~12,5-cm-Maschen.
Fehler -> Exception + Exitcode != 0.
"""
import os

import unreal

MAT_PKG = "/Game/Arena/Materials/M_BFNet"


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


def create_net_material():
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    _delete_if_exists(MAT_PKG)
    mat = asset_tools.create_asset("M_BFNet", "/Game/Arena/Materials", unreal.Material, None)
    if mat is None:
        raise RuntimeError("G3: Material-Asset M_BFNet ist None")
    _set_prop(mat, "blend_mode", unreal.BlendMode.BLEND_MASKED, "M_BFNet")
    _set_prop(mat, "two_sided", True, "M_BFNet")
    _set_prop(mat, "opacity_mask_clip_value", 0.5, "M_BFNet")

    mel = unreal.MaterialEditingLibrary

    def expr(cls, x, y):
        e = mel.create_material_expression(mat, cls, x, y)
        if e is None:
            raise RuntimeError(f"G3: Expression {cls} fehlgeschlagen")
        return e

    color = expr(unreal.MaterialExpressionVectorParameter, -200, -420)
    color.set_editor_property("ParameterName", "Color")
    color.set_editor_property("DefaultValue", unreal.LinearColor(0.80, 0.82, 0.85, 1.0))

    tiles = expr(unreal.MaterialExpressionScalarParameter, -1500, 0)
    tiles.set_editor_property("ParameterName", "Tiles")
    tiles.set_editor_property("DefaultValue", 4.0)

    thread = expr(unreal.MaterialExpressionScalarParameter, -1100, 260)
    thread.set_editor_property("ParameterName", "Thread")
    thread.set_editor_property("DefaultValue", 0.06)

    sharp = expr(unreal.MaterialExpressionScalarParameter, -400, 300)
    sharp.set_editor_property("ParameterName", "Sharpness")
    sharp.set_editor_property("DefaultValue", 60.0)

    rough = expr(unreal.MaterialExpressionScalarParameter, -200, 460)
    rough.set_editor_property("ParameterName", "Roughness")
    rough.set_editor_property("DefaultValue", 0.55)

    spec = expr(unreal.MaterialExpressionScalarParameter, -200, 560)
    spec.set_editor_property("ParameterName", "Specular")
    spec.set_editor_property("DefaultValue", 0.35)

    tc = expr(unreal.MaterialExpressionTextureCoordinate, -1500, -140)
    mul_uv = expr(unreal.MaterialExpressionMultiply, -1280, -120)
    mel.connect_material_expressions(tc, "", mul_uv, "A")
    mel.connect_material_expressions(tiles, "", mul_uv, "B")

    frac = expr(unreal.MaterialExpressionFrac, -1080, -120)
    mel.connect_material_expressions(mul_uv, "", frac, "")

    half = expr(unreal.MaterialExpressionConstant, -1080, 20)
    half.set_editor_property("R", 0.5)

    sub = expr(unreal.MaterialExpressionSubtract, -880, -120)
    mel.connect_material_expressions(frac, "", sub, "A")
    mel.connect_material_expressions(half, "", sub, "B")

    absn = expr(unreal.MaterialExpressionAbs, -700, -120)
    mel.connect_material_expressions(sub, "", absn, "")

    mask_r = expr(unreal.MaterialExpressionComponentMask, -520, -180)
    mask_r.set_editor_property("R", True)
    mask_r.set_editor_property("G", False)
    mask_r.set_editor_property("B", False)
    mask_r.set_editor_property("A", False)
    mel.connect_material_expressions(absn, "", mask_r, "")

    mask_g = expr(unreal.MaterialExpressionComponentMask, -520, -50)
    mask_g.set_editor_property("R", False)
    mask_g.set_editor_property("G", True)
    mask_g.set_editor_property("B", False)
    mask_g.set_editor_property("A", False)
    mel.connect_material_expressions(absn, "", mask_g, "")

    mnode = expr(unreal.MaterialExpressionMax, -330, -120)
    mel.connect_material_expressions(mask_r, "", mnode, "A")
    mel.connect_material_expressions(mask_g, "", mnode, "B")

    thr = expr(unreal.MaterialExpressionSubtract, -900, 160)
    mel.connect_material_expressions(half, "", thr, "A")
    mel.connect_material_expressions(thread, "", thr, "B")

    dsub = expr(unreal.MaterialExpressionSubtract, -120, -120)
    mel.connect_material_expressions(mnode, "", dsub, "A")
    mel.connect_material_expressions(thr, "", dsub, "B")

    prod = expr(unreal.MaterialExpressionMultiply, 80, -120)
    mel.connect_material_expressions(dsub, "", prod, "A")
    mel.connect_material_expressions(sharp, "", prod, "B")

    msk = expr(unreal.MaterialExpressionSaturate, 260, -120)
    mel.connect_material_expressions(prod, "", msk, "")

    mel.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    mel.connect_material_property(msk, "", unreal.MaterialProperty.MP_OPACITY_MASK)

    try:
        mel.recompile_material(mat)
    except Exception as exc:
        unreal.log_warning(f"G3: Recompile uebersprungen (headless): {exc}")
    unreal.EditorAssetLibrary.save_asset(MAT_PKG)
    return mat


def main():
    create_net_material()
    if unreal.load_asset(MAT_PKG) is None:
        raise RuntimeError(f"G3: Abschlusspruefung: {MAT_PKG} nicht ladbar")
    unreal.log("G3: OK M_BFNet (Masked, TwoSided, procedurale Netzmaske: Tiles/Thread/Sharpness)")


try:
    main()
except Exception as exc:
    unreal.log_error(f"G3 FEHLER: {exc}")
    raise
