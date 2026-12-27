// P11-1: Referenzrechnung der neuen Ballkamera. Start: node kamera_regel.js
// Einheiten uu, Winkel intern rad. Kein Zeitverlauf/keine Glaettung enthalten.
const r = Math.PI / 180, FOV = 80.5, VH = Math.atan(Math.tan(FOV / 2 * r) * 9 / 16);
const cl = (x, a, b) => Math.max(a, Math.min(b, x));

// Bildposition: x,y in -1..1 = sichtbar; null = hinter der Kamera
function proj(p, yaw, pit, t) {
  const x = t[0] - p[0], y = t[1] - p[1], z = t[2] - p[2];
  const f = x * Math.cos(yaw) + y * Math.sin(yaw), s = -x * Math.sin(yaw) + y * Math.cos(yaw);
  const F = f * Math.cos(pit) + z * Math.sin(pit), U = -f * Math.sin(pit) + z * Math.cos(pit);
  return F <= 5 ? null : [s / F / Math.tan(FOV / 2 * r), U / F / Math.tan(VH)];
}
const vis = (a, m = 1) => a && Math.abs(a[0]) <= m && Math.abs(a[1]) <= m;

// Arena-Innenraum mit runden Ecken (Mittelpunkte 3968/2944, R 1152), Rand M
function inside(p, M) {
  const x = Math.abs(p[0]), y = Math.abs(p[1]);
  if (x > 5120 - M || y > 4096 - M || p[2] < M * .75 || p[2] > 2048 - M) return false;
  const dx = x - 3968, dy = y - 2944;
  return !(dx > 0 && dy > 0 && Math.hypot(dx, dy) > 1152 - M);
}

// c = Orbitzentrum Auto, b = Ball, D/H = CameraDistance/CameraHeight,
// EM = groesster bevorzugter Hoehenwinkel (Grad), LM = Mindestabstand, M = Wandrand
function neu(c, b, D = 650, H = 303.6, EM = 48, LM = 200, M = 20) {
  const base = Math.atan(H / D), L = Math.hypot(D, H);
  const yaw = Math.atan2(b[1] - c[1], b[0] - c[0]), fo = [c[0], c[1], c[2] + 20];
  const eb = Math.atan2(b[2] - fo[2], Math.max(200, Math.hypot(b[0] - c[0], b[1] - c[1])));
  const at = (e, l) => [fo[0] - Math.cos(yaw) * Math.cos(e) * l, fo[1] - Math.sin(yaw) * Math.cos(e) * l, fo[2] + Math.sin(e) * l];
  const len = e => { // groesster Abstand innerhalb der Arena
    if (inside(at(e, L), M)) return L;
    let lo = 0, hi = L;
    for (let i = 0; i < 20; i++) { const m = (lo + hi) / 2; if (inside(at(e, m), M)) lo = m; else hi = m; }
    return lo;
  };
  const e0 = cl(base - .6 * Math.max(0, eb), -5 * r, base);
  let e = e0, l = len(e);
  if (l < 300) {
    let best = [e, l];
    for (let q = e0; q <= EM * r + 1e-6; q += r) { const k = len(q); if (k > best[1]) best = [q, k]; if (k >= 300) break; }
    [e, l] = best;
    if (l < LM) for (let q = EM * r; q <= 89 * r; q += r) { const k = len(q); if (k > l) { l = k; e = q; } if (k >= LM) break; }
    if (l < LM) for (let q = e0; q >= -89 * r; q -= r) { const k = len(q); if (k > l) { l = k; e = q; } if (k >= LM) break; } // Decke
  }
  const p = at(e, l), want = Math.atan2(b[2] - p[2], Math.hypot(b[0] - p[0], b[1] - p[1]));
  const K = Math.atan(.8 * Math.tan(VH)); // Auto hoechstens 80 % von der Bildmitte entfernt
  return { pos: p, yaw, pitch: cl(want, -e - K, -e + K), len: l, elev: e / r };
}

let n = 0, a = 0, both = 0, min = 1e9;
for (let x = -5000; x <= 5000; x += 500) for (let y = -3950; y <= 3950; y += 494) for (const cz of [40.7, 400, 1000, 1700])
  for (let bx = -5000; bx <= 5000; bx += 1000) for (let by = -3900; by <= 3900; by += 975) for (const bz of [93, 400, 900, 1500, 1900]) {
    const c = [x, y, cz], b = [bx, by, bz];
    if (!inside(c, 30) || !inside(b, 60) || Math.hypot(x - bx, y - by) < 150) continue;
    const o = neu(c, b), cv = vis(proj(o.pos, o.yaw, o.pitch, c), .95), bv = vis(proj(o.pos, o.yaw, o.pitch, b));
    n++; if (cv) a++; if (cv && bv) both++; min = Math.min(min, o.len);
  }
console.log(`Stellungen ${n}: Auto ${(100 * a / n).toFixed(1)} %, beide ${(100 * both / n).toFixed(1)} %, kleinster Abstand ${min.toFixed(0)}`);
