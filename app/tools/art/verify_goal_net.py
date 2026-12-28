# verify_goal_net.py - prueft das erzeugte Tornetz (G3, 28.12.2026)
import os

W = 1026.66825
H = 642.775
D = 1012.0
TOL = 0.5

path = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'out', 'bf_goal_net.obj')
verts = []
uvs = []
tris = []
groups = []
with open(path, encoding='utf-8') as f:
    for line in f:
        parts = line.split()
        if not parts:
            continue
        if parts[0] == 'v':
            verts.append(tuple(float(x) for x in parts[1:4]))
        elif parts[0] == 'vt':
            uvs.append((float(parts[1]), float(parts[2])))
        elif parts[0] == 'f':
            tris.append([int(t.split('/')[0]) - 1 for t in parts[1:]])
        elif parts[0] == 'g':
            groups.append(' '.join(parts[1:]))

print('groups:', groups, 'verts', len(verts), 'vt', len(uvs), 'tris', len(tris))
ok = True


def check(cond, msg):
    global ok
    print(('OK  ' if cond else 'FAIL') + ' | ' + msg)
    if not cond:
        ok = False


check(all(len(t) == 3 for t in tris), 'all faces are triangles')
check(all(0 <= i < len(verts) for t in tris for i in t), 'indices within range')
check(len(uvs) == len(verts), 'one vt per v (same index)')
xs = [v[0] for v in verts]
ys = [v[1] for v in verts]
zs = [v[2] for v in verts]
print('bbox X %.3f..%.3f  Y %.3f..%.3f  Z %.3f..%.3f' % (min(xs), max(xs), min(ys), max(ys), min(zs), max(zs)))
check(min(xs) >= -1e-6, 'no triangles behind goal line (X < 0)')
check(max(xs) <= D + TOL, 'net within goal depth (X <= %.3f)' % D)
check(max(abs(y) for y in ys) <= W + TOL, 'net within +-GoalHalfWidth (%.5f)' % W)
check(min(zs) >= -1e-6 and max(zs) <= H + TOL, 'net within GoalHeight (%.3f)' % H)
check(2000 <= len(tris) <= 8000, 'triangle count in range (2000..8000)')
check(abs(max(xs) - D) < 0.6 and abs(max(zs) - H) < 0.6 and abs(max(abs(y) for y in ys) - W) < 0.6,
      'bulge reaches the goal cage bounds')
print('OK' if ok else 'FAIL')
raise SystemExit(0 if ok else 1)
