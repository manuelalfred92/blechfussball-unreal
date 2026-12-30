r"""Eigenes Auto "Bueffel": Muscle-Car, real 4,80 x 1,93 x 1,36 m (eigener Entwurf).

  blender --background --factory-startup --python tools/art/gen_car_bueffel.py [-- <vorschau.png> [Breite]]
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from own_car_kit import *  # noqa: F401,F403

axles((39.5, 9.0, 6.8), (-33.0, 9.3, 7.8), 24.9)
# x, Boden, Schweller, Schulter, Haubenkante (je y, z), Mitte z
body = loft_x("body", [
    (62.2, (17, 9.0), (20.6, 10.6), (21.8, 18.6), (19.6, 20.4), 20.8),
    (60.6, (18.5, 6.4), (23.0, 8.4), (23.9, 19.4), (21.4, 21.5), 22.1),
    (40, (20, 5.4), (24.3, 8.2), (25.1, 20.8), (22.2, 23.0), 24.0),
    (12, (20, 5.2), (23.9, 7.6), (24.3, 21.0), (21.8, 24.3), 25.2),
    (-12, (20, 5.2), (23.9, 7.6), (24.4, 21.6), (22.0, 25.0), 25.6),
    (-33, (20, 5.6), (24.4, 8.6), (25.3, 23.4), (22.6, 26.5), 27.0),
    (-55, (19, 7.6), (23.6, 10.0), (24.7, 23.2), (21.8, 26.6), 27.0),
    (-61.4, (18, 9.6), (22.2, 12.0), (23.6, 22.4), (20.8, 25.8), 26.2),
    (-62.4, (17, 10.8), (21.0, 13.0), (22.6, 21.8), (20.0, 24.8), 25.2),
], radius=5, corner=(2, 2.6, 2.6, 1.6, 22))
wheel_wells(body, 1.2)
cabin = loft_z("cabin", [
    (23, -52, 19, 21.6, 18.6, 18.6, 4, 4),
    (26.2, -47.5, 11.6, 20.6, 18.0, 17.6, 4, 4),
    (33.0, -28.0, -4.6, 16.9, 15.4, 15.2, 3, 2.5),
    (35.0, -22.5, -10.5, 13.4, 12.2, 12.2, 2.5, 2),
    (35.5, -18, -14, 6, 5, 5, 1, 1),
], radius=1.5, corner=(6, 3.4, 24, 4, 6))
skin = Surface(body, cabin)
hood = Surface(body)
for s, d in ((1, "L"), (-1, "R")):
    skin.groove(body, d, [(13.6, 24.6), (14.6, 16), (12.8, 7.2), (-14.0, 7.2), (-17.2, 14), (-16.6, 24.8)], 0.2)
    hood.groove(body, "top", [(58.6, 17.8 * s), (18.0, 19.6 * s)], 0.2)
    skin.groove(body, "top", [(-50.0, 17.6 * s), (-58.8, 17.4 * s)], 0.2)
    # Sicke laengs ueber Tuer und Kotfluegel
    skin.groove(body, d, [(27.5, 17.4), (-20.5, 17.4)], 0.26)
hood.groove(body, "top", [(58.6, -17.6), (59.2, 0), (58.6, 17.6)], 0.2)
skin.groove(body, "top", [(-58.8, -17.4), (-59.0, 0), (-58.8, 17.4)], 0.2)


def side(s, d):
    skin.window("win_a" + d, d, [(4.4, 26.9), (-8.2, 32.4), (-15.0, 32.8), (-15.0, 26.9)], 0.7, 0.45)
    skin.window("win_b" + d, d, [(-17.0, 27.0), (-17.0, 32.8), (-24.0, 32.2), (-34.0, 27.5)], 0.8, 0.45)
    skin.seam("gutter" + d, d, [(8.4, 26.5), (-36.0, 27.0)], 0.2, "Chrome")
    skin.patch("grip" + d, d, fillet(rect(-13.6, -10.0, 19.6, 21.0), 0.5, True, 4), "Black", 0.08, 3)
    sweep("handle" + d, [skin.at(d, -13.6 + v, 20.4, h) for v, h in ((0, 0.1), (0.5, 0.5), (3.0, 0.5), (3.5, 0.1))], 0.28, "Chrome", 8)
    # Luftauslass im Kotfluegel
    skin.patch("vent" + d, d, fillet([(25.6, 11.0), (22.2, 11.0), (21.2, 15.6), (24.6, 15.6)], 0.5, True, 4), "Black", 0.12, 4)
    for i in range(3):
        skin.patch(f"vent_fin{d}{i}", d, fillet([(25.0 - i * 0.22, 11.9 + i * 1.2), (22.4 - i * 0.22, 11.9 + i * 1.2), (22.3 - i * 0.22, 12.3 + i * 1.2), (24.9 - i * 0.22, 12.3 + i * 1.2)], 0.1, True, 2), "Chrome", 0.35, 2)
    skin.patch("sill" + d, d, fillet([(-20.5, 5.9), (27.0, 5.9), (27.0, 8.0), (-20.5, 8.0)], 0.5, True, 4), "Black", 0.3, 3)
    skin.patch("marker_f" + d, d, fillet(rect(54.0, 57.4, 15.2, 16.4), 0.3, True, 3), "Amberlight", 0.25, 2)
    skin.patch("marker_r" + d, d, fillet(rect(-58.2, -54.8, 17.0, 18.2), 0.3, True, 3), "Taillight", 0.25, 2)
    flare("arch_f" + d, "f", s, -12, 192, 24.5, 25.4, 0.9, "Paint", 1.0)
    flare("arch_r" + d, "r", s, -12, 192, 24.7, 25.7, 1.1, "Paint", 1.0)
    mirror("mirror" + d, skin.at(d, 7.5, 25.4), P3(7.4, 24.8 * s, 27.2), s, (1.7, 3.4, 2.2))
    # Doppelscheinwerfer im Grill
    for y in (19.4, 14.9):
        round_lamp(f"head{d}{y}", skin.at("front", y * s, 15.9) + Vector((0.35, 0, 0)), 2.0, (1, 0.03 * s, 0), 1.2, y > 17)
    skin.patch("blink" + d, "front", fillet(rect(*sorted((15.0 * s, 20.2 * s)), 9.7, 10.9), 0.4, True, 3), "Amberlight", 0.35, 3)
    # Rueckleuchten: drei Kammern je Seite mit Chromrahmen
    skin.patch("tail_frame" + d, "rear", fillet(rect(*sorted((8.6 * s, 21.2 * s)), 17.6, 21.9), 0.6, True, 4), "Chrome", 0.45, 4)
    skin.patch("tail_dark" + d, "rear", fillet(rect(*sorted((8.95 * s, 20.85 * s)), 17.95, 21.55), 0.45, True, 4), "Black", 0.6, 4)
    for i in range(3):
        y = 20.5 - i * 3.9
        skin.patch(f"tail{d}{i}", "rear", fillet(rect(*sorted((y * s, (y - 3.4) * s)), 18.3, 21.2), 0.35, True, 3), "Taillight", 0.8, 3)
    for y in (13.4, 16.2):  # Doppelendrohre
        lathe(f"tip{d}{y}", [(1.05, -56), (1.15, -63.4), (0.85, -63.4), (0.8, -61)], 28, "Chrome", "X", P3(0, y * s, 8.2))
    # Haubennadeln und Rallyestreifen
    lathe("pin" + d, [(0.7, 0), (0.7, 0.2), (0.25, 0.3), (0.25, 0.8), (0, 0.9)], 16, "Chrome", "Z", hood.at("top", 55.5, 12.5 * s))
    for name, x0, x1, src in (("hood_a", 58.0, 40.5, hood), ("roof", -8.0, -25.0, skin), ("deck", -50.0, -58.2, skin)):
        src.ribbon(f"stripe_{name}{d}", x0, x1, 4.4 * s, 5.0, off=0.1)
    skin.patch("seat_vent" + d, "top", fillet([(20.6, 6 * s), (18.6, 6 * s), (18.6, 17 * s), (20.6, 16 * s)], 0.3, True, 3), "Black", 0.12, 3)


both(side)
skin.window("screen", "top", [(13.2, -16.4), (13.2, 16.4), (-3.4, 14.2), (-3.4, -14.2)], 1.4, 0.55, off=0.35, rings=12)
skin.window("back_glass", "top", [(-29.4, -13.4), (-29.4, 13.4), (-45.4, 15.0), (-45.4, -15.0)], 1.6, 0.55, off=0.3, rings=12)
for y0 in (-1.0, 11.0):
    sweep("wiper", [skin.at("top", 13.0 - 1.4 * math.sin(math.pi * i / 12), y0 - 10.5 * i / 12, 0.6) for i in range(13)], 0.2, "Black", 6)
# Haubenhutze: flach, zwei Einlaesse
scoop = loft_z("scoop", [
    (22.5, 20, 41.5, 8.4, 7.2, 6.6, 1.2, 3), (25.4, 21.5, 40.8, 7.9, 6.9, 5.8, 1.2, 3), (27.2, 27, 39.4, 6.9, 6.2, 4.8, 1.0, 3), (27.4, 30, 37, 4, 4, 3, 0.5, 1),
], radius=0.7, corner=(1.2, 0.9, 8, 2, 2))
sk = Surface(scoop)
for s in (1, -1):
    sk.patch("scoop_mouth", "front", fillet(rect(*sorted((0.5 * s, 5.8 * s)), 25.0, 26.5), 0.35, True, 3), "Black", 0.15, 3, 0.7)
# Grill
skin.patch("grille_frame", "front", fillet([(-22.3, 12.9), (22.3, 12.9), (21.9, 18.9), (-21.9, 18.9)], 1.0, True, 4), "Chrome", 0.2, 6)
skin.patch("grille", "front", fillet([(-21.9, 13.25), (21.9, 13.25), (21.5, 18.55), (-21.5, 18.55)], 0.8, True, 4), "Black", 0.32, 8)
for i in range(6):
    skin.patch(f"bar{i}", "front", fillet(rect(-12.2, 12.2, 13.9 + i * 0.75, 14.1 + i * 0.75), 0.08, True, 2), "Rim", 0.55, 2)
for y in (-8, -4, 0, 4, 8):
    skin.patch(f"post{y}", "front", fillet(rect(y - 0.12, y + 0.12, 13.6, 18.2), 0.05, True, 2), "Rim", 0.5, 2)
skin.patch("lower", "front", fillet([(-13.6, 7.6), (13.6, 7.6), (13.0, 10.6), (-13.0, 10.6)], 0.7, True, 4), "Black", 0.25, 5)
for i in range(3):
    skin.patch(f"lower_bar{i}", "front", fillet(rect(-12.6, 12.6, 8.2 + i * 0.8, 8.4 + i * 0.8), 0.08, True, 2), "Rim", 0.45, 2)
# Chromstossfaenger mit Hoernern, vorn und hinten


def bumper(name, line, z, h):
    rings = []
    for p in dense([Vector((x, y * W)) for x, y in line], 6):
        c = 1 if line[2][0] > 0 else -1
        rings.append([(p.x + c * dx, p.y, z + dz) for dx, dz in ((0, -h), (0.9, -h * 0.75), (1.25, 0), (0.9, h * 0.75), (0, h), (-0.4, 0))])
    grid(name, rings, ["Chrome"])


bumper("bumper_f", [(55.0, 24.7), (60.0, 23.6), (62.4, 19), (63.0, 0), (62.4, -19), (60.0, -23.6), (55.0, -24.7)], 11.9, 0.95)
bumper("bumper_r", [(-55.5, 24.6), (-60.6, 23.4), (-62.8, 18), (-63.2, 0), (-62.8, -18), (-60.6, -23.4), (-55.5, -24.6)], 15.0, 1.0)
for s in (1, -1):
    box("horn", (62.6, 64.6), sorted((9.2 * W * s, 10.6 * W * s)), (10.4, 13.6), "Chrome", 0.5, segments=3)
grid("splitter", [[(x - 6, y * 0.92, 4.9), (x + 0.3, y, 4.7), (x + 0.3, y, 5.3), (x - 6, y * 0.92, 6.6)] for x, y in [(p.x, p.y * W) for p in dense([(55, 24.4), (59.6, 21.8), (61.6, 12), (62.0, 0), (61.6, -12), (59.6, -21.8), (55, -24.4)], 4)]], ["Black"])
# Heck
skin.patch("tail_center", "rear", fillet(rect(-8.2, 8.2, 17.8, 21.7), 0.5, True, 4), "Black", 0.35, 4)
lathe("fuel_cap", [(1.7, 0), (1.7, 0.5), (1.35, 0.75), (1.2, 0.5), (0, 0.6)], 32, "Chrome", "X", skin.at("rear", 0, 19.7) + Vector((-0.3, 0, 0)), Matrix.Rotation(math.pi, 3, "Z"))
plate("plate_r", "rear", skin, -5, 5, 10.9, 13.2)
box("diffusor", (-61.8, -50), (-19 * W, 19 * W), (6.8, 10.8), "Black", 0.5, top=(-62.4, -50, -19 * W, 19 * W))
rings = []
for i in range(41):  # Heckspoiler auf Stuetzkante
    y = -21.6 + 43.2 * i / 40
    e = (abs(y) / 21.6) ** 6
    z = 26.6 - 1.0 * (abs(y) / 21.6) ** 2
    rings.append([(-57.6, y * W, z - 0.6), (-58.6, y * W, z + 1.3 - 0.9 * e), (-62.6 + 0.8 * e, y * W, z + 2.3 - 1.7 * e), (-62.9 + 0.8 * e, y * W, z + 1.8 - 1.7 * e), (-60.6, y * W, z - 0.8)])
grid("spoiler", rings, ["Paint"], bevel=0.12)
underbody(-54, 52, 17, 5.2)

finish("bueffel", "muscle")
