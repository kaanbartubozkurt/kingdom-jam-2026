"""Skin DevB's packed guard master and export in-place greybox actions."""

import argparse
import json
import math
import sys
from pathlib import Path

import bpy
from mathutils import Matrix, Quaternion, Vector

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "King"))
from produce_king import aim_bone, angles, choose, curves, export_fbx, mix, offset, plant_foot, smooth


FPS = 60
SCALE = .86
# Blender metres. DevB's character faces -Y in the source A-pose.
BODY = {
    "root": (None, (0, 0, 0), (0, 0, .15)),
    "pelvis": ("root", (0, .035, .78), (0, .045, .99)),
    "spine": ("pelvis", (0, .045, .99), (0, .09, 1.23)),
    "chest": ("spine", (0, .09, 1.23), (0, .10, 1.61)),
    "neck": ("chest", (0, .10, 1.61), (0, .065, 1.78)),
    "head": ("neck", (0, .065, 1.78), (0, .085, 2.10)),
}
ARM = ((.13, .093, 1.60), (.44, .095, 1.52), (.78, .075, 1.21),
       (1.078, .028, .972), (1.292, -.035, .723))
LEG = ((.188, .047, .765), (.181, .022, .410), (.204, .035, .120), (.205, -.22, .051))
RIGHT_WRIST = Vector((-ARM[3][0], *ARM[3][1:]))
RIGHT_FINGERS = (Vector((-ARM[4][0], *ARM[4][1:])) - RIGHT_WRIST).normalized()
# Glove axes are taken from the sculpt, with the shaft lying across the row of knuckles.
PALM_BACK = Vector((-.76, 0, .65)).normalized()
PALM_LENGTH = (RIGHT_FINGERS - PALM_BACK * RIGHT_FINGERS.dot(PALM_BACK)).normalized()
SHAFT = PALM_BACK.cross(PALM_LENGTH)
GRIP = RIGHT_WRIST + PALM_LENGTH * .214 - PALM_BACK * .121 + SHAFT * .020
KNUCKLES = RIGHT_WRIST + PALM_LENGTH * .258 - PALM_BACK * .004
CURL_DEGREES = 78.
GAIT = {"Walk": (52, 140), "Run": (36, 355)}
CLIPS = {"Idle": 120, "Walk": 52, "Run": 36, "Windup": 129, "Attack": 34,
         "LightHit": 29, "Knockdown": 47, "RecoveryBack": 44, "RecoveryFront": 44}


def create_rig(mesh):
    rest = dict(BODY)
    legs = {}
    for side, sign in (("l", 1), ("r", -1)):
        for chain, points, parent in ((("clavicle", "upperarm", "forearm", "hand"), ARM, "chest"),
                                      (("thigh", "shin", "foot"), LEG, "pelvis")):
            names = tuple(f"{part}_{side}" for part in chain)
            mirrored = tuple(Vector((x * sign, y, z)) for x, y, z in points)
            if parent == "pelvis":
                legs[side] = names, mirrored
            for name, start, end in zip(names, mirrored[:-1], mirrored[1:]):
                rest[name] = parent, start, end
                parent = name
    rest["fingers_r"] = "hand_r", KNUCKLES, KNUCKLES + PALM_LENGTH * .105
    rest["spear_grip"] = "hand_r", GRIP, GRIP + SHAFT * .21
    rest["spear_tip_axis"] = "spear_grip", GRIP + SHAFT * .21, GRIP + SHAFT * .29
    rig = bpy.data.objects.new("GuardRig", bpy.data.armatures.new("GuardSkeleton"))
    bpy.context.collection.objects.link(rig)
    choose(rig)
    bpy.ops.object.mode_set(mode="EDIT")
    for name, (parent, start, end) in rest.items():
        bone = rig.data.edit_bones.new(name)
        bone.head, bone.tail = Vector(start) * SCALE, Vector(end) * SCALE
        if parent:
            bone.parent = rig.data.edit_bones[parent]
        bone.use_deform = name not in ("root", "spear_grip", "spear_tip_axis")
    bpy.ops.object.mode_set(mode="OBJECT")
    rig.show_in_front = True
    rig.animation_data_create()
    mesh.parent = rig
    modifier = mesh.modifiers.new("Guard skin", "ARMATURE")
    modifier.object = rig
    return rig, {side: (names, tuple(point * SCALE for point in points))
                 for side, (names, points) in legs.items()}


def weights_at(co):
    x, y, z = co
    width = abs(x)
    side = "l" if x >= 0 else "r"
    shin = smooth(.12, .23, z)
    thigh = smooth(.32, .50, z)
    weights = {f"foot_{side}": 1 - shin, f"shin_{side}": shin * (1 - thigh), f"thigh_{side}": thigh}
    weights = mix(weights, {"pelvis": 1.}, smooth(.56, .76, z))
    weights = mix(weights, {"spine": 1.}, smooth(.89, 1.12, z))
    weights = mix(weights, {"chest": 1.}, smooth(1.09, 1.26, z))
    arm = smooth(.34, .54, width) * (1 - smooth(1.72, 1.90, z) * (1 - smooth(.48, .62, width)))
    forearm = smooth(.69, .86, width)
    hand = smooth(.999, 1.133, width)
    if side == "r":
        along_palm = (co - RIGHT_WRIST).dot(RIGHT_FINGERS)
        hand = max(hand, smooth(-.035, .105, along_palm))
    weights = mix(weights, {f"upperarm_{side}": 1 - forearm,
                            f"forearm_{side}": forearm * (1 - hand), f"hand_{side}": hand}, arm)
    weights = mix(weights, {"neck": 1.}, smooth(1.60, 1.74, z) * (1 - smooth(.20, .29, width)))
    # Keep the entire visor, face and helmet rigid while the gorget follows the torso.
    helmet = max(smooth(1.72, 1.82, z), smooth(.085, .20, -y) * smooth(1.61, 1.72, z))
    if side == "r" and "hand_r" in weights:
        curl = smooth(.255, .350, (co - RIGHT_WRIST).dot(PALM_LENGTH))
        weights["fingers_r"] = weights["hand_r"] * curl
        weights["hand_r"] *= 1 - curl
    return mix(weights, {"head": 1.}, helmet * (1 - smooth(.231, .31, width)))


def fit_closed_glove(co, weights):
    hand = weights.get("hand_r", 0.) + weights.get("fingers_r", 0.)
    if hand < .97 or (co - RIGHT_WRIST).dot(PALM_LENGTH) < .125:
        return co
    curl = weights.get("fingers_r", 0.) / hand
    turn = Quaternion(SHAFT, math.radians(CURL_DEGREES)).to_matrix()
    blend = Matrix.Identity(3) * (1 - curl) + turn * curl
    closed = KNUCKLES + blend @ (co - KNUCKLES)
    radial = closed - GRIP
    radial -= SHAFT * SHAFT.dot(radial)
    # Pad the shaft's 5.3-6.9 cm section for the chord between glove vertices.
    radius = .081
    if .0001 < radial.length < radius:
        angle_dir = radial.normalized()
        along = (co - RIGHT_WRIST).dot(PALM_LENGTH)
        # Keep the inner finger faces ordered around the pole, including vertices near its centre.
        if along > .235:
            angle = -.72 + 3.48 * smooth(.176, .378, along)
            ordered = PALM_BACK * math.cos(angle) + PALM_LENGTH * math.sin(angle)
            angle_dir = ordered.lerp(angle_dir, smooth(.021, .082, radial.length)).normalized()
        closed += angle_dir * radius - radial
        return KNUCKLES + blend.inverted() @ (closed - KNUCKLES)
    return co


def skin(mesh, rig):
    groups = {bone.name: mesh.vertex_groups.new(name=bone.name) for bone in rig.data.bones if bone.use_deform}
    largest_error = 0.
    for vertex in mesh.data.vertices:
        co = vertex.co / SCALE
        influences = weights_at(co)
        vertex.co = fit_closed_glove(co, influences) * SCALE
        weights = sorted(influences.items(), key=lambda entry: -entry[1])
        strongest = [(name, weight) for name, weight in weights[:4] if weight > .0005]
        total = sum(weight for _, weight in strongest)
        assert total > 0
        for name, weight in strongest:
            groups[name].add([vertex.index], weight / total, "REPLACE")
        largest_error = max(largest_error, abs(1 - sum(group.weight for group in vertex.groups)))
        assert 1 <= len(vertex.groups) <= 4
    return largest_error


def frame(across, towards):
    along = (towards - across * across.dot(towards)).normalized()
    return Matrix((across, along, across.cross(along))).transposed()


def spear_arm(rig, hand_target, pitch):
    upper, fore, hand = (rig.pose.bones[name] for name in ("upperarm_r", "forearm_r", "hand_r"))
    parent = upper.parent.matrix
    shoulder = parent @ upper.parent.bone.matrix_local.inverted() @ upper.bone.head_local
    direction = (hand_target - shoulder).normalized()
    upper_length, lower_length = upper.length, fore.length
    distance = min((hand_target - shoulder).length, upper_length + lower_length - .003)
    wrist = shoulder + direction * distance
    bend = Vector((-.32, .72, -1))
    bend = (bend - direction * direction.dot(bend)).normalized()
    along = (upper_length ** 2 + distance ** 2 - lower_length ** 2) / (2 * distance)
    elbow = shoulder + direction * along + bend * math.sqrt(max(0., upper_length ** 2 - along ** 2))
    upper_matrix = aim_bone(upper, shoulder, elbow, parent)
    fore_matrix = aim_bone(fore, elbow, wrist, upper_matrix)
    tip_axis = Vector((-.085, -math.sin(math.radians(pitch)), math.cos(math.radians(pitch)))).normalized()
    rest = hand.bone.matrix_local
    fingers = Vector((0, -1, -.4)).lerp((wrist - elbow).normalized(), .22)
    rotation = frame(tip_axis, fingers) @ frame(SHAFT, rest.to_3x3().col[1]).inverted()
    target = (rotation @ rest.to_3x3()).to_4x4()
    target.translation = wrist
    hand.matrix_basis = hand.bone.convert_local_to_pose(
        target, rest, parent_matrix=fore_matrix, parent_matrix_local=fore.bone.matrix_local, invert=True)


def gait_foot(phase, frames, speed, run):
    cycle = (phase + .23) % 1.
    stance = .47 if run else .61
    stride = frames / FPS * speed * .01 * stance
    if cycle < stance:
        return (stride * (cycle / stance - .5), 0., 0.)
    swing = (cycle - stance) / (1 - stance)
    cross = smooth(0, 1, swing)
    rise = math.sin(math.pi * swing)
    return (stride * (.5 - cross), rise * (.20 if run else .10), -16 * rise)


def pose(rig, legs, name, t):
    joints = rig.pose.bones
    for bone in joints:
        bone.rotation_mode = "QUATERNION"
        bone.rotation_quaternion.identity()
        bone.location.zero()
    hand = Vector((-.615, -.24, 1.18))
    spear_pitch = 10.
    hip = Vector((0, 0, -.025))
    turn, lean, fall, front = 0., 0., 0., False
    legs_travel = [(0., 0., 0.)] * 2
    left_swing = 0.
    if name in GAIT:
        frames, speed = GAIT[name]
        run = name == "Run"
        wave = math.sin(t * math.tau)
        hip.z -= (.075 if run else .033) + (.038 if run else .021) * math.cos(2 * t * math.tau)
        hip.x = wave * .025
        turn = wave * (8 if run else 5)
        lean = -13 if run else -5
        left_swing = wave * (35 if run else 22)
        hand.y += wave * (.145 if run else .075)
        hand.z += wave * (.05 if run else .035)
        spear_pitch = (26 if run else 13) + wave * 6
        legs_travel = [gait_foot(t + phase, frames, speed, run) for phase in (0., .5)]
    elif name == "Windup":
        draw = smooth(0., .65, t)
        hand = hand.lerp(Vector((-.665, .06, 1.47)), draw)
        spear_pitch += 62 * draw
        lean = 6 * draw
        turn = -16 * draw
        hip.z -= .085 * draw
    elif name == "Attack":
        thrust = (1 - smooth(.17, 1., t))
        hand = hand.lerp(Vector((-.46, -.69, 1.36)), thrust)
        spear_pitch += 73 * thrust
        lean = -24 * thrust
        turn = 19 * thrust
        hip.z -= .105 * thrust
        hip.y -= .07 * thrust
        legs_travel = [(-.18 * thrust, 0., 0.), (.12 * thrust, 0., 0.)]
    elif name == "LightHit":
        flinch = math.sin(math.pi * t) ** 2
        lean, turn, left_swing = 19 * flinch, -18 * flinch, 30 * flinch
        hip.z -= .068 * flinch
        hand.y += .21 * flinch
        spear_pitch -= 22 * flinch
    elif name == "Knockdown":
        fall = smooth(.02, .44, t)
    elif name.startswith("Recovery"):
        fall = 1 - smooth(.08, .93, t)
        front = name == "RecoveryFront"
        lean = -35 * math.sin(t * math.pi) ** 2
        reach = smooth(.35, .63, t) * (1 - smooth(.70, 1, t))
        hand += Vector((-.13, -.15, -.14)) * reach
        spear_pitch += 18 * reach
    else:
        breathe = 1 - math.cos(t * math.tau)
        hip.z -= .009 * breathe
        hand.z += .012 * breathe
        spear_pitch += 2 * breathe

    fall_side = 1 if front else -1
    offset(joints["pelvis"], (hip + Vector((0, -.065 * fall_side * fall, -.53 * fall))) * SCALE)
    angles(joints["pelvis"], fall_side * 84 * fall, turn * -.35)
    angles(joints["spine"], -lean * .35)
    angles(joints["chest"], -lean * .65, turn)
    angles(joints["head"], lean * .42 - 12 * fall, -turn * .42)
    angles(joints["upperarm_l"], left_swing, 0, 40 - fall * 25)
    angles(joints["forearm_l"], left_swing * .39 + 14 + fall * 20, 0, 7)
    bpy.context.view_layer.update()
    spear_arm(rig, hand * SCALE, spear_pitch)
    fingers = joints["fingers_r"]
    curl_axis = fingers.bone.matrix_local.to_3x3().inverted() @ SHAFT
    fingers.rotation_quaternion = Quaternion(curl_axis, math.radians(CURL_DEGREES * (1 - fall)))
    # Blend off the grip pose as the guard falls. The empty arm opens out.
    for part, pitch, roll in (("upperarm_r", 34, -18), ("forearm_r", -56, -8), ("hand_r", 0, 0)):
        bone = joints[part]
        held = bone.rotation_quaternion.copy()
        angles(bone, pitch, 0, roll)
        bone.rotation_quaternion = held.slerp(bone.rotation_quaternion, fall)
    for (side, leg), motion in zip(legs.items(), legs_travel):
        names, _ = leg
        travel, rise, pitch = motion
        plant_foot(rig, leg, travel * SCALE, rise * SCALE, pitch)
        if fall > .001:
            for name, pitch in zip(names, (-32 if front else 33, 54 if front else 33, -15)):
                bone = joints[name]
                planted = bone.rotation_quaternion.copy()
                angles(bone, pitch)
                bone.rotation_quaternion = planted.slerp(bone.rotation_quaternion, fall)


def build_clip(rig, mesh, legs, scene, name, frames, out):
    action = bpy.data.actions.new(f"A_Guard_{name}")
    action.use_fake_user = True
    rig.animation_data.action = action
    previous = {}
    floor = float("inf")
    for i in range(frames + 1):
        scene.frame_set(i + 1)
        pose(rig, legs, name, i / frames)
        bpy.context.view_layer.update()
        deformed = mesh.evaluated_get(bpy.context.evaluated_depsgraph_get())
        low = min(vertex.co.z for vertex in deformed.data.vertices)
        correction = max(0., -.002 - low)
        pelvis = rig.pose.bones["pelvis"]
        pelvis.location += pelvis.bone.matrix_local.to_3x3().inverted() @ Vector((0, 0, correction))
        floor = min(floor, low + correction)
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
    scene.frame_start, scene.frame_end = 1, frames + 1
    export_fbx(out / (action.name + ".fbx"), rig)
    return {"seconds": frames / FPS, "min_z_cm": round(floor * 100, 3)}


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--master", required=True, type=Path)
    parser.add_argument("--out", required=True, type=Path)
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.open_mainfile(filepath=str(args.master.resolve()))
    scene = bpy.context.scene
    mesh = scene.objects["SM_Guard"]
    for obj in list(scene.objects):
        if obj != mesh:
            bpy.data.objects.remove(obj, do_unlink=True)
    choose(mesh)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    assert len(mesh.data.vertices) == 1915 and len(mesh.data.polygons) == 3838
    assert len(mesh.data.materials) == 1 and len(mesh.data.uv_layers) == 1
    mesh.scale = (SCALE,) * 3
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    scene.render.fps = FPS
    rig, legs = create_rig(mesh)
    report = {"vertices": len(mesh.data.vertices), "triangles": len(mesh.data.polygons),
              "bones": len(rig.data.bones), "max_weight_error": skin(mesh, rig)}
    export_fbx(out / "SK_Guard.fbx", rig, mesh)
    report["clips"] = {name: build_clip(rig, mesh, legs, scene, name, frames, out)
                       for name, frames in CLIPS.items()}
    rig.animation_data.action = bpy.data.actions["A_Guard_Idle"]
    scene.frame_start, scene.frame_end = 1, CLIPS["Idle"] + 1
    scene.frame_set(1)
    choose(rig)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str(out / "Guard_Rig.blend"))
    (out / "production.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
