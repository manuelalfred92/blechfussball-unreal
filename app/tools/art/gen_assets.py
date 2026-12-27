"""Blechfussball Platzhalter-Meshes als OBJ erzeugen (Vorbereitung G4).

Einheiten: Zentimeter (Unreal). Achsen: X vorn, Y rechts, Z hoch.
Fahrzeugursprung = Vehicle-Origin; in Ruhe 17,01 cm ueber dem Boden (lokale Bodenebene z=-17,01).
Originale "Blech"-Form, keine Marken, keine RL-Datenabnahme.

Ausgaben (neben diesem Skript in out/):
    bf_car.obj  + bf_car.mtl  (Gruppen: body, wheel_FL, wheel_FR, wheel_RL, wheel_RR)
    bf_ball.obj + bf_ball.mtl (Gruppe: ball, Material ball_cover)
"""
import math
import os

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out")
os.makedirs(OUT, exist_ok=True)

FLOOR = -17.01


class Mesh:
    def __init__(self):
        self.groups = {}   # name -> (verts, faces)
        self.order = []
        self.cur_name = None
        self.cur_v = []
        self.cur_f = []

    def begin(self, name):
        self._flush()
        self.cur_name = name
        self.cur_v = []
        self.cur_f = []

    def end(self):
        self._flush()
        self.cur_name = None

    def _flush(self):
        if self.cur_name is not None and (self.cur_v or self.cur_f):
            if self.cur_name not in self.groups:
                self.order.append(self.cur_name)
            self.groups[self.cur_name] = (self.cur_v, self.cur_f)
        self.cur_v = []
        self.cur_f = []

    def add_vert(self, x, y, z):
        self.cur_v.append((x, y, z))
        return len(self.cur_v) - 1

    def add_poly(self, verts):
        """Nimmt Indizes (int) oder Rohpunkte (x,y,z); Rohpunkte werden angehaengt.
        Flaechen in einer Z-Ebene werden nach oben orientiert; sonst Reihenfolge wie gegeben."""
        idx = []
        for item in verts:
            if isinstance(item, int):
                idx.append(item)
            else:
                idx.append(self.add_vert(item[0], item[1], item[2]))
        if len(idx) >= 3:
            (x0, y0, z0), (x1, y1, z1), (x2, y2, z2) = self.cur_v[idx[0]], self.cur_v[idx[1]], self.cur_v[idx[2]]
            ux, uy, uz = x1 - x0, y1 - y0, z1 - z0
            vx, vy, vz = x2 - x0, y2 - y0, z2 - z0
            nz = ux * vy - uy * vx
            if abs(uz) < 1e-9 and abs(vz) < 1e-9 and nz < 0:
                idx = list(reversed(idx))
        self.cur_f.append(tuple(idx))


def add_box(m, cx, cy, cz, sx, sy, sz):
    """Achsenparalleler Kasten, Mittelpunkt (cx,cy,cz), Groesse sx,sy,sz."""
    hx, hy, hz = sx / 2.0, sy / 2.0, sz / 2.0
    x0, x1 = cx - hx, cx + hx
    y0, y1 = cy - hy, cy + hy
    z0, z1 = cz - hz, cz + hz
    v = [m.add_vert(x, y, z) for (x, y, z) in [
        (x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0),
        (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1),
    ]]
    m.add_poly([v[4], v[5], v[6], v[7]])
    m.add_poly([v[0], v[3], v[2], v[1]])
    m.add_poly([v[0], v[1], v[5], v[4]])
    m.add_poly([v[3], v[2], v[6], v[7]])
    m.add_poly([v[0], v[3], v[7], v[4]])
    m.add_poly([v[1], v[2], v[6], v[5]])


def add_cyl_x(m, cx, cy, cz, r, width, seg):
    """Zylinder mit Achse entlang X, Mittelpunkt (cx,cy,cz)."""
    assert seg % 4 == 0
    x0 = cx - width / 2.0
    x1 = cx + width / 2.0
    ring0, ring1 = [], []
    for i in range(seg):
        a = 2.0 * math.pi * i / seg
        y, z = r * math.cos(a), r * math.sin(a)
        ring0.append(m.add_vert(x0, cy + y, cz + z))
        ring1.append(m.add_vert(x1, cy + y, cz + z))
    for i in range(seg):
        j = (i + 1) % seg
        m.add_poly([ring0[i], ring0[j], ring1[j], ring1[i]])
    c0 = m.add_vert(x0, cy, cz)
    c1 = m.add_vert(x1, cy, cz)
    for i in range(seg):
        j = (i + 1) % seg
        m.add_poly([c0, ring0[j], ring0[i]])
        m.add_poly([c1, ring1[i], ring1[j]])


def build_car_body(m):
    """Karosserie-Huellbox: X -46.4..+74.1, Y +/-43.35, Z +1.4..+40.1."""
    m.begin("body")
    add_box(m, 13.876, 0.0, 11.44, 120.507, 86.699, 20.03)
    add_box(m, 51.25, 30.0, 25.0, 26.0, 26.0, 14.0)
    add_box(m, 51.25, -30.0, 25.0, 26.0, 26.0, 14.0)
    add_box(m, -33.6, 30.0, 25.0, 25.5, 26.0, 14.0)
    add_box(m, -33.6, -30.0, 25.0, 25.5, 26.0, 14.0)
    # Motorhaube als Keil (vorn flach ansteigend)
    m.add_poly([(12.0, 43.35, 21.45), (74.1, 43.35, 21.45), (74.1, 43.35, 26.0)])
    m.add_poly([(12.0, -43.35, 21.45), (74.1, -43.35, 26.0), (74.1, -43.35, 21.45)])
    m.add_poly([(12.0, 43.35, 21.45), (74.1, 43.35, 26.0), (74.1, -43.35, 26.0), (12.0, -43.35, 21.45)])
    # Kabine
    add_box(m, -8.0, 0.0, 30.0, 40.0, 70.0, 17.0)
    # Windschutzscheibe
    m.add_poly([(12.0, 35.0, 21.45), (12.0, -35.0, 21.45), (-2.0, -35.0, 38.5), (-2.0, 35.0, 38.5)])
    # Dach bis Z 40.1
    add_box(m, -20.0, 0.0, 39.3, 36.0, 70.0, 1.6)
    m.end()


def build_wheels(m):
    seg = 16
    for side in (1, -1):
        m.begin("wheel_FL" if side == 1 else "wheel_FR")
        add_cyl_x(m, 51.25, side * 25.9, 12.5 + FLOOR, 12.5, 14.0, seg)
        m.end()
    for side in (1, -1):
        m.begin("wheel_RL" if side == 1 else "wheel_RR")
        add_cyl_x(m, -33.75, side * 29.5, 15.0 + FLOOR, 15.0, 14.0, seg)
        m.end()


def build_ball(m):
    """UV-Kugel, Radius 91,25, 24 Laengs- x 16 Breitensegmente."""
    R = 91.25
    lon, lat = 24, 16
    m.begin("ball")
    verts = []
    for i in range(lat + 1):
        phi = math.pi * i / lat
        ring = []
        for j in range(lon):
            th = 2.0 * math.pi * j / lon
            z = R * math.cos(phi)
            rr = R * math.sin(phi)
            ring.append(m.add_vert(rr * math.cos(th), rr * math.sin(th), z))
        verts.append(ring)
    for i in range(lat):
        for j in range(lon):
            k = (j + 1) % lon
            if i == 0:
                m.add_poly([verts[0][j], verts[1][k], verts[1][j]])
            elif i == lat - 1:
                m.add_poly([verts[i][j], verts[i][k], verts[i + 1][j]])
            else:
                m.add_poly([verts[i][j], verts[i][k], verts[i + 1][k], verts[i + 1][j]])
    m.end()


def write_obj(path, mesh):
    lines = ["# Blechfussball Platzhalter-Mesh (eigen erzeugt, tools/art/gen_assets.py)"]
    voff = 1
    for gname in mesh.order:
        verts, faces = mesh.groups[gname]
        lines.append(f"g {gname}")
        for (x, y, z) in verts:
            lines.append(f"v {x:.3f} {y:.3f} {z:.3f}")
        for f in faces:
            lines.append("f " + " ".join(str(i + voff) for i in f))
        voff += len(verts)
    with open(path, "w", encoding="utf-8") as fh:
        fh.write("\n".join(lines) + "\n")


def write_mtl(path, mats):
    with open(path, "w", encoding="utf-8") as fh:
        for name, kd in mats.items():
            fh.write(f"newmtl {name}\nKd {kd[0]} {kd[1]} {kd[2]}\nKa 0.05 0.05 0.05\nKs 0.3 0.3 0.3\nNs 40\n\n")


def main():
    car = Mesh()
    build_car_body(car)
    build_wheels(car)
    ball = Mesh()
    build_ball(ball)

    write_obj(os.path.join(OUT, "bf_car.obj"), car)
    write_mtl(os.path.join(OUT, "bf_car.mtl"), {"body_paint": (0.15, 0.45, 0.85), "wheel_rubber": (0.04, 0.04, 0.04)})
    write_obj(os.path.join(OUT, "bf_ball.obj"), ball)
    write_mtl(os.path.join(OUT, "bf_ball.mtl"), {"ball_cover": (0.85, 0.85, 0.82)})

    for f in ("bf_car.obj", "bf_car.mtl", "bf_ball.obj", "bf_ball.mtl"):
        p = os.path.join(OUT, f)
        print(f"{f:16s} {os.path.getsize(p):7d} bytes")


if __name__ == "__main__":
    main()
