"""Feldzeichnung als HLSL fuer Custom-Knoten (M_BFField und M_BFGrass).

Linien, Torraeume und Maehstreifen werden aus der Weltposition berechnet statt
aus Texturen gelesen: scharf aus der Naehe und in der Ferne durchgehend (die
frueheren 3584x2901-Texturen hatten keine Mipmaps). Kanten werden ueber die
Pixelgroesse am Boden geglaettet. Masse: BFConfig (P13), wie
tools/art/gen_field_mask.ps1; Farben sind die linearen Werte der alten Texturen.
"""

# Eingang P = Weltposition. a = |P.xy|, w = Pixelgroesse am Boden (uu).
_HEAD = """
float2 p = P.xy;
float2 a = abs(p);
float2 w = max(sqrt(ddx(p) * ddx(p) + ddy(p) * ddy(p)), 0.01);
#define BAND(v, lo, hi, f) saturate((min(hi, (v) + (f) * 0.5) - max(lo, (v) - (f) * 0.5)) / (f))
"""

# rgb = Teamfarbe der LED-Linie, a = Deckung
LINES = _HEAD + """
float c = BAND(a.x, -30.0, 30.0, w.x) * BAND(a.y, -4096.0, 4096.0, w.y);
c = max(c, BAND(a.x, 4930.0, 4990.0, w.x) * BAND(a.y, -3936.0, 3936.0, w.y));
c = max(c, BAND(a.x, 4090.0, 4150.0, w.x) * BAND(a.y, -1222.755, 1222.755, w.y));
c = max(c, BAND(a.x, 4120.0, 5120.0, w.x) * BAND(a.y, 1162.755, 1222.755, w.y));
c = max(c, BAND(a.x, 5090.0, 5150.0, w.x) * BAND(a.y, -892.755, 892.755, w.y));
c = max(c, BAND(a.x, -4960.0, 4960.0, w.x) * BAND(a.y, 3906.0, 3966.0, w.y));
float r = length(p);
float wr = max(length(w * p / max(r, 1.0)), 0.01);
c = max(c, BAND(r, 1170.0, 1230.0, wr));
c = max(c, BAND(r, -90.0, 90.0, wr));
float3 led = lerp(float3(0.0097, 0.0319, 1.0), float3(1.0, 0.0395, 0.0030), saturate(p.x / w.x + 0.5));
return float4(led, c);
"""

# rgb = Farbe der Torraumflaeche, a = Deckung
ZONES = _HEAD + """
float c = BAND(a.x, 4120.0, 5120.0, w.x) * BAND(a.y, -1192.755, 1192.755, w.y);
return float4(p.x < 0.0 ? float3(0.0203, 0.0999, 0.4179) : float3(0.5520, 0.1812, 0.0116), c);
"""

# Helle Maehstreifen: 1024 uu breit, ab X = -5120
STRIPES = _HEAD + """
float d = 512.0 - abs(frac((p.x + 4608.0) / 2048.0 + 0.5) - 0.5) * 2048.0;
return saturate(d / w.x + 0.5) * step(a.x, 5120.0) * step(a.y, 4096.0);
"""


def custom(unreal, mat, code, inputs, kind, x, y):
    """Custom-Knoten mit benannten Eingaengen: {Name: (Knoten, Ausgang)}."""
    mel = unreal.MaterialEditingLibrary
    node = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, x, y)
    node.set_editor_property("code", code)
    node.set_editor_property("output_type", kind)
    pins = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    node.set_editor_property("inputs", pins)
    for name, (source, output) in inputs.items():
        if not mel.connect_material_expressions(source, output, node, name):
            raise RuntimeError(f"Custom-Knoten: Verbindung {output} -> {name}")
    return node
