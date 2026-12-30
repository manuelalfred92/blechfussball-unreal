r"""Eigenes Auto "Keiler": moderner, geduckter Sportwagen (eigener Entwurf).

  blender --background --factory-startup --python tools/art/gen_car_keiler.py [-- <vorschau.png>]

Ausgabe: tools/art/own_cars/keiler.blend  Szene mit Studio, Hitbox und Physikraedern
         tools/art/own_cars/keiler.glb    Modell

Masse in uu: X vorn, Y links, Z ueber dem Boden, Ursprung = Mitte der Hitbox auf
Bodenhoehe (so setzt BFCarActor die Modelle ein). Die Aussenpunkte beruehren die
Octane-Hitbox (Nase, Dach, Raeder/Hueften, Heckfluegel); Raeder genau wie die Physik.
Materialnamen steuern convert_cars.py: Paint* = Teamfarbe, *Glass, *light, Rim, Tire, Black.
"""
import math
import os
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "own_cars")

HALF_L, HALF_W = 60.25, 43.35
BOX_Z = (18.435, 57.095)
# X, Radius, Reifenbreite; X und Radius wie die Physik (BFConfig.h)
AXLES = {"f": (37.374, 12.5, 13.0), "r": (-47.626, 15.0, 17.0)}

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
car = bpy.data.collections.new("Keiler")
scene.collection.children.link(car)
MATS = {}


def material(name, color, rough, metal=0.0, coat=0.0, glow=0.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = (*color, 1)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    b.inputs["Coat Weight"].default_value = coat
    b.inputs["Coat Roughness"].default_value = 0.08
    if glow:
        b.inputs["Emission Color"].default_value = (*color, 1)
        b.inputs["Emission Strength"].default_value = glow
    m.diffuse_color = (*color, 1)
    MATS[name] = m


material("Paint", (0.02, 0.24, 1.0), 0.26, 0.85, 1.0)  # Metalliclack, Werte wie OWN in convert_cars.py
material("Black", (0.020, 0.021, 0.024), 0.5)
material("Glass", (0.012, 0.022, 0.035), 0.06, 0.0, 0.5)
material("Rim", (0.30, 0.31, 0.33), 0.25, 0.9)
material("Chrome", (0.70, 0.71, 0.73), 0.18, 0.9)
material("Tire", (0.018, 0.018, 0.019), 0.85)
material("Headlight", (1.0, 0.95, 0.82), 0.12, 0.0, 0.0, 1.5)
material("Taillight", (0.95, 0.03, 0.015), 0.12, 0.0, 0.0, 1.5)


# ---------------------------------------------------------------- Bausteine

def mesh(name, verts, faces, mats, face_mats=None, bevel=0.0, segments=2, angle=25, subsurf=0, creases=None):
    me = bpy.data.meshes.new(name)
    me.from_pydata([tuple(v) for v in verts], [], faces)
    for m in mats:
        me.materials.append(MATS[m])
    if face_mats:
        for p, k in zip(me.polygons, face_mats):
            p.material_index = k
    bm = bmesh.new()
    bm.from_mesh(me)
    if creases:
        layer = bm.edges.layers.float.new("crease_edge")
        bm.verts.ensure_lookup_table()
        for (a, b), c in creases.items():
            e = bm.edges.get((bm.verts[a], bm.verts[b]))
            if e:
                e[layer] = c
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(name, me)
    car.objects.link(o)
    if bevel:
        mod = o.modifiers.new("bevel", "BEVEL")
        mod.width, mod.segments = bevel, segments
        mod.limit_method, mod.angle_limit = "ANGLE", math.radians(angle)
    if subsurf:
        mod = o.modifiers.new("subsurf", "SUBSURF")
        mod.levels = mod.render_levels = subsurf
    return apply(o)


def apply(o):
    bpy.ops.object.select_all(action="DESELECT")
    o.select_set(True)
    bpy.context.view_layer.objects.active = o
    for m in list(o.modifiers):
        bpy.ops.object.modifier_apply(modifier=m.name)
    return o


def grid(name, rings, mats, strip_mat=None, closed=True, **kw):
    """Loft: gleich lange Punktringe verbinden, Enden schliessen."""
    n = len(rings[0])
    v = [p for r in rings for p in r]
    f, fm = [], []
    for s in range(len(rings) - 1):
        for i in range(n if closed else n - 1):
            j = (i + 1) % n
            f.append((s * n + i, s * n + j, (s + 1) * n + j, (s + 1) * n + i))
            fm.append(strip_mat(s, i) if strip_mat else 0)
    f += [tuple(range(n)), tuple(range(len(v) - n, len(v)))]
    fm += [strip_mat(-1, 0), strip_mat(-2, 0)] if strip_mat else [0, 0]
    return mesh(name, v, f, mats, fm, **kw)


def box(name, x, y, z, mat, bevel=0.5, top=None, segments=1):
    """Quader aus Bereichen; top = (x0, x1, y0, y1) verformt die Oberseite."""
    a, b, c, d = top or (*x, *y)
    bottom = [(x[0], y[0], z[0]), (x[1], y[0], z[0]), (x[1], y[1], z[0]), (x[0], y[1], z[0])]
    upper = [(a, c, z[1]), (b, c, z[1]), (b, d, z[1]), (a, d, z[1])]
    return grid(name, [bottom, upper], [mat], bevel=bevel, segments=segments)


def lathe(name, profile, n, mat, axis="Y", at=(0, 0, 0)):
    """Rotationskoerper; profile = [(Radius, Lage auf der Achse)], Radius 0 = Pol."""
    v, f, rings = [], [], []
    for r, h in profile:
        ring = []
        for i in range(1 if r == 0 else n):
            a = 2 * math.pi * i / n
            p = (r * math.cos(a), h, r * math.sin(a)) if axis == "Y" else (h, r * math.cos(a), r * math.sin(a))
            ring.append(len(v))
            v.append(Vector(p) + Vector(at))
        rings.append(ring)
    for a, b in zip(rings, rings[1:]):
        for i in range(n):
            j = (i + 1) % n
            f.append(tuple(dict.fromkeys([a[i % len(a)], a[j % len(a)], b[j % len(b)], b[i % len(b)]])))
    return mesh(name, v, f, [mat])


def sweep(name, pts, radii, sides, mat, flat=1.0):
    """Rohr entlang von Punkten mit eigenem Radius je Punkt."""
    pts = [Vector(p) for p in pts]
    rings = []
    for i, p in enumerate(pts):
        t = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
        side = t.cross(Vector((0, 0, 1)))
        side = side.normalized() if side.length > 0.05 else Vector((0, 1, 0))
        up = side.cross(t)
        rings.append([p + (side * math.cos(a) * flat + up * math.sin(a)) * radii[i] for a in (2 * math.pi * k / sides for k in range(sides))])
    return grid(name, rings, [mat])


def both(fn):
    for s in (1, -1):
        fn(s, "L" if s > 0 else "R")


# ---------------------------------------------------------------- Karosserie
# Ein durchgehender Kaefig von Nase bis Heck; Haelfte links von unten Mitte bis
# Dach Mitte: Boden, Schweller, Flanke, Schulter, Guertellinie, Dachkante, Mitte.
#   x,   Boden    Schweller Flanke    Schulter   Guertel   Dachkante   Mitte
CAGE = [
    (60.4, (14, 9), (19.5, 10), (22, 14.5), (20.5, 19), (14, 21.5), (7, 22.4), 22.7),
    (53, (19, 7.5), (24, 9), (26, 16.5), (24.5, 23.5), (17.5, 27.5), (9, 29), 29.4),
    (40, (20, 7), (24, 9), (25.5, 18.5), (24.5, 28.5), (19, 33), (10.5, 34.6), 35.1),
    (26, (20, 7), (25, 9.5), (28, 21), (26.5, 31.5), (21, 36.5), (13, 38.6), 39.4),
    (10, (21, 7), (27, 10), (34, 23), (31, 33.5), (25, 38.5), (18, 48), 50.0),
    (-5, (22, 7), (28, 10.5), (37, 25), (33, 35), (25.5, 40), (18.5, 51.5), 53.3),
    (-18, (22, 7), (28, 10.5), (36, 26), (33.5, 36), (25.5, 40.5), (17.5, 51.6), 53.4),
    (-31, (22, 8), (26, 11.5), (29, 26), (32, 37.5), (25.5, 41.5), (15, 48.6), 50.2),
    (-46, (20, 12), (24.5, 15.5), (27, 27), (29, 39), (24, 42.3), (13, 44.8), 45.6),
    (-58, (17, 22.5), (22, 24), (25, 30), (27.5, 37.5), (23, 41.2), (12, 42.3), 42.7),
]
N = 14
rings = []
for x, *half, top in CAGE:
    left = [(x, y, z) for y, z in half]
    rings.append([(x, 0, half[0][1])] + left + [(x, 0, top)] + [(x, -y, z) for _, y, z in reversed(left)])

PAINT, BLACK, GLASS, LAMP = 0, 1, 2, 3
SCREEN, SIDE, LOUVER, MOUTH, ROOF = 4, 5, 6, 7, 8  # nur Markierungen, werden unten ersetzt


def strip_mat(s, i):
    k = min(i, 13 - i)
    if s == -1:
        return MOUTH
    if s == -2 or k in (0, 1) or (k == 2 and s >= 3):  # dunkle untere Flanke
        return BLACK
    if k == 6 and s in (3, 4):
        return SCREEN
    if k == 5 and s in (4, 5, 6):
        return SIDE
    if k == 6 and s in (5, 6):
        return ROOF
    if k == 6 and s in (7,):
        return LOUVER
    if k == 4 and s == 1:
        return LAMP
    return PAINT


creases = {}
for s in range(len(CAGE) - 1):
    for ring_i, c in ((2, 0.6), (12, 0.6), (3, 1.0), (11, 1.0), (4, 0.95), (10, 0.95), (5, 0.85), (9, 0.85), (6, 0.35), (8, 0.35)):
        creases[(s * N + ring_i, (s + 1) * N + ring_i)] = c
last = (len(CAGE) - 1) * N
for i in range(N):
    creases[(last + i, last + (i + 1) % N)] = 1.0  # volle Spannung: glatte Kurve statt Zaehne
    creases[(i, (i + 1) % N)] = 1.0
shell = grid("shell", rings, ["Paint", "Black", "Glass", "Headlight", "Glass", "Glass", "Black", "Black", "Black"], strip_mat, subsurf=2, creases=creases)

bm = bmesh.new()
bm.from_mesh(shell.data)


def panel(mat, frame, depth, paint_edge=0.0, final=None, even=True):
    """Zusammenhaengende Bereiche eines Materials mit Rahmen einlassen."""
    todo = {f for f in bm.faces if f.material_index == mat}
    while todo:
        region, stack = set(), [todo.pop()]
        while stack:
            f = stack.pop()
            region.add(f)
            for e in f.edges:
                for g in e.link_faces:
                    if g in todo:
                        todo.discard(g)
                        stack.append(g)
        region = list(region)
        if paint_edge:
            for f in bmesh.ops.inset_region(bm, faces=region, thickness=paint_edge, use_even_offset=even)["faces"]:
                f.material_index = PAINT
        for f in bmesh.ops.inset_region(bm, faces=region, thickness=frame, depth=depth, use_even_offset=even)["faces"]:
            f.material_index = BLACK
        for f in region:
            f.material_index = mat if final is None else final


panel(SCREEN, 0.7, -0.45, 1.0, GLASS)
panel(SIDE, 0.7, -0.45, 1.0, GLASS)
panel(LOUVER, 0.4, -0.8, 1.2, BLACK)
panel(MOUTH, 0.5, -1.6, 1.0, BLACK, even=False)  # sonst Ausreisser an den Ecken
panel(ROOF, 0.3, 0.0, 1.0, GLASS)
# Scheinwerfer: dunkles Glas, die Lichtleiste kommt in front() dazu
panel(LAMP, 0.4, -0.5, 0.8, GLASS)
layer = bm.edges.layers.float.get("crease_edge") or bm.edges.layers.float.new("crease_edge")
bm.normal_update()
for e in bm.edges:
    border = len({f.material_index for f in e.link_faces}) > 1
    e[layer] = 1.0 if border or (len(e.link_faces) == 2 and e.calc_face_angle(0) > math.radians(28)) else 0.0
bm.to_mesh(shell.data)
bm.free()
mod = shell.modifiers.new("fine", "SUBSURF")
mod.levels = mod.render_levels = 1
apply(shell)
tree = BVHTree.FromPolygons([v.co for v in shell.data.vertices], [tuple(p.vertices) for p in shell.data.polygons])


def on_top(x, y):
    return tree.ray_cast(Vector((x, y, 90)), Vector((0, 0, -1)))[0]


def on_side(x, z, s):
    return tree.ray_cast(Vector((x, 90 * s, z)), Vector((0, -s, 0)))[0]


def dense(pts, k):
    """Catmull-Rom-Verfeinerung einer Punktliste."""
    pts = [Vector(p) for p in pts]
    out = []
    for i in range(len(pts) - 1):
        a, b, c, d = pts[max(i - 1, 0)], pts[i], pts[i + 1], pts[min(i + 2, len(pts) - 1)]
        for j in range(k):
            t = j / k
            out.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    return out + [pts[-1]]


def seam(name, pts, r=0.24, mat="Black"):
    """Feine Fuge auf der Oberflaeche."""
    sweep(name, pts, [r] * len(pts), 4, mat)


def ribbon(name, line, width, mat):
    """Zierstreifen: Band auf der Oberseite, line = [(x, y)]."""
    rings = []
    for x, y in line:
        a, b = on_top(x, y - width / 2), on_top(x, y + width / 2)
        rings.append([a + Vector((0, 0, h)) for h in (-0.5, 0.3)] + [b + Vector((0, 0, h)) for h in (0.3, -0.5)])
    grid(name, rings, [mat])


# ---------------------------------------------------------------- Kotfluegel

def fender(name, ax, wr, y0, y1, a0, a1, gap, crown, s, steps=6):
    """Geschwungener Kotfluegel; Dicke laeuft an beiden Enden aus."""
    ro = wr + gap
    rings = []
    for i in range(steps):
        t = i / (steps - 1)
        a = math.radians(a0 + (a1 - a0) * t)
        k = 0.30 + 0.70 * math.sin(math.pi * (0.10 + 0.80 * t)) ** 0.8
        out = y1 - (1 - k) * 3.0
        prof = [(ro, y0), (ro, out - 0.5), (ro + 1.0, out), (ro + 1.0 + crown * 0.55 * k, out - 2.4),
                (ro + 1.0 + crown * 0.95 * k, y0 + (y1 - y0) * 0.45), (ro + 1.0 + crown * k, y0)]
        rings.append([(ax + r * math.cos(a), s * y, wr + r * math.sin(a)) for r, y in prof])
    n = 6
    cr = {}
    for i in range(steps - 1):
        for k, c in ((1, 1.0), (2, 1.0), (3, 1.0), (4, 0.2)):
            cr[(i * n + k, (i + 1) * n + k)] = c
    for base in (0, (steps - 1) * n):
        for i in range(n):
            cr[(base + i, base + (i + 1) % n)] = 0.9
    grid(name, rings, ["Paint", "Black"], lambda st, i: 1 if i in (0, 1) else 0, subsurf=3, creases=cr)


def fenders(s, side):
    ax, wr, _ = AXLES["f"]
    fender("fender_f" + side, ax, wr, 27.0, HALF_W, 30, 150, 1.4, 3.4, s)
    ax, wr, _ = AXLES["r"]
    fender("fender_r" + side, ax, wr, 26.0, HALF_W, 14, 126, 1.4, 5.0, s)
    # Querlenker vorn
    ax = AXLES["f"][0]
    for x, z in ((ax - 6, 9), (ax + 6, 9), (ax, 17)):
        sweep("arm", [(x, 22 * s, z), (ax + (x - ax) * 0.3, 35 * s, 11.5 if z < 12 else 15)], [1.1, 1.1], 6, "Black")


both(fenders)

# ---------------------------------------------------------------- Front

# Frontlippe
lip = [(50, 41.5), (56.5, 38.5), (60.2, 24), (61, 0), (60.2, -24), (56.5, -38.5), (50, -41.5)]
rings = []
for x, y in lip:
    rings.append([(x - 9, y * 0.9, 6.0), (x, y, 5.6), (x + 0.2, y, 7.0), (x - 9, y * 0.9, 8.4)])
grid("lip", rings, ["Black"], bevel=0.3, segments=1)


def front(s, side):
    # Scheinwerferklinge: aus der Lichtleiste am Bug schraeg ins Glas
    pts = dense([on_top(x, y * s) + Vector((0, 0, 0.12)) for x, y in ((58.0, 17.5), (55.0, 19.8), (50.0, 21.2), (43.0, 22.6))], 5)
    sweep("headlight" + side, pts, [0.35 + 0.35 * min(1, i / 6) * (1 - max(0, i - 9) / 7) for i in range(len(pts))], 8, "Headlight", 1.4)
    # Canard neben dem Kuehlermaul
    blade = [(60.0, 22.0, 12.5), (57.0, 27.5, 13.2), (51.5, 29.5, 15.8), (51.5, 24.0, 15.0)]
    grid("canard" + side, [[(x, y * s, z) for x, y, z in blade], [(x, y * s, z + 0.7) for x, y, z in blade]], ["Black"], bevel=0.2, segments=2)
    # Hauben-Auslass
    ribbon("hood_vent" + side, [(46 - i * 1.6, (12.0 + i * 0.75) * s) for i in range(11)], 3.0, "Black")


both(front)
# Schmale Lichtleiste ueber die ganze Bugbreite
bar = [on_top(59.4 - 0.0046 * y * y, y) + Vector((0, 0, 0.05)) for y in [-17.5 + i * 1.25 for i in range(29)]]
sweep("headlight_bar", bar, [0.35] * len(bar), 8, "Headlight", 1.4)
for z, w in ((12.4, 16.0), (14.8, 17.0), (17.2, 16.5)):
    box("slat", (57.5, 59.8), (-w, w), (z, z + 0.45), "Rim", 0.15)

# ---------------------------------------------------------------- Seiten


def sides(s, side):
    door = [(14.0, 34.5), (15.0, 25), (9.5, 14), (-10.5, 14), (-17.5, 27), (-16.5, 37)]
    line = [(a[0] + (b[0] - a[0]) * i / 10, a[1] + (b[1] - a[1]) * i / 10) for a, b in zip(door, door[1:]) for i in range(10)] + [door[-1]]
    seam("door" + side, [on_side(x, z, s) for x, z in line])
    p = on_side(-10.0, 31.5, s)
    sweep("handle" + side, [p + Vector((3.2, 0, -0.3)), p + Vector((-3.2, 0, 0.3))], [0.45, 0.45], 8, "Black")
    # Lufteinlass vor der Hinterachse: schwarze Oeffnung mit Lackrahmen
    y = 32.6
    v = [(-20, y + 2.4, 17.0), (-23.5, y + 2.4, 32), (-29, y - 4, 34), (-29, y - 4, 17.0)]
    grid("intake" + side, [[(a, b * s, c) for a, b, c in v], [(a, (b - 5) * s, c) for a, b, c in v]], ["Black"], bevel=0.6, segments=1)
    for i in range(3):
        z = 19.5 + i * 4.0
        sweep(f"intake_fin{side}{i}", [(-20.4 - i * 0.7, (y + 2.7) * s, z), (-28, (y - 3.6) * s, z + 1.2)], [0.5, 0.5], 6, "Rim")
    # Schweller
    pts = [(21, 30), (12, 35.5), (-12, 38.5), (-27, 37.0)]
    rings = [[(x, (y - 8) * s, 5.8), (x, y * s, 6.0), (x, (y + 0.8) * s, 8.2), (x, (y - 1.5) * s, 10.6), (x, (y - 8) * s, 10.6)] for x, y in pts]
    grid("sill" + side, rings, ["Black"], bevel=0.4, segments=1)
    # Spiegel
    sweep("mirror_arm" + side, [(13.5, 24.5 * s, 39.8), (12.5, 33 * s, 41.8)], [0.8, 0.6], 6, "Black")
    v = [(16.0, 33.6, 42.6, 0.5), (14.2, 34.0, 42.6, 0.9), (11.6, 34.4, 42.8, 0.9)]
    grid("mirror" + side, [[(x, (y + a * 3.4 * k) * s, z + b * 1.0 * k) for a, b in ((-1, -0.7), (0.7, -1), (1.1, 0.2), (0.8, 1), (-0.9, 0.8))] for x, y, z, k in v],
         ["Black"], bevel=0.25, segments=2, angle=30)


both(sides)

# ---------------------------------------------------------------- Heck
# Lamellen ueber dem Motor
for i in range(4):
    x = -33.5 - i * 3.6
    w = 10.5 - i * 0.8
    c = on_top(x, 0)
    box(f"louver{i}", (x - 2.2, x + 1.0), (-w, w), (c.z - 1.6, c.z + 0.7), "Paint", 0.35, top=(x - 2.4, x - 0.6, -w, w))


def rear(s, side):
    at = (0, 9.0 * s, 31.0)
    lathe("nozzle" + side, [(4.4, -52), (4.8, -58), (5.6, -60.6), (5.7, -62.0), (5.1, -62.0), (4.6, -59.8), (4.0, -58.6)], 48, "Chrome", "X", at)
    lathe("nozzle_core" + side, [(4.5, -59.6), (0, -58.8)], 48, "Black", "X", at)
    # Diffusor
    for y in (6, 15):
        grid(f"fin{side}{y}", [[(-48, (y - 0.4) * s, 8.5), (-60, (y - 0.4) * s, 13), (-60, (y - 0.4) * s, 20), (-48, (y - 0.4) * s, 17)],
                               [(-48, (y + 0.4) * s, 8.5), (-60, (y + 0.4) * s, 13), (-60, (y + 0.4) * s, 20), (-48, (y + 0.4) * s, 17)]], ["Black"])
    # Fluegelstuetze, nach vorn geschwungen
    base = on_top(-49, 15 * s)
    foot = [base + Vector((3, 0, -1.5)), base + Vector((0.5, 0, 3.0)), Vector((-54.5, 15 * s, 52.8)), Vector((-57.0, 15 * s, 55.0))]
    sweep("wing_strut" + side, foot, [1.7, 1.3, 1.2, 1.2], 6, "Black", 0.45)
    # Endplatte
    plate = [(-51.5, 54.2), (-52.5, 56.4), (-60.2, 57.1), (-60.9, 51.0), (-57.5, 50.4)]
    grid("wing_plate" + side, [[(x, 41.2 * s, z) for x, z in plate], [(x, 42.4 * s, z) for x, z in plate]], ["Paint"], bevel=0.35, segments=1)


def on_side_back(y, z):
    hit = tree.ray_cast(Vector((-120, y, z)), Vector((1, 0, 0)))[0]
    return hit if hit else Vector((-57, y, z))


both(rear)
tail = dense([on_side_back(y, z) for y, z in ((-24.6, 34.5), (-21.5, 38.4), (-12, 39.7), (0, 40.0), (12, 39.7), (21.5, 38.4), (24.6, 34.5))], 6)
sweep("taillight", tail, [0.65] * len(tail), 8, "Taillight")
# Fluegelblatt mit Profil
prof = [(-51.6, 54.6), (-52.8, 55.4), (-56.5, 55.9), (-60.7, 56.9), (-60.8, 56.4), (-56.8, 55.0), (-52.8, 54.3)]
grid("wing", [[(x, y, z - drop) for x, z in prof] for y, drop in ((-41.4, 0), (-20, 0.0), (0, 0.5), (20, 0.0), (41.4, 0))], ["Paint"])
box("tail_plate", (-54.0, -46), (-19, 19), (9, 23), "Black", 1.0, top=(-57.6, -46, -19, 19))


# ---------------------------------------------------------------- Raeder

def wheel(name, x, radius, width, s):
    """Niederquerschnittsreifen, Felge mit fuenf gegabelten Speichen."""
    R, h = 15.0, width / 2
    n = 72
    tread = []
    for g in (0.55, 0.0, -0.55):  # Laengsrillen
        y = g * h
        tread += [(R, y + 0.55), (R - 0.55, y + 0.35), (R - 0.55, y - 0.35), (R, y - 0.55)]
    parts = [lathe("tire", [(11.2, h - 1.6), (11.4, h - 0.5), (12.2, h - 0.05), (13.4, h - 0.25), (14.4, h - 0.9), (14.85, h - 1.9)] + tread
                   + [(14.85, -h + 1.9), (14.4, -h + 0.9), (13.4, -h + 0.25), (12.2, -h), (11.0, -h + 1.0)], n, "Tire")]
    parts.append(lathe("rim_lip", [(11.3, h - 1.8), (11.6, h - 0.35), (11.35, h + 0.02), (10.9, h - 0.1), (10.7, h - 0.7)], n, "Paint"))
    parts.append(lathe("rim_barrel", [(10.75, h - 0.6), (10.3, h - 2.2), (9.9, h - 7.0)], n, "Black"))
    parts.append(lathe("disc", [(7.6, h - 6.4), (7.6, h - 5.6), (3.0, h - 5.6)], 48, "Chrome"))
    parts.append(lathe("rim_back", [(10.1, h - 6.9), (0, h - 6.6)], 32, "Black"))
    parts.append(lathe("hub", [(3.0, h - 5.8), (2.8, h - 2.6), (2.3, h - 2.0), (1.5, h - 1.8), (1.4, h - 2.2), (0, h - 2.1)], 32, "Rim"))
    for i in range(5):
        for d in (-1, 1):
            rings = []
            for r, y, off, w, t in ((1.8, h - 3.0, 0.7, 0.8, 2.2), (4.6, h - 2.3, 0.85, 0.7, 2.0), (7.8, h - 1.5, 2.1, 0.62, 1.7), (10.9, h - 0.75, 3.5, 0.7, 1.5)):
                rings.append([(r, y, d * off - w), (r, y, d * off + w), (r, y - t, d * off + w * 0.6), (r, y - t, d * off - w * 0.6)])
            b = grid("spoke", rings, ["Rim"], bevel=0.18, segments=2)
            b.data.transform(Matrix.Rotation(2 * math.pi * i / 5, 4, "Y"))
            parts.append(b)
    w = join(parts, name)
    if s < 0:
        w.data.transform(Matrix.Rotation(math.pi, 4, "Z"))
    k = radius / R
    w.data.transform(Matrix.Translation((x, s * (HALF_W - 0.1 - h), radius)) @ Matrix.Diagonal((k, 1, k, 1)))
    return w


def join(objs, name):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.join()
    o = bpy.context.view_layer.objects.active
    o.name = o.data.name = name
    return o


print("SHELL", [[round(f(v.co[i] for v in shell.data.vertices), 1) for f in (min, max)] for i in range(3)])
body = join(list(car.objects), "keiler_body")
wheels = [wheel(f"wheel_{k}{'l' if s > 0 else 'r'}", x, r, w, s) for k, (x, r, w) in AXLES.items() for s in (1, -1)]
for o in [body] + wheels:
    for p in o.data.polygons:
        p.use_smooth = True
    o.data.set_sharp_from_angle(angle=math.radians(35))

allo = [body] + wheels
pts = [v.co for o in allo for v in o.data.vertices]
# Ausreisser sofort melden statt exportieren
assert max(abs(p.y) for p in pts) < HALF_W + 0.5 and max(p.z for p in pts) < BOX_Z[1] + 0.5 and min(p.z for p in pts) > -0.5, "Geometrie ausserhalb der Hitbox"
print("BOUNDS", [[round(f(p[i] for p in pts), 2) for f in (min, max)] for i in range(3)])
tri = {o.name: sum(len(p.vertices) - 2 for p in o.data.polygons) for o in allo}
print("TRIS", sum(tri.values()), tri)

os.makedirs(OUT, exist_ok=True)
bpy.ops.object.select_all(action="DESELECT")
for o in allo:
    o.select_set(True)
bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, "keiler.glb"), export_format="GLB", use_selection=True)
bpy.ops.object.select_all(action="DESELECT")

# ---------------------------------------------------------------- Studio
studio = bpy.data.collections.new("Studio")
overlay = bpy.data.collections.new("Hitbox")
scene.collection.children.link(studio)
scene.collection.children.link(overlay)


def add(name, data, at, aim=None):
    o = bpy.data.objects.new(name, data)
    studio.objects.link(o)
    o.location = at
    if aim is not None:
        o.rotation_euler = (Vector(aim) - Vector(at)).to_track_quat("-Z", "Y").to_euler()
    return o


me = bpy.data.meshes.new("floor")
me.from_pydata([(-3000, -3000, 0), (3000, -3000, 0), (3000, 3000, 0), (-3000, 3000, 0)], [], [(0, 1, 2, 3)])
material("Floor", (0.10, 0.105, 0.115), 0.5)
me.materials.append(MATS["Floor"])
add("floor", me, (0, 0, -0.05)).hide_select = True
for name, at, energy, size in (("key", (120, 190, 230), 380000, 150), ("fill", (190, -190, 120), 170000, 180), ("back", (-230, 30, 170), 280000, 130)):
    light = bpy.data.lights.new(name, "AREA")
    light.energy, light.size = energy, size
    add(name, light, at, (0, 0, 25)).hide_select = True

material("HitboxLine", (1.0, 0.75, 0.0), 0.5, 0.0, 0.0, 1.0)
material("PhysicsWheel", (0.0, 0.75, 1.0), 0.5, 0.0, 0.0, 1.0)


def line(name, points, cyclic, mat):
    cu = bpy.data.curves.new(name, "CURVE")
    cu.dimensions, cu.bevel_depth = "3D", 0.22
    sp = cu.splines.new("POLY")
    sp.points.add(len(points) - 1)
    for pt, co in zip(sp.points, points):
        pt.co = (*co, 1)
    sp.use_cyclic_u = cyclic
    cu.materials.append(MATS[mat])
    o = bpy.data.objects.new(name, cu)
    o.hide_select = True
    overlay.objects.link(o)


corners = [(HALF_L, HALF_W), (-HALF_L, HALF_W), (-HALF_L, -HALF_W), (HALF_L, -HALF_W)]
for z in BOX_Z:
    line("hitbox", [(x, y, z) for x, y in corners], True, "HitboxLine")
for x, y in corners:
    line("hitbox", [(x, y, z) for z in BOX_Z], False, "HitboxLine")
for x, r, _ in AXLES.values():
    for s in (1, -1):
        line("physics_wheel", [(x + r * math.cos(a), s * (HALF_W + 0.8), r + r * math.sin(a)) for a in [math.radians(10 * i) for i in range(36)]], True, "PhysicsWheel")

world = bpy.data.worlds.new("studio")
world.use_nodes = True
bg = next(n for n in world.node_tree.nodes if n.type == "BACKGROUND")
bg.inputs[0].default_value = (0.42, 0.50, 0.62, 1)
bg.inputs[1].default_value = 0.35
scene.world = world
VIEWS = {"front": (215, 165, 100), "rear": (-215, 165, 110), "side": (0, 300, 30), "nose": (285, 40, 60), "top": (0.1, 0, 330)}
cams = {}
for name, at in VIEWS.items():
    cam = bpy.data.cameras.new(name)
    cam.lens, cam.clip_end = 62, 8000
    cams[name] = add("cam_" + name, cam, at, (0, 0, 25))
cams["top"].rotation_euler = (0, 0, 0)
scene.camera = cams["front"]
scene.view_settings.view_transform = "Khronos PBR Neutral"
scene.cycles.samples = 48
scene.cycles.use_denoising = True
scene.render.resolution_x, scene.render.resolution_y = 960, 640
scene.render.engine = "BLENDER_EEVEE"
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "keiler.blend"))

if "--" in sys.argv:
    scene.render.engine = "CYCLES"
    base = os.path.splitext(os.path.abspath(sys.argv[sys.argv.index("--") + 1]))[0]
    for name, cam in cams.items():
        overlay.hide_render = name in ("front", "rear", "nose")
        scene.camera = cam
        scene.render.filepath = f"{base}_{name}.png"
        bpy.ops.render.render(write_still=True)
print("OK keiler")
