r"""Eigenes Auto "Elch": Doppelkabinen-Pick-up, real 5,30 x 2,00 x 1,90 m (eigener Entwurf).

  blender --background --factory-startup --python tools/art/gen_car_elch.py [-- <vorschau.png> [Breite]]
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from own_car_kit import *  # noqa: F401,F403

axles((43.5, 10.9, 7.6), (-42.5, 10.9, 7.6), 26.0)
body = loft_x("body", [
    (67.4, (20, 14.0), (23.6, 15.6), (24.6, 29.0), (22.6, 31.0), 31.5),
    (65.8, (22, 11.6), (25.0, 14.0), (25.7, 30.2), (23.4, 32.6), 33.2),
    (44, (22, 10.8), (25.4, 13.6), (26.0, 31.0), (23.6, 33.6), 34.6),
    (22, (22, 10.4), (25.2, 13.0), (25.7, 31.2), (24.0, 34.0), 34.8),
    (-22, (22, 10.4), (25.2, 13.0), (25.8, 31.4), (24.6, 34.2), 34.2),
    (-62, (21, 12.0), (25.2, 14.6), (25.8, 31.4), (24.6, 34.2), 34.2),
    (-67.6, (20, 14.6), (24.4, 17.0), (25.2, 30.8), (24.0, 33.6), 33.6),
    (-68.4, (19, 15.6), (23.6, 18.0), (24.5, 30.0), (23.2, 32.6), 32.6),
], radius=3.4, corner=(2, 2.2, 1.8, 1.0, 16))
wheel_wells(body, 1.9)
cut(body, box("bed", (-65.4, -25.4), (-22.2 * W, 22.2 * W), (25.2, 60), "Black", 0.0))
cabin = loft_z("cabin", [
    (31, -23.6, 27.5, 24.8, 22.6, 24.4, 3.4, 1),
    (34.6, -23.4, 22.5, 24.0, 22.0, 23.6, 3.4, 1),
    (46.0, -20.6, 3.8, 20.4, 18.8, 20.0, 2.8, 1),
    (48.4, -17.8, -1.4, 17.6, 15.8, 17.2, 3, 1),
    (49.0, -12, -6, 8, 7, 8, 1, 1),
], radius=1.4, corner=(8, 4, 30, 2.4, 8))
bulge = loft_z("bulge", [(32, 26, 61, 12.6, 10.4, 13, 3, 1), (35.2, 27, 59, 11.8, 9.4, 12.2, 3, 1), (35.9, 29, 56.5, 10.6, 8.2, 11, 3, 1), (36.1, 34, 50, 6, 5, 6, 2, 1)], radius=0.9, corner=(4, 2.5, 10, 2, 4))
skin = Surface(body, cabin, bulge)
for s, d in ((1, "L"), (-1, "R")):
    skin.groove(body, d, [(20.6, 33.4), (21.4, 24), (20.0, 12.4), (-0.6, 12.4), (-0.6, 33.8)], 0.22)
    skin.groove(body, d, [(-2.2, 33.8), (-2.2, 12.4), (-19.0, 12.4), (-22.0, 18), (-22.0, 33.8)], 0.22)
    skin.groove(body, d, [(-24.4, 33.9), (-24.4, 11.4)], 0.3)  # Spalt Kabine/Pritsche
    skin.groove(body, d, [(-62.5, 29.4), (-57.8, 29.4), (-57.8, 25.2), (-62.5, 25.2), (-62.5, 29.2)], 0.15, 0.7)
    skin.groove(body, "top", [(65.0, 20.4 * s), (28.0, 21.8 * s)], 0.2)
skin.groove(body, "rear", [(-21.0, 32.4), (-21.0, 20.4), (21.0, 20.4), (21.0, 32.4)], 0.24, 0.6)


def side(s, d):
    skin.window("win_a" + d, d, [(15.6, 35.4), (3.4, 44.2), (0.4, 44.6), (0.4, 35.4)], 0.8, 0.5)
    skin.window("win_b" + d, d, [(-2.4, 35.4), (-2.4, 44.9), (-16.6, 44.6), (-18.2, 35.4)], 0.8, 0.5)
    skin.seam("belt" + d, d, [(20.0, 34.7), (-20.4, 34.7)], 0.2, "Black")
    for x in (1.6, -20.2):
        skin.patch(f"grip{d}{x}", d, fillet(rect(x - 0.3, x + 3.9, 28.6, 30.6), 0.7, True, 4), "Black", 0.08, 3)
        sweep(f"handle{d}{x}", [skin.at(d, x + v, 29.7, h) for v, h in ((-0.1, 0.1), (0.5, 0.6), (3.1, 0.6), (3.7, 0.1))], 0.34, "Black", 8)
    skin.patch("molding" + d, d, fillet(rect(-21.6, 20.0, 18.0, 19.6), 0.5, True, 4), "Black", 0.35, 3)
    # Trittbrett mit Haltern und Gummi-Trittflaechen
    tube("step" + d, [P3(25, 21 * s, 10.6), P3(22, 25.6 * s, 9.0), P3(-22, 25.6 * s, 9.0), P3(-25, 21 * s, 10.6)], 1.15, "Chrome", 2.0, 14)
    for x in (11, -11):
        box(f"pad{d}{x}", (x - 6, x + 6), sorted(((25.6 * W - 0.8) * s, (25.6 * W + 0.8) * s)), (9.7, 10.3), "Black", 0.15)
    flare("arch_f" + d, "f", s, -12, 192, 25.0, 27.0, 2.1, gap=1.7)
    flare("arch_r" + d, "r", s, -12, 192, 25.0, 27.0, 2.1, gap=1.7)
    for ax in ("f", "r"):  # Schrauben der Radlaeufe
        x, r, _ = AXLES[ax]
        for a in (25, 50, 75, 105, 130, 155):
            t = math.radians(a)
            lathe("bolt", [(0.28, 0), (0.28, 0.25), (0, 0.32)], 8, "Rim", "Y", (x + (r + 3.1) * math.cos(t), 26.25 * W * s, r + (r + 3.1) * math.sin(t)), Matrix.Rotation(0 if s > 0 else math.pi, 3, "X"))
    mirror("mirror" + d, skin.at(d, 17.6, 34.0), P3(17.4, 26.4 * s, 36.0), s, (1.8, 3.6, 4.4), "Black")
    # Scheinwerfer: Rechteck mit zwei Projektoren, C-foermiges Tagfahrlicht
    skin.patch("lamp" + d, "front", fillet(rect(*sorted((15.2 * s, 23.4 * s)), 22.4, 28.8), 0.8, True, 4), "Glass", 0.3, 6)
    for z in (24.1, 27.1):
        round_lamp(f"beam{d}{z}", skin.at("front", 18.3 * s, z) + Vector((0.45, 0, 0)), 1.25, depth=0.8, halo=False)
    skin.seam("drl" + d, "front", [(16.0 * s, 28.4), (22.8 * s, 28.4), (22.8 * s, 22.8), (16.0 * s, 22.8)], 0.36, "Headlight")
    skin.patch("blink" + d, "front", fillet(rect(*sorted((20.3 * s, 21.9 * s)), 23.8, 27.4), 0.3, True, 3), "Amberlight", 0.45, 3)
    round_lamp("fog" + d, P3(69.3, 18.0 * s, 15.2), 1.35, depth=1.2, halo=False)
    # Rueckleuchten
    skin.patch("tail_case" + d, "rear", fillet(rect(*sorted((21.7 * s, 24.4 * s)), 20.6, 31.4), 0.6, True, 4), "Black", 0.3, 4)
    for name, z0, z1 in (("Taillight", 27.2, 31.0), ("Headlight", 24.8, 26.8), ("Taillight", 21.0, 24.4)):
        skin.patch(f"tail{d}{z0}", "rear", fillet(rect(*sorted((22.0 * s, 24.1 * s)), z0, z1), 0.35, True, 3), name, 0.55, 3)
    # Ueberrollbuegel
    tube("hoop" + d, [P3(-27.5, 23.2 * s, 33.5), P3(-27.5, 20.6 * s, 47.6), P3(-27.5, 0, 48.2)], 1.05, "Black", 4.0, 14)
    sweep("strut" + d, [P3(-28, 20.9 * s, 45.4), P3(-52, 23.2 * s, 34.6)], 0.85, "Black", 12)
    box("rail" + d, (-66.4, -25.0), sorted((22.2 * W * s, 24.7 * W * s)), (33.9, 34.8), "Black", 0.25)
    for x in (-34, -46, -58):  # Zurroesen
        tube(f"cleat{d}{x}", [P3(x - 1, 22.3 * s, 31.6), P3(x - 1, 21.2 * s, 31.6), P3(x + 1, 21.2 * s, 31.6), P3(x + 1, 22.3 * s, 31.6)], 0.25, "Chrome", 0.5, 8)
    tube("hook" + d, [P3(64, 11 * s, 11.8), P3(70.2, 11 * s, 11.8), P3(70.2, 13.4 * s, 11.8), P3(64, 13.4 * s, 11.8)], 0.5, "Paint", 0.9, 10)
    box("flap" + d, (-55.6, -55.0), sorted(((TRACK["y"] - 7.4) * s, TRACK["y"] * s)), (3.6, 13.0), "Black", 0.1, segments=1)
    damper("shock" + d, P3(-44, 14 * s, 9.5), P3(-41, 13 * s, 22), 1.1, 7)
    damper("shock_f" + d, P3(43, 14 * s, 9.5), P3(42, 13 * s, 23), 1.1, 7)


both(side)
skin.window("screen", "front", [(-20.0, 36.4), (20.0, 36.4), (17.2, 45.2), (-17.2, 45.2)], 1.5, 0.6, off=0.6, rings=14)
skin.window("rear_window", "rear", rect(-17.2, 17.2, 37.0, 44.2), 1.0, 0.5)
for y0 in (-1.0, 14.0):
    sweep("wiper", [skin.at("front", y0 - 13.0 * i / 12, 36.8 + 1.2 * math.sin(math.pi * i / 12), 1.0) for i in range(13)], 0.24, "Black", 6)
# Grill mit Rahmen, Waben und Querbalken
skin.patch("grille_frame", "front", fillet(rect(-14.4, 14.4, 20.6, 29.6), 1.1, True, 4), "Black", 0.45, 5)
skin.patch("grille", "front", fillet(rect(-13.2, 13.2, 21.6, 28.6), 0.7, True, 4), "Black", 0.3, 6)
for i in range(6):
    skin.patch(f"slat{i}", "front", fillet(rect(-12.8, 12.8, 22.0 + i * 1.1, 22.35 + i * 1.1), 0.12, True, 2), "Rim", 0.65, 2)
for i in range(11):
    y = -12 + i * 2.4
    skin.patch(f"post{i}", "front", fillet(rect(y - 0.14, y + 0.14, 21.8, 28.3), 0.06, True, 2), "Rim", 0.6, 2)
skin.patch("crossbar", "front", fillet(rect(-14.2, 14.2, 24.4, 25.8), 0.4, True, 3), "Paint", 0.95, 3)
# Stahlstossfaenger mit Seilwinde und Unterfahrschutz
box("bumper", (62, 69.6), (-23.4 * W, 23.4 * W), (12.4, 19.4), "Black", 0.9, top=(62, 69.2, -24.4 * W, 24.4 * W), segments=4)
box("winch_slot", (69.2, 69.9), (-7.4 * W, 7.4 * W), (13.6, 17.8), "Rim", 0.4)
for z in (14.6, 16.8):
    sweep("fairlead", [P3(70.2, -5.6, z), P3(70.2, 5.6, z)], 0.5, "Chrome", 12)
sweep("winch_rope", [P3(70.6, -1.6, 15.7), P3(71.0, 0, 14.6), P3(70.8, 1.4, 13.0)], 0.35, "Black", 8)
grid("skid", [[P3(68.6, y, 12.6), P3(69.0, y, 12.0), P3(58, y * 0.88, 7.8), P3(57.4, y * 0.88, 8.6)] for y in (-12, 12)], ["Rim"], bevel=0.2)
# Heck
skin.patch("tail_handle", "rear", fillet(rect(-4.4, 4.4, 28.2, 30.6), 0.6, True, 4), "Black", 0.25, 3)
sweep("tail_pull", [skin.at("rear", y, 29.8, 0.55) for y in (-3.4, -1.7, 0, 1.7, 3.4)], 0.35, "Chrome", 8)
skin.patch("tail_band", "rear", fillet(rect(-19.0, 19.0, 22.2, 25.6), 0.7, True, 4), "Black", 0.22, 4)
box("rear_bumper", (-70.4, -64), (-23.6 * W, 23.6 * W), (12.4, 18.4), "Chrome", 0.8, segments=4)
box("bumper_step", (-70.2, -65.5), (-9 * W, 9 * W), (18.0, 18.8), "Black", 0.2)
grid("plate_r", [[(-70.4 - dx, y, z) for y, z in ((-5, 14.0), (5, 14.0), (5, 16.4), (-5, 16.4))] for dx in (0, 0.25)], ["Rim"], bevel=0.08)
box("hitch", (-72.0, -66), (-1.4, 1.4), (10.4, 12.6), "Black", 0.25)
lathe("hitch_ball", [(0.6, 12.4), (0.6, 13.4), (1.1, 13.9), (1.1, 14.6), (0, 15.2)], 20, "Chrome", "Z", (-71.2, 0, 0))
box("tail_rail", (-67.8, -65.4), (-22.4 * W, 22.4 * W), (33.0, 34.2), "Black", 0.25)
for i in range(13):  # Riffelung der Ladeflaeche
    y = (-19.2 + i * 3.2) * W
    box(f"rib{i}", (-65.2, -25.6), (y - 0.7 * W, y + 0.7 * W), (24.8, 25.7), "Black", 0.2, segments=1)
# Ersatzrad liegt in der Ladeflaeche
lathe("spare", [(5.6, -3.6), (6.0, -0.2), (9.6, 0), (10.6, -1.2), (10.6, -5.6), (9.6, -6.8), (5.6, -6.8)], 56, "Tire", "Z", (-39.5, 0, 32.6))
lathe("spare_rim", [(5.9, -0.8), (5.4, -1.6), (2.6, -2.2), (2.2, -1.4), (0, -1.4)], 40, "Rim", "Z", (-39.5, 0, 32.6))
# LED-Balken auf dem Dach
box("led_case", (1.6, 3.8), (-15.6 * W, 15.6 * W), (47.4, 49.4), "Black", 0.4, segments=3)
for i in range(12):
    y = (-13.75 + i * 2.5) * W
    box(f"led{i}", (3.5, 4.15), (y - 0.95 * W, y + 0.95 * W), (47.8, 49.0), "Headlight", 0.2)
for s in (1, -1):
    box("led_foot", (0.6, 2.8), sorted((14.2 * W * s, 15.4 * W * s)), (45.8, 48.0), "Black", 0.2)
lathe("antenna", [(0.5, 0), (0.45, 0.8), (0.12, 1.2), (0.1, 7.0), (0, 7.1)], 10, "Black", "Z", P3(-15, 13, 47.8))
underbody(-60, 56, 16, 10.4)

finish("elch", "offroad")
