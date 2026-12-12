"""Export the checked-in DevB king LOD0 and the four textures it uses."""

from pathlib import Path

import unreal as ue


ROOT = "/Game/Scapegoat/Art/Characters/King"
OUTPUT = Path(ue.Paths.project_dir()).resolve() / "CharacterSource" / "King" / "Recovered"


def export(asset, path, exporter, options=None):
    task = ue.AssetExportTask()
    task.object = asset
    task.filename = str(path)
    task.exporter = exporter
    task.automated = True
    task.prompt = False
    task.replace_identical = True
    if options:
        task.options = options
    if not ue.Exporter.run_asset_export_task(task) or not path.is_file():
        raise RuntimeError(f"Failed to export {asset.get_path_name()} to {path}")


def main():
    OUTPUT.mkdir(parents=True, exist_ok=True)
    mesh = ue.load_asset(ROOT + "/Meshes/SM_King")
    material = ue.load_asset(ROOT + "/Materials/M_King")
    if not isinstance(mesh, ue.StaticMesh) or not isinstance(material, ue.Material):
        raise RuntimeError("The exact DevB king mesh and material must be installed first")
    slots = mesh.get_editor_property("static_materials")
    if len(slots) != 1 or slots[0].material_interface != material:
        raise RuntimeError(f"Unexpected DevB king material slots: {slots}")
    options = ue.FbxExportOption()
    options.set_editor_property("level_of_detail", False)
    options.set_editor_property("collision", False)
    export(mesh, OUTPUT / "DevB_King_LOD0.fbx", ue.StaticMeshExporterFBX(), options)
    for role, prop in (("Color", "MP_BASE_COLOR"), ("Normal", "MP_NORMAL"),
                       ("Roughness", "MP_ROUGHNESS"), ("Metallic", "MP_METALLIC")):
        node = ue.MaterialEditingLibrary.get_material_property_input_node(material, getattr(ue.MaterialProperty, prop))
        texture = node.get_editor_property("texture") if isinstance(node, ue.MaterialExpressionTextureSample) else None
        if not isinstance(texture, ue.Texture2D):
            raise RuntimeError(f"DevB king has an unexpected {role} material input: {node}")
        export(texture, OUTPUT / f"King_{role}.png", ue.TextureExporterPNG())
        ue.log(f"SG-22 {role} recovered from {texture.get_path_name()}")
    ue.log(f"SG-22 DevB static LOD0 bounds: {mesh.get_bounding_box()}")


if __name__ == "__main__":
    main()
