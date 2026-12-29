// compare_png.js - G6 visual-regression comparator (Node only, no dependencies).
// Usage: node compare_png.js <baseline.png> <candidate.png> [thresh] [maxPct]
// Exit codes: 0 = SAME, 1 = DIFFERENT, 2 = ERROR.
// Rule (from .ai/plan/GRAFIK.md): a pixel counts as different when one channel
// differs by more than 8/255; the images are identical when at most 1 % of pixels differ.

'use strict';
const fs = require('fs');
const zlib = require('zlib');

function readChunks(path) {
  const buf = fs.readFileSync(path);
  const SIG = Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]);
  if (buf.length < 8 || !buf.slice(0, 8).equals(SIG)) {
    throw new Error('not a PNG: ' + path);
  }
  let pos = 8, ihdr = null, plte = null, gamma = null;
  const idat = [];
  while (pos + 8 <= buf.length) {
    const len = buf.readUInt32BE(pos);
    if (pos + 12 + len > buf.length) throw new Error('truncated chunk in ' + path);
    const type = buf.toString('ascii', pos + 4, pos + 8);
    const data = buf.slice(pos + 8, pos + 8 + len);
    if (type === 'IHDR') ihdr = data;
    else if (type === 'PLTE') plte = data;
    else if (type === 'IDAT') idat.push(data);
    else if (type === 'GAMA') gamma = data;
    pos += 12 + len;
    // IEND ends the image; Unreal's render target export leaves extra bytes behind it.
    if (type === 'IEND') break;
  }
  if (!ihdr) throw new Error('PNG without IHDR: ' + path);
  return { buf, ihdr, plte, gamma, idat };
}

function decodePNG(path) {
  const { ihdr, plte, idat } = readChunks(path);
  const width = ihdr.readUInt32BE(0);
  const height = ihdr.readUInt32BE(4);
  const depth = ihdr[8];
  const ctype = ihdr[9];
  const interlace = ihdr[11];
  if (width === 0 || height === 0) throw new Error('empty image: ' + path);
  if (interlace !== 0) throw new Error('interlaced PNG not supported: ' + path);
  if (depth !== 8 && depth !== 16) throw new Error('bit depth ' + depth + ' not supported: ' + path);
  const channels = { 0: 1, 2: 3, 3: 1, 4: 2, 6: 4 }[ctype];
  if (!channels) throw new Error('colour type ' + ctype + ' not supported: ' + path);
  const samples = depth / 8;
  const bpp = channels * samples;
  const stride = width * bpp;

  let raw;
  try {
    raw = zlib.inflateSync(Buffer.concat(idat));
  } catch (e) {
    throw new Error('IDAT inflate failed for ' + path + ': ' + e.message);
  }
  const need = height * (stride + 1);
  if (raw.length < need) throw new Error('IDAT too small for ' + path + ': ' + raw.length + ' < ' + need);

  const prev = Buffer.alloc(stride);
  const cur = Buffer.alloc(stride);
  const rgb = Buffer.alloc(width * height * 3);
  const clamp = (v) => (v < 0 ? 0 : v > 255 ? 255 : v);

  for (let y = 0; y < height; y++) {
    const rowStart = y * (stride + 1);
    const ft = raw[rowStart];
    if (ft > 4) throw new Error('unknown filter ' + ft + ' in ' + path);
    for (let x = 0; x < stride; x++) {
      const v = raw[rowStart + 1 + x];
      const a = x >= bpp ? cur[x - bpp] : 0;
      const b = prev[x];
      const c = x >= bpp ? prev[x - bpp] : 0;
      let out;
      if (ft === 0) out = v;
      else if (ft === 1) out = v + a;
      else if (ft === 2) out = v + b;
      else if (ft === 3) out = v + ((a + b) >> 1); // Average
      else {
        const p = a + b - c;
        const pa = Math.abs(p - a), pb = Math.abs(p - b), pc = Math.abs(p - c);
        out = v + (pa <= pb && pa <= pc ? a : pb <= pc ? b : c);
      }
      cur[x] = out & 255;
    }
    // One pixel -> one RGB triple (16-bit keeps the high byte).
    for (let x = 0; x < width; x++) {
      let r, g, bl;
      if (ctype === 0) { r = cur[x * bpp]; g = r; bl = r; }
      else if (ctype === 4) { r = cur[x * bpp]; g = r; bl = r; }
      else if (ctype === 3) {
        const idx = cur[x * bpp] * 3;
        if (!plte || idx + 2 >= plte.length) throw new Error('missing palette entry in ' + path);
        r = plte[idx]; g = plte[idx + 1]; bl = plte[idx + 2];
      } else {
        r = cur[x * bpp]; g = cur[x * bpp + samples]; bl = cur[x * bpp + 2 * samples];
      }
      const o = (y * width + x) * 3;
      rgb[o] = r; rgb[o + 1] = g; rgb[o + 2] = bl;
    }
    cur.copy(prev);
  }
  return { width, height, rgb };
}

function main() {
  const args = process.argv.slice(2);
  if (args.length < 2) {
    console.error('usage: node compare_png.js <baseline.png> <candidate.png> [thresh] [maxPct]');
    return 2;
  }
  const thresh = args.length > 2 ? Number(args[2]) : 8;
  const maxPct = args.length > 3 ? Number(args[3]) : 1.0;
  if (!Number.isFinite(thresh) || !Number.isFinite(maxPct)) {
    console.error('thresh and maxPct must be numbers');
    return 2;
  }
  let A, B;
  try {
    A = decodePNG(args[0]);
    B = decodePNG(args[1]);
  } catch (e) {
    console.error('ERROR: ' + e.message);
    return 2;
  }
  if (A.width !== B.width || A.height !== B.height) {
    console.log('DIFFERENT | ' + A.width + 'x' + A.height + ' vs ' + B.width + 'x' + B.height + ' | size mismatch');
    return 1;
  }
  const total = A.width * A.height;
  let diff = 0;
  for (let i = 0; i < total * 3; i += 3) {
    const dr = Math.abs(A.rgb[i] - B.rgb[i]);
    const dg = Math.abs(A.rgb[i + 1] - B.rgb[i + 1]);
    const db = Math.abs(A.rgb[i + 2] - B.rgb[i + 2]);
    if (dr > thresh || dg > thresh || db > thresh) diff++;
  }
  const pct = (100 * diff) / total;
  const same = pct <= maxPct;
  console.log(
    (same ? 'SAME' : 'DIFFERENT') + ' | ' + A.width + 'x' + A.height +
    ' | ' + total + ' px, diff ' + diff + ' (' + pct.toFixed(3) + '%)' +
    ' | thresh >' + thresh + '/255, max ' + maxPct + '%');
  return same ? 0 : 1;
}

try {
  process.exitCode = main();
} catch (e) {
  console.error('ERROR: ' + e.message);
  process.exitCode = 2;
}
