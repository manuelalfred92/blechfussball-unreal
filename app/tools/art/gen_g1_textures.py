"""G1: eigene, prozedurale Graustufen-Detailtexturen (nur Python-Stdlib).

Deterministisch (feste Seeds), kachelbar, Werte 0,6..1,0, Mittelwert ~0,85.
Wird im Master-Material M_BFBase mit der bisherigen Farbe multipliziert
(BaseColor = Color * Tex.RGB), nur Detailstruktur, keine Fremddateien.

Ausgabe: tools/art/out/g1/T_Grass.png (512), T_Metal.png (256),
T_Wall.png (512), T_Ceiling.png (512) - 8-Bit-Graustufen (PNG Typ 0).
"""
import math
import os
import random
import struct
import zlib

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out", "g1")
os.makedirs(OUT, exist_ok=True)

LO, HI = 0.60, 1.00
MEAN = 0.85


def clamp01(v):
    return LO if v < LO else (HI if v > HI else v)


def to_byte(v):
    return int(round(clamp01(v) * 255.0))


# --- PNG-Writer (Graustufen, Filter 0) -------------------------------------

def write_png_gray(path, pixels, w, h):
    """pixels: list[list[int]] 0..255, Zeilen von oben."""
    def chunk(tag, data):
        c = struct.pack(">I", len(data)) + tag + data
        c += struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
        return c
    raw = b"".join(b"\x00" + bytes(row) for row in pixels)
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 0, 0, 0, 0)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr)
    png += chunk(b"IDAT", zlib.compress(raw, 9))
    png += chunk(b"IEND", b"")
    with open(path, "wb") as fh:
        fh.write(png)


# --- Kachelbares Gitterrauschen (Bilinear auf Torus) ------------------------

class LatticeNoise:
    """Zufallsgitter auf Torus; Interpolation wrapt -> nahtlos kachelbar."""

    def __init__(self, rng, gx, gy):
        self.gx, self.gy = gx, gy
        self.grid = [[rng.random() for _ in range(gx)] for _ in range(gy)]

    def sample(self, x, y, w, h):
        fx = (x / w) * self.gx
        fy = (y / h) * self.gy
        x0 = int(math.floor(fx)) % self.gx
        y0 = int(math.floor(fy)) % self.gy
        x1 = (x0 + 1) % self.gx
        y1 = (y0 + 1) % self.gy
        tx, ty = fx - math.floor(fx), fy - math.floor(fy)
        v00, v10 = self.grid[y0][x0], self.grid[y0][x1]
        v01, v11 = self.grid[y1][x0], self.grid[y1][x1]
        return (v00 * (1 - tx) + v10 * tx) * (1 - ty) + (v01 * (1 - tx) + v11 * tx) * ty


def base_field(rng, w, h, octaves=((8, 8), (32, 32), (128, 128)), weights=(0.45, 0.35, 0.20)):
    noises = [LatticeNoise(rng, gx, gy) for gx, gy in octaves]
    px = []
    for y in range(h):
        row = []
        for x in range(w):
            n = sum(wi * nz.sample(x, y, w, h) for wi, nz in zip(weights, noises))
            row.append(MEAN + (n - 0.5) * 0.34)
        px.append(row)
    return px


def set_px(px, w, h, x, y, v):
    px[y % h][x % w] = v


def darken(px, w, h, x, y, amt):
    set_px(px, w, h, x, y, px[y % h][x % w] - amt)


# --- Texturen ---------------------------------------------------------------

def gen_grass(rng):
    w = h = 512
    px = base_field(rng, w, h)
    # Mehrfrequentes Rauschen: feine Oktave zusaetzlich
    fine = LatticeNoise(rng, 256, 256)
    for y in range(h):
        for x in range(w):
            px[y][x] += (fine.sample(x, y, w, h) - 0.5) * 0.10
    # Kurze Grashalm-Striche (wrap-zentriert -> kachelbar)
    for _ in range(9000):
        x, y = rng.randrange(w), rng.randrange(h)
        ang = rng.uniform(-0.45, 0.45) + math.pi / 2
        length = rng.uniform(3.0, 7.0)
        shade = rng.uniform(0.05, 0.13)
        for s in range(int(length) + 1):
            xx = int(round(x + math.cos(ang) * s))
            yy = int(round(y + math.sin(ang) * s))
            darken(px, w, h, xx, yy, shade * (1.0 - s / (length + 1.0)))
            if s < 2:
                darken(px, w, h, xx + 1, yy, shade * 0.5)
    return px, w, h


def gen_metal(rng):
    w = h = 256
    px = base_field(rng, w, h, octaves=((4, 4), (16, 16), (64, 64)), weights=(0.5, 0.3, 0.2))
    # Horizontale Buerststreifen: Phase periodisch in y (Summe ganzer Frequenzen)
    phases = [(rng.uniform(0, 6.283), rng.choice([1, 2, 3]), rng.uniform(0.6, 1.4)) for _ in range(3)]
    for y in range(h):
        phase_y = sum(a * math.sin(2 * math.pi * k * y / h + ph) for ph, k, a in phases)
        amp = 0.5 * sum(a for _, _, a in phases)
        for x in range(w):
            px[y][x] += amp * 0.045 * math.sin(2 * math.pi * 3 * x / w + phase_y)
    # Dezente Plattenfuge alle 128 px, versetzt (64/192), damit die Raender
    # unbeschadet sind und die Kachelung sauber wrapt.
    for sx in (64, 192):
        for y in range(h):
            darken(px, w, h, sx, y, 0.07)
            darken(px, w, h, sx + 1, y, 0.04)
    # Nieten an den Fugen (periodisch alle 128 px)
    for cx in (32, 160):
        for cy in (32, 160):
            for dy in range(-4, 5):
                for dx in range(-4, 5):
                    if dx * dx + dy * dy <= 16:
                        set_px(px, w, h, cx + dx, cy + dy, 0.97)
            darken(px, w, h, cx, cy, 0.10)
    return px, w, h


def gen_wall(rng):
    w = h = 512
    px = base_field(rng, w, h, octaves=((4, 4), (16, 16), (64, 64)), weights=(0.5, 0.3, 0.2))
    # Paneelfugen alle 128 px, versetzt (64/192/320/448) -> Ränder unbeschadet
    for s in (64, 192, 320, 448):
        for i in range(h):
            darken(px, w, h, s, i, 0.08)
            darken(px, w, h, s + 1, i, 0.04)
            darken(px, w, h, i, s, 0.08)
            darken(px, w, h, i, s + 1, 0.04)
    # Feine Schrauben an den Fugen-Kreuzungen
    for cx in (64, 192, 320, 448):
        for cy in (64, 192, 320, 448):
            for dy in range(-2, 3):
                for dx in range(-2, 3):
                    if dx * dx + dy * dy <= 4:
                        set_px(px, w, h, cx + dx, cy + dy, 0.94)
    return px, w, h


def gen_ceiling(rng):
    w = h = 512
    px = base_field(rng, w, h, octaves=((4, 4), (16, 16), (64, 64)), weights=(0.45, 0.35, 0.20))
    # Trapezrippen: Profil mit Periode 64 px in x (teilt 512)
    for y in range(h):
        for x in range(w):
            t = (x % 64) / 64.0
            if t < 0.12 or t > 0.88:
                px[y][x] -= 0.10  # Rippenkante
            elif t < 0.25 or t > 0.75:
                px[y][x] -= 0.05  # Flanke
            else:
                px[y][x] += 0.03  # Feld
    # Waagerechte Naht alle 128 px in y, versetzt wie die Fugen
    for s in (64, 192, 320, 448):
        for x in range(w):
            darken(px, w, h, x, s, 0.06)
    return px, w, h


GENERATORS = [
    ("T_Grass.png", 42, gen_grass),
    ("T_Metal.png", 43, gen_metal),
    ("T_Wall.png", 44, gen_wall),
    ("T_Ceiling.png", 45, gen_ceiling),
]


def main():
    for name, seed, fn in GENERATORS:
        px, w, h = fn(random.Random(seed))
        path = os.path.join(OUT, name)
        write_png_gray(path, [[to_byte(v) for v in row] for row in px], w, h)
        flat = [v for row in px for v in row]
        print(f"{name}: {w}x{h} min={min(flat):.3f} max={max(flat):.3f} mean={sum(flat)/len(flat):.3f} -> {path}")


if __name__ == "__main__":
    main()
