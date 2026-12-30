r"""Wie gut passt ein Sichtmodell zur Octane-Hitbox?

  blender --background --factory-startup --python tools/art/check_hitbox_fit.py [-- <id|datei.glb> ...]

Ohne Angabe: alle Autos aus out/cars (Lage wie im Spiel, BFCarCatalog.h).
Eine Datei .glb wird direkt gemessen (Masse in uu, Ursprung Fahrzeugmitte/Boden).

Der Ball (Radius 91,25) beruehrt die Hitbox aus vielen Richtungen. Je Richtung:
Abstand Balloberflaeche zum naechsten sichtbaren Punkt des Autos.
  > 0  Luft: Ball prallt sichtbar vor dem Auto ab
  < 0  Ball taucht sichtbar ins Auto ein
Zusaetzlich Achsversatz der Sichtraeder gegen die Physikraeder.
Koordinaten: Hitbox-Mitte X = 0 (wie BFCarActor), Boden Z = 0, X vorn, Y links.
"""
import math
import os
import re
import sys

import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree

HERE = os.path.dirname(os.path.abspath(__file__))
CARS = os.path.join(HERE, "out", "cars")
SOURCE = os.path.join(HERE, "..", "..", "Source", "Blechfussball")

# Hitbox und Raeder direkt aus BFConfig.h, damit nichts auseinanderlaeuft.
CONFIG = open(os.path.join(SOURCE, "BFConfig.h"), encoding="utf-8", errors="replace").read()


def cfg(name):
    return float(re.search(r"constexpr float " + name + r" = (-?[\d.]+)f", CONFIG).group(1))


FLOOR = cfg("OctaneFloorZ")
OFF_X = cfg("OctaneHitboxOffsetX")
MID_Z = cfg("OctaneHitboxOffsetZ") - FLOOR
HALF = Vector((cfg("OctaneHitboxLength") / 2, cfg("OctaneHitboxWidth") / 2, cfg("OctaneHitboxHeight") / 2))
AXLE_F = cfg("OctaneWheelFrontX") - OFF_X
AXLE_R = cfg("OctaneWheelRearX") - OFF_X
BALL = 91.25


def box_distance(p):
    d = Vector((max(abs(p.x) - HALF.x, 0), max(abs(p.y) - HALF.y, 0), max(abs(p.z - MID_Z) - HALF.z, 0)))
    return d.length


def ball_centers():
    """(Zone, Ballmitte) fuer Beruehrungen; Ball nie unter dem Boden."""
    for elev in (None, 45, 60, 75, 90):  # None = Ball liegt auf dem Boden
        for az in range(0, 360, 10) if elev != 90 else (0,):
            a = math.radians(az)
            lo, hi = 0.0, 400.0
            for _ in range(40):
                t = (lo + hi) / 2
                if elev is None:
                    p = Vector((t * math.cos(a), t * math.sin(a), BALL))
                else:
                    e = math.radians(elev)
                    p = Vector((t * math.cos(e) * math.cos(a), t * math.cos(e) * math.sin(a), MID_Z + t * math.sin(e)))
                lo, hi = (t, hi) if box_distance(p) < BALL else (lo, t)
            if elev is not None and p.z < BALL:
                continue
            if elev is not None and elev >= 75:
                zone = "oben"
            else:
                side = min(az, 360 - az)
                zone = "vorn" if side <= 40 else "hinten" if side >= 140 else "seitlich"
            yield zone, p


CENTERS = list(ball_centers())


def load(arg):
    """(Punkte, Dreiecke, {vorn/hinten: Achslage})"""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    verts, faces = [], []

    def add(path, offset, scale):
        before = set(bpy.data.objects)
        bpy.ops.import_scene.gltf(filepath=path)
        out = []
        for o in set(bpy.data.objects) - before:
            if o.type != "MESH":
                continue
            base = len(verts)
            pts = [(o.matrix_world @ v.co) * scale + Vector(offset) for v in o.data.vertices]
            verts.extend(pts)
            faces.extend(tuple(base + i for i in p.vertices) for p in o.data.polygons)
            out.append((o.name, pts))
        return out

    axles = {}
    if arg.lower().endswith(".glb"):
        for name, pts in add(arg, (0, 0, 0), 1.0):
            if "wheel" in name:
                xs = [p.x for p in pts]
                axles["v" if max(xs) > 0 else "h"] = (min(xs) + max(xs)) / 2
    else:
        text = open(os.path.join(SOURCE, "BFCarCatalog.h"), encoding="ascii").read()
        row = next(l for l in text.splitlines() if f'TEXT("{arg}")' in l)
        x, y, z = [[float(v.strip(" f")) for v in g.split("}")[0].split(",")] for g in row.split("{TEXT", 1)[1].split("{")[1:4]]
        add(os.path.join(CARS, arg, f"SM_{arg}_body.glb"), (0, 0, 0), 100.0)
        for i, part in enumerate(("FL", "FR", "RL", "RR")):
            add(os.path.join(CARS, arg, f"SM_{arg}_wheel_{part}.glb"), (x[i], -y[i], z[i]), 100.0)
        axles = {"v": x[0], "h": x[2]}
    return verts, faces, axles


args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else sorted(os.listdir(CARS))
print(f"FIT Hitbox {HALF.x * 2:.1f} x {HALF.y * 2:.1f}, Z {MID_Z - HALF.z:.1f}..{MID_Z + HALF.z:.1f}; Achsen {AXLE_F:+.1f}/{AXLE_R:+.1f}; {len(CENTERS)} Ballkontakte")
for arg in args:
    verts, faces, axles = load(arg)
    tree = BVHTree.FromPolygons(verts, faces)
    zones = {}
    for zone, c in CENTERS:
        zones.setdefault(zone, []).append(tree.find_nearest(c)[3] - BALL)
    every = [g for v in zones.values() for g in v]
    size = [max(v[i] for v in verts) - min(v[i] for v in verts) for i in range(3)]
    part = "  ".join(f"{z} {sum(v) / len(v):+5.1f}" for z, v in sorted(zones.items()))
    print(f"FIT {os.path.basename(arg):14s} Mittel |{sum(abs(g) for g in every) / len(every):4.1f}|  min {min(every):+5.1f}  max {max(every):+5.1f}  |  {part}"
          f"  |  Achsversatz v {axles['v'] - AXLE_F:+5.1f} h {axles['h'] - AXLE_R:+5.1f}  |  " + " x ".join(f"{s:.1f}" for s in size))
