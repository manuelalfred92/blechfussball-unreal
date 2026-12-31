r"""Eigenes Auto "Mammut": breiter Renn-Van in der Bauweise des Keilers (eigener Entwurf).

  blender --background --factory-startup --python tools/art/gen_car_mammut.py [-- <vorschau.png>]
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from cage_kit import *  # noqa: F401,F403

#    x,   Boden    Schweller  Flanke      Schulter    Guertel     Dachkante   Mitte
body = shell([
    (61.5, (17, 10), (22, 11), (25.5, 16), (25.5, 25), (21, 28.4), (11, 29.8), 30.2),
    (55, (19, 7.5), (24, 9), (27.5, 18), (27, 29.6), (22, 33), (12, 35), 35.6),
    (42, (20, 7), (25, 8.5), (27, 19.5), (27, 34), (23, 37.4), (17, 40.2), 41.2),
    (22, (20, 7), (26, 9), (30.5, 21), (30, 36.4), (25.5, 39.6), (20.5, 53.4), 55.4),
    (4, (20, 7), (27, 9), (33.5, 22), (31.5, 37.2), (26.5, 40.2), (21, 57.4), 59.6),
    (-16, (20, 7), (27, 9), (33.5, 22.5), (31.5, 37.6), (26.5, 40.6), (21, 58), 60.2),
    (-36, (20, 8), (25, 10), (29, 23), (30, 37.8), (26, 40.8), (21, 58), 60.0),
    (-53, (19, 10), (24, 12), (28, 23), (29, 37.4), (25.5, 40.4), (21, 57), 59.0),
    (-61.5, (17, 14), (22, 15.5), (26.5, 23), (27.5, 36.4), (24.4, 39.6), (19.5, 53.6), 55.4),
], [
    ({(2, 6)}, 0.8, -0.45, 1.1, "Glass"),
    ({(2, 5), (3, 5)}, 0.7, -0.45, 1.0, "Glass"),
    ({(5, 5), (6, 5)}, 0.7, -0.45, 1.0, "Glass"),
    ({(-1, 0)}, 0.6, -1.8, 1.0, "Black"),
    ({(-2, 0)}, 0.6, -0.8, 1.2, "Black"),
    ({(s, 2) for s in range(2, 6)}, 0.3, -0.5, 1.2, "Black"),
])
skin = Surface(body)


def side(s, d):
    fender("fender_f" + d, "f", s, 22, 12, 164, 3.6)
    fender("fender_r" + d, "r", s, 22, 14, 160, 4.4)
    skin.seam("door" + d, d, fillet([(17, 38), (18, 30), (13, 13), (-3, 13), (-3, 39)], 2.0, k=4))
    skin.seam("slide" + d, d, fillet([(-3, 13), (-21, 13), (-25, 28), (-25, 39)], 2.0, k=4))
    skin.seam("rail" + d, d, [(-27, 34.6), (-54, 34.6)], 0.4)
    for x in (1.5, -7.5):
        p = skin.at(d, x, 33.0)
        sweep(f"handle{d}{x}", [p + Vector((2.2, 0, 0)), p + Vector((-2.2, 0, 0))], 0.45, "Black", 8)
    mirror("mirror" + d, (31, 25 * s, 40), (30, 30.5 * s, 43.0), s, (1.8, 4.0, 3.6), "Black")
    # Augen: runde Lampen im Grill, Lichtklinge darueber
    round_lamp("lamp" + d, (60.8, 18.5 * s, 21.5), 3.6, (1, 0, 0), 2.0)
    glow_line("headlight" + d, skin, "top", [(58.5, 14 * s), (55.5, 21.0 * s), (50, 23.6 * s)], 0.7, "Headlight")
    # Seitenauspuff vor dem Hinterrad
    for i, z in enumerate((10.4, 13.6)):
        tube(f"pipe{d}{i}", [(16, 32 * s, z + 1), (12, 36.6 * s, z), (-19, 36.6 * s, z), (-24, 38.2 * s, z)], 1.35, "Chrome", 3, 14)
    # Heckleuchten: hohe Saeulen
    box("tail" + d, (-62.0, -59), tuple(sorted((18.6 * s, 21.6 * s))), (22, 37.5), "Taillight", 0.6, segments=3)


both(side)
slats("grille", 60.6, 13.5, (13.5, 16.1, 18.7, 21.3, 23.9))
lip([(50, 36), (57, 33), (61.4, 23), (62.2, 0), (61.4, -23), (57, -33), (50, -36)], 6.0, 10)
sill([(22, 30), (12, 34), (-16, 34.5), (-27, 31)], 5.4, 8.6)
# Dachspoiler, Lufthutze und Rippen
grid("spoiler", [[(x + abs(y) * 0.12, y, z - (abs(y) / 20) ** 2 * 1.6) for x, z in ((-46, 58.6), (-49, 60.6), (-63.5, 60.9), (-63.6, 60.0), (-52, 57.4))] for y in (-21, -11, 0, 11, 21)], ["Paint"], bevel=0.3)
for s in (1, -1):
    grid("spoiler_plate", [[(x, y * s, z) for x, z in ((-50, 58.4), (-60.8, 59.4), (-60.8, 50.5), (-57, 50.0))] for y in (20.4, 21.4)], ["Black"], bevel=0.3)
    for y in (6, 12):
        skin.seam("roof_rib", "top", [(8, y * s), (-42, y * s)], 0.45, "Paint")
box("rear_glass", (-62.6, -60), (-17.5, 17.5), (39.5, 51), "Glass", 0.7, top=(-62.2, -58, -15.8, 15.8), segments=3)
slats("rear_grille", -60.2, 16, (20, 22.6, 25.2), "Rim", 1.6)
box("tail_plate", (-62.6, -60), (-6, 6), (29.5, 33.5), "Rim", 0.4)
box("diffusor", (-61.5, -50), (-19, 19), (8.4, 14), "Black", 0.8, top=(-62.5, -48, -21, 21))
underbody(-46, 50, 17, 7.0, False)
wells(body)
finish("mammut", "alloy", body)
