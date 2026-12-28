r"""Waehlbare Autos: GLB -> UE-taugliche Teile + Team-Texturen + BFCarCatalog.h.

Aufruf (Blender 5.x):
  blender --background --factory-startup --python tools/art/convert_cars.py

Eingabe:  tools/art/cars_src/<id>.glb   (Lizenzen: CREDITS.md)
Ausgabe:  tools/art/out/cars/<id>/SM_<id>_{body,wheel_FL,...}.glb
          tools/art/out/cars/<id>/T_<id>_{blue,orange}.png
          Source/Blechfussball/BFCarCatalog.h

Masse in uu: Karosserie mit X vorn, Ursprung Fahrzeugmitte auf Bodenhoehe;
Raeder um ihr Achsenmittel zentriert. Laenge 130, Karosserie bis 20 % breiter
(Richtung Octane-Hitbox 86,7), Raeder unverzerrt. Dreiecksbudget ~9000.
"""
import json
import math
import os

import bpy
import numpy as np
from mathutils import Matrix

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "cars_src")
OUT = os.path.join(HERE, "out", "cars")
HEADER = os.path.join(HERE, "..", "..", "Source", "Blechfussball", "BFCarCatalog.h")

TEAMS = {"blue": (0.015, 0.16, 0.80), "orange": (0.90, 0.24, 0.006)}

# id, Anzeigename, Lack-Regel: None = Hauptfarbe der Karosserietextur (und
# Material "Paint") wird Teamfarbe; sonst je Material (Farbton, Toleranz,
# Mindestsaettigung) im HSV der Textur.
CARS = [
    ("turquesa", "Turquesa", None),
    ("pudim", "Pudim", None),
    ("hatchback", "Hatchback", {"citybits_texture": (0.0, 0.05, 0.55)}),
    ("faisca", "Faisca", None),
    ("itatiaia", "Itatiaia", {"Body": (0.135, 0.05, 0.5)}),
    ("vibora", "Vibora", None),
    ("kompakt", "Kompakt GT", {"body": (0.105, 0.06, 0.45), "windows": (0.11, 0.07, 0.07)}),
    ("transporter", "Transporter", {"zuk": (0.56, 0.11, 0.18)}),
]


def tris(objs):
    return sum(len(p.vertices) - 2 for o in objs for p in o.data.polygons)


def points(objs):
    return [v.co for o in objs for v in o.data.vertices]


def bounds(objs):
    pts = points(objs)
    return ([min(p[i] for p in pts) for i in range(3)], [max(p[i] for p in pts) for i in range(3)])


def center(objs):
    lo, hi = bounds(objs)
    return [(a + b) / 2 for a, b in zip(lo, hi)]


def join(objs, name):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    if len(objs) > 1:
        bpy.ops.object.join()
    objs[0].name = name
    objs[0].data.name = name
    return objs[0]


def load(car_id):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=os.path.join(SRC, car_id + ".glb"))
    meshes = [o for o in bpy.context.scene.objects if o.type == "MESH" and "shadow" not in o.name.lower()]
    world = {o: o.matrix_world.copy() for o in meshes}
    for o in meshes:
        o.parent = None
        o.data = o.data.copy()
        o.data.transform(world[o])
        o.matrix_world = Matrix.Identity(4)
    for o in list(bpy.context.scene.objects):
        if o not in meshes:
            bpy.data.objects.remove(o)
    wheels = [o for o in meshes if "wheel" in o.name.lower()]
    body = [o for o in meshes if o not in wheels]
    if len(wheels) != 4:
        raise RuntimeError(f"{car_id}: {len(wheels)} Raeder statt 4")
    return body, wheels


def normalize(body, wheels, max_stretch):
    """Front nach +X, Laenge 130 uu, Ursprung Mitte/Boden, Karosserie verbreitern."""
    names = [w.name.lower() for w in wheels]
    front = [w for w, n in zip(wheels, names) if "front" in n or n.endswith(("_fl", "_fr"))]
    if len(front) == 2:
        rear = [w for w in wheels if w not in front]
        f, r = center(front), center(rear)
        angle = math.atan2(f[1] - r[1], f[0] - r[0])
        angle = round(angle / (math.pi / 2)) * (math.pi / 2)
        for o in body + wheels:
            o.data.transform(Matrix.Rotation(-angle, 4, "Z"))
    lo, hi = bounds(body + wheels)
    s = 130.0 / (hi[0] - lo[0])
    move = Matrix.Scale(s, 4) @ Matrix.Translation((-(lo[0] + hi[0]) / 2, -(lo[1] + hi[1]) / 2, -lo[2]))
    for o in body + wheels:
        o.data.transform(move)
    lo, hi = bounds(body + wheels)
    stretch = max(1.0, min(max_stretch, 86.7 / (hi[1] - lo[1])))
    # kompakt/transporter sind im Quellmodell schon um 20 % verbreitert.
    for o in body:
        o.data.transform(Matrix.Diagonal((1, stretch, 1, 1)))
    for o in wheels:
        o.data.transform(Matrix.Translation((0, center([o])[1] * (stretch - 1), 0)))
    # Namen nach Lage: +X vorn, +Y links.
    placed = {}
    for o in wheels:
        c = center([o])
        placed["wheel_" + ("F" if c[0] > 0 else "R") + ("L" if c[1] > 0 else "R")] = o
    if len(placed) != 4:
        raise RuntimeError("Radlage nicht eindeutig: " + str(list(placed)))
    for n, o in placed.items():
        o.name = n + "_tmp"
    for n, o in placed.items():
        o.name = n
        o.data.name = n
    return placed, stretch


def decimate(objs, budget=9000):
    before = tris(objs)
    if before <= budget * 1.15:
        return
    for o in objs:
        mod = o.modifiers.new("d", "DECIMATE")
        mod.ratio = budget / before
        bpy.context.view_layer.objects.active = o
        bpy.ops.object.modifier_apply(modifier=mod.name)


def atlas_uvs(objs):
    for o in objs:
        src = o.data.uv_layers.active
        if src is None:
            src = o.data.uv_layers.new(name="src")
        src.name = "src"
        for layer in list(o.data.uv_layers):
            if layer.name != "src":
                o.data.uv_layers.remove(layer)
        o.data.uv_layers.new(name="atlas")
        o.data.uv_layers["atlas"].active = True
        o.data.uv_layers["src"].active_render = True
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.004)
    bpy.ops.object.mode_set(mode="OBJECT")


def material_source(mat):
    """(Bild, Farbfaktor) des Ausgangsmaterials."""
    bsdf = next((n for n in mat.node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None)
    if bsdf is None:
        tex = next((n for n in mat.node_tree.nodes if n.type == "TEX_IMAGE"), None)
        return (tex.image if tex else None), (0.5, 0.5, 0.5, 1.0)
    inp = bsdf.inputs["Base Color"]
    if not inp.is_linked:
        return None, tuple(inp.default_value)
    stack = [inp.links[0].from_node]
    while stack:
        node = stack.pop()
        if node.type == "TEX_IMAGE":
            return node.image, (1.0, 1.0, 1.0, 1.0)
        stack += [l.from_node for i in node.inputs for l in i.links]
    return None, (0.5, 0.5, 0.5, 1.0)


def dominant_color(objs, name, image):
    """Flaechenmaessig haeufigste Texturfarbe (sRGB) eines Materials an der Karosserie."""
    w, h = image.size
    px = np.array(image.pixels[:], dtype=np.float32).reshape(h, w, 4)
    bins = {}
    for o in objs:
        if o.name.startswith("wheel"):
            continue
        uv = o.data.uv_layers["src"].data
        for p in o.data.polygons:
            if o.data.materials[p.material_index].name != name:
                continue
            u = sum(uv[i].uv[0] for i in p.loop_indices) / p.loop_total % 1.0
            v = sum(uv[i].uv[1] for i in p.loop_indices) / p.loop_total % 1.0
            c = px[min(int(v * h), h - 1), min(int(u * w), w - 1), :3]
            entry = bins.setdefault(tuple((c * 12).astype(int)), [0.0, c * 0.0])
            entry[0] += p.area
            entry[1] += c * p.area
    area, total = max(bins.values(), key=lambda e: e[0])
    return tuple(float(x) for x in total / area)


def build_bake_material(mat, image, color, team, rule, is_paint, target, main_color=None):
    nt = mat.node_tree
    nt.nodes.clear()
    new = nt.nodes.new

    def math_node(op, a, b=None):
        n = new("ShaderNodeMath")
        n.operation = op
        for i, v in enumerate((a, b)):
            if v is None:
                continue
            if isinstance(v, (int, float)):
                n.inputs[i].default_value = v
            else:
                nt.links.new(v, n.inputs[i])
        return n.outputs[0]

    def mix(fac, a, b):
        n = new("ShaderNodeMix")
        n.data_type = "RGBA"
        nt.links.new(fac, n.inputs[0])
        for sock, v in ((n.inputs[6], a), (n.inputs[7], b)):
            if isinstance(v, tuple):
                sock.default_value = v
            else:
                nt.links.new(v, sock)
        return n.outputs[2]

    if is_paint:
        rgb = new("ShaderNodeRGB")
        rgb.outputs[0].default_value = (*team, 1.0)
        base = rgb.outputs[0]
    elif image:
        uv = new("ShaderNodeUVMap")
        uv.uv_map = "src"
        tex = new("ShaderNodeTexImage")
        tex.image = image
        nt.links.new(uv.outputs[0], tex.inputs[0])
        base = tex.outputs["Color"]
        if main_color:
            # Abstand zur Hauptfarbe im sRGB-Raum.
            gamma = new("ShaderNodeGamma")
            nt.links.new(base, gamma.inputs["Color"])
            gamma.inputs["Gamma"].default_value = 1.0 / 2.2
            dist = new("ShaderNodeVectorMath")
            dist.operation = "DISTANCE"
            nt.links.new(gamma.outputs[0], dist.inputs[0])
            dist.inputs[1].default_value = main_color
            base = mix(math_node("LESS_THAN", dist.outputs["Value"], 0.16), base, (*team, 1.0))
        if rule:
            hue, tol, min_sat = rule
            hsv = new("ShaderNodeSeparateColor")
            hsv.mode = "HSV"
            nt.links.new(tex.outputs["Color"], hsv.inputs[0])
            h, s, v = hsv.outputs
            dist = math_node("ABSOLUTE", math_node("SUBTRACT", h, hue))
            dist = math_node("MINIMUM", dist, math_node("SUBTRACT", 1.0, dist))
            mask = math_node("MULTIPLY", math_node("LESS_THAN", dist, tol), math_node("GREATER_THAN", s, min_sat))
            mask = math_node("MULTIPLY", mask, math_node("GREATER_THAN", v, 0.12))
            shade = math_node("MINIMUM", math_node("MULTIPLY", v, 1.6), 1.0)
            scale = new("ShaderNodeVectorMath")
            scale.operation = "SCALE"
            scale.inputs[0].default_value = team
            nt.links.new(shade, scale.inputs["Scale"])
            base = mix(mask, base, scale.outputs[0])
    else:
        rgb = new("ShaderNodeRGB")
        rgb.outputs[0].default_value = (color[0], color[1], color[2], 1.0)
        base = rgb.outputs[0]

    # Gebackenes Licht (Material im Spiel ist Unlit): Sonne von oben + AO.
    geo = new("ShaderNodeNewGeometry")
    dot = new("ShaderNodeVectorMath")
    dot.operation = "DOT_PRODUCT"
    nt.links.new(geo.outputs["Normal"], dot.inputs[0])
    dot.inputs[1].default_value = (0.35, 0.25, 0.90)
    light = math_node("ADD", 0.45, math_node("MULTIPLY", math_node("MAXIMUM", dot.outputs["Value"], 0.0), 0.55))
    ao = new("ShaderNodeAmbientOcclusion")
    ao.inputs["Distance"].default_value = 9.0
    light = math_node("MULTIPLY", light, math_node("ADD", 0.35, math_node("MULTIPLY", ao.outputs["AO"], 0.65)))
    lit = new("ShaderNodeVectorMath")
    lit.operation = "SCALE"
    nt.links.new(base, lit.inputs[0])
    nt.links.new(light, lit.inputs["Scale"])
    emit = new("ShaderNodeEmission")
    nt.links.new(lit.outputs[0], emit.inputs["Color"])
    out = new("ShaderNodeOutputMaterial")
    nt.links.new(emit.outputs[0], out.inputs["Surface"])
    t = new("ShaderNodeTexImage")
    t.image = target
    uv2 = new("ShaderNodeUVMap")
    uv2.uv_map = "atlas"
    nt.links.new(uv2.outputs[0], t.inputs[0])
    nt.nodes.active = t


def bake(car_id, objs, rules, out_dir):
    mats = {}
    for o in objs:
        for m in o.data.materials:
            if m.name not in mats:
                mats[m.name] = (m, *material_source(m))
    main = {}
    if rules is None or car_id == "itatiaia":  # dunkle Karosserie + gelbes Dekor
        for name, (mat, image, color) in mats.items():
            if image and name in ("Body", "citybits_texture"):
                main[name] = dominant_color(objs, name, image)
                print("MAIN", car_id, name, [round(v, 2) for v in main[name]])
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.samples = 24
    for team_name, team in TEAMS.items():
        target = bpy.data.images.new(f"T_{car_id}_{team_name}", 1024, 1024, alpha=False)
        for name, (mat, image, color) in mats.items():
            is_paint = name.startswith("Paint")
            if name.startswith("Glass"):
                image, color = None, (0.012, 0.022, 0.035, 1.0)
            build_bake_material(mat, image, color, team, (rules or {}).get(name), is_paint, target, main.get(name))
        bpy.ops.object.select_all(action="DESELECT")
        for o in objs:
            o.select_set(True)
        bpy.context.view_layer.objects.active = objs[0]
        bpy.ops.object.bake(type="EMIT", margin=6, use_clear=True)
        target.filepath_raw = os.path.join(out_dir, target.name + ".png")
        target.file_format = "PNG"
        target.save()


def export_part(obj, car_id, part, offset, out_dir):
    """Ein Teil als eigenes GLB (Meter, um offset zentriert, nur Atlas-UV)."""
    mesh = obj.data.copy()
    mesh.transform(Matrix.Scale(0.01, 4) @ Matrix.Translation([-v for v in offset]))
    mesh.uv_layers.remove(mesh.uv_layers["src"])
    mesh.materials.clear()
    tmp = bpy.data.objects.new(f"SM_{car_id}_{part}", mesh)
    mesh.name = tmp.name
    bpy.context.scene.collection.objects.link(tmp)
    bpy.ops.object.select_all(action="DESELECT")
    tmp.select_set(True)
    bpy.ops.export_scene.gltf(filepath=os.path.join(out_dir, tmp.name + ".glb"), export_format="GLB",
                              use_selection=True, export_materials="NONE")
    bpy.data.objects.remove(tmp)


def main():
    catalog = []
    for car_id, title, rules in CARS:
        out_dir = os.path.join(OUT, car_id)
        os.makedirs(out_dir, exist_ok=True)
        body, wheels = load(car_id)
        placed, stretch = normalize(body, wheels, 1.0 if car_id in ("kompakt", "transporter") else 1.2)
        body = [join(body, "body")]
        allo = body + list(placed.values())
        decimate(allo)
        atlas_uvs(allo)
        bake(car_id, allo, rules, out_dir)
        lo, hi = bounds(allo)
        entry = {"id": car_id, "title": title, "wheels": [], "roof": hi[2],
                 "size": [round(b - a, 1) for a, b in zip(lo, hi)], "tris": tris(allo), "stretch": round(stretch, 2)}
        export_part(body[0], car_id, "body", (0, 0, 0), out_dir)
        radius = []
        for n in ("wheel_FL", "wheel_FR", "wheel_RL", "wheel_RR"):
            c = center([placed[n]])
            wlo, whi = bounds([placed[n]])
            radius.append((whi[2] - wlo[2]) / 2)
            entry["wheels"].append(c)
            export_part(placed[n], car_id, n, c, out_dir)
        entry["radius"] = sum(radius) / 4
        catalog.append(entry)
        print("CAR " + json.dumps({k: entry[k] for k in ("id", "size", "tris", "stretch", "radius")}))

    lines = [
        "// Erzeugt von tools/art/convert_cars.py - nicht von Hand aendern.",
        "#pragma once",
        "#include \"CoreMinimal.h\"",
        "",
        "// Waehlbare Sichtmodelle (nur Optik, Hitbox und Physik bleiben gleich).",
        "// Index 0 ist das bisherige Standard-Auto, 1.. die Eintraege unten.",
        "// Masse in uu: X vorn, Y rechts, Z ueber dem Boden.",
        "struct FBFCarModel",
        "{",
        "\tconst TCHAR* Id;",
        "\tconst TCHAR* Title;",
        "\tfloat WheelX[4]; // FL, FR, RL, RR",
        "\tfloat WheelY[4];",
        "\tfloat WheelZ[4];",
        "\tfloat WheelRadius;",
        "\tfloat RoofZ;",
        "};",
        "",
        f"constexpr int32 BFCarModelCount = {len(catalog) + 1}; // inkl. Standard",
        "inline const FBFCarModel* BFGetCarModel(int32 Index)",
        "{",
        "\tstatic const FBFCarModel Models[] = {",
    ]

    def arr(values):
        return "{" + ", ".join(f"{v:.3f}f" for v in values) + "}"

    for e in catalog:
        w = e["wheels"]
        lines.append(f"\t\t{{TEXT(\"{e['id']}\"), TEXT(\"{e['title']}\"), {arr([c[0] for c in w])}, "
                     f"{arr([-c[1] for c in w])}, {arr([c[2] for c in w])}, {e['radius']:.3f}f, {e['roof']:.3f}f}},")
    lines += [
        "\t};",
        "\treturn (Index >= 1 && Index < BFCarModelCount) ? &Models[Index - 1] : nullptr;",
        "}",
        "inline int32 BFClampCarModel(int32 Index) { return (Index >= 0 && Index < BFCarModelCount) ? Index : 0; }",
        "inline FString BFCarModelTitle(int32 Index)",
        "{",
        "\tconst FBFCarModel* M = BFGetCarModel(Index);",
        "\treturn M ? FString(M->Title) : FString(TEXT(\"Standard\"));",
        "}",
        "",
    ]
    with open(HEADER, "w", encoding="ascii", newline="\r\n") as fh:
        fh.write("\n".join(lines))
    print("OK", len(catalog))


main()
