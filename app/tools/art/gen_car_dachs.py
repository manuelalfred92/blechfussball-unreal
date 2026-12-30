r"""Eigenes Auto "Dachs": bulliger Blechspielzeug-Kompaktwagen (eigener Entwurf).

  blender --background --factory-startup --python tools/art/gen_car_dachs.py [-- <vorschau.png>]

Ausgabe: tools/art/own_cars/dachs_v2.blend  Szene mit Studio-Licht, Hitbox und Physikraedern
         tools/art/own_cars/dachs_v2.glb    Eingabe fuer convert_cars.py

Masse in uu (1 Blender-Einheit = 1 uu): X vorn, Y links, Z ueber dem Boden,
Ursprung = Mitte der Hitbox auf Bodenhoehe (so setzt BFCarActor die Modelle ein).
Die Karosserie fuellt die Octane-Hitbox aus BFConfig.h: 120,5 x 86,7, Z 18,4..57,1.
Passung messen: check_hitbox_fit.py.
Materialnamen steuern convert_cars.py: Paint* = Teamfarbe, *Glass, *light, Rim, Tire, Black.
"""
import math
import os
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "own_cars")

HALF_L, HALF_W = 60.25, 43.35
BOX_Z = (18.435, 57.095)
WHEEL_W = 13.5
WHEEL_Y = HALF_W - 0.4 - WHEEL_W / 2
# Achse: X, Radius. Vorn exakt wie die Physik; hinten 5 weiter vorn als die
# Physik (-47,6), sonst ragt der Reifen hinten aus der Hitbox.
AXLES = {"f": (37.4, 12.5), "r": (-42.6, 15.0)}
PHYSICS_WHEELS = [(37.374, 25.9, 12.5), (-47.626, 29.5, 15.0)]
ARCH_GAP = 2.2

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
car = bpy.data.collections.new("Dachs")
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
    if glow:
        b.inputs["Emission Color"].default_value = (*color, 1)
        b.inputs["Emission Strength"].default_value = glow
    m.diffuse_color = (*color, 1)
    MATS[name] = m


material("Paint", (0.02, 0.24, 1.0), 0.30, 0.15, 0.6)
material("Stripe", (0.86, 0.84, 0.76), 0.35, 0.0, 0.4)
material("Black", (0.022, 0.023, 0.026), 0.6)
material("Glass", (0.012, 0.022, 0.035), 0.06, 0.0, 0.5)
material("Rim", (0.62, 0.64, 0.67), 0.25, 0.9)
material("Chrome", (0.80, 0.62, 0.30), 0.22, 0.9)
material("Tire", (0.018, 0.018, 0.019), 0.85)
material("Headlight", (1.0, 0.93, 0.74), 0.12, 0.0, 0.0, 1.6)
material("Taillight", (0.95, 0.03, 0.015), 0.12, 0.0, 0.0, 1.2)


# ---------------------------------------------------------------- Bausteine

def mesh(name, verts, faces, mats, face_mats=None, bevel=0.0, segments=2, angle=20):
    me = bpy.data.meshes.new(name)
    me.from_pydata([tuple(v) for v in verts], [], faces)
    for m in mats:
        me.materials.append(MATS[m])
    if face_mats:
        for p, k in zip(me.polygons, face_mats):
            p.material_index = k
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(name, me)
    car.objects.link(o)
    if bevel:
        mod = o.modifiers.new("bevel", "BEVEL")
        mod.width, mod.segments = bevel, segments
        mod.limit_method, mod.angle_limit = "ANGLE", math.radians(angle)
        mod.use_clamp_overlap = True
    return o


def apply(o):
    bpy.ops.object.select_all(action="DESELECT")
    o.select_set(True)
    bpy.context.view_layer.objects.active = o
    for m in list(o.modifiers):
        bpy.ops.object.modifier_apply(modifier=m.name)
    return o


def hexa(name, lo, hi, mat, bevel=0.6, top=None, segments=1):
    """Quader; top = (x0, x1, y0, y1) verformt die Oberseite."""
    x0, y0, z0 = lo
    x1, y1, z1 = hi
    a, b, c, d = top or (x0, x1, y0, y1)
    v = [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0),
         (a, c, z1), (b, c, z1), (b, d, z1), (a, d, z1)]
    f = [(0, 1, 2, 3), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]
    return mesh(name, v, f, [mat], bevel=bevel, segments=segments)


def lathe(name, profile, n, mat, axis="Y", at=(0, 0, 0), phase=0.0, bevel=0.0):
    """Rotationskoerper; profile = [(Radius, Lage auf der Achse)], Radius 0 = Pol."""
    v, f, rings = [], [], []
    for r, h in profile:
        ring = []
        for i in range(1 if r == 0 else n):
            a = 2 * math.pi * (i + phase) / n
            p = (r * math.cos(a), h, r * math.sin(a)) if axis == "Y" else (h, r * math.cos(a), r * math.sin(a))
            ring.append(len(v))
            v.append(Vector(p) + Vector(at))
        rings.append(ring)
    for a, b in zip(rings, rings[1:]):
        for i in range(n):
            j = (i + 1) % n
            q = [a[i % len(a)], a[j % len(a)], b[j % len(b)], b[i % len(b)]]
            f.append(tuple(dict.fromkeys(q)))
    return mesh(name, v, f, [mat], bevel=bevel)


def both(fn):
    """Bauteil links (+1) und rechts (-1)."""
    for s in (1, -1):
        fn(s, "L" if s > 0 else "R")


def cut(target, cutter):
    mod = target.modifiers.new("cut", "BOOLEAN")
    mod.operation, mod.object, mod.solver = "DIFFERENCE", cutter, "EXACT"
    apply(target)
    bpy.data.objects.remove(cutter)


# ---------------------------------------------------------------- Karosserie

# x, Breite unten, Breite Flanke, Unterkante, Schulter, Oberkante Mitte
STATIONS = [
    (57.6, 32, 38.5, 15, 38.5, 41.5),
    (53.5, 34, 40.8, 10, 40.5, 43.5),
    (38.0, 34, 41.6, 8, 42.0, 45.0),
    (22.0, 34, 41.6, 8, 43.0, 46.0),
    (-20.0, 34, 41.6, 8, 43.5, 46.5),
    (-44.0, 34, 41.6, 8, 43.5, 46.5),
    (-54.0, 34, 40.8, 11, 43.0, 46.0),
    (-57.6, 32, 39.0, 16, 41.0, 44.0),
]


def deck(x):
    """Hoehe der Haubenmitte an der Stelle x."""
    for a, b in zip(STATIONS, STATIONS[1:]):
        if a[0] >= x >= b[0]:
            return a[5] + (b[5] - a[5]) * (a[0] - x) / (a[0] - b[0])
    return STATIONS[0 if x > 0 else -1][5]


verts, faces = [], []
for x, wb, w, zb, zs, zt in STATIONS:
    half = [(wb, zb), (w - 1.0, zb + 5), (w, (zb + zs) / 2 + 3), (w - 1.2, zs), (w - 4.5, zt - 0.4)]
    ring = [(0, zb)] + half + [(0, zt)] + [(-y, z) for y, z in reversed(half)]
    verts += [(x, y, z) for y, z in ring]
n = len(verts) // len(STATIONS)
for s in range(len(STATIONS) - 1):
    for i in range(n):
        j = (i + 1) % n
        faces.append((s * n + i, s * n + j, (s + 1) * n + j, (s + 1) * n + i))
faces += [tuple(range(n)), tuple(range(len(verts) - n, len(verts)))]
shell = apply(mesh("shell", verts, faces, ["Paint", "Black"], bevel=2.2, segments=3, angle=14))

for ax, wr in AXLES.values():
    for s in (1, -1):
        c = lathe("cutter", [(0, 26 * s), (wr + ARCH_GAP, 26 * s), (wr + ARCH_GAP, 50 * s), (0, 50 * s)], 32, "Black", at=(ax, 0, wr))
        cut(shell, c)
# Radkasten innen schwarz.
for p in shell.data.polygons:
    for ax, wr in AXLES.values():
        r = math.hypot(p.center.x - ax, p.center.z - wr)
        if r < wr + ARCH_GAP + 0.05 and abs(p.center.y) > 25.9 and (abs(p.normal.y) < 0.1 or abs(p.center.y) < 26.1):
            p.material_index = 1


def arch(s, side):
    """Kantige Kotfluegelverbreiterung mit Nieten."""
    for key, (ax, wr) in AXLES.items():
        steps = 13
        ro = wr + ARCH_GAP
        a0, a1 = math.radians(-12), math.radians(192)
        v, f = [], []
        for i in range(steps):
            a = a0 + (a1 - a0) * i / (steps - 1)
            ca, sa = math.cos(a), math.sin(a)
            for r, y in ((ro - 0.4, 37), (ro - 0.4, HALF_W - 0.5), (ro + 0.7, HALF_W), (ro + 3.4, 42.4), (ro + 3.9, 37)):
                v.append((min(max(ax + r * ca, -HALF_L), HALF_L), s * y, max(wr + r * sa, 8.5)))
        for i in range(steps - 1):
            for k in range(5):
                m = (k + 1) % 5
                f.append((i * 5 + k, i * 5 + m, i * 5 + 5 + m, i * 5 + 5 + k))
        f += [tuple(range(5)), tuple(range(len(v) - 5, len(v)))]
        mesh(f"arch_{key}{side}", v, f, ["Black"], bevel=0.5, segments=1, angle=30)
        for i in range(1, 6):
            a = math.radians(180 * i / 6)
            r = ro + 2.1
            at = (ax + r * math.cos(a), s * 42.75, wr + r * math.sin(a))
            if abs(at[0]) > HALF_L - 1.5:
                continue
            lathe(f"rivet_{key}{side}{i}", [(0.95, -0.6 * s), (0.8, 0.4 * s), (0, 0.6 * s)], 6, "Rim", at=at)


both(arch)

# ---------------------------------------------------------------- Kabine
# Ring je Hoehe: Punkte links von vorn Mitte bis hinten Mitte, rechts gespiegelt.
# Segmente wechseln zwischen Scheibe und Saeule.
SEG_GLASS = [True, False, True, False, True, False, True]


def ring(front, rear, width, corner, b_x):
    half = [(front + 0.8, 0), (front, width - corner), (front - corner, width),
            (b_x + 2.2, width + 0.5), (b_x - 2.2, width + 0.5),
            (rear + corner + 3, width), (rear, width - corner - 1), (rear - 0.6, 0)]
    return half + [(x, -y) for x, y in reversed(half[1:-1])]


levels = [  # vorn, hinten, Breite, Eckmass, B-Saeule, z
    (27.0, -55.0, 38.6, 5.0, -14.0, 42.5),
    (25.5, -54.6, 38.4, 5.0, -14.0, 46.8),
    (18.5, -53.4, 37.4, 4.5, -14.5, 53.6),
    (17.0, -53.0, 37.0, 4.5, -14.5, 55.2),
    (13.5, -50.5, 34.0, 4.5, -14.5, 56.8),
]
verts, faces, fm = [], [], []
for fr, re_, w, co, bx, z in levels:
    verts += [(x, y, z) for x, y in ring(fr, re_, w, co, bx)]
n = len(verts) // len(levels)
segs = SEG_GLASS + SEG_GLASS[::-1]
for lv in range(len(levels) - 1):
    for i in range(n):
        j = (i + 1) % n
        faces.append((lv * n + i, lv * n + j, (lv + 1) * n + j, (lv + 1) * n + i))
        fm.append(1 if lv == 1 and segs[i] else 0)
faces += [tuple(range(n)), tuple(range(len(verts) - n, len(verts)))]
fm += [0, 0]
cabin = mesh("cabin", verts, faces, ["Paint", "Glass", "Black"], fm)
# Front- und Heckscheibe ueber die Mitte zusammenfassen, Scheiben einlassen.
bm = bmesh.new()
bm.from_mesh(cabin.data)
mid = [e for e in bm.edges if all(abs(v.co.y) < 1e-4 for v in e.verts) and all(f.material_index == 1 for f in e.link_faces)]
bmesh.ops.dissolve_edges(bm, edges=mid, use_verts=False)
bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
panes = [f for f in bm.faces if f.material_index == 1]
res = bmesh.ops.inset_individual(bm, faces=panes, thickness=1.0, depth=0.0)
for f in res["faces"]:
    f.material_index = 2
res = bmesh.ops.inset_individual(bm, faces=panes, thickness=0.25, depth=-0.7)
for f in res["faces"]:
    f.material_index = 2
bm.to_mesh(cabin.data)
bm.free()
mod = cabin.modifiers.new("bevel", "BEVEL")
mod.width, mod.segments, mod.limit_method, mod.angle_limit = 0.9, 2, "ANGLE", math.radians(24)

# ---------------------------------------------------------------- Dachsstreifen


def stripe(name, pts, y0, y1, taper=1.0):
    """Folie auf der Haube/dem Dach; pts = [(x, z)]."""
    v, f = [], []
    for i, (x, z) in enumerate(pts):
        k = 1 + (taper - 1) * i / (len(pts) - 1)
        for y, dz in ((y0 * k, -0.8), (y0 * k, 0.28), (y1 * k, 0.28), (y1 * k, -0.8)):
            v.append((x, y, z + dz))
    for i in range(len(pts) - 1):
        for k in range(4):
            m = (k + 1) % 4
            f.append((i * 4 + k, i * 4 + m, i * 4 + 4 + m, i * 4 + 4 + k))
    f += [(0, 1, 2, 3), tuple(range(len(v) - 4, len(v)))]
    mesh(name, v, f, ["Stripe"])


def stripes(s, side):
    stripe("stripe_hood" + side, [(x, deck(x)) for x in (56, 53.5, 46, 38, 30, 24)], 12.5 * s, 21 * s, 1.15)
    stripe("stripe_roof" + side, [(13, 56.8), (-49.5, 56.8)], 14.5 * s, 24 * s)
    # Haubenschlitze
    for i in range(3):
        x = 34 + i * 4.2
        z = deck(x)
        hexa(f"slot{side}{i}", (x, 26 * s, z - 1.5), (x + 2.0, 33 * s, z + 0.12), "Black", 0)
    # Dachreling an der Oberkante der Hitbox
    hexa("rail" + side, (-47, 34.6 * s, 55.6), (10, 36.6 * s, BOX_Z[1]), "Black", 0.4)
    for x in (-45, -19, 6):
        hexa(f"rail_foot{side}{x}", (x, 34.4 * s, 53.6), (x + 3, 37.2 * s, 56.0), "Black", 0.3)


both(stripes)
# Hutze: Lufteinlass, fuellt die Hitbox ueber der Haube
hexa("scoop", (27, -9.5, 43), (50, 9.5, 52.5), "Paint", 1.2, top=(27, 46.5, -8.0, 8.0), segments=2)
hexa("scoop_mouth", (45, -7.6, 45.8), (49.4, 7.6, 51.0), "Black", 0.3, top=(44, 47.6, -6.6, 6.6))

# ---------------------------------------------------------------- Front
hexa("grille", (53, -17.5, 20.0), (58.6, 17.5, 33.0), "Black", 1.2, top=(52, 58.0, -14.0, 14.0))
for i in range(4):
    z = 21.8 + i * 2.8
    hexa(f"bar{i}", (55, -15.8 + i * 0.7, z), (59.4 - i * 0.2, 15.8 - i * 0.7, z + 1.1), "Rim", 0.3)


def front(s, side):
    at = (0, 26.2 * s, 28.4)
    lathe("lamp_housing" + side, [(7.4, 50), (7.4, 58.0), (6.6, 59.4), (5.7, 59.4), (5.5, 58.3)], 16, "Black", "X", at)
    lathe("headlight" + side, [(5.6, 58.2), (3.9, 59.2), (0, 59.8)], 16, "Headlight", "X", at)
    # Augenbraue: der muerrische Blick des Dachses
    v = [(49, 14.5 * s, 33.0), (60.0, 14.5 * s, 32.4), (58.8, 36.5 * s, 37.4), (47, 37.5 * s, 38.0),
         (47, 14.5 * s, 37.4), (58.4, 14.5 * s, 36.4), (57.0, 36.0 * s, 40.4), (46, 37.0 * s, 41.2)]
    f = [(0, 1, 2, 3), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]
    mesh("brow" + side, v, f, ["Paint"], bevel=0.6)
    hexa("hook" + side, (56, 10 * s - 1.4, 11.0), (HALF_L, 10 * s + 1.4, 15.5), "Chrome", 0.5)


both(front)


def bumper(name, x_mid, x_side, z0, z1, depth):
    d = 1 if x_mid > 0 else -1
    line = [(x_side - 7 * d, -42.6), (x_side, -38), (x_mid, -28), (x_mid, 28), (x_side, 38), (x_side - 7 * d, 42.6)]
    v, f = [], []
    for x, y in line:
        ins = 1.2 * d
        v += [(x - ins, y, z0), (x, y, (z0 + z1) / 2), (x - ins, y, z1), (x - depth * d, y * 0.9, z1), (x - depth * d, y * 0.9, z0)]
    for i in range(len(line) - 1):
        for k in range(5):
            m = (k + 1) % 5
            f.append((i * 5 + k, i * 5 + m, i * 5 + 5 + m, i * 5 + 5 + k))
    f += [tuple(range(5)), tuple(range(len(v) - 5, len(v)))]
    mesh(name, v, f, ["Black"], bevel=0.8, segments=2, angle=25)


bumper("bumper_front", HALF_L - 0.3, 58.6, 8.5, 18.8, 9)
bumper("bumper_rear", -HALF_L, -59.4, 10.5, 23.0, 2.6)

# ---------------------------------------------------------------- Heck


def rear(s, side):
    hexa("tail_housing" + side, (-58.8, 27.5 * s, 24.0), (-52, 37.0 * s, 40.0), "Black", 0.7)
    for i in range(3):
        hexa(f"taillight{side}{i}", (-59.6, 28.9 * s, 25.4 + i * 4.8), (-56.5, 35.6 * s, 29.2 + i * 4.8), "Taillight", 0.4)
    # Boost-Duesen
    at = (0, 17.0 * s, 26.0)
    lathe("nozzle" + side, [(5.0, -52), (5.2, -58.2), (6.0, -60.2), (5.0, -60.2), (4.5, -58.0)], 14, "Rim", "X", at)
    lathe("nozzle_core" + side, [(4.8, -58.5), (0, -57.9)], 14, "Black", "X", at)
    hexa("strut" + side, (-56, 22 * s - 0.9, 51), (-50, 22 * s + 0.9, 55.5), "Black", 0.3)


both(rear)
hexa("roof_spoiler", (-60.0, -37, 54.6), (-49.0, 37, 56.6), "Paint", 0.6, top=(-HALF_L, -50.0, -36, 36), segments=2)

# Aufziehschluessel auf der Heckklappe: Blechspielzeug
key = [lathe("key_collar", [(4.0, -57.0), (4.0, -58.6), (2.2, -59.0), (2.2, -60.2), (0, -60.2)], 12, "Chrome", "X", (0, 0, 33.0))]
for s in (1, -1):
    pts, f, v = 12, [], []
    for i in range(pts):
        a = 2 * math.pi * i / pts
        for r, x in ((5.4, -58.4), (5.4, -60.0), (2.6, -60.0), (2.6, -58.4)):
            v.append((x, s * 5.6 + r * math.cos(a), 33.0 + r * math.sin(a)))
    for i in range(pts):
        j = (i + 1) % pts
        for k in range(4):
            m = (k + 1) % 4
            f.append((i * 4 + k, i * 4 + m, j * 4 + m, j * 4 + k))
    mesh("key_wing", v, f, ["Chrome"])

# ---------------------------------------------------------------- Seiten


def sides(s, side):
    hexa("skirt" + side, (-24, 36 * s, 6.5), (20, 43.0 * s, 13.0), "Black", 0.8, top=(-23, 19, 36 * s, 42.2 * s))
    # Tuerfugen, Griff, Spiegel
    for x, zs in ((17.5, 43.0), (-15.0, 43.5)):
        line = [(40.6, 13.0), (41.6, (8 + zs) / 2 + 3), (40.4, zs - 1.0)]
        v = [(x + dx, s * (y + dy), z) for y, z in line for dx, dy in ((-0.4, -0.8), (-0.4, 0.12), (0.4, 0.12), (0.4, -0.8))]
        f = [(i * 4 + k, i * 4 + (k + 1) % 4, i * 4 + 4 + (k + 1) % 4, i * 4 + 4 + k) for i in (0, 1) for k in range(4)]
        mesh(f"gap{side}{x}", v, f + [(0, 1, 2, 3), (8, 9, 10, 11)], ["Black"])
    hexa("handle" + side, (-12.5, 40 * s, 34.5), (-5.0, 42.6 * s, 36.6), "Rim", 0.4)
    hexa("mirror" + side, (19.5, 36.5 * s, 45.6), (24.0, 43.3 * s, 51.0), "Paint", 0.9, top=(19.5, 23.0, 36.5 * s, 42.8 * s), segments=2)
    hexa("mirror_glass" + side, (19.3, 38.4 * s, 46.6), (19.9, 42.3 * s, 50.0), "Glass", 0)


both(sides)

# ---------------------------------------------------------------- Raeder


WHEEL_R = 15.0  # Bauradius, wird je Achse skaliert


def wheel(name, x, radius, s):
    """Uhrwerk-Felge: Zahnkranz mit sechs breiten Speichen."""
    h = WHEEL_W / 2
    r = WHEEL_R - 0.35
    parts = [lathe("tire", [(9.8, h - 1.2), (10.6, h), (13.2, h), (r, h - 1.8), (r, -h + 1.8), (13.2, -h), (9.8, -h)], 28, "Tire")]
    for i in range(16):  # Stollen, leicht schraeg
        b = hexa("lug", (13.2, -h + 0.7, -1.2), (WHEEL_R, h - 0.7, 1.2), "Tire", 0)
        b.data.transform(Matrix.Rotation(2 * math.pi * i / 16, 4, "Y") @ Matrix.Rotation(math.radians(12), 4, "X"))
        parts.append(b)
    parts.append(lathe("rim_ring", [(9.9, h - 3.5), (9.9, h - 0.4), (9.2, h + 0.1), (8.3, h - 0.5), (8.0, h - 4.5)], 24, "Rim"))
    parts.append(lathe("rim_back", [(9.0, h - 4.6), (0, h - 4.4)], 16, "Black"))
    parts.append(lathe("hub", [(3.6, h - 4.5), (3.6, h - 0.9), (2.9, h - 0.3), (0, h - 0.2)], 12, "Rim"))
    parts.append(lathe("nut", [(1.7, h - 0.4), (1.6, h + 0.35), (0, h + 0.4)], 6, "Chrome"))
    for i in range(6):
        b = hexa("spoke", (2.8, h - 3.4, -1.7), (8.8, h - 1.1, 1.7), "Rim", 0)
        apply(b)
        b.data.transform(Matrix.Rotation(2 * math.pi * i / 6, 4, "Y"))
        parts.append(b)
    for o in parts:
        apply(o)
        if s < 0:
            o.data.transform(Matrix.Rotation(math.pi, 4, "Z"))
    w = join(parts, name)
    k = radius / WHEEL_R
    w.data.transform(Matrix.Translation((x, s * WHEEL_Y, radius)) @ Matrix.Diagonal((k, 1, k, 1)))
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


body_parts = [apply(o) for o in list(car.objects)]
body = join(body_parts, "dachs_body")
wheels = [wheel(f"wheel_{k}{'l' if s > 0 else 'r'}", x, r, s) for k, (x, r) in AXLES.items() for s in (1, -1)]

for o in [body] + wheels:
    for p in o.data.polygons:
        p.use_smooth = True
    bpy.ops.object.select_all(action="DESELECT")
    o.select_set(True)
    bpy.context.view_layer.objects.active = o
    o.data.set_sharp_from_angle(angle=math.radians(38))
    mod = o.modifiers.new("wn", "WEIGHTED_NORMAL")
    mod.keep_sharp = True
    apply(o)

# ---------------------------------------------------------------- Pruefung
allo = [body] + wheels
pts = [v.co for o in allo for v in o.data.vertices]
lo = [min(p[i] for p in pts) for i in range(3)]
hi = [max(p[i] for p in pts) for i in range(3)]
tri = {o.name: sum(len(p.vertices) - 2 for p in o.data.polygons) for o in allo}
print("BOUNDS", [round(v, 2) for v in lo], [round(v, 2) for v in hi])
print("TRIS", sum(tri.values()), tri)

os.makedirs(OUT, exist_ok=True)
bpy.ops.object.select_all(action="DESELECT")
for o in allo:
    o.select_set(True)
bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, "dachs_v2.glb"), export_format="GLB", use_selection=True)
bpy.ops.object.select_all(action="DESELECT")

# ---------------------------------------------------------------- Studio
studio = bpy.data.collections.new("Studio")
scene.collection.children.link(studio)


def add(name, data, at, aim=None):
    o = bpy.data.objects.new(name, data)
    studio.objects.link(o)
    o.location = at
    if aim is not None:
        o.rotation_euler = (Vector(aim) - Vector(at)).to_track_quat("-Z", "Y").to_euler()
    return o


fm_ = bpy.data.meshes.new("floor")
fm_.from_pydata([(-2000, -2000, 0), (2000, -2000, 0), (2000, 2000, 0), (-2000, 2000, 0)], [], [(0, 1, 2, 3)])
material("Floor", (0.23, 0.24, 0.26), 0.55)
fm_.materials.append(MATS["Floor"])
add("floor", fm_, (0, 0, -0.05)).hide_select = True
for name, at, energy, size in (("key", (150, 170, 210), 600000, 130), ("fill", (170, -200, 110), 350000, 160), ("back", (-220, 40, 170), 450000, 120)):
    light = bpy.data.lights.new(name, "AREA")
    light.energy, light.size = energy, size
    add(name, light, at, (0, 0, 25))
# Hitbox und Physikraeder zum Vergleich (nicht im Export); Sammlung ausblendbar.
overlay = bpy.data.collections.new("Hitbox")
scene.collection.children.link(overlay)
material("HitboxLine", (1.0, 0.85, 0.0), 0.5, 0.0, 0.0, 1.5)
material("PhysicsWheel", (0.0, 0.85, 1.0), 0.5, 0.0, 0.0, 1.5)


def tube(name, points, cyclic, mat):
    cu = bpy.data.curves.new(name, "CURVE")
    cu.dimensions, cu.bevel_depth = "3D", 0.3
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
    tube("hitbox", [(x, y, z) for x, y in corners], True, "HitboxLine")
for x, y in corners:
    tube("hitbox", [(x, y, z) for z in BOX_Z], False, "HitboxLine")
for x, y, r in PHYSICS_WHEELS:
    for s in (1, -1):
        tube("physics_wheel", [(x + r * math.cos(a), s * (HALF_W + 0.6), r + r * math.sin(a)) for a in [math.radians(10 * i) for i in range(36)]], True, "PhysicsWheel")
world = bpy.data.worlds.new("studio")
world.use_nodes = True
bg = next(n for n in world.node_tree.nodes if n.type == "BACKGROUND")
bg.inputs[0].default_value = (0.50, 0.58, 0.70, 1)
bg.inputs[1].default_value = 0.55
scene.world = world
VIEWS = {"front": (215, 165, 105), "rear": (-215, 165, 110), "side": (0, 290, 32), "nose": (285, 0, 50)}
cams = {}
for name, at in VIEWS.items():
    cam = bpy.data.cameras.new(name)
    cam.lens, cam.clip_end = 62, 5000
    cams[name] = add("cam_" + name, cam, at, (0, 0, 25))
scene.camera = cams["front"]
scene.render.engine = "CYCLES"
scene.cycles.samples = 48
scene.cycles.use_denoising = True
scene.render.resolution_x, scene.render.resolution_y = 960, 640
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "dachs_v2.blend"))

if "--" in sys.argv:
    base = os.path.splitext(os.path.abspath(sys.argv[sys.argv.index("--") + 1]))[0]
    for name, cam in cams.items():
        for box in (False, True):
            overlay.hide_render = not box
            scene.camera = cam
            scene.render.filepath = f"{base}_{name}{'_box' if box else ''}.png"
            bpy.ops.render.render(write_still=True)
print("OK dachs")
