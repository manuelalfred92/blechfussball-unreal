r"""Material M_BFWall fuer Banden, Boden- und Deckenrundung (Sichtbeton).

  UnrealEditor-Cmd.exe "<uproject>" -run=pythonscript -script="<abs>/import_wall.py" -AllowCommandletRendering -unattended -nopause -nosplash

Beton (T_Concrete_*, ambientCG CC0) wird aus der Weltposition von drei Seiten
projiziert: keine Verzerrung auf den Rundungen, keine UVs oder Tangenten noetig.
Schalungsfugen, Ankerloecher und Schmutz am Fuss sind berechnet.
Am Fuss der Bodenrundung liegt die leuchtende Aussenlinie.
Parameter: Color (Vector), LedBoost (Scalar, Nacht heller).
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import field_hlsl  # noqa: E402

MAT = "/Game/Arena/Materials"
TEX = "/Game/Arena/Textures"
mel = unreal.MaterialEditingLibrary

# N = Flaechennormale, b = Gewichte der drei Projektionen, Kachel 330 uu
PROJECT = """
float3 n = normalize(N);
float3 b = pow(abs(n), 4.0);
b /= b.x + b.y + b.z;
float3 q = P / 330.0;
float2 ux = float2(q.y, -q.z), uy = float2(q.x, -q.z), uz = float2(q.x, -q.y);
"""

# rgb = Farbe, a = Rauheit
SURFACE = PROJECT + """
float3 c = Texture2DSample(Tex, TexSampler, ux).rgb * b.x + Texture2DSample(Tex, TexSampler, uy).rgb * b.y + Texture2DSample(Tex, TexSampler, uz).rgb * b.z;
// Grossflaechige Flecken gegen sichtbare Wiederholung
float m = dot(Texture2DSample(Tex, TexSampler, float2(P.x + 0.6 * P.y, P.z * 1.3) / 1900.0).rgb, 0.3333);
float grey = dot(c, 0.3333);
c *= 1.45 * lerp(0.75, 1.25, saturate((m - 0.25) * 2.0));

// Abgewickelte Koordinaten: u entlang der Wand, v als Bogenlaenge nach oben
// (Bodenrundung Radius 256, Deckenrundung Radius 512 ab Z 1536).
float ang = round(atan2(n.y, n.x) / 0.785398) * 0.785398;
float3 t = float3(-sin(ang), cos(ang), 0.0);
float3 s = normalize(cross(n, t));
float u = dot(P, t);
float v = P.z < 256.0 ? 256.0 * acos(clamp(1.0 - P.z / 256.0, -1.0, 1.0)) : 146.1 + min(P.z, 1536.0) + 512.0 * asin(saturate((P.z - 1536.0) / 512.0));
float3 dx = ddx(P), dy = ddy(P);
float wu = max(length(float2(dot(dx, t), dot(dy, t))), 0.01);
float wv = max(length(float2(dot(dx, s), dot(dy, s))), 0.01);

// Schalungstafeln 512 x 201 uu: Fuge 5 uu, je Tafel zwei Ankerloecher
float2 cell = float2(frac(u / 512.0 + 0.5) - 0.5, frac(v / 201.06 + 0.5) - 0.5) * float2(512.0, 201.06);
float ju = saturate((2.5 - abs(cell.x)) / wu + 0.5) * min(1.0, 5.0 / wu);
float jv = saturate((2.5 - abs(cell.y)) / wv + 0.5) * min(1.0, 5.0 / wv);
float joint = max(ju, jv);
float2 h = float2(abs(frac(u / 256.0) - 0.5) * 256.0, (frac(v / 201.06) - 0.5) * 201.06);
float w = max(wu, wv);
float hole = saturate((7.0 - length(h)) / w + 0.5) * min(1.0, 14.0 / w);
float panel = frac(sin(dot(float2(floor(u / 512.0), floor(v / 201.06)), float2(12.99, 78.23))) * 43758.5);
c *= lerp(0.92, 1.08, panel);
c *= 1.0 - 0.62 * joint;
c *= 1.0 - hole * lerp(0.45, 0.8, saturate(h.y / 14.0 + 0.5));
// Schmutz: dunkler Fuss am Rasen, leichte Laeufer unter den Fugen
c *= lerp(0.55 + 0.3 * m, 1.0, smoothstep(0.0, 70.0, v));
c *= 1.0 - 0.12 * saturate(1.0 - (0.5 - cell.y / 201.06) * 2.5) * saturate(m * 2.0);
return float4(c * Tint.rgb, saturate(lerp(0.88, 0.62, grey) + 0.15 * joint));
"""

NORMAL = PROJECT + """
float2 a = UnpackNormalMap(Texture2DSample(Tex, TexSampler, ux)).xy * b.x;
float2 d = UnpackNormalMap(Texture2DSample(Tex, TexSampler, uy)).xy * b.y;
float2 e = UnpackNormalMap(Texture2DSample(Tex, TexSampler, uz)).xy * b.z;
return normalize(n + 0.9 * float3(d.x + e.x, a.x + e.y, a.y + d.y));
"""


# Leuchtende Aussenlinie am Fuss der Bodenrundung: gleiche Lage und Breite wie
# das Ende des Torrahmenbands (BFArena.cpp BuildGoalFrameLedMesh, FootS 50, 60 uu).
# rgb = Teamfarbe mal Helligkeit, a = Deckung. An den Stirnwaenden laeuft die
# Linie erst neben dem Bogen des Torrahmenbands (|y| > 1104) weiter.
LINE = """
float v = 256.0 * acos(clamp(1.0 - P.z / 256.0, -1.0, 1.0));
float wv = max(fwidth(v), 0.01);
float c = saturate((min(80.0, v + wv * 0.5) - max(20.0, v - wv * 0.5)) / wv);
c *= step(0.85, normalize(N).z) * step(P.z, 40.0);
c *= 1.0 - step(4800.0, abs(P.x)) * step(abs(P.y), 1104.0);
float3 led = P.x < 0.0 ? float3(0.10, 0.40, 2.00) : float3(1.80, 0.50, 0.02);
return float4(led * (1.0 + 0.6 * Boost), c);
"""


def main():
    path = f"{MAT}/M_BFWall"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_BFWall", MAT, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("tangent_space_normal", False)

    def expr(cls, x, y, **values):
        node = mel.create_material_expression(mat, cls, x, y)
        for key, value in values.items():
            node.set_editor_property(key, value)
        return node

    def texture(name, kind, y):
        asset = unreal.load_asset(f"{TEX}/{name}")
        if asset is None:
            raise RuntimeError(f"Wand: Textur fehlt: {name}")
        return expr(unreal.MaterialExpressionTextureObject, -900, y, texture=asset, sampler_type=kind)

    out = unreal.CustomMaterialOutputType
    prop = unreal.MaterialProperty
    kind = unreal.MaterialSamplerType
    world = expr(unreal.MaterialExpressionWorldPosition, -900, 0)
    normal = expr(unreal.MaterialExpressionVertexNormalWS, -900, 120)
    tint = expr(unreal.MaterialExpressionVectorParameter, -900, 240, parameter_name="Color", default_value=unreal.LinearColor(1, 1, 1, 1))
    surface = field_hlsl.custom(unreal, mat, SURFACE, {
        "P": (world, ""), "N": (normal, ""), "Tint": (tint, ""),
        "Tex": (texture("T_Concrete_Color", kind.SAMPLERTYPE_COLOR, -200), "")}, out.CMOT_FLOAT4, -500, -100)
    bump = field_hlsl.custom(unreal, mat, NORMAL, {
        "P": (world, ""), "N": (normal, ""),
        "Tex": (texture("T_Concrete_Normal", kind.SAMPLERTYPE_NORMAL, 450), "")}, out.CMOT_FLOAT3, -500, 300)
    boost = expr(unreal.MaterialExpressionScalarParameter, -900, 650, parameter_name="LedBoost", default_value=1.0)
    line = field_hlsl.custom(unreal, mat, LINE, {"P": (world, ""), "N": (normal, ""), "Boost": (boost, "")}, out.CMOT_FLOAT4, -500, 600)

    def channels(node, names, y):
        mask = expr(unreal.MaterialExpressionComponentMask, -250, y, **{c.lower(): c in names for c in "RGBA"})
        if not mel.connect_material_expressions(node, "", mask, ""):
            raise RuntimeError("Wand: Maske nicht verbunden")
        return mask

    line_rgb = channels(line, "RGB", 600)
    line_a = channels(line, "A", 700)
    color = expr(unreal.MaterialExpressionLinearInterpolate, -50, -100)
    glow = expr(unreal.MaterialExpressionMultiply, -50, 650)
    for source, target, pin in ((channels(surface, "RGB", -100), color, "A"), (line_rgb, color, "B"), (line_a, color, "Alpha"),
                                (line_rgb, glow, "A"), (line_a, glow, "B")):
        if not mel.connect_material_expressions(source, "", target, pin):
            raise RuntimeError(f"Wand: Verbindung {pin}")
    mel.connect_material_property(color, "", prop.MP_BASE_COLOR)
    mel.connect_material_property(glow, "", prop.MP_EMISSIVE_COLOR)
    mel.connect_material_property(channels(surface, "A", 50), "", prop.MP_ROUGHNESS)
    mel.connect_material_property(bump, "", prop.MP_NORMAL)
    mel.connect_material_property(expr(unreal.MaterialExpressionConstant, -250, 180, r=0.35), "", prop.MP_SPECULAR)
    mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    unreal.log("WAND IMPORT OK")


try:
    main()
except Exception as exc:
    unreal.log_error(f"WAND FEHLER: {exc}")
    raise
