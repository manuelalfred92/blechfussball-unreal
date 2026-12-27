#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""gen_car_v2.py - Karosserie v2 (runde Blechform, Arbeitstier 25.12.2026).

Einheiten cm, X vorn, Y rechts, Z hoch, Fahrzeugursprung; Boden lokal z=-17,01.
Huellbox X -46.378..74.130, Y +/-43.350, Z 1.425..40.085.
Gruppen: body, glass, wheel_FL/FR/RL/RR.
"""
import math
import os

OUT_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out")
HB_X0, HB_X1 = -46.378, 74.130
HB_Y = 43.350
HB_Z0, HB_Z1 = 1.425, 40.085
FLOOR_Z = -17.01
WHEEL_SEGMENTS = 16
HALF_WIDE = 7.0
SEG = 80


def _sgn(v):
    return 1.0 if v > 0 else (-1.0 if v < 0 else 0.0)


def ring(x, hy, hz, cz, e, seg):
    zmin = HB_Z0 + 0.01
    pts = []
    for i in range(seg):
        a = 2.0 * math.pi * i / seg
        c, s = math.cos(a), math.sin(a)
        y = hy * abs(c) ** e * _sgn(c)
        z = cz + hz * abs(s) ** e * _sgn(s)
        if z < zmin:
            z = zmin
        pts.append((x, y, z))
    return pts


STATIONS = [
    (+62.00, 14.00, 9.00, 12.00, 2.2),
    (+46.00, 30.00, 10.50, 12.50, 1.9),
    (+30.00, 38.00, 11.50, 13.00, 1.8),
    (+14.00, 43.35, 12.00, 13.50, 1.7),
    (+02.00, 43.35, 12.20, 13.60, 1.7),
    (-16.00, 43.35, 12.00, 13.40, 1.7),
    (-30.00, 40.00, 11.00, 12.80, 1.8),
    (-44.00, 30.00, 10.00, 12.20, 2.0),
]

ROOF = [
    (+30.00, 31.00, 7.00, 34.00),
    (+16.00, 32.00, 8.40, 34.00),
    (+02.00, 32.00, 8.75, 34.00),
    (-14.00, 31.00, 8.40, 33.60),
    (-26.00, 28.00, 6.00, 32.50),
    (-39.00, 24.00, 3.00, 31.70),
]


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
    allpts = [(st[0], st[1], st[3]) for st in STATIONS] + [(r[0], r[1], r[3]) for r in ROOF]
    m.set_centroid([(sum(p[0] for p in allpts) / len(allpts),
                     sum(p[1] for p in allpts) / len(allpts),
                     sum(p[2] for p in allpts) / len(allpts))])
    SEGH = SEG // 2
    hrows = [ring(x, hy, hz, cz, e, SEG) for x, hy, hz, cz, e in STATIONS]
    m.tube(hrows)
    m.cap(hrows[0], (HB_X1, 0.0, STATIONS[0][3]))
    m.cap(hrows[-1], (HB_X0, 0.0, STATIONS[-1][3]))

    rrows = []
    for x, hy, hz, cz in ROOF:
        bulge = min(3.2, HB_Z1 - (cz + hz))
        pts = [(x, 0.0, cz + hz + bulge)]
        for i in range(1, SEGH):
            a = math.pi * i / SEGH
            c, s = math.cos(a), math.sin(a)
            yy = hy * abs(c) ** 1.7 * _sgn(c)
            zz = cz + hz * (abs(s) ** 1.7) + bulge * (abs(s) ** 1.7)
            pts.append((x, yy, zz))
        rrows.append(pts)
    for i in range(len(rrows) - 1):
        r1, r2 = rrows[i], rrows[i + 1]
        for j in range(len(r1) - 1):
            m.quad(r1[j], r1[j + 1], r2[j + 1], r2[j])
    apex_f = (ROOF[0][0] + 4.0, ROOF[0][1] * 0.55, ROOF[0][2] + 1.5)
    for j in range(len(rrows[0]) - 1):
        m.tri(apex_f, rrows[0][j], rrows[0][j + 1])
    apex_r = (ROOF[-1][0] - 4.0, ROOF[-1][1] * 0.55, ROOF[-1][2] + 1.0)
    for j in range(len(rrows[-1]) - 1):
        m.tri(apex_r, rrows[-1][j + 1], rrows[-1][j])

    # Unterboden-Schuerzen (unter der Huellbox bis Bodenebene; Optik)
    for s in (+1, -1):
        m.quad((46.0, s * 38.0, 1.42), (46.0, s * 38.0, FLOOR_Z + 0.1),
               (-28.0, s * 42.5, FLOOR_Z + 0.1), (-28.0, s * 42.5, 1.44))
    m.quad((73.9, 18.0, 1.42), (73.9, -18.0, 1.42),
           (46.0, -38.0, FLOOR_Z + 0.1), (46.0, 38.0, FLOOR_Z + 0.1))
    m.quad((-45.9, 34.0, 1.42), (-45.9, -34.0, 1.42),
           (-28.0, -42.5, FLOOR_Z + 0.1), (-28.0, 42.5, FLOOR_Z + 0.1))


def build_glass(m):
    m.begin("glass")
    gp = [(+36.0, -27.0, 24.5), (+36.0, +27.0, 24.5), (+28.0, -29.5, 34.0),
          (+28.0, +29.5, 34.0), (-39.0, -36.4, 37.7), (-39.0, +36.4, 37.7),
          (-26.0, -28.0, 31.5), (-26.0, +28.0, 31.5)]
    m.set_centroid(gp)

    def ribbon(a0, a1, b0, b1, n):
        for i in range(n):
            t0, t1 = i / n, (i + 1) / n
            p0 = [a0[k] + (b0[k] - a0[k]) * t0 for k in range(3)]
            p1 = [a1[k] + (b1[k] - a1[k]) * t0 for k in range(3)]
            q0 = [a0[k] + (b0[k] - a0[k]) * t1 for k in range(3)]
            q1 = [a1[k] + (b1[k] - a1[k]) * t1 for k in range(3)]
            m.quad(p0, p1, q1, q0)

    ribbon((+36.0, -27.0, 24.5), (+36.0, +27.0, 24.5),
           (+28.0, -29.5, 34.0), (+28.0, +29.5, 34.0), 12)
    ribbon((-39.0, -36.4, 37.7), (-39.0, +36.4, 37.7),
           (-26.0, -28.0, 31.5), (-26.0, +28.0, 31.5), 10)
    for s in (+1, -1):
        ribbon((+16.0, s * 36.5, 24.0), (+2.0, s * 37.5, 24.0),
               (+16.0, s * 36.5, 32.5), (+2.0, s * 37.5, 32.5), 8)


def build_wheels(m):
    for name, cx, r, y in [
        ("wheel_FL", 51.25, 12.5, 25.9),
        ("wheel_FR", 51.25, 12.5, -25.9),
        ("wheel_RL", -33.75, 15.0, 29.5),
        ("wheel_RR", -33.75, 15.0, -29.5),
    ]:
        m.begin(name)
        cz = r + FLOOR_Z
        ring_pts = []
        for i in range(WHEEL_SEGMENTS):
            a = 2.0 * math.pi * i / WHEEL_SEGMENTS
            ring_pts.append((cx + r * math.cos(a), y - HALF_WIDE, cz + r * math.sin(a)))
        m.set_centroid([(cx, y, cz)])
        for i in range(WHEEL_SEGMENTS):
            j = (i + 1) % WHEEL_SEGMENTS
            m.quad(ring_pts[i], ring_pts[j],
                   (ring_pts[j][0], y + HALF_WIDE, ring_pts[j][2]),
                   (ring_pts[i][0], y + HALF_WIDE, ring_pts[i][2]))
        for yy in (y - HALF_WIDE, y + HALF_WIDE):
            for i in range(WHEEL_SEGMENTS):
                j = (i + 1) % WHEEL_SEGMENTS
                m.tri((cx, yy, cz), ring_pts[i], ring_pts[j])


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    m = Mesh()
    build_body(m)
    build_glass(m)
    build_wheels(m)
    m.finish()
    path = os.path.join(OUT_DIR, "bf_car_v2.obj")
    mtl_path = os.path.join(OUT_DIR, "bf_car_v2.mtl")
    voff = 0
    with open(path, "w", encoding="utf-8") as f:
        f.write("mtllib bf_car_v2.mtl\n")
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
            kd = (0.10, 0.15, 0.22) if name == "glass" else ((0.05, 0.05, 0.05) if name.startswith("wheel") else (0.20, 0.45, 0.80))
            f.write(f"newmtl {name}\nKd {kd[0]} {kd[1]} {kd[2]}\nKs 0.30 0.30 0.30\nillum 2\n\n")
    body = m.groups["body"][1]
    glass = m.groups["glass"][1]
    wheels = sum(len(m.groups[n][1]) for n in ("wheel_FL", "wheel_FR", "wheel_RL", "wheel_RR"))
    tb = sum(len(face) - 2 for face in body + glass)
    print(f"body+glass triangles: {tb}")
    print(f"wheels combined:      {wheels}")
    print("written:", path)


if __name__ == "__main__":
    main()
