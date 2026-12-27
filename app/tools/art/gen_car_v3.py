#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""gen_car_v3.py - Hatchback v3 nach Nutzer-Vorlage (Fahrtest-Feedback 6).

Kompakter 5-tueriger Hatchback (Golf/Polo-Art): runde Motorhaube, hohe
Kabine mit grosser Windschutzscheibe, dunklen Seiten- und Heckscheiben,
schwarzen Raedern, Aussenspiegeln, Tuergriffen, Frontgrille/Stoessstange
und Scheinwerfern. Weich/rund, Low-Poly, eigene prozedurale Erzeugung,
keine Fremd-/RL-Assets.

Einheiten cm, X vorn, Y rechts, Z hoch, Fahrzeugursprung = Sim-Ursprung.
Boden lokal z = -17,01 (wie bisher). Mesh in Endgroesse:
X -80..+80 (Mitte 0), Y +/-42, Dach lokal Z 55,0 = 72,01 cm ueber Boden.
Feedback 7: alle X-Koordinaten um -10 verschoben (zentriert).
CarVisualScale = 1,1 / CarVisualHeightScale = 1,0.
Gruppen: body, glass, wheel_FL/FR/RL/RR, details.
Raeder: vorn X +40, hinten X -50, Radius 16, Breite 14, Y +/-36.
"""
import math
import os

OUT_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out")
FLOOR_Z = -17.01
WHEEL_SEGMENTS = 20
HALF_WIDE = 7.0

# Unterer Koerper: (x, halbe Breite, halbe Hoehe, Mitten-Z, Exponent)
# Exponent < 1.5: eher flache Flanken, abgerundete Schultern (Hatchback,
# nicht Blob). Unterkante ca. Z -1,5, Gurtlinie ca. Z 25-26.
LOWER = [
    (+80.00, 16.0, 7.5, 11.0, 1.9),
    (+74.00, 30.0, 9.5, 11.0, 1.7),
    (+64.00, 38.5, 11.5, 11.5, 1.5),
    (+52.00, 41.0, 12.5, 11.5, 1.3),
    (+40.00, 42.0, 13.0, 12.0, 1.2),
    (+25.00, 42.0, 13.5, 12.5, 1.1),
    (+08.00, 42.0, 13.5, 12.5, 1.1),
    (-10.00, 42.0, 13.5, 12.5, 1.1),
    (-28.00, 41.5, 13.5, 12.5, 1.1),
    (-45.00, 41.0, 13.5, 12.5, 1.1),
    (-60.00, 40.0, 13.0, 12.5, 1.2),
    (-72.00, 36.5, 12.0, 12.0, 1.4),
    (-80.00, 24.0, 8.5, 11.5, 1.8),
]
# Kabine (Greenhouse): flachere Querschnitte (Exponent 0,7) fuer flaches
# Dach und eher senkrechte Seiten - der eigentliche Hatchback-Look.
# Dach lokal Z 55,0 (72,01 cm ueber Boden), Gurtlinie ca. Z 24-26.
CABIN = [
    (+34.00, 28.0, 11.0, 34.5),
    (+26.00, 32.0, 13.5, 37.5),
    (+14.00, 34.0, 15.0, 39.5),
    (+00.00, 34.5, 15.5, 39.5),
    (-16.00, 34.5, 15.5, 39.5),
    (-32.00, 34.0, 15.0, 39.5),
    (-48.00, 33.5, 14.5, 39.5),
    (-60.00, 32.0, 14.0, 39.0),
    (-70.00, 30.5, 13.0, 38.5),
    (-76.00, 28.5, 11.5, 37.5),
]
CABIN_EXP = 0.7


def _sgn(v):
    return 1.0 if v > 0 else (-1.0 if v < 0 else 0.0)


def ring(x, hy, hz, cz, e, seg):
    pts = []
    for i in range(seg):
        a = 2.0 * math.pi * i / seg
        c, s = math.cos(a), math.sin(a)
        y = hy * abs(c) ** e * _sgn(c)
        z = cz + hz * abs(s) ** e * _sgn(s)
        pts.append((x, y, z))
    return pts


def sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


class Mesh:
    def __init__(self):
        self.groups = {}
        self.order = []
        self.cur_name = None
        self.cur_v = []
        self.cur_f = []
        self.centroid = None

    def begin(self, name):
        if self.cur_name:
            self._flush()
        self.cur_name = name
        self.cur_v, self.cur_f = [], []
        self.centroid = None

    def _flush(self):
        if self.cur_name:
            if self.cur_name not in self.groups:
                self.order.append(self.cur_name)
            self.groups[self.cur_name] = (self.cur_v, self.cur_f)
        self.cur_name = None

    def set_centroid(self, pts):
        n = len(pts)
        self.centroid = tuple(sum(p[k] for p in pts) / n for k in range(3))

    def vtx(self, p):
        key = (round(p[0], 4), round(p[1], 4), round(p[2], 4))
        for i, q in enumerate(self.cur_v):
            if (round(q[0], 4), round(q[1], 4), round(q[2], 4)) == key:
                return i + 1
        self.cur_v.append(p)
        return len(self.cur_v)

    def add_face(self, idxs):
        pts = [self.cur_v[i - 1] for i in idxs]
        c = self.centroid
        mid = tuple(sum(p[k] for p in pts) / len(pts) for k in range(3))
        n = cross(sub(pts[1], pts[0]), sub(pts[2], pts[0]))
        if dot(n, sub(mid, c)) < 0:
            idxs = list(reversed(idxs))
        self.cur_f.append(idxs)

    def quad(self, a, b, c, d):
        self.add_face([self.vtx(a), self.vtx(b), self.vtx(c), self.vtx(d)])

    def tri(self, a, b, c):
        self.add_face([self.vtx(a), self.vtx(b), self.vtx(c)])

    def tube(self, rows):
        for r1, r2 in zip(rows, rows[1:]):
            n = len(r1)
            for j in range(n):
                k = (j + 1) % n
                self.quad(r1[j], r1[k], r2[k], r2[j])

    def cap(self, ring_pts, apex):
        n = len(ring_pts)
        for j in range(n):
            self.tri(apex, ring_pts[j], ring_pts[(j + 1) % n])

    def finish(self):
        self._flush()


def build_body(m):
    m.begin("body")
    allpts = [(st[0], st[1], st[3]) for st in LOWER] + [(r[0], r[1], r[3]) for r in CABIN]
    m.set_centroid([(sum(p[0] for p in allpts) / len(allpts),
                     sum(p[1] for p in allpts) / len(allpts),
                     sum(p[2] for p in allpts) / len(allpts))])
    hrows = [ring(x, hy, hz, cz, e, 48) for x, hy, hz, cz, e in LOWER]
    m.tube(hrows)
    m.cap(hrows[0], (LOWER[0][0], 0.0, LOWER[0][3]))
    m.cap(hrows[-1], (LOWER[-1][0], 0.0, LOWER[-1][3]))
    crows = [ring(x, hy, hz, cz, CABIN_EXP, 40) for x, hy, hz, cz in CABIN]
    m.tube(crows)
    m.cap(crows[0], (CABIN[0][0], 0.0, CABIN[0][3]))
    m.cap(crows[-1], (CABIN[-1][0], 0.0, CABIN[-1][3]))


def _ribbon(m, a0, a1, b0, b1, n):
    """Flache Scheibe zwischen Unterkante a0->a1 und Oberkante b0->b1."""
    for i in range(n):
        t0, t1 = i / n, (i + 1) / n
        p0 = tuple(a0[k] + (b0[k] - a0[k]) * t0 for k in range(3))
        p1 = tuple(a1[k] + (b1[k] - a1[k]) * t0 for k in range(3))
        q0 = tuple(a0[k] + (b0[k] - a0[k]) * t1 for k in range(3))
        q1 = tuple(a1[k] + (b1[k] - a1[k]) * t1 for k in range(3))
        m.quad(p0, p1, q1, q0)


def build_glass(m):
    m.begin("glass")
    m.set_centroid([(0.0, 0.0, 35.0)])
    # Windschutzscheibe: flache, leicht nach aussen versetzte Scheibe auf
    # der vorderen Kabinenneigung (sichtbar von vorn / 3/4).
    _ribbon(m,
            (+33.5, -22.5, 27.3), (+33.5, +22.5, 27.3),
            (+20.5, -26.0, 52.3), (+20.5, +26.0, 52.3), 6)
    # Heckscheibe: senkrechte Ebene knapp hinter der hinteren Kabinen-
    # flaeche (x = -76), breiter oben als unten.
    _ribbon(m,
            (-77.0, -16.0, 28.5), (-77.0, +16.0, 28.5),
            (-77.0, -21.0, 44.0), (-77.0, +21.0, 44.0), 4)
    # Seitenfenster: Gitter (3 Z-Reihen, 5 X-Stationen), die der
    # Kabinenflanke mit ca. 0,5-1 cm Abstand folgen. Pro Station eigene
    # Y-Werte, weil die Kabine hinten schmaler wird.
    stations = [
        # x, y_unten (Z 28), y_mitte (Z 36), y_oben (Z 46)
        (+18.0, 28.6, 33.0, 30.4),
        (+02.0, 28.8, 33.4, 30.6),
        (-16.0, 28.8, 33.4, 30.6),
        (-34.0, 28.5, 33.2, 30.4),
        (-56.0, 27.4, 31.8, 29.2),
    ]
    for s in (+1, -1):
        rows = [[(x, s * y, z) for x, y in zip([st[0] for st in stations],
                                               [st[k] for st in stations])]
                for k, z in ((1, 28.0), (2, 36.0), (3, 46.0))]
        # rows[k] gehoert zu Z 28 / 36 / 46
        for r1, r2 in zip(rows, rows[1:]):
            for j in range(len(r1) - 1):
                m.quad(r1[j], r1[j + 1], r2[j + 1], r2[j])


def build_wheels(m):
    for name, cx, y in [
        ("wheel_FL", 40.0, 36.0),
        ("wheel_FR", 40.0, -36.0),
        ("wheel_RL", -50.0, 36.0),
        ("wheel_RR", -50.0, -36.0),
    ]:
        m.begin(name)
        r = 16.0
        cz = r + FLOOR_Z  # -1,01
        m.set_centroid([(cx, y, cz)])
        ring_pts = []
        for i in range(WHEEL_SEGMENTS):
            a = 2.0 * math.pi * i / WHEEL_SEGMENTS
            ring_pts.append((cx + r * math.cos(a), y - HALF_WIDE, cz + r * math.sin(a)))
        for i in range(WHEEL_SEGMENTS):
            j = (i + 1) % WHEEL_SEGMENTS
            m.quad(ring_pts[i], ring_pts[j],
                   (ring_pts[j][0], y + HALF_WIDE, ring_pts[j][2]),
                   (ring_pts[i][0], y + HALF_WIDE, ring_pts[i][2]))
        for yy in (y - HALF_WIDE, y + HALF_WIDE):
            for i in range(WHEEL_SEGMENTS):
                j = (i + 1) % WHEEL_SEGMENTS
                m.tri((cx, yy, cz), ring_pts[i], ring_pts[j])
        # Felge: etwas breiter als der Reifen, kleiner Radius, dunkel.
        hr = 8.0
        hub = []
        for i in range(WHEEL_SEGMENTS):
            a = 2.0 * math.pi * i / WHEEL_SEGMENTS
            hub.append((cx + hr * math.cos(a), y - HALF_WIDE - 0.4, cz + hr * math.sin(a)))
        for i in range(WHEEL_SEGMENTS):
            j = (i + 1) % WHEEL_SEGMENTS
            m.quad(hub[i], hub[j],
                   (hub[j][0], y + HALF_WIDE + 0.4, hub[j][2]),
                   (hub[i][0], y + HALF_WIDE + 0.4, hub[i][2]))
        for yy in (y - HALF_WIDE - 0.4, y + HALF_WIDE + 0.4):
            for i in range(WHEEL_SEGMENTS):
                j = (i + 1) % WHEEL_SEGMENTS
                m.tri((cx, yy, cz), hub[i], hub[j])


def _box(m, cx, cy, cz, dx, dy, dz):
    """Achsenparalleler Kasten (6 Flaechen); Orientierung ueber Centroid."""
    x0, x1 = cx - dx / 2.0, cx + dx / 2.0
    y0, y1 = cy - dy / 2.0, cy + dy / 2.0
    z0, z1 = cz - dz / 2.0, cz + dz / 2.0
    # 8 Ecken
    c = [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0),
         (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)]
    m.quad(c[0], c[1], c[2], c[3])  # unten
    m.quad(c[4], c[7], c[6], c[5])  # oben
    m.quad(c[0], c[4], c[5], c[1])  # y0
    m.quad(c[3], c[2], c[6], c[7])  # y1
    m.quad(c[0], c[3], c[7], c[4])  # x0
    m.quad(c[1], c[5], c[6], c[2])  # x1


def _arch(m, cx, cy, cz):
    """Radkasten-Bogen: Halbring (Tube, Radius 19,5, Rohr 1,3) um ein Rad,
    in der X-Z-Ebene auf der Flanke (Y = +/-41,5), nur obere Haelfte."""
    R = 19.5
    tube_r = 1.3
    seg, cross_seg = 12, 6
    rows = []
    for i in range(seg + 1):
        a = math.pi * (0.08 + 0.84 * i / seg)  # 14..166 Grad (oben)
        radial = (math.cos(a), 0.0, math.sin(a))
        center = (cx + R * radial[0], cy, cz + R * radial[2])
        row = []
        for k in range(cross_seg):
            phi = 2.0 * math.pi * k / cross_seg
            off = (tube_r * math.cos(phi) * radial[0],
                   tube_r * math.sin(phi),
                   tube_r * math.cos(phi) * radial[2])
            row.append(tuple(center[d] + off[d] for d in range(3)))
        rows.append(row)
    m.tube(rows)


def build_details(m):
    m.begin("details")
    m.set_centroid([(0.0, 0.0, 15.0)])
    for s in (+1, -1):
        # Aussenspiegel (vordere Kabinenecke, kurzer Stiel durch Ueberlapp)
        _box(m, 22.0, s * 34.8, 32.0, 4.0, 4.0, 3.2)
        _box(m, 22.0, s * 32.0, 31.0, 3.0, 3.0, 1.6)
        # Tuergriffe (zwei Tueren je Seite, auf der Flanke)
        for hx in (0.0, -28.0):
            _box(m, hx, s * 41.5, 16.0, 6.5, 1.2, 1.4)
        # Scheinwerfer vorn / Schlussleuchten hinten
        _box(m, 76.0, s * 23.0, 16.5, 5.0, 9.0, 3.5)
        _box(m, -80.5, s * 18.0, 14.0, 2.0, 10.0, 4.0)
        # Radkaesten (Flanke, ueber den Raedern)
        _arch(m, 40.0, s * 41.5, -1.01)
        _arch(m, -50.0, s * 41.5, -1.01)
    # Frontgrille, Stoessstangen vorn/hinten
    _box(m, 79.5, 0.0, 13.5, 2.5, 30.0, 6.0)
    _box(m, 77.5, 0.0, 7.0, 4.0, 40.0, 4.5)
    _box(m, -79.5, 0.0, 7.0, 4.0, 36.0, 4.5)


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    m = Mesh()
    build_body(m)
    build_glass(m)
    build_wheels(m)
    build_details(m)
    m.finish()
    path = os.path.join(OUT_DIR, "bf_car_v3.obj")
    mtl_path = os.path.join(OUT_DIR, "bf_car_v3.mtl")
    voff = 0
    with open(path, "w", encoding="utf-8") as f:
        f.write("mtllib bf_car_v3.mtl\n")
        for name in m.order:
            verts, faces = m.groups[name]
            f.write(f"g {name}\n")
            f.write(f"usemtl {name}\n")
            for p in verts:
                f.write(f"v {p[0]:.4f} {p[1]:.4f} {p[2]:.4f}\n")
            for face in faces:
                f.write("f " + " ".join(str(i + voff) for i in face) + "\n")
            voff += len(verts)
    with open(mtl_path, "w", encoding="utf-8") as f:
        for name in m.order:
            if name == "glass":
                kd = (0.10, 0.13, 0.18)
            elif name.startswith("wheel"):
                kd = (0.05, 0.05, 0.06)
            elif name == "details":
                kd = (0.18, 0.19, 0.22)
            else:
                kd = (0.45, 0.70, 0.95)
            f.write(f"newmtl {name}\nKd {kd[0]} {kd[1]} {kd[2]}\nKs 0.30 0.30 0.30\nillum 2\n\n")
    def tris(name):
        return sum(len(face) - 2 for face in m.groups[name][1])
    print(f"body triangles:    {tris('body')}")
    print(f"glass triangles:   {tris('glass')}")
    print(f"details triangles: {tris('details')}")
    print(f"wheels combined:   {sum(tris(n) for n in ('wheel_FL', 'wheel_FR', 'wheel_RL', 'wheel_RR'))}")
    print("written:", path)


if __name__ == "__main__":
    main()
