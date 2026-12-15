import json, unreal

OUT = r'D:\Common\Data\agents\temp\satisfactory-mods\concepts\v4'
import os
os.makedirs(OUT, exist_ok=True)

skel = unreal.load_asset('/Game/FactoryGame/Character/Player/Mesh/1PCharacter_Skeleton.1PCharacter_Skeleton')
mesh = unreal.load_asset('/Game/FactoryGame/Character/Player/Mesh/SK_Pioneer_1P_01.SK_Pioneer_1P_01')
seq = unreal.load_asset('/Game/FactoryGame/Character/Player/Animation/FirstPerson/OneHandEquipmentIdle_01.OneHandEquipmentIdle_01')
out = {}

def tf_dict(t):
    tr = t.get_editor_property('translation'); r = t.get_editor_property('rotation'); s = t.get_editor_property('scale3d')
    return {'t': [tr.x, tr.y, tr.z], 'r': [r.x, r.y, r.z, r.w], 's': [s.x, s.y, s.z]}

try:
    out['mesh_bounds'] = str(mesh.get_bounds())
    out['mesh_skeleton'] = str(mesh.get_editor_property('skeleton'))
    out['bone_count'] = mesh.get_num_bones() if hasattr(mesh, 'get_num_bones') else None
except Exception as e:
    out['mesh_err'] = str(e)

try:
    ref = skel.get_reference_pose()
    names = [str(n) for n in ref.get_bone_names()]
    out['bone_names'] = names
    bones = {}
    for n in names:
        try:
            t = ref.get_bone_pose(unreal.Name(n))
            bones[n] = tf_dict(t)
        except Exception as e:
            bones[n] = {'err': str(e)}
    out['ref'] = bones
except Exception as e:
    out['ref_err'] = str(e)

try:
    nframes = int(unreal.AnimationLibrary.get_num_frames(seq))
    out['seq_frames'] = nframes
    pose = {}
    for b in ['ArmBase', 'ik_hand_gun', 'upperarm_r', 'lowerarm_r', 'lowerarm_twist_01_r', 'hand_r',
              'thumb_01_r', 'thumb_02_r', 'thumb_03_r', 'index_01_r', 'index_02_r', 'index_03_r',
              'middle_01_r', 'middle_02_r', 'middle_03_r', 'ring_01_r', 'ring_02_r', 'ring_03_r',
              'pinky_01_r', 'pinky_02_r', 'pinky_03_r',
              'upperarm_l', 'lowerarm_l', 'hand_l']:
        try:
            t = unreal.AnimationLibrary.get_bone_pose_for_frame(seq, unreal.Name(b), 0, False)
            pose[b] = tf_dict(t)
        except Exception as e:
            pose[b] = {'err': str(e)}
    out['idle_pose'] = pose
except Exception as e:
    out['seq_err'] = str(e)

with open(OUT + r'\skeleton_dump.json', 'w', encoding='utf-8') as f:
    json.dump(out, f, indent=1)
print('DUMP_DONE bone_count', len(out.get('bone_names', [])), 'mesh_bounds', out.get('mesh_bounds'))
