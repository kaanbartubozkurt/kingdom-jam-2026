"""Rebuild the editable royal rig and UE centimetre FBXs from the recovered DevB LOD0."""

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
    "pelvis": ("root", (0, .035, .54), (0, .025, .68)),
    "spine": ("pelvis", (0, .025, .68), (0, .022, .94)),
    "chest": ("spine", (0, .022, .94), (0, .022, 1.14)),
    "neck": ("chest", (0, .022, 1.14), (0, .005, 1.245)),
    "head": ("neck", (0, .005, 1.245), (0, .012, 1.65)),
    "belly": ("spine", (0, -.10, .81), (0, -.325, .72)),
    "cape_upper": ("chest", (0, .237, 1.145), (0, .305, .72)),
    "cape_lower": ("cape_upper", (0, .305, .72), (0, .370, .23)),
}
ARM = ((.105, .02, 1.127), (.342, .015, 1.105), (.587, .005, 1.074),
       (.852, .009, 1.055), (.986, -.005, 1.054), (1.105, -.021, 1.051))
LEG = ((.164, .035, .524), (.157, -.015, .287), (.170, .033, .115), (.176, -.133, .036))
GAITS = {
    "Walk": (46, 140, .51, .077),
    "Run": (28, 300, .295, .150),
}


def smooth(lo, hi, value):
    a = min(1., max(0., (value - lo) / (hi - lo)))
    return a * a * (3 - 2 * a)


def mix(base, other, amount):
    result = {name: weight * (1 - amount) for name, weight in base.items()}
    for name, weight in other.items():
        result[name] = result.get(name, 0) + weight * amount
    return result


def choose(*objects):
    bpy.ops.object.select_all(action="DESELECT")
    for obj in objects:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]


def load_source(folder):
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete()
    bpy.ops.import_scene.fbx(filepath=str(folder / "DevB_King_LOD0.fbx"), use_custom_normals=True)
    mesh, = [obj for obj in bpy.context.scene.objects if obj.type == "MESH"]
    if len(mesh.data.vertices) != 1780 or len(mesh.data.polygons) != 3564 or len(mesh.data.uv_layers) != 1:
        raise RuntimeError("The recovered mesh does not match DevB's inspected LOD0")
    choose(mesh)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    assert math.isclose(max(v.co.z for v in mesh.data.vertices), 1.9, abs_tol=.001)
    material = mesh.active_material
    material.name = "M_King_Recovered"
    nodes = material.node_tree.nodes
    nodes.clear()
    surface = nodes.new("ShaderNodeBsdfPrincipled")
    output = nodes.new("ShaderNodeOutputMaterial")
    output.location = (480, 120)
    links = material.node_tree.links
    links.new(surface.outputs["BSDF"], output.inputs["Surface"])
    for row, (role, socket) in enumerate((("Color", "Base Color"), ("Normal", "Normal"),
                                          ("Roughness", "Roughness"), ("Metallic", "Metallic"))):
        image = bpy.data.images.load(str(folder / f"King_{role}.png"))
        image.colorspace_settings.name = "sRGB" if role == "Color" else "Non-Color"
        image.pack()
        texture = nodes.new("ShaderNodeTexImage")
        texture.image = image
        texture.location = (-590, 110 - row * 305)
        if role == "Normal":
            normal = nodes.new("ShaderNodeNormalMap")
            normal.location = (-240, -100)
            links.new(texture.outputs["Color"], normal.inputs["Color"])
            links.new(normal.outputs["Normal"], surface.inputs["Normal"])
        else:
            links.new(texture.outputs["Color"], surface.inputs[socket])
        if role == "Color":
            nodes.active = texture
    return mesh


def create_rig(mesh):
    skeleton = bpy.data.armatures.new("RoyalSkeleton")
    rig = bpy.data.objects.new("KingRig", skeleton)
    bpy.context.collection.objects.link(rig)
    rig.show_in_front = True
    choose(rig)
    bpy.ops.object.mode_set(mode="EDIT")

    def bone(name, parent, start, end):
        item = skeleton.edit_bones.new(name)
        item.head, item.tail = start, end
        item.roll = 0.0
        if parent:
            item.parent = skeleton.edit_bones[parent]

    for name, spec in BODY.items():
        bone(name, *spec)
    legs = []
    for side, sign in (("l", 1), ("r", -1)):
        arm = [(x * sign, y, z) for x, y, z in ARM]
        parent = "chest"
        for chain, start, end in zip(("clavicle", "upperarm", "forearm", "hand", "fingers"), arm, arm[1:]):
            name = f"{chain}_{side}"
            bone(name, parent, start, end)
            parent = name
        leg = [Vector((x * sign, y, z)) for x, y, z in LEG]
        names = tuple(f"{part}_{side}" for part in ("thigh", "shin", "foot"))
        parent = "pelvis"
        for name, start, end in zip(names, leg, leg[1:]):
            bone(name, parent, start, end)
            parent = name
        legs.append((names, leg))
    bpy.ops.object.mode_set(mode="OBJECT")
    mesh.parent = rig
    modifier = mesh.modifiers.new("Royal skin", "ARMATURE")
    modifier.object = rig
    return rig, legs


def influences(co):
    x, y, z = co
    width = abs(x)
    side = "l" if x >= 0 else "r"
    weights = mix({"pelvis": 1.}, {"spine": 1.}, smooth(.49, .77, z))
    weights = mix(weights, {"chest": 1.}, smooth(.83, 1.06, z))
    front_belly = (1 - smooth(-.29, -.14, y)) * smooth(.49, .64, z) * (1 - smooth(.83, .98, z))
    weights = mix(weights, {"belly": 1.}, front_belly * .71)
    thigh = (1 - smooth(.392, .534, z)) * smooth(.026, .089, width)
    knee = smooth(.235, .341, z)
    ankle = smooth(.079, .166, z)
    weights = mix(weights, {f"thigh_{side}": knee, f"shin_{side}": (1 - knee) * ankle,
                            f"foot_{side}": (1 - knee) * (1 - ankle)}, thigh)
    cape_cut = .18 + .035 * smooth(.39, .62, z)
    cape = smooth(cape_cut, cape_cut + .058, y) * smooth(.144, .196, z) * (1 - smooth(1.102, 1.221, z))
    hem = 1 - smooth(.54, .83, z)
    weights = mix(weights, {"cape_upper": 1 - hem, "cape_lower": hem}, cape)
    arm = smooth(.274, .430, width) * smooth(.84, .977, z) * (1 - smooth(1.18, 1.26, z))
    if width > .55:
        arm = 1.
    elif width > .46 and z > .89:
        arm = max(arm, 1 - smooth(1.18, 1.26, z))
    fore = smooth(.533, .646, width)
    hand = smooth(.802, .889, width)
    fingers = smooth(.966, 1.050, width)
    arm_weights = {f"clavicle_{side}": 1 - smooth(.30, .404, width),
                   f"upperarm_{side}": (1 - fore) * smooth(.30, .404, width),
                   f"forearm_{side}": fore * (1 - hand),
                   f"hand_{side}": hand * (1 - fingers), f"fingers_{side}": fingers}
    weights = mix(weights, arm_weights, arm)
    weights = mix(weights, {"neck": 1.}, smooth(1.095, 1.203, z) * (1 - smooth(.22, .34, width)))
    head = max(smooth(1.16, 1.255, z), (1 - smooth(-.17, -.091, y)) * smooth(1.127, 1.182, z))
    return mix(weights, {"head": 1.}, head * (1 - smooth(.28, .42, width)))


def skin(mesh, rig):
    adjacency = [[] for _ in mesh.data.vertices]
    for edge in mesh.data.edges:
        a, b = edge.vertices
        adjacency[a].append(b)
        adjacency[b].append(a)
    original = [influences(v.co) for v in mesh.data.vertices]
    for item in rig.data.bones:
        mesh.vertex_groups.new(name=item.name)
    maximum = 0.
    for vertex, authored, neighbours in zip(mesh.data.vertices, original, adjacency):
        # Rigid face/crown, tail of the cape and cuffs retain the source edge contours.
        blend = .18 if .09 < vertex.co.z < 1.20 else 0
        weights = {bone: value * (1 - blend) for bone, value in authored.items()}
        for neighbour in neighbours:
            for name, value in original[neighbour].items():
                weights[name] = weights.get(name, 0) + value * blend / len(neighbours)
        strongest = [(n, v) for n, v in sorted(weights.items(), key=lambda item: -item[1])[:4] if v > .0005]
        total = sum(v for _, v in strongest)
        assert total > 0
        for name, weight in strongest:
            mesh.vertex_groups[name].add([vertex.index], weight / total, "REPLACE")
        maximum = max(maximum, abs(1 - sum(group.weight for group in vertex.groups)))
        assert 1 <= len(vertex.groups) <= 4
    return maximum


def angles(bone, pitch=0, yaw=0, roll=0):
    world = Matrix.Rotation(math.radians(pitch), 3, "X")
    world @= Matrix.Rotation(math.radians(yaw), 3, "Z")
    world @= Matrix.Rotation(math.radians(roll), 3, "Y")
    basis = bone.bone.matrix_local.to_3x3()
    bone.rotation_quaternion = (basis.inverted() @ world @ basis).to_quaternion()


def offset(bone, v):
    bone.location = bone.bone.matrix_local.to_3x3().inverted() @ Vector(v)


def aim_bone(bone, start, end, parent):
    rest = bone.bone.matrix_local
    axis = rest.to_3x3().col[1]
    adjustment = axis.rotation_difference((end - start).normalized())
    target = (adjustment.to_matrix() @ rest.to_3x3()).to_4x4()
    target.translation = start
    bone.matrix_basis = bone.bone.convert_local_to_pose(
        target, rest, parent_matrix=parent, parent_matrix_local=bone.parent.bone.matrix_local, invert=True)
    return target


def plant_foot(rig, leg, travel, rise, pitch):
    names, points = leg
    thigh, shin, foot = (rig.pose.bones[name] for name in names)
    parent = thigh.parent.matrix
    hip = parent @ thigh.parent.bone.matrix_local.inverted() @ points[0]
    ankle = points[2] + Vector((0, travel, rise))
    direction = (ankle - hip).normalized()
    upper, lower = ((points[i + 1] - points[i]).length for i in range(2))
    distance = min((ankle - hip).length, upper + lower - .001)
    ankle = hip + direction * distance
    along = (upper * upper + distance * distance - lower * lower) / (2 * distance)
    bend = Vector((0, -1, 0))
    bend = (bend - direction * direction.dot(bend)).normalized()
    knee = hip + direction * along + bend * math.sqrt(max(0, upper * upper - along * along))
    toe = ankle + Matrix.Rotation(math.radians(pitch), 3, "X") @ (points[3] - points[2])
    parent = aim_bone(thigh, hip, knee, parent)
    parent = aim_bone(shin, knee, ankle, parent)
    aim_bone(foot, ankle, toe, parent)
    return ankle


# Each arm tuple is shoulder drop, forward swing and elbow flex in degrees.
REST_ARMS = ((71., 6., 18.), (73., 9., 21.))


def idle(t):
    p = math.tau * t
    return {"body": (0, 0, -.022 + .011 * math.sin(p)),
            "pelvis": (0, 0, 2 * math.sin(p)),
            "spine": (1.3 * math.sin(p), -1.7 * math.cos(p), 0),
            "chest": (-4 + 2.2 * math.sin(p + .7), 2 * math.sin(p), 0),
            "head": (-6 - 1.8 * math.sin(p), 5 * math.sin(p - .6), 2 * math.cos(p)),
            "arms": ((71 + 2 * math.sin(p), 6, 18), (73 - 2 * math.sin(p), 9, 21)),
            "cape": (1.8 * math.sin(p - .7), 2.5 * math.sin(p - 1.2)),
            "belly": -.007 * math.sin(p - .5)}


def locomotion(name, t):
    frames, speed, contact, lift = GAITS[name]
    phase = math.tau * t
    run = name == "Run"
    stroke = speed / 100 * (frames / FPS) * contact
    feet = []
    for shift in (0, .5):
        step = (t + shift) % 1
        if step < contact:
            feet.append((stroke * (step / contact - .5), 0, 0))
        else:
            swing = (step - contact) / (1 - contact)
            arc = math.sin(math.pi * swing) ** 2
            feet.append((stroke * (.5 - smooth(0, 1, swing)), lift * arc, 22 * math.sin(math.tau * swing) * arc))
    stride = math.sin(phase)
    return {"body": (.018 * math.cos(phase), 0, (-.098 if run else -.082) + .015 * math.cos(2 * phase)),
            "pelvis": (6 if run else 2, 8 * stride, 4 * math.cos(phase)),
            "spine": (5 if run else -3, -11 * stride, -3 * math.cos(phase)),
            "chest": (2, -4 * stride, -2 * math.cos(phase)),
            "head": (-8 if run else -5, 5 * stride, 2 * math.cos(phase)),
            "arms": ((68, 11 - (34 if run else 21) * stride, 43 if run else 16),
                     (69, 14 + (35 if run else 23) * stride, 47 if run else 20)),
            "feet": feet, "cape": (-12 if run else -5, 9 * math.sin(phase - .75)),
            "belly": .013 * math.sin(2 * phase - .45)}


# time, pelvis height-offset and pitch, chest pitch, head yaw, left and right arm poses.
# The character's collision root is fixed in every clip.
KEYS = {
    "Speech": (150, [
        (0, -.03, 0, -3, 0, REST_ARMS),
        (.14, -.025, 0, -9, -18, ((68, 22, 38), (62, 16, 46))),
        (.28, -.013, 0, -10, -13, ((51, 35, 40), (31, 26, 43))),
        (.44, -.033, 0, 2, 21, ((29, 12, 35), (61, 43, 53))),
        (.63, -.016, 0, -8, 8, ((48, 34, 41), (32, 18, 23))),
        (.82, -.028, 0, -4, -4, ((67, 19, 34), (58, 24, 45))),
        (1, -.022, 0, -3, 0, REST_ARMS)]),
    "Celebration": (122, [
        (0, -.033, 0, 0, 0, REST_ARMS),
        (.18, -.104, 7, 10, -8, ((58, 30, 55), (61, 31, 43))),
        (.36, -.014, -4, -10, 4, ((-35, -8, 40), (-44, -15, 42))),
        (.57, -.048, 0, -7, -13, ((-15, 9, 55), (-36, 16, 52))),
        (.72, -.02, -3, -10, 13, ((-42, 0, 34), (-14, 14, 50))),
        (1, -.022, 0, -3, 0, REST_ARMS)]),
    "Angry": (108, [
        (0, -.034, 0, 1, 0, REST_ARMS),
        (.17, -.069, 5, 12, 13, ((63, 23, 55), (40, 35, 59))),
        (.33, -.035, 8, 11, -11, ((34, 37, 57), (69, 25, 62))),
        (.50, -.091, 8, 16, 10, ((44, 44, 58), (35, 38, 63))),
        (.67, -.028, 6, 12, -9, ((32, 21, 54), (65, 27, 44))),
        (.82, -.06, 3, 9, 3, ((60, 33, 54), (42, 29, 56))),
        (1, -.022, 0, -3, 0, REST_ARMS)]),
    "LightHit": (46, [
        (0, -.022, 0, -3, 0, REST_ARMS),
        (.13, -.059, -10, -21, 15, ((39, -22, 46), (49, -19, 38))),
        (.29, -.071, -4, -15, -12, ((53, 12, 48), (35, -20, 53))),
        (.61, -.037, 4, 8, 7, ((54, 29, 42), (67, 19, 30))),
        (1, -.022, 0, -3, 0, REST_ARMS)]),
    "HeavyHit": (98, [
        (0, -.022, 0, -3, 0, REST_ARMS),
        (.11, -.085, -19, -20, -12, ((23, -15, 32), (18, -21, 45))),
        (.27, -.245, -62, -10, 6, ((12, 24, 42), (33, 32, 54))),
        (.49, -.257, -65, -5, -9, ((37, 35, 43), (47, 21, 41))),
        (.68, -.196, -26, 26, 12, ((48, 41, 58), (65, 28, 47))),
        (.87, -.085, 10, 7, -4, ((64, 15, 36), (61, 17, 44))),
        (1, -.022, 0, -3, 0, REST_ARMS)]),
    "GetUpFront": (82, [
        (0, -.229, 70, 5, 0, ((45, 28, 52), (53, 40, 50))),
        (.22, -.221, 52, 12, -11, ((45, 36, 48), (64, 29, 45))),
        (.43, -.166, 25, 16, 9, ((63, 35, 53), (64, 37, 55))),
        (.67, -.118, 9, 18, -7, ((67, 20, 40), (48, 27, 43))),
        (.85, -.05, -4, 4, 3, ((68, 14, 26), (62, 18, 28))),
        (1, -.022, 0, -3, 0, REST_ARMS)]),
    "GetUpBack": (82, [
        (0, -.222, -73, -3, 0, ((43, 33, 35), (51, 26, 43))),
        (.21, -.245, -56, 20, 10, ((36, 43, 49), (61, 32, 54))),
        (.40, -.225, -19, 35, -7, ((49, 42, 47), (55, 37, 39))),
        (.62, -.16, 15, 15, 11, ((54, 30, 52), (67, 21, 34))),
        (.85, -.06, 4, -5, -4, ((68, 11, 23), (69, 14, 32))),
        (1, -.022, 0, -3, 0, REST_ARMS)]),
    "CatapultLaunch": (146, [
        (0, -.08, 12, 13, 0, ((52, 25, 55), (58, 22, 50))),
        (.14, .02, -19, -19, -21, ((-18, -28, 30), (9, -31, 26))),
        (.30, -.03, 11, 14, 18, ((14, 42, 35), (-37, -16, 54))),
        (.49, -.01, -15, -12, -18, ((-31, -8, 39), (12, 37, 41))),
        (.67, -.05, 14, 15, 17, ((22, 34, 26), (-36, 3, 28))),
        (.83, -.044, -8, -16, -16, ((-12, 4, 50), (22, -9, 54))),
        (1, -.073, 14, 15, 4, ((35, 36, 51), (45, 28, 48)))]),
    "CatapultLand": (77, [
        (0, -.073, 14, 15, 4, ((35, 36, 51), (45, 28, 48))),
        (.09, -.228, 22, 29, -7, ((48, 45, 59), (57, 34, 55))),
        (.28, -.174, -6, -7, 14, ((24, 10, 36), (33, 7, 48))),
        (.48, -.114, 13, 11, -9, ((59, 27, 32), (46, 35, 41))),
        (.72, -.064, -3, -3, 4, ((64, 19, 23), (61, 15, 26))),
        (1, -.022, 0, -3, 0, REST_ARMS)]),
}


def gesture(name, t):
    _, keyframes = KEYS[name]
    for a, b in zip(keyframes, keyframes[1:]):
        if a[0] <= t <= b[0]:
            k = smooth(a[0], b[0], t)
            body, pelvis, chest, head = [x + (y - x) * k for x, y in zip(a[1:5], b[1:5])]
            arms = tuple(tuple(x + (y - x) * k for x, y in zip(aa, bb)) for aa, bb in zip(a[5], b[5]))
            break
    pose = {"body": (0, 0, body), "pelvis": (pelvis, 0, 0), "chest": (chest, 0, 0),
            "head": (-5 - .58 * chest, head, .19 * head), "arms": arms,
            "cape": (-.56 * pelvis, 8 * math.sin(t * math.tau)), "belly": -.017 * math.sin(t * math.pi)}
    if name in ("HeavyHit", "GetUpFront", "GetUpBack"):
        fallen = smooth(22, 66, abs(pelvis))
        pose["folded_legs"] = fallen
        pose["folded_back"] = pelvis < 0
        pose["cape"] = ((-24 if pelvis < 0 else 13) * fallen, 3 * math.sin(t * math.tau))
    if name == "CatapultLaunch":
        pose["feet"] = [(.15 * math.sin(math.tau * t), .19, -13),
                        (-.15 * math.sin(math.tau * t), .12, 21)]
        pose["cape"] = (-29, 22 * math.sin(4 * math.pi * t))
    if name == "Angry":
        pose["feet"] = [(0, .10 * math.sin(math.pi * smooth(.22, .47, t)), 0), (0, 0, 0)]
    return pose


def apply(rig, legs, pose):
    bones = rig.pose.bones
    for bone in bones:
        bone.rotation_mode = "QUATERNION"
        bone.matrix_basis = Matrix.Identity(4)
    offset(bones["pelvis"], pose["body"])
    for name in ("pelvis", "spine", "chest", "neck", "head"):
        angles(bones[name], *pose.get(name, (0, 0, 0)))
    offset(bones["belly"], (0, pose.get("belly", 0), 0))
    cape, hem = pose.get("cape", (0, 0))
    angles(bones["cape_upper"], cape, hem * .45, 0)
    angles(bones["cape_lower"], .34 * cape + .62 * hem, hem, 0)
    for (side, sign), (drop, forward, flex) in zip((("l", 1), ("r", -1)), pose.get("arms", REST_ARMS)):
        angles(bones[f"clavicle_{side}"], 0, -sign * forward * .085, sign * (drop - 71) * .10)
        if pose.get("articulated_arms", False):
            angles(bones[f"upperarm_{side}"], -forward * .84, -sign * forward * .20, sign * drop)
            angles(bones[f"forearm_{side}"], -5, -sign * flex, sign * (flex * -.06))
            angles(bones[f"hand_{side}"], 3, sign * (4 + forward * .13), sign * 4)
            angles(bones[f"fingers_{side}"], 0, -sign * (8 + flex * .31), sign * 8)
        else:
            angles(bones[f"upperarm_{side}"], -forward * .44, -sign * forward * .62, sign * drop)
            angles(bones[f"forearm_{side}"], -6, -sign * flex, sign * -.13 * flex)
            angles(bones[f"hand_{side}"], 0, sign * 5, sign * 6)
            angles(bones[f"fingers_{side}"], 0, -sign * (9 + flex * .27), sign * 11)
    bpy.context.view_layer.update()
    ankles = [plant_foot(rig, leg, *foot) for leg, foot in zip(legs, pose.get("feet", [(0, 0, 0)] * 2))]
    if pose.get("folded_legs", 0) > 0.:
        amount = pose["folded_legs"]
        back = pose["folded_back"]
        for index, (names, _) in enumerate(legs):
            thigh, shin, foot = (bones[name] for name in names)
            for joint, pitch, yaw in ((thigh, -6 if back else 14, (index - .5) * 16),
                                       (shin, -18 if back else -6, 0), (foot, 7, 0)):
                planted = joint.rotation_quaternion.copy()
                angles(joint, pitch, yaw, 0)
                joint.rotation_quaternion = planted.slerp(joint.rotation_quaternion, amount)
    return ankles


def animate(rig, mesh, legs, scene, name, frames, pose_at):
    action = bpy.data.actions.new(f"A_King_{name}")
    action.use_fake_user = True
    rig.animation_data.action = action
    previous = {}
    ankles = []
    floor_z = float("inf")
    for i in range(frames + 1):
        scene.frame_set(i + 1)
        ankles.append(apply(rig, legs, pose_at(i / frames)))
        if name in ("HeavyHit", "GetUpFront", "GetUpBack", "CatapultLand"):
            bpy.context.view_layer.update()
            deformed = mesh.evaluated_get(bpy.context.evaluated_depsgraph_get())
            low = min(vertex.co.z for vertex in deformed.data.vertices)
            correction = max(0., -.005 - low)
            rig.pose.bones["pelvis"].location += (
                rig.data.bones["pelvis"].matrix_local.to_3x3().inverted() @ Vector((0, 0, correction)))
            floor_z = min(floor_z, low + correction)
        for bone in rig.pose.bones:
            quaternion = bone.rotation_quaternion
            if bone.name in previous:
                quaternion.make_compatible(previous[bone.name])
            previous[bone.name] = quaternion.copy()
            bone.keyframe_insert("location", frame=i + 1, group=bone.name)
            bone.keyframe_insert("rotation_quaternion", frame=i + 1, group=bone.name)
    for curve in curves(action):
        for key in curve.keyframe_points:
            key.interpolation = "LINEAR"
    return action, ankles, floor_z


def curves(action):
    for layer in action.layers:
        for strip in layer.strips:
            for slot in action.slots:
                yield from strip.channelbag(slot).fcurves


def export_fbx(path, rig, mesh=None):
    choose(*([rig, mesh] if mesh else [rig]))
    bpy.ops.export_scene.fbx(
        filepath=str(path), use_selection=True, axis_forward="-Y", axis_up="Z",
        apply_unit_scale=True, apply_scale_options="FBX_SCALE_UNITS", add_leaf_bones=False,
        primary_bone_axis="Y", secondary_bone_axis="X", mesh_smooth_type="FACE",
        use_tspace=mesh is not None, object_types={"ARMATURE", "MESH"} if mesh else {"ARMATURE"},
        bake_anim=mesh is None, bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False,
        bake_anim_force_startend_keying=True, bake_anim_step=1.0, bake_anim_simplify_factor=0.)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    mesh = load_source(args.source.resolve())
    mesh.name = "SK_King"
    rig, legs = create_rig(mesh)
    accuracy = skin(mesh, rig)
    rig.animation_data_create()
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.render.fps = FPS
    clips = [("Idle", 186, idle)]
    clips += [(name, data[0], lambda t, name=name: locomotion(name, t)) for name, data in GAITS.items()]
    clips += [(name, data[0], lambda t, name=name: gesture(name, t)) for name, data in KEYS.items()]
    actions = []
    report = {"vertices": len(mesh.data.vertices), "triangles": len(mesh.data.polygons),
              "bones": len(rig.data.bones), "max_weight_error": accuracy, "clips": {}}
    for name, frames, pose_at in clips:
        action, ankles, floor_z = animate(rig, mesh, legs, scene, name, frames, pose_at)
        actions.append((action, frames))
        data = {"seconds": frames / FPS}
        if math.isfinite(floor_z):
            data["lowest_mesh_vertex_cm"] = floor_z * 100
        if name in GAITS:
            _, speed, duty, _ = GAITS[name]
            errors = [(ankles[i + 1][leg].y - ankles[i][leg].y) * FPS * 100 - speed
                      for leg in range(2) for i in range(frames)
                      if ((i / frames + leg * .5) % 1) + 1 / frames < duty]
            data.update(speed_cm_s=speed, stance_velocity_rms_cm_s=math.sqrt(sum(e * e for e in errors) / len(errors)))
        report["clips"][name] = data
    rig.animation_data.action = actions[0][0]
    scene.frame_start, scene.frame_end = 1, actions[0][1] + 1
    scene.frame_set(1)
    choose(rig)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str(out / "King_Rig.blend"))
    scene.unit_settings.scale_length = .01
    centimetres = Matrix.Scale(100., 4)
    mesh.data.transform(centimetres)
    rig.data.transform(centimetres)
    for action, _ in actions:
        for curve in curves(action):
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
    export_fbx(out / "SK_King.fbx", rig, mesh)
    for action, frames in actions:
        rig.animation_data.action = action
        scene.frame_start, scene.frame_end = 1, frames + 1
        scene.frame_set(1)
        export_fbx(out / f"{action.name}.fbx", rig)
    (out / "production.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
