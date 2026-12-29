'use strict';
// Portabler Self-Test fuer tools\art\compare_png.js (G6).
// Erzeugt Test-PNGs in einem Temp-Ordner (BF_VISREG_OUT oder OS-Temp)
// und prueft Exit-Codes des Comparators gegen die Erwartung.
const fs = require('fs');
const zlib = require('zlib');
const cp = require('child_process');

const OUT = process.env.BF_VISREG_OUT || require('path').join(require('os').tmpdir(), 'bf_visreg_pngtest');
const CMP = require('path').join(__dirname, 'compare_png.js');
fs.mkdirSync(OUT, { recursive: true });

const CRC = (() => { const t = new Uint32Array(256); for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = (c & 1) ? (0xed46bed9 ^ (c >> 1)) : (c >> 1); t[n] = c >>> 0; } return t; })();
const P = (n) => require('path').join(OUT, n);
function crc32(b) { let c = 0xffffffff; for (const x of b) c = CRC[(c ^ x) & 255] ^ (c >>> 8); return (c ^ 0xffffffff) >>> 0; }
function chunk(type, data) {
  const len = Buffer.alloc(4); len.writeUInt32BE(data.length);
  const t = Buffer.from(type, 'ascii');
  const c = Buffer.alloc(4); c.writeUInt32BE(crc32(Buffer.concat([t, data])));
  return Buffer.concat([len, t, data, c]);
}
function writePNG(path, w, h, ctype, depth, samples, channels, plte, rgb, filter) {
  const bpp = channels * samples, stride = w * bpp;
  const rows = [];
  for (let y = 0; y < h; y++) {
    const row = Buffer.alloc(stride + 1);
    row[0] = filter;
    for (let x = 0; x < stride; x++) {
      const v = rgb[y * stride + x];
      const a = x >= bpp ? rgb[y * stride + x - bpp] : 0;
      const b = y > 0 ? rgb[(y - 1) * stride + x] : 0;
      const c = (x >= bpp && y > 0) ? rgb[(y - 1) * stride + x - bpp] : 0;
      let pred;
      if (filter === 0) pred = 0;
      else if (filter === 1) pred = a;
      else if (filter === 2) pred = b;
      else if (filter === 3) pred = (a + b) >> 1; // Average (PNG spec)
      else { const p = a + b - c, pa = Math.abs(p - a), pb = Math.abs(p - b), pc = Math.abs(p - c); pred = pa <= pb && pa <= pc ? a : pb <= pc ? b : c; }
      row[x + 1] = (v - pred) & 255;
    }
    rows.push(row);
  }
  const ihdr = Buffer.alloc(13);
  ihdr.writeUInt32BE(w, 0); ihdr.writeUInt32BE(h, 4); ihdr[8] = depth; ihdr[9] = ctype; ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;
  const parts = [Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]), chunk('IHDR', ihdr)];
  if (plte) parts.push(chunk('PLTE', plte));
  parts.push(chunk('IDAT', zlib.deflateSync(Buffer.concat(rows))));
  parts.push(chunk('IEND', Buffer.alloc(0)));
  fs.writeFileSync(path, Buffer.concat(parts));
}
function pattern(w, h) { const b = Buffer.alloc(w * h * 3); for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) { const o = (y * w + x) * 3; b[o] = (x * 7 + y * 3) & 255; b[o + 1] = (x * 3 + y * 11) & 255; b[o + 2] = (x * 13 + y * 5) & 255; } return b; }
function toPixelBytes(rgb, w, h, ch, samples) {
  const out = Buffer.alloc(w * h * ch * samples);
  for (let i = 0; i < w * h; i++) {
    if (ch === 4) { out[i * 4] = rgb[i * 3]; out[i * 4 + 1] = rgb[i * 3 + 1]; out[i * 4 + 2] = rgb[i * 3 + 2]; out[i * 4 + 3] = 255; }
    else { out[i * 3] = rgb[i * 3]; out[i * 3 + 1] = rgb[i * 3 + 1]; out[i * 3 + 2] = rgb[i * 3 + 2]; }
  }
  return out;
}

const W = 64, H = 48, base = pattern(W, H);
writePNG(P('a.png'), W, H, 2, 8, 1, 3, null, base, 0);
writePNG(P('b.png'), W, H, 2, 8, 1, 3, null, base, 0);
const c = Buffer.from(base); const total = W * H;
for (let i = 0; i < Math.round(total * 0.004); i++) { const o = (i * 37 % total) * 3; c[o] = (c[o] + 60) & 255; }
writePNG(P('c.png'), W, H, 2, 8, 1, 3, null, c, 0);
const d = Buffer.from(base);
for (let i = 0; i < Math.round(total * 0.4); i++) { const o = (i * 53 % total) * 3; d[o] = (d[o] + 120) & 255; }
writePNG(P('d.png'), W, H, 2, 8, 1, 3, null, d, 0);
writePNG(P('e.png'), W, H, 2, 8, 1, 3, null, base, 1);
writePNG(P('f.png'), W, H, 2, 8, 1, 3, null, base, 2);
writePNG(P('g.png'), W, H, 2, 8, 1, 3, null, base, 4);
writePNG(P('h.png'), W, H, 6, 8, 1, 4, null, toPixelBytes(base, W, H, 4, 1), 0);
const w16 = Buffer.alloc(base.length * 2); for (let i = 0; i < base.length; i++) { w16[i * 2] = base[i]; w16[i * 2 + 1] = 0; }
writePNG(P('i16.png'), W, H, 2, 16, 2, 3, null, w16, 1);
const gray = Buffer.alloc(W * H); for (let i = 0; i < W * H; i++) gray[i] = base[i * 3];
writePNG(P('gray.png'), W, H, 0, 8, 1, 1, null, gray, 2);
const idx = Buffer.alloc(W * H); for (let i = 0; i < W * H; i++) idx[i] = (base[i * 3] + base[i * 3 + 1] + base[i * 3 + 2]) % 6;
const pal = Buffer.alloc(6 * 3); for (let k = 0; k < 6; k++) { pal[k * 3] = (k * 40) & 255; pal[k * 3 + 1] = (k * 90) & 255; pal[k * 3 + 2] = (k * 150) & 255; }
writePNG(P('pal.png'), W, H, 3, 8, 1, 1, pal, idx, 0);
writePNG(P('pal2.png'), W, H, 3, 8, 1, 1, pal, idx, 0);
writePNG(P('small.png'), 8, 8, 2, 8, 1, 3, null, pattern(8, 8), 0);
fs.writeFileSync(P('junk.png'), Buffer.from('not a png at all'));

const cases = [
  ['a.png', 'b.png', 0, 'identical'],
  ['a.png', 'c.png', 0, '0.4% changed -> within 1%'],
  ['a.png', 'd.png', 1, '40% changed -> different'],
  ['a.png', 'e.png', 0, 'filter 1 (Sub)'],
  ['a.png', 'f.png', 0, 'filter 2 (Up)'],
  ['a.png', 'g.png', 0, 'filter 4 (Paeth)'],
  ['a.png', 'h.png', 0, 'RGBA colour type 6'],
  ['a.png', 'i16.png', 0, '16-bit + filter 1'],
  ['gray.png', 'gray.png', 0, 'grayscale identical'],
  ['pal.png', 'pal2.png', 0, 'palette identical'],
  ['a.png', 'small.png', 1, 'size mismatch'],
  ['junk.png', 'a.png', 2, 'not a PNG -> error'],
  ['a.png', 'missing.png', 2, 'missing file -> error'],
];
let fail = 0;
for (const [x, y, want, why] of cases) {
  let out, code;
  try { out = cp.execFileSync(process.execPath, [CMP, P(x), P(y)], { encoding: 'utf8' }).trim(); code = 0; }
  catch (e) { code = e.status; out = ((e.stdout || '') + (e.stderr || '')).trim(); }
  const ok = code === want;
  if (!ok) fail++;
  console.log((ok ? 'OK   ' : 'FAIL ') + code + ' (want ' + want + ') ' + why + ' :: ' + out.split('\n').join(' / '));
}
console.log(fail === 0 ? 'SELFTEST PASS (' + cases.length + ' cases)' : 'SELFTEST FAIL (' + fail + ' of ' + cases.length + ')');
process.exitCode = fail === 0 ? 0 : 1;
