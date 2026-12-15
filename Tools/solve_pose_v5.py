"""Solve v5 right-arm viewmodel pose:
  - Forearm and hand point straight along camera forward (+X char / +Y mesh), palm down/dorsal up.
  - So the arm/hand/claw axis lines up with the grapple launch direction (camera aim).
  - The camera-attached WristArmMesh is then shifted by view_offset so only hand + a little wrist shows bottom-right.
"""
import json, math, sys
import numpy as np
sys.path.insert(0, r'D:\Common\Data\agents\temp\satisfactory-mods\concepts')
import solve_pose as sp

V4 = r'D:\Common\Data\agents\temp\satisfactory-mods\concepts\v4'
dump = json.load(open(V4 + r'\skeleton_dump.json'))
idle = dump['idle_pose']
CAM = sp.CAM
ARM0 = np.array([-13.107802, 29.5, 160.5])
L1 = 25.887016
L2 = 27.641556


def norm(v):
    v = np.asarray(v, float)
    return v / np.linalg.norm(v)


def Rstd(q):
    x, y, z, w = q
    return np.array([
        [1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
        [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
        [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def qaxis(axis, deg):
    a = norm(axis)
    h = math.radians(deg) / 2.0
    return np.array([a[0] * math.sin(h), a[1] * math.sin(h), a[2] * math.sin(h), math.cos(h)])


def qmul(a, b):
    ax, ay, az, aw = a; bx, by, bz, bw = b
    return np.array([aw * bx + ax * bw + ay * bz - az * by,
                     aw * by - ax * bz + ay * bw + az * bx,
                     aw * bz + ax * by - ay * bx + az * bw,
                     aw * bw - ax * bx - ay * by - az * bz])


SETTINGS = {
    # elbow direction from shoulder in camera axes (forward, right, up): mostly straight down, slightly forward/left
    'elbow_dir': (0.35, -0.10, -0.93),
    # desired back-of-hand direction in camera axes: straight up (palm down)
    'dorsal_dir': (0.0, 0.0, 1.0),
    # desired final wrist position in camera axes (forward, right, up) after viewmodel offset
    'wrist_screen': (20.5, 9.5, -11.5),
    # hand wrist pitch (0 = straight along forearm, same line as launch)
    'hand_pitch_down': 0.0,
    # relaxed open hand (idle); the firing grip pose is applied at runtime on top of this
    'curl': {
        'index': (8.0, 18.0, 10.0),
        'middle': (9.0, 20.0, 11.0),
        'ring': (9.0, 18.0, 10.0),
        'pinky': (8.0, 16.0, 9.0),
    },
}

# Forward / dorsal in mesh space
fwd_m = norm(sp.char_to_mesh_dir(np.array([1.0, 0.0, 0.0])))
D = norm(sp.char_to_mesh_dir(np.array(SETTINGS['dorsal_dir'], float)))
elbow_dir_m = norm(sp.char_to_mesh_dir(np.array(SETTINGS['elbow_dir'], float)))

# Place elbow from shoulder, then wrist exactly L2 along forward from elbow.
E = ARM0 + L1 * elbow_dir_m
W = E + L2 * fwd_m

# Lower arm frame: local +X wrist->elbow (= -forward), local +Z palm = down, local +Y = right/pinky side.
uX_low = norm(E - W)
uZ_low = -norm(D - np.dot(D, uX_low) * uX_low)
uY_low = np.cross(uZ_low, uX_low)
R_low = np.column_stack([uX_low, uY_low, uZ_low])

# Upper arm frame: local +X elbow->shoulder
uX_up = norm(ARM0 - E)
uZ_up = -norm(D - np.dot(D, uX_up) * uX_up)
uY_up = np.cross(uZ_up, uX_up)
R_up = np.column_stack([uX_up, uY_up, uZ_up])

q_upper = sp.quat_from_matrix(R_up); q_upper /= np.linalg.norm(q_upper)
q_lower = sp.quat_from_matrix(R_up.T @ R_low); q_lower /= np.linalg.norm(q_lower)
q_hand = qaxis((0, 1, 0), SETTINGS['hand_pitch_down']); q_hand /= np.linalg.norm(q_hand)

bones = {}
Yh = np.array([0.0, 1.0, 0.0])
for f, degs in SETTINGS['curl'].items():
    seq = [f + '_01_r', f + '_02_r', f + '_03_r']
    Hpar = np.eye(3)
    for b, deg in zip(seq, degs):
        qb = np.array(idle[b]['r'], float)
        axis = Hpar.T @ Yh
        qnew = qmul(qaxis(axis, deg), qb)
        qnew /= np.linalg.norm(qnew)
        bones[b] = [float(v) for v in qnew]
        Hpar = Hpar @ Rstd(qb)
# Thumb is always kept in the gripping pose (opposed under the dual grip rods); only the other four fingers animate.
q_thumb_base = np.array(idle['thumb_01_r']['r'], float)
q_thumb_grip = qmul(qaxis((0, 0, 1), -30.0), qmul(qaxis((1, 0, 0), 35.0), q_thumb_base))
q_thumb_grip /= np.linalg.norm(q_thumb_grip)
bones['thumb_01_r'] = [float(v) for v in q_thumb_grip]
for i in (2, 3):
    bones['thumb_0%d_r' % i] = [float(v) for v in idle['thumb_0%d_r' % i]['r']]


def fk(qu, ql, qh):
    P = np.array([0.0, 29.5, 160.5]); R = np.eye(3); out = {}
    chain = [(np.zeros(3), np.array([0, 0, 0, 1.0])), (np.zeros(3), np.array([0, 0, 0, 1.0])),
             (np.zeros(3), np.array([0, 0, 0, 1.0])), (np.array([-13.107802, 0, 0]), qu),
             (np.array([-25.887016, 0, 0]), ql), (np.array([-27.641556, 0, 0]), qh)]
    for idx, (t, q) in enumerate(chain):
        P = P + R @ t; R = R @ Rstd(q)
        out[idx] = (P.copy(), R.copy())
    return out


F = fk(q_upper, q_lower, q_hand)
Wfk = F[5][0]
Efk = F[4][0]
wrist_orig = sp.mesh_to_char_point(Wfk) - CAM
elbow_orig = sp.mesh_to_char_point(Efk) - CAM
shoulder_orig = sp.mesh_to_char_point(F[3][0]) - CAM
dorsal_char = sp.mesh_to_char_dir(F[5][1] @ np.array([0.0, 0.0, -1.0]))
fingers_char = sp.mesh_to_char_dir(F[5][1] @ np.array([-1.0, 0.0, 0.0]))
forearm_char = sp.mesh_to_char_dir(F[4][1] @ np.array([-1.0, 0.0, 0.0]))

# Shift whole viewmodel in camera space so wrist lands at wrist_screen.
desired = np.array(SETTINGS['wrist_screen'], float)
delta = desired - wrist_orig
wrist_final = wrist_orig + delta
elbow_final = elbow_orig + delta
shoulder_final = shoulder_orig + delta
# Current WristArmMesh relative transform (camera space): loc (-29,0,-160.528), rot yaw -90
old_rel_loc = np.array([-29.0, 0.0, -160.528])
new_rel_loc = old_rel_loc + delta

print('shoulder orig camRel', np.round(shoulder_orig, 2), 'final', np.round(shoulder_final, 2))
print('elbow orig camRel', np.round(elbow_orig, 2), 'final', np.round(elbow_final, 2))
print('wrist orig camRel', np.round(wrist_orig, 2), 'final', np.round(wrist_final, 2))
print('forearm dir char', np.round(forearm_char, 4), 'fingers dir char', np.round(fingers_char, 4), 'dorsal char', np.round(dorsal_char, 4))
print('delta (fwd,right,up)', np.round(delta, 4), 'new WristArmMesh rel loc', np.round(new_rel_loc, 4))
print('q_upper', np.round(q_upper, 8).tolist())
print('q_lower', np.round(q_lower, 8).tolist())
print('q_hand', np.round(q_hand, 8).tolist())

out = {
    'q_upper': [float(v) for v in q_upper],
    'q_lower': [float(v) for v in q_lower],
    'q_hand': [float(v) for v in q_hand],
    'version': 5,
    'bones': bones,
    'settings': SETTINGS,
    'parent_overrides': {'ik_hand_root': 'identity0', 'ik_hand_gun': 'identity0', 'clavicle_r': 'identity0'},
    'wrist_char_rel_cam_orig': [float(v) for v in wrist_orig],
    'elbow_char_rel_cam_orig': [float(v) for v in elbow_orig],
    'wrist_view_offset': [float(v) for v in delta],
    'wrist_char_rel_cam_final': [float(v) for v in wrist_final],
    'elbow_char_rel_cam_final': [float(v) for v in elbow_final],
    'shoulder_char_rel_cam_final': [float(v) for v in shoulder_final],
    'wrist_arm_rel_loc': [float(v) for v in new_rel_loc],
    'forearm_dir_char': [float(v) for v in forearm_char],
    'fingers_dir_char': [float(v) for v in fingers_char],
    'dorsal_char': [float(v) for v in dorsal_char],
}
json.dump(out, open(V4 + r'\pose.json', 'w'), indent=2)
print('saved v5 pose.json')
