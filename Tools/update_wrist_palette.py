import json, unreal

MAT_DEST = '/AsgGrapplingHook/Materials/WristV4'
RESULT = r'D:\Common\Data\agents\temp\satisfactory-mods\concepts\v4\palette-result.json'
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([MAT_DEST], force_rescan=True)
result = {}

# Actual Xeno-Zapper assets: SK_ShockShank_01 -> MI_XenoBasher_01 (1P: MI_XenoBasher_01_1p) -> MM_FactoryBaked,
# textures TX_Xeno_BC / TX_Xeno_N / TX_Xeno_Refl / TX_Xeno_AOMasks.
# Palette tuned against the same-angle/same-time in-game screenshot pixel clusters of Xeno-Zapper:
# housing burnt orange-yellow sRGB ~#be7732 (lin ~0.515,0.183,0.032), ribs near-black #0b0d0d,
# grip/collar dark blue-black, metal cool dark gray.
PALETTE = {
    'Yellow': ((0.52, 0.160, 0.022), 0.15, 0.50),
    'YellowBright': ((0.68, 0.250, 0.035), 0.20, 0.42),
    'YellowDark': ((0.24, 0.065, 0.010), 0.15, 0.55),
    'BlackRubber': ((0.014, 0.016, 0.024), 0.0, 0.72),
    'BlackMetal': ((0.012, 0.014, 0.020), 0.45, 0.48),
    'Gunmetal': ((0.035, 0.038, 0.052), 0.80, 0.42),
    'Steel': ((0.11, 0.11, 0.14), 0.85, 0.38),
    'SteelBright': ((0.24, 0.235, 0.27), 0.90, 0.30),
    'SteelDark': ((0.050, 0.052, 0.066), 0.80, 0.42),
    'DarkPanel': ((0.008, 0.010, 0.016), 0.25, 0.38),
    'DarkPanelEdge': ((0.035, 0.038, 0.050), 0.50, 0.40),
    'Cable': ((0.018, 0.022, 0.032), 0.35, 0.50),
    'CableLight': ((0.080, 0.085, 0.110), 0.45, 0.46),
    'WarningBlack': ((0.005, 0.005, 0.006), 0.10, 0.52),
    'OrangeHot': ((0.70, 0.26, 0.04), 0.25, 0.36),
}


def make_material(name, color, metallic, roughness, specular=0.5):
    path = MAT_DEST + '/' + name
    mat = None
    if eal.does_asset_exist(path):
        mat = unreal.load_asset(path + '.' + name)
    if mat is None:
        raise RuntimeError('missing material ' + name)
    try:
        mel.delete_all_material_expressions(mat)
    except Exception:
        pass
    base = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -420, -80)
    base.set_editor_property('constant', unreal.LinearColor(color[0], color[1], color[2], 1.0))
    mel.connect_material_property(base, '', unreal.MaterialProperty.MP_BASE_COLOR)
    for prop, val, y in ((unreal.MaterialProperty.MP_METALLIC, metallic, 60),
                         (unreal.MaterialProperty.MP_ROUGHNESS, roughness, 140),
                         (unreal.MaterialProperty.MP_SPECULAR, specular, 220)):
        expr = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -420, y)
        expr.set_editor_property('r', float(val))
        mel.connect_material_property(expr, '', prop)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    result[name] = {'color': color, 'metallic': metallic, 'roughness': roughness}


for key, (col, met, rough) in PALETTE.items():
    make_material('M_WristV4_' + key, col, met, rough)
with open(RESULT, 'w', encoding='utf-8') as f:
    json.dump(result, f, indent=1)
print('PALETTE_UPDATED', len(result))
