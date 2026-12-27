"""Prueft die von gen_assets.py erzeugten OBJ-Dateien (Blechfussball, Vorbereitung G4).

OBJ-Indizes sind global ueber die ganze Datei; Gruppen werden ueber ihre Flaechen bestimmt.
"""
import math
import os
import sys

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out")


def parse_obj(path):
    """Liefert (verts_global, {group: [faces]}), faces = Tuples globaler 0-basierter Indizes."""
    verts = []
    groups = {}
    order = []
    name = None
    with open(path) as fh:
        for line in fh:
            t = line.split()
            if not t:
                continue
            if t[0] == "g":
                name = t[1]
                if name not in groups:
                    groups[name] = []
                    order.append(name)
            elif t[0] == "v":
                verts.append(tuple(float(x) for x in t[1:4]))
            elif t[0] == "f":
                if name is None:
                    name = "_default"
                    groups.setdefault(name, [])
                groups[name].append(tuple(int(i.split("/")[0]) - 1 for i in t[1:]))
    return verts, groups


def group_verts(verts, faces):
    used = sorted({i for f in faces for i in f})
    return [verts[i] for i in used]


def aabb(vs):
    xs = [v[0] for v in vs]
    ys = [v[1] for v in vs]
    zs = [v[2] for v in vs]
    return min(xs), max(xs), min(ys), max(ys), min(zs), max(zs)


def tris(faces):
    return sum(len(f) - 2 for f in faces)


ok = True


def check(nm, cond, detail=""):
    global ok
    print(("[OK  ] " if cond else "[FAIL] ") + nm + (f" - {detail}" if detail else ""))
    if not cond:
        ok = False


def main():
    car_path = os.path.join(OUT, "bf_car.obj")
    ball_path = os.path.join(OUT, "bf_ball.obj")
    check("files exist", os.path.isfile(car_path) and os.path.isfile(ball_path))
    if not (os.path.isfile(car_path) and os.path.isfile(ball_path)):
        return 1
    car_v, car = parse_obj(car_path)
    ball_v, ball = parse_obj(ball_path)

    for g in ("body", "wheel_FL", "wheel_FR", "wheel_RL", "wheel_RR"):
        check(f"car group '{g}'", g in car and len(car[g]) > 0)
    check("ball group 'ball'", "ball" in ball and len(ball["ball"]) > 0)

    valid = True
    for verts, groups in ((car_v, car), (ball_v, ball)):
        for faces in groups.values():
            for f in faces:
                if any(i < 0 or i >= len(verts) for i in f):
                    valid = False
    check("all face indices valid", valid)

    # Huellbox des Octane (RocketSim): X -46.3775..+74.1295, Y +/-43.3495, Z 1.4255..40.0845
    if "body" in car:
        xmn, xmx, ymn, ymx, zmn, zmx = aabb(group_verts(car_v, car["body"]))
        check("body X min -46.45..-46.30", -46.45 <= xmn <= -46.30, f"got {xmn:.3f}")
        check("body X max +74.05..+74.20", 74.05 <= xmx <= 74.20, f"got {xmx:.3f}")
        check("body Y min -43.40..-43.30", -43.40 <= ymn <= -43.30, f"got {ymn:.3f}")
        check("body Y max +43.30..+43.40", 43.30 <= ymx <= 43.40, f"got {ymx:.3f}")
        check("body Z min +1.38..+1.47", 1.38 <= zmn <= 1.47, f"got {zmn:.3f}")
        check("body Z max +40.05..+40.15", 40.05 <= zmx <= 40.15, f"got {zmx:.3f}")

    # Radpositionen (lokal): vorn x=+51.25 r=12.5, hinten x=-33.75 r=15.0; y=+/-25.9 bzw. +/-29.5
    wheels = {
        "wheel_FL": (51.25, 25.9, 12.5),
        "wheel_FR": (51.25, -25.9, 12.5),
        "wheel_RL": (-33.75, 29.5, 15.0),
        "wheel_RR": (-33.75, -29.5, 15.0),
    }
    for g, (ex, ey, er) in wheels.items():
        if g not in car:
            continue
        xmn, xmx, ymn, ymx, zmn, zmx = aabb(group_verts(car_v, car[g]))
        cz = er - 17.01
        check(f"{g} center X", abs((xmn + xmx) / 2.0 - ex) <= 0.05, f"{(xmn + xmx) / 2:.3f} vs {ex}")
        check(f"{g} center Y", abs((ymn + ymx) / 2.0 - ey) <= 0.05, f"{(ymn + ymx) / 2:.3f} vs {ey}")
        check(f"{g} center Z", abs((zmn + zmx) / 2.0 - cz) <= 0.05, f"{(zmn + zmx) / 2:.3f} vs {cz:.3f}")
        ry = (ymx - ymn) / 2.0
        rz = (zmx - zmn) / 2.0
        check(f"{g} radius", abs(ry - er) <= 0.05 and abs(rz - er) <= 0.05, f"r_y={ry:.3f} r_z={rz:.3f} vs {er:.2f}")

    if "ball" in ball:
        rs = [math.sqrt(v[0] ** 2 + v[1] ** 2 + v[2] ** 2) for v in group_verts(ball_v, ball["ball"])]
        check("ball radius 91.25", all(abs(r - 91.25) <= 0.05 for r in rs), f"min {min(rs):.3f} max {max(rs):.3f}")

    car_tris = sum(tris(f) for f in car.values())
    ball_tris = sum(tris(f) for f in ball.values())
    check("car triangles < 4000", car_tris < 4000, f"tris={car_tris}")
    check("ball triangles < 1500", ball_tris < 1500, f"tris={ball_tris}")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
