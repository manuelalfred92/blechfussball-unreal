r"""Eigenes Auto "Mammut": moderner Kleinbus, real 4,90 x 1,95 x 1,95 m (eigener Entwurf).

  blender --background --factory-startup --python tools/art/gen_car_mammut.py [-- <vorschau.png> [Breite]]
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from own_car_kit import *  # noqa: F401,F403

axles((41, 9.2, 6.6), (-37, 9.2, 6.6), 25.0)
# z, x hinten, x vorn, Breite Mitte/vorn/hinten, Pfeilung vorn/hinten
body = loft_z("body", [
    (5.2, -60, 57.5, 22.8, 19.5, 21.5, 7, 2),
    (7.0, -62.6, 61.8, 24.6, 21.5, 23.4, 7.5, 2),
    (15, -63.6, 63.4, 25.3, 22.4, 24.4, 8, 2),
    (21.5, -63.7, 62.6, 25.4, 22.4, 24.5, 9, 2),
    (25.4, -63.5, 55.0, 25.2, 21.8, 24.3, 10, 2),
    (28.4, -63.2, 46.5, 24.6, 21.6, 23.8, 9, 2),
    (45.6, -61.4, 21.5, 22.4, 20.0, 21.8, 6, 2),
    (49.2, -58.5, 13.0, 19.8, 17.6, 19.4, 5, 2),
    (50.4, -48, 3, 12, 10, 12, 3, 2),
], radius=2.2, corner=(9, 7, 40, 4.5, 9))
wheel_wells(body)
skin = Surface(body)
for s, d in ((1, "L"), (-1, "R")):
    # Tuerfugen als echte Spalte
    skin.groove(body, d, [(12.6, 46.6), (12.6, 7.4), (28.0, 7.4), (30.6, 20.5), (32.5, 27.0)])
    skin.groove(body, d, [(-15.6, 46.6), (-15.6, 7.4), (11.0, 7.4)])
    skin.groove(body, d, [(-17, 25.6), (-52, 25.6)], 0.34)
    skin.groove(body, d, [(-53.5, 20.6), (-48.5, 20.6), (-48.5, 15.6), (-53.5, 15.6), (-53.5, 20.4)], 0.16, 0.8)
    # Charaktersicke auf der Flanke
    skin.groove(body, d, [(29, 12.2), (-24, 12.2)], 0.3)
    # Motorhaube
    skin.groove(body, "top", [(56.0, 17.0 * s), (47.5, 18.6 * s)], 0.2)
skin.groove(body, "rear", [(-20.4, 45.0), (-22.6, 28), (-21.6, 12.2), (21.6, 12.2), (22.6, 28), (20.4, 45.0)])
skin.groove(body, "front", [(-19.5, 20.6), (0, 20.9), (19.5, 20.6)], 0.2)


def side(s, d):
    # Scheiben: Dreieck, Tuer, Schiebetuer, Heck; Gummi und Chromleiste
    skin.window("win_q" + d, d, [(35.4, 29.6), (26.4, 37.0), (26.4, 29.6)], 0.8, 0.5)
    skin.window("win_a" + d, d, [(24.4, 29.6), (24.4, 38.6), (18.6, 44.2), (14.4, 44.2), (14.4, 29.6)], 1.2, 0.5)
    skin.window("win_b" + d, d, rect(-13.8, 10.8, 29.6, 44.2), 1.6, 0.5)
    skin.window("win_c" + d, d, [(-56.6, 29.6), (-17.4, 29.6), (-17.4, 44.2), (-55.2, 44.2)], 1.6, 0.5)
    skin.seam("belt" + d, d, [(37.0, 28.3), (-59.0, 28.3)], 0.22, "Chrome")
    for x in (15.4, 8.0):
        skin.patch(f"grip{d}{x}", d, fillet(rect(x - 0.4, x + 3.2, 24.2, 25.8), 0.6, True, 4), "Black", 0.1, 3)
        sweep(f"handle{d}{x}", [skin.at(d, x + v, 25.0, h) for v, h in ((-0.2, 0.1), (0.4, 0.55), (2.4, 0.55), (3.0, 0.1))], 0.32, "Chrome", 8)
    skin.patch("cladding" + d, d, fillet([(-26.0, 5.9), (30, 5.9), (30, 8.6), (-26.0, 8.6)], 0.6, True, 4), "Black", 0.35, 4)
    skin.patch("molding" + d, d, fillet(rect(-25, 29, 15.0, 16.1), 0.4, True, 4), "Black", 0.35, 3)
    flare("arch_f" + d, "f", s, -14, 194, 24.6, 25.7, 1.3)
    flare("arch_r" + d, "r", s, -14, 194, 24.9, 25.7, 1.3)
    mirror("mirror" + d, skin.at(d, 32.0, 29.6), P3(31.5, 26.2 * s, 31.2), s, (1.5, 3.0, 4.2))
    # Scheinwerfer: dunkles Gehaeuse, zwei Linsen, Lichtkante, Blinker
    lamp = fillet([(11.6 * s, 16.2), (20.4 * s, 16.2), (21.4 * s, 20.0), (12.6 * s, 19.6)], 0.8, True, 4)
    skin.patch("lamp" + d, "front", lamp, "Glass", 0.3, 5)
    for y in (14.6, 18.2):
        n = skin.normal("front", y * s, 18.0)
        round_lamp(f"beam{d}{y}", skin.at("front", y * s, 18.0) + n * 0.35, 1.25, n, 0.8, False)
    skin.seam("drl" + d, "front", [(12.2 * s, 16.0), (20.6 * s, 16.0), (21.7 * s, 20.0)], 0.32, "Headlight")
    skin.patch("blink" + d, "front", fillet(rect(*sorted((14.0 * s, 20.0 * s)), 14.4, 15.0), 0.25, True, 3), "Amberlight", 0.4, 2)
    skin.patch("fog_case" + d, "front", fillet(rect(*sorted((14.6 * s, 20.0 * s)), 8.2, 11.2), 0.8, True, 4), "Black", 0.25, 4)
    n = skin.normal("front", 17.4 * s, 9.7)
    round_lamp("fog" + d, skin.at("front", 17.4 * s, 9.7) + n * 0.4, 1.1, n, 0.8, False)
    # Rueckleuchten senkrecht: rot, Blinker, Rueckfahrlicht
    skin.patch("tail_case" + d, "rear", fillet(rect(*sorted((23.0 * s, 24.9 * s)), 14.8, 28.4), 0.6, True, 4), "Black", 0.3, 4)
    for name, z0, z1 in (("Taillight", 21.6, 27.8), ("Amberlight", 18.6, 21.2), ("Headlight", 15.4, 18.2)):
        skin.patch(f"tail_{name}{d}", "rear", fillet(rect(*sorted((23.3 * s, 24.6 * s)), z0, z1), 0.3, True, 3), name, 0.5, 3)
    skin.patch("reflector" + d, "rear", fillet(rect(*sorted((15 * s, 21 * s)), 9.0, 9.9), 0.3, True, 3), "Taillight", 1.0, 2)
    # Dachreling
    tube("rack" + d, [P3(-50, 18.6 * s, 49.2), P3(-48, 18.4 * s, 51.6), P3(6, 17.4 * s, 51.6), P3(9, 17.0 * s, 49.0)], 0.5, "Black", 1.5)
    for x in (-32, -13):
        sweep(f"rack_leg{d}{x}", [P3(x, 18.2 * s, 49.0), P3(x, 18.0 * s, 51.6)], 0.42, "Black", 8)
    # Schmutzfaenger
    box("flap" + d, (-47.6, -47.0), sorted(((TRACK["y"] - 6.4) * s, TRACK["y"] * s)), (3.4, 9.0), "Black", 0.1, segments=1)


both(side)
skin.window("screen", "front", [(-20.4, 30.0), (20.4, 30.0), (18.4, 44.0), (-18.4, 44.0)], 2.0, 0.7, off=0.5, rings=14)
skin.window("rear_window", "rear", [(-20.0, 30.2), (20.0, 30.2), (19.2, 43.6), (-19.2, 43.6)], 2.0, 0.6)
skin.patch("cowl", "front", fillet([(-20.0, 27.4), (20.0, 27.4), (20.2, 28.9), (-20.2, 28.9)], 0.5, True, 4), "Black", 0.3, 3)
for y0, y1 in ((-2.0, -16.0), (15.0, 1.0)):  # Scheibenwischer
    sweep("wiper_arm", [skin.at("front", y0 + (y1 - y0) * i / 12, 28.6 + 3.4 * math.sin(math.pi * i / 24), 1.0) for i in range(13)], 0.22, "Black", 6)
    sweep("wiper_blade", [skin.at("front", y0 + (y1 - y0) * i / 12 * 1.05, 30.6 + 1.6 * i / 12, 0.85) for i in range(13)], 0.26, "Black", 6)
sweep("rear_wiper", [skin.at("rear", -10 + i, 31.4, 0.7) for i in range(13)], 0.24, "Black", 6)
# Kuehler: schmaler Grill oben, grosser Einlass unten mit Waben-Stegen
skin.patch("grille", "front", fillet([(-10.6, 16.6), (10.6, 16.6), (11.4, 19.2), (-11.4, 19.2)], 0.7, True, 4), "Black", 0.25)
for z in (17.3, 18.4):
    skin.patch(f"slat{z}", "front", fillet(rect(-10.2, 10.2, z, z + 0.35), 0.12, True, 2), "Chrome", 0.5, 2)
skin.patch("intake", "front", fillet([(-13.2, 7.8), (13.2, 7.8), (12.4, 12.4), (-12.4, 12.4)], 0.9, True, 4), "Black", 0.25)
for i in range(4):
    skin.patch(f"mesh{i}", "front", fillet(rect(-12.0, 12.0, 8.5 + i * 0.95, 8.75 + i * 0.95), 0.1, True, 2), "Rim", 0.45, 2)
plate("plate_f", "front", skin, -5, 5, 13.0, 15.2)
plate("plate_r", "rear", skin, -5, 5, 18.4, 20.8)
skin.patch("plate_light", "rear", fillet(rect(-6, 6, 22.0, 23.2), 0.4, True, 3), "Chrome", 0.6, 3)
box("rear_bumper", (-64.6, -58), (-22.6 * W, 22.6 * W), (6.4, 11.0), "Black", 0.9, segments=4)
box("lip", (54, 60.6), (-17.5 * W, 17.5 * W), (4.6, 5.8), "Black", 0.4, top=(54, 61.6, -18.5 * W, 18.5 * W))
box("spoiler", (-64.0, -56), (-19.0 * W, 19.0 * W), (47.6, 48.8), "Paint", 0.5, top=(-63.0, -55, -18.6 * W, 18.6 * W), segments=3)
skin.patch("brake_top", "rear", fillet(rect(-5, 5, 45.0, 45.7), 0.25, True, 3), "Taillight", 0.35, 2)
for x in (-40, -22, -4):
    box(f"bar{x}", (x - 1.0, x + 1.0), (-18.3 * W, 18.3 * W), (51.4, 52.2), "Rim", 0.3)
lathe("antenna", [(1.4, 0), (1.2, 0.5), (0.5, 1.6), (0, 1.8)], 20, "Black", "Z", (-55, 0, 49.6))
lathe("tip", [(1.0, -57), (1.0, -64.2), (0.75, -64.2), (0.7, -62)], 24, "Chrome", "X", P3(0, -14, 5.4))
underbody(-56, 50, 17, 5.4)

finish("mammut", "alloy")
