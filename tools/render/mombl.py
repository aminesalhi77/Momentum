# tools/render/mombl.py — shared Blender helpers for the Momentum render pipeline.
#
# Coordinates: the app's rig uses x = forward, y = up, z = character's left (metres).
# Blender uses Z up and the character faces -Y, so rig (x, y, z) -> Blender (z, -x, y).
import math

import bpy
import bmesh
from mathutils import Matrix, Vector

RJ = ["pelvis", "neck", "head",
      "shoulder_l", "elbow_l", "hand_l", "shoulder_r", "elbow_r", "hand_r",
      "hip_l", "knee_l", "ankle_l", "heel_l", "toe_l",
      "hip_r", "knee_r", "ankle_r", "heel_r", "toe_r"]
P = "mixamorig:"

# Muscle indices: bit position in the app's Muscle enum + 1 (0 = no muscle).
MUSCLES = ["chest", "lats", "traps", "front_delt", "side_delt", "rear_delt", "biceps", "triceps",
           "forearms", "abs", "obliques", "lower_back", "glutes", "quads", "hamstrings", "calves"]
MI = {name: i + 1 for i, name in enumerate(MUSCLES)}


def r2b(p):
    return Vector((p[2], -p[0], p[1]))


def hexcol(h, a=1.0):
    h = h.lstrip("#")
    srgb = [int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4)]
    lin = [c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4 for c in srgb]
    return (*lin, a)


# ----------------------------------------------------------------------------- scene basics

def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def setup_render(res=540, samples=32, transparent=False):
    s = bpy.context.scene
    s.render.engine = "CYCLES"
    s.cycles.device = "CPU"
    s.cycles.samples = samples
    s.cycles.use_adaptive_sampling = True
    s.cycles.adaptive_threshold = 0.02
    s.cycles.use_denoising = True
    s.cycles.denoiser = "OPENIMAGEDENOISE"
    s.cycles.denoising_quality = "BALANCED"
    s.cycles.denoising_prefilter = "FAST"
    s.cycles.max_bounces = 6
    s.cycles.diffuse_bounces = 3
    s.cycles.glossy_bounces = 3
    s.cycles.transparent_max_bounces = 4
    s.cycles.transmission_bounces = 4
    s.render.resolution_x = res
    s.render.resolution_y = res
    s.render.resolution_percentage = 100
    s.render.film_transparent = transparent
    s.render.use_persistent_data = True
    s.view_settings.view_transform = "AgX"
    try:
        s.view_settings.look = "AgX - Medium High Contrast"
    except TypeError:
        pass
    return s


def material(name, color, rough=0.5, metal=0.0, emission=None, estr=0.0, coat=0.0, sheen=0.0):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    b = m.node_tree.nodes.get("Principled BSDF")
    b.inputs["Base Color"].default_value = hexcol(color) if isinstance(color, str) else color
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    if coat:
        b.inputs["Coat Weight"].default_value = coat
    if sheen:
        b.inputs["Sheen Weight"].default_value = sheen
    if emission:
        b.inputs["Emission Color"].default_value = hexcol(emission)
        b.inputs["Emission Strength"].default_value = estr
    return m


def link(obj, coll=None):
    (coll or bpy.context.scene.collection).objects.link(obj)
    return obj


def collection(name):
    c = bpy.data.collections.get(name)
    if not c:
        c = bpy.data.collections.new(name)
        bpy.context.scene.collection.children.link(c)
    return c


def clear_collection(name):
    c = bpy.data.collections.get(name)
    if not c:
        return
    for o in list(c.objects):
        bpy.data.objects.remove(o, do_unlink=True)


def shade_smooth(obj):
    for p in obj.data.polygons:
        p.use_smooth = True


# ----------------------------------------------------------------------------- primitives

def cylinder(name, a, b, r, mat, coll, verts=32, smooth=True, bevel=0.0):
    a, b = Vector(a), Vector(b)
    d = b - a
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=verts, radius1=r, radius2=r, depth=d.length)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(name, me)
    o.location = (a + b) / 2
    o.rotation_mode = "QUATERNION"
    o.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(d.normalized())
    o.data.materials.append(mat)
    if smooth:
        shade_smooth(o)
        for p in o.data.polygons:   # keep caps flat
            if abs(p.normal.z) > 0.99:
                p.use_smooth = False
    if bevel:
        mod = o.modifiers.new("bevel", "BEVEL")
        mod.width = bevel
        mod.segments = 3
        mod.limit_method = "ANGLE"
    return link(o, coll)


def box(name, center, size, mat, coll, bevel=0.01):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(name, me)
    o.location = center
    o.scale = size
    o.data.materials.append(mat)
    if bevel:
        mod = o.modifiers.new("bevel", "BEVEL")
        mod.width = bevel
        mod.segments = 4
        mod.affect = "EDGES"
        mod.harden_normals = True
        shade_smooth(o)
    return link(o, coll)


def place_axis(obj, center, axis):
    obj.location = Vector(center)
    obj.rotation_mode = "QUATERNION"
    obj.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(Vector(axis).normalized())


def disc_mesh(name, r, thick, mat, coll, verts=48, hole=0.026, lip=True):
    """Weight plate: a bevelled disc with a raised rim, axis along local Z."""
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=verts, radius1=r, radius2=r, depth=thick)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(name, me)
    o.data.materials.append(mat)
    shade_smooth(o)
    for p in o.data.polygons:
        if abs(p.normal.z) > 0.99:
            p.use_smooth = False
    mod = o.modifiers.new("bevel", "BEVEL")
    mod.width = thick * 0.22
    mod.segments = 4
    mod.limit_method = "ANGLE"
    return link(o, coll)


# ----------------------------------------------------------------------------- character

def load_character(path):
    bpy.ops.import_scene.gltf(filepath=path)
    for o in list(bpy.data.objects):
        if o.type == "MESH" and o.parent is None:
            bpy.data.objects.remove(o, do_unlink=True)
    arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    if arm.animation_data:
        arm.animation_data.action = None
        arm.animation_data_clear()
    for a in list(bpy.data.actions):
        bpy.data.actions.remove(a)
    for pb in arm.pose.bones:
        pb.matrix_basis = Matrix.Identity(4)
    bpy.context.view_layer.update()
    return arm


def body_meshes(arm):
    return [o for o in bpy.data.objects if o.type == "MESH" and o.parent == arm]


def assign_muscles(arm):
    """Face attribute 'muscle' (float index, 0 = none) from bone weights and rest normals."""
    A = arm.matrix_world
    surf = next(o for o in body_meshes(arm) if "Surface" in o.name)
    me = surf.data
    names = {g.index: g.name.replace(P, "") for g in surf.vertex_groups}
    arm_head = {s: A @ arm.data.bones[P + s + "Arm"].head_local for s in ("Left", "Right")}
    mw = surf.matrix_world
    nm = mw.to_3x3().inverted().transposed()
    vert_bone = []
    for v in me.vertices:
        best, bw = None, 0.0
        for g in v.groups:
            if g.weight > bw:
                best, bw = names.get(g.group), g.weight
        vert_bone.append(best or "")

    def classify(poly):
        c = mw @ poly.center
        n = (nm @ poly.normal).normalized()
        bones = [vert_bone[i] for i in poly.vertices]
        b = max(set(bones), key=bones.count)
        ax, z = abs(c.x), c.z
        front, back = n.y < -0.25, n.y > 0.25
        side = "Left" if c.x > 0 else "Right"
        if b.endswith("ForeArm") or "Hand" in b:
            return MI["forearms"]
        if b.endswith("Shoulder"):
            if n.z > 0.45 or back:
                return MI["traps"] if ax < 0.13 else MI["side_delt"]
            if front:
                return MI["chest"] if ax < 0.13 else MI["front_delt"]
            return MI["side_delt"]
        if b.endswith("Arm"):
            d = (c - arm_head[side]).length
            if d < 0.10:
                if n.y < -0.35:
                    return MI["front_delt"]
                if n.y > 0.35:
                    return MI["rear_delt"]
                return MI["side_delt"]
            if b.endswith("Arm"):
                if n.y < -0.05:
                    return MI["biceps"]
                if n.y > 0.05:
                    return MI["triceps"]
                return MI["biceps"] if n.z > 0 else MI["triceps"]
            return 0
        if b == "Neck":
            return MI["traps"] if back or n.z > 0.4 else 0
        if b in ("Spine", "Spine1", "Spine2"):
            if front:
                if z > 1.27:
                    return MI["chest"]
                if z > 0.98:
                    return MI["obliques"] if ax > 0.085 or abs(n.x) > 0.55 else MI["abs"]
                return 0
            if back:
                if z > 1.41 and ax < 0.11:
                    return MI["traps"]
                if z > 1.44:
                    return MI["rear_delt"]
                if z > 1.13:
                    return MI["lats"]
                return MI["lower_back"]
            if z > 1.02:
                return MI["lats"] if z > 1.15 else MI["obliques"]
            return 0
        if b == "Hips":
            if back and z < 1.02:
                return MI["glutes"]
            if back:
                return MI["lower_back"]
            if front and z > 0.98:
                return MI["abs"]
            return 0
        if b.endswith("UpLeg"):
            if back and z > 0.80:
                return MI["glutes"]
            if back or (n.y > 0.05 and abs(n.x) < 0.7):
                return MI["hamstrings"]
            if z < 0.9:
                return MI["quads"]
            return MI["glutes"] if n.y > 0 else MI["quads"]
        if b.endswith("Leg"):
            if n.y > 0.0 and z > 0.16:
                return MI["calves"]
            return 0
        return 0

    labels = [classify(p) for p in me.polygons]
    # smooth the labels: majority vote over edge neighbours removes speckles and jagged borders
    edge_faces = {}
    for p in me.polygons:
        for ek in p.edge_keys:
            edge_faces.setdefault(ek, []).append(p.index)
    nbrs = [set() for _ in me.polygons]
    for fs in edge_faces.values():
        for f in fs:
            nbrs[f].update(fs)
    for _ in range(4):
        new = labels[:]
        for i, ns in enumerate(nbrs):
            votes = {}
            for j in ns:
                votes[labels[j]] = votes.get(labels[j], 0) + (2 if j == i else 1)
            new[i] = max(votes.items(), key=lambda kv: kv[1])[0]
        labels = new
    attr = me.attributes.get("muscle") or me.attributes.new("muscle", "FLOAT", "FACE")
    for i, v in enumerate(labels):
        attr.data[i].value = float(v)
    return surf


def style_character(arm, body="#DCE2EA", joints="#1E2532"):
    """Satin 'studio mannequin' surface + graphite joints; per-muscle AOV outputs on the body."""
    vl = bpy.context.view_layer
    for i, name in enumerate(MUSCLES):
        key = "m%02d" % (i + 1)
        if key not in vl.aovs:
            a = vl.aovs.add()
            a.name = key
            a.type = "VALUE"
    for o in body_meshes(arm):
        is_surface = "Surface" in o.name
        m = bpy.data.materials.new("Body" if is_surface else "Joints")
        m.use_nodes = True
        nt = m.node_tree
        bsdf = nt.nodes["Principled BSDF"]
        if is_surface:
            bsdf.inputs["Base Color"].default_value = hexcol(body)
            bsdf.inputs["Roughness"].default_value = 0.38
            bsdf.inputs["Subsurface Weight"].default_value = 0.12
            bsdf.inputs["Subsurface Radius"].default_value = (0.05, 0.03, 0.02)
            bsdf.inputs["Coat Weight"].default_value = 0.15
            bsdf.inputs["Coat Roughness"].default_value = 0.25
            attr = nt.nodes.new("ShaderNodeAttribute")
            attr.attribute_name = "muscle"
            attr.attribute_type = "GEOMETRY"
            for i in range(len(MUSCLES)):
                cmp = nt.nodes.new("ShaderNodeMath")
                cmp.operation = "COMPARE"
                cmp.inputs[1].default_value = float(i + 1)
                cmp.inputs[2].default_value = 0.25
                nt.links.new(attr.outputs["Fac"], cmp.inputs[0])
                out = nt.nodes.new("ShaderNodeOutputAOV")
                out.aov_name = "m%02d" % (i + 1)
                nt.links.new(cmp.outputs[0], out.inputs["Value"])
        else:
            bsdf.inputs["Base Color"].default_value = hexcol(joints)
            bsdf.inputs["Roughness"].default_value = 0.3
            bsdf.inputs["Metallic"].default_value = 0.6
        o.data.materials.clear()
        o.data.materials.append(m)


class Poser:
    """Drives the Mixamo skeleton from solved rig joint positions (Blender world space)."""

    FINGERS = ["Index", "Middle", "Ring", "Pinky"]

    def __init__(self, arm):
        self.arm = arm
        self.A = arm.matrix_world.copy()
        self.Ai = self.A.inverted()
        self.bones = arm.data.bones
        self.rest = {b.name: b.matrix_local.copy() for b in self.bones}
        self.restW = {b.name: self.A @ b.matrix_local for b in self.bones}
        self.order = []

        def walk(b):
            self.order.append(b)
            for c in b.children:
                walk(c)

        for b in self.bones:
            if b.parent is None:
                walk(b)

    def head_rest(self, n):
        return self.A @ self.bones[P + n].head_local

    def grip_rest(self, side):
        h = self.head_rest(side + "Hand")
        m = self.head_rest(side + "HandMiddle1")
        return h + (m - h) * 0.6

    def solve(self, J, grip=0.0, thumb=0.0):
        """J: dict joint name -> Blender world Vector. Returns world-space G per bone."""
        G = {}
        hip_mid_r = (self.head_rest("LeftUpLeg") + self.head_rest("RightUpLeg")) / 2
        sh_mid_r = (self.head_rest("LeftArm") + self.head_rest("RightArm")) / 2 + Vector((0, 0, 0.035))
        up_r = (sh_mid_r - hip_mid_r).normalized()
        lat_r = (self.head_rest("LeftUpLeg") - self.head_rest("RightUpLeg")).normalized()
        up_t = (J["neck"] - J["pelvis"]).normalized()
        lat_t = (J["hip_l"] - J["hip_r"]).normalized()

        def frame(u, l):
            f = u.cross(l).normalized()
            l2 = f.cross(u).normalized()
            return Matrix((l2, f, u)).transposed()

        R = (frame(up_t, lat_t) @ frame(up_r, lat_r).transposed()).to_4x4()
        G_root = Matrix.Translation(J["pelvis"]) @ R @ Matrix.Translation(-hip_mid_r)

        aims = {
            "Neck": (lambda: (self.head_rest("Head") + Vector((0, 0.0, 0.085))), "head"),
            "LeftArm": (lambda: self.head_rest("LeftForeArm"), "elbow_l"),
            "LeftForeArm": (lambda: self.grip_rest("Left"), "hand_l"),
            "RightArm": (lambda: self.head_rest("RightForeArm"), "elbow_r"),
            "RightForeArm": (lambda: self.grip_rest("Right"), "hand_r"),
            "LeftUpLeg": (lambda: self.head_rest("LeftLeg"), "knee_l"),
            "LeftLeg": (lambda: self.head_rest("LeftFoot"), "ankle_l"),
            "LeftFoot": (lambda: self.head_rest("LeftToe_End"), "toe_l"),
            "RightUpLeg": (lambda: self.head_rest("RightLeg"), "knee_r"),
            "RightLeg": (lambda: self.head_rest("RightFoot"), "ankle_r"),
            "RightFoot": (lambda: self.head_rest("RightToe_End"), "toe_r"),
        }
        for b in self.order:
            n = b.name.replace(P, "")
            if b.parent is None:
                G[b.name] = G_root
                continue
            Gp = G[b.parent.name]
            g = Gp
            if n in aims:
                ref_fn, tgt = aims[n]
                h0 = self.A @ b.head_local
                h = Gp @ h0
                d0 = Gp.to_3x3() @ (ref_fn() - h0)
                t = J[tgt] - h
                if t.length > 1e-5 and d0.length > 1e-5:
                    q = d0.rotation_difference(t).to_matrix().to_4x4()
                    g = Matrix.Translation(h) @ q @ Matrix.Translation(-h) @ Gp
            else:
                for f in self.FINGERS:
                    if f in n and n[-1] in "123":
                        amt = grip * (1.0 if n[-1] != "1" else 0.85) + 0.12
                        g = self._curl(b, Gp, amt * math.radians(75))
                if "Thumb" in n and n[-1] in "23":
                    g = self._curl(b, Gp, (thumb * 0.8 + 0.1) * math.radians(45), axis=2)
            G[b.name] = g
        return G

    def _curl(self, b, Gp, ang, axis=0):
        """Flexes a finger segment toward the palm. In the rest T-pose palms face -Z, so the
        flexion axis is (hand direction x palm normal); 'axis' 2 bends the thumb across the palm."""
        side = "Left" if "Left" in b.name else "Right"
        h0 = self.A @ b.head_local
        h = Gp @ h0
        hand_dir = (self.head_rest(side + "HandMiddle1") - self.head_rest(side + "Hand")).normalized()
        palm = Vector((0, 0, -1))
        # rotating v about (v x palm) swings v toward the palm; the thumb points forward (-Y)
        ax_rest = hand_dir.cross(palm) if axis != 2 else Vector((0, -1, 0)).cross(palm)
        ax = (Gp.to_3x3() @ ax_rest).normalized()
        q = Matrix.Rotation(ang, 4, ax)
        return Matrix.Translation(h) @ q @ Matrix.Translation(-h) @ Gp

    def apply(self, G):
        posed = {}
        for b in self.order:
            Pb = self.Ai @ G[b.name] @ self.restW[b.name]
            if b.parent is None:
                default = self.rest[b.name]
            else:
                default = posed[b.parent.name] @ self.rest[b.parent.name].inverted() @ self.rest[b.name]
            self.arm.pose.bones[b.name].matrix_basis = default.inverted() @ Pb
            posed[b.name] = Pb
        bpy.context.view_layer.update()

    def world_head(self, name):
        pb = self.arm.pose.bones[P + name]
        return self.A @ pb.head

    def grip(self, side):
        h = self.world_head(side + "Hand")
        m = self.world_head(side + "HandMiddle1")
        return h + (m - h) * 0.6

    def joints2d_points(self):
        """Posed joint positions in the app's RJ order (Blender world)."""
        wh = self.world_head
        hip_l, hip_r = wh("LeftUpLeg"), wh("RightUpLeg")
        head = wh("Head") + (wh("HeadTop_End") - wh("Head")) * 0.45
        pts = {
            "pelvis": (hip_l + hip_r) / 2, "neck": wh("Neck"), "head": head,
            "shoulder_l": wh("LeftArm"), "elbow_l": wh("LeftForeArm"), "hand_l": self.grip("Left"),
            "shoulder_r": wh("RightArm"), "elbow_r": wh("RightForeArm"), "hand_r": self.grip("Right"),
            "hip_l": hip_l, "knee_l": wh("LeftLeg"), "ankle_l": wh("LeftFoot"),
            "heel_l": wh("LeftFoot") + Vector((0, 0, -0.07)), "toe_l": wh("LeftToe_End"),
            "hip_r": hip_r, "knee_r": wh("RightLeg"), "ankle_r": wh("RightFoot"),
            "heel_r": wh("RightFoot") + Vector((0, 0, -0.07)), "toe_r": wh("RightToe_End"),
        }
        return [pts[k] for k in RJ]


# ----------------------------------------------------------------------------- studio

# Brand studio: near-black charcoal set with crimson rim light (matches the app's crimson UI).
BRAND_STUDIO = dict(bg="#040405", floor="#111114", key=900.0, rim_color="#FF2A3C", warm="#FF6A50")


def studio(bg="#070D1A", floor="#16213A", key=900.0, rim_color="#7DB4FF", warm="#FFC58A"):
    """Camera rig (empty) carrying camera, lights and a curved cyclorama so every view gets
    identical lighting. Returns (rig, camera)."""
    s = bpy.context.scene
    world = bpy.data.worlds.new("World")
    s.world = world
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = hexcol(bg)
    world.node_tree.nodes["Background"].inputs[1].default_value = 0.15 if not rim_color.upper().startswith("#FF2") else 0.05

    rig = bpy.data.objects.new("CamRig", None)
    link(rig)

    # cyclorama: flat floor that curves up into a back wall, behind the subject
    bm = bmesh.new()
    prof = [(-8.0, 0.0)]
    R, y0 = 3.0, 2.2
    for i in range(0, 17):
        a = math.radians(90 * i / 16)
        prof.append((y0 + R * math.sin(a), R - R * math.cos(a)))
    prof.append((y0 + R, 12.0))
    rows = []
    for x in (-14.0, 14.0):
        rows.append([bm.verts.new((x, y, z)) for (y, z) in prof])
    for i in range(len(prof) - 1):
        bm.faces.new((rows[0][i], rows[0][i + 1], rows[1][i + 1], rows[1][i]))
    me = bpy.data.meshes.new("cyc")
    bm.to_mesh(me)
    bm.free()
    cyc = bpy.data.objects.new("Cyclorama", me)
    shade_smooth(cyc)
    mat = bpy.data.materials.new("Cyc")
    mat.use_nodes = True
    nt = mat.node_tree
    b = nt.nodes["Principled BSDF"]
    b.inputs["Roughness"].default_value = 0.42
    b.inputs["Specular IOR Level"].default_value = 0.35
    # floor-to-wall colour blend by height
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position = 0.0
    ramp.color_ramp.elements[0].color = hexcol(floor)
    ramp.color_ramp.elements[1].position = 1.0
    ramp.color_ramp.elements[1].color = hexcol(bg)
    mr = nt.nodes.new("ShaderNodeMapRange")
    mr.inputs["From Min"].default_value = 0.0
    mr.inputs["From Max"].default_value = 2.5
    nt.links.new(geo.outputs["Position"], sep.inputs[0])
    nt.links.new(sep.outputs["Z"], mr.inputs["Value"])
    nt.links.new(mr.outputs["Result"], ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], b.inputs["Base Color"])
    cyc.data.materials.append(mat)
    cyc.parent = rig
    link(cyc)

    cam_data = bpy.data.cameras.new("Cam")
    cam_data.type = "ORTHO"
    cam = bpy.data.objects.new("Cam", cam_data)
    cam.parent = rig
    link(cam)
    s.camera = cam

    def area(name, loc, target, energy, color, size):
        d = bpy.data.lights.new(name, "AREA")
        d.energy = energy
        d.color = hexcol(color)[:3]
        d.shape = "DISK"
        d.size = size
        o = bpy.data.objects.new(name, d)
        o.location = loc
        o.rotation_mode = "QUATERNION"
        o.rotation_quaternion = Vector((0, 0, -1)).rotation_difference((Vector(target) - Vector(loc)).normalized())
        o.parent = rig
        link(o)
        return o

    # rig-local frame: camera looks along +Y, the cyclorama is behind the subject (+Y)
    area("Key", (-2.4, -3.0, 3.4), (0, 0, 1.0), key, "#FFF4EA", 2.4)
    area("Fill", (3.2, -2.6, 1.4), (0, 0, 0.9), key * 0.22, "#DDE8FF", 3.0)
    area("RimL", (-2.6, 1.8, 2.6), (0, 0, 1.2), key * 0.9, rim_color, 1.2)
    area("RimR", (2.6, 1.6, 2.4), (0, 0, 1.3), key * 0.40, warm, 0.9)
    area("Pool", (0, 0.4, 4.2), (0, 0.2, 0), key * (0.18 if rim_color.upper().startswith("#FF2") else 0.35), "#FFFFFF", 1.6)
    if rim_color.upper().startswith("#FF2"):
        # brand set: crimson wash on the back wall so the frame reads black-and-red
        area("Wash", (0, 1.9, 0.25), (0, 3.4, 1.15), key * 0.22, rim_color, 0.9)
    return rig, cam


VIEW_AZIMUTH = {0: 52.0, 1: 14.0}   # degrees from the character's front, toward its right side


def set_view(rig, cam, view, center_z, center_x, ortho, dist=8.0):
    """Points the rig so the camera sits at the given azimuth around the subject.
    Rig-local: camera at -Y looking +Y."""
    az = math.radians(VIEW_AZIMUTH[view])
    # character faces -Y; azimuth rotates the camera toward the character's right (-X)
    rig.rotation_euler = (0, 0, -az)
    rig.location = (0, 0, 0)
    cam.location = (center_x, -dist, center_z)
    cam.rotation_euler = (math.radians(90), 0, 0)
    cam.data.ortho_scale = ortho
    cam.data.clip_end = 40
    bpy.context.view_layer.update()
