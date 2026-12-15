import json, unreal, traceback

OUT = r'D:\Common\Data\agents\temp\satisfactory-mods\concepts\v4\ref_curves.json'
BASE = '/Game/FactoryGame/Character/Player/Animation/FirstPerson/'
SEQS = [
    'OneHandEquipmentIdle_01', 'OneHandEquipmentJumpStart_01', 'OneHandEquipmentJumpIdle_01',
    'RebargunIdle_01', 'RebargunRunFwd_01', 'RebargunSprint_01', 'RebargunJumpStart_01', 'RebargunJumpIdle_01',
    'RebargunPreLand_01', 'RebargunLand_01',
    'ShockShankIdle_01', 'ShockShankRunFwd_01', 'ShockShankSprint_01', 'ShockShankJumpStart_01',
    'ShockShankJumpIdle_01', 'ShockShankPreLand_01', 'ShockShankLand_01',
    'JumpFalling_01', 'JumpFalling_02', 'JumpIdle', 'JumpStart',
]
BONES = ['ArmBase', 'ik_hand_root', 'ik_hand_gun', 'clavicle_r', 'upperarm_r', 'lowerarm_r', 'hand_r']
out = {}
for name in SEQS:
    d = {'frames': {}}
    try:
        seq = unreal.load_asset(BASE + name + '.' + name)
        if not seq:
            d['err'] = 'not found'
            out[name] = d
            continue
        nf = int(unreal.AnimationLibrary.get_num_frames(seq))
        try:
            pl = float(seq.get_play_length())
        except Exception:
            pl = float(seq.get_editor_property('play_length'))
        d['num_frames'] = nf
        d['play_length'] = pl
        for f in range(nf):
            fr = {}
            for b in BONES:
                try:
                    t = unreal.AnimationLibrary.get_bone_pose_for_frame(seq, unreal.Name(b), f, False)
                    tr = t.get_editor_property('translation'); r = t.get_editor_property('rotation'); s = t.get_editor_property('scale3d')
                    fr[b] = {'t': [tr.x, tr.y, tr.z], 'r': [r.x, r.y, r.z, r.w], 's': [s.x, s.y, s.z]}
                except Exception as e:
                    fr[b] = {'err': str(e)}
            d['frames'][str(f)] = fr
        out[name] = d
    except Exception:
        d['err'] = traceback.format_exc()
        out[name] = d
with open(OUT, 'w', encoding='utf-8') as f:
    json.dump(out, f)
print('REF_CURVES_DONE', len(out))
