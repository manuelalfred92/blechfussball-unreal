# gen_goal_net.py - eigenes Tornetz-Mesh fuer Blechfussball (Arbeitstier, 25.12.2026)
# Ausgabe: out/bf_goal_net.obj (+ .mtl, Material 'goal_net'), Gruppe 'net'.
# Einheiten: cm. X vorn (Tiefe ins Tor +X), Y rechts, Z hoch. Ursprung = Torlinienmitte am Boden.
# +X-Tor: Oeffnung X=0, Breite Y +-892,755, Hoehe Z 0..642,775, Tiefe X bis 880.
# Rueckwand, Seiten und Dach leicht nach aussen gewoelbt (30 cm). Raster ~15 cm, Schachbrett-Dreiecke.

import os

W = 892.755
H = 642.775
D = 880.0
BULGE = 30.0
MESH = 15.0

verts = []
tris = []


def tri(p1, p2, p3):
    verts.extend([p1, p2, p3])
    tris.append((len(verts) - 3, len(verts) - 2, len(verts) - 1))


def grid_panel(panel, nu, nv, parity):
    for j in range(nv):
        for i in range(nu):
            if (i + j) % 2 != parity:
                continue
            a = panel(i, j)
            b = panel(i + 1, j)
            c = panel(i + 1, j + 1)
            d = panel(i, j + 1)
            if parity == 0:
                tri(a, b, c)
            else:
                tri(b, c, d)


def back_panel(u, v):
    y = -W + 2.0 * W * u / NU_BACK
    z = H * v / NV_BACK
    x = D + BULGE * (1.0 - (y / W) ** 2) * (1.0 - (z / H) ** 2)
    return (x, y, z)


def side_panel(sign):
    def f(u, v):
        x = D * u / NU_SIDE
        z = H * v / NV_SIDE
        y = sign * (W + BULGE * (1.0 - (x / D) ** 2) * (1.0 - (z / H) ** 2))
        return (x, y, z)
    return f


def roof_panel():
    def f(u, v):
        x = D * u / NU_ROOF
        y = -W + 2.0 * W * v / NV_ROOF
        z = H + BULGE * (1.0 - (x / D) ** 2) * (1.0 - (y / W) ** 2)
        return (x, y, z)
    return f


def grid_dims(L1, L2):
    return max(1, int(L1 // MESH)), max(1, int(L2 // MESH))


NU_BACK, NV_BACK = grid_dims(2 * W, H)
NU_SIDE, NV_SIDE = grid_dims(D, H)
NU_ROOF, NV_ROOF = grid_dims(D, 2 * W)

grid_panel(back_panel, NU_BACK, NV_BACK, 0)
grid_panel(side_panel(1), NU_SIDE, NV_SIDE, 1)
grid_panel(side_panel(-1), NU_SIDE, NV_SIDE, 1)
grid_panel(roof_panel(), NU_ROOF, NV_ROOF, 1)

RIM = 3.0


def seam(p1, p2, off):
    a2 = tuple(p + o for p, o in zip(p1, off))
    b2 = tuple(p + o for p, o in zip(p2, off))
    tri(p1, p2, b2)
    tri(p1, b2, a2)


def rim_frame():
    zs = [H * j / NV_BACK for j in range(NV_BACK + 1)]
    ys = [-W + 2.0 * W * i / NU_BACK for i in range(NU_BACK + 1)]
    xs = [D * i / NU_SIDE for i in range(NU_SIDE + 1)]
    for z0, z1 in zip(zs, zs[1:]):
        seam((0.0, -W, z0), (0.0, -W, z1), (RIM, 0.0, 0.0))
        seam((0.0, W, z0), (0.0, W, z1), (RIM, 0.0, 0.0))
    for y0, y1 in zip(ys, ys[1:]):
        seam((0.0, y0, H), (0.0, y1, H), (RIM, 0.0, 0.0))
    for x0, x1 in zip(xs, xs[1:]):
        for s in (1, -1):
            seam((x0, s * W, 0.0), (x1, s * W, 0.0), (0.0, -s * RIM, 0.0))
    for y0, y1 in zip(ys, ys[1:]):
        seam((D, y0, 0.0), (D, y1, 0.0), (-RIM, 0.0, 0.0))
    for x0, x1 in zip(xs, xs[1:]):
        for s in (1, -1):
            seam((x0, s * W, H), (x1, s * W, H), (0.0, -s * RIM, 0.0))
    for y0, y1 in zip(ys, ys[1:]):
        seam((D, y0, H), (D, y1, H), (-RIM, 0.0, 0.0))


rim_frame()

assert len(tris) <= 15000, 'too many triangles: %d' % len(tris)
for v in verts:
    assert v[0] >= 0.0, 'vertex behind goal line: %s' % (v,)

out_dir = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'out')
os.makedirs(out_dir, exist_ok=True)
path = os.path.join(out_dir, 'bf_goal_net.obj')
with open(path, 'w', encoding='utf-8') as fobj:
    fobj.write('# Blechfussball goal net (self-made)\n')
    fobj.write('mtllib bf_goal_net.mtl\n')
    fobj.write('g net\n')
    for v in verts:
        fobj.write('v %.3f %.3f %.3f\n' % v)
    for t in tris:
        fobj.write('f %d %d %d\n' % (t[0] + 1, t[1] + 1, t[2] + 1))

mtl = os.path.join(out_dir, 'bf_goal_net.mtl')
with open(mtl, 'w', encoding='utf-8') as fobj:
    fobj.write('newmtl goal_net\nKd 0.85 0.85 0.85\nKa 0.1 0.1 0.1\nKs 0.0 0.0 0.0\nNs 10\n')

print('wrote', path, os.path.getsize(path), 'bytes')
print('verts', len(verts), 'tris', len(tris))
