r"""Eigenes Auto "Elch": Wuesten-Rennpick-up in der Bauweise des Keilers (eigener Entwurf).

  blender --background --factory-startup --python tools/art/gen_car_elch.py [-- <vorschau.png>]
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from cage_kit import *  # noqa: F401,F403

#    x,   Boden    Schweller  Flanke      Schulter    Guertel     Dachkante   Mitte
body = shell([
    (63.5, (15, 17), (21, 18), (25, 21.5), (25, 28), (20.5, 30.6), (10, 31.6), 31.9),
    (55, (18, 13), (24, 14.5), (28, 21.5), (27.5, 30.6), (22.5, 33.2), (11, 34.6), 35.0),
    (38, (20, 11), (25, 12.5), (27, 22), (27, 33), (22, 35.4), (12, 37), 37.6),
    (22, (20, 11), (26, 12.5), (31, 23), (30.5, 34.6), (25, 37), (18.5, 38.6), 39.4),
    (8, (20, 11), (27, 12.5), (34, 24), (32, 35.6), (26.5, 38), (20.5, 50.4), 52.0),
    (-6, (20, 11), (27, 12.5), (34, 24.5), (32, 36), (26.5, 38.4), (20.5, 52.6), 54.2),
    (-17, (20, 11), (26, 13), (32, 25), (31.5, 36.4), (26.5, 38.6), (20, 51.6), 53.0),
    (-22, (19, 12), (25, 14), (30.5, 25.5), (31, 36.6), (27, 38.8), (21.5, 39.8), 40.0),
    (-46, (15, 16), (20, 18), (26, 27.5), (29.5, 37), (26.5, 39.6), (21, 40.4), 40.6),
    (-64, (12, 25), (17, 26), (23, 30), (27.5, 36.8), (25, 40), (20, 41), 41.2),
], [
    ({(3, 6)}, 0.7, -0.45, 1.0, "Glass"),
    ({(3, 5), (4, 5), (5, 5)}, 0.7, -0.45, 1.0, "Glass"),
    ({(6, 6)}, 0.6, -0.45, 1.0, "Glass"),
    ({(7, 6), (8, 6)}, 0.5, -9.0, 1.0, "Black"),
    ({(-1, 0)}, 0.6, -1.6, 1.1, "Black"),
    ({(-2, 0)}, 0.5, -0.8, 1.0, "Black"),
    ({(s, 2) for s in range(2, 7)}, 0.3, -0.5, 1.2, "Black"),
])
skin = Surface(body)


def side(s, d):
    fender("fender_f" + d, "f", s, 23, 18, 162, 4.6, gap=3.0)
    fender("fender_r" + d, "r", s, 23, 20, 156, 4.4, gap=2.6)
    arms(s, "f", 18, 12, 6)
    arms(s, "r", 14, 14, 7)
    damper("shock_f" + d, (37.4, 31 * s, 14), (33, 25 * s, 29), 1.7, 7)
    damper("shock_r" + d, (-46, 29 * s, 16), (-39, 24 * s, 33), 1.7, 8)
    skin.seam("door" + d, d, fillet([(14, 36), (15, 28), (11, 16), (-12, 16), (-17, 27), (-16.5, 37)], 2.0, k=4))
    p = skin.at(d, -11, 32.4)
    sweep("handle" + d, [p + Vector((3, 0, 0)), p + Vector((-3, 0, 0.2))], 0.5, "Black", 8)
    mirror("mirror" + d, (15, 25 * s, 40), (14, 33 * s, 42.5), s, (1.8, 4.2, 3.4), "Black")
    # Lampen im Bug: schmale Klinge ueber zwei Rundlampen
    round_lamp("lamp" + d, (63.0, 17.5 * s, 25.2), 3.0, (1, 0, 0), 2.0)
    skin.ribbon("vent" + d, 50, 34, 15.5 * s, 3.2, "Black", taper=0.3)
    # Heckleuchten und Ueberrollbuegel
    box("tail" + d, (-64.3, -61), tuple(sorted((18.6 * s, 22.0 * s))), (31.0, 37.4), "Taillight", 0.5, segments=3)
    tube("hoop" + d, [(-24, 24 * s, 38), (-25.5, 21 * s, 53.6), (-25.5, 0, 54.2)], 1.25, "Black", 5, 12)
    tube("stay" + d, [(-25.5, 20.4 * s, 52.4), (-56, 22.5 * s, 39.5)], 1.1, "Black", 2, 12)
    tube("cross" + d, [(-25.5, 20 * s, 51.5), (-52, -12 * s, 35)], 0.85, "Black", 2, 10)
    # Trittrohr
    tube("step" + d, [(20, 30 * s, 12), (17, 37 * s, 11), (-23, 37 * s, 11), (-26, 29 * s, 12)], 1.3, "Rim", 4, 12)


both(side)
slats("grille", 62.6, 12.5, (20.5, 22.9, 25.3, 27.7))
# Rammbuegel mit Unterfahrschutz
tube("bumper", [(58, -24, 19), (64.5, -20, 18), (65.2, 0, 18), (64.5, 20, 18), (58, 24, 19)], 1.5, "Black", 4, 12)
for y in (-9, 9):
    tube("bumper_leg", [(64.8, y, 18), (66, y, 26), (62, y, 33.4)], 1.2, "Black", 3, 12)
tube("bumper_top", [(66, -9, 25.5), (66, 9, 25.5)], 1.0, "Black", 1, 10)
grid("skid", [[(63.5, y, 17.5), (48, y * 1.15, 9.5), (46, y * 1.15, 10.5), (62.5, y, 19)] for y in (-12, 0, 12)], ["Rim"], bevel=0.3)
# Lichtbalken auf dem Dach
z = skin.at("top", 2, 0).z
box("bar", (1.5, 4.5), (-17, 17), (z - 0.6, z + 2.6), "Black", 0.6, segments=3)
for i in range(8):
    y = -14.7 + i * 4.2
    box(f"led{i}", (4.2, 4.9), (y - 1.55, y + 1.55), (z + 0.1, z + 1.9), "Headlight", 0.3, segments=2)
# Ersatzrad schraeg auf der Ladeflaeche
rot = Matrix.Rotation(math.radians(-28), 3, "Y")
at = (-43, 0, 40.5)
lathe("spare", [(6.6, -4), (7.4, -4.8), (10.6, -4.8), (11.8, -3.6), (11.8, 3.6), (10.6, 4.8), (7.4, 4.8), (6.6, 4)], 48, "Tire", "Z", at, rot)
lathe("spare_rim", [(6.9, 3.6), (6.5, 4.4), (5.8, 3.2), (2.4, 2.4), (2.0, 3.4), (0, 3.4)], 40, "Rim", "Z", at, rot)
# Spoilerkante und Auspuff
box("tail_lip", (-66, -61), (-24, 24), (40.2, 41.6), "Paint", 0.6, top=(-67, -62, -23, 23), segments=3)
for s in (1, -1):
    lathe("pipe", [(1.7, -50), (2.2, -54), (2.2, -65), (1.8, -65), (1.6, -61), (0, -61)], 28, "Chrome", "X", (0, 7 * s, 27.5))
underbody(-40, 50, 16, 12.0, False)
wells(body)
finish("elch", "offroad", body)
