"""Bauweise des Keilers fuer weitere eigene Autos: ein glatter Koerper aus einem Kaefig,
ausgestellte Kotfluegel, alles direkt in Endmassen (kein nachtraegliches Strecken).

Kaefig-Station: (x, Boden, Schweller, Flanke, Schulter, Guertel, Dachkante, Mitte z);
Punkte (y, z) der linken Haelfte. Streifen k: 0 Boden, 1 Schweller, 2 untere Flanke,
3 obere Flanke, 4 Schulter, 5 Seitenscheibe, 6 Haube/Dach.
"""
from own_car_kit import *  # noqa: F401,F403
from own_car_kit import _wheel_wells

for _k, (_x, _r), _w in zip("fr", PHYSICS, WHEEL_WIDTH):
    AXLES[_k] = (_x, _r, _w)
TRACK["y"] = HALF_W - 0.05
RING = 14
SLOTS = ["Paint", "Black", "Glass"]


def crease_grid(name, rings, mats, face_mat, creases, levels):
    o = grid(name, rings, mats, face_mat)
    bm = bmesh.new()
    bm.from_mesh(o.data)
    layer = bm.edges.layers.float.get("crease_edge") or bm.edges.layers.float.new("crease_edge")
    bm.verts.ensure_lookup_table()
    for (a, b), c in creases.items():
        e = bm.edges.get((bm.verts[a], bm.verts[b]))
        if e:
            e[layer] = c
    bm.to_mesh(o.data)
    bm.free()
    mod = o.modifiers.new("subsurf", "SUBSURF")
    mod.levels = mod.render_levels = levels
    return apply(o)


def shell(stations, zones, sharp=(0.6, 1.0, 0.95, 0.85, 0.35), hoops=()):
    """Karosserie. zones = [(Felder {(s, k)}, Rahmen, Tiefe, Lackrand, Material)]; s = -1 Bug, -2 Heck.

    hoops = {(Station, k)}: Querkante zwischen Punkt k und k+1 schaerfen (Dachabschluss).
    """
    rings = []
    for x, *half, top in stations:
        left = [(x, y, z) for y, z in half]
        rings.append([(x, 0, half[0][1])] + left + [(x, 0, top)] + [(x, -y, z) for _, y, z in reversed(left)])
    where = {f: i for i, z in enumerate(zones) for f in z[0]}

    def mark(s, i):
        k = 0 if s < 0 else min(i, 13 - i)
        return len(SLOTS) + where[(s, k)] if (s, k) in where else 1 if k in (0, 1) else 0

    creases = {}
    n = len(stations)
    for s in range(n - 1):
        for k, c in zip((2, 3, 4, 5, 6), sharp):
            for i in (k, RING - k):
                creases[(s * RING + i, (s + 1) * RING + i)] = c
    for i in range(RING):
        for base in (0, (n - 1) * RING):
            creases[(base + i, base + (i + 1) % RING)] = 1.0
    for s, k in hoops:
        for a, b in ((k, k + 1), ((RING - k) % RING, RING - k - 1)):
            creases[(s * RING + a, s * RING + b)] = 1.0
            creases[(s * RING + b, s * RING + a)] = 1.0
    o = crease_grid("shell", rings, SLOTS + ["Black"] * len(zones), mark, creases, 2)
    bm = bmesh.new()
    bm.from_mesh(o.data)
    for zi, (_, frame, depth, edge, final) in enumerate(zones):
        todo = {f for f in bm.faces if f.material_index == len(SLOTS) + zi}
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
            if edge:
                for f in bmesh.ops.inset_region(bm, faces=region, thickness=edge, use_even_offset=False)["faces"]:
                    f.material_index = 0
            for f in bmesh.ops.inset_region(bm, faces=region, thickness=frame, depth=depth, use_even_offset=False)["faces"]:
                f.material_index = 1
            for f in region:
                f.material_index = SLOTS.index(final)
    layer = bm.edges.layers.float.get("crease_edge") or bm.edges.layers.float.new("crease_edge")
    bm.normal_update()
    for e in bm.edges:
        border = len({f.material_index for f in e.link_faces}) > 1
        e[layer] = 1.0 if border or (len(e.link_faces) == 2 and e.calc_face_angle(0) > math.radians(28)) else 0.0
    bm.to_mesh(o.data)
    bm.free()
    mod = o.modifiers.new("fine", "SUBSURF")
    mod.levels = mod.render_levels = 1
    return apply(o)


def fender(name, axle, s, y0, a0, a1, crown, gap=1.4, y1=None, steps=7, drop=3.0, mat="Paint", taper=0.3):
    """Geschwungener Kotfluegel wie beim Keiler; Dicke laeuft an beiden Enden aus."""
    ax, wr, _ = AXLES[axle]
    y1 = y1 or HALF_W
    ro = wr + gap
    rings = []
    for i in range(steps):
        t = i / (steps - 1)
        a = math.radians(a0 + (a1 - a0) * t)
        k = taper + (1 - taper) * math.sin(math.pi * (0.10 + 0.80 * t)) ** 0.8
        out = y1 - (1 - k) * drop
        prof = [(ro, y0), (ro, out - 0.5), (ro + 1.0, out), (ro + 1.0 + crown * 0.55 * k, out - 2.4),
                (ro + 1.0 + crown * 0.95 * k, y0 + (y1 - y0) * 0.45), (ro + 1.0 + crown * k, y0)]
        rings.append([(ax + r * math.cos(a), s * y, wr + r * math.sin(a)) for r, y in prof])
    cr = {}
    for i in range(steps - 1):
        for k, c in ((1, 1.0), (2, 1.0), (3, 0.8), (4, 0.2)):
            cr[(i * 6 + k, (i + 1) * 6 + k)] = c
    for base in (0, (steps - 1) * 6):
        for i in range(6):
            cr[(base + i, base + (i + 1) % 6)] = 0.9
    return crease_grid(name, rings, [mat, "Black"], lambda st, i: 1 if i in (0, 1) else 0, cr, 3)


def arms(s, axle, y_in, z=9.0, span=6.0):
    """Doppelquerlenker."""
    ax, r, w = AXLES[axle]
    for x, zi, zo in ((-span, z, r - 2.5), (span, z, r - 2.5), (-span * 0.7, z + 7, r + 2.5), (span * 0.7, z + 7, r + 2.5)):
        sweep("control_arm", [(ax + x, y_in * s, zi), (ax + x * 0.25, (TRACK["y"] - w * 0.75) * s, zo)], 0.85, "Black", 8)


def sill(pts, z0=5.8, z1=10.6):
    """Schweller entlang (x, y aussen), beidseitig."""
    for s in (1, -1):
        rings = [[(x, (y - 8) * s, z0), (x, y * s, z0 + 0.2), (x, (y + 0.8) * s, z0 + 2.4), (x, (y - 1.5) * s, z1), (x, (y - 8) * s, z1)] for x, y in pts]
        grid("sill", rings, ["Black"], bevel=0.4)


def lip(pts, z=5.8, back=9.0, h=1.4):
    """Frontlippe: pts = (x, y) von links nach rechts."""
    grid("lip", [[(x - back, y * 0.9, z + 0.3), (x, y, z), (x + 0.2, y, z + h), (x - back, y * 0.9, z + 2.6)] for x, y in pts], ["Black"], bevel=0.3)


def glow_line(name, skin, view, line, r, mat, off=0.1, k=6, flat=1.3):
    """Lichtleiste auf der Aussenhaut."""
    pts = [skin.at(view, u, v, off) for u, v in dense([Vector(p) for p in line], k)]
    n = len(pts) - 1
    sweep(name, pts, [r * (0.35 + 0.65 * min(1.0, 6 * i / n, 6 * (n - i) / n)) for i in range(n + 1)], mat, 8, flat)


def slats(name, x, w, zs, mat="Rim", depth=2.0, h=0.5):
    for i, z in enumerate(zs):
        box(f"{name}{i}", (x - depth, x), (-w, w), (z, z + h), mat, 0.15)


def wells(body):
    """Radhaeuser schneiden; Kotfluegel bleiben ganz."""
    _wheel_wells(body, 1.4, "Black")
