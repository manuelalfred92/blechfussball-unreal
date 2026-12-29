r"""Waehlbare Autos: GLB -> UE-taugliche Teile + Team-Texturen + BFCarCatalog.h.

Aufruf (Blender 5.x):
  blender --background --factory-startup --python tools/art/convert_cars.py [-- <id> ... | -- katalog]
  (ids = nur diese Autos, Katalog bleibt; katalog = nur BFCarCatalog.h neu schreiben)

Eingabe:  tools/art/cars_src/<id>.glb   (Lizenzen: CREDITS.md)
Ausgabe:  tools/art/out/cars/<id>/SM_<id>_{body,wheel_FL,...}.glb
          tools/art/out/cars/<id>/T_<id>_{blue,orange}.png  Grundfarbe ohne Licht (sRGB)
          tools/art/out/cars/<id>/T_<id>_orm.png  R=AO G=Rauheit B=Metall A=Leuchten (linear)
          tools/art/out/cars/<id>/T_<id>_n.png    Normalmap, runde Kanten (OpenGL, +Y)
          Source/Blechfussball/BFCarCatalog.h

Masse in uu: Karosserie mit X vorn, Ursprung Fahrzeugmitte auf Bodenhoehe;
Raeder um ihr Achsenmittel zentriert. Laenge 130, Karosserie bis 20 % breiter
(Richtung Octane-Hitbox 86,7), Raeder unverzerrt. Dreiecksbudget ~9000.
"""
import json
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "cars_src")
OUT = os.path.join(HERE, "out", "cars")
HEADER = os.path.join(HERE, "..", "..", "Source", "Blechfussball", "BFCarCatalog.h")

SIZE = 2048
BEVEL = 0.9  # uu, Radius der gebackenen Kantenrundung

TEAMS = {"blue": (0.02, 0.24, 1.0), "orange": (1.0, 0.29, 0.008)}

# id, Anzeigename, Lack-Regel: None = Hauptfarbe der Karosserietextur (und
# Material "Paint") wird Teamfarbe; sonst je Material (Farbton, Toleranz,
# Mindestsaettigung, Helligkeitsfaktor) im HSV der Textur.
CARS = [
    ("turquesa", "Turquesa", None),
    ("pudim", "Pudim", None),
    ("hatchback", "Hatchback", {"citybits_texture": (0.0, 0.05, 0.55, 1.6)}),
    ("faisca", "Faisca", None),
    ("itatiaia", "Itatiaia", {"Body": (0.135, 0.05, 0.5, 1.6)}),
    ("vibora", "Vibora", None),
    ("kompakt", "Kompakt GT", {"body": (0.105, 0.06, 0.45, 2.6), "windows": (0.11, 0.05, 0.45, 2.6)}),
    ("transporter", "Transporter", {"zuk": (0.55, 0.14, 0.12, 4.5)}),
]


# Standard-Auto (Index 0): Quelle ist bf_car_user.obj + bf_car_stylized_*.png
# (convert_car_stylized.py). Zielmasse wie bisher im Spiel (rl_nah).
STANDARD = ("standard", "Standard", None)
STANDARD_SIZE = (120.507, 86.699, 57.095)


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


def load_standard():
    """OBJ ist rechtshaendig (X vorn, Z hoch): unveraendert lesen, der glTF-Import spiegelt korrekt."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    art = os.path.join(HERE, "out")
    bpy.ops.wm.obj_import(filepath=os.path.join(art, "bf_car_user.obj"), forward_axis="Y", up_axis="Z",
                          use_split_groups=True, use_split_objects=False)
    images = {k: bpy.data.images.load(os.path.join(art, f"bf_car_stylized_{k}.png")) for k in ("body", "wheels_left", "wheels_right")}
    mats = {}
    for key, image in images.items():
        m = bpy.data.materials.new("std_" + key)
        m.use_nodes = True
        tex = m.node_tree.nodes.new("ShaderNodeTexImage")
        tex.image = image
        bsdf = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
        m.node_tree.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
        mats[key] = m
    body, wheels = [], []
    for o in [o for o in bpy.context.scene.objects if o.type == "MESH"]:
        o.data.transform(o.matrix_world)
        o.matrix_world = Matrix.Identity(4)
        source = o.data.materials[0].name.split(".")[0]
        key = "body" if source == "body" else ("wheels_left" if source in ("wheel_FL", "wheel_RL") else "wheels_right")
        o.name = source
        o.data.materials.clear()
        o.data.materials.append(mats[key])
        for d in o.data.uv_layers.active.data:
            d.uv[1] = 1.0 - d.uv[1]  # glTF-V zaehlt von oben
        (body if key == "body" else wheels).append(o)
    if len(wheels) != 4 or len(body) != 1:
        raise RuntimeError(f"standard: {len(body)} Karosserie, {len(wheels)} Raeder")
    # Wie bisher pro Achse in die Hitbox eingepasst; Raeder bleiben rund (Hoehenmassstab).
    lo, hi = bounds(body + wheels)
    scale = [STANDARD_SIZE[i] / (hi[i] - lo[i]) for i in range(3)]
    move = Matrix.Translation((-(lo[0] + hi[0]) / 2, -(lo[1] + hi[1]) / 2, -lo[2]))
    placed = {}
    for o in body + wheels:
        o.data.transform(move)
        if o in wheels:
            c = Vector(center([o]))
            goal = Vector([c[i] * scale[i] for i in range(3)])
            size = Matrix.Diagonal((scale[2], scale[1], scale[2], 1))
            o.data.transform(Matrix.Translation(goal) @ size @ Matrix.Translation(-c))
            placed["wheel_" + ("F" if goal[0] > 0 else "R") + ("L" if goal[1] > 0 else "R")] = o
        else:
            o.data.transform(Matrix.Diagonal((*scale, 1)))
    for n, o in placed.items():
        o.name = n + "_tmp"
    for n, o in placed.items():
        o.name = o.data.name = n
    return body, placed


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


def cull_hidden(body, rays=160):
    """Von aussen nie sichtbare Flaechen (Innenraum, Blech-Innenseiten) entfernen.

    Scheiben sind undurchsichtig; so gehoert die Atlasflaeche der Aussenhaut.
    Raeder zaehlen nicht als Verdeckung, damit die Radkaesten erhalten bleiben.
    """
    me = body.data
    tree = BVHTree.FromPolygons([v.co for v in me.vertices], [tuple(p.vertices) for p in me.polygons])
    golden = math.pi * (3.0 - math.sqrt(5.0))
    dirs = []
    for i in range(rays):
        z = 1.0 - 2.0 * (i + 0.5) / rays
        r = math.sqrt(1.0 - z * z)
        dirs.append(Vector((r * math.cos(golden * i), r * math.sin(golden * i), z)))
    hidden = []
    for p in me.polygons:
        c = p.center
        samples = [c] + [c.lerp(me.vertices[v].co, 0.85) for v in p.vertices]
        if not any(tree.ray_cast(s + d * 0.02, d)[0] is None for s in samples for d in dirs):
            hidden.append(p.index)
    for p in me.polygons:
        p.select = False
    for e in me.edges:
        e.select = False
    for v in me.vertices:
        v.select = False
    for i in hidden:
        me.polygons[i].select = True
    bpy.context.view_layer.objects.active = body
    bpy.ops.object.select_all(action="DESELECT")
    body.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_mode(type="FACE")
    bpy.ops.mesh.delete(type="FACE")
    bpy.ops.object.mode_set(mode="OBJECT")
    return len(hidden)


def triangulate(objs):
    """Vor dem Backen, damit Normalmap und Export dieselben Dreiecke nutzen."""
    for o in objs:
        mod = o.modifiers.new("t", "TRIANGULATE")
        mod.keep_custom_normals = True
        bpy.context.view_layer.objects.active = o
        bpy.ops.object.modifier_apply(modifier=mod.name)


def split_wheel_materials(wheels):
    """Eigene Materialkopien fuer Raeder: ihr AO darf die Karosserie nicht sehen (sie drehen)."""
    copies = {}
    for o in wheels:
        for i, m in enumerate(o.data.materials):
            if m.name not in copies:
                copies[m.name] = m.copy()
                copies[m.name].name = "wheel:" + m.name
            o.data.materials[i] = copies[m.name]


def atlas_overlap(objs, n=1024):
    """Anteil der Atlas-Pixelmitten, die mehr als ein Dreieck belegt."""
    count = np.zeros((n, n), dtype=np.int32)
    for o in objs:
        uv = o.data.uv_layers["atlas"].data
        for p in o.data.polygons:
            a, b, c = (np.array(uv[i].uv[:]) * n - 0.5 for i in p.loop_indices)
            det = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])
            if abs(det) < 1e-9:
                continue
            lo = np.maximum(np.ceil(np.minimum(np.minimum(a, b), c)).astype(int), 0)
            hi = np.minimum(np.floor(np.maximum(np.maximum(a, b), c)).astype(int), n - 1)
            if (hi < lo).any():
                continue
            x, y = np.meshgrid(np.arange(lo[0], hi[0] + 1), np.arange(lo[1], hi[1] + 1))
            u = ((x - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (y - a[1])) / det
            v = ((b[0] - a[0]) * (y - a[1]) - (x - a[0]) * (b[1] - a[1])) / det
            count[lo[1]:hi[1] + 1, lo[0]:hi[0] + 1] += (u > 1e-6) & (v > 1e-6) & (u + v < 1 - 1e-6)
    return float((count > 1).sum()) / max(1, int((count > 0).sum()))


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
    # correct_aspect wuerde nicht quadratische Quelltexturen einrechnen: Inseln
    # verschiedener Materialien ueberlappten dann im gemeinsamen Atlas.
    bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.004, correct_aspect=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    overlap = atlas_overlap(objs)
    print("OVERLAP %.4f" % overlap)
    if overlap > 0.002:
        raise RuntimeError(f"Atlas ueberlappt: {overlap:.2%}")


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


# Oberflaeche je Materialname: (Rauheit, Metall). Lack wird separat maskiert.
PAINT_SURFACE = (0.30, 0.15)
GLASS = (0.012, 0.022, 0.035, 1.0)
SURFACES = [
    (("glass", "windows"), (0.06, 0.0)),
    (("chrome", "titanium", "rim"), (0.22, 0.9)),
    (("light", "lamps"), (0.12, 0.0)),
    (("tire", "headliner", "seat", "housing"), (0.85, 0.0)),
    (("black",), (0.6, 0.0)),
    (("plate",), (0.45, 0.0)),
]


def surface(name):
    low = name.lower()
    for keys, value in SURFACES:
        if any(k in low for k in keys):
            return value
    return None


class Nodes:
    """Kleine Helfer fuer die Bake-Materialien."""

    def __init__(self, mat):
        self.nt = mat.node_tree
        self.nt.nodes.clear()

    def new(self, kind):
        return self.nt.nodes.new(kind)

    def put(self, sock, v):
        if hasattr(v, "is_output"):
            self.nt.links.new(v, sock)
        else:
            sock.default_value = v

    def math(self, op, a, b=0.0, c=None):
        n = self.new("ShaderNodeMath")
        n.operation = op
        for i, v in enumerate((a, b, c)):
            if v is not None:
                self.put(n.inputs[i], v)
        return n.outputs[0]

    def step(self, v, lo, hi):
        """Weiche Kante: 0 bei lo, 1 bei hi (lo > hi kehrt um)."""
        n = self.new("ShaderNodeMapRange")
        n.interpolation_type = "SMOOTHSTEP"
        swap = lo > hi
        self.put(n.inputs["Value"], v)
        n.inputs["From Min"].default_value = min(lo, hi)
        n.inputs["From Max"].default_value = max(lo, hi)
        n.inputs["To Min"].default_value = 1.0 if swap else 0.0
        n.inputs["To Max"].default_value = 0.0 if swap else 1.0
        return n.outputs[0]

    def mix(self, fac, a, b):
        n = self.new("ShaderNodeMix")
        n.data_type = "RGBA"
        for sock, v in ((n.inputs[0], fac), (n.inputs[6], a), (n.inputs[7], b)):
            self.put(sock, v)
        return n.outputs[2]

    def lerp(self, fac, a, b):
        n = self.new("ShaderNodeMix")
        for sock, v in ((n.inputs[0], fac), (n.inputs[2], a), (n.inputs[3], b)):
            self.put(sock, v)
        return n.outputs[0]


def build_bake_material(mat, image, color, team, rule, target, mode, main_color=None):
    """mode: base | orm | glow | normal. Gemeinsame Masken fuer alle Durchgaenge."""
    g = Nodes(mat)
    name = mat.name.split(":")[-1]
    is_wheel = mat.name.startswith("wheel:")
    surf = surface(name)
    paint = 1.0 if name.startswith("Paint") else 0.0
    value = max(color[:3])
    sat = 0.0
    glass = 0.0
    lamp = 1.0 if any(k in name.lower() for k in ("light", "lamps")) else 0.0
    if image:
        uv = g.new("ShaderNodeUVMap")
        uv.uv_map = "src"
        tex = g.new("ShaderNodeTexImage")
        tex.image = image
        tex.interpolation = "Cubic"  # kleine Quelltexturen (256 px) ohne Treppen
        g.nt.links.new(uv.outputs[0], tex.inputs[0])
        base = tex.outputs["Color"]
        hsv = g.new("ShaderNodeSeparateColor")
        hsv.mode = "HSV"
        g.nt.links.new(base, hsv.inputs[0])
        hue, sat, value = hsv.outputs
        shade = 1.0
        if main_color:
            # Abstand zur Hauptfarbe im sRGB-Raum.
            gamma = g.new("ShaderNodeGamma")
            g.put(gamma.inputs["Color"], base)
            gamma.inputs["Gamma"].default_value = 1.0 / 2.2
            dist = g.new("ShaderNodeVectorMath")
            dist.operation = "DISTANCE"
            g.put(dist.inputs[0], gamma.outputs[0])
            dist.inputs[1].default_value = main_color
            paint = g.step(dist.outputs["Value"], 0.19, 0.13)
        if rule:
            want, tol, min_sat, gain = rule
            d = g.math("ABSOLUTE", g.math("SUBTRACT", hue, want))
            d = g.math("MINIMUM", d, g.math("SUBTRACT", 1.0, d))
            mask = g.math("MULTIPLY", g.step(d, tol * 1.1, tol * 0.9), g.step(sat, min_sat * 0.9, min_sat * 1.1))
            mask = g.math("MULTIPLY", mask, g.step(value, 0.02, 0.05))
            shade = g.math("MINIMUM", g.math("MULTIPLY", value, gain), 1.0)
            if main_color:
                shade = g.lerp(mask, 1.0, shade)
            paint = g.math("MAXIMUM", paint, mask)
        if name.startswith("std_"):
            # Gemaltes Licht ausgleichen (eine Seite war fast schwarz): Helligkeit
            # von Tuerkis und Orange stauchen, abgedunkeltes Orange war dunkelrot.
            def near(want, tol):
                return g.step(g.math("ABSOLUTE", g.math("SUBTRACT", hue, want)), tol, tol * 0.7)
            def flat(rgb, gain, power):
                n = g.new("ShaderNodeVectorMath")
                n.operation = "SCALE"
                n.inputs[0].default_value = rgb
                g.put(n.inputs["Scale"], g.math("MINIMUM", g.math("MULTIPLY", g.math("POWER", value, power), gain), 1.15))
                return n.outputs[0]
            axes = g.new("ShaderNodeSeparateXYZ")
            g.put(axes.inputs[0], g.new("ShaderNodeNewGeometry").outputs["Position"])
            high = g.step(axes.outputs[2], 30.0, 32.0)  # Fensterhoehe: Dunkles ist Glas, darunter Lack im Schatten
            visible = g.lerp(high, g.step(value, 0.001, 0.003), g.step(value, 0.012, 0.022))
            colored = g.math("MULTIPLY", g.step(sat, 0.45, 0.65), visible)
            teal = g.math("MULTIPLY", colored, near(0.54, 0.15))
            wrap = g.math("SUBTRACT", hue, g.step(hue, 0.9, 0.91))
            warm = g.math("MULTIPLY", colored, g.step(g.math("ABSOLUTE", g.math("SUBTRACT", wrap, 0.03)), 0.085, 0.065))
            red = 0.0
            for spot in ((0.683, 0.780), (0.758, 0.510)):  # Rueckleuchten in der Quelltextur
                d = g.new("ShaderNodeVectorMath")
                d.operation = "DISTANCE"
                g.put(d.inputs[0], uv.outputs[0])
                d.inputs[1].default_value = (*spot, 0.0)
                red = g.math("MAXIMUM", red, g.step(d.outputs["Value"], 0.0185, 0.0170))
            warm = g.math("MULTIPLY", warm, g.math("SUBTRACT", 1.0, red))
            if is_wheel:
                base = g.mix(teal, base, flat(team, 1.35, 0.3))  # Felge = Teamfarbe
            else:
                base = g.mix(teal, base, flat((0.02, 0.36, 0.36), 1.35, 0.3))
                base = g.mix(warm, base, flat((0.85, 0.20, 0.015), 1.2, 0.3))
                lamp = g.math("MULTIPLY", red, g.step(sat, 0.5, 0.7))
                glass = g.math("MULTIPLY", g.step(value, 0.014, 0.008), high)
        if name == "citybits_texture" and not is_wheel:
            # Farbpalette: Scheiben = warmes Grau, Leuchten = Palettenfelder rechts bzw. Weiss.
            warm = g.math("MULTIPLY", g.step(g.math("ABSOLUTE", g.math("SUBTRACT", hue, 0.12)), 0.07, 0.05), g.step(sat, 0.12, 0.18))
            glass = g.math("MULTIPLY", warm, g.step(value, 0.45, 0.35))
            axes = g.new("ShaderNodeSeparateXYZ")
            g.put(axes.inputs[0], uv.outputs[0])
            red = g.step(axes.outputs[0], 0.70, 0.72)
            white = g.math("MULTIPLY", g.step(value, 0.62, 0.70), g.step(sat, 0.15, 0.08))
            lamp = g.math("MAXIMUM", red, white)
            paint = g.math("MULTIPLY", paint, g.math("SUBTRACT", 1.0, red))
        if name == "zuk" and not is_wheel:
            # Scheiben stehen nur in der Textur: fast schwarz, oberhalb der Guertellinie.
            axes = g.new("ShaderNodeSeparateXYZ")
            g.put(axes.inputs[0], g.new("ShaderNodeNewGeometry").outputs["Position"])
            glass = g.math("MULTIPLY", g.step(value, 0.030, 0.018), g.step(axes.outputs[2], 31.0, 33.0))
        scale = g.new("ShaderNodeVectorMath")
        scale.operation = "SCALE"
        scale.inputs[0].default_value = team
        g.put(scale.inputs["Scale"], shade)
        base = g.mix(paint, base, scale.outputs[0])
        base = g.mix(glass, base, GLASS)
    else:
        base = (*(team if paint else color[:3]), 1.0)

    if mode == "base":
        result = base
    elif mode == "glow":
        # Leuchten: helle oder kraeftig rote Bereiche der Lampen-Materialien.
        glow = g.math("MULTIPLY", lamp, g.step(value, 0.18, 0.55))
        comb = g.new("ShaderNodeCombineColor")
        g.put(comb.inputs[0], glow)
        result = comb.outputs[0]
    elif mode == "orm":
        if surf:
            rough, metal = surf
        elif is_wheel:
            # Felge (hell) metallisch, Reifen (dunkel) stumpf.
            rim = g.step(value, 0.10, 0.28)
            rough, metal = g.lerp(rim, 0.85, 0.32), g.math("MULTIPLY", rim, 0.7)
            if name.startswith("std_"):  # Weisswandreifen statt Metall
                rough, metal = g.lerp(teal, 0.7, 0.30), 0.0
        else:
            # Unlackiertes in der Karosserietextur: dunkel = Kunststoff, hell = Folie unter Klarlack.
            rough, metal = g.lerp(g.step(value, 0.04, 0.16), 0.55, 0.36), 0.0
        rough = g.lerp(paint, rough, PAINT_SURFACE[0])
        metal = g.lerp(paint, metal, PAINT_SURFACE[1])
        smooth = g.math("MAXIMUM", glass, lamp)
        rough = g.lerp(smooth, rough, 0.06)
        metal = g.lerp(smooth, metal, 0.0)
        ao = g.new("ShaderNodeAmbientOcclusion")
        ao.samples = 16
        ao.only_local = is_wheel
        ao.inputs["Distance"].default_value = 5.0 if is_wheel else 14.0
        comb = g.new("ShaderNodeCombineColor")
        g.put(comb.inputs[0], ao.outputs["AO"])
        g.put(comb.inputs[1], rough)
        g.put(comb.inputs[2], metal)
        result = comb.outputs[0]

    out = g.new("ShaderNodeOutputMaterial")
    if mode == "normal":
        bevel = g.new("ShaderNodeBevel")
        bevel.samples = 16
        bevel.inputs["Radius"].default_value = BEVEL
        bsdf = g.new("ShaderNodeBsdfDiffuse")
        g.put(bsdf.inputs["Normal"], bevel.outputs[0])
        g.nt.links.new(bsdf.outputs[0], out.inputs["Surface"])
    else:
        emit = g.new("ShaderNodeEmission")
        g.put(emit.inputs["Color"], result)
        g.nt.links.new(emit.outputs[0], out.inputs["Surface"])
    t = g.new("ShaderNodeTexImage")
    t.image = target
    uv2 = g.new("ShaderNodeUVMap")
    uv2.uv_map = "atlas"
    g.nt.links.new(uv2.outputs[0], t.inputs[0])
    g.nt.nodes.active = t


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
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]

    def run(suffix, mode, team, samples):
        target = bpy.data.images.new(f"T_{car_id}_{suffix}", SIZE, SIZE, alpha=False)
        if mode != "base":
            target.colorspace_settings.name = "Non-Color"
        for name, (mat, image, color) in mats.items():
            if "Glass" in name:
                image, color = None, GLASS
            rule = (rules or {}).get(name.split(":")[-1])
            build_bake_material(mat, image, color, team, rule, target, mode, main.get(name))
        sc.cycles.samples = samples
        bpy.ops.object.bake(type="NORMAL" if mode == "normal" else "EMIT", margin=12, use_clear=True)
        return target

    def save(image):
        image.filepath_raw = os.path.join(out_dir, image.name + ".png")
        image.file_format = "PNG"
        image.save()

    for team_name, team in TEAMS.items():
        save(run(team_name, "base", team, 8))
    save(run("n", "normal", TEAMS["blue"], 32))
    orm = run("orm_rgb", "orm", TEAMS["blue"], 32)
    glow = run("glow", "glow", TEAMS["blue"], 4)
    px = np.array(orm.pixels[:], dtype=np.float32).reshape(-1, 4)
    px[:, 3] = np.array(glow.pixels[:], dtype=np.float32).reshape(-1, 4)[:, 0]
    packed = bpy.data.images.new(f"T_{car_id}_orm", SIZE, SIZE, alpha=True)
    packed.colorspace_settings.name = "Non-Color"
    packed.alpha_mode = "CHANNEL_PACKED"
    packed.pixels.foreach_set(px.ravel())
    save(packed)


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
                              use_selection=True, export_materials="NONE", export_tangents=True)
    bpy.data.objects.remove(tmp)


def main():
    catalog = []
    only = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []  # Probelauf: nur diese ids
    header_only = only == ["katalog"]
    if header_only:
        only = []
    for car_id, title, rules in CARS + [STANDARD]:
        if only and car_id not in only:
            continue
        out_dir = os.path.join(OUT, car_id)
        os.makedirs(out_dir, exist_ok=True)
        if car_id == "standard":
            (body, placed), stretch = load_standard(), 1.0
        else:
            body, wheels = load(car_id)
            placed, stretch = normalize(body, wheels, 1.0 if car_id in ("kompakt", "transporter") else 1.2)
        body = [join(body, "body")]
        culled = cull_hidden(body[0])
        split_wheel_materials(list(placed.values()))
        allo = body + list(placed.values())
        decimate(allo)
        triangulate(allo)
        if not header_only:
            atlas_uvs(allo)
            bake(car_id, allo, rules, out_dir)
        lo, hi = bounds(allo)
        entry = {"id": car_id, "title": title, "wheels": [], "roof": hi[2],
                 "size": [round(b - a, 1) for a, b in zip(lo, hi)], "tris": tris(allo), "stretch": round(stretch, 2)}
        if not header_only:
            export_part(body[0], car_id, "body", (0, 0, 0), out_dir)
        radius = []
        for n in ("wheel_FL", "wheel_FR", "wheel_RL", "wheel_RR"):
            c = center([placed[n]])
            wlo, whi = bounds([placed[n]])
            radius.append((whi[2] - wlo[2]) / 2)
            entry["wheels"].append(c)
            if not header_only:
                export_part(placed[n], car_id, n, c, out_dir)
        entry["radius"] = sum(radius) / 4
        catalog.append(entry)
        print("CULLED", car_id, culled)
        print("CAR " + json.dumps({k: entry[k] for k in ("id", "size", "tris", "stretch", "radius")}))

    if only:
        print("Probelauf, Katalog unveraendert")
        return
    standard = catalog.pop()  # Index 0, nicht Teil der Katalogliste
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

    def row(e):
        w = e["wheels"]
        return (f"{{TEXT(\"{e['id']}\"), TEXT(\"{e['title']}\"), {arr([c[0] for c in w])}, "
                     f"{arr([-c[1] for c in w])}, {arr([c[2] for c in w])}, {e['radius']:.3f}f, {e['roof']:.3f}f}}")

    lines += ["\t\t" + row(e) + "," for e in catalog]
    lines += [
        "\t};",
        "\treturn (Index >= 1 && Index < BFCarModelCount) ? &Models[Index - 1] : nullptr;",
        "}",
        "// Sichtmodell inkl. Standard-Auto (Index 0, /Game/Cars/Pack/standard).",
        "inline const FBFCarModel* BFGetVisualCarModel(int32 Index)",
        "{",
        "\tstatic const FBFCarModel Standard = " + row(standard) + ";",
        "\tconst FBFCarModel* M = BFGetCarModel(Index);",
        "\treturn M ? M : &Standard;",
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
