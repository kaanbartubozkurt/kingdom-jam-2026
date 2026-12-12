"""Transfer DevB shading and polish five clips on the existing SG-22 armature."""

import argparse
import json
import math
import sys
from pathlib import Path

import bpy
from mathutils import Matrix, Vector
from mathutils.kdtree import KDTree

sys.path.insert(0, str(Path(__file__).resolve().parent))
from produce_king import FPS, animate, choose, curves, export_fbx, smooth


GAITS = {"Walk": (46, 140, .48, .084), "Run": (28, 300, .295, .150)}
ARMS = ((83., 3., 13.), (84., 5., 16.))
GESTURES = {
    # Phase, hip lift, chest pitch, chest yaw, head pitch, head yaw, left and right arms.
    "Speech": (150, (
        (0, -.031, -4, 0, -8, 0, ARMS),
        (.14, -.04, 4, -11, -9, -15, ((77, 12, 31), (59, 20, 42))),
        (.28, -.015, -11, -8, -8, -9, ((79, 20, 43), (23, 24, 20))),
        (.44, -.036, 4, 13, -7, 21, ((42, 30, 42), (73, 2, 26))),
        (.63, -.018, -13, 8, -7, 9, ((27, 21, 33), (75, 12, 40))),
        (.82, -.034, -5, -5, -9, -5, ((76, 8, 25), (54, 15, 51))),
        (1, -.031, -4, 0, -8, 0, ARMS),
    )),
    "Celebration": (122, (
        (0, -.031, -4, 0, -8, 0, ARMS),
        (.16, -.133, 16, -6, -8, -5, ((69, 21, 62), (63, 24, 57))),
        (.34, -.012, -13, 9, -10, 5, ((-35, -7, 32), (-17, 9, 47))),
        (.49, -.070, 4, -9, -9, -12, ((17, 24, 57), (-28, 17, 38))),
        (.66, -.027, -16, 11, -11, 12, ((-31, -8, 38), (25, 16, 54))),
        (.82, -.070, 5, 1, -8, 4, ((56, 23, 48), (54, 26, 42))),
        (1, -.031, -4, 0, -8, 0, ARMS),
    )),
}


def transfer_shading(mesh, fbx):
    bpy.ops.import_scene.fbx(filepath=str(fbx), use_custom_normals=True, use_image_search=False)
    source, = [obj for obj in bpy.context.scene.objects if obj.type == "MESH" and obj != mesh]
    reference = source.data
    target = mesh.data
    if len(reference.vertices) != len(target.vertices) or len(reference.polygons) != len(target.polygons):
        raise RuntimeError("The original FBX and the SG-22 rig do not have matching topology")
    transform = mesh.matrix_world.inverted() @ source.matrix_world
    normal_matrix = transform.to_3x3().inverted().transposed()
    spatial = KDTree(len(reference.vertices))
    for vertex in reference.vertices:
        spatial.insert(transform @ vertex.co, vertex.index)
    spatial.balance()
    pairs = [spatial.find(vertex.co) for vertex in target.vertices]
    vertex_map = [match[1] for match in pairs]
    if len(set(vertex_map)) != len(vertex_map) or max(match[2] for match in pairs) > 0.00001:
        raise RuntimeError("Cannot map the original FBX to the SG-22 rig without changing geometry")
    source_faces = {tuple(sorted(face.vertices)): face for face in reference.polygons}
    source_uv = reference.uv_layers.active.data
    target_uv = target.uv_layers.active.data
    target_normals = [None] * len(target.loops)
    for face in target.polygons:
        match = source_faces[tuple(sorted(vertex_map[v] for v in face.vertices))]
        corners = {reference.loops[i].vertex_index: i for i in match.loop_indices}
        face.use_smooth = match.use_smooth
        for loop_index in face.loop_indices:
            original = corners[vertex_map[target.loops[loop_index].vertex_index]]
            target_uv[loop_index].uv = source_uv[original].uv
            target_normals[loop_index] = (normal_matrix @ reference.corner_normals[original].vector).normalized()
    target.normals_split_custom_set(target_normals)
    target.update()
    bpy.data.objects.remove(source, do_unlink=True)
    return max(match[2] for match in pairs) * 100


def idle(t):
    p = math.tau * t
    return {"body": (0, 0, -.031 + .009 * math.sin(p)),
            "pelvis": (1, 0, 1.8 * math.sin(p)), "spine": (-1.6, -.9 * math.cos(p), 0),
            "chest": (-5 + 2.2 * math.sin(p + .7), 2.5 * math.sin(p), 0),
            "head": (-9 - 1.6 * math.sin(p), 5.3 * math.sin(p - .6), 1.3 * math.cos(p)),
            "arms": ((83 + math.sin(p), 3, 13), (84 - math.sin(p), 5, 16)),
            "articulated_arms": True, "cape": (1.7 * math.sin(p - .7), 2.8 * math.sin(p - 1.2)),
            "belly": -.009 * math.sin(p - .52)}


def walk_or_run(name, t):
    frames, speed, duty, lift = GAITS[name]
    phase = math.tau * t
    running = name == "Run"
    stroke = speed / 100 * (frames / FPS) * duty
    feet = []
    for shift in (0, .5):
        step = (t + shift) % 1
        if step < duty:
            feet.append((stroke * (step / duty - .5), 0, 0))
        else:
            swing = (step - duty) / (1 - duty)
            arc = math.sin(math.pi * swing) ** 2
            feet.append((stroke * (.5 - smooth(0, 1, swing)), lift * arc, 25 * math.sin(math.tau * swing) * arc))
    stride = math.sin(phase)
    forward_swing = math.sin(phase - .38)
    return {"body": ((.021 if running else .025) * math.cos(phase), 0,
                     (-.102 if running else -.115) + .014 * math.cos(2 * phase)),
            "pelvis": (6 if running else 1, 10 * stride, 4 * math.cos(phase)),
            "spine": (6 if running else -7, -13 * stride, -4 * math.cos(phase)),
            "chest": (2 if running else -5, -4 * stride, -2 * math.cos(phase)),
            "head": (-12 if running else -7, 4 * stride, 1.5 * math.cos(phase)),
            "arms": ((78, 13 - 38 * forward_swing, 49 - 8 * stride),
                     (81, 13 + 36 * forward_swing, 53 + 8 * stride)) if running else
                    ((84, 4 - 20 * forward_swing, 18 - 5 * stride), (86, 6 + 22 * forward_swing, 21 + 5 * stride)),
            "feet": feet, "articulated_arms": True,
            "cape": (-14 if running else -5, (10 if running else 7) * math.sin(phase - 1.15)),
            "belly": (.015 if running else .010) * math.sin(2 * phase - .78)}


def gesture(name, t):
    _, keys = GESTURES[name]
    for a, b in zip(keys, keys[1:]):
        if a[0] <= t <= b[0]:
            weight = smooth(a[0], b[0], t)
            lift, pitch, yaw, head_pitch, head_yaw = (x + (y - x) * weight for x, y in zip(a[1:6], b[1:6]))
            arms = tuple(tuple(x + (y - x) * weight for x, y in zip(aa, bb)) for aa, bb in zip(a[6], b[6]))
            break
    accent = math.sin(math.pi * t)
    return {"body": (0, 0, lift), "pelvis": (.31 * pitch, -.21 * yaw, 0),
            "spine": (-.17 * pitch, -.20 * yaw, 0), "chest": (pitch, yaw, .15 * yaw),
            "head": (head_pitch - .52 * pitch, head_yaw, -.22 * yaw), "arms": arms,
            "articulated_arms": True, "cape": (-.44 * pitch, 7 * accent * math.sin(2 * math.tau * t - .8)),
            "belly": .019 * accent * math.sin(2 * math.tau * t - .6)}


def leg_chains(rig):
    legs = []
    for side in ("l", "r"):
        names = tuple(f"{joint}_{side}" for joint in ("thigh", "shin", "foot"))
        points = [rig.data.bones[name].head_local.copy() for name in names]
        points.append(rig.data.bones[names[-1]].tail_local.copy())
        legs.append((names, points))
    return legs


def centi_units(rig, mesh, actions):
    bpy.context.scene.unit_settings.scale_length = .01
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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--original-fbx", type=Path, required=True)
    parser.add_argument("--rig", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.open_mainfile(filepath=str(args.rig.resolve()), load_ui=False)
    rig = bpy.data.objects["KingRig"]
    mesh = bpy.data.objects["SK_King"]
    scene = bpy.context.scene
    source_error = transfer_shading(mesh, args.original_fbx.resolve())
    scene.render.fps = FPS
    scene.render.fps_base = 1.
    clips = [("Idle", 186, idle)]
    clips += [(name, data[0], lambda t, name=name: walk_or_run(name, t)) for name, data in GAITS.items()]
    clips += [(name, data[0], lambda t, name=name: gesture(name, t)) for name, data in GESTURES.items()]
    actions = []
    report = {"bones": len(rig.data.bones), "corners_restored": len(mesh.data.loops),
              "max_source_position_error_cm": source_error, "clips": {}}
    for name, frames, pose in clips:
        bpy.data.actions.remove(bpy.data.actions[f"A_King_{name}"])
        action, ankles, _ = animate(rig, mesh, leg_chains(rig), scene, name, frames, pose)
        actions.append((action, frames))
        metrics = {"seconds": frames / FPS}
        if name in GAITS:
            _, speed, duty, _ = GAITS[name]
            residuals = [(ankles[i + 1][leg].y - ankles[i][leg].y) * FPS * 100 - speed
                         for leg in range(2) for i in range(frames) if ((i / frames + leg * .5) % 1) + 1 / frames < duty]
            metrics.update(speed_cm_s=speed, stance_velocity_rms_cm_s=math.sqrt(sum(v * v for v in residuals) / len(residuals)))
        report["clips"][name] = metrics
    assert len([action for action in bpy.data.actions if action.name.startswith("A_King_")]) == 12
    rig.animation_data.action = actions[0][0]
    scene.frame_start, scene.frame_end = 1, actions[0][1] + 1
    scene.frame_set(1)
    choose(rig)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str(out / "King_Rig.blend"))
    centi_units(rig, mesh, actions)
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
    (out / "polish.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
