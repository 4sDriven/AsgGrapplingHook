# Asset / pose generator scripts (reference)

These Python scripts were used to generate the wrist viewmodel meshes/animation and import/palette them into the Unreal project. They were originally run from a temporary workspace (`D:\Common\Data\agents\temp\satisfactory-mods\concepts`), so the paths inside them are absolute and point to intermediate JSON/OBJ files that are not part of this repository. Adjust the paths if you want to rerun them.

| Script | Purpose |
|---|---|
| `build_wrist_v6.py` | builds the v6 wrist/forearm/reel/hand/spring/seat OBJ meshes and `meta_v6.json` (loads mesh helpers from `build_wrist_v3.py`; falls back to the copy next to itself) |
| `build_wrist_v3.py` | mesh-builder helper library (`Mesh`, `add_box` with fixed chamfer winding, `add_cyl`, `add_tube`, ...) |
| `import_wrist_v6.py` | imports those OBJ meshes into `/AsgGrapplingHook/Meshes/WristV4` and rebinds `M_WristV4_*` materials |
| `update_wrist_palette.py` | updates the `M_WristV4_*` material palette to the Zapper colors |
| `solve_pose_v5.py` | solves the right-arm viewmodel pose and open-hand/thumb pose (`pose.json`) |
| `create_wrist_pose_v4.py` | writes `pose.json` into `/AsgGrapplingHook/Anim/ASG_WristPose` |
| `make_grip_pose.py` | generates the four-finger firing-grip rotation table (`grip_pose_cpp.txt`) used by `GrappleWristArmComponent.cpp` |
| `build_grapple_claw.py` / `import_grapple_claw.py` | builds and imports `SM_GrappleClaw` |
| `dump_skeleton_pose.py` / `dump_ref_curves.py` / `make_motion_tables.py` | dump reference skeleton/animation curves and generate `GrappleViewmodelMotion` tables |
| `render_v6_preview.py` | offline preview renderer for the viewmodel |
