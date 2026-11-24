# tools/render/props.py — gym equipment for the exercise renders.
# Each builder creates static geometry once and returns update(ctx) that moves the
# hand-held parts for the current frame. ctx: dict with J (rig targets, Blender coords),
# poser (posed X Bot), frame (raw JSON frame), rig (raw JSON rig).
import math

import bpy
from mathutils import Matrix, Vector

import mombl as M

COLL = "Props"


def rb(x, y, z=0.0):
    """Rig coordinates -> Blender."""
    return Vector((z, -x, y))


class Mats:
    def __init__(self, brand=True):
        self.steel = M.material("Steel", "#D5DCE4", rough=0.22, metal=1.0)
        self.knurl = M.material("Knurl", "#9AA3AE", rough=0.45, metal=1.0)
        self.frame = M.material("Frame", "#1C2433", rough=0.55, metal=0.35)
        self.rubber = M.material("Rubber", "#15181F", rough=0.62)
        # brand plates: crimson bumpers, black change plates
        self.bumper = M.material("Bumper", "#7E0F1B" if brand else "#0B1F5C", rough=0.55, coat=0.1)
        self.bumper2 = M.material("Bumper2", "#7F1D1D", rough=0.55, coat=0.1)
        self.pad = M.material("Pad", "#101217", rough=0.68)
        self.accent = M.material("Accent", "#F59E0B", rough=0.35, metal=0.2)
        self.mat = M.material("Mat", "#0F766E", rough=0.7)
        self.rope = M.material("Rope", "#111827", rough=0.6)
        self.cable = M.material("Cable", "#CBD5E1", rough=0.3, metal=0.8)


def _obj_axis(o, center, axis):
    M.place_axis(o, center, axis)


def _hide_in_view(objs, views):
    for o in objs:
        o["hide_views"] = list(views)


def build(prop, rig, mats, frames_ctx):
    c = M.collection(COLL)
    fn = {
        "mat": _mat, "barbell": _barbell, "barbell_back": _barbell, "bench_barbell": _bench,
        "dumbbells": _dumbbells, "dumbbell_two_hand": _dumbbell_two, "pullup_bar": _pullup,
        "dip_bars": _dips, "cable_face": _cable, "cable_high": _cable, "leg_press": _leg_press,
        "leg_curl": _leg_curl, "jump_rope": _jump_rope,
    }.get(prop)
    if not fn:
        return lambda ctx: None
    return fn(prop, rig, mats, c, frames_ctx)


def grip_for(prop):
    return {"none": 0.15, "mat": 0.3, "dip_bars": 0.55, "leg_press": 0.9, "leg_curl": 0.9}.get(prop, 1.0)


# ----------------------------------------------------------------------------- pieces

def _barbell_parts(mats, c, name="Bar", plates=((0.225, 0.055, "bumper"), (0.17, 0.04, "rubber"))):
    parts = []
    shaft = M.cylinder(name + "_shaft", (-0.56, 0, 0), (0.56, 0, 0), 0.0145, mats.knurl, c)
    parts.append((shaft, Vector((0, 0, 0))))
    for sg in (-1, 1):
        sl = M.cylinder(name + "_sleeve", (0.56 * sg, 0, 0), (1.06 * sg, 0, 0), 0.025, mats.steel, c)
        parts.append((sl, Vector((0, 0, 0))))
        col = M.cylinder(name + "_collar", (0.545 * sg, 0, 0), (0.575 * sg, 0, 0), 0.034, mats.steel, c)
        parts.append((col, Vector((0, 0, 0))))
        x = 0.60
        for r, t, mk in plates:
            p = M.disc_mesh(name + "_plate", r, t, getattr(mats, mk), c)
            x += t / 2
            parts.append((p, Vector((x * sg, 0, 0))))
            x += t / 2 + 0.004
        clip = M.cylinder(name + "_clip", (x * sg, 0, 0), ((x + 0.03) * sg, 0, 0), 0.036, mats.accent, c)
        parts.append((clip, Vector((0, 0, 0))))
    # bake the per-part offsets into the object data so one transform moves the whole bar
    for o, off in parts:
        if off.length:
            mw = Matrix.Translation(off) @ Matrix.Rotation(math.radians(90), 4, "Y")
            o.data.transform(mw)
        else:
            o.data.transform(Matrix.Translation(o.location) @ o.rotation_quaternion.to_matrix().to_4x4())
        o.location = (0, 0, 0)
        o.rotation_quaternion = (1, 0, 0, 0)
    return [o for o, _ in parts]


def _move(objs, center, x_axis):
    x = Vector(x_axis).normalized()
    up = Vector((0, 0, 1))
    if abs(x.dot(up)) > 0.95:
        up = Vector((0, 1, 0))
    y = up.cross(x).normalized()
    z = x.cross(y)
    R = Matrix((x, y, z)).transposed().to_4x4()
    for o in objs:
        o.rotation_mode = "QUATERNION"
        o.rotation_quaternion = R.to_quaternion()
        o.location = center


def _grips(p):
    return p.grip("Left"), p.grip("Right")


def _palm_axis(p, side):
    """Across-the-palm direction (index knuckle -> pinky knuckle) of the posed hand."""
    return (p.world_head(side + "HandPinky1") - p.world_head(side + "HandIndex1")).normalized()


# ----------------------------------------------------------------------------- props

def _mat(prop, rig, mats, c, _):
    M.box("Mat", rb(0.15, 0.004, 0), (0.62, 2.5, 0.008), mats.mat, c, bevel=0.003)
    return lambda ctx: None


def _barbell(prop, rig, mats, c, _):
    bar = _barbell_parts(mats, c)

    def upd(ctx):
        J, p = ctx["J"], ctx["poser"]
        if prop == "barbell_back":
            neck, pel = J["neck"], J["pelvis"]
            up = (neck - pel).normalized()
            fwd = Vector((0, -1, 0))
            fwd = (fwd - up * fwd.dot(up)).normalized()
            bc = neck - fwd * 0.10 - up * 0.05
        else:
            gl, gr = _grips(p)
            bc = (gl + gr) / 2
            bc.x = 0.0
        _move(bar, bc, (1, 0, 0))
    return upd


def _bench(prop, rig, mats, c, frames):
    top = 0.45
    M.box("BenchPad", rb(-0.07, top - 0.0425, 0), (0.30, 1.10, 0.085), mats.pad, c, bevel=0.02)
    M.box("BenchFrame", rb(-0.07, top - 0.10, 0), (0.08, 0.95, 0.04), mats.frame, c, bevel=0.006)
    for x in (-0.46, 0.33):
        M.cylinder("BenchLeg", rb(x, 0.02, 0), rb(x, top - 0.09, 0), 0.03, mats.frame, c)
        M.box("BenchFoot", rb(x, 0.015, 0), (0.42, 0.06, 0.03), mats.frame, c, bevel=0.006)
    ups = []
    for z in (-0.55, 0.55):
        ups.append(M.box("RackUpright", rb(-0.29, 0.65, z), (0.06, 0.06, 1.30), mats.frame, c, bevel=0.006))
        ups.append(M.box("RackHook", rb(-0.24, 1.12, z), (0.04, 0.12, 0.035), mats.accent, c, bevel=0.004))
        M.box("RackBase", rb(-0.29, 0.015, z), (0.12, 0.55, 0.03), mats.frame, c, bevel=0.004)
    _hide_in_view([u for u in ups if u.location.x < 0], [0])
    return _barbell(prop, rig, mats, c, frames)


def _dumbbell(mats, c, name, hr=0.06, ht=0.075, hl=0.14):
    objs = [M.cylinder(name + "_h", (-hl / 2, 0, 0), (hl / 2, 0, 0), 0.016, mats.knurl, c)]
    for sg in (-1, 1):
        objs.append(M.cylinder(name + "_hd", ((hl / 2) * sg, 0, 0), ((hl / 2 + ht) * sg, 0, 0), hr, mats.rubber, c,
                               verts=6, smooth=False, bevel=0.006))
        objs.append(M.cylinder(name + "_cap", ((hl / 2 + ht) * sg, 0, 0), ((hl / 2 + ht + 0.004) * sg, 0, 0),
                               hr * 0.55, mats.steel, c))
    for o in objs:
        o.data.transform(Matrix.Translation(o.location) @ o.rotation_quaternion.to_matrix().to_4x4())
        o.location = (0, 0, 0)
        o.rotation_quaternion = (1, 0, 0, 0)
    return objs


def _dumbbells(prop, rig, mats, c, _):
    L, R = _dumbbell(mats, c, "DbL"), _dumbbell(mats, c, "DbR")

    def upd(ctx):
        p = ctx["poser"]
        for objs, side in ((L, "Left"), (R, "Right")):
            _move(objs, p.grip(side), _palm_axis(p, side))
    return upd


def _dumbbell_two(prop, rig, mats, c, _):
    d = _dumbbell(mats, c, "Db2", hr=0.085, ht=0.09, hl=0.16)

    def upd(ctx):
        p = ctx["poser"]
        gl, gr = _grips(p)
        _move(d, (gl + gr) / 2, gl - gr)
    return upd


def _pullup(prop, rig, mats, c, frames):
    gy = sum((f["J"]["hand_l"].z + f["J"]["hand_r"].z) / 2 for f in frames) / len(frames)
    gx = sum((f["J"]["hand_l"].y + f["J"]["hand_r"].y) / 2 for f in frames) / len(frames)
    y = gy + 0.01
    M.cylinder("PullBar", (-0.82, gx, y), (0.82, gx, y), 0.017, mats.knurl, c)
    for x in (-0.82, 0.82):
        M.box("PullUpright", (x, gx, (y + 0.32) / 2), (0.07, 0.07, y + 0.32), mats.frame, c, bevel=0.006)
        M.box("PullBase", (x, gx, 0.015), (0.10, 0.9, 0.03), mats.frame, c, bevel=0.004)
    M.box("PullTop", (0, gx, y + 0.30), (1.70, 0.07, 0.06), mats.frame, c, bevel=0.006)
    return lambda ctx: None


def _dips(prop, rig, mats, c, frames):
    h = sum((f["J"]["hand_l"].z + f["J"]["hand_r"].z) / 2 for f in frames) / len(frames) - 0.02
    for z in (0.25, -0.25):
        M.cylinder("DipBar", rb(-0.50, h, z), rb(0.48, h, z), 0.02, mats.steel, c)
        for x in (-0.42, 0.40):
            M.box("DipPost", rb(x, h / 2, z), (0.06, 0.06, h), mats.frame, c, bevel=0.006)
        M.box("DipBase", rb(0, 0.015, z), (0.06, 1.0, 0.03), mats.frame, c, bevel=0.004)
    return lambda ctx: None


def _cable(prop, rig, mats, c, _):
    high = prop == "cable_high"
    tx = 0.80 if high else 1.12
    tower = [M.box("Tower", rb(tx + 0.06, 1.06, 0), (0.36, 0.14, 2.12), mats.frame, c, bevel=0.01)]
    for i in range(12):
        tower.append(M.box("Stack", rb(tx - 0.005, 0.42 + i * 0.05, 0), (0.24, 0.10, 0.045),
                           mats.rubber if i % 2 else mats.frame, c, bevel=0.004))
    tower.append(M.box("TowerBase", rb(tx + 0.06, 0.015, 0), (0.6, 0.5, 0.03), mats.frame, c, bevel=0.004))
    pul = rb(0.70, 2.02, 0) if high else rb(1.04, 1.52, 0)
    tower.append(M.cylinder("Pulley", pul + Vector((-0.02, 0, 0)), pul + Vector((0.02, 0, 0)), 0.045, mats.steel, c))
    _hide_in_view(tower, [1])
    cable = M.cylinder("Cable", (0, 0, 0), (0, 0, 1), 0.0035, mats.cable, c, verts=8)
    ropes = [M.cylinder("Rope", (0, 0, 0), (0, 0, 1), 0.012, mats.rope, c, verts=12) for _ in range(2)]
    for o in [cable] + ropes:
        o.data.transform(Matrix.Translation((0, 0, -0.5)))  # unit length, origin at its centre

    def seg(o, a, b):
        d = b - a
        o.location = (a + b) / 2
        o.rotation_mode = "QUATERNION"
        o.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(d.normalized())
        o.scale = (1, 1, max(d.length, 1e-3))

    def upd(ctx):
        p = ctx["poser"]
        gl, gr = _grips(p)
        hm = (gl + gr) / 2
        knot = hm + (pul - hm) * 0.10
        seg(cable, pul, knot)
        seg(ropes[0], gl, knot)
        seg(ropes[1], gr, knot)
    return upd


def _box_oriented(name, center, x_axis, y_axis, size, mat, c, bevel=0.01):
    o = M.box(name, (0, 0, 0), size, mat, c, bevel=bevel)
    x = Vector(x_axis).normalized()
    y = Vector(y_axis).normalized()
    z = x.cross(y).normalized()
    y = z.cross(x)
    o.rotation_mode = "QUATERNION"
    o.rotation_quaternion = Matrix((x, y, z)).transposed().to_quaternion()
    o.location = center
    return o


def _leg_press(prop, rig, mats, c, frames):
    """45-degree sled: everything is derived from the solved pose so the seat, the travel line
    and the foot platform line up with the body exactly (rig coordinates, then rb())."""
    import mathutils
    V2 = mathutils.Vector
    f0 = frames[0]["raw"]["joints"]
    pel = V2(f0[0][:2])
    neck = V2(f0[1][:2])
    u = (neck - pel).normalized()                       # trunk direction (reclined)
    n_back = V2((-u.y, u.x)) if (-u.y) < 0 else V2((u.y, -u.x))   # behind the back (down/back)
    a0 = (V2(f0[11][:2]) + V2(f0[16][:2])) / 2
    fm = frames[len(frames) // 2]["raw"]["joints"]
    am = (V2(fm[11][:2]) + V2(fm[16][:2])) / 2
    d = (a0 - am).normalized()                          # sled travel (push) direction
    n_dn = V2((d.y, -d.x)) if d.y > 0 else V2((-d.y, d.x))   # below the travel line
    lat = Vector((1, 0, 0))

    def B(v, z=0.0):
        return rb(v.x, v.y, z)

    def dirB(v):
        return rb(v.x, v.y, 0) - rb(0, 0, 0)

    # seat back along the trunk, seat under the hips
    _box_oriented("LPBack", B(pel + u * 0.32 + n_back * 0.15), lat, dirB(u), (0.50, 0.78, 0.08), mats.pad, c,
                  bevel=0.025)
    s_dir = V2((0.94, 0.34))
    s_n = V2((-0.34, 0.94))
    seat = pel - s_n * 0.16 + s_dir * 0.08
    _box_oriented("LPSeat", B(seat), lat, dirB(s_dir), (0.50, 0.44, 0.08), mats.pad, c, bevel=0.025)
    _box_oriented("LPSeatFrame", B(seat - s_n * 0.07 + n_back * 0.1), lat, dirB(u), (0.12, 0.62, 0.05),
                  mats.frame, c, bevel=0.006)
    M.box("LPSeatPost", B(V2((seat.x - 0.05, (seat.y - 0.08) / 2))), (0.08, 0.08, max(0.05, seat.y - 0.08)),
          mats.frame, c, bevel=0.006)
    # rails along the travel line, below the sled
    r0 = am - d * 0.55 + n_dn * 0.22
    r1 = a0 + d * 0.55 + n_dn * 0.22
    for z in (-0.30, 0.30):
        M.cylinder("LPRail", B(r0, z), B(r1, z), 0.028, mats.steel, c)
        M.cylinder("LPPost", B(V2((r1.x, 0.02)), z), B(r1, z), 0.035, mats.frame, c)
        M.cylinder("LPPost", B(V2((r0.x, 0.02)), z), B(r0, z), 0.035, mats.frame, c)
    M.box("LPBase", B(V2(((r0.x + pel.x) / 2 + 0.2, 0.02))), (0.7, abs(r1.x - pel.x) + 0.9, 0.04), mats.frame, c,
          bevel=0.006)
    plate = _box_oriented("LPPlate", (0, 0, 0), lat, dirB(V2((-d.y, d.x))), (0.66, 0.56, 0.05), mats.frame, c,
                          bevel=0.01)
    grip = _box_oriented("LPGrip", (0, 0, 0), lat, dirB(V2((-d.y, d.x))), (0.60, 0.50, 0.012), mats.rubber, c,
                         bevel=0.004)
    sled = _box_oriented("LPSled", (0, 0, 0), lat, dirB(d), (0.70, 0.50, 0.10), mats.frame, c, bevel=0.01)
    discs = []
    for z in (-0.44, 0.44):
        dd = M.disc_mesh("LPDisc", 0.20, 0.05, mats.bumper, c)
        if z < 0:
            _hide_in_view([dd], [0])
        dd.rotation_mode = "QUATERNION"
        dd.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(lat)
        discs.append((dd, z))

    def upd(ctx):
        j = ctx["frame"]["joints"]
        sole = (V2(j[12][:2]) + V2(j[13][:2]) + V2(j[17][:2]) + V2(j[18][:2])) / 4
        pc = sole + d * 0.03
        plate.location = B(pc)
        grip.location = B(sole + d * 0.002)
        sled.location = B(pc + d * 0.10 + n_dn * 0.18)
        for dd, z in discs:
            dd.location = B(pc + d * 0.14 + n_dn * 0.20, z)
    return upd


def _leg_curl(prop, rig, mats, c, frames):
    top = 0.49
    M.box("LCPad", rb(-0.19, top - 0.04, 0), (0.34, 1.62, 0.08), mats.pad, c, bevel=0.02)
    for x in (-0.85, 0.45):
        M.cylinder("LCLeg", rb(x, 0.02, 0), rb(x, top - 0.08, 0), 0.03, mats.frame, c)
        M.box("LCFoot", rb(x, 0.015, 0), (0.46, 0.06, 0.03), mats.frame, c, bevel=0.005)
    roller = M.cylinder("LCRoller", (-0.20, 0, 0), (0.20, 0, 0), 0.05, mats.pad, c, bevel=0.01)
    arm = M.cylinder("LCArm", (0, 0, 0), (0, 0, 1), 0.016, mats.steel, c, verts=12)
    roller.data.transform(Matrix.Translation(roller.location) @ roller.rotation_quaternion.to_matrix().to_4x4())
    roller.location = (0, 0, 0)
    roller.rotation_quaternion = (1, 0, 0, 0)
    arm.data.transform(Matrix.Translation((0, 0, -0.5)))
    arm.location = (0.22, 0, 0)

    def upd(ctx):
        J = ctx["J"]
        am = (J["ankle_l"] + J["ankle_r"]) / 2
        km = (J["knee_l"] + J["knee_r"]) / 2
        r = am + Vector((0, -0.02, 0.075))
        r.x = 0
        roller.location = r
        pivot = Vector((0.22, km.y, km.z))
        tgt = Vector((0.22, r.y, r.z))
        d = tgt - pivot
        arm.location = (pivot + tgt) / 2
        arm.rotation_mode = "QUATERNION"
        arm.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(d.normalized())
        arm.scale = (1, 1, d.length)
    return upd


def _jump_rope(prop, rig, mats, c, _):
    cu = bpy.data.curves.new("Rope", "CURVE")
    cu.dimensions = "3D"
    cu.bevel_depth = 0.0055
    cu.bevel_resolution = 3
    sp = cu.splines.new("NURBS")
    sp.points.add(6)
    sp.use_endpoint_u = True
    sp.order_u = 4
    rope = bpy.data.objects.new("Rope", cu)
    cu.materials.append(mats.rope)
    M.link(rope, c)
    handles = []
    for _ in range(2):
        h = M.cylinder("RopeHandle", (0, 0, -0.07), (0, 0, 0.07), 0.016, mats.accent, c, verts=16)
        handles.append(h)

    def upd(ctx):
        p, fr = ctx["poser"], ctx["frame"]
        gl, gr = _grips(p)
        hm = (gl + gr) / 2
        psi = math.radians(90.0 - fr["prop"])
        # swing in the sagittal plane: forward is -Y in Blender
        Rr = max(0.55, hm.z - 0.02)
        apex = Vector((0.0, hm.y - math.cos(psi) * 0.55, hm.z + math.sin(psi) * Rr))
        sweep = Vector((0, math.sin(psi) * 0.18, math.cos(psi) * 0.18))   # trailing bow
        w = 0.42
        pts = [gl, gl + (apex - gl) * 0.35 + Vector((w * 0.25, 0, 0)) + sweep * 0.5,
               apex * 0.55 + gl * 0.45 + Vector((w * 0.55, 0, 0)) + sweep,
               apex + sweep * 0.6,
               apex * 0.55 + gr * 0.45 + Vector((-w * 0.55, 0, 0)) + sweep,
               gr + (apex - gr) * 0.35 + Vector((-w * 0.25, 0, 0)) + sweep * 0.5, gr]
        for i, q in enumerate(pts):
            sp.points[i].co = (q.x, q.y, q.z, 1.0)
        for h, g, side in ((handles[0], gl, "Left"), (handles[1], gr, "Right")):
            ax = (p.world_head(side + "HandIndex1") - p.world_head(side + "Hand")).cross(_palm_axis(p, side))
            M.place_axis(h, g, ax if ax.length > 1e-4 else Vector((0, 0, 1)))
    return upd
