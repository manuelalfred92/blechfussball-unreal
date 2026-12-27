#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""convert_car_stylized.py - Sichtmodell "Stylized Car" (Split Studios, Sketchfab
Free Standard) aus dem GLB in das Spielformat wandeln.

Quelle: C:\Users\manue\Downloads\stylized_car.glb (GLB 2.0, 17,8 MB,
Mesh + Texturen; KHR_materials_unlit/emissive). Lizenz: Sketchfab Free Standard
(Namensnennung, kommerziell/nicht kommerziell erlaubt - siehe CREDITS.md).

Wandlung in Spiel-Koordinaten (cm; X vorn, Y rechts, Z hoch), Baked-Massstab
fuer CarVisualScale = 1,0 (rl_nah nutzt x0,7; custom x1,1):
  Ziel-BBox bei x1,0: Laenge 180, Breite 118, Hoehe 81,4 cm; Unterkante -40,7,
  Mitte (0,0,0). Bei x0,7: 126 x 82,6 x 57,0 -> passt zur Octane-Hitbox
  (120,507 x 86,699 x 38,659, Oberkante 57,1 ueber Boden).
  glTF-Achsen des Modells: +X vorn, +Y links, +Z hoch (Node wheels_left +Y).
  Spiel: X = +(gx - cx)*sx; Y = -gy*sy; Z = (gz - zmin)*sz - 40,7.
  Raeder: aus wheels_left/wheels_right per X-Cluster in vorn/hinten geteilt,
  rund mit einheitlichem Massstab sx um ihren Mittelpunkt skaliert; Mittelpunkt
  aus der transformierten Position (X/Y) und Unterkante -40,7 + Radius (Z).
  Winding wird wegen der Spiegelung in Y umgedreht (a,c,b).

Ergebnis: tools/art/out/bf_car_user.obj + bf_car_user.mtl,
Texturen bf_car_stylized_{body,wheels_left,wheels_right}.png.
"""
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = os.path.join(HERE, "out")
GLB_DEFAULT = r"C:\Users\manue\Downloads\stylized_car.glb"
TARGET_LEN = 190.0
BOTTOM_Z = -40.7

COMP_FMT = {5120: "b", 5121: "B", 5122: "h", 5123: "H", 5125: "I", 5126: "f"}
TYPE_N = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}


def load_glb(path):
    data = open(path, "rb").read()
    if data[:4] != b"glTF":
        raise ValueError("kein GLB")
    clen, ctype = struct.unpack_from("<II", data, 12)
    gltf = json.loads(data[20:20 + clen].decode("utf-8"))
    off = 20 + clen
    blen, btype = struct.unpack_from("<II", data, off)
    return gltf, data[off + 8:off + 8 + blen]


def read_acc(gltf, bin_data, idx):
    acc = gltf["accessors"][idx]
    bv = gltf["bufferViews"][acc["bufferView"]]
    start = bv.get("byteOffset", 0) + acc.get("byteOffset", 0)
    n = TYPE_N[acc["type"]]
    fmt = COMP_FMT[acc["componentType"]]
    vals = struct.unpack_from("<%d%s" % (acc["count"] * n, fmt), bin_data, start)
    if n == 1:
        return list(vals)
    return [tuple(vals[i:i + n]) for i in range(0, len(vals), n)]


def extract_image(gltf, bin_data, image_index, out_path):
    img = gltf["images"][image_index]
    bv = gltf["bufferViews"][img["bufferView"]]
    raw = bin_data[bv.get("byteOffset", 0):bv.get("byteOffset", 0) + bv["byteLength"]]
    if raw[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError(f"Bild {image_index} ist kein PNG")
    open(out_path, "wb").write(raw)
    print(f"Textur: {os.path.basename(out_path)} ({len(raw)} Bytes)")


def main():
    src = sys.argv[1] if len(sys.argv) > 1 else GLB_DEFAULT
    if not os.path.exists(src):
        print(f"FEHLER: GLB fehlt: {src}")
        return 1
    gltf, bin_data = load_glb(src)
    meshes_by_node = {}
    for node in gltf["nodes"]:
        name = node.get("name", "")
        if "mesh" in node:
            meshes_by_node[name] = node["mesh"]
    def find_mesh(sub):
        for name, mi in meshes_by_node.items():
            if sub in name:
                return mi, name
        raise ValueError(f"Mesh {sub} nicht gefunden")
    body_mi, body_name = find_mesh("_body_")
    wl_mi, wl_name = find_mesh("wheels_left")
    wr_mi, wr_name = find_mesh("wheels_right")
    print("Meshes:", body_name, wl_name, wr_name)

    def prim(mi):
        m = gltf["meshes"][mi]
        if len(m["primitives"]) != 1:
            raise ValueError("erwartet 1 Primitive")
        p = m["primitives"][0]
        return (read_acc(gltf, bin_data, p["attributes"]["POSITION"]),
                read_acc(gltf, bin_data, p["attributes"]["NORMAL"]),
                read_acc(gltf, bin_data, p["attributes"]["TEXCOORD_0"]),
                read_acc(gltf, bin_data, p["indices"]))

    bp, bn, bu, bi = prim(body_mi)
    wlp, wln, wlu, wli = prim(wl_mi)
    wrp, wrn, wru, wri = prim(wr_mi)
    # Gesamt-BBox aus Body + Raedern (ohne Bodenebene)
    allp = bp + wlp + wrp
    xmin = min(p[0] for p in allp); xmax = max(p[0] for p in allp)
    ymin = min(p[1] for p in allp); ymax = max(p[1] for p in allp)
    zmin = min(p[2] for p in allp); zmax = max(p[2] for p in allp)
    cx = (xmin + xmax) * 0.5; cy = (ymin + ymax) * 0.5
    # P12e: EINHEITLICHER Massstab (nicht mehr gestaucht/gestreckt) ->
    # Originalproportionen des Modells bleiben erhalten.
    sx = sy = sz = TARGET_LEN / (xmax - xmin)
    print(f"Quelle BBox X {xmin:.4f}..{xmax:.4f}, Y {ymin:.4f}..{ymax:.4f}, Z {zmin:.4f}..{zmax:.4f}")
    print(f"Einheitsfaktor (cm/Einheit): {sx:.2f}; Ziel x1,0: {TARGET_LEN:.1f} x {(ymax-ymin)*sx:.1f} x {(zmax-zmin)*sx:.1f} cm; "
          f"x0,7 (rl_nah): {TARGET_LEN*0.7:.1f} x {(ymax-ymin)*sx*0.7:.1f} x {(zmax-zmin)*sx*0.7:.1f} cm; "
          f"Oberkante x1,0: {BOTTOM_Z + (zmax-zmin)*sx:.2f}")

    # Fahrtrichtung: der hohe Heckspoiler liegt in glTF +X, also Front = -X.
    # 180-Grad-Drehung um Z (det +1): X' = -X, Y' = -Y (links bleibt links:
    # wheels_left +Y -> Spiel -Y = links); Winding bleibt unveraendert.
    def to_game(p):
        return (-(p[0] - cx) * sx, -(p[1] - cy) * sy, (p[2] - zmin) * sz + BOTTOM_Z)

    def to_game_n(n):
        v = (-n[0] / sx, -n[1] / sy, n[2] / sz)
        l = (v[0] * v[0] + v[1] * v[1] + v[2] * v[2]) ** 0.5 or 1.0
        return (v[0] / l, v[1] / l, v[2] / l)

    groups = []  # name -> dict(verts, uvs, normals, faces)

    def add_mesh(name, pos, nor, uv, idx, transform, flip_winding):
        verts = [transform(p) for p in pos]
        normals = []
        for n in nor:
            q = to_game_n(n)
            if flip_winding:
                # Spiegelung aendert die Orientierung; Normale bleibt Weltvektor.
                pass
            normals.append(q)
        faces = []
        for i in range(0, len(idx), 3):
            a, b, c = idx[i], idx[i + 1], idx[i + 2]
            faces.append((a, c, b) if flip_winding else (a, b, c))
        groups.append((name, verts, uv, normals, faces))

    add_mesh("body", bp, bn, bu, bi, to_game, False)

    # Rad-Cluster (gltf X) in vorn/hinten teilen; Front = -X (s. o.).
    def split_wheel(name_prefix, pos, nor, uv, idx, left_side):
        tris_f, tris_r = [], []
        for i in range(0, len(idx), 3):
            a, b, c = idx[i], idx[i + 1], idx[i + 2]
            mx = (pos[a][0] + pos[b][0] + pos[c][0]) / 3.0
            (tris_f if mx < 0.0 else tris_r).append((a, b, c))
        for tag, tris in (("F", tris_f), ("R", tris_r)):
            used = sorted({v for t in tris for v in t})
            remap = {v: k for k, v in enumerate(used)}
            cpos = [pos[v] for v in used]
            bx = (min(p[0] for p in cpos) + max(p[0] for p in cpos)) * 0.5
            by = (min(p[1] for p in cpos) + max(p[1] for p in cpos)) * 0.5
            bz = (min(p[2] for p in cpos) + max(p[2] for p in cpos)) * 0.5
            rad_m = (max(p[2] for p in cpos) - min(p[2] for p in cpos)) * 0.5
            sw = sx  # rund, gleicher Massstab wie die Radbreite entlang X
            radius = rad_m * sw
            # Zielmitte: X/Y aus der Body-Transformation, Z so, dass Rad auf -40,7 steht
            gx = -(bx - cx) * sx
            gy = -(by - cy) * sy
            gz = BOTTOM_Z + radius
            def wtrans(p, bx=bx, by=by, bz=bz, sw=sw, gx=gx, gy=gy, gz=gz):
                return (gx - (p[0] - bx) * sw, gy - (p[1] - by) * sw, gz + (p[2] - bz) * sw)
            wverts = [wtrans(p) for p in cpos]
            wuvs = [uv[v] for v in used]
            wnorm = []
            for v in used:
                n = nor[v]
                l = (n[0] ** 2 + n[1] ** 2 + n[2] ** 2) ** 0.5 or 1.0
                wnorm.append((-n[0] / l, -n[1] / l, n[2] / l))
            wfaces = [(remap[a], remap[b], remap[c]) for a, b, c in tris]
            gname = f"wheel_{tag}{'L' if left_side else 'R'}"
            groups.append((gname, wverts, wuvs, wnorm, wfaces))
            print(f"{gname}: {len(wverts)} Verts, {len(wfaces)} Tris, Mitte ({gx:+.2f}, {gy:+.2f}, {gz:+.2f}), "
                  f"Radius {radius:.2f}, Breite {(max(p[1] for p in cpos)-min(p[1] for p in cpos))*sw:.2f}")
            yield gname

    list(split_wheel("wl", wlp, wln, wlu, wli, True))
    list(split_wheel("wr", wrp, wrn, wru, wri, False))

    # Texturen: body=image 2, wheels_left=3, wheels_right=4 (0/1 = Boden, ungenutzt)
    os.makedirs(OUT_DIR, exist_ok=True)
    extract_image(gltf, bin_data, 2, os.path.join(OUT_DIR, "bf_car_stylized_body.png"))
    extract_image(gltf, bin_data, 3, os.path.join(OUT_DIR, "bf_car_stylized_wheels_left.png"))
    extract_image(gltf, bin_data, 4, os.path.join(OUT_DIR, "bf_car_stylized_wheels_right.png"))

    obj_path = os.path.join(OUT_DIR, "bf_car_user.obj")
    vo = tvo = no = 0
    with open(obj_path, "w", encoding="utf-8", newline="\n") as f:
        f.write("mtllib bf_car_user.mtl\n")
        for name, verts, uvs, normals, faces in groups:
            f.write(f"g {name}\nusemtl {name}\n")
            for p in verts:
                f.write(f"v {p[0]:.4f} {p[1]:.4f} {p[2]:.4f}\n")
            for t in uvs:
                f.write(f"vt {t[0]:.6f} {t[1]:.6f}\n")
            for n in normals:
                f.write(f"vn {n[0]:.6f} {n[1]:.6f} {n[2]:.6f}\n")
            for a, b, c in faces:
                f.write(f"f {a+vo+1}/{a+tvo+1}/{a+no+1} {b+vo+1}/{b+tvo+1}/{b+no+1} {c+vo+1}/{c+tvo+1}/{c+no+1}\n")
            vo += len(verts); tvo += len(uvs); no += len(normals)
    with open(os.path.join(OUT_DIR, "bf_car_user.mtl"), "w", encoding="utf-8", newline="\n") as f:
        f.write("newmtl body\nKd 0.8000 0.8000 0.8000\nKs 0.30 0.30 0.30\nillum 2\nmap_Kd bf_car_stylized_body.png\n\n")
        for name in ("wheel_FL", "wheel_RL"):
            f.write(f"newmtl {name}\nKd 0.7000 0.7000 0.7000\nKs 0.20 0.20 0.20\nillum 2\nmap_Kd bf_car_stylized_wheels_left.png\n\n")
        for name in ("wheel_FR", "wheel_RR"):
            f.write(f"newmtl {name}\nKd 0.7000 0.7000 0.7000\nKs 0.20 0.20 0.20\nillum 2\nmap_Kd bf_car_stylized_wheels_right.png\n\n")
    print(f"OK: {obj_path} ({sum(len(g[4]) for g in groups)} Dreiecke, {vo} Verts)")
    # Gesamt-BBox zur Kontrolle
    allv = [p for g in groups for p in g[1]]
    print(f"Spiel-BBox x1,0: X {min(p[0] for p in allv):.2f}..{max(p[0] for p in allv):.2f}, "
          f"Y {min(p[1] for p in allv):.2f}..{max(p[1] for p in allv):.2f}, "
          f"Z {min(p[2] for p in allv):.2f}..{max(p[2] for p in allv):.2f}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
