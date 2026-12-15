"""Build v7-inspired exoskeleton wrist grapple viewmodel parts.
Local authoring frame (arm space, cm):
  +X toward hand / crosshair, -X toward elbow
  +Y right (little finger side), -Y left (thumb / tiger-mouth side)
  +Z dorsal / back of hand side (up)
Origin at wrist center.
"""
import math, json
from pathlib import Path
import numpy as np

OUT = Path(r'D:\Common\Data\agents\temp\satisfactory-mods\concepts\v3')
OUT.mkdir(exist_ok=True)

X = np.array([1.0, 0.0, 0.0])
Y = np.array([0.0, 1.0, 0.0])
Z = np.array([0.0, 0.0, 1.0])


class Mesh:
    def __init__(self, name):
        self.name = name
        self.faces = []

    def face(self, pts, mat, normals=None):
        pts = [np.asarray(p, dtype=float) for p in pts]
        if normals is None:
            n = np.cross(pts[1] - pts[0], pts[2] - pts[0])
            for i in range(1, len(pts) - 1):
                if np.linalg.norm(n) > 1e-9:
                    break
                n = np.cross(pts[i] - pts[0], pts[i + 1] - pts[0])
            ln = np.linalg.norm(n)
            if ln < 1e-9:
                return
            n = n / ln
            normals = [n] * len(pts)
        self.faces.append((mat, pts, [np.asarray(x, float) for x in normals]))

    def convex_face(self, pts, mat, center, normals=None):
        pts = [np.asarray(p, float) for p in pts]
        n = np.cross(pts[1] - pts[0], pts[2] - pts[0])
        if np.linalg.norm(n) < 1e-9:
            for i in range(1, len(pts) - 1):
                n = np.cross(pts[i] - pts[0], pts[i + 1] - pts[0])
                if np.linalg.norm(n) > 1e-9:
                    break
        mid = sum(pts) / len(pts)
        if np.dot(n, mid - center) < 0:
            pts = list(reversed(pts))
            if normals is not None:
                normals = list(reversed(normals))
        self.face(pts, mat, normals)

    def save(self, path):
        lines = ['o %s' % self.name]
        vi = 1
        for mat, pts, normals in self.faces:
            lines.append('usemtl %s' % mat)
            for p, n in zip(pts, normals):
                lines.append('v %.4f %.4f %.4f' % (p[0], p[1], p[2]))
                lines.append('vn %.4f %.4f %.4f' % (n[0], n[1], n[2]))
            idx = list(range(vi, vi + len(pts)))
            lines.append('f ' + ' '.join('%d//%d' % (i, i) for i in idx))
            vi += len(pts)
        Path(path).write_text('\n'.join(lines) + '\n', encoding='ascii')


# Subtle edge/corner weathering: some chamfer quads and corner triangles get a close worn/grime palette
# colour (existing M_WristV4_* materials), deterministic per box so rebuilds are identical.
EDGE_WEAR = {
    'Yellow': [('YellowDark', 0.60), ('YellowBright', 0.40)],
    'YellowBright': [('Yellow', 0.55), ('YellowDark', 0.45)],
    'YellowDark': [('Yellow', 0.60), ('BlackMetal', 0.40)],
    'BlackRubber': [('BlackMetal', 1.0)],
    'BlackMetal': [('Gunmetal', 0.60), ('SteelDark', 0.40)],
    'Gunmetal': [('SteelDark', 0.50), ('Steel', 0.50)],
    'Steel': [('SteelDark', 0.55), ('SteelBright', 0.45)],
    'SteelBright': [('Steel', 0.65), ('SteelDark', 0.35)],
    'SteelDark': [('Gunmetal', 0.55), ('Steel', 0.45)],
    'WarningBlack': [('Gunmetal', 0.60), ('YellowDark', 0.40)],
    'DarkPanel': [('DarkPanelEdge', 1.0)],
    'DarkPanelEdge': [('Gunmetal', 1.0)],
    'OrangeHot': [('YellowDark', 1.0)],
}


def add_box(mesh, center, size, bevel, mat):
    import zlib
    c = np.asarray(center, float)
    h = np.asarray(size, float) / 2.0
    b = min(float(bevel), float(h.min()) * 0.45)
    axes = [X, Y, Z]
    _seed = zlib.crc32(('%.2f,%.2f,%.2f|%.2f,%.2f,%.2f|%s' % (c[0], c[1], c[2], size[0], size[1], size[2], mat)).encode())

    def edge_mat(key, chance):
        opts = EDGE_WEAR.get(mat)
        if not opts or b <= 1e-4:
            return mat
        hsh = zlib.crc32(key.encode(), _seed)
        if (hsh % 1000) >= int(chance * 1000):
            return mat
        r = ((hsh >> 10) % 1000) / 1000.0
        acc = 0.0
        for m, w in opts:
            acc += w
            if r <= acc:
                return m
        return opts[-1][0]
    for a in range(3):
        u, w = [i for i in range(3) if i != a]
        for s in (-1, 1):
            pts = []
            for su, sw in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                p = c.copy()
                p[a] += s * h[a]
                p[u] += su * (h[u] - b)
                p[w] += sw * (h[w] - b)
                pts.append(p)
            mesh.convex_face(pts, mat, c)
    for a, bax in ((0, 1), (0, 2), (1, 2)):
        cax = 3 - a - bax
        for sa in (-1, 1):
            for sb in (-1, 1):
                p1s = []; p2s = []
                for sc in (-1, 1):
                    p1 = c.copy(); p1[a] += sa * h[a]; p1[bax] += sb * (h[bax] - b); p1[cax] += sc * (h[cax] - b)
                    p2 = c.copy(); p2[a] += sa * (h[a] - b); p2[bax] += sb * h[bax]; p2[cax] += sc * (h[cax] - b)
                    p1s.append(p1); p2s.append(p2)
                # cyclic order around the chamfer rectangle (previous order was a bow-tie: half the tris faced inward)
                pts = [p1s[0], p2s[0], p2s[1], p1s[1]]
                mesh.convex_face(pts, edge_mat('E%d%d%d%d' % (a, bax, sa, sb), 0.42), c)
    for sx in (-1, 1):
        for sy in (-1, 1):
            for sz in (-1, 1):
                sg = (sx, sy, sz)
                pts = []
                for a in range(3):
                    p = c.copy()
                    for k in range(3):
                        p[k] += sg[k] * (h[k] if k == a else (h[k] - b))
                    pts.append(p)
                mesh.convex_face(pts, edge_mat('C%d%d%d' % (sx, sy, sz), 0.30), c)


def add_face_quad(mesh, p0, p1, p2, p3, mat, double=False):
    p0, p1, p2, p3 = [np.asarray(p, float) for p in (p0, p1, p2, p3)]
    n = np.cross(p1 - p0, p2 - p0)
    ln = np.linalg.norm(n)
    if ln < 1e-9:
        return
    n /= ln
    mesh.face([p0, p1, p2, p3], mat, [n] * 4)
    if double:
        mesh.face([p3, p2, p1, p0], mat, [-n] * 4)


def add_prism_xz(mesh, poly_xz, y0, y1, bevel, mat):
    pts2 = [np.array([float(x), float(z)]) for x, z in poly_xz]
    cen2 = sum(pts2) / len(pts2)
    yc = (y0 + y1) / 2.0
    solid_c = np.array([cen2[0], yc, cen2[1]])
    ylo, yhi = min(y0, y1), max(y0, y1)
    bevel = min(bevel, (yhi - ylo) * 0.35)

    def inset(p, d):
        v = p - cen2; ln = np.linalg.norm(v)
        return p if ln < 1e-6 else cen2 + v * max(0.05, 1.0 - d / ln)
    rings = [(ylo, [inset(p, bevel) for p in pts2]), (ylo + bevel, pts2),
             (yhi - bevel, pts2), (yhi, [inset(p, bevel) for p in pts2])]
    r3 = [[np.array([p[0], yv, p[1]]) for p in pp] for yv, pp in rings]
    n = len(pts2)
    mesh.convex_face(r3[0], mat, solid_c)
    mesh.convex_face(list(reversed(r3[3])), mat, solid_c)
    for k in range(3):
        for i in range(n):
            j = (i + 1) % n
            quad = [r3[k][i], r3[k][j], r3[k + 1][j], r3[k + 1][i]]
            mesh.convex_face(quad, mat, solid_c)


def add_cyl(mesh, p0, p1, r0, r1, seg, mat, cap_mat=None, smooth=True, cap0=True, cap1=True):
    p0 = np.asarray(p0, float); p1 = np.asarray(p1, float)
    ax = p1 - p0; ln = np.linalg.norm(ax)
    if ln < 1e-9:
        return
    ax /= ln
    ref = np.array([0.0, 0.0, 1.0]) if abs(ax[2]) < 0.9 else np.array([1.0, 0.0, 0.0])
    u = np.cross(ax, ref); u /= np.linalg.norm(u)
    w = np.cross(ax, u)
    rings = []
    for p, r in ((p0, r0), (p1, r1)):
        ring = []
        for i in range(seg):
            a = 2 * math.pi * i / seg
            d = math.cos(a) * u + math.sin(a) * w
            ring.append((p + d * r, d))
        rings.append(ring)
    rA, rB = rings
    for i in range(seg):
        j = (i + 1) % seg
        pts = [rA[i][0], rA[j][0], rB[j][0], rB[i][0]]
        if smooth:
            ns = [rA[i][1], rA[j][1], rB[j][1], rB[i][1]]
        else:
            nn = np.cross(pts[1] - pts[0], pts[2] - pts[0]); nn /= (np.linalg.norm(nn) or 1)
            ns = [nn] * 4
        mesh.face(pts, mat, ns)
    if cap0:
        pts = [p0] + [r[0] for r in rA]
        raw = np.cross(pts[1] - pts[0], pts[2] - pts[0])
        if np.dot(raw, -ax) < 0:
            pts = [p0] + list(reversed([r[0] for r in rA]))
        mesh.face(pts, cap_mat or mat, [-ax] * len(pts))
    if cap1:
        pts = [p1] + [r[0] for r in rB]
        raw = np.cross(pts[1] - pts[0], pts[2] - pts[0])
        if np.dot(raw, ax) < 0:
            pts = [p1] + list(reversed([r[0] for r in rB]))
        mesh.face(pts, cap_mat or mat, [ax] * len(pts))


def add_ellipsoid(mesh, center, radii, mat, seg_u=18, seg_v=10):
    c = np.asarray(center, float)
    rx, ry, rz = radii
    def pt(i, j):
        th = 2 * math.pi * i / seg_u
        ph = math.pi * j / seg_v
        d = np.array([math.cos(th) * math.sin(ph) / (rx or 1), math.sin(th) * math.sin(ph) / (ry or 1), math.cos(ph) / (rz or 1)])
        p = np.array([rx * math.cos(th) * math.sin(ph), ry * math.sin(th) * math.sin(ph), rz * math.cos(ph)])
        n = d / (np.linalg.norm(d) or 1)
        return c + p, n
    for j in range(seg_v):
        for i in range(seg_u):
            i2 = (i + 1) % seg_u
            p00, n00 = pt(i, j); p10, n10 = pt(i2, j); p11, n11 = pt(i2, j + 1); p01, n01 = pt(i, j + 1)
            if j == 0:
                mesh.face([p00, p01, p11], mat, [n00, n01, n11])
            elif j == seg_v - 1:
                mesh.face([p00, p10, p01], mat, [n00, n10, n01])
            else:
                mesh.face([p00, p10, p11, p01], mat, [n00, n10, n11, n01])


def add_tube(mesh, x0, x1, r0, r1, seg, mat, cap0=False, cap1=False, mat_inside=None):
    """Smooth elliptical tapered tube along X; r=(ry,rz)."""
    ry0, rz0 = r0; ry1, rz1 = r1
    def ring(x, ry, rz):
        out = []
        for i in range(seg):
            th = 2 * math.pi * i / seg
            p = np.array([x, ry * math.cos(th), rz * math.sin(th)])
            n = np.array([0.0, math.cos(th) / ry, math.sin(th) / rz]); n /= np.linalg.norm(n)
            out.append((p, n))
        return out
    A = ring(x0, ry0, rz0); B = ring(x1, ry1, rz1)
    for i in range(seg):
        j = (i + 1) % seg
        pts = [A[i][0], A[j][0], B[j][0], B[i][0]]
        ns = [A[i][1], A[j][1], B[j][1], B[i][1]]
        mesh.face(pts, mat, ns)
    if cap0:
        pts = [np.array([x0, 0, 0])] + [q[0] for q in A]
        raw = np.cross(pts[1] - pts[0], pts[2] - pts[0])
        if raw[0] < 0:
            pts = [pts[0]] + list(reversed(pts[1:]))
        mesh.face(pts, mat_inside or mat, [np.array([-1.0, 0, 0])] * len(pts))
    if cap1:
        pts = [np.array([x1, 0, 0])] + [q[0] for q in B]
        raw = np.cross(pts[1] - pts[0], pts[2] - pts[0])
        if raw[0] > 0:
            pts = [pts[0]] + list(reversed(pts[1:]))
        mesh.face(pts, mat_inside or mat, [np.array([1.0, 0, 0])] * len(pts))


def add_band(mesh, x0, x1, ry0, rz0, ry1, rz1, seg, mat, thick=0.18):
    """Raised ring band around forearm shell."""
    def ring(x, ry, rz, outer):
        out = []
        for i in range(seg):
            th = 2 * math.pi * i / seg
            p = np.array([x, ry * math.cos(th), rz * math.sin(th)])
            n = np.array([0.0, math.cos(th) / ry, math.sin(th) / rz]); n /= np.linalg.norm(n)
            out.append((p - n * (0 if outer else thick), n))
        return out
    O0 = ring(x0, ry0, rz0, True); O1 = ring(x1, ry1, rz1, True)
    I0 = ring(x0, ry0, rz0, False); I1 = ring(x1, ry1, rz1, False)
    for i in range(seg):
        j = (i + 1) % seg
        mesh.face([O0[i][0], O0[j][0], O1[j][0], O1[i][0]], mat, [O0[i][1], O0[j][1], O1[j][1], O1[i][1]])
        mesh.face([I0[j][0], I0[i][0], I1[i][0], I1[j][0]], mat, [-O0[j][1], -O0[i][1], -O1[i][1], -O1[j][1]])
    # side annuli at x0/x1
    for (A, B, sgn) in ((O0, I0, -1), (O1, I1, 1)):
        for i in range(seg):
            j = (i + 1) % seg
            pts = [A[i][0], A[j][0], B[j][0], B[i][0]]
            if sgn < 0:
                pts = list(reversed(pts))
            mesh.face(pts, mat, [np.array([sgn, 0.0, 0.0])] * 4)


def add_ring_flat(mesh, center, axis, r_in, r_out, thick, seg, mat_side, mat_face):
    c = np.asarray(center, float)
    ax = np.asarray(axis, float); ax /= np.linalg.norm(ax)
    ref = np.array([0.0, 0.0, 1.0]) if abs(ax[2]) < 0.9 else np.array([1.0, 0.0, 0.0])
    u = np.cross(ax, ref); u /= np.linalg.norm(u)
    w = np.cross(ax, u)
    p0 = c - ax * thick / 2.0; p1 = c + ax * thick / 2.0
    def ring(p, r):
        return [p + (math.cos(2 * math.pi * i / seg) * u + math.sin(2 * math.pi * i / seg) * w) * r for i in range(seg)]
    ro0, ro1, ri0, ri1 = ring(p0, r_out), ring(p1, r_out), ring(p0, r_in), ring(p1, r_in)
    for i in range(seg):
        j = (i + 1) % seg
        d0 = (ro0[i] - p0); d0 /= np.linalg.norm(d0)
        d1 = (ro0[j] - p0); d1 /= np.linalg.norm(d1)
        mesh.face([ro0[i], ro0[j], ro1[j], ro1[i]], mat_side, [d0, d1, d1, d0])
        mesh.face([ri0[j], ri0[i], ri1[i], ri1[j]], mat_side, [-d1, -d0, -d0, -d1])
        mesh.face([ro0[i], ri0[i], ri0[j], ro0[j]], mat_face, [-ax] * 4)
        mesh.face([ro1[j], ri1[j], ri1[i], ro1[i]], mat_face, [ax] * 4)


def knob(mesh, center, axis, radius, length, cap_side=1, mat='Cobalt'):
    c = np.asarray(center, float); ax = np.asarray(axis, float); ax /= np.linalg.norm(ax)
    p0 = c - ax * length / 2.0; p1 = c + ax * length / 2.0
    add_cyl(mesh, p0, p1, radius, radius, 16, mat, cap_mat=mat)
    # outer face inset ring + center pin
    ce = p1 if cap_side > 0 else p0
    sgn = 1 if cap_side > 0 else -1
    add_cyl(mesh, ce, ce + ax * sgn * 0.18, radius * 0.78, radius * 0.72, 16, 'Cobalt', cap_mat='Cobalt')
    add_cyl(mesh, ce + ax * sgn * 0.16, ce + ax * sgn * 0.30, radius * 0.36, radius * 0.30, 12, 'Dark', cap_mat='Dark')
    # knurl ridges
    ref = np.array([0.0, 0.0, 1.0]) if abs(ax[2]) < 0.9 else np.array([1.0, 0.0, 0.0])
    u = np.cross(ax, ref); u /= np.linalg.norm(u); w = np.cross(ax, u)
    for k in range(8):
        a = 2 * math.pi * k / 8
        d = math.cos(a) * u + math.sin(a) * w
        add_box(mesh, c + d * radius * 0.98, (0.18, 0.18, 0.18), 0.05, 'CobaltDark') if abs(ax[1]) > 0.9 else None


# =====================================================================
# ARMOR (static)
# =====================================================================
armor = Mesh('SM_WristArmorV3')

# --- dark glove / sleeve underlayer near elbow ---
add_tube(armor, -31.0, 2.2, (6.8, 5.2), (4.35, 3.45), 28, 'Dark', cap0=True, cap1=False)

# --- white matte forearm shell (covers wrist to well up the forearm) ---
def shell_r(x):
    # x in [-27, 1.2]
    k = (x + 27.0) / 28.2
    ry = 6.45 + (4.55 - 6.45) * k
    rz = 4.95 + (3.55 - 4.95) * k
    return ry, rz

add_tube(armor, -27.0, 1.2, shell_r(-27.0), shell_r(1.2), 32, 'White', cap0=False, cap1=False)
# white raised top plates with seam grooves (darker line bands)
for (xa, xb, wobble) in [(-26.6, -23.6, 0.10), (-23.0, -14.0, 0.10), (-13.6, -3.2, 0.10), (-2.8, 0.8, 0.10)]:
    rya, rza = shell_r(xa); ryb, rzb = shell_r(xb)
    add_band(armor, xa, xb, rya + wobble, rza + wobble, ryb + wobble, rzb + wobble, 32, 'White', thick=0.22)
# dark seam grooves
for xs in (-14.2, -3.6, -23.4):
    ry, rz = shell_r(xs)
    add_band(armor, xs - 0.22, xs + 0.22, ry + 0.12, rz + 0.12, ry + 0.12, rz + 0.12, 32, 'DarkGrey', thick=0.16)
# blue-grey rubber pad on top-right near wrist
add_box(armor, (-4.8, 2.9, 3.22), (4.6, 1.7, 0.45), 0.18, 'Rubber')
# white soft cuff near wrist between shell and collar
add_band(armor, 0.4, 1.65, shell_r(0.4)[0] + 0.25, shell_r(0.4)[1] + 0.25, shell_r(1.65)[0] + 0.25, shell_r(1.65)[1] + 0.25, 32, 'White', thick=0.25)

# --- rear silver locking ring near elbow end ---
add_band(armor, -27.0, -24.2, 6.72, 5.22, 6.56, 5.08, 32, 'Silver', thick=0.30)
add_band(armor, -24.2, -23.8, 6.60, 5.12, 6.56, 5.08, 32, 'SilverDark', thick=0.25)
# rear ring slots and cobalt knobs on both sides
for yy, zz in ((-2.6, 0.0), (2.6, 0.0)):
    add_box(armor, (-25.6, yy * 2.0, zz + 0.0), (1.2, 0.75, 0.28), 0.08, 'Dark')
knob(armor, (-25.8, -6.85, 0.0), (0, -1, 0), 1.15, 1.5, cap_side=1, mat='Cobalt')
knob(armor, (-25.8, 6.85, 0.0), (0, 1, 0), 1.15, 1.5, cap_side=1, mat='Cobalt')

# --- front silver exo wrist collar ---
add_band(armor, -1.4, 2.3, 5.05, 4.05, 4.85, 3.85, 32, 'Silver', thick=0.36)
add_band(armor, 2.3, 2.9, 4.72, 3.72, 4.55, 3.55, 32, 'SilverDark', thick=0.30)
add_band(armor, -2.3, -1.4, 5.10, 4.10, 5.05, 4.05, 32, 'SilverDark', thick=0.28)
# collar top slots
for yy in (-2.4, 0.0, 2.4):
    add_box(armor, (0.45, yy, 4.08), (1.9, 0.62, 0.24), 0.07, 'Dark')
# cobalt wrist knobs left/right
knob(armor, (0.6, -5.35, 0.15), (0, -1, 0), 1.22, 1.6, cap_side=1, mat='Cobalt')
knob(armor, (0.6, 5.35, 0.15), (0, 1, 0), 1.22, 1.6, cap_side=1, mat='Cobalt')
# small blue bolt heads on collar top corners
for yy in (-3.65, 3.65):
    add_cyl(armor, (-0.2, yy, 3.95), (-0.2, yy, 4.32), 0.38, 0.34, 10, 'Cobalt', cap_mat='Cobalt')

# --- silver exo top rail along forearm ---
rail_pts = []
for xseg in ((-24.0, -15.0, 4.72), (-15.0, -8.0, 4.36), (-8.0, -1.4, 4.02)):
    xa, xb, zc = xseg
    add_box(armor, ((xa + xb) / 2.0, -1.65, zc), (abs(xb - xa) - 0.35, 1.9, 0.55), 0.16, 'Silver')
    # slots on rail
    n = 3
    for k in range(n):
        xs = xa + (k + 0.5) * (xb - xa) / n
        add_box(armor, (xs, -1.65, zc + 0.26), (abs(xb - xa) / n * 0.55, 0.85, 0.13), 0.04, 'Dark')
# silver highlight strip along rail left edge
for (xa, xb, zc) in ((-24.0, -15.0, 4.72), (-15.0, -8.0, 4.36), (-8.0, -1.4, 4.02)):
    add_box(armor, ((xa + xb) / 2.0, -2.35, zc + 0.27), (abs(xb - xa) - 0.8, 0.18, 0.10), 0.03, 'SilverBright')

# --- dark rounded-square reel panel on dorsal/top surface ---
PANEL_C = np.array([-7.5, -1.2, 4.32])
add_box(armor, PANEL_C, (9.0, 6.4, 0.62), 0.55, 'Dark')
add_box(armor, PANEL_C + np.array([0, 0, 0.26]), (8.2, 5.6, 0.30), 0.42, 'DarkPanel')
# panel inner rim (silver thin border strips) - top edge highlight strips
add_box(armor, PANEL_C + np.array([0, 0, 0.44]), (7.4, 0.22, 0.16), 0.05, 'DarkPanelEdge')
add_box(armor, PANEL_C + np.array([0, 5.5 * 0 - 2.6, 0.44]), (7.4, 0.18, 0.16), 0.05, 'DarkPanelEdge')
# tiny yellow label bars panel corner
for k in range(3):
    add_box(armor, PANEL_C + np.array([-3.2 + k * 0.12, -2.45 + k * 0.34, 0.46]), (1.35 - k * 0.22, 0.12, 0.12), 0.02, 'Yellow')
# small red triangle indicator near panel corner
add_prism_xz(armor, [(-36.0 + 0.0, 0)], 0, 1, 0.1, 'Red') if False else None
add_box(armor, PANEL_C + np.array([3.25, 2.35, 0.47]), (0.75, 0.42, 0.12), 0.05, 'Red')
# small red cable/link from panel to front collar (on top-right)
add_cyl(armor, (-2.9, 1.8, 3.72), (-1.1, 2.35, 3.56), 0.28, 0.28, 10, 'Red', cap_mat='Red')
add_cyl(armor, (-4.2, 1.55, 3.84), (-2.9, 1.8, 3.72), 0.28, 0.28, 10, 'Red', cap_mat='Red')
# clamp bracket at panel front
add_box(armor, (-2.35, 1.65, 3.82), (1.1, 1.25, 0.42), 0.1, 'Silver')

# --- side-slung claw emitter housing on front-left / camera-facing side of wrist ---
CLAW_MOUTH = np.array([5.15, -5.65, 1.05])
add_box(armor, (0.9, -4.9, 0.9), (2.4, 2.0, 1.7), 0.35, 'Silver')
add_box(armor, (2.9, -5.55, 1.0), (4.4, 2.2, 2.05), 0.40, 'Silver')
add_box(armor, (2.6, -5.55, 2.06), (3.1, 1.5, 0.38), 0.14, 'SilverBright')
add_box(armor, (1.9, -5.55, 1.0), (0.75, 1.35, 1.15), 0.18, 'Cobalt')
add_box(armor, (4.35, -5.65, 0.34), (0.55, 1.5, 0.55), 0.14, 'Orange')
add_cyl(armor, (4.55, -5.65, 0.20), (5.05, -5.65, 0.20), 0.42, 0.36, 12, 'Orange', cap_mat='Orange')

# =====================================================================
# HAND (white glove, palm down, back up, gripping dual rods)
# =====================================================================
# wrist glove connector
add_tube(armor, 2.3, 4.1, (4.25, 3.15), (3.95, 2.55), 24, 'Glove')
# palm (top back of hand slightly domed)
add_box(armor, (6.35, -0.15, 0.05), (6.2, 7.3, 2.15), 0.55, 'Glove')
add_ellipsoid(armor, (6.1, -0.15, 0.62), (2.75, 3.45, 0.95), 'Glove', 18, 8)
# blue-grey rubber pad on back of hand
add_box(armor, (6.3, -0.15, 1.32), (2.6, 3.3, 0.32), 0.22, 'Rubber')
# palm heel pad
add_box(armor, (4.8, -0.15, -1.12), (2.4, 5.6, 0.42), 0.2, 'Rubber')

# --- grip rods along Y between palm and fingers ---
ROD_X = [10.85, 12.45]
ROD_Z = -1.05
for i, rx in enumerate(ROD_X):
    mat = 'Silver' if i == 0 else 'SilverBright'
    add_cyl(armor, (rx, -5.5, ROD_Z), (rx, 5.1, ROD_Z), 0.42, 0.42, 14, mat, cap_mat=mat)
    # left end caps (cobalt / orange)
    add_cyl(armor, (rx, -5.95, ROD_Z), (rx, -5.45, ROD_Z), 0.60, 0.60, 16, 'Cobalt' if i == 0 else 'Orange', cap_mat='Cobalt' if i == 0 else 'Orange')
    add_cyl(armor, (rx, -6.13, ROD_Z), (rx, -5.93, ROD_Z), 0.26, 0.24, 12, 'Dark', cap_mat='Dark')
    # right end caps
    add_cyl(armor, (rx, 5.08, ROD_Z), (rx, 5.45, ROD_Z), 0.52, 0.52, 16, 'SilverDark' if i == 0 else 'Cobalt', cap_mat='SilverDark' if i == 0 else 'Cobalt')
# spring coil detail on front rod right side (stacked collars)
for k in range(6):
    yy = 2.65 + k * 0.32
    add_cyl(armor, (ROD_X[0], yy, ROD_Z), (ROD_X[0], yy + 0.14, ROD_Z), 0.58, 0.58, 14, 'SilverBright' if k % 2 == 0 else 'SilverDark', cap_mat='SilverDark')

# --- four fingers curling over and around both rods ---
finger_y = [-2.75, -0.92, 0.92, 2.70]
finger_r = [0.82, 0.88, 0.84, 0.72]
for fi, (fy, fr) in enumerate(zip(finger_y, finger_r)):
    pts = [
        np.array([8.85, fy, 0.55]),       # knuckle
        np.array([10.35, fy, 0.95]),      # over back of hand / over rods
        np.array([12.55, fy, 0.72]),      # over front of rods
        np.array([13.95, fy, -0.35]),     # around front of front rod
        np.array([13.45, fy, -1.55]),     # under rod
        np.array([11.55, fy, -1.95]),     # tucked tip toward palm
    ]
    rads = [fr * 1.05, fr * 1.0, fr * 0.97, fr * 0.92, fr * 0.85, fr * 0.76]
    mats_seg = ['Glove', 'Glove', 'Glove', 'Glove', 'Glove']
    for k in range(len(pts) - 1):
        add_cyl(armor, pts[k], pts[k + 1], rads[k], rads[k + 1], 14, mats_seg[k], cap_mat='Glove', smooth=True)
        add_ellipsoid(armor, pts[k + 1], (rads[k + 1],) * 3, 'Glove', 12, 6)
    add_ellipsoid(armor, pts[0], (fr * 1.08,) * 3, 'Glove', 12, 6)
    # blue-grey rubber knuckle band on proximal segment
    km = pts[1] * 0.35 + pts[2] * 0.65 + np.array([0, 0, 0.55])
    add_ellipsoid(armor, km, (0.85, fr * 0.82, 0.38), 'Rubber', 12, 6)
    # cobalt round knuckle pad on top of knuckle area (visible blue circles like reference)
    pad_c = np.array([9.75, fy, 1.72])
    add_ellipsoid(armor, pad_c, (0.72, fr * 0.94, 0.30), 'Cobalt', 16, 8)
    add_ellipsoid(armor, pad_c + np.array([-0.05, -0.12, 0.22]), (0.28, fr * 0.32, 0.10), 'CobaltBright', 12, 6)

# --- thumb on left/medial side; tiger mouth opens toward +X, back of hand up ---
th = [
    (np.array([3.3, -3.65, -0.25]), 1.15),
    (np.array([5.7, -4.95, -0.55]), 1.02),
    (np.array([8.3, -4.85, -1.25]), 0.92),
    (np.array([10.25, -3.65, -1.85]), 0.80),
]
for k in range(len(th) - 1):
    p0, r0 = th[k]; p1, r1 = th[k + 1]
    add_cyl(armor, p0, p1, r0, r1, 14, 'Glove', cap_mat='Glove')
    add_ellipsoid(armor, p1, (r1,) * 3, 'Glove', 12, 6)
add_ellipsoid(armor, th[0][0], (1.2, 1.2, 1.2), 'Glove', 12, 6)
# rubber pad on thumb
add_ellipsoid(armor, (6.3, -4.75, 0.25), (1.15, 0.62, 0.34), 'Rubber', 12, 6)

# --- silver exoskeleton hand frame: side rails + front knuckle bar + blue pivots ---
# left / right rails from wrist collar to knuckle bar
for side in (-1, 1):
    yc = side * 4.55
    # main rail along X
    add_box(armor, (6.05, yc, 0.30), (7.7, 0.78, 1.35), 0.22, 'Silver')
    # top bright strip
    add_box(armor, (6.05, yc, 0.99), (7.1, 0.36, 0.16), 0.05, 'SilverBright')
    # slots
    for xs in (3.9, 5.6, 7.3):
        add_box(armor, (xs, yc, 0.99), (0.95, 0.42, 0.12), 0.04, 'Dark')
    # front knuckle hinge blue knob
    knob(armor, (9.3, yc, 0.55), (0, side, 0), 0.92, 1.25, cap_side=1, mat='Cobalt')
    # wrist hinge blue knob connecting to collar
    knob(armor, (2.55, yc, 0.45), (0, side, 0), 0.98, 1.25, cap_side=1, mat='Cobalt')
# front finger bar / knuckle guard
add_box(armor, (9.15, 0.0, 1.25), (1.25, 9.5, 0.72), 0.24, 'Silver')
add_box(armor, (9.15, 0.0, 1.66), (0.55, 8.9, 0.20), 0.06, 'SilverBright')
for yy in (-3.4, -1.2, 1.2, 3.4):
    add_box(armor, (8.65, yy, 1.58), (0.55, 0.62, 0.16), 0.04, 'Dark')
# small top arch connecting rails over back of hand at wrist junction
add_box(armor, (2.8, 0.0, 1.35), (1.0, 8.7, 0.55), 0.2, 'Silver')

# --- red spring-link along left rail between wrist & front cobalt knobs ---
red_pts = [
    np.array([2.65, -4.92, 1.18]),
    np.array([4.1, -5.12, 1.38]),
    np.array([5.85, -4.98, 1.30]),
    np.array([7.55, -5.16, 1.36]),
    np.array([9.15, -4.94, 1.18]),
]
for k in range(len(red_pts) - 1):
    add_cyl(armor, red_pts[k], red_pts[k + 1], 0.34, 0.34, 12, 'Red', cap_mat='Red')
    add_ellipsoid(armor, red_pts[k + 1], (0.34, 0.34, 0.34), 'Red', 10, 5)
# silver collar in middle of red link
add_cyl(armor, (5.7, -5.1, 1.33), (6.25, -5.1, 1.34), 0.52, 0.52, 14, 'Silver', cap_mat='Silver')
# smaller red link on right rail for symmetry hint
rd2 = [(2.65, 4.9, 1.05), (5.8, 4.98, 1.16), (9.1, 4.92, 1.05)]
for k in range(len(rd2) - 1):
    add_cyl(armor, rd2[k], rd2[k + 1], 0.26, 0.26, 10, 'Red', cap_mat='Red')
# small top lever with cobalt pivot + orange tip along left/top near front
add_cyl(armor, (9.0, -3.65, 1.98), (8.25, -3.65, 2.15), 0.34, 0.34, 12, 'Silver', cap_mat='Silver')
add_cyl(armor, (8.25, -3.65, 2.15), (6.2, -3.35, 2.25), 0.22, 0.18, 10, 'SilverBright', cap_mat='SilverBright')
add_ellipsoid(armor, (9.08, -3.65, 1.98), (0.46, 0.46, 0.34), 'Cobalt', 14, 8)
add_ellipsoid(armor, (6.15, -3.35, 2.25), (0.30, 0.30, 0.26), 'Orange', 12, 6)

# save
armor_path = OUT / 'SM_WristArmorV3.obj'
armor.save(armor_path)

# =====================================================================
# REEL (separate rotating part, axis +Z, centered at origin)
# =====================================================================
reel = Mesh('SM_WristReelV3')
# base disc
add_cyl(reel, (0, 0, -0.25), (0, 0, 0.12), 2.30, 2.30, 28, 'Dark', cap_mat='DarkPanel')
# outer silver rim
add_ring_flat(reel, (0, 0, 0.12), (0, 0, 1), 2.25, 2.72, 0.34, 32, 'Silver', 'Silver')
add_ring_flat(reel, (0, 0, 0.30), (0, 0, 1), 2.25, 2.48, 0.12, 32, 'SilverBright', 'SilverBright')
# wound cable rings
for (ri, ro, zc, mat) in [(1.88, 2.18, 0.22, 'Cable'), (1.55, 1.86, 0.24, 'Steel'), (1.24, 1.53, 0.26, 'Cable'), (0.94, 1.22, 0.28, 'Steel')]:
    add_ring_flat(reel, (0, 0, zc), (0, 0, 1), ri, ro, 0.18, 28, mat, mat)
# inner dark plate
add_cyl(reel, (0, 0, 0.26), (0, 0, 0.34), 0.92, 0.92, 24, 'DarkPanel', cap_mat='DarkPanel')
# orange index marker radial bar from hub to rim
A0 = math.radians(58)
dirv = np.array([math.cos(A0), math.sin(A0), 0.0])
tang = np.array([-math.sin(A0), math.cos(A0), 0.0])
c0 = dirv * 1.25 + np.array([0, 0, 0.45])
# quad box oriented radially; use prism_xz? simpler custom box via add_face strips using capped cylinder? Build explicit thin box with orientation
def oriented_bar(mesh, center, axis_u, axis_v, axis_w, hs, mat):
    c = np.asarray(center, float); u = np.asarray(axis_u, float); v = np.asarray(axis_v, float); w = np.asarray(axis_w, float)
    hs = np.asarray(hs, float)
    def P(su, sv, sw): return c + u * su * hs[0] + v * sv * hs[1] + w * sw * hs[2]
    for sw in (-1, 1):
        pts = [P(-1, -1, sw), P(1, -1, sw), P(1, 1, sw), P(-1, 1, sw)]
        if sw < 0: pts = list(reversed(pts))
        mesh.face(pts, mat, [w * sw] * 4)
    for sv in (-1, 1):
        pts = [P(-1, sv, -1), P(1, sv, -1), P(1, sv, 1), P(-1, sv, 1)]
        if sv < 0: pts = list(reversed(pts))
        mesh.face(pts, mat, [v * sv] * 4)
    for su in (-1, 1):
        pts = [P(su, -1, -1), P(su, 1, -1), P(su, 1, 1), P(su, -1, 1)]
        if su < 0: pts = list(reversed(pts))
        mesh.face(pts, mat, [u * su] * 4)

oriented_bar(reel, dirv * 1.38 + np.array([0, 0, 0.44]), dirv, tang, Z, (0.72, 0.16, 0.10), 'Orange')
# rim dots
for ang in (160, 278):
    a = math.radians(ang)
    dd = np.array([math.cos(a), math.sin(a), 0])
    add_ellipsoid(reel, dd * 2.37 + np.array([0, 0, 0.36]), (0.13, 0.13, 0.09), 'SilverBright', 10, 5)
# orange hub
add_cyl(reel, (0, 0, 0.30), (0, 0, 0.70), 0.66, 0.60, 22, 'Orange', cap_mat='Orange', smooth=True)
add_ring_flat(reel, (0, 0, 0.72), (0, 0, 1), 0.44, 0.56, 0.10, 20, 'SilverBright', 'SilverBright')
add_cyl(reel, (0, 0, 0.66), (0, 0, 0.86), 0.26, 0.22, 14, 'Orange', cap_mat='OrangeBright')
reel.save(OUT / 'SM_WristReelV3.obj')

# =====================================================================
# PETALS (hinge at origin, extend +X, slightly curved downward)
# =====================================================================
def make_petal(name):
    m = Mesh(name)
    # cross sections along X: (x, half_y, half_z, z_center, mat)
    sections = [
        (0.0, 0.34, 0.26, 0.02),
        (0.9, 0.52, 0.38, -0.02),
        (2.1, 0.56, 0.40, -0.10),
        (3.6, 0.50, 0.35, -0.22),
        (4.7, 0.42, 0.29, -0.32),
        (5.9, 0.32, 0.22, -0.44),
        (7.15, 0.10, 0.10, -0.58),
        (7.9, 0.01, 0.02, -0.66),
    ]
    def ring(sec):
        x, hy, hz, zc = sec
        pts = []
        # octagon cross-section
        for (sy, sz) in [(-0.55, 1), (0.55, 1), (1, 0.35), (1, -0.35), (0.55, -1), (-0.55, -1), (-1, -0.35), (-1, 0.35)]:
            pts.append(np.array([x, sy * hy, zc + sz * hz]))
        return pts
    rings = [ring(s) for s in sections]
    for k in range(len(rings) - 1):
        A, B = rings[k], rings[k + 1]
        xm = (sections[k][0] + sections[k + 1][0]) / 2.0
        mat = 'Steel' if xm < 4.6 else ('Orange' if xm < 7.0 else 'OrangeBright')
        if xm < 1.6:
            mat = 'SteelDark'
        for i in range(8):
            j = (i + 1) % 8
            quad = [A[i], A[j], B[j], B[i]]
            # orient outward
            cen = sum(quad) / 4.0
            axis_c = np.array([xm, 0.0, sections[k][3] - 0.2])
            n = np.cross(quad[1] - quad[0], quad[2] - quad[0])
            if np.dot(n, cen - axis_c) < 0:
                quad = list(reversed(quad))
            m.face(quad, mat)
    # base and tip caps
    def cap(ringpts, mat, n):
        pts = list(ringpts)
        raw = np.cross(pts[1] - pts[0], pts[2] - pts[0])
        if np.dot(raw, n) < 0:
            pts = list(reversed(pts))
        m.face(pts, mat, [n] * len(pts))
    cap(rings[0], 'SteelDark', np.array([-1.0, 0, 0]))
    cap(rings[-1], 'OrangeBright', np.array([1.0, 0, 0]))
    # top ridge orange line / steel highlight
    for k in range(0, 4):
        A, B = rings[k], rings[k + 1]
        zc_a = sections[k][3] + sections[k][2] + 0.03
        zc_b = sections[k + 1][3] + sections[k + 1][2] + 0.03
        p0 = np.array([sections[k][0], -0.10, zc_a]); p1 = np.array([sections[k][0], 0.10, zc_a])
        p2 = np.array([sections[k + 1][0], 0.08, zc_b]); p3 = np.array([sections[k + 1][0], -0.08, zc_b])
        add_face_quad(m, p0, p1, p2, p3, 'Orange' if k >= 2 else 'SilverBright')
    # hinge cylinder along Z at origin
    add_cyl(m, (0, 0, -0.42), (0, 0, 0.42), 0.30, 0.30, 12, 'Cobalt', cap_mat='Cobalt')
    return m

for idx in range(3):
    make_petal('SM_WristPetal%d' % (idx + 1)).save(OUT / ('SM_WristPetal%d.obj' % (idx + 1)))

# metadata / camera placement for C++
W = np.array([30.0, 7.0, -9.5])  # wrist center in camera local (x fwd, y right, z up)
H = np.array([42.0, 2.5, -6.5])  # hand target along arm axis
d = H - W; d /= np.linalg.norm(d)
cam_dir = -W / np.linalg.norm(W)
dz = cam_dir - np.dot(cam_dir, d) * d; dz /= np.linalg.norm(dz)
dy = np.cross(dz, d); dy /= np.linalg.norm(dy)
meta = {
    'wrist_cam': [float(v) for v in W],
    'axis_x': [float(v) for v in d],
    'axis_y': [float(v) for v in dy],
    'axis_z': [float(v) for v in dz],
    'reel_local': [float(v) for v in (PANEL_C + np.array([0, 0, 0.48]))],
    'claw_mouth_local': [float(v) for v in CLAW_MOUTH],
    'claw_pivot_local': [float(v) for v in (CLAW_MOUTH + np.array([0.0, 0.0, 0.0]))],
    'faces': {'armor': len(armor.faces), 'reel': len(reel.faces)},
}
(OUT / 'meta.json').write_text(json.dumps(meta, indent=2))
print('saved v3:', meta['faces'], 'axis_x', np.round(d, 4), 'axis_y', np.round(dy, 4), 'axis_z', np.round(dz, 4))
