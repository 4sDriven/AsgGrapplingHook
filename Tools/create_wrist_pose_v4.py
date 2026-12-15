import json, unreal

V4 = r'D:\Common\Data\agents\temp\satisfactory-mods\concepts\v4'
pose = json.load(open(V4 + r'\pose.json'))
SRC = '/Game/FactoryGame/Character/Player/Animation/FirstPerson/OneHandEquipmentIdle_01'
DST = '/AsgGrapplingHook/Anim/ASG_WristPose'
out = {}

tracks = {
    'ik_hand_root': [0.0, 0.0, 0.0, 1.0],
    'ik_hand_gun': [0.0, 0.0, 0.0, 1.0],
    'clavicle_r': [0.0, 0.0, 0.0, 1.0],
    'upperarm_r': pose['q_upper'],
    'lowerarm_r': pose['q_lower'],
    'hand_r': pose['q_hand'],
    'upperarm_twist_01_r': [0.0, 0.0, 0.0, 1.0],
    'lowerarm_twist_01_r': [0.0, 0.0, 0.0, 1.0],
}
tracks.update(pose['bones'])
zero_translation_bones = {'ik_hand_root', 'ik_hand_gun', 'clavicle_r'}

eal = unreal.EditorAssetLibrary
unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous(['/AsgGrapplingHook/Anim'], force_rescan=True)
try:
    seq = None
    try:
        seq = unreal.load_asset(DST + '.ASG_WristPose')
    except Exception:
        seq = None
    if seq is None:
        if eal.does_asset_exist(DST):
            eal.delete_asset(DST)
        dup = eal.duplicate_asset(SRC, DST)
        out['dup'] = str(dup)
        if not dup:
            raise RuntimeError('duplicate failed')
        seq = dup
    else:
        out['dup'] = 'reused existing ' + str(seq)
    ctrl = seq.controller
    nframes = int(unreal.AnimationLibrary.get_num_frames(seq))
    out['num_frames'] = nframes
    base = {}
    for b in tracks:
        t = unreal.AnimationLibrary.get_bone_pose_for_frame(seq, b, 0, False)
        tr = t.get_editor_property('translation'); sc = t.get_editor_property('scale3d')
        base[b] = (tr, sc)
    ctrl.open_bracket(unreal.Text('ASG Wrist Pose v4'), False)
    for b, q in tracks.items():
        tr, sc = base[b]
        if b in zero_translation_bones:
            tr = unreal.Vector(0.0, 0.0, 0.0)
        pos = [unreal.Vector(tr.x, tr.y, tr.z)] * nframes
        rots = [unreal.Quat(x=q[0], y=q[1], z=q[2], w=q[3])] * nframes
        scl = [unreal.Vector(sc.x, sc.y, sc.z)] * nframes
        ok = ctrl.set_bone_track_keys(unreal.Name(b), pos, rots, scl, False)
        out[b + '_set'] = bool(ok)
    ctrl.close_bracket(False)
    eal.save_loaded_asset(seq)
    for b in ('upperarm_r', 'lowerarm_r', 'hand_r', 'index_01_r', 'middle_02_r', 'thumb_01_r'):
        t = unreal.AnimationLibrary.get_bone_pose_for_frame(seq, b, 0, False)
        r = t.get_editor_property('rotation')
        out[b + '_readback'] = [r.x, r.y, r.z, r.w]
    out['ok'] = True
except Exception as e:
    out['err'] = str(e)

with open(V4 + r'\anim-result.json', 'w', encoding='utf-8') as f:
    json.dump(out, f, indent=2)
print('WRIST_POSE_V4_DONE', out.get('ok'), out.get('err'))
