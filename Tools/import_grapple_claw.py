import json, unreal

SRC = r'D:\Common\Data\agents\temp\satisfactory-mods\concepts\v4'
MESH_DEST = '/AsgGrapplingHook/Meshes/GrappleClaw'
MAT_SRC = '/AsgGrapplingHook/Materials/WristV4'
NAME = 'SM_GrappleClaw'
RESULT = SRC + r'\import-claw-result.json'

eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([MESH_DEST, MAT_SRC], force_rescan=True)
result = {}


def make_mat(name):
    return unreal.load_asset(MAT_SRC + '/M_WristV4_' + name + '.M_WristV4_' + name)


for del_path in [MESH_DEST + '/' + NAME]:
    if eal.does_asset_exist(del_path):
        eal.delete_asset(del_path)

task = unreal.AssetImportTask()
task.filename = SRC + r'\SM_GrappleClaw.obj'
task.destination_path = MESH_DEST
task.destination_name = NAME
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
mesh = unreal.load_asset(MESH_DEST + '/' + NAME + '.' + NAME) or eal.load_asset(MESH_DEST + '/' + NAME)
result['class'] = mesh.get_class().get_name() if mesh else None
result['paths'] = list(task.imported_object_paths)
if mesh and isinstance(mesh, unreal.StaticMesh):
    sm = mesh.get_editor_property('static_materials')
    slots_before = [str(m.material_slot_name) for m in sm]
    new_sm = []
    missing = []
    for m in sm:
        slot = str(m.material_slot_name)
        key = slot.split('.')[0]
        nm = unreal.StaticMaterial()
        nm.material_slot_name = m.material_slot_name
        mat = make_mat(key)
        if mat is None:
            missing.append(key)
        nm.material_interface = mat
        new_sm.append(nm)
    mesh.set_editor_property('static_materials', new_sm)
    eal.save_loaded_asset(mesh)
    result['slots_before'] = slots_before
    result['missing'] = missing
    result['slots_after'] = [(str(m.material_slot_name), str(m.material_interface.get_path_name()) if m.material_interface else None)
                             for m in mesh.get_editor_property('static_materials')]
    result['bounds'] = str(mesh.get_bounds())

with open(RESULT, 'w', encoding='utf-8') as f:
    json.dump(result, f, ensure_ascii=False, indent=2)
print('GRAPPLE_CLAW_IMPORT_DONE', result.get('class'), 'missing', result.get('missing'))
