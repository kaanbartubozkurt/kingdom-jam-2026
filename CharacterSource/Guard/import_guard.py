"""Import the SG-23 skeletal guard, keeping DevB's Unreal packages intact."""

import sys
from pathlib import Path

import unreal as ue


ROOT = "/Game/Scapegoat/Art/Characters/Guardian"
RIG = ROOT + "/Rig"
ANIMATION = ROOT + "/Animation"
SOURCE = Path(ue.Paths.project_dir()).resolve() / "CharacterSource" / "Guard" / "Generated"
CLIPS = ("Idle", "Walk", "Run", "Windup", "Attack", "LightHit", "Knockdown", "RecoveryBack", "RecoveryFront")


def save(asset):
    if not ue.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {asset}")


def import_fbx(name, folder, skeleton=None):
    task = ue.AssetImportTask()
    task.filename = str(SOURCE / (name + ".fbx"))
    task.destination_path = folder
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.replace_existing_settings = True
    task.save = False
    task.factory = ue.FbxFactory()
    options = ue.FbxImportUI()
    options.automated_import_should_detect_type = False
    options.import_materials = False
    options.import_textures = False
    options.import_as_skeletal = True
    options.import_mesh = skeleton is None
    options.import_animations = skeleton is not None
    options.skeleton = skeleton
    options.original_import_type = ue.FBXImportType.FBXIT_SKELETAL_MESH
    options.mesh_type_to_import = (ue.FBXImportType.FBXIT_ANIMATION if skeleton
                                   else ue.FBXImportType.FBXIT_SKELETAL_MESH)
    if skeleton:
        settings = options.anim_sequence_import_data
        settings.set_editor_property("use_default_sample_rate", False)
        settings.set_editor_property("custom_sample_rate", 60)
        settings.set_editor_property("animation_length", ue.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    else:
        options.create_physics_asset = False
        settings = options.skeletal_mesh_import_data
        settings.set_editor_property("use_t0_as_ref_pose", False)
        settings.set_editor_property("normal_import_method", ue.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS)
    settings.set_editor_property("convert_scene", True)
    settings.set_editor_property("convert_scene_unit", True)
    settings.set_editor_property("force_front_x_axis", False)
    task.options = options
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    asset = ue.load_asset(folder + "/" + name)
    expected_type = ue.AnimSequence if skeleton else ue.SkeletalMesh
    if not isinstance(asset, expected_type) or asset not in task.get_objects():
        raise RuntimeError(f"FBX import did not produce {folder}/{name}: {task.get_objects()}")
    return asset


def main():
    ue.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")
    material_path = RIG + "/M_Guard_Skinned"
    if ue.EditorAssetLibrary.does_asset_exist(material_path):
        material = ue.load_asset(material_path)
    else:
        material = ue.EditorAssetLibrary.duplicate_asset(ROOT + "/Materials/M_Guardian", material_path)
        ue.MaterialEditingLibrary.set_material_usage(material, ue.MaterialUsage.MATUSAGE_SKELETAL_MESH)
        save(material)
    for path in (ROOT + "/Meshes/SM_Guard", "/Game/Scapegoat/Art/Characters/GuardSpear/Meshes/SM_GuardSpear"):
        source = ue.load_asset(path)
        ue.log(f"SG-23 checkpoint {path}: {source.get_bounding_box()}, {source.get_material(0).get_path_name()}")
    if "-SG23InspectOnly" in ue.SystemLibrary.get_command_line().split():
        return
    mesh = import_fbx("SK_Guard", RIG)
    materials = mesh.get_editor_property("materials")
    if len(materials) != 1:
        raise RuntimeError(f"Expected one guard material slot, found {len(materials)}")
    slot = materials[0]
    slot.material_interface = material
    materials[0] = slot
    mesh.set_editor_property("materials", materials)
    skeleton = mesh.get_editor_property("skeleton")
    save(skeleton)
    save(mesh)
    for clip in CLIPS:
        sequence = import_fbx("A_Guard_" + clip, ANIMATION, skeleton)
        sequence.set_editor_property("enable_root_motion", False)
        save(sequence)
        ue.log(f"SG-23 {clip}: {sequence.get_play_length():.3f}s")


if __name__ == "__main__":
    main()
