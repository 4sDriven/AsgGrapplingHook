"""Build detailed v6 wrist viewmodel (same part names/dimensions as v4 so pose/muzzle/pivots stay aligned):
  - round parts genuinely round (48/40 segments, smooth torus/helix)
  - angular parts beveled/chamfered, layered plates with thickness/depth (no flat sticker panels)
  - winch reel partially occluded by a C-shaped guard + clamps, spoked/lugged drum still readable while spinning
  - worn screws (slotted heads, washers), subtle edge wear/chips, Zapper-level aging
"""
import math, json
from pathlib import Path
import numpy as np

_v3 = Path(r'D:\Common\Data\agents\temp\satisfactory-mods\concepts\build_wrist_v3.py')
if not _v3.exists():
    _v3 = Path(__file__).with_name('build_wrist_v3.py')
_src = _v3.read_text(encoding='utf-8')
_prefix = _src.split('# =====================================================================\n# ARMOR (static)')[0]
_g = {'__file__': str(_v3)}
exec(compile(_prefix, 'v3_helpers', 'exec'), _g)
Mesh = _g['Mesh']; add_box = _g['add_box']; add_cyl = _g['add_cyl']; add_ellipsoid = _g['add_ellipsoid']
add_tube = _g['add_tube']; add_band = _g['add_band']; add_ring_flat = _g['add_ring_flat']
add_face_quad = _g['add_face_quad']; add_prism_xz = _g['add_prism_xz']

OUT = Path(r'D:\Common\Data\agents\temp\satisfactory-mods\concepts\v4')
X = np.array([1.0, 0.0, 0.0]); Y = np.array([0.0, 1.0, 0.0]); Z = np.array([0.0, 0.0, 1.0])


def norm(v):
    v = np.asarray(v, float)
    n = np.linalg.norm(v)
    return v / n if n > 1e-9 else v


# ---------------------------------------------------------------------
# helpers
# ---------------------------------------------------------------------
def add_obox(mesh, center, u, v, w, h, mat):
    """Oriented bevel-less box; h = half sizes along u,v,w; faces oriented via center."""
    c = np.asarray(center, float); u = norm(u); v = norm(v); w = norm(w)
    def P(a, b, cc):
        return c + u * (a * h[0]) + v * (b * h[1]) + w * (cc * h[2])
    quads = []
    for s in (-1, 1):
        quads.append([P(s, -1, -1), P(s, 1, -1), P(s, 1, 1), P(s, -1, 1)])
        quads.append([P(-1, s, -1), P(1, s, -1), P(1, s, 1), P(-1, s, 1)])
        quads.append([P(-1, -1, s), P(1, -1, s), P(1, 1, s), P(-1, 1, s)])
    for q in quads:
        mesh.convex_face(q, mat, c)


def add_torus_z(mesh, center, R, r, mat, seg_major=48, seg_minor=12):
    c = np.asarray(center, float)
    for i in range(seg_major):
        a0 = 2 * math.pi * i / seg_major; a1 = 2 * math.pi * (i + 1) / seg_major
        e0 = np.array([math.cos(a0), math.sin(a0), 0.0]); e1 = np.array([math.cos(a1), math.sin(a1), 0.0])
        for j in range(seg_minor):
            b0 = 2 * math.pi * j / seg_minor; b1 = 2 * math.pi * (j + 1) / seg_minor
            def P(e, b):
                return c + (R + r * math.cos(b)) * e + Z * (r * math.sin(b))
            pts = [P(e0, b0), P(e1, b0), P(e1, b1), P(e0, b1)]
            tube_c = c + R * (e0 + e1) * 0.5
            mesh.convex_face(pts, mat, tube_c)


def add_torus_x(mesh, center, R, r, mat, seg_major=40, seg_minor=10):
    c = np.asarray(center, float)
    for i in range(seg_major):
        a0 = 2 * math.pi * i / seg_major; a1 = 2 * math.pi * (i + 1) / seg_major
        e0 = np.array([0.0, math.cos(a0), math.sin(a0)]); e1 = np.array([0.0, math.cos(a1), math.sin(a1)])
        for j in range(seg_minor):
            b0 = 2 * math.pi * j / seg_minor; b1 = 2 * math.pi * (j + 1) / seg_minor
            def P(e, b):
                return c + (R + r * math.cos(b)) * e + X * (r * math.sin(b))
            pts = [P(e0, b0), P(e1, b0), P(e1, b1), P(e0, b1)]
            tube_c = c + R * (e0 + e1) * 0.5
            mesh.convex_face(pts, mat, tube_c)


def add_helix(mesh, p0, p1, coil_r, wire_r, turns, mat, seg_turn=64, seg_wire=16):
    """Smooth coil tube: one continuous ring per station with an analytic (non-flipping) radial frame,
    shared ring vertices between segments and per-vertex smooth normals (no seams / flat facets)."""
    p0 = np.asarray(p0, float); p1 = np.asarray(p1, float)
    ax = p1 - p0; length = np.linalg.norm(ax)
    if length < 1e-6:
        return
    ax = ax / length
    ref = np.array([0.0, 0.0, 1.0]) if abs(ax[2]) < 0.9 else np.array([1.0, 0.0, 0.0])
    u = norm(np.cross(ax, ref)); v = norm(np.cross(ax, u))
    n = int(round(turns * seg_turn))
    total_a = 2 * math.pi * turns
    rings = []
    for i in range(n + 1):
        t = i / n
        a = total_a * t
        ca, sa = math.cos(a), math.sin(a)
        er = ca * u + sa * v                                  # radial outward from helix axis
        c = p0 + ax * (length * t) + coil_r * er
        T = norm(ax * length + coil_r * total_a * (-sa * u + ca * v))
        B = norm(np.cross(T, er))                             # continuous binormal, no reference switch
        N = er
        ring_p = []
        ring_n = []
        for k in range(seg_wire):
            ph = 2 * math.pi * k / seg_wire
            cp, sp = math.cos(ph), math.sin(ph)
            nrm = norm(cp * N + sp * B)
            ring_p.append(c + wire_r * nrm)
            ring_n.append(nrm)
        rings.append((ring_p, ring_n, c, T))
    for i in range(n):
        p0r, n0r, _, _ = rings[i]
        p1r, n1r, _, _ = rings[i + 1]
        for k in range(seg_wire):
            k2 = (k + 1) % seg_wire
            mesh.face([p0r[k], p0r[k2], p1r[k2], p1r[k]],
                      mat, [n0r[k], n0r[k2], n1r[k2], n1r[k]])
    # close both wire ends
    for i, sgn in ((0, -1.0), (n, 1.0)):
        rp, rn, rc, T = rings[i]
        pts = list(rp)
        raw = np.cross(pts[1] - pts[0], pts[2] - pts[0])
        if np.dot(raw, T * sgn) < 0:
            pts = list(reversed(pts))
        mesh.face(pts, mat, [T * sgn] * len(pts))


def add_screw(mesh, pos, axis, r=0.42, h=0.20, mat='Steel', slot_mat='BlackMetal', washer_mat='SteelDark', angle_deg=0.0):
    p = np.asarray(pos, float); ax = norm(axis)
    ref = np.array([0.0, 0.0, 1.0]) if abs(ax[2]) < 0.9 else np.array([1.0, 0.0, 0.0])
    u = norm(np.cross(ax, ref)); v = norm(np.cross(ax, u))
    ang = math.radians(angle_deg)
    u2 = u * math.cos(ang) + v * math.sin(ang); v2 = -u * math.sin(ang) + v * math.cos(ang)
    add_cyl(mesh, p, p + ax * 0.07, r * 1.48, r * 1.48, 24, washer_mat, cap_mat=washer_mat)
    add_cyl(mesh, p + ax * 0.05, p + ax * (0.05 + h), r, r * 0.84, 24, mat, cap_mat=mat)
    top = p + ax * (0.05 + h)
    add_cyl(mesh, top - ax * 0.01, top + ax * 0.025, r * 0.68, r * 0.62, 20, mat, cap_mat=mat)
    add_obox(mesh, top + ax * 0.03, u2, v2, ax, (r * 0.58, r * 0.115, 0.035), slot_mat)
    add_obox(mesh, top + ax * 0.03, v2, u2, ax, (r * 0.58, r * 0.115, 0.035), slot_mat)


def add_hex_bolt(mesh, pos, axis, r=0.46, h=0.24, mat='Steel', washer_mat='Gunmetal'):
    p = np.asarray(pos, float); ax = norm(axis)
    add_cyl(mesh, p, p + ax * 0.07, r * 1.38, r * 1.38, 24, washer_mat, cap_mat=washer_mat)
    add_cyl(mesh, p + ax * 0.06, p + ax * (0.06 + h), r, r * 0.92, 6, mat, cap_mat=mat, smooth=False)


def add_wear_chip(mesh, center, size, mat='YellowDark'):
    add_box(mesh, center, size, 0.05, mat)


def knob6(mesh, center, axis, radius, length, cap_side=1, body='BlackMetal', ring='Gunmetal', center_mat='YellowBright'):
    c = np.asarray(center, float); ax = norm(axis)
    p0 = c - ax * length / 2.0; p1 = c + ax * length / 2.0
    add_cyl(mesh, p0, p1, radius, radius, 24, body, cap_mat=body)
    ce = p1 if cap_side > 0 else p0
    sgn = 1 if cap_side > 0 else -1
    add_cyl(mesh, ce, ce + ax * sgn * 0.16, radius * 0.86, radius * 0.82, 24, ring, cap_mat=ring)
    add_cyl(mesh, ce + ax * sgn * 0.15, ce + ax * sgn * 0.30, radius * 0.54, radius * 0.48, 20, center_mat, cap_mat=center_mat)
    # knurl ribs (rounded)
    ref = np.array([0.0, 0.0, 1.0]) if abs(ax[2]) < 0.9 else np.array([1.0, 0.0, 0.0])
    u = norm(np.cross(ax, ref)); w = norm(np.cross(ax, u))
    for k in range(14):
        a = 2 * math.pi * k / 14
        d = math.cos(a) * u + math.sin(a) * w
        cp = c + d * radius * 0.99
        add_cyl(mesh, cp - ax * length * 0.34, cp + ax * length * 0.34, radius * 0.075, radius * 0.075, 8, body, cap_mat=body)
    add_screw(mesh, ce + ax * sgn * 0.29, ax * sgn, r=radius * 0.26, h=0.08, mat=center_mat, slot_mat='BlackMetal', washer_mat=ring)


def add_arc_sector(mesh, cx, cy, z0, z1, r_in, r_out, a0_deg, a1_deg, mat, seg=28):
    a0 = math.radians(a0_deg); a1 = math.radians(a1_deg)
    zm = (z0 + z1) * 0.5; rm = (r_in + r_out) * 0.5
    am = (a0 + a1) * 0.5
    cen = np.array([cx + rm * math.cos(am), cy + rm * math.sin(am), zm])
    def P(a, r, z):
        return np.array([cx + r * math.cos(a), cy + r * math.sin(a), z])
    for i in range(seg):
        aa = a0 + (a1 - a0) * i / seg; ab = a0 + (a1 - a0) * (i + 1) / seg
        # outer wall
        mesh.convex_face([P(aa, r_out, z0), P(ab, r_out, z0), P(ab, r_out, z1), P(aa, r_out, z1)], mat, cen)
        # inner wall
        mesh.convex_face([P(aa, r_in, z0), P(ab, r_in, z0), P(ab, r_in, z1), P(aa, r_in, z1)], mat, cen)
        # top / bottom
        mesh.convex_face([P(aa, r_in, z1), P(ab, r_in, z1), P(ab, r_out, z1), P(aa, r_out, z1)], mat, cen)
        mesh.convex_face([P(aa, r_in, z0), P(ab, r_in, z0), P(ab, r_out, z0), P(aa, r_out, z0)], mat, cen)
    # end caps
    for a in (a0, a1):
        mesh.convex_face([P(a, r_in, z0), P(a, r_out, z0), P(a, r_out, z1), P(a, r_in, z1)], mat, cen)


def add_notched_slab(mesh, x0, x1, inner_y, side, depth_out, z0, z1, notches, mat, seg=14):
    """Top slab (z0..z1) over a solid lower box; footprint x in [x0,x1], v in [0,depth_out] with
    y = inner_y + side*v, minus circular bites of radius rc centred on the inner edge (inner_y) at
    the given x positions. Used to cut a round clearance around rail screws so the screw is exposed."""
    def P(u, v, z):
        return np.array([u, inner_y + side * v, z])

    vmax = depth_out

    def slab_rect(xa, xb):
        if xb - xa < 1e-6:
            return
        cc = P((xa + xb) * 0.5, vmax * 0.5, (z0 + z1) * 0.5)
        mesh.convex_face([P(xa, 0, z1), P(xb, 0, z1), P(xb, vmax, z1), P(xa, vmax, z1)], mat, cc)
        mesh.convex_face([P(xa, vmax, z0), P(xb, vmax, z0), P(xb, vmax, z1), P(xa, vmax, z1)], mat, cc)
        mesh.convex_face([P(xa, 0, z0), P(xb, 0, z0), P(xb, 0, z1), P(xa, 0, z1)], mat, cc)
        mesh.convex_face([P(xa, 0, z0), P(xa, vmax, z0), P(xa, vmax, z1), P(xa, 0, z1)], mat, cc)
        mesh.convex_face([P(xb, 0, z0), P(xb, vmax, z0), P(xb, vmax, z1), P(xb, 0, z1)], mat, cc)

    notches = sorted(notches, key=lambda nd: nd[0])
    cursor = x0
    for xs, rc in notches:
        a = max(x0, xs - rc); b = min(x1, xs + rc)
        if a > cursor + 1e-6:
            slab_rect(cursor, a)
        for i in range(seg):
            ua = a + (b - a) * i / seg
            ub = a + (b - a) * (i + 1) / seg
            va = math.sqrt(max(0.0, rc * rc - (ua - xs) ** 2))
            vb = math.sqrt(max(0.0, rc * rc - (ub - xs) ** 2))
            cc = P((ua + ub) * 0.5, (min(va, vb) + vmax) * 0.5 + 0.02, (z0 + z1) * 0.5)
            # top + outer wall + end walls
            mesh.convex_face([P(ua, va, z1), P(ub, vb, z1), P(ub, vmax, z1), P(ua, vmax, z1)], mat, cc)
            mesh.convex_face([P(ua, vmax, z0), P(ub, vmax, z0), P(ub, vmax, z1), P(ua, vmax, z1)], mat, cc)
            mesh.convex_face([P(ua, va, z0), P(ua, vmax, z0), P(ua, vmax, z1), P(ua, va, z1)], mat, cc)
            mesh.convex_face([P(ub, vb, z0), P(ub, vmax, z0), P(ub, vmax, z1), P(ub, vb, z1)], mat, cc)
            # concave notch wall: face must look toward the notch axis (into the empty pocket)
            q = [P(ua, va, z0), P(ub, vb, z0), P(ub, vb, z1), P(ua, va, z1)]
            axis_pt = P(xs, 0.0, (z0 + z1) * 0.5)
            nrm = np.cross(q[1] - q[0], q[2] - q[0])
            if np.dot(nrm, axis_pt - q[0]) < 0:
                q = list(reversed(q))
            radial = norm(P((ua + ub) * 0.5, (va + vb) * 0.5, 0.0) - P(xs, 0.0, 0.0))
            mesh.face(q, mat, [norm(radial * -1.0)] * 4)
        cursor = b
    if cursor < x1 - 1e-6:
        slab_rect(cursor, x1)


def add_tri_prism(mesh, pts2d, z0, z1, mat, center):
    bot = [np.array([p[0], p[1], z0]) for p in pts2d]
    top = [np.array([p[0], p[1], z1]) for p in pts2d]
    n = len(pts2d)
    mesh.convex_face(bot, mat, center)
    mesh.convex_face(top, mat, center)
    for i in range(n):
        j = (i + 1) % n
        mesh.convex_face([bot[i], bot[j], top[j], top[i]], mat, center)


# ---------------------------------------------------------------------
# FOREARM ARMOR
# ---------------------------------------------------------------------
armor = Mesh('SM_WristForearmV4')


def shell_r(x):
    k = (x + 27.0) / 27.8
    ry = 5.65 + (4.72 - 5.65) * k
    rz = 4.80 + (3.82 - 4.80) * k
    return ry, rz


def wrist_shell_r(x):
    """Wrist section: ~2cm thinner in diameter (radius -0.55 y / -0.85 z) than the forearm housing, still leaving room for the glove."""
    ry, rz = shell_r(x)
    return ry - 0.55, rz - 0.85


# dark ribbed under-sleeve (truly round 48-seg tube); trimmed at the hand so it no longer protrudes past the slim wrist
add_tube(armor, -27.6, 0.45, (5.42, 4.58), (4.05, 2.86), 48, 'BlackRubber', cap0=True, cap1=False)

# --- rear yellow cowl (elbow side) ---
add_tube(armor, -26.9, -19.8, (shell_r(-26.9)[0] + 0.06, shell_r(-26.9)[1] + 0.06), (shell_r(-19.8)[0] + 0.06, shell_r(-19.8)[1] + 0.06), 48, 'Yellow')
for xs, mat, wd in [(-25.7, 'WarningBlack', 0.48), (-23.4, 'YellowBright', 0.42), (-21.2, 'WarningBlack', 0.42)]:
    ry, rz = shell_r(xs)
    add_band(armor, xs - wd, xs + wd, ry + 0.15, rz + 0.15, ry + 0.15, rz + 0.15, 48, mat, thick=0.20)
# rear gunmetal locking ring + steel lip
add_band(armor, -27.35, -26.15, shell_r(-26.7)[0] + 0.34, shell_r(-26.7)[1] + 0.34, shell_r(-26.3)[0] + 0.32, shell_r(-26.3)[1] + 0.32, 48, 'Gunmetal', thick=0.30)
add_band(armor, -26.15, -25.85, shell_r(-26.0)[0] + 0.38, shell_r(-26.0)[1] + 0.38, shell_r(-26.0)[0] + 0.38, shell_r(-26.0)[1] + 0.38, 48, 'Steel', thick=0.20)
# side knobs + vent blocks
for side in (1, -1):
    knob6(armor, (-26.0, side * 6.35, 0.0), (0, side, 0), 1.05, 1.35, cap_side=1, body='BlackMetal', ring='Gunmetal', center_mat='YellowBright')
    add_box(armor, (-23.3, side * 5.35, 0.35), (3.4, 0.45, 1.25), 0.20, 'BlackMetal')
    for k in range(3):
        add_box(armor, (-24.3 + k * 1.0, side * 5.58, 0.35), (0.55, 0.18, 0.72), 0.08, 'Gunmetal')
    add_screw(armor, (-21.9, side * 5.22, 2.15), (0.05, side * 0.92, 0.38), r=0.34, h=0.14, mat='Steel', angle_deg=25 * side)

# --- middle ribbed bellows ---
add_tube(armor, -19.85, -11.35, (shell_r(-19.85)[0] - 0.02, shell_r(-19.85)[1] - 0.02), (shell_r(-11.35)[0] - 0.02, shell_r(-11.35)[1] - 0.02), 48, 'BlackRubber')
for i, xs in enumerate((-18.9, -17.45, -16.0, -14.55, -13.1, -12.0)):
    ry, rz = shell_r(xs)
    mat = 'Gunmetal' if i % 2 == 0 else 'BlackMetal'
    add_band(armor, xs - 0.40, xs + 0.40, ry + 0.19, rz + 0.19, ry + 0.19, rz + 0.19, 48, mat, thick=0.24)
# twin hydraulic rods on both sides
for side in (1, -1):
    yc = side * 4.95
    add_cyl(armor, (-19.3, yc, 1.35), (-11.8, yc, 1.35), 0.46, 0.46, 28, 'SteelDark', cap_mat='SteelDark')
    add_cyl(armor, (-17.5, yc, 1.35), (-13.6, yc, 1.35), 0.30, 0.30, 24, 'SteelBright', cap_mat='SteelBright')
    for xb in (-19.4, -11.9):
        add_box(armor, (xb, side * 4.72, 1.35), (0.95, 1.25, 1.25), 0.26, 'Yellow')
        add_screw(armor, (xb, side * 5.37, 1.35), (0, side, 0), r=0.32, h=0.13, mat='Steel', angle_deg=15 + 30 * side)

# --- slim front yellow housing: full wrist block is ~2cm thinner in height and ~0.85cm narrower per side ---
add_tube(armor, -11.45, -0.55, (wrist_shell_r(-11.45)[0] + 0.05, wrist_shell_r(-11.45)[1] + 0.05), (wrist_shell_r(-0.55)[0] + 0.05, wrist_shell_r(-0.55)[1] + 0.05), 48, 'Yellow')
# shoulder ring + beveled cone stepping down from the full-section bellows to the slim front housing
add_band(armor, -11.85, -11.55, shell_r(-11.6)[0] + 0.16, shell_r(-11.6)[1] + 0.16, shell_r(-11.5)[0] + 0.14, shell_r(-11.5)[1] + 0.14, 48, 'Gunmetal', thick=0.24)
add_tube(armor, -11.70, -10.75, (shell_r(-11.5)[0] + 0.09, shell_r(-11.5)[1] + 0.09), (wrist_shell_r(-10.75)[0] + 0.09, wrist_shell_r(-10.75)[1] + 0.09), 48, 'Yellow')
for xs, mat, wd in [(-9.42, 'YellowBright', 0.28), (-1.95, 'WarningBlack', 0.34)]:
    ry, rz = wrist_shell_r(xs)
    add_band(armor, xs - wd, xs + wd, ry + 0.12, rz + 0.12, ry + 0.12, rz + 0.12, 48, mat, thick=0.18)
# wrist strap around front housing with buckle
ry, rz = shell_r(-12.2)
add_band(armor, -12.75, -11.65, ry + 0.20, rz + 0.20, ry + 0.20, rz + 0.20, 48, 'BlackRubber', thick=0.16)
add_box(armor, (-12.2, -3.4, 3.62), (1.25, 1.85, 0.46), 0.24, 'Gunmetal')
add_screw(armor, (-12.2, -3.4, 3.86), (0, 0, 1), r=0.32, h=0.13, mat='Steel', angle_deg=40)

# layered side armor plates (both sides), moved inward with the slimmer housing
for side in (1, -1):
    add_box(armor, (-6.3, side * 4.35, 0.35), (6.4, 0.78, 2.55), 0.34, 'Yellow')
    add_box(armor, (-6.6, side * 4.74, 0.30), (4.6, 0.26, 1.45), 0.22, 'BlackRubber')
    add_box(armor, (-4.2, side * 4.47, 1.35), (2.1, 0.52, 0.62), 0.18, 'YellowBright')
    add_screw(armor, (-8.75, side * 4.63, 1.35), (0, side, 0), r=0.34, h=0.14, mat='Steel', angle_deg=20 * side)
    add_screw(armor, (-3.85, side * 4.63, -0.45), (0, side, 0), r=0.34, h=0.14, mat='Gunmetal', angle_deg=-30 * side)
    add_wear_chip(armor, (-9.1, side * 4.60, 1.72), (0.55, 0.12, 0.22), 'YellowDark')
    # side cooling slots on a small boss ahead of the plate
    boss_y = wrist_shell_r(-2.6)[0]
    add_box(armor, (-2.6, side * boss_y, 0.45), (1.90, 0.50, 1.05), 0.16, 'Gunmetal')
    for k in range(3):
        add_box(armor, (-3.10 + k * 0.50, side * (boss_y + 0.30), 0.45), (0.26, 0.14, 0.72), 0.06, 'BlackMetal')

# --- slim wrist collar (front): wrist radius reduced ~2cm in height / 0.85cm per side so the hand is visible from the viewmodel camera ---
add_band(armor, -1.45, 0.60, wrist_shell_r(-0.4)[0] + 0.32, wrist_shell_r(-0.4)[1] + 0.30, wrist_shell_r(0.5)[0] + 0.28, wrist_shell_r(0.5)[1] + 0.26, 48, 'Gunmetal', thick=0.28)
add_band(armor, 0.58, 0.82, wrist_shell_r(0.6)[0] + 0.20, wrist_shell_r(0.6)[1] + 0.18, wrist_shell_r(0.8)[0] + 0.16, wrist_shell_r(0.8)[1] + 0.14, 48, 'BlackMetal', thick=0.18)
# chamfered top clamp with screws
clamp_z = wrist_shell_r(-0.4)[1] + 0.30 - 0.12
add_box(armor, (-0.35, 0.0, clamp_z), (1.55, 2.55, 0.42), 0.18, 'BlackMetal')
for yy in (-0.62, 0.62):
    add_screw(armor, (-0.35, yy, clamp_z + 0.21), (0, 0, 1), r=0.28, h=0.12, mat='SteelBright' if yy == 0 else 'Steel', angle_deg=yy * 35)
# split collar side knobs (moved inward with the slimmer wrist)
for side in (1, -1):
    knob6(armor, (0.25, side * (wrist_shell_r(0.25)[0] + 0.52), 0.05), (0, side, 0), 0.98, 1.35, cap_side=1, body='BlackMetal', ring='Gunmetal', center_mat='YellowBright')

# --- dorsal reel panel + partial guard (lowered 1cm with the slimmer wrist housing) ---
PZ = 1.0
REEL_Z = 5.0 - PZ
REEL_C = np.array([-6.1, 0.55, REEL_Z])
PANEL_C = np.array([-6.1, 0.55, 4.42 - PZ])
# stepped chamfered base housing (octagonal feel via big bevels); top layers stay below the rotating drum
add_box(armor, PANEL_C, (9.2, 6.5, 0.70), 0.78, 'DarkPanel')
add_box(armor, PANEL_C + np.array([0, 0, 0.22]), (8.45, 5.75, 0.20), 0.55, 'DarkPanelEdge')
add_box(armor, PANEL_C + np.array([0, 0, 0.30]), (7.95, 5.25, 0.10), 0.46, 'DarkPanel')
# yellow corner protectors + screws
for sx in (-1, 1):
    for sy in (-1, 1):
        cx = PANEL_C[0] + sx * 3.82
        cy = PANEL_C[1] + sy * 2.52
        add_box(armor, (cx, cy, 4.74 - PZ), (1.25, 1.05, 0.42), 0.26, 'Yellow')
        add_screw(armor, (cx, cy, 4.95 - PZ), (0, 0, 1), r=0.33, h=0.14, mat='Steel', angle_deg=18 * sx + 35 * sy)
# subtle wear chips at panel corners / edges
add_wear_chip(armor, (PANEL_C[0] - 4.15, PANEL_C[1] + 1.6, 4.76 - PZ), (0.45, 0.75, 0.10), 'Gunmetal')
add_wear_chip(armor, (PANEL_C[0] + 3.35, PANEL_C[1] - 3.05, 4.70 - PZ), (0.8, 0.28, 0.10), 'YellowDark')
# C-shaped partial winch guard; every fixed part is kept outside the reel's max rotating radius (2.83) with clearance
add_arc_sector(armor, REEL_C[0], REEL_C[1], REEL_Z - 0.30, REEL_Z + 0.45, 2.96, 3.42, 105.0, 230.0, 'Yellow', seg=36)
add_arc_sector(armor, REEL_C[0], REEL_C[1], REEL_Z + 0.52, REEL_Z + 0.66, 2.45, 3.40, 105.0, 230.0, 'Gunmetal', seg=36)
add_arc_sector(armor, REEL_C[0], REEL_C[1], REEL_Z + 0.64, REEL_Z + 0.72, 2.60, 3.32, 112.0, 223.0, 'BlackMetal', seg=32)
# two clamp arcs breaking the circle (cover outer rim partly)
for a_c in (18.0, 285.0):
    add_arc_sector(armor, REEL_C[0], REEL_C[1], REEL_Z - 0.30, REEL_Z + 0.45, 2.96, 3.42, a_c - 13.0, a_c + 13.0, 'Gunmetal', seg=14)
    add_arc_sector(armor, REEL_C[0], REEL_C[1], REEL_Z + 0.52, REEL_Z + 0.64, 2.42, 3.38, a_c - 15.0, a_c + 15.0, 'Yellow', seg=14)
    add_arc_sector(armor, REEL_C[0], REEL_C[1], REEL_Z - 0.12, REEL_Z + 0.14, 3.36, 3.56, a_c - 8.0, a_c + 8.0, 'BlackRubber', seg=10)
# guard lip screws + bracket blocks
for ang in (135.0, 168.0, 200.0):
    ar = math.radians(ang)
    sp = np.array([REEL_C[0] + 3.05 * math.cos(ar), REEL_C[1] + 3.05 * math.sin(ar), REEL_Z + 0.70])
    add_screw(armor, sp, (0, 0, 1), r=0.31, h=0.13, mat='Steel', angle_deg=ang)
for ang in (112.0, 223.0):
    ar = math.radians(ang)
    bp = np.array([REEL_C[0] + 3.34 * math.cos(ar), REEL_C[1] + 3.34 * math.sin(ar), REEL_Z + 0.28])
    add_box(armor, bp, (0.75, 0.75, 0.65), 0.20, 'Yellow')
    add_screw(armor, bp + np.array([0, 0, 0.33]), (0, 0, 1), r=0.27, h=0.12, mat='Steel', angle_deg=ang + 20)
# tiny panel label strips / hazard tag on free front-left corner
for k in range(3):
    add_box(armor, (PANEL_C[0] - 3.85 + k * 0.08, PANEL_C[1] - 1.65 + k * 0.32, 4.64 - PZ), (0.95 - k * 0.14, 0.11, 0.12), 0.03, 'YellowBright')
add_box(armor, (PANEL_C[0] - 3.7, PANEL_C[1] - 2.35, 4.66 - PZ), (0.62, 0.42, 0.14), 0.06, 'OrangeHot')

# --- hazard triangle badge (multi-layer 3D beveled, relocated to the rear cowl top so it no longer clashes with the lowered panel) ---
bx, by = -22.3, 0.2
BZ = 0.72
add_box(armor, (bx, by, 4.02 + BZ), (4.15, 3.75, 0.46), 0.30, 'Gunmetal')
def tri_pts(cx, cy, rad, rot=90.0):
    return [(cx + math.cos(math.radians(rot + k * 120)) * rad, cy + math.sin(math.radians(rot + k * 120)) * rad) for k in range(3)]
base_c = np.array([bx, by, 4.35 + BZ])
add_tri_prism(armor, tri_pts(bx, by, 1.72), 4.22 + BZ, 4.46 + BZ, 'Gunmetal', base_c)
add_tri_prism(armor, tri_pts(bx, by, 1.52), 4.44 + BZ, 4.55 + BZ, 'WarningBlack', base_c)
add_tri_prism(armor, tri_pts(bx, by, 1.30), 4.53 + BZ, 4.63 + BZ, 'YellowBright', base_c)
# lightning bolt raised on badge
zig = [(0.17, 0.95), (-0.30, -0.08), (0.02, -0.08), (-0.22, -0.80), (0.40, 0.14), (0.07, 0.14)]
pts = [(bx + px * 0.98, by + py * 0.98) for px, py in zig]
for i in range(len(pts) - 1):
    x0, y0 = pts[i]; x1, y1 = pts[i + 1]
    dx, dy = x1 - x0, y1 - y0; ln = math.hypot(dx, dy) or 1.0
    nx, ny = -dy / ln * 0.09, dx / ln * 0.09
    quad2d = [(x0 + nx, y0 + ny), (x1 + nx, y1 + ny), (x1 - nx, y1 - ny), (x0 - nx, y0 - ny)]
    add_tri_prism(armor, quad2d, 4.62 + BZ, 4.68 + BZ, 'WarningBlack', np.array([bx, by, 4.60 + BZ]))
for sx in (-1, 1):
    add_screw(armor, (bx + sx * 1.72, by - 1.48, 4.26 + BZ), (0, 0, 1), r=0.27, h=0.11, mat='Steel', angle_deg=25 * sx)

# --- small dark cable from panel front to slim wrist collar ---
add_cyl(armor, (-1.95, 2.45, 3.30), (-1.25, 2.55, 3.24), 0.22, 0.22, 20, 'BlackRubber', cap_mat='BlackRubber')
add_cyl(armor, (-1.25, 2.55, 3.24), (-0.60, 2.45, 3.16), 0.22, 0.22, 20, 'BlackRubber', cap_mat='BlackRubber')
add_cyl(armor, (-1.37, 2.54, 3.24), (-1.13, 2.54, 3.22), 0.31, 0.31, 20, 'Gunmetal', cap_mat='Gunmetal')

# --- claw emitter housing on +Y side (forward) ---
add_box(armor, (0.55, 4.78, 0.78), (2.55, 2.05, 1.75), 0.36, 'Gunmetal')
add_box(armor, (0.55, 4.78, 1.62), (1.60, 1.25, 0.44), 0.20, 'BlackMetal')
add_screw(armor, (0.55, 5.50, 0.85), (0, 1, 0), r=0.30, h=0.12, mat='Steel', angle_deg=30)
add_box(armor, (2.55, 5.15, 0.84), (4.55, 2.22, 1.95), 0.46, 'Yellow')
add_box(armor, (2.45, 5.15, 1.84), (3.35, 1.68, 0.52), 0.26, 'YellowBright')
add_box(armor, (2.15, 6.29, 0.88), (2.15, 0.24, 1.12), 0.18, 'BlackRubber')
add_box(armor, (3.65, 5.15, 0.17), (0.62, 1.48, 0.44), 0.16, 'WarningBlack')
add_box(armor, (3.05, 5.15, 2.12), (0.62, 1.25, 0.16), 0.07, 'WarningBlack')
# cooling fins
for k in range(4):
    add_box(armor, (1.25 + k * 0.34, 5.15, 2.06), (0.16, 1.72, 0.34), 0.06, 'Gunmetal')
# rounded barrel/muzzle collar around claw mouth
add_cyl(armor, (3.55, 5.15, 0.95), (4.36, 5.15, 0.95), 1.02, 0.95, 32, 'Gunmetal', cap_mat='Gunmetal')
add_cyl(armor, (4.30, 5.15, 0.95), (4.52, 5.15, 0.95), 0.72, 0.66, 28, 'BlackMetal', cap_mat='BlackMetal')
add_screw(armor, (0.95, 5.15, 1.88), (0, 0, 1), r=0.30, h=0.12, mat='Steel', angle_deg=55)
add_wear_chip(armor, (4.62, 5.15, 1.84), (0.36, 1.10, 0.12), 'YellowDark')
add_wear_chip(armor, (0.95, 5.78, 0.32), (0.55, 0.12, 0.26), 'Gunmetal')

armor.save(OUT / 'SM_WristForearmV4.obj')

# ---------------------------------------------------------------------
# HAND EXO FRAME
# ---------------------------------------------------------------------
hand = Mesh('SM_WristHandV4')
ROOT_AUTH = None
# slim wrist cuff (48-seg round; ~2cm thinner in diameter than v6, sized to clear the glove wrist)
add_tube(hand, 0.45, 2.05, (4.63, 3.25), (4.40, 3.01), 48, 'BlackRubber', cap0=True, cap1=False)
add_band(hand, 0.82, 1.72, 4.75, 3.37, 4.50, 3.13, 48, 'Yellow', thick=0.20)
add_band(hand, 1.72, 1.96, 4.47, 3.11, 4.37, 3.01, 48, 'Gunmetal', thick=0.16)
add_box(hand, (1.28, 0.0, 3.03), (1.35, 3.15, 0.58), 0.26, 'Gunmetal')
add_screw(hand, (1.28, -1.05, 3.34), (0, 0, 1), r=0.30, h=0.12, mat='Steel', angle_deg=20)
add_screw(hand, (1.28, 1.05, 3.34), (0, 0, 1), r=0.30, h=0.12, mat='Steel', angle_deg=-40)

# layered side exo rails (both sides; 0.18cm outboard to clear the glove, thumb side 0.25cm further out)
for side in (1, -1):
    extra = 0.25 if side == -1 else 0.0
    add_box(hand, (6.15, side * (5.00 + extra), 0.18), (8.85, 1.05, 1.92), 0.42, 'Gunmetal')
    add_box(hand, (5.65, side * (5.34 + extra), 0.46), (7.55, 0.62, 1.62), 0.30, 'Yellow')
    add_box(hand, (5.55, side * (5.04 + extra), 1.22), (4.25, 0.56, 0.24), 0.10, 'BlackRubber')
    for xs in (2.35, 8.55):
        # Bright yellow block with a round bite cut around the rail screw (radius 0.50 around the screw axis):
        # the top 0.045 layer is removed inside the circle so the screw sits exposed in the cut-out instead of
        # clipping through the yellow block. The screw base sits just above the yellow plate top (1.27).
        ys_screw = side * (5.02 + extra)
        z_floor = 1.275
        add_obox(hand, np.array([xs, ys_screw + side * 0.33, (-0.36 + z_floor) * 0.5]), X, Y, Z,
                 (0.55, 0.33, (z_floor + 0.36) * 0.5), 'YellowBright')
        add_notched_slab(hand, xs - 0.55, xs + 0.55, ys_screw, side, 0.66, z_floor, 1.32, [(xs, 0.50)], 'YellowBright')
        add_screw(hand, (xs, ys_screw, z_floor), (0, 0, 1), r=0.31, h=0.13, mat='Steel', angle_deg=25 * side + xs * 4)
    for xs in (4.0, 5.6, 7.2):
        add_box(hand, (xs, side * (5.39 + extra), 1.12), (0.72, 0.22, 0.52), 0.12, 'WarningBlack')
    knob6(hand, (2.55, side * (5.43 + extra), 0.34), (0, side, 0), 0.92, 1.32, cap_side=1, body='BlackMetal', ring='Gunmetal', center_mat='YellowBright')
    knob6(hand, (9.25, side * (5.38 + extra), 0.52), (0, side, 0), 0.84, 1.20, cap_side=1, body='BlackMetal', ring='Gunmetal', center_mat='YellowBright')
    add_wear_chip(hand, (2.75, side * (5.66 + extra), 1.05), (0.42, 0.10, 0.18), 'YellowDark')
    add_wear_chip(hand, (8.95, side * (5.66 + extra), 0.02), (0.36, 0.10, 0.22), 'Gunmetal')

# No dorsal plates/struts/spine/knuckle caps: the glove back and knuckles stay completely unobstructed (no clipping at the knuckles).

# damper rod on +Y side (follows the outboard rail); lowered into the rail body so it no longer runs visibly through
# the coil spring when the hook is stowed (it used to look like a rope threading the spring); spring itself is separate.
add_cyl(hand, (2.45, 5.35, 0.75), (9.05, 5.35, 0.75), 0.30, 0.30, 24, 'Gunmetal', cap_mat='Gunmetal')
# fixed front spring socket on the fist side (front end of the spring stays seated here; rear end + rear seat slide back)
add_cyl(hand, (8.30, 5.38, 1.25), (8.62, 5.38, 1.25), 0.82, 0.86, 28, 'Gunmetal', cap_mat='Gunmetal')
add_cyl(hand, (8.55, 5.38, 1.25), (8.72, 5.38, 1.25), 0.88, 0.88, 28, 'BlackMetal', cap_mat='BlackMetal')
add_box(hand, (9.08, 5.28, 1.26), (0.95, 1.20, 1.18), 0.26, 'Yellow')
add_screw(hand, (9.08, 5.90, 1.26), (0, 1, 0), r=0.30, h=0.12, mat='Steel', angle_deg=-35)
# trigger cable on -Y side (rounded sleeves, outboard on the thumb side)
add_cyl(hand, (2.55, -5.59, 1.05), (9.05, -5.59, 1.18), 0.26, 0.26, 20, 'BlackRubber', cap_mat='BlackRubber')
for xs in (3.4, 4.9, 6.4, 7.9):
    add_cyl(hand, (xs - 0.32, -5.59, 1.08), (xs + 0.32, -5.59, 1.10), 0.40, 0.40, 20, 'Gunmetal' if xs in (4.9, 7.9) else 'BlackMetal', cap_mat='Gunmetal' if xs in (4.9, 7.9) else 'BlackMetal')
add_box(hand, (2.40, -5.48, 1.15), (0.82, 1.05, 1.12), 0.24, 'Yellow')
add_screw(hand, (2.40, -6.03, 1.15), (0, -1, 0), r=0.28, h=0.12, mat='Steel', angle_deg=30)

# dual grip rods (exact same positions; rounder + ribbed)
RODS = [(11.45, -2.00), (12.65, -2.00)]
for i, (rx, rz) in enumerate(RODS):
    add_cyl(hand, (rx, -5.25, rz), (rx, 5.15, rz), 0.42, 0.42, 28, 'SteelBright', cap_mat='SteelBright')
    add_cyl(hand, (rx, -3.35, rz), (rx, 2.85, rz), 0.55, 0.55, 28, 'BlackRubber', cap_mat='BlackRubber')
    for k in range(8):
        yy = -2.95 + k * 0.80
        add_cyl(hand, (rx, yy - 0.11, rz), (rx, yy + 0.11, rz), 0.615, 0.615, 28, 'Gunmetal' if k % 2 else 'BlackMetal', cap_mat='BlackMetal')
    # +Y yellow knob with stepped chamfer + slot
    add_cyl(hand, (rx, 5.05, rz), (rx, 5.42, rz), 0.64, 0.64, 28, 'YellowBright', cap_mat='YellowBright')
    add_cyl(hand, (rx, 5.42, rz), (rx, 5.66, rz), 0.52, 0.42, 24, 'Yellow', cap_mat='Yellow')
    add_screw(hand, (rx, 5.66, rz), (0, 1, 0), r=0.24, h=0.10, mat='SteelBright', slot_mat='BlackMetal', washer_mat='Gunmetal', angle_deg=20 * i + 15)
    # -Y gunmetal cap + slot
    add_cyl(hand, (rx, -5.20, rz), (rx, -5.66, rz), 0.62, 0.56, 28, 'Gunmetal', cap_mat='Gunmetal')
    add_cyl(hand, (rx, -5.66, rz), (rx, -5.86, rz), 0.42, 0.34, 24, 'Steel', cap_mat='Steel')
    add_screw(hand, (rx, -5.86, rz), (0, -1, 0), r=0.21, h=0.09, mat='SteelBright', slot_mat='BlackMetal', washer_mat='Gunmetal', angle_deg=-25 * i)

hand.save(OUT / 'SM_WristHandV4.obj')

# ---------------------------------------------------------------------
# COIL SPRING (separate mesh, front/fist-side end fixed at local origin, rear end at x=-5.6).
# Placed at (8.55, 5.38, 1.25) on WristHandRoot and scaled on X from 1.0 to 1.17: front stays at x=8.55,
# rear end moves back from x=2.95 to x=1.998.
# ---------------------------------------------------------------------
spring = Mesh('SM_WristSpringV4')
add_helix(spring, (-5.6, 0.0, 0.0), (0.0, 0.0, 0.0), 0.62, 0.135, 8.5, 'SteelBright', seg_turn=64, seg_wire=16)
spring.save(OUT / 'SM_WristSpringV4.obj')

# ---------------------------------------------------------------------
# MOVING REAR SPRING SEAT (yellow slider block + screw + rear socket collar).
# Authored at its rest position; the C++ moves it backward on X by 5.6 * (spring_scale_x - 1) together with the spring rear end.
# ---------------------------------------------------------------------
seat = Mesh('SM_WristSpringSeatV4')
add_box(seat, (2.38, 5.28, 1.26), (0.95, 1.20, 1.18), 0.26, 'Yellow')
add_screw(seat, (2.38, 5.90, 1.26), (0, 1, 0), r=0.30, h=0.12, mat='Steel', angle_deg=20)
add_cyl(seat, (2.86, 5.38, 1.25), (3.04, 5.38, 1.25), 0.82, 0.82, 28, 'Gunmetal', cap_mat='Gunmetal')
seat.save(OUT / 'SM_WristSpringSeatV4.obj')

# ---------------------------------------------------------------------
# REEL (rotating winch drum: spoked/lugged, round with 48 seg)
# ---------------------------------------------------------------------
reel = Mesh('SM_WristReelV4')
# drum body
add_cyl(reel, (0, 0, -0.18), (0, 0, 0.30), 2.05, 2.05, 48, 'BlackMetal', cap_mat='DarkPanel')
# outer flange ring + rounded rim
add_ring_flat(reel, (0, 0, 0.19), (0, 0, 1), 2.05, 2.66, 0.28, 48, 'DarkPanelEdge', 'Gunmetal')
add_torus_z(reel, (0, 0, 0.31), 2.58, 0.14, 'SteelDark', 48, 12)
# cable wraps (round coils)
for ri, mat in ((1.18, 'Cable'), (1.46, 'CableLight'), (1.74, 'Cable'), (2.02, 'CableLight')):
    add_torus_z(reel, (0, 0, 0.36), ri, 0.115, mat, 44, 10)
# gear-like perimeter lugs (rotation readable, breaks pure circle)
for k in range(12):
    a = 2 * math.pi * k / 12
    er = np.array([math.cos(a), math.sin(a), 0.0]); et = np.array([-math.sin(a), math.cos(a), 0.0])
    cpos = er * 2.66 + np.array([0, 0, 0.28])
    add_obox(reel, cpos, er, et, Z, (0.17, 0.30, 0.19), 'Gunmetal' if k % 2 == 0 else 'Yellow')
# three spokes on top (one bright index arm)
for k, (ang, mat, rlen) in enumerate([(30.0, 'Yellow', 2.18), (150.0, 'Yellow', 2.18), (270.0, 'YellowBright', 2.28)]):
    a = math.radians(ang)
    er = np.array([math.cos(a), math.sin(a), 0.0]); et = np.array([-math.sin(a), math.cos(a), 0.0])
    # bar runs from r=0.62 to r=rlen
    rmid = (0.62 + rlen) * 0.5
    cpos = er * rmid + np.array([0, 0, 0.50])
    add_obox(reel, cpos, er, et, Z, ((rlen - 0.62) * 0.5, 0.27, 0.10), mat)
    add_obox(reel, cpos + Z * 0.11, er, et, Z, ((rlen - 0.62) * 0.42, 0.15, 0.05), 'DarkPanel' if k < 2 else 'Yellow')
    sp = er * (rlen - 0.22) + np.array([0, 0, 0.60])
    add_hex_bolt(reel, sp, (0, 0, 1), r=0.20, h=0.10, mat='SteelBright', washer_mat='Gunmetal')
# center hub
add_cyl(reel, (0, 0, 0.28), (0, 0, 0.64), 0.88, 0.78, 40, 'Gunmetal', cap_mat='Gunmetal')
add_cyl(reel, (0, 0, 0.62), (0, 0, 0.82), 0.66, 0.58, 40, 'Yellow', cap_mat='Yellow')
add_cyl(reel, (0, 0, 0.80), (0, 0, 0.94), 0.43, 0.34, 32, 'SteelBright', cap_mat='SteelBright')
add_screw(reel, (0, 0, 0.93), (0, 0, 1), r=0.22, h=0.10, mat='SteelBright', slot_mat='BlackMetal', washer_mat='Gunmetal', angle_deg=35)
reel.save(OUT / 'SM_WristReelV4.obj')

meta = {
    'reel_local': [float(v) for v in (PANEL_C + np.array([0, 0, 0.58]))],
    'claw_mouth_local': [4.55, 5.15, 0.95],
    'petal_pivots_local': [[4.55, 5.15, 1.37], [4.55, 4.73, 0.79], [4.55, 5.57, 0.79]],
    'rod_positions_hand': [[11.45, -2.00], [12.65, -2.00]],
    'spring_local': [8.55, 5.38, 1.25],
    'spring_rest_length': 5.6,
    'spring_seat_local': [0.0, 0.0, 0.0],
    'faces': {'forearm': len(armor.faces), 'hand': len(hand.faces), 'reel': len(reel.faces), 'spring': len(spring.faces), 'spring_seat': len(seat.faces)},
}
(OUT / 'meta_v6.json').write_text(json.dumps(meta, indent=2))
print('saved v6', meta['faces'])
