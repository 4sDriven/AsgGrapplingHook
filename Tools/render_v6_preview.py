"""Render current v6 OBJs with v5 pose (+ glove bone proxy) for coverage check."""
import json, math, sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw
sys.path.insert(0, r'D:\Common\Data\agents\temp\satisfactory-mods\concepts')
import solve_pose as sp

V4 = Path(r'D:\Common\Data\agents\temp\satisfactory-mods\concepts\v4')
META = json.loads((V4 / 'meta_v6.json').read_text())
POSE = json.loads((V4 / 'pose.json').read_text())
DUMP = json.loads((V4 / 'skeleton_dump.json').read_text())
IDLE = DUMP['idle_pose']
CAM = sp.CAM
ARM0 = np.array([-13.107802, 29.5, 160.5])

MATS = {
    'Yellow': ((0.82, 0.36, 0.015), 0.25, 0.42), 'YellowBright': ((0.98, 0.52, 0.04), 0.20, 0.35),
    'YellowDark': ((0.45, 0.20, 0.01), 0.2, 0.5), 'BlackRubber': ((0.018, 0.02, 0.024), 0.0, 0.72),
    'BlackMetal': ((0.035, 0.04, 0.048), 0.6, 0.45), 'Gunmetal': ((0.16, 0.19, 0.22), 0.85, 0.35),
    'Steel': ((0.42, 0.47, 0.51), 0.9, 0.32), 'SteelBright': ((0.68, 0.73, 0.77), 0.95, 0.22),
    'SteelDark': ((0.2, 0.24, 0.27), 0.85, 0.38), 'DarkPanel': ((0.018, 0.024, 0.034), 0.35, 0.3),
    'DarkPanelEdge': ((0.12, 0.15, 0.18), 0.6, 0.35), 'Cable': ((0.07, 0.08, 0.09), 0.4, 0.5),
    'CableLight': ((0.20, 0.22, 0.24), 0.5, 0.45), 'WarningBlack': ((0.01, 0.01, 0.012), 0.1, 0.5),
    'OrangeHot': ((1.0, 0.5, 0.08), 0.3, 0.35),
    'Glove': ((0.55, 0.36, 0.16), 0.0, 0.8),
}
# proxy glove color
GLOVE = 'Glove'


def Rstd(q):
    x, y, z, w = q
    return np.array([
        [1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
        [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
        [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def load_obj(path):
    verts = []; tris = []; cur = 'DarkPanel'
    for line in Path(path).read_text().splitlines():
        if line.startswith('usemtl'):
            cur = line.split()[1]
        elif line.startswith('v '):
            verts.append([float(x) for x in line.split()[1:4]])
        elif line.startswith('f '):
            idx = [int(tok.split('//')[0]) - 1 for tok in line.split()[1:]]
            for k in range(1, len(idx) - 1):
                tris.append((cur, np.array([verts[idx[0]], verts[idx[k]], verts[idx[k + 1]]], float)))
    return tris


def fk_pose():
    P = ARM0.copy(); R = np.eye(3)
    chain = [(np.zeros(3), np.array([0, 0, 0, 1.0])), (np.zeros(3), np.array([0, 0, 0, 1.0])),
             (np.zeros(3), np.array([0, 0, 0, 1.0])), (np.array([-13.107802, 0, 0]), np.array(POSE['q_upper'])),
             (np.array([-25.887016, 0, 0]), np.array(POSE['q_lower'])), (np.array([-27.641556, 0, 0]), np.array(POSE['q_hand']))]
    out = []
    for t, q in chain:
        P = P + R @ t; R = R @ Rstd(q); out.append((P.copy(), R.copy()))
    return out


F = fk_pose()
E, R_low = F[4]
W, R_hand = F[5]
R180 = np.diag([-1.0, 1.0, -1.0])
R_auth_f = R_low @ R180
R_auth_h = R_hand @ R180
desired = np.array(POSE['settings']['wrist_screen'], float)
wrist_orig = sp.mesh_to_char_point(W) - CAM
delta = desired - wrist_orig


def to_cam(p_mesh):
    return sp.mesh_to_char_point(p_mesh) - CAM + delta


def rot_x(a):
    c, s = math.cos(a), math.sin(a)
    return lambda p: np.array([p[0], c * p[1] - s * p[2], s * p[1] + c * p[2]])


def rot_y(a):
    c, s = math.cos(a), math.sin(a)
    return lambda p: np.array([c * p[0] + s * p[2], p[1], -s * p[0] + c * p[2]])


def hand_local_joints():
    out = {}
    for f in ['thumb', 'index', 'middle', 'ring', 'pinky']:
        pos = np.zeros(3); R = np.eye(3); pts = []
        for i in (1, 2, 3):
            b = f + '_0%d_r' % i
            t = np.array(IDLE[b]['t']); q = np.array(POSE['bones'][b])
            pos = pos + R @ t; R = R @ Rstd(q); pts.append(pos.copy())
        out[f] = pts
    return out


def build_scene(open_deg=-2.0, spin_deg=0.0, prox=False):
    tris = []
    def add_mesh(fn, origin, R_auth, local_fn=None):
        for mat, tri in load_obj(V4 / fn):
            pts = []
            for p in tri:
                q = np.asarray(p, float)
                if local_fn is not None:
                    q = local_fn(q)
                pts.append(to_cam(origin + R_auth @ q))
            tris.append((mat, np.array(pts)))
    add_mesh('SM_WristForearmV4.obj', W, R_auth_f)
    add_mesh('SM_WristHandV4.obj', W, R_auth_h)
    rl = np.array(META['reel_local'])
    spin = math.radians(spin_deg)
    c, s = math.cos(spin), math.sin(spin)
    add_mesh('SM_WristReelV4.obj', W, R_auth_f, lambda p: np.array([c * p[0] - s * p[1], s * p[0] + c * p[1], p[2]]) + rl)
    pivots = [np.array(p) for p in META['petal_pivots_local']]
    rolls = [0.0, -22.0, 22.0]
    for i in range(3):
        roll = math.radians(rolls[i]); pr = math.radians(open_deg)
        def tf(p, pv=pivots[i], roll=roll, pr=pr):
            q = rot_y(-pr)(p); q = rot_x(roll)(q); return q + pv
        add_mesh('SM_WristPetal%d.obj' % (i + 1), W, R_auth_f, tf)
    if prox:
        # coarse glove proxy: palm box + finger segments following posed bones
        A = {f: [np.array([-p[0], p[1], -p[2]]) for p in pts] for f, pts in hand_local_joints().items()}
        def add_box_auth(c, size):
            cx, cy, cz = c; sx, sy, sz = [v / 2 for v in size]
            corners = [np.array([cx + dx * sx, cy + dy * sy, cz + dz * sz]) for dx in (-1, 1) for dy in (-1, 1) for dz in (-1, 1)]
            faces = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
            for f in faces:
                tris.append((GLOVE, np.array([to_cam(W + R_auth_h @ corners[i]) for i in f])))
        # palm box roughly from wrist x0 to knuckles x~10.5, width 8.6, thickness 3.2
        add_box_auth((5.3, 0.0, -0.25), (10.6, 8.8, 2.6))
        # fingers as tapered boxes along bone segments
        for f, pts in A.items():
            for j in range(len(pts) - 1):
                p0 = pts[j]; p1 = pts[j + 1]
                d = p1 - p0; L = np.linalg.norm(d)
                if L < 1e-4:
                    continue
                c = (p1 + p0) / 2.0
                rad = 0.95 if f != 'thumb' else 1.15
                add_box_auth(c, (L * 1.02, rad * 1.7, rad * 1.7))
    return tris


def render(tris, width=1600, height=900):
    img = np.zeros((height, width, 3), np.float32)
    for y in range(height):
        k = y / height
        if y < height * 0.55:
            kk = y / (height * 0.55)
            img[y, :, :] = np.array((24, 34, 46)) * (1 - kk) + np.array((108, 130, 144)) * kk
        else:
            kk = (y - height * 0.55) / (height * 0.45)
            img[y, :, :] = np.array((88, 82, 72)) * (1 - kk) + np.array((58, 54, 48)) * kk
    img /= 255.0
    zbuf = np.full((height, width), 1e9, np.float32)
    focal = width / 2.0
    light1 = np.array([-0.35, 0.3, 0.9]); light1 /= np.linalg.norm(light1)
    light2 = np.array([0.55, -0.55, 0.35]); light2 /= np.linalg.norm(light2)
    light3 = np.array([0.25, 0.2, -0.8]); light3 /= np.linalg.norm(light3)
    for mat, tri in tris:
        n = np.cross(tri[1] - tri[0], tri[2] - tri[0]); ln = np.linalg.norm(n)
        if ln < 1e-10: continue
        n /= ln
        center = tri.mean(axis=0)
        # double-sided for proxy boxes
        flip = np.dot(n, -center) <= 0
        if flip and mat != GLOVE: continue
        if flip: n = -n
        zc = tri[:, 0]
        if np.any(zc <= 0.5): continue
        sx = width / 2.0 + focal * tri[:, 1] / zc
        sy = height / 2.0 - focal * tri[:, 2] / zc
        if isinstance(mat, tuple):
            base, metal, rough = mat, 0.1, 0.5
        else:
            base, metal, rough = MATS.get(mat, ((0.5, 0.5, 0.5), 0.5, 0.5))
        base = np.array(base)
        vdir = -center / np.linalg.norm(center)
        diff = max(0.0, np.dot(n, light1)) * 0.78 + max(0.0, np.dot(n, light2)) * 0.32 + max(0.0, np.dot(n, light3)) * 0.12 + max(0.0, np.dot(n, vdir)) * 0.10
        halfv = light1 + vdir; halfv /= np.linalg.norm(halfv)
        spec = max(0.0, np.dot(n, halfv)) ** (10 + 70 * (1 - rough)) * (0.15 + metal * 0.75)
        amb = 0.22 + 0.10 * (0.5 + 0.5 * n[2])
        col = base * (amb + diff * (0.55 + 0.45 * (1 - metal))) + np.array([1.0, 0.97, 0.92]) * spec * 0.7
        col = np.clip(col, 0, 1) ** (1 / 2.2)
        x0 = max(int(math.floor(sx.min())), 0); x1 = min(int(math.ceil(sx.max())), width - 1)
        y0 = max(int(math.floor(sy.min())), 0); y1 = min(int(math.ceil(sy.max())), height - 1)
        if x1 < x0 or y1 < y0: continue
        Xg, Yg = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        den = (sy[1] - sy[2]) * (sx[0] - sx[2]) + (sx[2] - sx[1]) * (sy[0] - sy[2])
        if abs(den) < 1e-9: continue
        a = ((sy[1] - sy[2]) * (Xg - sx[2]) + (sx[2] - sx[1]) * (Yg - sy[2])) / den
        b = ((sy[2] - sy[0]) * (Xg - sx[2]) + (sx[0] - sx[2]) * (Yg - sy[2])) / den
        c = 1 - a - b
        inside = (a >= -1e-4) & (b >= -1e-4) & (c >= -1e-4)
        if not inside.any(): continue
        iz = a / zc[0] + b / zc[1] + c / zc[2]
        z = 1.0 / np.maximum(iz, 1e-9)
        sub = zbuf[y0:y1 + 1, x0:x1 + 1]
        mask = inside & (z < sub)
        if not mask.any(): continue
        sub[mask] = z[mask]
        img[y0:y1 + 1, x0:x1 + 1][mask] = col
    im = Image.fromarray((np.clip(img, 0, 1) * 255).astype(np.uint8))
    d = ImageDraw.Draw(im)
    cx, cy = width // 2, height // 2
    d.ellipse([cx - 17, cy - 17, cx + 17, cy + 17], outline=(240, 246, 250), width=3)
    d.ellipse([cx - 9, cy - 9, cx + 9, cy + 9], outline=(90, 170, 230), width=2)
    return im


if __name__ == '__main__':
    tris = build_scene(prox=True)
    im = render(tris)
    im.save(V4 / 'preview_v6_glove_proxy.png')
    tris2 = build_scene(prox=False)
    render(tris2).save(V4 / 'preview_v6.png')
    # crop zoom on lower-right model area
    im.crop((700, 430, 1600, 900)).resize((1350, 705)).save(V4 / 'preview_v6_zoom.png')
    print('saved v6 preview')
