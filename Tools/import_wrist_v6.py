import json, unreal

SRC = r'D:\Common\Data\agents\temp\satisfactory-mods\concepts\v4'
MESH_DEST = '/AsgGrapplingHook/Meshes/WristV4'
MAT_SRC = '/AsgGrapplingHook/Materials/WristV4'
RESULT = SRC + r'\import-v6-result.json'

eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([MESH_DEST, MAT_SRC], force_rescan=True)
result = {'meshes': {}}

files = {
    'SM_WristForearmV4': 'SM_WristForearmV4.obj',
    'SM_WristHandV4': 'SM_WristHandV4.obj',
    'SM_WristReelV4': 'SM_WristReelV4.obj',
    'SM_WristSpringV4': 'SM_WristSpringV4.obj',
    'SM_WristSpringSeatV4': 'SM_WristSpringSeatV4.obj',
}
for name, fn in files.items():
    path = MESH_DEST + '/' + name
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    task = unreal.AssetImportTask()
    task.filename = SRC + '\\' + fn
    task.destination_path = MESH_DEST
    task.destination_name = name
    task.automated = True
    task.save = True
    task.replace_existing = True
    options = unreal.FbxImportUI()
    options.import_mesh = True
    options.import_as_skeletal = False
    options.import_materials = False
    options.import_textures = False
    task.options = options
    asset_tools.import_asset_tasks([task])
    mesh = unreal.load_asset(path + '.' + name) or eal.load_asset(path)
    info = {'class': mesh.get_class().get_name() if mesh else None, 'paths': list(task.imported_object_paths)}
    if mesh and isinstance(mesh, unreal.StaticMesh):
        sm = mesh.get_editor_property('static_materials')
        info['slots_before'] = [str(m.material_slot_name) for m in sm]
        new_sm = []
        missing = []
        for m in sm:
            slot = str(m.material_slot_name)
            key = slot.split('.')[0]
            nm = unreal.StaticMaterial()
            nm.material_slot_name = m.material_slot_name
            mat = unreal.load_asset(MAT_SRC + '/M_WristV4_' + key + '.M_WristV4_' + key)
            if mat is None:
                missing.append(key)
            nm.material_interface = mat
            new_sm.append(nm)
        mesh.set_editor_property('static_materials', new_sm)
        eal.save_loaded_asset(mesh)
        info['missing'] = missing
        info['slots_after'] = [(str(m.material_slot_name), str(m.material_interface.get_path_name()) if m.material_interface else None)
                               for m in mesh.get_editor_property('static_materials')]
        info['bounds'] = str(mesh.get_bounds())
    result['meshes'][name] = info

with open(RESULT, 'w', encoding='utf-8') as f:
    json.dump(result, f, ensure_ascii=False, indent=2)
print('WRIST_V6_IMPORT_DONE', {k: (v.get('class'), v.get('missing')) for k, v in result['meshes'].items()})
