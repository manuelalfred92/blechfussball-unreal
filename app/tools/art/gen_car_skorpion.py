r"""Eigenes Auto "Skorpion": Buggy mit Kanzel und freistehenden Raedern, Bauweise des Keilers (eigener Entwurf).

  blender --background --factory-startup --python tools/art/gen_car_skorpion.py [-- <vorschau.png>]
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from cage_kit import *  # noqa: F401,F403

#    x,   Boden    Schweller  Flanke      Schulter    Guertel     Dachkante   Mitte
body = shell([
    (60.5, (8, 12.5), (12, 13.5), (15, 16.5), (14.5, 20.5), (11, 22.4), (5, 23.2), 23.4),
    (50, (12, 9.5), (17, 11), (20, 17), (19, 24), (14.5, 26.6), (7, 28), 28.4),
    (36, (14, 8), (19, 9.5), (22, 18.5), (21.5, 28), (17, 31), (10, 32.8), 33.4),
    (22, (16, 7.5), (22, 9.5), (27, 20.5), (26, 30.8), (21, 33.8), (15.5, 36.2), 37.2),
    (8, (17, 7.5), (25, 9.5), (32, 22), (29.5, 32.4), (24, 35.4), (18, 47.4), 49.6),
    (-6, (17, 7.5), (26, 9.5), (33.5, 23), (31, 33.4), (24.5, 36.2), (18, 51.2), 53.6),
    (-19, (16, 8), (24, 10.5), (31, 24), (30.5, 34.4), (24, 37), (16.5, 49.8), 52.0),
    (-33, (13, 11), (18, 13), (22, 25), (24, 34.8), (19.5, 37.4), (12, 43.6), 45.0),
    (-48, (10, 16), (14, 17.5), (17.5, 26), (19, 33.8), (16, 36.6), (9, 38.6), 39.0),
    (-57, (8, 20), (12, 21), (15.5, 26), (16.5, 32.4), (14, 35), (8, 36), 36.2),
], [
    ({(3, 6), (4, 6)}, 0.7, -0.45, 1.0, "Glass"),
    ({(3, 5), (4, 5), (5, 5)}, 0.7, -0.45, 1.0, "Glass"),
    ({(6, 6), (7, 6)}, 0.5, -1.2, 1.4, "Black"),
    ({(-1, 0)}, 0.5, -1.4, 0.9, "Black"),
    ({(-2, 0)}, 0.5, -1.2, 0.9, "Black"),
    ({(s, 2) for s in range(3, 7)}, 0.3, -0.5, 1.2, "Black"),
])
skin = Surface(body)


def side(s, d):
    fender("fender_f" + d, "f", s, 29.5, 40, 150, 2.6, gap=2.2, drop=2.0)
    fender("fender_r" + d, "r", s, 27, 30, 145, 3.4, gap=2.4, drop=2.0)
    # Streben der freien Kotfluegel
    tube("stay_f" + d, [(33, 21 * s, 27), (35, 31 * s, 27.6)], 0.8, "Black", 1, 10)
    tube("stay_r" + d, [(-42, 18 * s, 32), (-46, 29 * s, 32.8)], 0.9, "Black", 1, 10)
    arms(s, "f", 15, 9.5, 8)
    arms(s, "r", 13, 12, 8)
    damper("shock_f" + d, (36, 31 * s, 13), (31.5, 23 * s, 27.5), 1.6, 7)
    damper("shock_r" + d, (-46, 28 * s, 16), (-39, 21 * s, 33), 1.8, 8)
    # Aussenrahmen: Schutzrohr an der Flanke, Buegel ueber dem Motor
    tube("rail" + d, [(24, 24 * s, 14), (16, 36 * s, 14), (-20, 37 * s, 14), (-28, 24 * s, 16)], 1.3, "Black", 5, 12)
    tube("rail_leg" + d, [(-3, 37 * s, 14), (-3, 32 * s, 24)], 0.95, "Black", 1, 10)
    tube("roll" + d, [(-17, 21 * s, 41.5), (-25, 17 * s, 49), (-46, 15 * s, 42.5), (-55, 13 * s, 34)], 1.2, "Paint", 6, 12)
    # Scheinwerfer: lange Klinge auf der Schulter und Rundlampe im Bug
    glow_line("headlight" + d, skin, "top", [(57.5, 9.0 * s), (52, 13.6 * s), (44, 16.4 * s), (37, 18.4 * s)], 0.75, "Headlight")
    skin.seam("door" + d, d, fillet([(13, 34), (14, 27), (9, 13), (-11, 13), (-17, 26), (-16, 35.6)], 2.0, k=4))
    mirror("mirror" + d, (15, 22 * s, 36.6), (15, 29.5 * s, 39.8), s, (1.6, 3.8, 2.4), "Black")
    lathe("pipe" + d, [(2.0, -48), (2.5, -52), (3.0, -61.5), (2.5, -61.5), (2.2, -57), (0, -57)], 32, "Chrome", "X", (0, 6.0 * s, 30.0))
    box("tail" + d, (-57.6, -55), tuple(sorted((10.5 * s, 14.0 * s))), (24.5, 32.0), "Taillight", 0.5, segments=3)
    # Dachlampen
    foot = skin.at("top", -3.5, 8.0 * s)
    round_lamp("spot" + d, foot + Vector((1.5, 0, 2.2)), 2.1, (1, 0, 0), 2.6)
    sweep("spot_foot" + d, [foot + Vector((-0.6, 0, -0.6)), foot + Vector((-0.4, 0, 1.6))], 1.0, "Black", 10)


both(side)
slats("grille", 59.8, 8.5, (15.0, 17.0, 19.0))
lip([(46, 24), (56, 22), (61.5, 14), (62.4, 0), (61.5, -14), (56, -22), (46, -24)], 7.0, 9)
# Kuehlrippen auf der Motorabdeckung
for i in range(5):
    x = -23.5 - i * 5.2
    w, c = 9.5 - i * 0.9, skin.at("top", x, 0)
    box(f"louver{i}", (x - 2.4, x + 1.2), (-w, w), (c.z - 0.8, c.z + 1.6), "Paint", 0.4, top=(x - 3.0, x - 0.8, -w, w), segments=2)
# Buerzel zwischen den Buegeln: aufgestelltes Heckblatt
grid("wing", [[(x, y, z - abs(y) / 30) for x, z in ((-49.5, 47.2), (-51, 48.4), (-59.5, 51.6), (-59.8, 50.9), (-52, 47.0))] for y in (-31, -15, 0, 15, 31)], ["Paint"], bevel=0.25)
for s in (1, -1):
    sweep("wing_strut", [(-42, 11 * s, 39), (-48, 11.5 * s, 43.5), (-53.5, 12 * s, 48.6)], [1.5, 1.2, 1.1], "Black", 8, 0.5)
    grid("wing_plate", [[(x, y * s, z) for x, z in ((-48.5, 47.6), (-50.5, 50.2), (-60.6, 52.4), (-61, 45.6), (-55, 44.4))] for y in (30.6, 31.6)], ["Paint"], bevel=0.3)
underbody(-40, 46, 13, 8.0, False)
wells(body)
finish("skorpion", "beadlock", body)
