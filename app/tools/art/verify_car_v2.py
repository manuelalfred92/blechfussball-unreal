#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""verify_car_v2.py - prueft bf_car_v2.obj (Huellbox, Radpositionen, Budget)."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OBJ = os.path.join(HERE, "out", "bf_car_v2.obj")

HB_X0, HB_X1 = -46.378, 74.130
HB_Y = 43.350
HB_Z0, HB_Z1 = 1.425, 40.085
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
        fail(f"missing {OBJ} - run gen_car_v2.py first")
        return 1
    ok(f"{OBJ} exists")
    verts, groups, order = parse_obj(OBJ)
    for name in ("body", "glass", "wheel_FL", "wheel_FR", "wheel_RL", "wheel_RR"):
        check(name in groups, f"group '{name}' present", f"group '{name}' missing")

    vg = gverts(verts, groups["body"] + groups["glass"])
    hull = [v for v in vg if v[2] > -16.0]
    x0, x1, y0, y1, z0, z1 = bbox(hull)
    print(f"body+glass AABB: X {x0:.3f}..{x1:.3f}  Y {y0:.3f}..{y1:.3f}  Z {z0:.3f}..{z1:.3f}")
    tol = 0.5
    check(HB_X0 - tol <= x0 <= HB_X0 + tol, f"tail wall at X {HB_X0}", "tail does not reach X wall")
    check(HB_X1 - tol <= x1 <= HB_X1 + tol, f"nose wall at X {HB_X1}", "nose does not reach X wall")
    check(HB_Y - tol <= min(abs(y0), abs(y1)) and max(abs(y0), abs(y1)) <= HB_Y + tol,
          f"Y walls at +/-{HB_Y}", "flanks do not reach Y walls")
    check(HB_Z0 - tol <= z0 <= HB_Z0 + 2.0 and HB_Z1 - 0.001 <= z1 <= HB_Z1 + tol,
          f"Z floor/ceiling {HB_Z0}..{HB_Z1}", "Z extent off the hitbox")
    check(x1 - x0 >= 108.0, f"X fill {x1 - x0:.2f} cm", "X fill < 90%")
    check(abs(y0) + abs(y1) >= 78.0, f"Y fill {abs(y0) + abs(y1):.2f} cm", "Y fill < 90%")
    check(z1 - z0 >= 35.0, f"Z fill {z1 - z0:.2f} cm", "Z fill < 90%")

    spec = {
        "wheel_FL": (51.25, 25.9, 12.5),
        "wheel_FR": (51.25, -25.9, 12.5),
        "wheel_RL": (-33.75, 29.5, 15.0),
        "wheel_RR": (-33.75, -29.5, 15.0),
    }
    for name, (cx, cy, r) in spec.items():
        if name not in groups:
            continue
        w0, w1, wy0, wy1, wz0, wz1 = bbox(gverts(verts, groups[name]))
        czw = r + FLOOR_Z
        check(abs(w1 - (cx + r)) < 0.05 and abs(w0 - (cx - r)) < 0.05,
              f"{name} x-extent {cx - r}..{cx + r}", f"{name} x-extent wrong")
        check(abs(wy0 - (cy - 7.0)) < 0.05 and abs(wy1 - (cy + 7.0)) < 0.05,
              f"{name} y-extent {cy - 7}..{cy + 7}", f"{name} y-extent wrong")
        check(abs(wz0 - (czw - r)) < 0.05 and abs(wz1 - (czw + r)) < 0.05,
              f"{name} z-extent {czw - r}..{czw + r}", f"{name} z-extent wrong")

    for name, (cx, cy, r) in spec.items():
        czw = r + FLOOR_Z
        hidden = x0 <= cx <= x1 and y0 <= cy <= y1 and z0 <= czw <= z1
        check(not hidden, f"{name} center visible next to body", f"{name} center hidden by body")

    idx_ok = all(0 <= i < len(verts) for faces in groups.values() for f in faces for i in f)
    check(idx_ok, "face indices valid", "face index out of range")

    tb = tri_count(groups["body"]) + tri_count(groups["glass"])
    tw = sum(tri_count(groups[n]) for n in spec)
    print(f"body+glass triangles: {tb}")
    print(f"wheels combined:      {tw}")
    check(1500 <= tb <= 3500, "body+glass within 1500-3500 tris", "body+glass outside triangle budget")
    check(tw < 800, "wheels combined < 800 tris", "wheels exceed 800 tris")

    if fails:
        print(f"\n{fails} CHECK(S) FAILED")
        return 1
    print("\nALL CHECKS PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
