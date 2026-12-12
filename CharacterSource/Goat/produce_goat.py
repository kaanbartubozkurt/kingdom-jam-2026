"""Build the SG-21 rig and FBX files from the original packed Blender master."""

import argparse
import json
import math
import sys
from pathlib import Path

import bpy
from mathutils import Matrix, Vector


FPS = 60
BODY = {
    "root": (None, (0, 0, 0), (0, 0, .13)),
    "pelvis": ("root", (0, .245, .39), (0, .16, .43)),
    "spine": ("pelvis", (0, .16, .43), (0, -.09, .45)),
    "chest": ("spine", (0, -.09, .45), (0, -.23, .48)),
    "neck": ("chest", (0, -.23, .48), (0, -.37, .66)),
    "head": ("neck", (0, -.37, .66), (0, -.63, .58)),
    "jaw": ("head", (0, -.53, .57), (0, -.648, .443)),
    "tail": ("pelvis", (0, .316, .487), (0, .465, .584)),
    "horn_contact": ("head", (0, -.556, .851), (0, -.592, .851)),
    # Centres sit just inside the original crown, brow and nose surfaces.
    # Unreal sweeps these points as spheres through the evaluated strike pose.
    "contact_horn_l": ("head", (.181, -.306, .958), (.181, -.34, .958)),
    "contact_horn_r": ("head", (-.182, -.305, .959), (-.182, -.34, .959)),
    "contact_brow_l": ("head", (.150, -.497, .790), (.150, -.532, .790)),
    "contact_brow_r": ("head", (-.147, -.502, .791), (-.147, -.537, .791)),
    "contact_muzzle": ("head", (0, -.685, .539), (0, -.72, .539)),
}

# Landmarks use the master mesh's front (-Y), up (+Z) and side (+/- X) in metres.
LEGS = {
    "front": ((.138, -.222, .369), (.114, -.201, .210), (.107, -.177, .105),
              (.106, -.208, .046), (.108, -.263, .014)),
    "rear": ((.130, .227, .398), (.115, .181, .240), (.106, .295, .155),
             (.106, .261, .047), (.106, .203, .014)),
}
GAITS = {
    # Frame intervals, cm/s, contact fraction, lift in metres, phase by leg.
    "Walk": (36, 100, .51, .058, (0, .50, .75, .25)),
    "Run": (17, 500, .245, .108, (0, .50, .50, 0)),
    "Sprint": (14, 760, .195, .137, (.47, .57, 0, .12)),
}


def smooth(lo, hi, value):
    t = min(1.0, max(0.0, (value - lo) / (hi - lo)))
    return t * t * (3 - 2 * t)


def mix(weights, names, influence):
    return ({key: value * (1 - influence) for key, value in weights.items()}
            | {key: weights.get(key, 0) * (1 - influence) + value * influence
               for key, value in names.items()})


def add_bone(armature, name, parent, start, end):
    bone = armature.edit_bones.new(name)
    bone.head, bone.tail = start, end
    bone.roll = 0
    if parent:
        bone.parent = armature.edit_bones[parent]
    return bone


def build_rig(mesh):
    armature = bpy.data.armatures.new("GoatSkeleton")
    rig = bpy.data.objects.new("GoatRig", armature)
    bpy.context.collection.objects.link(rig)
    rig.show_in_front = True
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    for name, spec in BODY.items():
        add_bone(armature, name, *spec)
    add_bone(armature, "ear_l", "head", (.183, -.367, .703), (.323, -.293, .705))
    add_bone(armature, "ear_r", "head", (-.183, -.367, .703), (-.323, -.293, .705))
    legs = []
    for region, points in LEGS.items():
        for side, sign in (("l", 1), ("r", -1)):
            chain = [Vector((x * sign, y, z - .0009)) for x, y, z in points]
            names = tuple(f"{region}_{part}_{side}" for part in ("upper", "lower", "cannon", "hoof"))
            parent = "chest" if region == "front" else "pelvis"
            for name, start, end in zip(names, chain, chain[1:]):
                add_bone(armature, name, parent, start, end)
                parent = name
            legs.append((region, side, names, chain))
    bpy.ops.object.mode_set(mode="OBJECT")
    mesh.parent = rig
    skin = mesh.modifiers.new("GoatSkin", "ARMATURE")
    skin.object = rig
    return rig, legs


def vertex_weights(coordinate):
    x, y, z = coordinate
    width = abs(x)
    side = "l" if x >= 0 else "r"
    front = 1 - smooth(-.16, -.01, y)
    rear = smooth(.075, .245, y)
    weights = mix({"spine": 1.0}, {"chest": 1.0}, front)
    weights = mix(weights, {"pelvis": 1.0}, rear)

    # Follow the sloped collar in side view. The crown and curved horn tips ride the head.
    collar = y - (1.05 * z - .855)
    neck = (1 - smooth(-.015, .110, collar)) * smooth(.22, .43, z)
    weights = mix(weights, {"neck": 1.0}, neck)
    head = (1 - smooth(-.145, -.027, collar)) * smooth(.245, .37, z)
    crown = smooth(.696, .722, z) * (1 - smooth(.005, .045, y))
    muzzle = (1 - smooth(-.535, -.445, y)) * smooth(.25, .425, z)
    weights = mix(weights, {"head": 1.0}, max(head, crown, muzzle))
    jaw = (1 - smooth(.423, .463, z)) * (1 - smooth(-.455, -.386, y))
    weights = mix(weights, {"jaw": 1.0}, jaw)
    ear = (smooth(.186, .297, width) * smooth(.627, .667, z)
           * (1 - smooth(.728, .76, z)) * smooth(-.445, -.394, y)
           * (1 - smooth(-.213, -.17, y)))
    weights = mix(weights, {f"ear_{side}": 1.0}, ear)
    tail = smooth(.306, .389, y) * smooth(.393, .470, z)
    weights = mix(weights, {"tail": 1.0}, tail)

    region = "front" if y < 0 else "rear"
    # The belly hangs low. Limit shoulder and thigh weighting to the outer flanks,
    # widening to the whole limb below the torso.
    limb = (1 - smooth(.136, .323, z))
    limb *= (1 - smooth(.091, .139, z)) + smooth(.053, .142, width) * smooth(.091, .139, z)
    if region == "front":
        limb *= smooth(-.385, -.277, y) * (1 - smooth(-.072, -.035, y))
        limb = max(limb, .71 * smooth(.125, .227, width) * (1 - smooth(.245, .424, z))
                   * smooth(-.36, -.265, y) * (1 - smooth(-.111, -.055, y)))
    else:
        limb *= smooth(.025, .144, y)
        limb = max(limb, .89 * smooth(.105, .194, width) * (1 - smooth(.270, .429, z))
                   * smooth(.065, .185, y))
    elbow, ankle = LEGS[region][1][2], LEGS[region][2][2]
    upper = smooth(elbow - .043, elbow + .072, z)
    shin = smooth(ankle - .032, ankle + .045, z)
    hoof = 1 - smooth(.032, .075, z)
    segments = (upper, (1 - upper) * shin, (1 - upper) * (1 - shin) * (1 - hoof),
                (1 - upper) * (1 - shin) * hoof)
    weights = mix(weights, {f"{region}_{part}_{side}": weight for part, weight in
                            zip(("upper", "lower", "cannon", "hoof"), segments)}, limb)
    return weights


def skin_mesh(mesh, rig):
    neighbours = [[] for _ in mesh.data.vertices]
    for edge in mesh.data.edges:
        first, second = edge.vertices
        neighbours[first].append(second)
        neighbours[second].append(first)
    original = [vertex_weights(vertex.co) for vertex in mesh.data.vertices]
    for bone in rig.data.bones:
        mesh.vertex_groups.new(name=bone.name)
    max_error = 0.0
    for vertex, weights, adjacent in zip(mesh.data.vertices, original, neighbours):
        # A light topological pass softens the transition on the coarse, welded triangles.
        blend = .16 if .10 < vertex.co.z < .70 else 0
        smoothed = {name: weight * (1 - blend) for name, weight in weights.items()}
        for neighbour in adjacent:
            for name, weight in original[neighbour].items():
                smoothed[name] = smoothed.get(name, 0) + blend * weight / len(adjacent)
        strongest = sorted(smoothed.items(), key=lambda entry: -entry[1])[:4]
        strongest = [(name, weight) for name, weight in strongest if weight > .0005]
        total = sum(weight for _, weight in strongest)
        assert total > 0, vertex.index
        for name, weight in strongest:
            mesh.vertex_groups[name].add([vertex.index], weight / total, "REPLACE")
        max_error = max(max_error, abs(1 - sum(group.weight for group in vertex.groups)))
        assert 1 <= len(vertex.groups) <= 4
    assert max_error < 0.00001
    return max_error


def angle(bone, pitch=0, yaw=0, roll=0):
    world = Matrix.Rotation(math.radians(pitch), 3, "X")
    world @= Matrix.Rotation(math.radians(yaw), 3, "Z")
    world @= Matrix.Rotation(math.radians(roll), 3, "Y")
    basis = bone.bone.matrix_local.to_3x3()
    bone.rotation_quaternion = (basis.inverted() @ world @ basis).to_quaternion()


def position(bone, location):
    bone.location = bone.bone.matrix_local.to_3x3().inverted() @ Vector(location)


def point_bone(bone, start, end, parent):
    rest = bone.bone.matrix_local
    rest_direction = rest.to_3x3().col[1]
    rotation = rest_direction.rotation_difference((end - start).normalized())
    target = (rotation.to_matrix() @ rest.to_3x3()).to_4x4()
    target.translation = start
    bone.matrix_basis = bone.bone.convert_local_to_pose(
        target, rest, parent_matrix=parent, parent_matrix_local=bone.parent.bone.matrix_local,
        invert=True)
    return target


def solve_leg(rig, leg, ankle_shift, hoof_pitch=0):
    region, _, names, rest = leg
    upper, lower, cannon, hoof = [rig.pose.bones[name] for name in names]
    parent = upper.parent.matrix.copy()
    hip = parent @ upper.parent.bone.matrix_local.inverted() @ rest[0]
    ankle = rest[3] + Vector(ankle_shift)
    hinge_to_ankle = Matrix.Rotation(math.radians(hoof_pitch * .65), 3, "X") @ (rest[2] - rest[3])
    upper_length = (rest[1] - rest[0]).length
    lower_length = (rest[2] - rest[1]).length
    reach = upper_length + lower_length - .001
    shin_length = hinge_to_ankle.length
    to_hip = hip - ankle
    if to_hip.length >= reach + shin_length:
        ankle = hip - to_hip.normalized() * (reach + shin_length - .001)
        to_hip = hip - ankle
    hinge = ankle + hinge_to_ankle
    if (hinge - hip).length > reach:
        # Flex the carpus/hock toward the hip as the leg extends, holding the hoof
        # target steady through stance. The shin and both upper links keep their lengths.
        stance_axis = to_hip.normalized()
        along = (to_hip.length_squared + shin_length ** 2 - reach ** 2) / (2 * to_hip.length)
        radial = (hinge_to_ankle - stance_axis * hinge_to_ankle.dot(stance_axis)).normalized()
        hinge = ankle + stance_axis * along + radial * math.sqrt(max(0, shin_length ** 2 - along ** 2))
    delta = hinge - hip
    distance = delta.length
    direction = delta.normalized()
    along = (upper_length ** 2 + distance ** 2 - lower_length ** 2) / (2 * distance)
    height = math.sqrt(max(0, upper_length ** 2 - along ** 2))
    pole = Vector((0, 1 if region == "front" else -1, 0))
    bend = (pole - direction * pole.dot(direction)).normalized()
    knee = hip + direction * along + bend * height
    toe = ankle + Matrix.Rotation(math.radians(hoof_pitch), 3, "X") @ (rest[4] - rest[3])
    parent = point_bone(upper, hip, knee, parent)
    parent = point_bone(lower, knee, hinge, parent)
    parent = point_bone(cannon, hinge, ankle, parent)
    point_bone(hoof, ankle, toe, parent)
    return ankle


def locomotion(name, t):
    frames, speed, contact, lift, offsets = GAITS[name]
    stroke = speed / 100 * (frames / FPS) * contact
    legs = []
    for index, offset in enumerate(offsets):
        phase = (t + offset) % 1
        if phase < contact:
            legs.append((stroke * (phase / contact - .5), 0, 0))
        else:
            swing = (phase - contact) / (1 - contact)
            arc = math.sin(math.pi * swing) ** 2
            legs.append((stroke * (.5 - smooth(0, 1, swing)), lift * arc,
                         24 * math.sin(math.tau * swing) * arc * (1.3 if index >= 2 else 1)))
    cycle = math.tau * t
    amount = {"Walk": .38, "Run": .68, "Sprint": 1}[name]
    bob = math.cos(cycle * (1 if name == "Sprint" else 2)) * .011 * amount - .033
    if name == "Sprint":
        bob -= .013
    pitch = math.sin(cycle * (1 if name == "Sprint" else 2)) * 9 * amount
    return {
        "body": (0, .016 * math.sin(cycle) * amount, bob),
        "pelvis": (pitch * -.5, .8 * math.sin(cycle), 2 * math.cos(cycle)),
        "spine": (pitch * .5, 0, 0), "chest": (pitch * .75, 0, 0),
        "neck": (-pitch * .33 - 3 * amount, 0, 0), "head": (-pitch * .55 + 3 * amount - 3.3, 0, 0),
        "ears": (5 * math.sin(cycle + .3), 5 * math.sin(cycle - .7)),
        "tail": (5 + 13 * math.sin(cycle - .5), 13 * math.sin(cycle)),
        "legs": legs,
    }


def idle(t):
    phase = math.tau * t
    twitch = math.sin(math.pi * smooth(.57, .81, t)) ** 4
    return {
        "body": (0, 0, .006 * math.sin(phase)),
        "chest": (1.4 * math.sin(phase), 0, 0),
        "neck": (2.1 * math.sin(phase - .3), .8 * math.sin(phase), 0),
        # Compensate for neck and chest breathing and keep the original eye
        # planes readable beneath the brow from an elevated gameplay camera.
        "head": (-4.2 - 2.4 * math.sin(phase) + .65 * math.sin(phase + .3),
                 3 * math.sin(phase) - 7 * twitch, 0),
        "ears": (6 * math.sin(phase) + 22 * twitch, 4 * math.sin(phase) - 11 * twitch),
        "tail": (8 * math.sin(phase), 11 * math.sin(phase + .55)),
    }


# time, pelvis height and back-shift, then pitch of chest, neck, head, jaw,
# ear and tail. The lower jaw and beard flex gently on the welded muzzle.
GESTURES = {
    "Headbutt": (32, [(0, 0, 0, 0, 0, 0, 0, 0, 4),
                      (.070, -.020, .033, -6, -13, 9, 0, -20, 15),
                      (.184, -.043, -.049, 9, 19, 17, 0, -23, 24),
                      (.245, -.045, -.047, 10, 16, 12, 0, -17, 21),
                      (.38, -.026, -.018, 6, 9, 1, 0, 4, 11),
                      (.57, -.012, -.007, -2, -4, 6, 0, 10, -7),
                      (.77, .002, .004, 1, 2, -3, 0, -6, 5),
                      (1, 0, 0, 0, 0, 0, 0, 0, 0)]),
    "Jump": (34, [(0, -.037, .008, -6, 5, 0, 0, -11, 12),
                  (.17, .01, -.015, -15, -13, 6, 0, 12, -16),
                  (.45, .012, -.012, -8, -9, 8, 0, -17, -8),
                  (.76, 0, 0, 6, 2, 1, 0, -10, 4),
                  (1, 0, 0, 4, 3, -1, 0, -6, 9)]),
    "Land": (24, [(0, 0, 0, 4, 3, -1, 0, -6, 9),
                  (.17, -.065, -.024, 11, 15, 16, 3, 22, 30),
                  (.43, -.022, .007, -7, -9, -8, 0, -16, 12),
                  (.69, .003, .007, 2, 3, 3, 0, 5, -8),
                  (1, 0, 0, 0, 0, 0, 0, 0, 0)]),
    "Damage": (34, [(0, 0, 0, 0, 0, 0, 0, 0, 0),
                    (.12, -.046, .033, -11, -20, -14, 8, -27, 38),
                    (.30, -.036, .015, 8, 7, 11, 4, 14, 19),
                    (.57, -.011, -.002, 2, -4, -5, 0, -11, -7),
                    (1, 0, 0, 0, 0, 0, 0, 0, 0)]),
    "Bleat": (58, [(0, 0, 0, 0, 0, 0, 0, 0, 0),
                   (.15, -.015, .013, 1, 7, 9, 1, -22, 15),
                   (.29, .017, -.005, -4, -14, -18, 13, 18, -17),
                   (.48, .010, -.017, -4, -12, -14, 6, -7, 9),
                   (.61, .016, -.008, -4, -15, -16, 12, 12, -12),
                   (.82, 0, 0, 0, 3, 3, 2, -11, 12),
                   (1, 0, 0, 0, 0, 0, 0, 0, 0)]),
}


def gesture(name, t):
    _, keys = GESTURES[name]
    for a, b in zip(keys, keys[1:]):
        if a[0] <= t <= b[0]:
            alpha = smooth(a[0], b[0], t)
            z, y, chest, neck, head, jaw, ear, tail = (
                first + (last - first) * alpha for first, last in zip(a[1:], b[1:]))
            break
    legs = [(0, 0, 0)] * 4
    if name == "Jump":
        tuck = smooth(.05, .32, t) * (1 - .85 * smooth(.60, 1, t))
        legs = [(shift * tuck, lift * tuck, pitch * tuck) for shift, lift, pitch in
                ((.081, .14, -33), (.120, .159, -24), (-.074, .089, 20), (-.106, .116, 28))]
    if name == "Damage":
        recoil = math.sin(math.pi * smooth(0, .52, t))
        legs = [(0, 0, 0), (-.067 * recoil, .087 * recoil, -10 * recoil),
                (.095 * recoil, .063 * recoil, 11 * recoil), (0, 0, 0)]
        head_yaw = 17 * recoil
    else:
        head_yaw = -5 * math.sin(math.pi * t) if name == "Bleat" else 0
    return {"body": (0, y, z), "chest": (chest, 0, 0), "neck": (neck, 0, 0),
            "head": (head, head_yaw, 0), "jaw": (jaw, 0, 0),
            "ears": (ear, -.76 * ear), "tail": (tail, .7 * ear), "legs": legs}


def apply_pose(rig, legs, pose):
    bones = rig.pose.bones
    for bone in bones:
        bone.rotation_mode = "QUATERNION"
        bone.matrix_basis = Matrix.Identity(4)
    position(bones["pelvis"], pose["body"])
    for name in ("pelvis", "spine", "chest", "neck", "head", "jaw"):
        angle(bones[name], *pose.get(name, (0, 0, 0)))
    for name, value in zip(("ear_l", "ear_r"), pose.get("ears", (0, 0))):
        angle(bones[name], 0, value * .35, value)
    angle(bones["tail"], *pose.get("tail", (0, 0)))
    bpy.context.view_layer.update()
    return [solve_leg(rig, leg, (0, y, z), pitch) for leg, (y, z, pitch) in
            zip(legs, pose.get("legs", [(0, 0, 0)] * 4))]


def make_action(rig, legs, name, frames, pose_at):
    action = bpy.data.actions.new(f"A_Goat_{name}")
    action.use_fake_user = True
    rig.animation_data.action = action
    scene = bpy.context.scene
    scene.frame_start, scene.frame_end = 1, frames + 1
    previous_quat = {}
    ankle_samples = []
    for frame in range(1, frames + 2):
        scene.frame_set(frame)
        ankle_samples.append(apply_pose(rig, legs, pose_at((frame - 1) / frames)))
        for bone in rig.pose.bones:
            quat = bone.rotation_quaternion
            if bone.name in previous_quat:
                quat.make_compatible(previous_quat[bone.name])
            previous_quat[bone.name] = quat.copy()
            bone.keyframe_insert("location", frame=frame, group=bone.name)
            bone.keyframe_insert("rotation_quaternion", frame=frame, group=bone.name)
    for layer in action.layers:
        for strip in layer.strips:
            for slot in action.slots:
                for curve in strip.channelbag(slot).fcurves:
                    for key in curve.keyframe_points:
                        key.interpolation = "LINEAR"
    return action, ankle_samples


def select(objects):
    bpy.ops.object.select_all(action="DESELECT")
    for obj in objects:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]


def export_fbx(path, rig, mesh=None):
    select([rig, mesh] if mesh else [rig])
    bpy.ops.export_scene.fbx(
        filepath=str(path), use_selection=True, axis_forward="-Y", axis_up="Z",
        apply_unit_scale=True, apply_scale_options="FBX_SCALE_UNITS", add_leaf_bones=False,
        primary_bone_axis="Y", secondary_bone_axis="X", use_armature_deform_only=False,
        object_types={"ARMATURE", "MESH"} if mesh else {"ARMATURE"},
        mesh_smooth_type="FACE", use_tspace=mesh is not None,
        bake_anim=mesh is None, bake_anim_use_all_actions=False,
        bake_anim_use_nla_strips=False, bake_anim_force_startend_keying=True,
        bake_anim_step=1.0, bake_anim_simplify_factor=0.0)


def export_unreal(out, scene, rig, mesh, actions):
    # Keep the editable blend in metres. Bake centimetres into geometry, the
    # reference skeleton and translation curves before writing interchange files.
    # The skeletal reference pose and clips then agree at unit root scale.
    scene.unit_settings.scale_length = .01
    centimetres = Matrix.Scale(100.0, 4)
    mesh.data.transform(centimetres)
    rig.data.transform(centimetres)
    for action, frames in actions:
        for layer in action.layers:
            for strip in layer.strips:
                for slot in action.slots:
                    for curve in strip.channelbag(slot).fcurves:
                        if curve.data_path.endswith(".location"):
                            for key in curve.keyframe_points:
                                key.co.y *= 100
                                key.handle_left.y *= 100
                                key.handle_right.y *= 100
                            curve.update()
    rig.animation_data.action = None
    for bone in rig.pose.bones:
        bone.matrix_basis = Matrix.Identity(4)
    bpy.context.view_layer.update()
    export_fbx(out / "SK_Goat.fbx", rig, mesh)
    for action, frames in actions:
        rig.animation_data.action = action
        scene.frame_start, scene.frame_end = 1, frames + 1
        scene.frame_set(1)
        export_fbx(out / f"{action.name}.fbx", rig)


def main():
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument("--out", type=Path, required=True)
    options = args.parse_args(sys.argv[sys.argv.index("--") + 1:])
    out = options.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    mesh = bpy.data.objects["SM_Goat"]
    assert len(mesh.data.vertices) == 2063 and len(mesh.data.polygons) == 4122
    assert len(mesh.data.uv_layers) == 1 and len(mesh.data.materials) == 1
    assert all(node.image.packed_file for node in mesh.active_material.node_tree.nodes
               if node.type == "TEX_IMAGE")
    scene = bpy.context.scene
    scene.render.fps = FPS
    scene.render.fps_base = 1
    mesh.matrix_world = Matrix.Translation(Vector((0, 0, -.0009))) @ mesh.matrix_world
    select([mesh])
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    mesh.name = "SK_Goat"
    rig, legs = build_rig(mesh)
    max_weight_error = skin_mesh(mesh, rig)
    rig.animation_data_create()
    for bone in rig.pose.bones:
        bone.rotation_mode = "QUATERNION"
    clips = [("Idle", 156, idle)]
    clips += [(name, gait[0], lambda t, name=name: locomotion(name, t))
              for name, gait in GAITS.items()]
    clips += [(name, entry[0], lambda t, name=name: gesture(name, t))
              for name, entry in GESTURES.items()]
    stats = {"vertices": len(mesh.data.vertices), "triangles": len(mesh.data.polygons),
             "bones": len(rig.data.bones), "max_weight_error": max_weight_error, "clips": {}}
    actions = []
    for name, frames, pose in clips:
        action, ankles = make_action(rig, legs, name, frames, pose)
        actions.append((action, frames))
        clip = {"seconds": frames / FPS}
        if name in GAITS:
            _, speed, duty, _, offsets = GAITS[name]
            speeds = [(ankles[index + 1][leg].y - ankles[index][leg].y) * FPS * 100
                      for leg, offset in enumerate(offsets) for index in range(frames)
                      if ((index / frames + offset) % 1) + 1 / frames < duty]
            clip |= {"reference_cm_s": speed, "contact_samples": len(speeds),
                     "rms_ankle_error_cm_s": math.sqrt(
                         sum((actual - speed) ** 2 for actual in speeds) / len(speeds))}
        stats["clips"][name] = clip
    rig.animation_data.action = bpy.data.actions["A_Goat_Idle"]
    scene.frame_start, scene.frame_end = 1, 157
    scene.frame_set(1)
    select([rig])
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str(out / "Goat_Rig.blend"))
    export_unreal(out, scene, rig, mesh, actions)
    (out / "production.json").write_text(json.dumps(stats, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(stats, indent=2))


if __name__ == "__main__":
    main()
