"""Build the firing grip finger rotations (local bone quats) + print C++ table values.
Open pose = current pose.json bones (relaxed open hand).
Grip pose = fingers curl around the dual grip rods, thumb swings under the rods.
Same curl convention as solve_pose_v5.py (hand-space Y curl axis, accumulated idle parent rotations).
"""
import json, math, sys
import numpy as np

V4 = r'D:\Common\Data\agents\temp\satisfactory-mods\concepts\v4'
dump = json.load(open(V4 + r'\skeleton_dump.json'))
idle = dump['idle_pose']
pose = json.load(open(V4 + r'\pose.json'))

GRIP_CURL = {
    'index': (32.0, 62.0, 26.0),
    'middle': (34.0, 64.0, 27.0),
    'ring': (34.0, 62.0, 26.0),
    'pinky': (32.0, 58.0, 23.0),
}
THUMB_GRIP_AXES = [((1.0, 0.0, 0.0), 35.0), ((0.0, 0.0, 1.0), -30.0)]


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


grip = {}
Yh = np.array([0.0, 1.0, 0.0])
for f, degs in GRIP_CURL.items():
    Hpar = np.eye(3)
    for b, deg in zip([f + '_01_r', f + '_02_r', f + '_03_r'], degs):
        qb = np.array(idle[b]['r'], float)
        axis = Hpar.T @ Yh
        q = qmul(qaxis(axis, deg), qb)
        grip[b] = (q / np.linalg.norm(q)).tolist()
        Hpar = Hpar @ Rstd(qb)

# Thumb is NOT in the animated grip table: it stays in the gripping pose all the time (baked into ASG_WristPose).
out = {'grip_curl': {k: list(v) for k, v in GRIP_CURL.items()},
       'open': {b: pose['bones'][b] for b in grip}, 'grip': grip}
json.dump(out, open(V4 + r'\grip_pose.json', 'w'), indent=2)

PARENTS = {
    'index_01_r': 'hand_r', 'index_02_r': 'index_01_r', 'index_03_r': 'index_02_r',
    'middle_01_r': 'hand_r', 'middle_02_r': 'middle_01_r', 'middle_03_r': 'middle_02_r',
    'ring_01_r': 'hand_r', 'ring_02_r': 'ring_01_r', 'ring_03_r': 'ring_02_r',
    'pinky_01_r': 'hand_r', 'pinky_02_r': 'pinky_01_r', 'pinky_03_r': 'pinky_02_r',
}
ORDER = ['index_01_r', 'index_02_r', 'index_03_r', 'middle_01_r', 'middle_02_r', 'middle_03_r',
         'ring_01_r', 'ring_02_r', 'ring_03_r', 'pinky_01_r', 'pinky_02_r', 'pinky_03_r']
lines = []
for b in ORDER:
    op = pose['bones'][b]
    gr = grip[b]
    lines.append('\t{ TEXT("%s"), TEXT("%s"), FQuat(%.8ff, %.8ff, %.8ff, %.8ff), FQuat(%.8ff, %.8ff, %.8ff, %.8ff) },'
                 % (b, PARENTS[b], op[0], op[1], op[2], op[3], gr[0], gr[1], gr[2], gr[3]))
open(V4 + r'\grip_pose_cpp.txt', 'w').write('\n'.join(lines) + '\n')
print('\n'.join(lines))
