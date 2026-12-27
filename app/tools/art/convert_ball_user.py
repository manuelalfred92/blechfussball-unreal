#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""convert_ball_user.py - Nutzer-Ball "Simple soccer football" (Smirnoff
Alexander) aus dem ZIP in das Spielformat wandeln.

Quelle: tools/art/out/ball_user/ (ball.obj, ball.mtl, black.jpg, white.jpg;
vom Nutzer bereitgestellt als "Simple soccer football by Smirnoff Alexander -
57u6P7Sr7K0.zip"). Keine Rocket-League-Datei.

Wandlung:
- Mittlere Kugel um (0,0,0), einheitlich auf Radius 100 cm skaliert
  (Laufzeitskala im BallActor: 0.5 relativ zur BallMesh-Skalierung
  BallRadius/50 * BallVisualScale -> sichtbarer Radius BallRadius * Scale).
- Gruppen 'white' und 'black' (usemtl), je Gruppe v/vt/vn in gleicher
  Reihenfolge (dedupliziert nach (v,vt,vn)), Flächen als Dreiecks-Fan.
- Texturen nach tools/art/out/bf_ball_white.jpg / bf_ball_black.jpg.

Ergebnis: tools/art/out/bf_ball_user.obj (+ mtl), Texturen.
"""
import collections
import math
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = os.path.join(HERE, "out")
SRC_DIR = os.path.join(OUT_DIR, "ball_user")


def main():
    src = sys.argv[1] if len(sys.argv) > 1 else SRC_DIR
    obj_path = os.path.join(src, "ball.obj")
    if not os.path.isfile(obj_path):
        print(f"FEHLER: {obj_path} fehlt")
        return 1
    verts, vts, vns = [], [], []
    faces = collections.defaultdict(list)  # material -> list of [(vi,vti,vni), ...]
    mat = "white"
    for ln in open(obj_path, encoding="utf-8", errors="replace"):
        if ln.startswith("usemtl "):
            mat = ln.split()[1].strip()
        elif ln.startswith("v "):
            verts.append(tuple(map(float, ln.split()[1:4])))
        elif ln.startswith("vt "):
            vts.append(tuple(map(float, ln.split()[1:3])))
        elif ln.startswith("vn "):
            vns.append(tuple(map(float, ln.split()[1:4])))
        elif ln.startswith("f "):
            corner = []
            for tok in ln.split()[1:]:
                parts = tok.split("/")
                vi = int(parts[0]) - 1
                ti = int(parts[1]) - 1 if len(parts) > 1 and parts[1] else -1
                ni = int(parts[2]) - 1 if len(parts) > 2 and parts[2] else -1
                corner.append((vi, ti, ni))
            if len(corner) >= 3:
                faces[mat].append(corner)

    cx = sum(v[0] for v in verts) / len(verts)
    cy = sum(v[1] for v in verts) / len(verts)
    cz = sum(v[2] for v in verts) / len(verts)
    # BBox-Mitte als Zentrum (Modell ist symmetrisch um 0, aber robust):
    xs = [v[0] for v in verts]; ys = [v[1] for v in verts]; zs = [v[2] for v in verts]
    cx = (min(xs) + max(xs)) * 0.5; cy = (min(ys) + max(ys)) * 0.5; cz = (min(zs) + max(zs)) * 0.5
    max_r = max(math.sqrt((v[0] - cx) ** 2 + (v[1] - cy) ** 2 + (v[2] - cz) ** 2) for v in verts)
    s = 100.0 / max_r
    print(f"Quelle: {len(verts)} Verts, {sum(len(f) for f in faces.values())} Faces, "
          f"Mitte ({cx:.4f},{cy:.4f},{cz:.4f}), maxR {max_r:.4f} -> Faktor {s:.3f} (Zielradius 100 cm)")

    out_obj = os.path.join(OUT_DIR, "bf_ball_user.obj")
    with open(out_obj, "w", encoding="utf-8", newline="\n") as f:
        f.write("mtllib bf_ball_user.mtl\n")
        total_tris = 0
        global_offset = 0  # P12k-Fix: OBJ-Indizes sind datei-global, nicht gruppen-lokal
        for gname in ("white", "black"):
            corners = faces.get(gname, [])
            order = []
            remap = {}
            tris = []
            for face in corners:
                locals_ = []
                for key in face:
                    li = remap.get(key)
                    if li is None:
                        li = len(order)
                        remap[key] = li
                        order.append(key)
                    locals_.append(li)
                for i in range(1, len(locals_) - 1):
                    tris.append((locals_[0], locals_[i], locals_[i + 1]))
            f.write(f"g {gname}\nusemtl {gname}\n")
            for (vi, ti, ni) in order:
                v = verts[vi]
                f.write(f"v {(v[0]-cx)*s:.4f} {(v[1]-cy)*s:.4f} {(v[2]-cz)*s:.4f}\n")
            for (vi, ti, ni) in order:
                t = vts[ti] if ti >= 0 else (0.5, 0.5)
                f.write(f"vt {t[0]:.6f} {t[1]:.6f}\n")
            for (vi, ti, ni) in order:
                n = vns[ni] if ni >= 0 else (verts[vi][0]-cx, verts[vi][1]-cy, verts[vi][2]-cz)
                l = math.sqrt(n[0] ** 2 + n[1] ** 2 + n[2] ** 2) or 1.0
                f.write(f"vn {n[0]/l:.6f} {n[1]/l:.6f} {n[2]/l:.6f}\n")
            # P12k: Winding vereinheitlichen (RH-Normale nach aussen) und fuer
            # Unreal/ProceduralMesh umdrehen (sonst Backface-Culling: weisse
            # Flaechen unsichtbar, nur dunkle Innenseiten sichtbar).
            pos = [((verts[vi][0]-cx)*s, (verts[vi][1]-cy)*s, (verts[vi][2]-cz)*s) for (vi, ti, ni) in order]
            for a, b, c in tris:
                A, B, C = pos[a], pos[b], pos[c]
                ux, uy, uz = B[0]-A[0], B[1]-A[1], B[2]-A[2]
                vx, vy, vz = C[0]-A[0], C[1]-A[1], C[2]-A[2]
                nx, ny, nz = uy*vz-uz*vy, uz*vx-ux*vz, ux*vy-uy*vx
                cenx, ceny, cenz = (A[0]+B[0]+C[0])/3, (A[1]+B[1]+C[1])/3, (A[2]+B[2]+C[2])/3
                if nx*cenx + ny*ceny + nz*cenz < 0:
                    b, c = c, b
                ia, ib, ic = a + 1 + global_offset, b + 1 + global_offset, c + 1 + global_offset
                f.write(f"f {ia}/{ia}/{ia} {ic}/{ic}/{ic} {ib}/{ib}/{ib}\n")
            print(f"  {gname}: {len(order)} Verts, {len(tris)} Dreiecke")
            total_tris += len(tris)
            global_offset += len(order)
    with open(os.path.join(OUT_DIR, "bf_ball_user.mtl"), "w", encoding="utf-8", newline="\n") as f:
        f.write("newmtl white\nKd 0.8 0.8 0.8\nmap_Kd bf_ball_white.jpg\n\n")
        f.write("newmtl black\nKd 0.1 0.1 0.1\nmap_Kd bf_ball_black.jpg\n\n")
    for srcname, dstname in (("white.jpg", "bf_ball_white.jpg"), ("black.jpg", "bf_ball_black.jpg")):
        shutil.copyfile(os.path.join(src, srcname), os.path.join(OUT_DIR, dstname))
    print(f"OK: {out_obj} ({total_tris} Dreiecke gesamt)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
