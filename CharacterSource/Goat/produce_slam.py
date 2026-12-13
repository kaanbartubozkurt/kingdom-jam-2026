"""Bake the Air Slam poses from the existing SG-21 goat rig."""
import argparse
import sys
from pathlib import Path

import bpy
from mathutils import Matrix

sys.path.insert(0, str(Path(__file__).resolve().parent))
from produce_goat import export_fbx, make_action, smooth


def dive(t):
    tuck = smooth(0, .17, t)
    return {
        "body": (0, 0, -.024 * tuck),
        "pelvis": (10 * tuck, 0, 0),
        "chest": (18 * tuck, 0, 0),
        "neck": (22 * tuck, 0, 0),
        "head": (14 * tuck, 0, 0),
        "ears": (-24 * tuck, 20 * tuck),
        "tail": (34 * tuck, 0),
        "legs": [(y * tuck, z * tuck, pitch * tuck) for y, z, pitch in
                 ((.061, .104, 17), (.042, .091, 13), (-.078, .218, -38), (-.064, .195, -34))],
    }


def impact(t):
    windup = 1 - smooth(0, .21, t)
    compression = smooth(0, .21, t) * (1 - smooth(.33, .77, t))
    rebound = smooth(.42, .69, t) * (1 - smooth(.69, 1, t))
    return {
        "body": (0, -.025 * compression, -.024 * windup - .112 * compression + .012 * rebound),
        "pelvis": (10 * windup + 5 * compression, 0, 0),
        "chest": (18 * windup + 13 * compression - 9 * rebound, 0, 0),
        "neck": (22 * windup + 19 * compression - 10 * rebound, 0, 0),
        "head": (14 * windup + 8 * compression - 6 * rebound, 0, 0),
        "ears": (-24 * windup + 32 * compression, 20 * windup - 24 * compression),
        "tail": (34 * windup + 24 * compression - 12 * rebound, 0),
        "legs": [(y * windup, z * windup, pitch * windup) for y, z, pitch in
                 ((.061, .104, 17), (.042, .091, 13), (-.078, .218, -38), (-.064, .195, -34))],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True)
    out = parser.parse_args(sys.argv[sys.argv.index("--") + 1:]).out.resolve()
    out.mkdir(parents=True, exist_ok=True)

    rig = bpy.data.objects["GoatRig"]
    scene = bpy.context.scene
    legs = []
    for region in ("front", "rear"):
        for side in ("l", "r"):
            names = tuple(f"{region}_{part}_{side}" for part in ("upper", "lower", "cannon", "hoof"))
            bones = [rig.data.bones[name] for name in names]
            rest = [bone.head_local.copy() for bone in bones] + [bones[-1].tail_local.copy()]
            legs.append((region, side, names, rest))

    clips = [(make_action(rig, legs, name, frames, pose)[0], frames)
             for name, frames, pose in (("SlamDive", 31, dive), ("SlamImpact", 23, impact))]
    scene.unit_settings.scale_length = .01
    rig.data.transform(Matrix.Scale(100.0, 4))
    for action, frames in clips:
        for layer in action.layers:
            for strip in layer.strips:
                for slot in action.slots:
                    for curve in strip.channelbag(slot).fcurves:
                        if curve.data_path.endswith(".location"):
                            for key in curve.keyframe_points:
                                key.co.y *= 100
                            curve.update()
        rig.animation_data.action = action
        scene.frame_start, scene.frame_end = 1, frames + 1
        scene.frame_set(1)
        export_fbx(out / f"{action.name}.fbx", rig)


if __name__ == "__main__":
    main()
