#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""gen_stadium.py - Stadion-Bauteile fuer Blechfussball (Arbeitstier, 25.12.2026).

Einheiten cm, X/Y horizontal, Z hoch, Ursprung auf dem Boden in der Mitte.
Ausgaben: out/bf_grandstand.obj (Gruppe stands), out/bf_floodlight.obj (floodlight),
out/bf_board.obj (board), jeweils mit .mtl.
"""
import math
import os

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = os.path.join(HERE, "out")


class Part:
    def __init__(self, name, fname):
        self.name = name
        self.fname = fname
        self.v = []
        self.f = []
        self._idx = {}

    def vtx(self, x, y, z):
        key = (round(x, 4), round(y, 4), round(z, 4))
        i = self._idx.get(key)
        if i is None:
            self.v.append((x, y, z))
            i = len(self.v)
            self._idx[key] = i
        return i

    def quad(self, a, b, c, d):
        self.f.append([self.vtx(*a), self.vtx(*b), self.vtx(*c), self.vtx(*d)])

    def tri(self, a, b, c):
        self.f.append([self.vtx(*a), self.vtx(*b), self.vtx(*c)])

    def box(self, x0, x1, y0, y1, z0, z1):
        """Geschlossener achsenparalleler Kasten, Flaechen nach aussen orientiert."""
        c = ((x0 + x1) / 2.0, (y0 + y1) / 2.0, (z0 + z1) / 2.0)
        corner = {
            (0, 0, 0): (x0, y0, z0), (1, 0, 0): (x1, y0, z0),
            (1, 1, 0): (x1, y1, z0), (0, 1, 0): (x0, y1, z0),
            (0, 0, 1): (x0, y0, z1), (1, 0, 1): (x1, y0, z1),
            (1, 1, 1): (x1, y1, z1), (0, 1, 1): (x0, y1, z1),
        }
        faces = [
            [(0, 0, 0), (0, 1, 0), (0, 1, 1), (0, 0, 1)],
            [(1, 0, 0), (1, 0, 1), (1, 1, 1), (1, 1, 0)],
            [(0, 0, 0), (1, 0, 0), (1, 0, 1), (0, 0, 1)],
            [(0, 1, 0), (0, 1, 1), (1, 1, 1), (1, 1, 0)],
            [(0, 0, 0), (0, 1, 0), (1, 1, 0), (1, 0, 0)],
            [(0, 0, 1), (1, 0, 1), (1, 1, 1), (0, 1, 1)],
        ]
        for face in faces:
            pts = [corner[k] for k in face]
            a, b, cc = pts[0], pts[1], pts[2]
            u = (b[0] - a[0], b[1] - a[1], b[2] - a[2])
            v = (cc[0] - a[0], cc[1] - a[1], cc[2] - a[2])
            nrm = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
            mid = ((a[0] + cc[0]) / 2.0 - c[0], (a[1] + cc[1]) / 2.0 - c[1], (a[2] + cc[2]) / 2.0 - c[2])
            if nrm[0] * mid[0] + nrm[1] * mid[1] + nrm[2] * mid[2] < 0:
                pts = list(reversed(pts))
            self.quad(*pts)

    def prism(self, cx, cy, r, z0, z1, seg):
        ring0, ring1 = [], []
        for i in range(seg):
            a = 2.0 * math.pi * i / seg
            x = cx + r * math.cos(a)
            y = cy + r * math.sin(a)
            ring0.append((x, y, z0))
            ring1.append((x, y, z1))
        for i in range(seg):
            j = (i + 1) % seg
            self.quad(ring0[i], ring0[j], ring1[j], ring1[i])
        self.f.append(list(reversed([self.vtx(*p) for p in ring0])))
        self.f.append([self.vtx(*p) for p in ring1])

    def tris(self):
        return sum(len(face) - 2 for face in self.f)

    def write(self, out_dir, mtl_name):
        path = os.path.join(out_dir, self.fname + ".obj")
        with open(path, "w", encoding="utf-8") as f:
            f.write("# Blechfussball stadium part: %s\n" % self.name)
            f.write("mtllib %s.mtl\n" % mtl_name)
            for x, y, z in self.v:
                f.write("v %.3f %.3f %.3f\n" % (x, y, z))
            f.write("g %s\n" % self.name)
            f.write("usemtl %s\n" % mtl_name)
            for face in self.f:
                f.write("f " + " ".join(str(i) for i in face) + "\n")
        with open(os.path.join(out_dir, mtl_name + ".mtl"), "w", encoding="utf-8") as f:
            f.write("newmtl %s\nKd 0.45 0.48 0.52\nKs 0.2 0.2 0.2\nillum 2\n" % mtl_name)


def grandstand():
    p = Part("stands", "bf_grandstand")
    for k in range(6):
        y0 = 150 * k
        z0 = 90 * k
        p.box(-1000, 1000, y0, y0 + 150, z0, z0 + 90)
    p.box(-1000, 1000, 860, 900, 0, 900)
    yF, zF = 250.0, 870.0
    yB, zB = 900.0, 960.0
    t = 20.0
    p.quad((-1000, yF, zF), (1000, yF, zF), (1000, yB, zB), (-1000, yB, zB))
    p.quad((-1000, yF, zF - t), (1000, yF, zF - t), (1000, yB, zB - t), (-1000, yB, zB - t))
    p.quad((-1000, yF, zF), (1000, yF, zF), (1000, yF, zF - t), (-1000, yF, zF - t))
    p.quad((1000, yB, zB), (-1000, yB, zB), (-1000, yB, zB - t), (1000, yB, zB - t))
    p.quad((-1000, yF, zF), (-1000, yB, zB), (-1000, yB, zB - t), (-1000, yF, zF - t))
    p.quad((1000, yB, zB), (1000, yF, zF), (1000, yF, zF - t), (1000, yB, zB - t))
    return p


def floodlight():
    p = Part("floodlight", "bf_floodlight")
    p.box(-200, 200, -200, 200, 0, 60)
    p.prism(0, 0, 22, 60, 2300, 16)
    tilt = math.radians(15.0)
    ct, st = math.cos(tilt), math.sin(tilt)
    top = 2300.0

    def P(l, v, w):
        # l = Breite (X), v = Hoehe (Z), w = Tiefe (Y); Kopf am Masttop um 15 Grad geneigt
        x = l * ct - v * st
        z = top + l * st + v * ct
        return (x, w, z)

    def boxL(l0, l1, v0, v1, w0, w1):
        c = ((l0 + l1) / 2.0, (v0 + v1) / 2.0, (w0 + w1) / 2.0)
        pc = P(*c)
        faces = [
            [(l0, v0, w0), (l0, v1, w0), (l0, v1, w1), (l0, v0, w1)],
            [(l1, v0, w0), (l1, v0, w1), (l1, v1, w1), (l1, v1, w0)],
            [(l0, v0, w0), (l1, v0, w0), (l1, v0, w1), (l0, v0, w1)],
            [(l0, v1, w0), (l0, v1, w1), (l1, v1, w1), (l1, v1, w0)],
            [(l0, v0, w0), (l1, v0, w0), (l1, v1, w0), (l0, v1, w0)],
            [(l0, v0, w1), (l1, v0, w1), (l1, v1, w1), (l0, v1, w1)],
        ]
        for face in faces:
            pts = [P(*q) for q in face]
            a, b, cc = pts[0], pts[1], pts[2]
            u = (b[0] - a[0], b[1] - a[1], b[2] - a[2])
            v = (cc[0] - a[0], cc[1] - a[1], cc[2] - a[2])
            nrm = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
            mx, my, mz = (a[0] + cc[0]) / 2.0, (a[1] + cc[1]) / 2.0, (a[2] + cc[2]) / 2.0
            if nrm[0] * (mx - pc[0]) + nrm[1] * (my - pc[1]) + nrm[2] * (mz - pc[2]) < 0:
                pts = list(reversed(pts))
            p.quad(*pts)

    hw, hh, hd = 130.0, 70.0, 20.0
    boxL(-hw, hw, -hh, hh, -hd, hd)
    lamp_w, lamp_h = 70.0, 60.0
    gap_x = (2 * hw - 3 * lamp_w) / 4.0
    for col in range(3):
        l0 = -hw + gap_x + col * (lamp_w + gap_x)
        for row in range(2):
            v0 = -hh + 10 + row * (lamp_h + 40)
            boxL(l0, l0 + lamp_w, v0, v0 + lamp_h, hd, hd + 10)
    return p


def board():
    p = Part("board", "bf_board")
    p.box(-300, 300, -8, 8, 0, 10)
    p.box(-300, 300, -6, 6, 10, 90)
    return p


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    for part in [grandstand(), floodlight(), board()]:
        part.write(OUT_DIR, part.fname)
        print("%s: %d verts, %d tris" % (part.fname, len(part.v), part.tris()))


if __name__ == "__main__":
    main()
