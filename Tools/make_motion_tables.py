"""Generate GrappleViewmodelMotion.cpp tables from the game's first-person reference curves
(ShockShank RunFwd/Sprint/JumpStart/JumpIdle, sampled relative to ShockShankIdle_01 frame 0).
Run/Sprint tables are zero-mean so the finalized rest pose is preserved; jump/air curves are absolute deltas.
"""
import json, math
import numpy as np

V4 = r'D:\Common\Data\agents\temp\satisfactory-mods\concepts\v4'
OUT = r'D:\SatisfactoryModding\StarterProject\Mods\AsgGrapplingHook\Source\AsgGrapplingHook\Private\Equipment\GrappleViewmodelMotion.cpp'
d = json.load(open(V4 + r'\ref_curves.json', encoding='utf-8'))
# Equip reference clips (OneHandEquipmentEquip_01 etc.) are dumped separately by dump_equip_curves.py.
d.update(json.load(open(V4 + r'\equip_curves.json', encoding='utf-8')))


def qmul(a, b):
    ax, ay, az, aw = a; bx, by, bz, bw = b
    return np.array([aw * bx + ax * bw + ay * bz - az * by,
                     aw * by - ax * bz + ay * bw + az * bx,
                     aw * bz + ax * by - ay * bx + az * bw,
                     aw * bw - ax * bx - ay * by - az * bz])


def qinv(q):
    return np.array([-q[0], -q[1], -q[2], q[3]])


def q_to_rot(q):
    x, y, z, w = q
    pitch = math.asin(max(-1.0, min(1.0, 2.0 * (w * y - z * x))))
    yaw = math.atan2(2.0 * (w * z + x * y), 1.0 - 2.0 * (y * y + z * z))
    roll = math.atan2(2.0 * (w * x + y * z), 1.0 - 2.0 * (x * x + y * y))
    return np.degrees([pitch, yaw, roll])


Ryaw = np.array([[0, 1, 0], [-1, 0, 0], [0, 0, 1]], float)  # mesh local -> camera axes
QYAW = np.array([0, 0, -math.sin(math.pi / 4), math.cos(math.pi / 4)])


def bone(seq, f, b='ik_hand_gun'):
    fr = d[seq]['frames'][str(f)][b]
    return np.array(fr['t'], float), np.array(fr['r'], float)


T0, Q0 = bone('ShockShankIdle_01', 0)


def delta_rows(seq, nf, base_seq='ShockShankIdle_01'):
    bt, bq = bone(base_seq, 0)
    rows = []
    for f in range(nf):
        t, q = bone(seq, f)
        dc = Ryaw @ (t - bt)
        dq = qmul(QYAW, qmul(qmul(q, qinv(bq)), qinv(QYAW)))
        rows.append(np.r_[dc, q_to_rot(dq)])
    return np.array(rows)


def zero_mean(rows):
    return rows - rows.mean(axis=0)


run = zero_mean(delta_rows('ShockShankRunFwd_01', 22))
sprint = zero_mean(delta_rows('ShockShankSprint_01', 18))
jump = delta_rows('ShockShankJumpStart_01', 17)
air = delta_rows('ShockShankJumpIdle_01', 59)
# Equip raise gesture from the game's Rebar Gun equip clip
# (RebargunEquip_01, 16 frames @ 30 fps = 0.533s), sampled relative to RebargunIdle_01 frame 0.
equip = delta_rows('RebargunEquip_01', 16, 'RebargunIdle_01')

# Air loop: resample to 16 evenly spaced keys over the full loop period (phase = f/59).
air_keys = []
for k in range(16):
    ph = k / 16.0
    f = ph * 59.0
    f0 = int(math.floor(f)) % 59
    f1 = (f0 + 1) % 59
    a = f - math.floor(f)
    air_keys.append(air[f0] * (1 - a) + air[f1] * a)
air_keys = np.array(air_keys)
air_keys[-1] = air_keys[0] + (air_keys[-1] - air_keys[0])  # keep last key as phase 15/16 sample


def cpp_array(name, rows):
    lines = ['static const FGrappleMotionKey %s[] =' % name, '{']
    for r in rows:
        lines.append('\t{ %.4ff, %.4ff, %.4ff, %.4ff, %.4ff, %.4ff, %.4ff },' % tuple(r))
    lines.append('};')
    return '\n'.join(lines)


cpp = '''#include "Equipment/GrappleViewmodelMotion.h"

namespace
{
\tstruct FGrappleMotionKey
\t{
\t\tfloat Phase;
\t\tfloat Forward;
\t\tfloat Right;
\t\tfloat Up;
\t\tfloat Pitch;
\t\tfloat Yaw;
\t\tfloat Roll;
\t};

''' + cpp_array('GRunFwdKeys', np.column_stack([np.arange(22) / 22.0, run])) + '\n\n' \
    + cpp_array('GSprintKeys', np.column_stack([np.arange(18) / 18.0, sprint])) + '\n\n' \
    + cpp_array('GJumpStartKeys', np.column_stack([np.arange(17) / 16.0, jump])) + '\n\n' \
    + cpp_array('GAirLoopKeys', np.column_stack([np.arange(16) / 16.0, air_keys])) + '\n\n' \
    + cpp_array('GEquipKeys', np.column_stack([np.arange(16) / 15.0, equip])) + '''

\tFGrappleViewmodelOffset SampleKeys(const FGrappleMotionKey* Keys, int32 Count, float Phase, bool bLoop)
\t{
\t\tFGrappleViewmodelOffset Out;
\t\tif (Count <= 0)
\t\t{
\t\t\treturn Out;
\t\t}
\t\tPhase = FMath::Clamp(Phase, 0.f, 1.f);
\t\tint32 Index = 0;
\t\twhile (Index + 1 < Count && Phase > Keys[Index + 1].Phase)
\t\t{
\t\t\t++Index;
\t\t}
\t\tconst int32 NextIndex = (Index + 1 < Count) ? (Index + 1) : (bLoop ? 0 : Count - 1);
\t\tconst float T0 = Keys[Index].Phase;
\t\tfloat T1 = Keys[NextIndex].Phase;
\t\tif (bLoop && NextIndex == 0)
\t\t{
\t\t\tT1 += 1.f;
\t\t}
\t\tconst float Alpha = (T1 > T0) ? FMath::Clamp((Phase - T0) / (T1 - T0), 0.f, 1.f) : 1.f;
\t\tOut.Forward = FMath::Lerp(Keys[Index].Forward, Keys[NextIndex].Forward, Alpha);
\t\tOut.Right = FMath::Lerp(Keys[Index].Right, Keys[NextIndex].Right, Alpha);
\t\tOut.Up = FMath::Lerp(Keys[Index].Up, Keys[NextIndex].Up, Alpha);
\t\tOut.Pitch = FMath::Lerp(Keys[Index].Pitch, Keys[NextIndex].Pitch, Alpha);
\t\tOut.Yaw = FMath::Lerp(Keys[Index].Yaw, Keys[NextIndex].Yaw, Alpha);
\t\tOut.Roll = FMath::Lerp(Keys[Index].Roll, Keys[NextIndex].Roll, Alpha);
\t\treturn Out;
\t}
}

FGrappleViewmodelOffset GrappleViewmodelMotion::SampleRun(float Phase, bool bSprint)
{
\tPhase = Phase - FMath::FloorToFloat(Phase);
\tif (bSprint)
\t{
\t\treturn SampleKeys(GSprintKeys, UE_ARRAY_COUNT(GSprintKeys), Phase, true);
\t}
\treturn SampleKeys(GRunFwdKeys, UE_ARRAY_COUNT(GRunFwdKeys), Phase, true);
}

FGrappleViewmodelOffset GrappleViewmodelMotion::SampleJumpStart(float Age)
{
\tconst float Phase = FMath::Clamp(Age / JumpStartDuration, 0.f, 1.f);
\treturn SampleKeys(GJumpStartKeys, UE_ARRAY_COUNT(GJumpStartKeys), Phase, false);
}

FGrappleViewmodelOffset GrappleViewmodelMotion::SampleAirLoop(float Phase)
{
\tPhase = Phase - FMath::FloorToFloat(Phase);
\treturn SampleKeys(GAirLoopKeys, UE_ARRAY_COUNT(GAirLoopKeys), Phase, true);
}

FGrappleViewmodelOffset GrappleViewmodelMotion::SampleEquip(float Age)
{
\tconst float Phase = FMath::Clamp(Age / EquipDuration, 0.f, 1.f);
\treturn SampleKeys(GEquipKeys, UE_ARRAY_COUNT(GEquipKeys), Phase, false);
}
'''
open(OUT, 'w', encoding='utf-8').write(cpp)
print('wrote', OUT, 'run mean', np.round(run.mean(0), 4), 'jump end', np.round(jump[-1], 2), 'air start', np.round(air[0], 2))
