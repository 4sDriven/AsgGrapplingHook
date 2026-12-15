"""Build launched yellow-black grapple claw head (desktop ref OIP.webp shape, claws flipped to grab forward):
  - tail eye ring (rope attaches at tail), central shaft, hub collar
  - three claws, each made of TWO STRAIGHT segments with a bent knuckle joint in the middle,
    no serrations, yellow-black Xeno-Zapper style palette.
  - local +X = forward (tips at x~0, actor origin), tail ring back at x ~ -22cm.
"""
import math
from pathlib import Path
import numpy as np

_src = Path(r'D:\Common\Data\agents\temp\satisfactory-mods\concepts\build_wrist_v3.py').read_text(encoding='utf-8')
_prefix = _src.split('# =====================================================================\n# ARMOR (static)')[0]
_globals = {'__file__': r'D:\Common\Data\agents\temp\satisfactory-mods\concepts\build_wrist_v3.py'}
exec(compile(_prefix, 'v3_helpers', 'exec'), _globals)
Mesh = _globals['Mesh']
add_box = _globals['add_box']
add_cyl = _globals['add_cyl']
add_ellipsoid = _globals['add_ellipsoid']
add_face_quad = _globals['add_face_quad']

OUT = Path(r'D:\Common\Data\agents\temp\satisfactory-mods\concepts\v4')
X = np.array([1.0, 0.0, 0.0])


def radial_frame(phi):
    c, s = math.cos(phi), math.sin(phi)
    e_r = np.array([0.0, c, s])
    e_t = np.array([0.0, -s, c])
    return e_r, e_t


def add_torus_x(mesh, center, R, r, mat, seg_major=28, seg_minor=10):
    center = np.asarray(center, float)
    for i in range(seg_major):
        a0 = 2 * math.pi * i / seg_major
        a1 = 2 * math.pi * (i + 1) / seg_major
        e0 = np.array([0.0, math.cos(a0), math.sin(a0)])
        e1 = np.array([0.0, math.cos(a1), math.sin(a1)])
        for j in range(seg_minor):
            b0 = 2 * math.pi * j / seg_minor
            b1 = 2 * math.pi * (j + 1) / seg_minor
            def P(e, b):
                return center + (R + r * math.cos(b)) * e + X * (r * math.sin(b))
            pts = [P(e0, b0), P(e1, b0), P(e1, b1), P(e0, b1)]
            tube_c = center + R * (e0 + e1) * 0.5
            mesh.convex_face(pts, mat, tube_c)


def add_bar(mesh, e_r, e_t, p0, p1, w0, w1, t0, t1, edge_mat='Gunmetal', main_mat='Yellow'):
    """Straight tapered blade bar from p0 to p1 in radial (x,r) plane, 6-sided cross-section."""
    p0 = np.asarray(p0, float)
    p1 = np.asarray(p1, float)
    T2 = p1 - p0
    ln = np.linalg.norm(T2)
    if ln < 1e-9:
        return
    T2 = T2 / ln
    N2 = np.array([-T2[1], T2[0]])  # in-plane perpendicular
    profile = [(0.5, 0.0), (0.28, 0.5), (-0.28, 0.5), (-0.5, 0.0), (-0.28, -0.5), (0.28, -0.5)]

    def ring(p2, w, t):
        out = []
        for sn, st in profile:
            x = p2[0] + N2[0] * (sn * w) + 0.0
            r = p2[1] + N2[1] * (sn * w) + 0.0
            base3 = X * x + e_r * r
            out.append(base3 + e_t * (st * t))
        return out

    rA = ring(p0, w0, t0)
    rB = ring(p1, w1, t1)
    cen = (X * ((p0[0] + p1[0]) * 0.5) + e_r * ((p0[1] + p1[1]) * 0.5))
    # side faces around the 6-point profile
    face_mats = [edge_mat, main_mat, 'YellowBright', 'Yellow', main_mat, edge_mat]
    for i in range(6):
        j = (i + 1) % 6
        quad = [rA[i], rA[j], rB[j], rB[i]]
        mesh.convex_face(quad, face_mats[i], cen)
    mesh.convex_face(list(reversed(rA)), edge_mat, cen)
    mesh.convex_face(rB, 'SteelBright', cen)


# ---------------------------------------------------------------------
# Tail eye ring + shaft + hub (Xeno-Zapper orange-yellow / dark blue-black)
# ---------------------------------------------------------------------
claw = Mesh('SM_GrappleClaw')
RING_C = np.array([-21.6, 0.0, 0.0])
add_torus_x(claw, RING_C, 2.55, 0.62, 'Gunmetal', 28, 10)
# ring-to-shaft yellow housing collar
add_cyl(claw, (-19.9, 0, 0), (-18.2, 0, 0), 1.15, 1.62, 14, 'Yellow', cap_mat='Yellow')

# grip section (dark blue-black rubber with black metal ribs)
add_cyl(claw, (-18.4, 0, 0), (-12.4, 0, 0), 1.48, 1.78, 18, 'BlackRubber', cap_mat='BlackRubber')
for xs in (-17.4, -16.6, -15.8, -15.0, -14.2, -13.4):
    add_cyl(claw, (xs - 0.22, 0, 0), (xs + 0.22, 0, 0), 1.90, 1.90, 18, 'BlackMetal', cap_mat='BlackMetal')
add_cyl(claw, (-12.55, 0, 0), (-11.75, 0, 0), 2.05, 2.05, 18, 'YellowBright', cap_mat='YellowBright')

# front yellow housing
add_cyl(claw, (-11.9, 0, 0), (-6.0, 0, 0), 1.86, 2.08, 18, 'Yellow', cap_mat='Yellow')
# dark grip inlay and steel ring on housing
add_cyl(claw, (-11.2, 0, 0), (-9.9, 0, 0), 2.11, 2.11, 18, 'BlackMetal', cap_mat='BlackMetal')
add_cyl(claw, (-9.55, 0, 0), (-9.15, 0, 0), 2.16, 2.16, 18, 'Steel', cap_mat='Steel')
# small dark vent slots around housing
for k in range(3):
    phi = math.radians(30.0 + 120.0 * k)
    e_r, e_t = radial_frame(phi)
    c = X * (-10.55) + e_r * 2.05
    add_cyl(claw, c - e_t * 0.55, c + e_t * 0.55, 0.28, 0.28, 8, 'Steel', cap_mat='Steel')

# hub collar
add_cyl(claw, (-8.2, 0, 0), (-5.1, 0, 0), 2.62, 2.38, 20, 'BlackMetal', cap_mat='BlackMetal')
add_cyl(claw, (-8.0, 0, 0), (-5.35, 0, 0), 2.72, 2.50, 20, 'Yellow', cap_mat='Yellow')
add_cyl(claw, (-5.55, 0, 0), (-4.95, 0, 0), 2.30, 2.05, 20, 'BlackMetal', cap_mat='BlackMetal')
add_cyl(claw, (-5.05, 0, 0), (-4.45, 0, 0), 1.65, 1.28, 18, 'Steel', cap_mat='Steel')
add_cyl(claw, (-4.55, 0, 0), (-4.15, 0, 0), 0.72, 0.52, 14, 'YellowBright', cap_mat='YellowBright')

# claw hinge pins at hub
for k in range(3):
    phi = math.radians(90.0 + 120.0 * k)
    e_r, e_t = radial_frame(phi)
    pin_c = X * (-6.55) + e_r * 2.10
    add_cyl(claw, pin_c - e_t * 1.55, pin_c + e_t * 1.55, 0.60, 0.60, 12, 'BlackMetal', cap_mat='BlackMetal')
    add_cyl(claw, pin_c + e_t * 1.50, pin_c + e_t * 1.80, 0.38, 0.30, 10, 'YellowBright', cap_mat='YellowBright')
    add_cyl(claw, pin_c - e_t * 1.80, pin_c - e_t * 1.50, 0.38, 0.30, 10, 'YellowBright', cap_mat='YellowBright')

# ---------------------------------------------------------------------
# Three grabbing claws: TWO STRAIGHT segments + bent knuckle joint (no teeth)
# ---------------------------------------------------------------------
P_BASE = np.array([-6.80, 1.70], float)
P_JOINT = np.array([-3.15, 7.85], float)
P_TIP = np.array([0.15, 5.05], float)

for k in range(3):
    phi = math.radians(90.0 + 120.0 * k)
    e_r, e_t = radial_frame(phi)
    # proximal straight bar (hub -> knuckle)
    add_bar(claw, e_r, e_t, P_BASE, P_JOINT, 1.55, 1.30, 1.00, 0.86, edge_mat='Gunmetal', main_mat='Yellow')
    # distal straight bar (knuckle -> tip), bent inward/forward to grab
    add_bar(claw, e_r, e_t, P_JOINT, P_TIP, 1.22, 0.22, 0.82, 0.16, edge_mat='Gunmetal', main_mat='Yellow')
    # knuckle joint cylinder along tangential axis
    joint3 = X * P_JOINT[0] + e_r * P_JOINT[1]
    add_cyl(claw, joint3 - e_t * 0.95, joint3 + e_t * 0.95, 1.02, 1.02, 12, 'BlackMetal', cap_mat='BlackMetal')
    add_cyl(claw, joint3 + e_t * 0.90, joint3 + e_t * 1.22, 0.60, 0.48, 12, 'SteelBright', cap_mat='SteelBright')
    add_cyl(claw, joint3 - e_t * 1.22, joint3 - e_t * 0.90, 0.60, 0.48, 12, 'SteelBright', cap_mat='SteelBright')
    add_cyl(claw, joint3 + e_t * 1.18, joint3 + e_t * 1.40, 0.28, 0.22, 10, 'YellowBright', cap_mat='YellowBright')
    add_cyl(claw, joint3 - e_t * 1.40, joint3 - e_t * 1.18, 0.28, 0.22, 10, 'YellowBright', cap_mat='YellowBright')

claw.save(OUT / 'SM_GrappleClaw.obj')
verts = [l for l in (OUT / 'SM_GrappleClaw.obj').read_text().splitlines() if l.startswith('v ')]
print('saved SM_GrappleClaw.obj faces', len(claw.faces), 'verts', len(verts))
