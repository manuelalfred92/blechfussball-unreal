#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""verify_car_v3.py - prueft bf_car_v3.obj (Huellbox, Raeder, Budget, Gruppen)."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OBJ = os.path.join(HERE, "out", "bf_car_v3.obj")
FLOOR_Z = -17.01

fails = 0


def ok(msg):
    print(f"OK   {msg}")


def fail(msg):
    global fails
    fails += 1
    print(f"FAIL {msg}")


def parse_obj(path):
    verts = []
    groups = {}
    order = []
    cur = None
    with open(path, encoding="utf-8") as f:
        for line in f:
            t = line.split()
            if not t:
                continue
            if t[0] == "g":
                cur = t[1]
                groups[cur] = []
                order.append(cur)
            elif t[0] == "v":
                verts.append(tuple(float(x) for x in t[1:4]))
            elif t[0] == "f":
                idx = tuple(int(x.split("/")[0]) - 1 for x in t[1:])
                groups[cur].append(idx)
    return verts, groups, order


def gverts(verts, faces):
    used = sorted({i for f in faces for i in f})
    return [verts[i] for i in used]


def tri_count(faces):
    return sum(len(f) - 2 for f in faces)


def bbox(pts):
    xs = [p[0] for p in pts]
    ys = [p[1] for p in pts]
    zs = [p[2] for p in pts]
    return (min(xs), max(xs), min(ys), max(ys), min(zs), max(zs))


def check(cond, msg_ok, msg_fail):
    if cond:
        ok(msg_ok)
    else:
        fail(msg_fail)


def main():
    if not os.path.exists(OBJ):
        fail(f"missing {OBJ} - run gen_car_v3.py first")
        return 1
    ok(f"{OBJ} exists")
    verts, groups, order = parse_obj(OBJ)
    for name in ("body", "glass", "details", "wheel_FL", "wheel_FR", "wheel_RL", "wheel_RR"):
        check(name in groups, f"group '{name}' present", f"group '{name}' missing")

    # Karosserie (body+glass): X -80..+80 (Feedback 7: Mitte 0), Y +/-42, Dach lokal Z 55 (72.01 ueber Boden)
    if "body" in groups and "glass" in groups:
        x0, x1, y0, y1, z0, z1 = bbox(gverts(verts, groups["body"] + groups["glass"]))
        print(f"body+glass AABB: X {x0:.3f}..{x1:.3f}  Y {y0:.3f}..{y1:.3f}  Z {z0:.3f}..{z1:.3f}")
        check(abs(x0 + 80.0) < 0.5 and abs(x1 - 80.0) < 0.5, "X -80..+80 (Mitte 0)", "X extent off -80..+80")
        check(abs(y0 + 42.0) < 0.5 and abs(y1 - 42.0) < 0.5, "Y +/-42", "Y extent off +/-42")
        check(z1 >= 54.5 and z1 <= 55.5, f"roof Z {z1:.3f} = 72.01 cm over floor", "roof Z off 55.0")
        check(z1 - FLOOR_Z >= 71.5, f"height over floor {z1 - FLOOR_Z:.2f} cm", "height over floor < 71.5 cm")
        check(z0 >= -2.0, f"body bottom Z {z0:.3f} above floor", "body dips below -2")
        check(x1 - x0 >= 158.0, f"length {x1 - x0:.2f} cm", "length < 158 cm")
        check(y1 - y0 >= 82.0, f"width {y1 - y0:.2f} cm", "width < 82 cm")

    # Details duerfen leicht aus der Huellbox stehen (Scheinwerfer, Radkaesten)
    if "details" in groups:
        x0, x1, y0, y1, z0, z1 = bbox(gverts(verts, groups["details"]))
        print(f"details AABB: X {x0:.3f}..{x1:.3f}  Y {y0:.3f}..{y1:.3f}  Z {z0:.3f}..{z1:.3f}")
        check(x0 >= -82.0 and x1 <= 81.5, "details X within -82..+81.5", "details X out of range")
        check(abs(y0) <= 43.0 and abs(y1) <= 43.0, "details Y within +/-43", "details Y out of range")

    # Raeder: vorn X +40, hinten X -50 (Feedback 7), Radius 16, Breite 14, Y +/-36
    spec = {
        "wheel_FL": (40.0, 36.0, 16.0),
        "wheel_FR": (40.0, -36.0, 16.0),
        "wheel_RL": (-50.0, 36.0, 16.0),
        "wheel_RR": (-50.0, -36.0, 16.0),
    }
    for name, (cx, cy, r) in spec.items():
        if name not in groups:
            continue
        w0, w1, wy0, wy1, wz0, wz1 = bbox(gverts(verts, groups[name]))
        czw = r + FLOOR_Z
        check(abs(w1 - (cx + r)) < 0.05 and abs(w0 - (cx - r)) < 0.05,
              f"{name} x-extent {cx - r}..{cx + r}", f"{name} x-extent wrong")
        # Felge ragt 0.4 cm je Seite ueber den Reifen (Breite 14.8 gesamt)
        check(abs(wy0 - (cy - 7.4)) < 0.05 and abs(wy1 - (cy + 7.4)) < 0.05,
              f"{name} y-extent {cy - 7.4}..{cy + 7.4} (tire 14, hub +0.4)", f"{name} y-extent wrong")
        check(abs(wz0 - (czw - r)) < 0.05 and abs(wz1 - (czw + r)) < 0.05,
              f"{name} z-extent {czw - r}..{czw + r}", f"{name} z-extent wrong")
        check(abs(wz0 - FLOOR_Z) < 0.05, f"{name} touches floor Z {FLOOR_Z}", f"{name} does not touch floor")

    idx_ok = all(0 <= i < len(verts) for faces in groups.values() for f in faces for i in f)
    check(idx_ok, "face indices valid", "face index out of range")

    tb = tri_count(groups.get("body", []))
    tg = tri_count(groups.get("glass", []))
    td = tri_count(groups.get("details", []))
    tw = sum(tri_count(groups.get(n, [])) for n in spec)
    print(f"body triangles:    {tb}")
    print(f"glass triangles:   {tg}")
    print(f"details triangles: {td}")
    print(f"wheels combined:   {tw}")
    check(800 <= tb <= 3500, "body within 800-3500 tris", "body outside triangle budget")
    check(20 <= tg <= 500, "glass within 20-500 tris", "glass outside triangle budget")
    check(100 <= td <= 1500, "details within 100-1500 tris", "details outside triangle budget")
    check(tw < 1200, "wheels combined < 1200 tris", "wheels exceed 1200 tris")

    if fails:
        print(f"\n{fails} CHECK(S) FAILED")
        return 1
    print("\nALL CHECKS PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
