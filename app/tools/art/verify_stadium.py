#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""verify_stadium.py - prueft die Stadion-Bauteile (Blechfussball)."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = os.path.join(HERE, "out")
TOL = 1.0

# Datei, Gruppe, X-Bereich, Y-Bereich, Z-Bereich, Dreiecksbudget
SPECS = [
    ("bf_grandstand", "stands", (-1000.0, 1000.0), (0.0, 900.0), (0.0, 960.0), 2000),
    ("bf_floodlight", "floodlight", (-200.0, 200.0), (-200.0, 200.0), (0.0, 2427.0), 2500),
    ("bf_board", "board", (-300.0, 300.0), (-8.0, 8.0), (0.0, 90.0), 100),
]


def parse_obj(path):
    verts, faces, groups = [], [], []
    with open(path, "r", encoding="utf-8") as f:
        for line in f:
            parts = line.split()
            if not parts:
                continue
            if parts[0] == "v" and len(parts) >= 4:
                verts.append(tuple(float(x) for x in parts[1:4]))
            elif parts[0] == "f":
                faces.append([int(tok.split("/")[0]) for tok in parts[1:]])
            elif parts[0] == "g" and len(parts) >= 2:
                groups.append(parts[1])
    return verts, faces, groups


def aabb(verts):
    xs = [v[0] for v in verts]
    ys = [v[1] for v in verts]
    zs = [v[2] for v in verts]
    return (min(xs), max(xs)), (min(ys), max(ys)), (min(zs), max(zs))


def main():
    all_ok = True
    for fname, group, xr, yr, zr, budget in SPECS:
        obj = os.path.join(OUT_DIR, fname + ".obj")
        mtl = os.path.join(OUT_DIR, fname + ".mtl")
        ok = os.path.isfile(obj) and os.path.isfile(mtl)
        print(("[OK  ] " if ok else "[FAIL] ") + f"{fname}: obj/mtl vorhanden")
        all_ok &= ok
        if not ok:
            continue
        verts, faces, groups = parse_obj(obj)
        ok = group in groups
        print(("[OK  ] " if ok else "[FAIL] ") + f"{fname}: Gruppe {group} ({groups})")
        all_ok &= ok
        ax, ay, az = aabb(verts)
        for label, got, want in (("X", ax, xr), ("Y", ay, yr), ("Z", az, zr)):
            ok = abs(got[0] - want[0]) <= TOL and abs(got[1] - want[1]) <= TOL
            print(("[OK  ] " if ok else "[FAIL] ") + f"{fname} {label}: [{got[0]:.1f}, {got[1]:.1f}] soll [{want[0]:.1f}, {want[1]:.1f}]")
            all_ok &= ok
        n = len(verts)
        ok = all(len(idx) >= 3 and all(1 <= i <= n for i in idx) for idx in faces)
        print(("[OK  ] " if ok else "[FAIL] ") + f"{fname}: Indizes ({len(faces)} Flaechen, {n} Punkte)")
        all_ok &= ok
        tris = sum(len(idx) - 2 for idx in faces)
        ok = tris < budget
        print(("[OK  ] " if ok else "[FAIL] ") + f"{fname}: {tris} Dreiecke (Budget < {budget})")
        all_ok &= ok
    print("ALL CHECKS PASS" if all_ok else "FAILURES PRESENT")
    return 0 if all_ok else 1


if __name__ == "__main__":
    sys.exit(main())
