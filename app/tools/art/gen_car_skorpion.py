r"""Eigenes Auto "Skorpion": Wuestenbuggy, real 4,20 x 1,95 x 1,68 m (eigener Entwurf).

  blender --background --factory-startup --python tools/art/gen_car_skorpion.py [-- <vorschau.png> [Breite]]
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from own_car_kit import *  # noqa: F401,F403

axles((36, 9.6, 6.2), (-35, 11.2, 8.4), 25.3)
FX, FR, _ = AXLES["f"]
RX, RR, _ = AXLES["r"]
# Kantige Blechwanne: schmaler Bug, Cockpit fuer zwei
tub = loft_x("tub", [
    (50.5, (4.0, 12.4), (5.6, 13.4), (5.8, 17.0), (4.6, 18.2), 18.5),
    (47.5, (5.6, 9.6), (7.4, 11.0), (7.6, 18.0), (6.0, 19.8), 20.3),
    (33, (7.4, 7.6), (9.6, 9.2), (10.0, 21.0), (8.2, 23.4), 24.2),
    (18, (11, 6.8), (13.6, 8.4), (14.6, 22.4), (12.4, 25.6), 26.4),
    (8, (13, 6.6), (16.0, 8.2), (17.0, 22.4), (15.6, 24.6), 24.8),
    (-17, (13, 6.6), (16.0, 8.2), (17.0, 22.8), (15.6, 25.0), 25.2),
    (-25, (10.5, 8.0), (13.0, 10.0), (13.8, 22.4), (12.2, 24.4), 24.6),
], radius=3.0, corner=(0.9, 1.0, 0.9, 0.8, 8))
cut(tub, box("cockpit", (-18.5, 9.0), (-14.6 * W, 14.6 * W), (10.0, 60), "Black", 0.0, top=(-18.5, 11.5, -14.6 * W, 14.6 * W)))
skin = Surface(tub)
for s, d in ((1, "L"), (-1, "R")):
    skin.groove(tub, "top", [(47.0, 5.2 * s), (32, 7.4 * s), (15.5, 11.2 * s)], 0.18)
    skin.groove(tub, d, [(13.5, 23.5), (11.6, 8.8), (-16.0, 8.8), (-16.0, 23.6)], 0.2)
    skin.groove(tub, d, [(30, 19.4), (30, 10.4), (17, 9.4)], 0.18)
skin.groove(tub, "top", [(46.8, -5.0), (46.8, 5.0)], 0.18)


def side(s, d):
    # Schmale Schutzbleche auf Haltern
    flare("guard_f" + d, "f", s, 48, 142, 21.8, 25.0, 0.7, "Paint", 1.7, ends=0.75)
    flare("guard_r" + d, "r", s, 42, 128, 20.4, 25.0, 0.8, "Paint", 1.9, ends=0.75)
    for ax, r, a in ((FX, FR, 70), (FX, FR, 118), (RX, RR, 62), (RX, RR, 108)):
        t = math.radians(a)
        sweep("stay" + d, [Vector((ax + (r + 1.7) * math.cos(t), 21.6 * W * s, r + (r + 1.7) * math.sin(t))), Vector((ax + (r - 3) * math.cos(t) * 0.8, TRACK["y"] * s * 0.6, r + 5))], 0.35, "Black", 8)
    # Vorderachse: Doppelquerlenker aus Rohr, Spurstange, Federbein mit Ausgleichsbehaelter
    hub_f = Vector((FX, (TRACK["y"] - AXLES["f"][2]) * s, FR))
    for dx in (-5.5, 5.5):
        sweep("arm_lo" + d, [P3(FX + dx, 7 * s, 9.6), hub_f + Vector((0, 0.6 * s, -2.6))], 0.6, "Black", 10)
        sweep("arm_up" + d, [P3(FX + dx * 0.8, 8 * s, 15.8), hub_f + Vector((0, 0.6 * s, 2.6))], 0.5, "Black", 10)
    sweep("tierod" + d, [P3(FX + 3.4, 8 * s, 12.4), hub_f + Vector((3.2, 0, 0))], 0.35, "Chrome", 8)
    lathe("hub_f" + d, [(0, -1.6), (2.4, -1.2), (2.4, 2.2), (0, 2.4)], 24, "Rim", "Y", hub_f)
    a, b = hub_f.lerp(P3(FX, 7 * s, 9.6), 0.28) + Vector((0, 0, -0.6)), P3(FX - 1.5, 10.6 * s, 25.2)
    damper("coil_f" + d, a, b, 1.35, 8)
    sweep("reservoir_f" + d, [b + Vector((-2.2, 0, -5)), b + Vector((-2.2, 0, -0.6))], 0.62, "Rim", 12)
    # Hinterachse: Laengslenker, Antriebswelle, Fangriemen, langes Federbein
    hub_r = Vector((RX, (TRACK["y"] - AXLES["r"][2]) * s, RR))
    for y, z in ((15, 8.2), (14, 11.4)):
        sweep("trail" + d, [P3(-13, y * s, z), hub_r + Vector((1.5, 0, z - 11.4))], [1.0, 0.75], "Black", 10)
    sweep("lateral" + d, [P3(-41, 5 * s, 10), hub_r + Vector((-1.5, 0, -1.6))], 0.55, "Black", 10)
    sweep("shaft" + d, [P3(RX, 4 * s, 12.6), hub_r], 0.7, "Chrome", 12)
    for y in (7.2, 0):  # Gelenkmanschetten
        c = hub_r.lerp(P3(RX, 4 * s, 12.6), 0.12 if y == 0 else 0.86)
        lathe("boot" + d, [(0.7, -1.6), (1.5, -1.0), (1.2, -0.5), (1.6, 0), (1.2, 0.5), (1.5, 1.0), (0.7, 1.6)], 20, "Black", "Y", c)
    lathe("hub_r" + d, [(0, -1.8), (2.8, -1.4), (2.8, 2.2), (0, 2.4)], 24, "Rim", "Y", hub_r)
    a, b = hub_r + Vector((4.0, -0.6 * s, 0.6)), P3(-26.5, 13.4 * s, 33.0)
    damper("coil_r" + d, a, b, 1.6, 10)
    sweep("reservoir_r" + d, [b + Vector((1.6, 1.4 * s, -7.5)), b + Vector((0.6, 1.2 * s, -1.0))], 0.75, "Rim", 12)
    # Rohrrahmen
    tube("cage_main" + d, [P3(28, 8.8 * s, 23), P3(13, 14.8 * s, 27.4), P3(1.5, 13.4 * s, 41.0), P3(-15, 13.4 * s, 41.8), P3(-34, 10.6 * s, 31.5), P3(-50, 8.0 * s, 19.5)], 0.8, "Paint", 4.0, 14)
    tube("hoop" + d, [P3(-15.8, 16.4 * s, 9), P3(-15.8, 16.4 * s, 25), P3(-15.4, 13.6 * s, 41.6)], 0.8, "Paint", 3.0, 14)
    sweep("door_bar" + d, [P3(12.4, 15.2 * s, 27.0), P3(-15.6, 16.0 * s, 31.0)], 0.65, "Paint", 12)
    sweep("door_x" + d, [P3(9.0, 16.4 * s, 24.0), P3(-15.6, 15.8 * s, 31.6)], 0.5, "Paint", 10)
    sweep("rear_diag" + d, [P3(-15.7, 15.2 * s, 32.5), P3(-36, 9.8 * s, 19)], 0.65, "Paint", 12)
    sweep("rear_low" + d, [P3(-22, 12.4 * s, 9), P3(-50, 8.0 * s, 13.5)], 0.7, "Paint", 12)
    sweep("rear_post" + d, [P3(-36, 10.0 * s, 11.2), P3(-34, 10.6 * s, 31.2)], 0.65, "Paint", 12)
    sweep("nerf" + d, [P3(12, 16.4 * s, 9.5), P3(9, 20.6 * s, 9.2), P3(-14, 20.6 * s, 9.2), P3(-17, 16.4 * s, 9.5)], 0.75, "Black", 12)
    for x in (4, -9):
        sweep(f"nerf_stay{d}{x}", [P3(x, 16.4 * s, 9.6), P3(x, 20.6 * s, 9.2)], 0.55, "Black", 10)
    # Knotenbleche
    for x, y, z in ((13, 14.8, 27.2), (-15.4, 13.6, 41.4)):
        lathe(f"node{d}{x}", [(0, -1.1), (1.0, -0.6), (1.1, 0), (1.0, 0.6), (0, 1.1)], 16, "Paint", "Y", P3(x, y * s, z))
    # Schalensitz mit Kopfstuetze und Vierpunktgurt
    y = 7.2 * W * s
    rings = []
    for x, z, w, dep, wing in ((4.5, 14.6, 4.4, 1.0, 0.4), (0.5, 13.4, 5.2, 1.6, 1.4), (-6, 12.8, 5.4, 2.0, 1.8), (-9.2, 15.0, 5.4, 2.4, 1.8), (-11.4, 21.0, 5.6, 2.0, 2.2), (-13.0, 27.0, 5.2, 1.8, 1.8), (-14.0, 30.0, 3.4, 1.6, 0.8), (-14.6, 33.0, 3.0, 1.4, 0.8)):
        back = x < -9
        dx, dz = (wing, 0.2) if back else (0.1, wing)
        rings.append([(x + dx, y - w, z + dz), (x, y - w * 0.62, z), (x, y + w * 0.62, z), (x + dx, y + w, z + dz), (x + dx - (dep if back else 0), y + w * 1.02, z + dz - (0 if back else dep)), (x - (dep if back else 0), y + w * 0.6, z - (0 if back else dep)), (x - (dep if back else 0), y - w * 0.6, z - (0 if back else dep)), (x + dx - (dep if back else 0), y - w * 1.02, z + dz - (0 if back else dep))])
    grid("seat" + d, rings, ["Black"], bevel=0.35, segments=3, angle=20)
    for k in (-1.7, 1.7):
        sweep("belt" + d, [(-13.0, y + k, 28.6), (-11.0, y + k, 25), (-9.6, y + k * 0.9, 20.5), (-7.4, y + k * 0.5, 16.4)], 0.62, "Paint", 6, 0.35)
    lathe("buckle" + d, [(0.9, 0), (0.9, 0.5), (0, 0.6)], 16, "Chrome", "X", (-7.6, y, 16.6))
    # Lampen
    round_lamp("head" + d, P3(45.6, 9.4 * s, 20.6), 2.3, (1, 0.06 * s, 0), 2.4)
    sweep("head_stay" + d, [P3(43.6, 9.4 * s, 20.0), P3(42, 6.8 * s, 18.4)], 0.5, "Black", 8)
    for y in (3.7, 10.4):
        round_lamp(f"roof_lamp{d}{y}", P3(4.2, y * s, 42.6), 2.0, (1, 0, -0.03), 2.0, False, "Black")
        sweep(f"roof_stay{d}{y}", [P3(2.6, y * s, 42.2), P3(1.6, y * s, 41.0)], 0.4, "Black", 8)
    for name, y0 in (("Taillight", 5.6), ("Amberlight", 3.2)):
        lathe(f"tail_{name}{d}", [(1.05, 0.6), (1.05, -0.5), (0.8, -0.9), (0, -1.0)], 24, name, "X", P3(-52.0, y0 * s, 21.4))
    # Kruemmer, Topf
    for i in range(2):
        x = -30.5 - i * 5.0
        tube(f"header{d}{i}", [P3(x, 6.8 * s, 16.5), P3(x, 9.6 * s, 15.6), P3(x - 3, 9.8 * s, 11.2), P3(-45, 6.0 * s, 11.0)], 0.6, "Chrome", 2.2, 12)
    # Seitennetz-Oesen und Spiegel
    mirror("mirror" + d, P3(11.8, 15.0 * s, 28.4), P3(12.0, 18.6 * s, 30.0), s, (1.0, 2.8, 1.8), "Black")


both(side)
# Querrohre
for name, x, y, z in (("roof_f", 1.4, 13.2, 41.0), ("roof_r", -15.2, 13.2, 41.8), ("dash", 13.2, 14.6, 27.4), ("rear", -34, 10.4, 31.4), ("tail", -50, 7.8, 19.4), ("tail_lo", -50, 7.8, 13.6), ("harness", -15.8, 16.0, 29.0)):
    sweep("cross_" + name, [P3(x, -y, z), P3(x, y, z)], 0.8, "Paint", 14)
for s in (1, -1):
    sweep("roof_x", [P3(1.0, 12.6 * s, 41.0), P3(-15, -12.6 * s, 41.7)], 0.5, "Paint", 10)
    sweep("tail_post", [P3(-50, 7.8 * s, 19.6), P3(-50, 7.8 * s, 13.4)], 0.7, "Paint", 12)
grid("roof", [[P3(x, -12.4 + 24.8 * i / 12, z + 0.5 * (1 - (-1 + i / 6) ** 2) + 1.3) for i in range(13)] + [P3(x, 12.4 - 24.8 * i / 12, z + 0.5 * (1 - (1 - i / 6) ** 2) + 0.9) for i in range(13)]
              for x, z in ((0.6, 41.0), (-1, 41.15), (-8, 41.5), (-14.2, 41.8), (-16, 41.6))], ["Paint"])
# Bug: Rammbuegel, Unterfahrblech, Kuehlschlitze
tube("bull_a", [P3(42, 8.6, 11), P3(52.6, 7.2, 11.6), P3(52.6, -7.2, 11.6), P3(42, -8.6, 11)], 0.8, "Black", 2.6, 14)
tube("bull_b", [P3(52.4, 6.0, 11.8), P3(52.0, 5.4, 20.4), P3(52.0, -5.4, 20.4), P3(52.4, -6.0, 11.8)], 0.75, "Black", 2.4, 14)
for s in (1, -1):
    sweep("bull_stay", [P3(52.0, 5.0 * s, 19.6), P3(45.5, 6.2 * s, 18.6)], 0.6, "Black", 10)
grid("skid", [[P3(53.0, y, 11.4), P3(53.2, y, 10.8), P3(43, y * 1.2, 6.8), P3(42.6, y * 1.2, 7.6)] for y in (-5.6, 5.6)], ["Rim"], bevel=0.15)
skin.patch("nose_grille", "front", fillet(rect(-4.4, 4.4, 13.4, 16.8), 0.6, True, 4), "Black", 0.2, 4)
for i in range(4):
    skin.patch(f"nose_bar{i}", "front", fillet(rect(-4.0, 4.0, 13.9 + i * 0.75, 14.1 + i * 0.75), 0.08, True, 2), "Rim", 0.4, 2)
for i in range(4):  # Entlueftungsschlitze auf der Haube
    skin.patch(f"louver{i}", "top", fillet(rect(24 + i * 2.2, 25.2 + i * 2.2, -4.6, 4.6), 0.4, True, 3), "Black", 0.12, 3)
# Luftgekuehlter Boxermotor am Heck
box("block", (-43, -26), (-4.6 * W, 4.6 * W), (9.5, 17.5), "Rim", 0.8, segments=3)
lathe("gearbox", [(0, -50), (2.2, -49.5), (3.0, -46), (4.0, -42)], 28, "Rim", "X", (0, 0, 12.6))
for s in (1, -1):
    for i in range(2):
        x = -30.5 - i * 5.0
        for j in range(6):  # Kuehlrippen
            box("fin", (x - 2.0, x + 2.0), sorted(((4.4 + j * 0.5) * W * s, (4.65 + j * 0.5) * W * s)), (13.4, 18.4), "Rim", 0.06, segments=1)
        box("valve_cover", (x - 2.1, x + 2.1), sorted((7.4 * W * s, 8.3 * W * s)), (13.8, 18.0), "Chrome", 0.4, segments=3)
lathe("fan_shroud", [(4.4, -30), (5.0, -31), (5.0, -34), (4.2, -35), (3.6, -34.2), (0, -34)], 40, "Black", "X", (0, 0, 22.6))
for i in range(9):
    a = 2 * math.pi * i / 9
    sweep("blade", [(-35.0, 1.0 * math.cos(a), 22.6 + 1.0 * math.sin(a)), (-35.0, 3.8 * math.cos(a + 0.35), 22.6 + 3.8 * math.sin(a + 0.35))], 0.4, "Chrome", 6)
for s in (1, -1):  # Vergaser mit Luftfiltern
    sweep("intake", [P3(-33, 2.0 * s, 17), P3(-33, 5.2 * s, 21.4)], 0.8, "Rim", 12)
    lathe("filter", [(1.4, 21.0), (2.2, 21.4), (2.2, 24.6), (1.9, 25.2), (0, 25.4)], 28, "Chrome", "Z", P3(-33, 5.6 * s, 0))
sweep("muffler", [P3(-46.5, -6.4, 10.8), P3(-46.5, 6.4, 10.8)], 1.7, "Chrome", 20)
tube("tailpipe", [P3(-46.5, 3.6, 11.2), P3(-49.0, 3.6, 12.6), P3(-53.4, 3.6, 13.4)], 0.8, "Chrome", 1.5, 16)
box("fuel_cell", (-24.4, -19.4), (-9.5 * W, 9.5 * W), (24.6, 30.6), "Black", 0.7, segments=3)
lathe("fuel_cap", [(1.2, 0), (1.2, 0.6), (0, 0.8)], 20, "Chrome", "Z", P3(-22, 5, 30.5))
# Cockpit: Armaturen, Lenkrad, Schalthebel
box("dashboard", (9.2, 12.6), (-14.4 * W, 14.4 * W), (21.6, 26.2), "Black", 0.6, segments=3)
for y, r in ((3.6, 0.9), (6.2, 1.3), (8.8, 1.3)):
    lathe(f"gauge{y}", [(r, 0.3), (r, -0.3), (r * 0.85, -0.35), (r * 0.8, -0.1), (0, -0.1)], 24, "Chrome", "X", P3(9.0, y, 24.6))
c, tilt = P3(5.6, 7.2, 23.8), Vector((1, 0, -0.4)).normalized()
u, w = Vector((0, 1, 0)), tilt.cross(Vector((0, 1, 0)))
sweep("steering", [c + (u * math.cos(a) + w * math.sin(a)) * 3.4 for a in [2 * math.pi * i / 40 for i in range(41)]], 0.36, "Black", 10)
sweep("column", [c, c + tilt * 5], 0.5, "Black", 10)
for i in range(3):
    a = 2 * math.pi * i / 3 + math.pi / 2
    sweep("spoke", [c, c + (u * math.cos(a) + w * math.sin(a)) * 3.3], 0.28, "Chrome", 8)
sweep("shifter", [(0, 0, 11), (-1.0, 0, 18.6)], 0.28, "Chrome", 8)
lathe("knob", [(0, 18.2), (0.8, 18.8), (0.8, 19.6), (0, 20.2)], 16, "Black", "Z", (-1.0, 0, 0))
sweep("whip", dense([P3(-34, 10.4, 31.5), P3(-36.5, 10.8, 40), P3(-41, 11.0, 48), P3(-46, 11.0, 53.6)], 6), 0.18, "Black", 6)
grid("flag", [[P3(-41.4, 11.0, 48.6) + Vector((0, e, 0)), P3(-46, 11.0, 53.6) + Vector((0, e, 0)), P3(-48.6, 11.0, 49.4) + Vector((0, e, 0))] for e in (-0.12, 0.12)], ["Paint"])

finish("skorpion", "beadlock")
