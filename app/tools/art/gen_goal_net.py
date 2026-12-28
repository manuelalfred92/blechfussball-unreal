#!/usr/bin/env python3
# -*- coding: utf-8 -*-
# gen_goal_net.py - eigenes Tornetz-Mesh fuer Blechfussball (G3, 28.12.2026)
# Ausgabe: out/bf_goal_net.obj (+ .mtl, Material 'goal_net'), Gruppe 'net'.
# Einheiten: cm. X vorn (Tiefe ins Tor +X), Y rechts, Z hoch. Ursprung = Torlinienmitte am Boden.
# +X-Tor (Arena P11-6, x1,15): Oeffnung X=0, Breite Y +-1026,66825, Hoehe Z 0..642,775,
# Tiefe X bis 1012. Die Panel-Ebenen sind um BULGE=30 eingerueckt und woelben sich
# nach aussen bis genau an die Torraum-Grenzen (W/H/D). Raster 50 cm (nur fuer die
# Woelbung; Netz ist glatt), feine Maschen erzeugt das Masken-Material M_BFNet:
# UV = Rasterzelle (i, j), Material kachelt mit Tiles pro Zelle.
import os

W = 1026.66825   # GoalHalfWidth (P11-6)
H = 642.775      # GoalHeight
D = 1012.0       # GoalDepth (P11-6)
BULGE = 30.0
MESH = 50.0
W0 = W - BULGE
H0 = H - BULGE
D0 = D - BULGE

NU_BACK = max(1, int(round(2.0 * W0 / MESH)))
NV_BACK = max(1, int(round(H0 / MESH)))
NU_SIDE = max(1, int(round(D0 / MESH)))
NV_SIDE = NV_BACK
NU_ROOF = NU_SIDE
NV_ROOF = NU_BACK

vtx = []     # (x, y, z)
uvs = []     # (u, v)
_index = {}
tris = []


def vert(p, uv):
    key = (round(p[0], 3), round(p[1], 3), round(p[2], 3), round(uv[0], 3), round(uv[1], 3))
    i = _index.get(key)
    if i is None:
        i = len(vtx)
        _index[key] = i
        vtx.append(p)
        uvs.append(uv)
    return i


def quad_grid(panel, nu, nv):
    for j in range(nv):
        for i in range(nu):
            a = panel(i, j)
            b = panel(i + 1, j)
            c = panel(i + 1, j + 1)
            d = panel(i, j + 1)
            ia = vert(a, (float(i), float(j)))
            ib = vert(b, (float(i + 1), float(j)))
            ic = vert(c, (float(i + 1), float(j + 1)))
            id_ = vert(d, (float(i), float(j + 1)))
            tris.append((ia, ib, ic))
            tris.append((ia, ic, id_))


def back_panel(i, j):
    u = i / float(NU_BACK)
    v = j / float(NV_BACK)
    y = -W0 + 2.0 * W0 * u
    z = H0 * v
    x = D0 + BULGE * (1.0 - (y / W0) ** 2) * (1.0 - (z / H0) ** 2)
    return (x, y, z)


def side_panel(sign):
    def f(i, j):
        u = i / float(NU_SIDE)
        v = j / float(NV_SIDE)
        x = D0 * u
        z = H0 * v
        y = sign * (W0 + BULGE * (1.0 - (x / D0) ** 2) * (1.0 - (z / H0) ** 2))
        return (x, y, z)
    return f


def roof_panel(i, j):
    u = i / float(NU_ROOF)
    v = j / float(NV_ROOF)
    x = D0 * u
    y = -W0 + 2.0 * W0 * v
    z = H0 + BULGE * (1.0 - (x / D0) ** 2) * (1.0 - (y / W0) ** 2)
    return (x, y, z)


quad_grid(back_panel, NU_BACK, NV_BACK)
quad_grid(side_panel(1.0), NU_SIDE, NV_SIDE)
quad_grid(side_panel(-1.0), NU_SIDE, NV_SIDE)
quad_grid(roof_panel, NU_ROOF, NV_ROOF)

assert len(tris) <= 8000, 'too many triangles: %d' % len(tris)
for v in vtx:
    assert v[0] >= -1e-6, 'vertex behind goal line: %s' % (v,)

out_dir = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'out')
os.makedirs(out_dir, exist_ok=True)
path = os.path.join(out_dir, 'bf_goal_net.obj')
with open(path, 'w', encoding='utf-8') as fobj:
    fobj.write('# Blechfussball goal net (self-made, G3)\n')
    fobj.write('mtllib bf_goal_net.mtl\n')
    fobj.write('g net\n')
    fobj.write('usemtl goal_net\n')
    for x, y, z in vtx:
        fobj.write('v %.3f %.3f %.3f\n' % (x, y, z))
    for u, v in uvs:
        fobj.write('vt %.4f %.4f\n' % (u, v))
    for a, b, c in tris:
        fobj.write('f %d/%d %d/%d %d/%d\n' % (a + 1, a + 1, b + 1, b + 1, c + 1, c + 1))

mtl = os.path.join(out_dir, 'bf_goal_net.mtl')
with open(mtl, 'w', encoding='utf-8') as fobj:
    fobj.write('newmtl goal_net\nKd 0.80 0.82 0.85\nKa 0.1 0.1 0.1\nKs 0.0 0.0 0.0\nNs 10\n')

print('wrote', path, os.path.getsize(path), 'bytes')
print('verts', len(vtx), 'vt', len(uvs), 'tris', len(tris),
      '(back %dx%d, side %dx%d, roof %dx%d)' % (NU_BACK, NV_BACK, NU_SIDE, NV_SIDE, NU_ROOF, NV_ROOF))
