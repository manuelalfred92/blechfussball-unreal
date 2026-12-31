r"""Baukasten fuer eigene Autos (gen_car_<id>.py): Netze, Karosserie, Raeder, Studio.

Masse in uu: X vorn, Y links, Z ueber dem Boden, Ursprung = Mitte der Hitbox auf
Bodenhoehe. Gezeichnet wird in Entwurfsmassen (26 uu = 1 m); shape_to_hitbox() bringt
das fertige Auto auf seine Hitbox-Klasse (hitbox.py): Raeder in Physikgroesse auf den Physikachsen,
Breite ueber W, Laenge und Hoehe ueber Stuetzstellen. Runde Teile (lathe, Lampen,
Spiegel) werden dabei nur verschoben und gleichmaessig vergroessert.
Aufruf: ... --python gen_car_<id>.py -- <vorschau.png>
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
sys.path.insert(0, HERE)
import hitbox  # noqa: E402

OUT = os.path.join(HERE, "own_cars")
CAR_ID = os.path.basename(sys.argv[sys.argv.index("--python") + 1])[len("gen_car_"):-3]
BOX = hitbox.box(CAR_ID)
HALF_L, HALF_W = BOX["half"][:2]
BOX_Z = BOX["z"]
PHYSICS = BOX["wheels"]  # Physikraeder vorn/hinten (X, Radius)
WHEEL_WIDTH = (12.0, 15.0)
ENDS = (HALF_L + 0.75, min(-HALF_L - 0.75, PHYSICS[1][0] - PHYSICS[1][1] - 2.4))  # Bug und Heck; das Heck deckt das Physikrad
AXLES = {}  # f/r: (X, Radius, Reifenbreite), gesetzt mit axles()
TRACK = {}  # Aussenkante der Raeder
ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
W = 1.0  # Breitenfaktor, setzt der Generator vor dem Import
LATER = []  # Radhaeuser und Radlaeufe entstehen erst in Endmassen


def axles(front, rear, outer):
    AXLES.update(f=(*front[:2], front[2] * W), r=(*rear[:2], rear[2] * W))
    TRACK["y"] = outer * W


def P3(x, y, z):
    """Punkt mit angepasster Breite."""
    return Vector((x, y * W, z))


bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
car = bpy.data.collections.new("Car")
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


material("Paint", (0.02, 0.24, 1.0), 0.26, 0.85, 1.0)
material("Black", (0.020, 0.021, 0.024), 0.5)
material("Glass", (0.012, 0.022, 0.035), 0.06, 0.0, 0.5)
material("Rim", (0.30, 0.31, 0.33), 0.25, 0.9)
material("Chrome", (0.70, 0.71, 0.73), 0.18, 0.9)
material("Tire", (0.018, 0.018, 0.019), 0.85)
material("Headlight", (1.0, 0.95, 0.82), 0.12, 0.0, 0.0, 1.5)
material("Amberlight", (1.0, 0.30, 0.01), 0.12, 0.0, 0.0, 0.8)
material("Taillight", (0.95, 0.03, 0.015), 0.12, 0.0, 0.0, 1.5)


# ---------------------------------------------------------------- Netze

def apply(o):
    bpy.ops.object.select_all(action="DESELECT")
    o.select_set(True)
    bpy.context.view_layer.objects.active = o
    for m in list(o.modifiers):
        bpy.ops.object.modifier_apply(modifier=m.name)
    return o


def mesh(name, verts, faces, mats, face_mats=None, bevel=0.0, segments=2, angle=25):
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
    return apply(o)


def grid(name, rings, mats, face_mat=None, **kw):
    """Loft: gleich lange Punktringe verbinden, Enden schliessen."""
    n = len(rings[0])
    v = [p for r in rings for p in r]
    f, fm = [], []
    for s in range(len(rings) - 1):
        for i in range(n):
            j = (i + 1) % n
            f.append((s * n + i, s * n + j, (s + 1) * n + j, (s + 1) * n + i))
            fm.append(face_mat(s, i) if face_mat else 0)
    f += [tuple(range(n)), tuple(range(len(v) - n, len(v)))]
    fm += [face_mat(-1, 0), face_mat(-2, 0)] if face_mat else [0, 0]
    return mesh(name, v, f, mats, fm, **kw)


def box(name, x, y, z, mat, bevel=0.4, top=None, segments=2):
    a, b, c, d = top or (*x, *y)
    lower = [(x[0], y[0], z[0]), (x[1], y[0], z[0]), (x[1], y[1], z[0]), (x[0], y[1], z[0])]
    upper = [(a, c, z[1]), (b, c, z[1]), (b, d, z[1]), (a, d, z[1])]
    return grid(name, [lower, upper], [mat], bevel=bevel, segments=segments)


def lathe(name, profile, n, mat, axis="Y", at=(0, 0, 0), rot=None):
    """Rotationskoerper; profile = [(Radius, Lage auf der Achse)], Radius 0 = Pol."""
    v, f, rings = [], [], []
    for r, h in profile:
        ring = []
        for i in range(1 if r == 0 else n):
            a = 2 * math.pi * i / n
            p = Vector({"Y": (r * math.cos(a), h, r * math.sin(a)), "X": (h, r * math.cos(a), r * math.sin(a)),
                        "Z": (r * math.cos(a), r * math.sin(a), h)}[axis])
            ring.append(len(v))
            v.append((rot @ p if rot else p) + Vector(at))
        rings.append(ring)
    for a, b in zip(rings, rings[1:]):
        for i in range(n):
            j = (i + 1) % n
            f.append(tuple(dict.fromkeys([a[i % len(a)], a[j % len(a)], b[j % len(b)], b[i % len(b)]])))
    o = mesh(name, v, f, [mat])
    o["rigid"] = o.name
    return o


def rigid(fn):
    """Alle Teile eines Aufrufs bilden eine starre Gruppe."""
    def wrapped(name, *args, **kw):
        before = set(car.objects)
        fn(name, *args, **kw)
        for o in set(car.objects) - before:
            o["rigid"] = "group_" + name
    return wrapped


def sweep(name, pts, r, mat, sides=8, flat=1.0):
    """Rohr entlang von Punkten; r = Radius oder Liste; Rahmen wird mitgefuehrt."""
    pts = [Vector(p) for p in pts]
    radii = r if isinstance(r, (list, tuple)) else [r] * len(pts)
    rings, side = [], None
    for i, p in enumerate(pts):
        t = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
        if side is None:
            side = t.cross(Vector((0, 0, 1)))
            if side.length < 0.05:
                side = Vector((0, 1, 0))
        side = (side - t * side.dot(t)).normalized()
        up = side.cross(t)
        rings.append([p + (side * math.cos(a) * flat + up * math.sin(a)) * radii[i]
                      for a in (2 * math.pi * k / sides for k in range(sides))])
    return grid(name, rings, [mat])


def fillet(pts, radii, closed=False, k=5):
    """Ecken eines Linienzugs (beliebige Dimension) runden; feste Punktzahl je Ecke."""
    pts = [Vector(p) for p in pts]
    n, out = len(pts), []
    for i, p in enumerate(pts):
        r = radii[i] if isinstance(radii, (list, tuple)) else radii
        if not closed and i in (0, n - 1):
            out.append(p)
            continue
        a, b = pts[i - 1] - p, pts[(i + 1) % n] - p
        a, b = (p + d * min(0.48, r / max(d.length, 1e-6)) for d in (a, b))
        for j in range(k + 1):
            t = j / k
            out.append(a * (1 - t) ** 2 + p * 2 * t * (1 - t) + b * t * t)
    return out


def dense(pts, k):
    """Catmull-Rom-Verfeinerung einer Punktliste."""
    pts, out = [Vector(p) for p in pts], []
    for i in range(len(pts) - 1):
        a, b, c, d = pts[max(i - 1, 0)], pts[i], pts[i + 1], pts[min(i + 2, len(pts) - 1)]
        for j in range(k):
            t = j / k
            out.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    return out + [pts[-1]]


def tube(name, pts, r, mat, bend=4.0, sides=10):
    """Gebogenes Rohr mit gerundeten Ecken."""
    return sweep(name, fillet(pts, bend, k=5), r, mat, sides)


def join(objs, name):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    if len(objs) > 1:
        bpy.ops.object.join()
    o = bpy.context.view_layer.objects.active
    o.name = o.data.name = name
    return o


def both(fn):
    for s in (1, -1):
        fn(s, "L" if s > 0 else "R")


# ---------------------------------------------------------------- Karosserie

def loft_z(name, keys, mat="Paint", radius=2.0, corner=(12, 9, 30, 9, 12), k=5):
    """Koerper aus Grundrissen je Hoehe.

    keys = (z, x hinten, x vorn, Breite Mitte, Breite vorn, Breite hinten, Pfeilung vorn, Pfeilung hinten)
    """
    rings = []
    for z, xr, xf, w, wf, wr, bf, br in fillet(keys, radius, k=k):
        half = [(xf, 0.5 * wf), (xf - bf, wf), ((xf + xr) / 2, w), (xr + br, wr), (xr, 0.5 * wr)]
        ring = half + [(x, -y) for x, y in reversed(half)]
        rings.append([(p.x, p.y * W, z) for p in fillet(ring, list(corner) + list(reversed(corner)), True, 6)])
    return grid(name, rings, [mat])


def loft_x(name, keys, mat="Paint", radius=6.0, corner=(3, 4, 5, 3, 25), k=5):
    """Koerper aus Querschnitten je Laenge; keys = (x, (y, z) x 4 von unten nach oben, z Mitte)."""
    flat = [(x, *[c for p in half for c in p], top) for x, *half, top in keys]
    rings = []
    for v in fillet(flat, radius, k=k):
        half = [(v[i], v[i + 1]) for i in range(1, 9, 2)]
        ring = half + [(0, v[9])] + [(-y, z) for y, z in reversed(half)]
        r = list(corner[:4]) + [corner[4]] + list(reversed(corner[:4]))
        rings.append([(v[0], p.x * W, p.y) for p in fillet(ring, r, True, 5)])
    return grid(name, rings, [mat])


def cut(o, cutter):
    """Ausschnitt; Schnittflaechen behalten das Material des Werkzeugs."""
    mod = o.modifiers.new("cut", "BOOLEAN")
    mod.operation, mod.solver, mod.object = "DIFFERENCE", "EXACT", cutter
    mod.material_mode = "TRANSFER"
    apply(o)
    bpy.data.objects.remove(cutter)
    return o


def wheel_wells(o, gap=1.2, mat="Black"):
    LATER.append(lambda: _wheel_wells(o, gap, mat))


def _wheel_wells(body, gap, mat):
    """Radhaeuser schneiden: Karosserie und geschlossene Teile per Boolean, aufgelegte Flaechen per Punkt."""
    inside = ("axle", "control_arm", "diff", "driveshaft", "shock")
    for x, r, w in AXLES.values():
        for s in (1, -1):
            y = TRACK["y"] - w - 1.6
            for o in list(car.objects):
                if o.name.startswith(inside) or "rigid" in o:
                    continue
                hit = [v.index for v in o.data.vertices if v.co.y * s > y and math.hypot(v.co.x - x, v.co.z - r) < r + gap]
                if o is not body and not hit:
                    continue
                bm = bmesh.new()
                bm.from_mesh(o.data)
                if o is body or all(e.is_manifold for e in bm.edges):
                    bm.free()
                    cut(o, lathe("well", [(0, y * s), (r + gap, y * s), (r + gap, 80 * s), (0, 80 * s)], 72, mat, at=(x, 0, r)))
                    continue
                bm.verts.ensure_lookup_table()
                bmesh.ops.delete(bm, geom=[bm.verts[i] for i in hit], context="VERTS")
                bm.to_mesh(o.data)
                bm.free()


class Surface:
    """Aussenhaut: Punkte darauf suchen, Scheiben, Fugen und Streifen auflegen."""

    def __init__(self, *objs):
        v, f = [], []
        for o in objs:
            n = len(v)
            v += [p.co.copy() for p in o.data.vertices]
            f += [tuple(n + i for i in p.vertices) for p in o.data.polygons]
        self.tree = BVHTree.FromPolygons(v, f)

    def at(self, view, u, v, off=0.0):
        """view: L/R = (x, z), front/rear = (y, z), top = (x, y)."""
        start, d = {"L": ((u, 95, v), (0, -1, 0)), "R": ((u, -95, v), (0, 1, 0)), "front": ((120, u * W, v), (-1, 0, 0)),
                    "rear": ((-120, u * W, v), (1, 0, 0)), "top": ((u, v * W, 95), (0, 0, -1))}[view]
        hit = self.tree.ray_cast(Vector(start), Vector(d))[0]
        if hit is None:
            raise RuntimeError(f"Kein Treffer {view} {u:.1f} {v:.1f}")
        return hit - Vector(d) * off

    def normal(self, view, u, v, d=1.5):
        """Gemittelte Aussenrichtung um einen Punkt."""
        a, b, c, e = (self.at(view, u + i, v + j) for i, j in ((d, 0), (-d, 0), (0, d), (0, -d)))
        n = (a - b).cross(c - e).normalized()
        out = {"L": (0, 1, 0), "R": (0, -1, 0), "front": (1, 0, 0), "rear": (-1, 0, 0), "top": (0, 0, 1)}[view]
        return n if n.dot(Vector(out)) > 0 else -n

    def patch(self, name, view, outline, mat, off=0.28, rings=7, step=1.1, skirt=0.8):
        """Flaeche, die der Aussenhaut folgt; outline geschlossen in Ansichtskoordinaten."""
        line = [Vector(p) for p in outline]
        pts = []
        for a, b in zip(line, line[1:] + line[:1]):
            n = max(1, math.ceil((b - a).length / step))
            pts += [a.lerp(b, i / n) for i in range(n)]
        c = sum(pts, Vector((0, 0))) / len(pts)
        n = len(pts)
        v = [self.at(view, *p, off - skirt) for p in pts]
        for k in range(rings):
            v += [self.at(view, *c.lerp(p, 1 - k / rings), off) for p in pts]
        v.append(self.at(view, *c, off))
        f = [(r * n + i, r * n + (i + 1) % n, (r + 1) * n + (i + 1) % n, (r + 1) * n + i) for r in range(rings) for i in range(n)]
        f += [(rings * n + i, rings * n + (i + 1) % n, len(v) - 1) for i in range(n)]
        return mesh(name, v, f, [mat])

    def window(self, name, view, outline, radius=2.2, frame=0.9, mat="Glass", off=0.3, rings=9):
        """Scheibe mit schwarzem Rand."""
        line = fillet(outline, radius, True, 5)
        self.patch(name + "_frame", view, grow(line, frame), "Black", off * 0.5, rings)
        return self.patch(name, view, line, mat, off, rings)

    def seam(self, name, view, line, r=0.24, mat="Black", step=1.2):
        line = [Vector(p) for p in line]
        pts = []
        for a, b in zip(line, line[1:]):
            n = max(1, math.ceil((b - a).length / step))
            pts += [a.lerp(b, i / n) for i in range(n)]
        return sweep(name, [self.at(view, *p) for p in pts + [line[-1]]], r, mat, 4)

    def groove(self, o, view, line, r=0.24, bend=1.2, step=0.9):
        """Echte Spaltfuge: in den Koerper o geschnitten."""
        pts = fillet(line, bend, k=4)
        out = []
        for a, b in zip(pts, pts[1:]):
            n = max(1, math.ceil((b - a).length / step))
            out += [a.lerp(b, i / n) for i in range(n)]
        path = [self.at(view, *p) for p in out + [pts[-1]]]
        cut(o, sweep("gap", [p for i, p in enumerate(path) if i == 0 or (p - path[i - 1]).length > 0.05], r, "Black", 6))

    def ribbon(self, name, x0, x1, y, width, mat="Black", step=1.0, off=0.22, taper=0.0):
        """Rallyestreifen auf der Oberseite."""
        n = max(2, math.ceil(abs(x1 - x0) / step))
        rings = []
        for i in range(n + 1):
            x, w = x0 + (x1 - x0) * i / n, width * (1 - taper * i / n) / 2
            row = [y - w + 2 * w * j / 4 for j in range(5)]
            rings.append([self.at("top", x, v, off) for v in row] + [self.at("top", x, v, -0.6) for v in reversed(row)])
        return grid(name, rings, [mat])


def grow(line, d):
    """Geschlossenen 2D-Linienzug nach aussen versetzen."""
    area = sum(a.x * b.y - b.x * a.y for a, b in zip(line, line[1:] + line[:1]))
    out = []
    for i, p in enumerate(line):
        t = line[(i + 1) % len(line)] - line[i - 1]
        t = t.normalized() if t.length > 1e-6 else Vector((1, 0))
        out.append(p + Vector((t.y, -t.x)) * (d if area > 0 else -d))
    return out


def rect(u0, u1, v0, v1):
    return [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]


def flare(*args, **kw):
    LATER.append(lambda: _flare(*args, **kw))


def _flare(name, axle, s, a0, a1, y_in, y_out, width, mat="Black", gap=1.0, steps=56, ends=0.6, bolts=False):
    """Radlauf: gerundetes Profil um den Radausschnitt."""
    ax, wr, _ = AXLES[axle]
    y_in, y_out = y_in * W, y_out * W
    rings = []
    for i in range(steps + 1):
        t = i / steps
        a = math.radians(a0 + (a1 - a0) * t)
        k = ends + (1 - ends) * min(1.0, math.sin(math.pi * t) * 2.5) ** 0.7
        w, out = width * k, y_in + (y_out - y_in) * k
        prof = fillet([(0, y_in - 3), (0, out), (w * 0.6, out - 0.1), (w, y_in + (out - y_in) * 0.3), (w + 0.1, y_in - 3)], [0.1, 0.35, 0.8, 0.6, 0.1], True, 3)
        rings.append([(ax + (wr + gap + p.x) * math.cos(a), s * p.y, wr + (wr + gap + p.x) * math.sin(a)) for p in prof])
    if bolts:
        for a in (25, 50, 75, 105, 130, 155):
            t, rad = math.radians(a), wr + gap + width * 0.6
            lathe("bolt", [(0.4, 0), (0.4, 0.35), (0, 0.45)], 8, "Rim", "Y", (ax + rad * math.cos(t), (y_out - 0.1) * s, wr + rad * math.sin(t)), Matrix.Rotation(0 if s > 0 else math.pi, 3, "X"))
    return grid(name, rings, [mat])


@rigid
def round_lamp(name, at, r, d=(1, 0, 0), depth=1.6, halo=True, bezel="Chrome"):
    """Runder Scheinwerfer: Chromring, Reflektorschale, Linse und duenner Lichtring."""
    rot = Vector((1, 0, 0)).rotation_difference(Vector(d)).to_matrix()
    lathe(name + "_case", [(0, -depth), (r * 0.75, -depth), (r, -depth * 0.6), (r, 0.0)], 40, "Black", "X", at, rot)
    lathe(name + "_bezel", [(r, -0.1), (r * 1.02, 0.18), (r * 0.94, 0.32), (r * 0.88, 0.1)], 40, bezel, "X", at, rot)
    lathe(name + "_bowl", [(r * 0.9, 0.12), (r * 0.72, -0.25), (r * 0.5, -0.5), (r * 0.42, -0.5)], 40, "Chrome", "X", at, rot)
    if halo:
        lathe(name + "_halo", [(r * 0.87, 0.08), (r * 0.84, 0.26), (r * 0.74, 0.22), (r * 0.72, 0.0)], 40, "Headlight", "X", at, rot)
    lathe(name + "_lens", [(r * 0.48, -0.5), (r * 0.44, 0.05), (r * 0.26, 0.28), (0, 0.36)], 28, "Headlight", "X", at, rot)


@rigid
def mirror(name, base, at, s, size=(1.6, 3.2, 2.4), mat="Paint"):
    """Aussenspiegel: Arm, Gehaeuse, Spiegelglas nach hinten."""
    base, at = Vector(base), Vector(at)
    x, y, z = size
    sweep(name + "_arm", [base, base.lerp(at, 0.6) + Vector((0, 0, 0.15)), at], [0.5, 0.42, 0.4], "Black", 8, 1.5)
    rings = []
    for dx, k in ((x, 0.55), (x * 0.75, 0.82), (x * 0.1, 1.0), (-x * 0.6, 1.0)):
        rings.append([(at.x + dx, at.y + s * (y * 0.5 + p.x * k), at.z + 0.3 + p.y * k) for p in fillet(rect(-y / 2, y / 2, -z / 2, z / 2), 0.7, True, 4)])
    grid(name, rings, [mat])
    grid(name + "_glass", [[(at.x - x * 0.6 - dx, at.y + s * (y * 0.5 + p.x), at.z + 0.3 + p.y) for p in fillet(rect(-y * 0.42, y * 0.42, -z * 0.4, z * 0.4), 0.5, True, 4)] for dx in (-0.1, 0.06)], ["Chrome"])


def underbody(x0, x1, y, z, exhaust=True):
    """Boden, Achsen, Kardanwelle und Auspuffstrang."""
    box("floor", (x0, x1), (-y * W, y * W), (z - 0.7, z + 1.5), "Black", 0.4)
    for x, r, w in AXLES.values():
        t = TRACK["y"] - w * 0.6
        sweep("axle", [(x, -t, r), (x, t, r)], 0.9, "Black", 10)
        lathe("diff", [(0, -2.4), (1.8, -1.8), (2.4, 0), (1.8, 1.8), (0, 2.4)], 20, "Black", "X", (x, 0, r))
        for s in (1, -1):
            sweep("control_arm", [(x + 5, y * 0.5 * W * s, z + 0.6), (x, t * s, r - 1.8)], 0.6, "Black", 8)
    sweep("driveshaft", [(AXLES["f"][0], 0, AXLES["f"][1]), (AXLES["r"][0], 0, AXLES["r"][1])], 0.7, "Black", 10)
    if exhaust:
        sweep("exhaust_run", [(x1 - 14, 5 * W, z - 0.6), (x0 + 18, 5 * W, z - 0.6)], 0.8, "Rim", 10)


def plate(name, view, skin, y0, y1, z0, z1):
    """Leeres Kennzeichenfeld mit Rahmen."""
    skin.patch(name + "_frame", view, fillet(rect(y0 - 0.35, y1 + 0.35, z0 - 0.35, z1 + 0.35), 0.4, True, 3), "Black", 0.3, 3)
    skin.patch(name, view, fillet(rect(y0, y1, z0, z1), 0.3, True, 3), "Rim", 0.45, 3)


def damper(name, a, b, r=1.5, turns=6, mat="Paint"):
    """Federbein: Daempferrohr und Schraubenfeder."""
    a, b = Vector(a), Vector(b)
    d = (b - a).normalized()
    u = d.orthogonal().normalized()
    w = d.cross(u)
    sweep(name + "_rod", [a, b], r * 0.42, "Chrome", 10)
    sweep(name + "_can", [a.lerp(b, 0.55), b], r * 0.62, "Black", 12)
    n = turns * 14
    sweep(name + "_spring", [a.lerp(b, 0.12 + 0.76 * i / n) + (u * math.cos(2 * math.pi * i / 14) + w * math.sin(2 * math.pi * i / 14)) * r for i in range(n + 1)], 0.3, mat, 6)


# ---------------------------------------------------------------- Raeder

def wheel(name, x, radius, width, s, style):
    k = radius / 15.0
    R, h, n = 15.0, width / k / 2, 72
    off = style in ("offroad", "beadlock")
    rr = 8.8 if off else 10.2  # Felgenradius
    parts = []
    if off:  # Reifen mit Stollen
        c = 14.1
        parts.append(lathe("tire", [(rr, h - 1.8), (rr + 0.3, h - 0.5), (rr + 1.6, h - 0.05), (c - 1.8, h - 0.3), (c - 0.4, h - 1.2), (c, h - 2.4),
                                    (c, -h + 2.4), (c - 0.4, -h + 1.2), (c - 1.8, -h + 0.3), (rr + 1.6, -h), (rr, -h + 1.0)], n, "Tire"))
        lugs, m = [], 26
        v, f = [], []
        for i in range(m):
            for side in (1, -1):
                a = 2 * math.pi * (i + (0.5 if side < 0 else 0)) / m
                for (y0, y1, da, sk) in ((0.35, h * 0.52, 0.085, 0.05), (h * 0.60, h - 0.75, 0.075, 0.0)):
                    base = len(v)
                    for rad, grip in ((c - 0.5, 1.12), (R - (0.0 if y1 < h * 0.6 else 0.12), 0.9)):
                        for y, e in ((y0, -1), (y1, -1), (y1, 1), (y0, 1)):
                            b = a + e * da * grip + sk * (y - y0) / h * 2
                            v.append((rad * math.cos(b), side * y, rad * math.sin(b)))
                    f += [tuple(base + j for j in q) for q in ((4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7))]
        parts.append(mesh("lugs", v, f, ["Tire"]))
    else:
        tread = []
        for g in (0.55, 0.0, -0.55):
            y = g * h
            tread += [(R, y + 0.55), (R - 0.55, y + 0.35), (R - 0.55, y - 0.35), (R, y - 0.55)]
        parts.append(lathe("tire", [(rr + 0.2, h - 1.6), (rr + 0.4, h - 0.5), (rr + 1.2, h - 0.05), (13.4, h - 0.25), (14.4, h - 0.9), (14.85, h - 1.9)] + tread
                           + [(14.85, -h + 1.9), (14.4, -h + 0.9), (13.4, -h + 0.25), (12.2, -h), (rr, -h + 1.0)], n, "Tire"))
    parts.append(lathe("barrel", [(rr, h - 0.6), (rr - 0.5, h - 2.4), (rr - 0.8, h - 7.5), (0, h - 7.3)], n, "Black"))
    lip = "Chrome" if style == "muscle" else "Paint"
    parts.append(lathe("lip", [(rr + 0.3, h - 1.8), (rr + 0.55, h - 0.35), (rr + 0.3, h + 0.02), (rr - 0.3, h - 0.1), (rr - 0.6, h - 0.9)], n, lip))

    def spokes(count, stations, mat="Rim", bevel=0.2):
        for i in range(count):
            b = grid("spoke", [[(r, y, o - w), (r, y, o + w), (r, y - t, o + w * 0.6), (r, y - t, o - w * 0.6)] for r, y, o, w, t in stations], [mat], bevel=bevel)
            b.data.transform(Matrix.Rotation(2 * math.pi * i / count, 4, "Y"))
            parts.append(b)

    # Bremse hinter der Felge
    parts.append(lathe("disc", [(7.4, h - 6.0), (7.4, h - 5.2), (3.4, h - 5.2)], 48, "Chrome"))
    cal = grid("caliper", [[(r * math.cos(a), y, r * math.sin(a)) for a in [math.radians(150 + 60 * i / 8) for i in range(9)] for r in (7.9,)] + [(r * math.cos(a), y, r * math.sin(a)) for a in [math.radians(210 - 60 * i / 8) for i in range(9)] for r in (5.0,)] for y in (h - 6.4, h - 4.2)], ["Paint"], bevel=0.25)
    parts.append(cal)
    # Reifenflanke: zwei feine Ringe
    for r in (rr + 1.6, 13.0 if not off else 11.6):
        parts.append(lathe("sidewall", [(r - 0.12, h - 0.35), (r, h + 0.1), (r + 0.12, h - 0.35)], n, "Tire"))
    if style == "alloy":  # fuenf Doppelspeichen
        for d in (-1, 1):
            spokes(5, [(1.8, h - 3.0, d * 0.75, 0.75, 2.0), (4.6, h - 2.4, d * 1.0, 0.62, 1.8), (7.6, h - 1.7, d * 1.9, 0.6, 1.6), (rr - 0.2, h - 1.0, d * 2.9, 0.7, 1.4)])
        parts.append(lathe("hub", [(3.0, h - 5.0), (2.7, h - 2.5), (1.7, h - 1.9), (0, h - 1.8)], 32, "Rim"))
        for i in range(5):
            a = 2 * math.pi * (i + 0.5) / 5
            parts.append(lathe("nut", [(0.35, h - 2.6), (0.35, h - 1.9), (0, h - 1.8)], 6, "Chrome", at=(2.0 * math.cos(a), 0, 2.0 * math.sin(a))))
    elif style == "muscle":  # tiefe Schuessel, fuenf breite Speichen
        spokes(5, [(1.5, h - 3.2, 0, 1.7, 2.4), (4.5, h - 2.7, 0, 1.5, 2.2), (8.0, h - 2.4, 0, 1.75, 2.0), (10.0, h - 2.2, 0, 2.3, 1.8)], bevel=0.3)
        parts.append(lathe("hub", [(3.0, h - 5.0), (2.6, h - 2.4), (1.9, h - 1.7), (0, h - 1.5)], 30, "Chrome"))
    else:
        spokes(8 if style == "offroad" else 6, [(1.6, h - 3.0, 0, 0.8, 2.0), (4.2, h - 2.4, 0, 0.7, 1.8), (6.6, h - 1.9, 0, 0.95, 1.6), (8.6, h - 1.4, 0, 1.6, 1.4)])
        parts.append(lathe("hub", [(2.8, h - 5.0), (2.6, h - 2.2), (1.8, h - 1.4), (0, h - 1.2)], 28, "Rim"))
        for i in range(16):
            a = 2 * math.pi * i / 16
            parts.append(lathe("bolt", [(0.34, h - 0.3), (0.34, h + 0.12), (0, h + 0.2)], 6, "Chrome", at=((rr + 0.1) * math.cos(a), 0, (rr + 0.1) * math.sin(a))))
    w = join(parts, name)
    if s < 0:
        w.data.transform(Matrix.Rotation(math.pi, 4, "Z"))
    w.data.transform(Matrix.Translation((x, s * (TRACK["y"] - h * k), radius)) @ Matrix.Scale(k, 4))
    return w


# ---------------------------------------------------------------- Abschluss

def lerp_map(nodes):
    """Stueckweise lineare Abbildung aus (alt, neu), aufsteigend; aussen fortgesetzt."""
    def f(v):
        for (a, fa), (b, fb) in zip(nodes, nodes[1:]):
            if v <= b or b == nodes[-1][0]:
                return fa + (v - a) * (fb - fa) / (b - a)
    return f


def shape_to_hitbox(body, heights, lamp, waist=()):
    """Entwurf auf die Hitbox bringen.

    heights = Stuetzstellen (z alt, z neu); lamp = Massstab runder Teile;
    waist = (x alt, Faktor): zusaetzliche Breite zwischen den Raedern.
    """
    objs = list(car.objects)
    # Rohrrahmen: die Wanne ist kuerzer als der Radstand, daher alle Teile messen
    xs = [v.co.x for o in (objs if waist else [body]) for v in o.data.vertices]
    xn = [(min(xs), ENDS[1]), (AXLES["r"][0], PHYSICS[1][0]), (AXLES["f"][0], PHYSICS[0][0]), (max(xs), ENDS[0])]
    fx, fz = lerp_map(xn), lerp_map(heights)
    fy = lerp_map(sorted(waist)) if waist else (lambda x: 1.0)
    clamp = (min(x for x, _ in waist), max(x for x, _ in waist)) if waist else (0, 0)

    def move(p):
        return Vector((fx(p.x), p.y * (fy(min(max(p.x, clamp[0]), clamp[1])) if waist else 1.0), fz(p.z)))

    groups = {}
    for o in objs:
        if "rigid" in o:
            groups.setdefault(o["rigid"], []).append(o)
            continue
        # An den Stuetzstellen schneiden: aufgelegte Teile bleiben genau auf der Aussenhaut.
        bm = bmesh.new()
        bm.from_mesh(o.data)
        for axis, nodes in (((1, 0, 0), [x for x, _ in xn[1:3]] + [x for x, _ in waist]), ((0, 0, 1), [z for z, _ in heights[1:-1]])):
            for n in nodes:
                bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], dist=1e-4, plane_co=[n * a for a in axis], plane_no=axis)
        for v in bm.verts:
            v.co = move(v.co)
        bm.to_mesh(o.data)
        bm.free()
    for name, parts in groups.items():
        pts = [v.co for o in parts for v in o.data.vertices]
        mid = Vector([(min(p[i] for p in pts) + max(p[i] for p in pts)) / 2 for i in range(3)])
        new = move(mid)
        reach = max(abs(p.y - mid.y) for p in pts) * lamp
        if abs(new.y) + reach > HALF_W:  # Spiegel buendig mit der Hitbox
            new.y = math.copysign(HALF_W - reach, new.y)
        for o in parts:
            for v in o.data.vertices:
                v.co = new + (v.co - mid) * lamp
    for k, (x, r), w in zip("fr", PHYSICS, WHEEL_WIDTH):
        AXLES[k] = (x, r, w)
    TRACK["y"] = HALF_W - 0.05
    for job in LATER:
        job()


def finish(car_id, style, body, heights=None, lamp=1.0, waist=()):
    """Raeder, Pruefung, GLB, Studio-Szene, auf Wunsch Vorschaubilder."""
    for o in car.objects:
        z = [v.co.z for v in o.data.vertices]
        if min(z) < 1.0 or max(z) > BOX_Z[1] + 0.5:
            print("Error Lage", o.name, round(min(z), 1), round(max(z), 1))
    if heights:
        shape_to_hitbox(body, heights, lamp, waist)
    body = join(list(car.objects), car_id + "_body")
    wheels = [wheel(f"wheel_{k}{'l' if s > 0 else 'r'}", x, r, w, s, style) for k, (x, r, w) in AXLES.items() for s in (1, -1)]
    allo = [body] + wheels
    for o in allo:
        for p in o.data.polygons:
            p.use_smooth = True
        o.data.set_sharp_from_angle(angle=math.radians(32))
    pts = [v.co for o in allo for v in o.data.vertices]
    size = [[round(f(p[i] for p in pts), 2) for f in (min, max)] for i in range(3)]
    print("BOUNDS", size)
    print("TRIS", sum(len(p.vertices) - 2 for o in allo for p in o.data.polygons))
    if size[2][0] < -0.2 or size[2][1] > BOX_Z[1] + 0.5 or max(size[1]) > HALF_W + 0.5:
        raise RuntimeError(f"Zu hoch, zu breit oder im Boden: {size}")
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT")
    for o in allo:
        o.select_set(True)
    bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, car_id + ".glb"), export_format="GLB", use_selection=True)
    bpy.ops.object.select_all(action="DESELECT")
    studio(car_id)
    print("OK", car_id)


def studio(car_id):
    room = bpy.data.collections.new("Studio")
    overlay = bpy.data.collections.new("Hitbox")
    scene.collection.children.link(room)
    scene.collection.children.link(overlay)

    def add(name, data, at, aim=None):
        o = bpy.data.objects.new(name, data)
        room.objects.link(o)
        o.location = at
        if aim is not None:
            o.rotation_euler = (Vector(aim) - Vector(at)).to_track_quat("-Z", "Y").to_euler()
        o.hide_select = data.id_type != "CAMERA"
        return o

    me = bpy.data.meshes.new("floor")
    me.from_pydata([(-3000, -3000, 0), (3000, -3000, 0), (3000, 3000, 0), (-3000, 3000, 0)], [], [(0, 1, 2, 3)])
    material("Floor", (0.10, 0.105, 0.115), 0.5)
    me.materials.append(MATS["Floor"])
    add("floor", me, (0, 0, -0.05))
    for name, at, energy, size in (("key", (120, 190, 230), 620000, 170), ("fill", (190, -190, 120), 330000, 200), ("back", (-230, 30, 170), 420000, 150)):
        light = bpy.data.lights.new(name, "AREA")
        light.energy, light.size = energy, size
        add(name, light, at, (0, 0, 25))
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
    for x, r in PHYSICS:
        for s in (1, -1):
            line("physics_wheel", [(x + r * math.cos(a), s * (HALF_W + 0.8), r + r * math.sin(a)) for a in [math.radians(10 * i) for i in range(36)]], True, "PhysicsWheel")

    world = bpy.data.worlds.new("studio")
    world.use_nodes = True
    bg = next(n for n in world.node_tree.nodes if n.type == "BACKGROUND")
    bg.inputs[0].default_value = (0.42, 0.50, 0.62, 1)
    bg.inputs[1].default_value = 0.8
    scene.world = world
    cams = {}
    for name, at in {"front": (215, 165, 100), "rear": (-215, 165, 110), "side": (0, 300, 30), "nose": (285, 40, 60), "top": (0.1, 0, 330)}.items():
        cam = bpy.data.cameras.new(name)
        cam.lens, cam.clip_end = 72, 8000
        cams[name] = add("cam_" + name, cam, at, (0, 0, 25))
    cams["top"].rotation_euler = (0, 0, 0)
    scene.camera = cams["front"]
    scene.view_settings.view_transform = "Khronos PBR Neutral"
    scene.cycles.samples = 40
    scene.cycles.use_denoising = True
    scene.render.resolution_x, scene.render.resolution_y = 960, 640
    scene.render.engine = "BLENDER_EEVEE"
    bpy.context.preferences.filepaths.save_version = 0  # keine .blend1
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, car_id + ".blend"))
    if ARGS:  # Vorschaubilder: <pfad>_<ansicht>.png
        scene.render.engine = "CYCLES"
        prefs = bpy.context.preferences.addons.get("cycles")
        if prefs:
            try:
                prefs.preferences.compute_device_type = "OPTIX"
                prefs.preferences.get_devices()
                for d in prefs.preferences.devices:
                    d.use = True
                scene.cycles.device = "GPU"
            except TypeError:
                pass  # ohne OptiX rechnet die CPU
        base = os.path.splitext(os.path.abspath(ARGS[0]))[0]
        for name, cam in cams.items():
            overlay.hide_render = name not in ("side", "top")
            scene.camera = cam
            scene.render.filepath = f"{base}_{name}.png"
            bpy.ops.render.render(write_still=True)
