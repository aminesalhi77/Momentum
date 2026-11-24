# tools/render/render_avatar.py — the profile avatar in its six poses.
#
#   python3 render_avatar.py --rigs rigs.json --char Xbot.glb --out ../../assets/art/avatar
#
# For every pose: pose<N>.png (neutral shading, transparent) and pose<N>_parts.png
# (grey = body part index * 25, alpha = coverage). The app multiplies skin tone and outfit
# colours into the shading per part, so one render serves every look.
import argparse
import json
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import bpy  # noqa: E402
import numpy as np  # noqa: E402
import OpenEXR  # noqa: E402
from mathutils import Vector  # noqa: E402
from PIL import Image  # noqa: E402

import mombl as M  # noqa: E402

# 1 torso, 2 upper arm, 3 forearm, 4 hand, 5 pelvis, 6 thigh, 7 shin, 8 foot, 9 head + neck
PARTS = ["torso", "upper_arm", "forearm", "hand", "pelvis", "thigh", "shin", "foot", "head"]


def part_of(bone, z):
    if bone in ("Head", "Neck", "HeadTop_End") or "Eye" in bone:
        return 9
    if bone.endswith("ForeArm"):
        return 3
    if "Hand" in bone:
        return 4
    if bone.endswith("Arm"):
        return 2
    if bone.endswith("Shoulder") or bone.startswith("Spine"):
        return 1
    if bone == "Hips":
        return 5 if z < 1.06 else 1
    if bone.endswith("UpLeg"):
        return 5 if z > 0.86 else 6
    if bone.endswith("Leg"):
        return 7
    if "Foot" in bone or "Toe" in bone:
        return 8
    return 1


def assign_parts(arm):
    vl = bpy.context.view_layer
    for i, name in enumerate(PARTS):
        key = "p%02d" % (i + 1)
        if key not in vl.aovs:
            a = vl.aovs.add()
            a.name = key
            a.type = "VALUE"
    for o in M.body_meshes(arm):
        me = o.data
        names = {g.index: g.name.replace(M.P, "") for g in o.vertex_groups}
        mw = o.matrix_world
        vb = []
        for v in me.vertices:
            best, bw = "", 0.0
            for g in v.groups:
                if g.weight > bw:
                    best, bw = names.get(g.group, ""), g.weight
            vb.append(best)
        attr = me.attributes.get("part") or me.attributes.new("part", "FLOAT", "FACE")
        for p in me.polygons:
            bones = [vb[i] for i in p.vertices]
            b = max(set(bones), key=bones.count)
            attr.data[p.index].value = float(part_of(b, (mw @ p.center).z))
        surface = "Surface" in o.name
        m = bpy.data.materials.new("AvatarSkin" if surface else "AvatarJoints")
        m.use_nodes = True
        nt = m.node_tree
        bsdf = nt.nodes["Principled BSDF"]
        if surface:
            bsdf.inputs["Base Color"].default_value = M.hexcol("#E9E9E9")
            bsdf.inputs["Roughness"].default_value = 0.42
            bsdf.inputs["Coat Weight"].default_value = 0.12
            at = nt.nodes.new("ShaderNodeAttribute")
            at.attribute_name = "part"
            for i in range(len(PARTS)):
                cmp = nt.nodes.new("ShaderNodeMath")
                cmp.operation = "COMPARE"
                cmp.inputs[1].default_value = float(i + 1)
                cmp.inputs[2].default_value = 0.25
                nt.links.new(at.outputs["Fac"], cmp.inputs[0])
                out = nt.nodes.new("ShaderNodeOutputAOV")
                out.aov_name = "p%02d" % (i + 1)
                nt.links.new(cmp.outputs[0], out.inputs["Value"])
        else:
            bsdf.inputs["Base Color"].default_value = M.hexcol("#1E2532")
            bsdf.inputs["Roughness"].default_value = 0.3
            bsdf.inputs["Metallic"].default_value = 0.6
        o.data.materials.clear()
        o.data.materials.append(m)


def rig(p):
    return M.r2b(p)


def poses(stand):
    """Joint targets (rig coordinates) for the six avatar poses, built from a standing frame."""
    base = {k: list(v) for k, v in zip(M.RJ, stand)}

    def arm(J, side, elbow, hand):
        sh = J["shoulder_" + side]
        J["elbow_" + side] = [sh[0] + elbow[0], sh[1] + elbow[1], sh[2] + elbow[2]]
        e = J["elbow_" + side]
        J["hand_" + side] = [e[0] + hand[0], e[1] + hand[1], e[2] + hand[2]]

    def hip_hands(J, side):
        s = 1 if side == "l" else -1
        arm(J, side, (-0.07, -0.19, s * 0.20), (0.05, -0.15, -s * 0.12))

    def flex(J, side):
        s = 1 if side == "l" else -1
        arm(J, side, (0.02, 0.03, s * 0.275), (0.02, 0.32, -s * 0.06))

    def widen(J, d):
        for side, s in (("l", 1), ("r", -1)):
            for j in ("knee_", "ankle_", "heel_", "toe_"):
                J[j + side][2] += s * d * (0.55 if j == "knee_" else 1.0)

    out = []
    # 0 relaxed
    J = {k: list(v) for k, v in base.items()}
    arm(J, "l", (0.0, -0.27, 0.06), (0.05, -0.33, 0.01))
    arm(J, "r", (0.0, -0.27, -0.06), (0.05, -0.33, -0.01))
    out.append((J, 0.35))
    # 1 hands on hips
    J = {k: list(v) for k, v in base.items()}
    hip_hands(J, "l")
    hip_hands(J, "r")
    widen(J, 0.04)
    out.append((J, 0.7))
    # 2 fist up
    J = {k: list(v) for k, v in base.items()}
    arm(J, "r", (0.03, 0.26, -0.08), (0.02, 0.33, 0.01))
    hip_hands(J, "l")
    out.append((J, 1.0))
    # 3 single flex
    J = {k: list(v) for k, v in base.items()}
    flex(J, "r")
    hip_hands(J, "l")
    widen(J, 0.03)
    out.append((J, 1.0))
    # 4 double biceps
    J = {k: list(v) for k, v in base.items()}
    flex(J, "l")
    flex(J, "r")
    widen(J, 0.06)
    out.append((J, 1.0))
    # 5 hero: wide stance, chest up, fists on hips
    J = {k: list(v) for k, v in base.items()}
    hip_hands(J, "l")
    hip_hands(J, "r")
    widen(J, 0.13)
    J["head"][0] -= 0.015
    J["head"][1] += 0.01
    out.append((J, 1.0))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--rigs", required=True)
    ap.add_argument("--char", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--samples", type=int, default=40)
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    rigs = {r["id"]: r for r in json.load(open(a.rigs))["rigs"]}
    stand = rigs["calf_raise"]["frames"][0]["joints"]

    M.reset()
    s = M.setup_render(res=600, samples=a.samples, transparent=True)
    s.render.resolution_y = 760
    arm = M.load_character(a.char)
    assign_parts(arm)
    rig_, cam = M.studio()
    bpy.data.objects["Cyclorama"].visible_camera = False
    M.VIEW_AZIMUTH[5] = 16.0
    # 3 degrees of tilt drops the view centre by dist*tan(3) — lift the camera to keep it at 1.1 m
    M.set_view(rig_, cam, 5, 1.10 + 8.0 * math.tan(math.radians(3)), 0.0, 2.45)
    cam.rotation_euler = (math.radians(87), 0, 0)
    poser = M.Poser(arm)
    tmp = os.path.join(a.out, "_tmp.exr")
    for i, (J, grip) in enumerate(poses(stand)):
        T = {k: rig(v) for k, v in J.items()}
        # keep the feet planted on the floor
        poser.apply(poser.solve(T, grip=grip, thumb=grip))
        bpy.ops.render.render()
        res = bpy.data.images["Render Result"]
        st = s.render.image_settings
        st.media_type = "IMAGE"
        st.file_format = "PNG"
        st.color_mode = "RGBA"
        st.color_depth = "8"
        res.save_render(os.path.join(a.out, "pose%d.png" % i), scene=s)
        st.media_type = "MULTI_LAYER_IMAGE"
        st.color_depth = "16"
        st.exr_codec = "NONE"
        res.save_render(tmp, scene=s)
        f = OpenEXR.File(tmp)
        ch = {}
        for part in f.parts:
            ch.update(part.channels)
        w, h = s.render.resolution_x, s.render.resolution_y
        planes = []
        for k in range(len(PARTS)):
            key = next((c for c in ch if (".p%02d." % (k + 1)) in c + "."), None)
            planes.append(np.zeros((h, w), np.float32) if key is None
                          else np.asarray(ch[key].pixels, np.float32).reshape(h, w))
        stack = np.clip(np.stack(planes), 0, 1)
        idx = np.argmax(stack, axis=0) + 1
        cov = np.clip(stack.sum(axis=0), 0, 1)
        idx[cov < 0.02] = 0
        Image.merge("LA", (Image.fromarray((idx * 25).astype(np.uint8)),
                           Image.fromarray((cov * 255).round().astype(np.uint8)))).save(
            os.path.join(a.out, "pose%d_parts.png" % i), optimize=True)
        print("avatar pose", i, flush=True)
    os.remove(tmp)


if __name__ == "__main__":
    main()
