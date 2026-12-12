"""Import the SG-21 Blender exports with Unreal's legacy FBX importer."""

from pathlib import Path

import unreal as ue


ROOT = "/Game/Scapegoat/Art/Characters/Goat"
RIG = ROOT + "/Rig"
ANIM = ROOT + "/Animation"
SOURCE = Path(ue.Paths.project_dir()).resolve() / "CharacterSource" / "Goat" / "Generated"
CLIPS = ("Idle", "Walk", "Run", "Sprint", "Headbutt", "Jump", "Land", "Damage", "Bleat")


def import_fbx(name, folder, skeleton=None):
    task = ue.AssetImportTask()
    task.set_editor_property("filename", str(SOURCE / (name + ".fbx")))
    task.set_editor_property("destination_path", folder)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("replace_existing_settings", True)
    task.set_editor_property("save", False)
    options = ue.FbxImportUI()
    options.set_editor_property("automated_import_should_detect_type", False)
    options.set_editor_property("import_textures", False)
    options.set_editor_property("import_materials", False)
    options.set_editor_property("import_as_skeletal", True)
    options.set_editor_property("import_mesh", skeleton is None)
    options.set_editor_property("import_animations", skeleton is not None)
    options.set_editor_property("skeleton", skeleton)
    options.set_editor_property("original_import_type", ue.FBXImportType.FBXIT_SKELETAL_MESH)
    options.set_editor_property("mesh_type_to_import", ue.FBXImportType.FBXIT_SKELETAL_MESH
                                if skeleton is None else ue.FBXImportType.FBXIT_ANIMATION)
    if skeleton:
        settings = options.get_editor_property("anim_sequence_import_data")
        settings.set_editor_property("use_default_sample_rate", False)
        settings.set_editor_property("custom_sample_rate", 60)
        settings.set_editor_property("animation_length", ue.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    else:
        settings = options.get_editor_property("skeletal_mesh_import_data")
        settings.set_editor_property("update_skeleton_reference_pose", True)
        settings.set_editor_property("use_t0_as_ref_pose", False)
        settings.set_editor_property("normal_import_method", ue.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS)
    settings.set_editor_property("convert_scene", True)
    settings.set_editor_property("convert_scene_unit", True)
    settings.set_editor_property("force_front_x_axis", False)
    task.set_editor_property("factory", ue.FbxFactory())
    task.set_editor_property("options", options)
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    expected_type = ue.AnimSequence if skeleton else ue.SkeletalMesh
    expected = ue.load_asset(folder + "/" + name)
    if not isinstance(expected, expected_type) or expected not in task.get_objects():
        raise RuntimeError(f"FBX import did not produce {folder}/{name}: {task.get_objects()}")
    return expected


def save(asset):
    if not ue.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError("Could not save " + asset.get_path_name())


def main():
    ue.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")
    if ue.SystemLibrary.get_console_variable_bool_value("Interchange.FeatureFlags.Import.FBX"):
        raise RuntimeError("The goat export requires the legacy FBX importer")
    if not all((SOURCE / (name + ".fbx")).is_file()
               for name in ("SK_Goat", *("A_Goat_" + clip for clip in CLIPS))):
        raise RuntimeError("Run produce_goat.py before importing")
    material_source = ROOT + "/Materials/M_Goat"
    material_path = RIG + "/M_Goat_Skinned"
    if ue.EditorAssetLibrary.does_asset_exist(material_path):
        material = ue.load_asset(material_path)
    else:
        material = ue.EditorAssetLibrary.duplicate_asset(material_source, material_path)
    if material is None:
        raise RuntimeError("DevB's M_Goat material must be present")
    ue.MaterialEditingLibrary.set_material_usage(material, ue.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    save(material)
    mesh = import_fbx("SK_Goat", RIG)
    if not isinstance(mesh.get_editor_property("asset_import_data"), ue.FbxSkeletalMeshImportData):
        raise RuntimeError("The skeletal goat was not imported with the legacy FBX pipeline")
    materials = mesh.get_editor_property("materials")
    if len(materials) != 1:
        raise RuntimeError(f"Expected one material slot, found {len(materials)}")
    slot = materials[0]
    slot.set_editor_property("material_interface", material)
    materials[0] = slot
    mesh.set_editor_property("materials", materials)
    if mesh.get_editor_property("materials")[0].get_editor_property("material_interface") != material:
        raise RuntimeError("The skeletal material assignment did not stick")
    skeleton = mesh.get_editor_property("skeleton")
    save(mesh)
    save(skeleton)
    physics = mesh.get_editor_property("physics_asset")
    if physics:
        save(physics)
    for clip in CLIPS:
        sequence = import_fbx("A_Goat_" + clip, ANIM, skeleton)
        sequence.set_editor_property("enable_root_motion", False)
        save(sequence)
        ue.log(f"SG-21 {clip}: {sequence.get_play_length():.3f}s")

if __name__ == "__main__":
    main()
