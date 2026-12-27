#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""convert_car_user.py - P9-Fahrtest-Feedback 9: Nutzer-Auto (Mint, CC0 1.0)
aus dem GLB `mint-drivable-low-poly-blue-car.glb` in das Spielformat wandeln.

Quelle: `C:\Users\manue\Downloads\mint-drivable-low-poly-blue-car.glb`
(glTF 2.0, Generator Mint/mint.gg, Copyright CC0 1.0 - siehe CREDITS.md).
Das ZIP `low-poly-blue-car-obj.zip` enthaelt dieselbe diffuse.jpg
(270502 Bytes, identisch mit dem GLB-Bilder-BufferView 20).

Wandlung (0,5x-Massstab, Einheiten cm, Spielachsen X vorn / Y rechts / Z hoch):
    Spiel.X =  glTF.Z * 50.0          (0,5 m * 100 cm/m)
    Spiel.Y = -glTF.X * 50.0
    Spiel.Z =  glTF.Y * 50.0 - 40.7   (Mitte 0: glTF Y 0..1,6276 -> -40,7..40,68)
Normale: gleicher Achsenwechsel (echte Drehung, Determinante +1):
    N_spiel = (n.z, -n.x, n.y); UV unveraendert.
Knoten haben nur Translationen (keine Rotation/Skalierung) - die
Steuer-Knoten FrontLeftSteer/FrontRightSteer werden in die Rad-Knoten
eingerechnet. Gruppen: body, wheel_FL, wheel_FR, wheel_RL, wheel_RR.

Ergebnis: tools/art/out/bf_car_user.obj (+ .mtl, diffuse.jpg extrahiert).
Die Modell-BBox-Mitte liegt bei (0,0,0) (X/Y exakt, Z -0,124 cm durch
die vorgeschriebene -40,7-Verschiebung). Das Auto
steht mit den Raedern auf dem Boden, wenn die Modellmitte 40,7 cm ueber
dem Boden liegt = SimPos + 23,69 cm (SimPos ist 17,01 cm ueber Boden).
"""
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = os.path.join(HERE, "out")
GLB_DEFAULT = r"C:\Users\manue\Downloads\mint-drivable-low-poly-blue-car.glb"

# Spiel-Koordinaten (cm) aus den GLB-Knoten-Translationen, Kontrolle in main().
NODE_TO_GROUP = {
    "Body": "body",
    "FrontLeftWheel": "wheel_FL",
    "FrontRightWheel": "wheel_FR",
    "RearLeftWheel": "wheel_RL",
    "RearRightWheel": "wheel_RR",
}

COMPONENT_FORMATS = {5120: "b", 5121: "B", 5122: "h", 5123: "H", 5125: "I", 5126: "f"}
COMPONENT_SIZES = {5120: 1, 5121: 1, 5122: 2, 5123: 2, 5125: 4, 5126: 4}
TYPE_COMPONENTS = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}


def load_glb(path):
    with open(path, "rb") as f:
        data = f.read()
    if data[:4] != b"glTF" or struct.unpack("<I", data[4:8])[0] != 2:
        raise ValueError("kein glTF 2.0 (.glb)")
    clen, ctype = struct.unpack("<I4s", data[12:20])
    if ctype != b"JSON":
        raise ValueError("erster GLB-Chunk ist kein JSON")
    gltf = json.loads(data[20:20 + clen].decode("utf-8"))
    offset = 20 + clen
    if offset + 8 > len(data):
        raise ValueError("kein BIN-Chunk")
    blen, btype = struct.unpack("<I4s", data[offset:offset + 8])
    if btype != b"BIN\0":
        raise ValueError("zweiter GLB-Chunk ist kein BIN")
    return gltf, data[offset + 8:offset + 8 + blen]


def read_accessor(gltf, bin_data, accessor_index):
    acc = gltf["accessors"][accessor_index]
    bv = gltf["bufferViews"][acc["bufferView"]]
    start = bv.get("byteOffset", 0) + acc.get("byteOffset", 0)
    fmt = COMPONENT_FORMATS[acc["componentType"]]
    size = COMPONENT_SIZES[acc["componentType"]]
    count = acc["count"] * TYPE_COMPONENTS[acc["type"]]
    values = struct.unpack_from("<%d%s" % (count, fmt), bin_data, start)
    ncomp = TYPE_COMPONENTS[acc["type"]]
    if ncomp == 1:
        return list(values)
    return [tuple(values[i:i + ncomp]) for i in range(0, len(values), ncomp)]


def walk_nodes(gltf, node_index, parent_translation, out):
    node = gltf["nodes"][node_index]
    if "rotation" in node or "scale" in node:
        raise ValueError(f"Knoten {node.get('name')} hat Rotation/Skalierung - nicht unterstuetzt")
    translation = tuple(parent_translation[i] + node.get("translation", (0.0, 0.0, 0.0))[i] for i in range(3))
    if "mesh" in node and node.get("name") in NODE_TO_GROUP:
        out.append((NODE_TO_GROUP[node["name"]], node["mesh"], translation))
    for child in node.get("children", []):
        walk_nodes(gltf, child, translation, out)


def to_game(pos):
    # glTF (x, y, z) -> Spiel (z*50, -x*50, y*50 - 40.7), cm
    return (pos[2] * 50.0, -pos[0] * 50.0, pos[1] * 50.0 - 40.7)


def to_game_normal(n):
    return (n[2], -n[0], n[1])


def main():
    src = sys.argv[1] if len(sys.argv) > 1 else GLB_DEFAULT
    if not os.path.exists(src):
        print(f"FEHLER: GLB fehlt: {src}")
        return 1
    gltf, bin_data = load_glb(src)
    asset = gltf.get("asset", {})
    print(f"Quelle: {src}  asset={asset}")
    if "CC0" not in str(asset.get("copyright", "")):
        print("WARNUNG: Copyright-Markierung im GLB nicht als CC0 gefunden")

    collected = []
    for root in gltf["scenes"][gltf.get("scene", 0)]["nodes"]:
        walk_nodes(gltf, root, (0.0, 0.0, 0.0), collected)
    print("Knoten (Gruppe <- Mesh, effektive Translation glTF m):")
    for group, mesh_index, translation in collected:
        print(f"  {group:<10} mesh {mesh_index}  t=({translation[0]:+.6f}, {translation[1]:+.6f}, {translation[2]:+.6f})"
              f"  -> Spiel ({translation[2]*50:+.2f}, {-translation[0]*50:+.2f}, {translation[1]*50-40.7:+.2f}) cm")
    expected = {"body", "wheel_FL", "wheel_FR", "wheel_RL", "wheel_RR"}
    if {g for g, _, _ in collected} != expected:
        print(f"FEHLER: Gruppen {sorted({g for g, _, _ in collected})} != {sorted(expected)}")
        return 1

    # diffuse.jpg (Image 0 / BufferView 20) extrahieren - identisch zur ZIP-Version.
    os.makedirs(OUT_DIR, exist_ok=True)
    img = gltf["images"][0]
    bv = gltf["bufferViews"][img["bufferView"]]
    diffuse = bin_data[bv.get("byteOffset", 0):bv.get("byteOffset", 0) + bv["byteLength"]]
    if diffuse[:2] != b"\xff\xd8":
        print("FEHLER: extrahiertes Bild ist kein JPEG")
        return 1
    with open(os.path.join(OUT_DIR, "bf_car_user_diffuse.jpg"), "wb") as f:
        f.write(diffuse)
    print(f"diffuse.jpg extrahiert: {len(diffuse)} Bytes")

    groups = []  # (name, [verts], [uvs], [normals], [faces(v, uv, n)])
    all_points = []
    for group, mesh_index, translation in collected:
        mesh = gltf["meshes"][mesh_index]
        if len(mesh["primitives"]) != 1:
            print(f"FEHLER: Mesh {mesh_index} hat {len(mesh['primitives'])} Primitiven (erwartet 1)")
            return 1
        prim = mesh["primitives"][0]
        pos = read_accessor(gltf, bin_data, prim["attributes"]["POSITION"])
        nor = read_accessor(gltf, bin_data, prim["attributes"]["NORMAL"])
        uv = read_accessor(gltf, bin_data, prim["attributes"]["TEXCOORD_0"])
        indices = read_accessor(gltf, bin_data, prim["indices"])
        verts = []
        for p in pos:
            q = to_game((p[0] + translation[0], p[1] + translation[1], p[2] + translation[2]))
            verts.append(q)
            all_points.append(q)
        normals = [to_game_normal(n) for n in nor]
        faces = []
        for i in range(0, len(indices), 3):
            faces.append((indices[i], indices[i + 1], indices[i + 2]))
        groups.append((group, verts, uv, normals, faces))
        xs = [v[0] for v in verts]; ys = [v[1] for v in verts]; zs = [v[2] for v in verts]
        print(f"{group}: {len(verts)} Verts, {len(faces)} Dreiecke, "
              f"X {min(xs):+.2f}..{max(xs):+.2f}, Y {min(ys):+.2f}..{max(ys):+.2f}, Z {min(zs):+.2f}..{max(zs):+.2f} cm")

    xs = [p[0] for p in all_points]; ys = [p[1] for p in all_points]; zs = [p[2] for p in all_points]
    print(f"Gesamt-BBox: X {min(xs):.3f}..{max(xs):.3f} (Mitte {(min(xs)+max(xs))/2:+.4f}), "
          f"Y {min(ys):.3f}..{max(ys):.3f} (Mitte {(min(ys)+max(ys))/2:+.4f}), "
          f"Z {min(zs):.3f}..{max(zs):.3f} (Mitte {(min(zs)+max(zs))/2:+.4f}) cm")
    # X/Y exakt symmetrisch; Z liegt mit der vorgeschriebenen -40,7-
    # Verschiebung bei -0,124 cm (1,2 mm - Radunterkante leicht unter
    # glTF Y=0). Das ist die im Auftrag vorgegebene Formel, nicht eine
    # nachtraegliche Zentrierung: alle Pruefwerte (56,36 / -25,72 /
    # +-39,2 / 15 cm) treffen damit exakt zu. Toleranz daher 0,15 cm.
    for name, lo, hi, mid in (("X", min(xs), max(xs), (min(xs) + max(xs)) / 2),
                              ("Y", min(ys), max(ys), (min(ys) + max(ys)) / 2),
                              ("Z", min(zs), max(zs), (min(zs) + max(zs)) / 2)):
        if abs(mid) > 0.15:
            print(f"FEHLER: BBox-Mitte {name} = {mid:+.4f} cm > 0,15 cm Toleranz")
            return 1
    if not (abs(max(xs) - 95.0) < 0.01 and abs(min(xs) + 95.0) < 0.01):
        print("FEHLER: Laenge nicht 190 cm (X +-95)")
        return 1
    if abs(max(ys) - 52.97) > 0.05:
        print("FEHLER: Breite abweichend (erwartet Y +-52,97 cm)")
        return 1

    # Radmitten aus den (oben ausgedruckten) Knoten-Translationen pruefen.
    for group, _, translation in collected:
        if group.startswith("wheel_"):
            cx, cy, cz = translation[2] * 50.0, -translation[0] * 50.0, translation[1] * 50.0 - 40.7
            front = group in ("wheel_FL", "wheel_FR")
            if abs(abs(cx) - (56.36 if front else 65.22)) > 0.1 or abs(abs(cy) - 39.24) > 0.1 or abs(cz + 25.71) > 0.1:
                print(f"FEHLER: Radmitte {group} ({cx:+.2f}, {cy:+.2f}, {cz:+.2f}) abweichend")
                return 1

    obj_path = os.path.join(OUT_DIR, "bf_car_user.obj")
    voff = uvoff = noff = 0
    with open(obj_path, "w", encoding="utf-8", newline="\n") as f:
        f.write("mtllib bf_car_user.mtl\n")
        for group, verts, uvs, normals, faces in groups:
            f.write(f"g {group}\n")
            f.write(f"usemtl {group}\n")
            for p in verts:
                f.write(f"v {p[0]:.4f} {p[1]:.4f} {p[2]:.4f}\n")
            for t in uvs:
                f.write(f"vt {t[0]:.6f} {t[1]:.6f}\n")
            for n in normals:
                f.write(f"vn {n[0]:.6f} {n[1]:.6f} {n[2]:.6f}\n")
            for a, b, c in faces:
                f.write(f"f {a+voff+1}/{a+uvoff+1}/{a+noff+1} {b+voff+1}/{b+uvoff+1}/{b+noff+1} {c+voff+1}/{c+uvoff+1}/{c+noff+1}\n")
            voff += len(verts); uvoff += len(uvs); noff += len(normals)
    with open(os.path.join(OUT_DIR, "bf_car_user.mtl"), "w", encoding="utf-8", newline="\n") as f:
        f.write("newmtl body\nKd 0.1000 0.4500 1.0000\nKs 0.30 0.30 0.30\nillum 2\nmap_Kd bf_car_user_diffuse.jpg\n\n")
        for name in ("wheel_FL", "wheel_FR", "wheel_RL", "wheel_RR"):
            f.write(f"newmtl {name}\nKd 0.0500 0.0500 0.0600\nKs 0.10 0.10 0.10\nillum 2\nmap_Kd bf_car_user_diffuse.jpg\n\n")
    total_tris = sum(len(g[4]) for g in groups)
    print(f"OK: {obj_path} ({total_tris} Dreiecke gesamt, {voff} Verts)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
