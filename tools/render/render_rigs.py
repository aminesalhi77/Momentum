# tools/render/render_rigs.py — renders every exercise animation for the app.
#
#   momentum_rigexport rigs.json 12
#   python3 render_rigs.py --rigs rigs.json --char Xbot.glb --out out/ [--ids a,b] [--frames 0,5]
#
# Per exercise and view (0 = three-quarter "side", 1 = front) it writes
#   out/<id>/v<view>/f###.jpg   studio frame (figure composited over the backdrop plate)
#   out/<id>/v<view>/m###.png   muscle mask: L = muscle index * 15, A = coverage
#   out/<id>/meta.json          loop length, frame count, 2D joints per frame (0..1 image coords)
import argparse
import json
import math
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import bpy  # noqa: E402
import numpy as np  # noqa: E402
import OpenEXR  # noqa: E402
from bpy_extras.object_utils import world_to_camera_view  # noqa: E402
from mathutils import Vector  # noqa: E402
from PIL import Image  # noqa: E402

import mombl as M  # noqa: E402
import props as PR  # noqa: E402

PITCH = 7.0          # camera tilt (degrees) so the floor reads as a surface
MIN_ORTHO = 2.35     # metres visible: keeps the lifter the same size across exercises


def parse():
    ap = argparse.ArgumentParser()
    ap.add_argument("--rigs", required=True)
    ap.add_argument("--char", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--ids", default="")
    ap.add_argument("--views", default="0,1")
    ap.add_argument("--frames", default="", help="subset of frame indices (preview)")
    ap.add_argument("--res", type=int, default=512)
    ap.add_argument("--samples", type=int, default=20)
    ap.add_argument("--quality", type=int, default=86)
    ap.add_argument("--studio", default="brand", choices=["brand", "blue"])
    return ap.parse_args()


def camera_axes(rig):
    R = rig.matrix_world.to_3x3()
    p = math.radians(PITCH)
    fwd = R @ Vector((0, math.cos(p), -math.sin(p)))
    right = R @ Vector((1, 0, 0))
    up = right.cross(fwd).normalized()
    return right, up, fwd


def frame_view(rig, cam, pts):
    right, up, fwd = camera_axes(rig)
    us = [q.dot(right) for q in pts]
    vs = [q.dot(up) for q in pts]
    w, h = max(us) - min(us), max(vs) - min(vs)
    ortho = max(MIN_ORTHO, 1.16 * max(w, h) + 0.15)
    cu = (max(us) + min(us)) / 2
    cv = (max(vs) + min(vs)) / 2
    # keep the figure slightly low in frame (room for the head-room UI overlays at the top)
    cv += ortho * 0.04
    rig.rotation_euler[2] = rig.rotation_euler[2]
    cam.data.ortho_scale = ortho
    cam.rotation_mode = "XYZ"
    cam.rotation_euler = (math.radians(90 - PITCH), 0, 0)
    world = right * cu + up * cv - fwd * 9.0
    cam.location = rig.matrix_world.inverted() @ world
    bpy.context.view_layer.update()
    return ortho


def set_format(scene, fmt, mode):
    st = scene.render.image_settings
    multi = fmt == "EXR_MULTI"
    if hasattr(st, "media_type"):          # Blender 5: multilayer is a media type
        st.media_type = "MULTI_LAYER_IMAGE" if multi else "IMAGE"
    if multi:
        if not hasattr(st, "media_type"):
            st.file_format = "OPEN_EXR_MULTILAYER"
        st.color_depth = "16"
        st.exr_codec = "NONE"
    else:
        st.file_format = fmt
        st.color_mode = mode
        st.color_depth = "8"


def bbox_points(o):
    return [o.matrix_world @ Vector(c) for c in o.bound_box]


def exr_mask(path, w, h):
    f = OpenEXR.File(path)
    ch = {}
    for part in f.parts:            # Blender writes every pass as its own EXR part
        ch.update(part.channels)
    planes = []
    for i in range(len(M.MUSCLES)):
        tag = ".m%02d." % (i + 1)
        key = next((k for k in ch if tag in k + "."), None)
        if key is None:
            planes.append(np.zeros((h, w), np.float32))
            continue
        planes.append(np.asarray(ch[key].pixels, dtype=np.float32).reshape(h, w))
    stack = np.clip(np.stack(planes), 0, 1)
    idx = np.argmax(stack, axis=0) + 1
    cov = np.clip(stack.sum(axis=0), 0, 1)
    idx[cov < 0.02] = 0
    L = (idx * 15).astype(np.uint8)
    A = (cov * 255).round().astype(np.uint8)
    return Image.merge("LA", (Image.fromarray(L), Image.fromarray(A)))


def main():
    a = parse()
    rigs = json.load(open(a.rigs))["rigs"]
    if a.ids:
        want = a.ids.split(",")
        rigs = [r for r in rigs if r["id"] in want]
    views = [int(v) for v in a.views.split(",")]
    only = [int(f) for f in a.frames.split(",")] if a.frames else None

    M.reset()
    scene = M.setup_render(res=a.res, samples=a.samples, transparent=True)
    arm = M.load_character(a.char)
    M.assign_muscles(arm)
    M.style_character(arm)
    rig, cam = M.studio(**(M.BRAND_STUDIO if a.studio == "brand" else {}))
    cyc = bpy.data.objects["Cyclorama"]
    # Figure pass: the cyclorama stays for bounce light but is invisible to the camera; a disc
    # under the subject catches the contact shadows. Background pixels then cost almost nothing.
    bpy.ops.mesh.primitive_circle_add(vertices=64, radius=1.9, fill_type="NGON", location=(0, 0, 0.0008))
    catcher = bpy.context.active_object
    catcher.name = "Catcher"
    catcher.data.materials.append(cyc.data.materials[0])
    catcher.is_shadow_catcher = True
    poser = M.Poser(arm)
    mats = PR.Mats()
    tmp = os.path.join(a.out, "_tmp")
    os.makedirs(tmp, exist_ok=True)
    body = M.body_meshes(arm)

    for r in rigs:
        rid, prop = r["id"], r["prop"]
        t0 = time.time()
        M.clear_collection(PR.COLL)
        frames = [{"J": {k: M.r2b(p) for k, p in zip(M.RJ, fr["joints"])}, "raw": fr} for fr in r["frames"]]
        upd = PR.build(prop, r, mats, frames)
        grip = PR.grip_for(prop)
        prop_objs = list(bpy.data.collections[PR.COLL].objects)
        meta = {"id": rid, "loopSeconds": r["loopSeconds"], "frames": len(frames), "views": {}}

        # pose every frame once: bounds for framing
        posed = []
        for f in frames:
            G = poser.solve(f["J"], grip=grip, thumb=grip)
            posed.append(G)

        for view in views:
            M.set_view(rig, cam, view, 1.0, 0.0, MIN_ORTHO)
            for o in prop_objs:
                o.hide_render = view in list(o.get("hide_views", []))
            pts = []
            for f, G in zip(frames, posed):
                poser.apply(G)
                upd({"J": f["J"], "poser": poser, "frame": f["raw"]})
                bpy.context.view_layer.update()
                jp = poser.joints2d_points()
                pts += jp
                pts += [jp[2] + Vector((0, 0, 0.14)), jp[13] + Vector((0, -0.03, -0.02))]
                for o in prop_objs:
                    if not o.hide_render and o.name.split(".")[0] not in ("Mat", "LPBase", "TowerBase", "RackBase",
                                                                          "PullBase", "DipBase"):
                        pts += bbox_points(o)
            pts += [Vector((0, 0, 0)), Vector((0, 0, 1.75))]
            ortho = frame_view(rig, cam, pts)
            vdir = os.path.join(a.out, rid, "v%d" % view)
            os.makedirs(vdir, exist_ok=True)

            # backdrop plate for this framing (no subject)
            for o in body + prop_objs + [catcher]:
                o.hide_render = True
            cyc.visible_camera = True
            scene.render.film_transparent = False
            set_format(scene, "PNG", "RGB")
            bg_path = os.path.join(tmp, "bg.png")
            scene.render.filepath = bg_path
            bpy.ops.render.render(write_still=True)
            bg = Image.open(bg_path).convert("RGBA")
            for o in body + [catcher]:
                o.hide_render = False
            for o in prop_objs:
                o.hide_render = view in list(o.get("hide_views", []))
            cyc.visible_camera = False
            scene.render.film_transparent = True

            joints2d = []
            for i, (f, G) in enumerate(zip(frames, posed)):
                poser.apply(G)
                upd({"J": f["J"], "poser": poser, "frame": f["raw"]})
                bpy.context.view_layer.update()
                jp = []
                for q in poser.joints2d_points():
                    c = world_to_camera_view(scene, cam, q)
                    jp.append([round(c.x, 4), round(1.0 - c.y, 4)])
                joints2d.append(jp)
                if only is not None and i not in only:
                    continue
                jpg = os.path.join(vdir, "f%03d.jpg" % i)
                msk = os.path.join(vdir, "m%03d.png" % i)
                if os.path.exists(jpg) and os.path.exists(msk):
                    continue          # resumable: frames already on disk are kept
                tr = time.time()
                bpy.ops.render.render()
                tr = time.time() - tr
                ts = time.time()
                res = bpy.data.images["Render Result"]
                set_format(scene, "PNG", "RGBA")
                fg_path = os.path.join(tmp, "fg.png")
                res.save_render(fg_path, scene=scene)
                set_format(scene, "EXR_MULTI", None)
                exr_path = os.path.join(tmp, "fg.exr")
                res.save_render(exr_path, scene=scene)
                fg = Image.open(fg_path).convert("RGBA")
                Image.alpha_composite(bg, fg).convert("RGB").save(jpg, quality=a.quality, optimize=True,
                                                                   progressive=True)
                exr_mask(exr_path, a.res, a.res).save(msk, optimize=True)
                if i % 8 == 0:
                    print("  %s v%d f%03d render %.2fs save %.2fs" % (rid, view, i, tr, time.time() - ts), flush=True)
            meta["views"][str(view)] = {"ortho": round(ortho, 4), "joints": joints2d}
        with open(os.path.join(a.out, rid, "meta.json"), "w") as fh:
            json.dump(meta, fh, separators=(",", ":"))
        print("DONE %s %.1fs" % (rid, time.time() - t0), flush=True)


if __name__ == "__main__":
    main()
