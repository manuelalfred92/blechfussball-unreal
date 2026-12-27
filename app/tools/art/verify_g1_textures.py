"""Prueft die von gen_g1_textures.py erzeugten PNGs (G1).

Existenz, Groesse, 8-Bit-Graustufen, Wertebereich/Mittelwert, grobe
Kachelbarkeit (Zeilen-/Spaltensprung an den Raendern klein).
PNG-Dekodierung mit allen Filtern (Stdlib).
"""
import os
import struct
import sys
import zlib

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out", "g1")

EXPECTED = {
    "T_Grass.png": (512, 512),
    "T_Metal.png": (256, 256),
    "T_Wall.png": (512, 512),
    "T_Ceiling.png": (512, 512),
}

ok = True


def check(nm, cond, detail=""):
    global ok
    print(("[OK  ] " if cond else "[FAIL] ") + nm + (f" - {detail}" if detail else ""))
    if not cond:
        ok = False


def read_png(path):
    with open(path, "rb") as fh:
        data = fh.read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("kein PNG")
    pos, idat, w = 8, b"", None
    h = bitdepth = colortype = None
    while pos < len(data):
        length, tag = struct.unpack(">I4s", data[pos:pos + 8])
        payload = data[pos + 8:pos + 8 + length]
        if tag == b"IHDR":
            w, h, bitdepth, colortype = struct.unpack(">IIBB", payload[:10])
        elif tag == b"IDAT":
            idat += payload
        elif tag == b"IEND":
            break
        pos += 12 + length
    raw = zlib.decompress(idat)
    if bitdepth != 8 or colortype != 0:
        raise ValueError(f"bitdepth={bitdepth} colortype={colortype} (erwartet 8-Bit-Grau)")
    stride = w
    rows, prev, off = [], bytearray(stride), 0
    for _ in range(h):
        ftype = raw[off]; off += 1
        row = bytearray(raw[off:off + stride]); off += stride
        if ftype == 1:
            for i in range(1, stride):
                row[i] = (row[i] + row[i - 1]) & 0xFF
        elif ftype == 2:
            for i in range(stride):
                row[i] = (row[i] + prev[i]) & 0xFF
        elif ftype == 3:
            for i in range(stride):
                left = row[i - 1] if i else 0
                row[i] = (row[i] + ((left + prev[i]) >> 1)) & 0xFF
        elif ftype == 4:
            for i in range(stride):
                a = row[i - 1] if i else 0
                b = prev[i]
                c = prev[i - 1] if i else 0
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pr = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                row[i] = (row[i] + pr) & 0xFF
        rows.append(bytes(row))
        prev = row
    return w, h, bitdepth, colortype, rows


def mean_abs_diff(a, b):
    return sum(abs(x - y) for x, y in zip(a, b)) / len(a)


def main():
    for name, (ew, eh) in EXPECTED.items():
        path = os.path.join(OUT, name)
        check(f"{name} existiert", os.path.isfile(path))
        if not os.path.isfile(path):
            continue
        try:
            w, h, bd, ct, rows = read_png(path)
        except Exception as exc:  # noqa: BLE001 - Fehler als FAIL melden
            check(f"{name} lesbar", False, str(exc))
            continue
        check(f"{name} Groesse {ew}x{eh}", (w, h) == (ew, eh), f"got {w}x{h}")
        check(f"{name} 8-Bit-Grau", bd == 8 and ct == 0, f"bitdepth={bd} colortype={ct}")
        flat = [v for row in rows for v in row]
        mean = sum(flat) / len(flat) / 255.0
        check(f"{name} min >= 0.59", min(flat) >= 150, f"min={min(flat)} ({min(flat)/255:.3f})")
        check(f"{name} max >= 0.93", max(flat) >= 237, f"max={max(flat)} ({max(flat)/255:.3f})")
        check(f"{name} Mittelwert 0.80..0.90", 0.80 <= mean <= 0.90, f"mean={mean:.3f}")
        row_jump = mean_abs_diff(rows[0], rows[-1])
        col_jump = mean_abs_diff(bytes(r[0] for r in rows), bytes(r[-1] for r in rows))
        check(f"{name} Kachelbar Zeile", row_jump < 20.0, f"jump={row_jump:.2f}/255")
        check(f"{name} Kachelbar Spalte", col_jump < 20.0, f"jump={col_jump:.2f}/255")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
