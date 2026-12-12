"""Render the menu cast and a replaceable courtyard plate from project-owned assets."""

import argparse
import math
import sys
from pathlib import Path

import bpy
from mathutils import Quaternion, Vector


ROOT = Path(__file__).resolve().parents[1]


def aim(obj, point):
    obj.rotation_euler = (Vector(point) - obj.location).to_track_quat("-Z", "Y").to_euler()


def pose(rig, action, frame):
    rig.animation_data.action = bpy.data.actions[action]
    bpy.context.scene.frame_set(frame)
    return {bone.name: bone.matrix_basis.copy() for bone in rig.pose.bones}


def freeze(rig, transforms):
    rig.animation_data_clear()
    for name, transform in transforms.items():
        rig.pose.bones[name].matrix_basis = transform


def tilt(rig, bone, degrees):
    joint = rig.pose.bones[bone]
    axis = joint.bone.matrix_local.to_3x3().inverted() @ Vector((1, 0, 0))
    joint.rotation_mode = "QUATERNION"
    joint.rotation_quaternion @= Quaternion(axis, math.radians(degrees))


def direct_bone(rig, bone, direction, palm_up=False):
    joint = rig.pose.bones[bone]
    bpy.context.view_layer.update()
    forward = Vector(direction).normalized()
    if palm_up:
        rotation = forward.to_track_quat("Y", "Z") @ Quaternion((0, 1, 0), math.pi)
    else:
        current = joint.matrix.to_quaternion()
        rotation = (current @ Vector((0, 1, 0))).rotation_difference(forward) @ current
    transform = rotation.to_matrix().to_4x4()
    transform.translation = joint.head
    joint.matrix = transform


def ground(rig, mesh):
    bpy.context.view_layer.update()
    evaluated = mesh.evaluated_get(bpy.context.evaluated_depsgraph_get())
    rig.location.z -= min((evaluated.matrix_world @ vertex.co).z for vertex in evaluated.data.vertices)


def stage_cast():
    bpy.ops.wm.open_mainfile(filepath=str(ROOT / "King/Generated/King_Rig.blend"))
    king = bpy.data.objects["KingRig"]
    king_mesh = bpy.data.objects["SK_King"]
    freeze(king, pose(king, "A_King_Idle", 1))
    direct_bone(king, "upperarm_r", (-.57, -.17, -.80))
    direct_bone(king, "forearm_r", (-.88, -.45, .05))
    direct_bone(king, "hand_r", (-.86, -.5, .10), palm_up=True)
    tilt(king, "head", 7)
    king.location = (.67, .17, 0.)
    king.rotation_euler.z = math.radians(-17)
    ground(king, king_mesh)

    with bpy.data.libraries.load(str(ROOT / "Goat/Generated/Goat_Rig.blend")) as (source, target):
        target.objects = ["GoatRig", "SK_Goat"]
        target.actions = ["A_Goat_Idle"]
    goat, goat_mesh = target.objects
    for obj in (goat, goat_mesh):
        bpy.context.scene.collection.objects.link(obj)
    freeze(goat, pose(goat, "A_Goat_Idle", 42))
    tilt(goat, "neck", 16)
    tilt(goat, "head", 13)
    tilt(goat, "ear_l", -16)
    tilt(goat, "ear_r", -17)
    goat.location = (-.69, -.43, 0.)
    goat.rotation_euler.z = math.radians(26)
    ground(goat, goat_mesh)
    return king_mesh, goat_mesh


def material(name, rgb):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*rgb, 1)
    mat.use_nodes = True
    surface = next(node for node in mat.node_tree.nodes if node.type == "BSDF_PRINCIPLED")
    surface.inputs["Base Color"].default_value = mat.diffuse_color
    surface.inputs["Roughness"].default_value = .83
    return mat


def stone(name, center, size, mat, bevel=.025):
    bpy.ops.mesh.primitive_cube_add(size=1, location=center)
    obj = bpy.context.object
    obj.name = name
    obj.scale = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    obj.data.materials.append(mat)
    if bevel:
        mod = obj.modifiers.new("Soft masonry edges", "BEVEL")
        mod.width = bevel
        mod.segments = 2
        obj.modifiers.new("Weighted stone normals", "WEIGHTED_NORMAL")
    return obj


def arch_block(name, start, end, mat):
    vertices = [(0.47 + r * math.cos(angle), y, 1.03 + r * math.sin(angle))
                for y in (1.25, 1.65) for angle in (start, end) for r in (1.36, 1.64)]
    faces = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(vertices, [], faces)
    mesh.materials.append(mat)
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    bevel = obj.modifiers.new("Soft stone joints", "BEVEL")
    bevel.width = .018
    bevel.segments = 2


def courtyard():
    sand = material("Warm paving", (.49, .30, .179))
    cream = material("Carved limestone", (.62, .40, .245))
    shade = material("Limestone in shade", (.54, .33, .207))
    masonry = material("Ochre wall", (.33, .176, .094))
    distant = material("Warm plaster in sunlight", (.60, .353, .174))
    stone("Courtyard floor", (0, 2, -.09), (20, 20, .14), sand, 0)
    for row in range(-2, 5):
        for col in range(-4, 5):
            x = col * 1.32 + .66 * (row % 2)
            tile = cream if (row + 2 * col) % 7 == 0 else sand
            stone("Paving slab", (x, row * 1.12, -.046), (1.308, 1.108, .08), tile, .013)
    for side in (-1, 1):
        x = .47 + side * 1.51
        for row in range(3):
            stone("Gateway pier", (x, 1.45, .172 + row * .346), (.29, .41, .338), cream if row != 1 else shade)
        stone("Pier base", (x, 1.40, .088), (.45, .54, .174), shade)
        for row in range(7):
            stone("Outer wall course", (.47 + side * (3.53 + .11 * (row % 2)), 1.53, .18 + row * .36),
                  (3.75, .41, .353), masonry)
    for index in range(12):
        arch_block("Arch voussoir", index * math.pi / 12 + .004, (index + 1) * math.pi / 12 - .004,
                   shade if index % 5 == 3 else cream)
    stone("Sunlit far wall", (.6, 4.25, 1.65), (8, .25, 3.3), distant)
    stone("Far wall plinth", (.6, 4.04, .23), (8, .17, .46), shade)
    stone("Far wall ledge", (.6, 4.07, 1.46), (8, .1, .10), cream)


def light(name, position, focus, watts, size, color):
    data = bpy.data.lights.new(name, "AREA")
    data.energy = watts
    data.shape = "DISK"
    data.size = size
    data.color = color
    obj = bpy.data.objects.new(name, data)
    bpy.context.scene.collection.objects.link(obj)
    obj.location = position
    aim(obj, focus)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--cast-only", action="store_true", help="Render just the characters and their contact shadows")
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
    args.out.mkdir(parents=True, exist_ok=True)

    cast = stage_cast()
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 32
    scene.cycles.use_denoising = True
    scene.render.resolution_x = 1140
    scene.render.resolution_y = 1080
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.exposure = .35
    scene.world = bpy.data.worlds.new("Warm ambient")
    scene.world.use_nodes = True
    world = next(node for node in scene.world.node_tree.nodes if node.type == "BACKGROUND")
    world.inputs["Color"].default_value = (.61, .71, .86, 1)
    world.inputs["Strength"].default_value = .31
    camera = bpy.data.objects.new("Menu camera", bpy.data.cameras.new("Menu camera"))
    scene.collection.objects.link(camera)
    camera.data.type = "ORTHO"
    camera.data.ortho_scale = 3.37
    camera.location = (.27, -6.8, 2.40)
    aim(camera, (.20, 0., 1.19))
    scene.camera = camera
    light("Warm key", (-3.4, -4.4, 5.2), (0, 0, .8), 650, 3.0, (1., .79, .58))
    light("Soft portrait fill", (2.7, -3.1, 2.0), (.3, 0, 1.2), 260, 3.1, (.76, .83, 1.))
    light("Crown rim", (2.2, 1.12, 4.3), (.3, 0, 1.1), 620, 2.1, (1., .64, .35))

    shadow = stone("Foreground contact shadows", (0, 0, -.09), (20, 20, .14), material("Shadow plane", (.5, .5, .5)), 0)
    shadow.is_shadow_catcher = True
    scene.render.film_transparent = True
    scene.render.filepath = str(args.out.resolve() / "T_MenuCharacters.png")
    bpy.ops.render.render(write_still=True)
    if args.cast_only:
        return
    for obj in (*cast, shadow):
        obj.hide_render = True
    courtyard()
    scene.render.film_transparent = False
    scene.render.filepath = str(args.out.resolve() / "T_MenuCourtyard.png")
    bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    main()
