r"""Eigenes Auto "Bueffel": breites, flaches Muscle-Coupe in der Bauweise des Keilers (eigener Entwurf).

  blender --background --factory-startup --python tools/art/gen_car_bueffel.py [-- <vorschau.png>]
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from cage_kit import *  # noqa: F401,F403

#    x,   Boden    Schweller  Flanke      Schulter    Guertel     Dachkante   Mitte
body = shell([
    (64.5, (22, 11), (28, 12), (31.5, 16), (31.5, 22), (26, 24.6), (13, 25.6), 25.9),
    (56, (23, 8), (29, 9.5), (32.5, 17), (32, 25.4), (26, 27.6), (13, 28.8), 29.2),
    (41, (23, 7), (29, 9), (31.5, 18), (31.5, 28.2), (26, 30), (14, 31.4), 31.9),
    (24, (23, 7), (29, 9), (33, 18), (33, 29.4), (27, 31.6), (17, 32.9), 33.5),
    (7, (23, 7), (30, 9.5), (37, 20), (34.5, 30.5), (28.5, 32.8), (21, 44.0), 45.4),
    (-7, (23, 7), (30, 9.5), (37.5, 21), (35, 31.2), (28.5, 33.4), (20.5, 47.4), 49.2),
    (-20, (23, 7), (30, 9.5), (36, 22), (35, 32), (28.5, 34), (19.5, 47.0), 48.8),
    (-40, (23, 8), (28, 10.5), (31, 22), (32, 33.6), (27.5, 35.6), (17, 40.0), 41.0),
    (-56, (22, 11), (27, 13), (31, 21), (32, 33.4), (27, 36), (15, 37.0), 37.3),
    (-65, (20, 15), (26, 16.5), (30.5, 21), (31.5, 33), (27, 37.4), (14, 38.6), 38.9),
], [
    ({(3, 6)}, 0.7, -0.45, 1.0, "Glass"),
    ({(3, 5), (4, 5), (5, 5), (6, 5)}, 0.7, -0.45, 1.0, "Glass"),
    ({(6, 6)}, 0.7, -0.45, 1.4, "Glass"),
    ({(-1, 0)}, 0.6, -1.8, 1.1, "Black"),
    ({(-2, 0)}, 0.6, -1.2, 1.1, "Black"),
    ({(s, 2) for s in range(3, 6)}, 0.3, -0.5, 1.2, "Black"),
])
skin = Surface(body)


def side(s, d):
    fender("fender_f" + d, "f", s, 25, 14, 166, 3.6)
    fender("fender_r" + d, "r", s, 25, 10, 160, 5.2)
    # Tuer, Griff
    skin.seam("door" + d, d, fillet([(12, 30.8), (13, 24), (8, 12.5), (-14, 12.5), (-19, 22), (-18, 32)], 2.0, k=4))
    p = skin.at(d, -13, 28.2)
    sweep("handle" + d, [p + Vector((3, 0, 0)), p + Vector((-3, 0, 0.2))], 0.45, "Black", 8)
    # Doppelscheinwerfer im dunklen Grill
    for y, r in ((26.0, 3.1), (18.8, 2.6)):
        round_lamp(f"lamp{d}{y}", (63.9, y * s, 18.3), r, (1, 0, 0), 2.0)
    # Rueckleuchten: drei stehende Balken je Seite
    for i in range(3):
        y = 25.5 - i * 4.6
        box(f"tail{d}{i}", (-65.2, -62), tuple(sorted(((y - 1.7) * s, (y + 1.7) * s))), (25.5, 31.8), "Taillight", 0.5, segments=3)
    # Endrohre
    for y in (17, 21.5):
        lathe(f"pipe{d}{y}", [(1.3, -54), (1.9, -58), (1.9, -65.6), (1.55, -65.6), (1.4, -62), (0, -62)], 28, "Chrome", "X", (0, y * s, 12.0))
    mirror("mirror" + d, (13, 26.5 * s, 34.5), (12, 33 * s, 37.0), s, (1.6, 4.0, 2.6), "Black")
    # Haubenschlitze und Streifen
    skin.ribbon("vent" + d, 44, 31, 21 * s, 3.4, "Black", taper=0.35)
    skin.ribbon("stripe_h" + d, 61, 27, 5.2 * s, 5.0)
    skin.ribbon("stripe_r" + d, -6, -19, 5.2 * s, 5.0)
    skin.ribbon("stripe_t" + d, -43, -63, 5.2 * s, 5.0)


both(side)
# Heck: Emblem, Lamellen, Kennzeichenfeld
lathe("badge", [(2.6, -64.5), (2.6, -65.3), (2.1, -65.6), (1.8, -65.2), (0, -65.2)], 32, "Chrome", "X", (0, 0, 28.6))
slats("tail_slat", -63.6, 13.5, (20.6, 22.6, 24.6, 32.4), "Rim", 1.2)
slats("grille", 63.4, 14.5, (14.2, 16.2, 18.2, 20.2, 22.2))
lip([(50, 40), (59, 37), (64.5, 27), (65.6, 0), (64.5, -27), (59, -37), (50, -40)], 6.2, 11)
sill([(24, 33), (12, 38), (-14, 39), (-26, 35.5)])
# Lufthutze auf der Haube
hood = skin.at("top", 34, 0).z
scoop = [[(39.5, y * 0.85, hood - 1.0 + z * 0.75) for y, z in ((-8, 0), (-7, 3.4), (7, 3.4), (8, 0))],
         [(30, y, hood - 0.5 + z) for y, z in ((-8, 0), (-7, 4.0), (7, 4.0), (8, 0))],
         [(20, y * 0.8, hood + z * 0.35) for y, z in ((-8, 0), (-7, 4.0), (7, 4.0), (8, 0))]]
grid("scoop", scoop, ["Paint", "Black"], lambda s, i: 1 if s == -1 else 0, bevel=0.8, segments=4)
# Entenbuerzel
tail = [(-57, 0.0), (-66.5, 3.6), (-67.3, 3.2), (-64, -0.8)]
grid("ducktail", [[(x + (abs(y) / 30) ** 2 * 2.5, y, 37.2 + z - (abs(y) / 30) ** 2 * 2.0) for x, z in tail] for y in (-30, -20, -8, 8, 20, 30)], ["Paint"], bevel=0.3, segments=2)
box("diffusor", (-65, -50), (-21, 21), (9.5, 16), "Black", 0.8, top=(-65, -48, -24, 24))
underbody(-50, 54, 20, 7.0, False)
wells(body)
finish("bueffel", "muscle", body)
