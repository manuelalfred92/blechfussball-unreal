# verify_goal_net.py - prueft das erzeugte Tornetz (Arbeitstier, 25.12.2026)
import os

W = 892.755
H = 642.775
D = 880.0
TOL = 35.0

path = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'out', 'bf_goal_net.obj')
verts = []
tris = []
groups = []
with open(path, encoding='utf-8') as f:
    for line in f:
        parts = line.split()
        if not parts:
            continue
        if parts[0] == 'v':
            verts.append(tuple(float(x) for x in parts[1:4]))
        elif parts[0] == 'f':
            tris.append([int(t.split('/')[0]) - 1 for t in parts[1:]])
        elif parts[0] == 'g':
            groups.append(' '.join(parts[1:]))

print('groups:', groups, 'verts', len(verts), 'tris', len(tris))
ok = True


def check(cond, msg):
    global ok
    print(('OK  ' if cond else 'FAIL') + ' | ' + msg)
    if not cond:
        ok = False


check(all(len(t) == 3 for t in tris), 'all faces are triangles')
check(all(0 <= i < len(verts) for t in tris for i in t), 'indices within range')
xs = [v[0] for v in verts]
ys = [v[1] for v in verts]
zs = [v[2] for v in verts]
print('bbox X %.3f..%.3f  Y %.3f..%.3f  Z %.3f..%.3f' % (min(xs), max(xs), min(ys), max(ys), min(zs), max(zs)))
check(min(xs) >= -1e-6, 'no triangles behind goal line (X < 0)')
check(max(xs) <= D + TOL, 'back wall within depth + bulge (X <= %d)' % int(D + TOL))
check(max(abs(y) for y in ys) <= W + TOL, 'side walls within +-892.755 + bulge')
check(min(zs) >= -1e-6 and max(zs) <= H + TOL, 'height within 0..642.775 + bulge')
check(5000 <= len(tris) <= 15000, 'triangle count in range (5000..15000)')
print('OK' if ok else 'FAIL')
raise SystemExit(0 if ok else 1)
