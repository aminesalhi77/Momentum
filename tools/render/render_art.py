# tools/render/render_art.py — league emblems, league trophies and achievement medals.
#
#   python3 render_art.py --out ../../assets/art [--only emblems|trophies|medals] [--keys gold_3,master]
#
# Writes transparent PNGs:
#   emblems/<leagueKey>.png   (with the tier numeral)   emblems/plain_<familyKey>.png
#   trophies/<leagueKey>.png                            medals/medal_<tier>.png
import argparse
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import bpy  # noqa: E402  (must precede bmesh)
import bmesh  # noqa: E402
from mathutils import Matrix, Vector  # noqa: E402

import mombl as M  # noqa: E402

FONT_SERIF = "/usr/share/fonts/truetype/google-fonts/ofl/cardo/Cardo-Bold.ttf"
FONT_ATHLETIC = "/usr/share/fonts/truetype/google-fonts/ofl/anton/Anton-Regular.ttf"

# key, title, tier — mirrors src/core/achievements.cpp (English titles are engraved on the medal face)
ACHIEVEMENTS = [
    ("first_workout", "First Rep", 0), ("sessions_10", "Regular", 0), ("sessions_50", "Dedicated", 1),
    ("sessions_100", "Iron Habit", 2), ("streak_7", "On Fire", 0), ("streak_30", "Unbroken", 2),
    ("streak_100", "Eternal Flame", 3), ("pushups_100", "Century", 1), ("volume_1t", "One Tonne", 0),
    ("volume_10t", "Ten Tonnes", 1), ("volume_100t", "Hundred Tonnes", 3), ("early_bird", "Early Bird", 0),
    ("night_owl", "Night Owl", 0), ("perfect_form", "Textbook", 1), ("home_hero", "Home Hero", 1),
    ("gym_rat", "Gym Rat", 1), ("all_rounder", "All-Rounder", 1), ("comeback", "Comeback", 0),
    ("quest_master", "Quest Master", 2), ("measured", "Measured", 0), ("heavy_lifter", "Heavy Lifter", 2),
    ("marathon", "Marathon", 1),
]

# key, tiers, baseA, baseB, glowA, glowB, accent  (mirrors src/core/leagues.cpp)
FAMILIES = [
    ("wood", 7, 0x7a4e2d, 0xa8723f, 0x8b5a2b, 0xc98b4e, 0xe9c48f),
    ("bronze", 7, 0x9c5b2e, 0xcd7f32, 0xb8692f, 0xf0a060, 0xffd2a1),
    ("silver", 7, 0x8d99a6, 0xcfd8e3, 0x9fb3c8, 0xe6f0ff, 0xffffff),
    ("gold", 7, 0xc8961e, 0xffd24a, 0xf2b01e, 0xffe58a, 0xfff6cf),
    ("platinum", 5, 0x3fa58c, 0x7fe3c8, 0x34d399, 0xb6ffe9, 0xeafff8),
    ("diamond", 5, 0x3b82f6, 0x8fd3ff, 0x60a5fa, 0xc7ecff, 0xf0fbff),
    ("master", 1, 0x7c3aed, 0x7c3aed, 0xa78bfa, 0xa78bfa, 0xede9fe),
    ("grandmaster", 1, 0xb91c1c, 0xb91c1c, 0xf87171, 0xf87171, 0xfee2e2),
    ("elite", 1, 0x0f766e, 0x0f766e, 0x2dd4bf, 0x2dd4bf, 0xccfbf1),
    ("legend", 1, 0xc2410c, 0xc2410c, 0xfb923c, 0xfb923c, 0xffedd5),
    ("mythic", 1, 0xbe185d, 0xbe185d, 0xf472b6, 0xf472b6, 0xfce7f3),
    ("obsidian", 5, 0x1f1b2e, 0x2a2140, 0x6d28d9, 0xa855f7, 0xd8b4fe),
    ("black_crystal", 7, 0x111018, 0x1a1028, 0x7e22ce, 0xe879f9, 0xf5d0fe),
]

# Per-family look: rim metal, enamel field, emblem centre, extras.
STYLE = {
    "wood":          dict(rim="wood_dark", field="wood", icon="star", icon_mat="wood_light", ribbon="leather", num="brass"),
    "bronze":        dict(rim="bronze", field=("#4A1F0C", 0.25), icon="star", icon_mat="bronze_bright", ribbon=("#5A2A12", 0.3), num="bronze_bright", studs="bronze_bright"),
    "silver":        dict(rim="silver", field=("#14294A", 0.2), icon="star", icon_mat="silver", ribbon=("#1E3A5F", 0.25), num="silver", wings="silver", studs="silver"),
    "gold":          dict(rim="gold", field=("#16307A", 0.18), icon="star", icon_mat="gold", ribbon=("#8B1414", 0.25), num="gold", wings="gold", crown="gold", studs="gold"),
    "platinum":      dict(rim="platinum", field=("#0B4A3E", 0.18), icon="gem", gem="#2FD9A0", ribbon=("#0E5A4B", 0.25), num="platinum", wings="platinum", crown="platinum", studs="platinum"),
    "diamond":       dict(rim="chrome", field=("#0A2357", 0.15), icon="gem", gem="#7CC8FF", gem_big=True, ribbon=("#0B3A8A", 0.2), num="chrome", wings="chrome", crown="chrome", studs="chrome"),
    "master":        dict(rim="amethyst_metal", field=("#2A0B5E", 0.15), icon="gem", gem="#A77BFF", gem_big=True, ribbon=("#3B0F7A", 0.2), num="amethyst_metal", wings="amethyst_metal", crown="gold", laurel="gold"),
    "grandmaster":   dict(rim="gold", field=("#5E0A0A", 0.15), icon="gem", gem="#FF3B3B", gem_big=True, ribbon=("#7F1D1D", 0.2), num="gold", wings="gold", crown="gold", laurel="gold", big_wings=True),
    "elite":         dict(rim="chrome", field=("#053B36", 0.15), icon="gem", gem="#2EF2D0", gem_big=True, ribbon=("#0F766E", 0.2), num="chrome", wings="chrome", crown="chrome", laurel="chrome", big_wings=True),
    "legend":        dict(rim="gold", field=("#4A1503", 0.15), icon="gem", gem="#FF8A1F", gem_big=True, gem_glow=1.5, ribbon=("#9A3412", 0.2), num="gold", wings="gold", crown="gold", laurel="gold", big_wings=True, flames=True),
    "mythic":        dict(rim="rose_gold", field=("#4A0626", 0.12), icon="gem", gem="#FF5FB8", gem_big=True, gem_glow=1.5, ribbon=("#9D174D", 0.2), num="rose_gold", wings="rose_gold", crown="rose_gold", laurel="rose_gold", big_wings=True, shards="#FF7AC8"),
    "obsidian":      dict(rim="black_chrome", field="obsidian", icon="gem", gem="#B16CFF", gem_big=True, gem_glow=2.5, ribbon=("#1A1326", 0.12), num="lilac_metal", wings="black_chrome", crown="black_chrome", shards="#9D5CFF", studs="lilac_metal"),
    "black_crystal": dict(rim="black_chrome", field="black_crystal", icon="gem", gem="#F07CFF", gem_big=True, gem_glow=3.0, ribbon=("#120A1E", 0.12), num="lilac_metal", wings="black_chrome", crown="black_chrome", laurel="black_chrome", big_wings=True, shards="#E879F9", studs="magenta_gem"),
}

ROMAN = ["", "I", "II", "III", "IV", "V", "VI", "VII"]


def h2(x):
    return "#%06X" % x


def mixhex(a, b, t):
    ca = [(a >> s) & 255 for s in (16, 8, 0)]
    cb = [(b >> s) & 255 for s in (16, 8, 0)]
    return "#%02X%02X%02X" % tuple(int(round(x + (y - x) * t)) for x, y in zip(ca, cb))


# ----------------------------------------------------------------------------- materials

_mats = {}


def metal(name, color, rough=0.2, aniso=0.0):
    m = M.material(name, color, rough=rough, metal=1.0)
    return m


def enamel(name, color, rough=0.2):
    m = M.material(name, color, rough=max(rough, 0.38), coat=0.12)
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Coat Roughness"].default_value = 0.3
    b.inputs["Specular IOR Level"].default_value = 0.25
    return m


def glow_glass(name, color, glow=0.6, ior=1.9):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]
    c = M.hexcol(color)
    b.inputs["Base Color"].default_value = (c[0] ** 1.6, c[1] ** 1.6, c[2] ** 1.6, 1)   # deeper, saturated body
    b.inputs["Roughness"].default_value = 0.02
    b.inputs["Specular IOR Level"].default_value = 0.35
    b.inputs["Transmission Weight"].default_value = 0.7
    b.inputs["IOR"].default_value = ior
    b.inputs["Emission Color"].default_value = M.hexcol(color)
    b.inputs["Emission Strength"].default_value = glow
    b.inputs["Coat Weight"].default_value = 0.5
    return m


def wood_mat(name, light=False):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    b.inputs["Roughness"].default_value = 0.45
    b.inputs["Coat Weight"].default_value = 0.35
    tc = nt.nodes.new("ShaderNodeTexCoord")
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (1.0, 0.25, 1.0)
    wave = nt.nodes.new("ShaderNodeTexWave")
    wave.wave_type = "BANDS"
    wave.bands_direction = "X"
    wave.inputs["Scale"].default_value = 3.0
    wave.inputs["Distortion"].default_value = 2.5
    wave.inputs["Detail"].default_value = 4.0
    wave.inputs["Detail Scale"].default_value = 1.5
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    a, c = ("#C68A4E", "#8A5428") if light else ("#6B3E1E", "#3E2210")
    ramp.color_ramp.elements[0].color = M.hexcol(c)
    ramp.color_ramp.elements[1].color = M.hexcol(a)
    nt.links.new(tc.outputs["Object"], mp.inputs["Vector"])
    nt.links.new(mp.outputs["Vector"], wave.inputs["Vector"])
    nt.links.new(wave.outputs["Fac"], ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], b.inputs["Base Color"])
    return m


def veined(name, base, vein, strength):
    """Volcanic glass: glossy black with glowing voronoi cracks."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    b = nt.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = M.hexcol(base)
    b.inputs["Roughness"].default_value = 0.08
    b.inputs["Coat Weight"].default_value = 1.0
    tc = nt.nodes.new("ShaderNodeTexCoord")
    vor = nt.nodes.new("ShaderNodeTexVoronoi")
    vor.feature = "DISTANCE_TO_EDGE"
    vor.inputs["Scale"].default_value = 3.0
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position = 0.0
    ramp.color_ramp.elements[0].color = (1, 1, 1, 1)
    ramp.color_ramp.elements[1].position = 0.025
    ramp.color_ramp.elements[1].color = (0, 0, 0, 1)
    mul = nt.nodes.new("ShaderNodeMath")
    mul.operation = "MULTIPLY"
    mul.inputs[1].default_value = strength
    nt.links.new(tc.outputs["Object"], vor.inputs["Vector"])
    nt.links.new(vor.outputs["Distance"], ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], mul.inputs[0])
    b.inputs["Emission Color"].default_value = M.hexcol(vein)
    nt.links.new(mul.outputs[0], b.inputs["Emission Strength"])
    return m


def mat(spec):
    if isinstance(spec, tuple):
        key = "enamel_%s_%.2f" % spec
        if key not in _mats:
            _mats[key] = enamel(key, spec[0], spec[1])
        return _mats[key]
    if spec in _mats:
        return _mats[spec]
    lib = {
        "wood": lambda: wood_mat("wood", light=False),
        "wood_dark": lambda: wood_mat("wood_dark", light=False),
        "wood_light": lambda: wood_mat("wood_light", light=True),
        "leather": lambda: M.material("leather", "#3A2114", rough=0.55, coat=0.2),
        "brass": lambda: metal("brass", "#D9A441", 0.25),
        "bronze": lambda: metal("bronze", "#B8692F", 0.28),
        "bronze_bright": lambda: metal("bronze_bright", "#E09050", 0.18),
        "silver": lambda: metal("silver", "#D7DEE7", 0.16),
        "gold": lambda: metal("gold", "#F5B82A", 0.14),
        "platinum": lambda: metal("platinum", "#CFEDE4", 0.14),
        "chrome": lambda: metal("chrome", "#E8F1FF", 0.1),
        "bronze_ink": lambda: metal("bronze_ink", "#6B3414", 0.3),
        "silver_ink": lambda: metal("silver_ink", "#4A5361", 0.25),
        "gold_ink": lambda: metal("gold_ink", "#7A4E05", 0.25),
        "crystal_ink": lambda: metal("crystal_ink", "#0E5148", 0.25),
        "crystal_metal": lambda: metal("crystal_metal", "#9FF5E5", 0.12),
        "amethyst_metal": lambda: metal("amethyst_metal", "#B9A3FF", 0.14),
        "rose_gold": lambda: metal("rose_gold", "#F4A6B8", 0.14),
        "black_chrome": lambda: metal("black_chrome", "#34304A", 0.1),
        "lilac_metal": lambda: metal("lilac_metal", "#D8B4FE", 0.12),
        "obsidian": lambda: veined("obsidian", "#0B0912", "#8B3FF0", 3.0),
        "black_crystal": lambda: veined("black_crystal", "#07050C", "#D946EF", 4.0),
        "magenta_gem": lambda: glow_glass("magenta_gem", "#F07CFF", 2.0),
        "dark": lambda: M.material("dark", "#0E1118", rough=0.4),
    }
    _mats[spec] = lib[spec]()
    return _mats[spec]


# ----------------------------------------------------------------------------- 2D outlines

def shield(scale=1.0):
    pts = []
    W, top, mid, bot = 0.80, 0.98, 0.22, -1.08
    n = 40
    for i in range(n + 1):                       # right side, top -> point
        y = top - (top - bot) * i / n
        if y > mid:
            w = W
        else:
            u = (mid - y) / (mid - bot)
            w = W * (1 - u ** 1.9) ** 0.72
        pts.append((w, y))
    for i in range(n - 1, -1, -1):               # left side, point -> top
        x, y = pts[i]
        pts.append((-x, y))
    for i in range(1, 24):                       # arched top edge, left -> right
        x = -W + 2 * W * i / 24
        pts.append((x, top + 0.07 * math.cos(math.pi * x / (2 * W)) - 0.02))
    return [(x * scale, y * scale) for x, y in pts]


def star(n=5, outer=0.36, inner=0.15, rot=90):
    out = []
    for i in range(n * 2):
        r = outer if i % 2 == 0 else inner
        a = math.radians(rot + 180.0 * i / n)
        out.append((r * math.cos(a), r * math.sin(a)))
    return out


def feather(length, width):
    pts = []
    for i in range(17):
        t = i / 16
        pts.append((t * length, width * math.sin(math.pi * t) ** 0.8 * (1 - 0.25 * t)))
    for i in range(15, 0, -1):
        t = i / 16
        pts.append((t * length, -width * 0.55 * math.sin(math.pi * t) ** 0.9))
    return pts


def crown_outline(w=0.62, h=0.36, spikes=5):
    pts = [(-w / 2, 0), (w / 2, 0)]
    for i in range(spikes * 2 + 1):
        x = w / 2 - w * i / (spikes * 2)
        y = h if i % 2 == 0 else h * 0.45
        pts.append((x, y))
    return pts, [(w / 2 - w * i / (spikes * 2), h) for i in range(0, spikes * 2 + 1, 2)]


def ribbon(w=1.30, h=0.36):
    hw = w / 2
    return [(-hw, -h / 2), (hw, -h / 2), (hw + 0.06, 0), (hw, h / 2), (-hw, h / 2), (-hw - 0.06, 0)]


def ribbon_tail(side, w=1.25, h=0.26):
    s = 1 if side > 0 else -1
    x0 = s * (w / 2 - 0.12)
    return [(x0, -h / 2), (x0 + s * 0.42, -h / 2 - 0.10), (x0 + s * 0.32, -0.03), (x0 + s * 0.44, h / 2 - 0.10),
            (x0, h / 2)]


def leaf(len_=0.16, w=0.06):
    pts = []
    for i in range(13):
        t = i / 12
        pts.append((t * len_, w * math.sin(math.pi * t)))
    for i in range(11, 0, -1):
        t = i / 12
        pts.append((t * len_, -w * math.sin(math.pi * t)))
    return pts


# ----------------------------------------------------------------------------- geometry

COLL = "Art"


def outline_obj(name, pts, depth, bevel, material, z=0.0, loc=(0, 0), rot=0.0, coll=None):
    cu = bpy.data.curves.new(name, "CURVE")
    cu.dimensions = "2D"
    cu.fill_mode = "BOTH"
    cu.extrude = depth
    cu.bevel_depth = bevel
    cu.bevel_resolution = 4
    sp = cu.splines.new("POLY")
    sp.points.add(len(pts) - 1)
    for i, (x, y) in enumerate(pts):
        sp.points[i].co = (x, y, 0, 1)
    sp.use_cyclic_u = True
    sp.use_smooth = True
    o = bpy.data.objects.new(name, cu)
    o.data.materials.append(material)
    o.rotation_euler = (math.radians(90), 0, 0)
    o.matrix_world = (Matrix.Translation((loc[0], -z, loc[1])) @ Matrix.Rotation(math.radians(90), 4, "X")
                      @ Matrix.Rotation(rot, 4, "Z"))
    return M.link(o, coll or M.collection(COLL))


def text_obj(body, size, depth, material, z, loc, font=FONT_SERIF, spacing=1.0):
    cu = bpy.data.curves.new("txt", "FONT")
    cu.body = body
    cu.font = bpy.data.fonts.load(font, check_existing=True)
    cu.size = size
    cu.extrude = depth
    cu.bevel_depth = depth * 0.35
    cu.bevel_resolution = 3
    cu.align_x = "CENTER"
    cu.align_y = "CENTER"
    cu.space_character = spacing
    o = bpy.data.objects.new("txt", cu)
    o.data.materials.append(material)
    o.matrix_world = Matrix.Translation((loc[0], -z, loc[1])) @ Matrix.Rotation(math.radians(90), 4, "X")
    return M.link(o, M.collection(COLL))


def gem(radius, color, z, loc=(0, 0), glow=0.6, segs=10):
    bm = bmesh.new()
    girdle = [bm.verts.new((radius * math.cos(2 * math.pi * i / segs), radius * math.sin(2 * math.pi * i / segs), 0))
              for i in range(segs)]
    table = [bm.verts.new((radius * 0.55 * math.cos(2 * math.pi * (i + 0.5) / segs),
                           radius * 0.55 * math.sin(2 * math.pi * (i + 0.5) / segs), radius * 0.38))
             for i in range(segs)]
    culet = bm.verts.new((0, 0, -radius * 0.75))
    for i in range(segs):
        j = (i + 1) % segs
        bm.faces.new((girdle[i], girdle[j], table[i]))
        bm.faces.new((table[i], girdle[j], table[j]))
        bm.faces.new((girdle[j], girdle[i], culet))
    bm.faces.new(table)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new("gem")
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new("gem", me)
    o.data.materials.append(glow_glass("gem_" + color, color, glow))
    # local +Z (table) toward the camera (-Y)
    o.matrix_world = Matrix.Translation((loc[0], -z, loc[1])) @ Matrix.Rotation(math.radians(90), 4, "X")
    return M.link(o, M.collection(COLL))


def sphere(r, material, loc3):
    bpy.ops.mesh.primitive_uv_sphere_add(radius=r, location=loc3, segments=24, ring_count=12)
    o = bpy.context.active_object
    for p in o.data.polygons:
        p.use_smooth = True
    o.data.materials.append(material)
    for c in o.users_collection:
        c.objects.unlink(o)
    return M.link(o, M.collection(COLL))


def shard(base, tip, w, material):
    d = Vector(tip) - Vector(base)
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=5, radius1=w, radius2=0.0, depth=d.length)
    me = bpy.data.meshes.new("shard")
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new("shard", me)
    o.data.materials.append(material)
    o.location = (Vector(base) + Vector(tip)) / 2
    o.rotation_mode = "QUATERNION"
    o.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(d.normalized())
    return M.link(o, M.collection(COLL))


# ----------------------------------------------------------------------------- scene

def art_scene(res, samples):
    M.reset()
    s = M.setup_render(res=res, samples=samples, transparent=True)
    s.cycles.max_bounces = 10
    s.cycles.glossy_bounces = 6
    s.cycles.transmission_bounces = 8
    world = bpy.data.worlds.new("W")
    s.world = world
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = M.hexcol("#1B2335")
    world.node_tree.nodes["Background"].inputs[1].default_value = 0.6
    # soft boxes: bright strips the metals reflect (hidden from the camera)
    for name, loc, size, e in (("SB_L", (-2.6, -2.0, 1.2), (0.8, 3.2), 9.0), ("SB_R", (2.8, -1.6, 0.4), (0.6, 2.6), 6.0),
                               ("SB_T", (0, -1.4, 3.0), (3.0, 0.8), 7.0), ("SB_B", (0, -2.2, -2.4), (2.6, 0.5), 2.0)):
        bpy.ops.mesh.primitive_plane_add(size=1, location=loc)
        o = bpy.context.active_object
        o.name = name
        o.scale = (size[0], size[1], 1)
        o.rotation_mode = "QUATERNION"
        o.rotation_quaternion = Vector((0, 0, 1)).rotation_difference((Vector((0, 0, 0.3)) - Vector(loc)).normalized())
        m = bpy.data.materials.new(name)
        m.use_nodes = True
        nt = m.node_tree
        nt.nodes.remove(nt.nodes["Principled BSDF"])
        em = nt.nodes.new("ShaderNodeEmission")
        em.inputs["Strength"].default_value = e
        em.inputs["Color"].default_value = M.hexcol("#FFF6EC")
        nt.links.new(em.outputs[0], nt.nodes["Material Output"].inputs[0])
        o.data.materials.append(m)
        o.visible_camera = False
    # big gradient panel behind the camera: what flat, camera-facing metal mirrors
    bpy.ops.mesh.primitive_plane_add(size=1, location=(0, -14, 0.6))
    bp = bpy.context.active_object
    bp.scale = (16, 12, 1)
    bp.rotation_euler = (math.radians(-90), 0, 0)
    bm_ = bpy.data.materials.new("panel")
    bm_.use_nodes = True
    nt = bm_.node_tree
    nt.nodes.remove(nt.nodes["Principled BSDF"])
    em = nt.nodes.new("ShaderNodeEmission")
    tc = nt.nodes.new("ShaderNodeTexCoord")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position = 0.30
    ramp.color_ramp.elements[0].color = (0.05, 0.06, 0.09, 1)
    ramp.color_ramp.elements[1].position = 0.78
    ramp.color_ramp.elements[1].color = (2.6, 2.5, 2.35, 1)
    nt.links.new(tc.outputs["UV"], sep.inputs[0])
    nt.links.new(sep.outputs["Y"], ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], em.inputs["Color"])
    nt.links.new(em.outputs[0], nt.nodes["Material Output"].inputs[0])
    bp.data.materials.append(bm_)
    bp.visible_camera = False
    try:
        s.view_settings.look = "AgX - Punchy"
    except TypeError:
        pass
    for name, loc, e, col, size in (("Key", (-2.0, -3.0, 2.6), 500, "#FFF4E6", 2.0),
                                    ("Fill", (2.6, -2.6, -0.6), 160, "#DCE8FF", 2.5),
                                    ("Rim", (1.5, 2.0, 2.4), 420, "#BFD8FF", 1.5)):
        d = bpy.data.lights.new(name, "AREA")
        d.energy = e
        d.size = size
        d.color = M.hexcol(col)[:3]
        o = bpy.data.objects.new(name, d)
        o.location = loc
        o.rotation_mode = "QUATERNION"
        o.rotation_quaternion = Vector((0, 0, -1)).rotation_difference((Vector((0, 0, 0)) - Vector(loc)).normalized())
        M.link(o)
    cd = bpy.data.cameras.new("C")
    cam = bpy.data.objects.new("C", cd)
    M.link(cam)
    s.camera = cam
    return s, cam


def world_gradient(bright):
    """Top-lit studio environment for curved metal (bright above, dark below)."""
    w = bpy.context.scene.world
    nt = w.node_tree
    bg = nt.nodes["Background"]
    tc = nt.nodes.new("ShaderNodeTexCoord")
    sep = nt.nodes.new("ShaderNodeSeparateXYZ")
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position = 0.42
    ramp.color_ramp.elements[0].color = (0.02, 0.025, 0.04, 1)
    ramp.color_ramp.elements[1].position = 0.75
    ramp.color_ramp.elements[1].color = (bright, bright * 0.97, bright * 0.93, 1)
    mr = nt.nodes.new("ShaderNodeMapRange")
    mr.inputs["From Min"].default_value = -1.0
    mr.inputs["From Max"].default_value = 1.0
    nt.links.new(tc.outputs["Generated"], sep.inputs[0])
    nt.links.new(sep.outputs["Z"], mr.inputs["Value"])
    nt.links.new(mr.outputs["Result"], ramp.inputs["Fac"])
    nt.links.new(ramp.outputs["Color"], bg.inputs["Color"])
    bg.inputs["Strength"].default_value = 1.0


def project01(scene, cam, co):
    from bpy_extras.object_utils import world_to_camera_view
    c = world_to_camera_view(scene, cam, Vector(co))
    return [round(c.x, 4), round(1.0 - c.y, 4)]


def clear_art():
    M.clear_collection(COLL)


# ----------------------------------------------------------------------------- emblem

def build_emblem(fam, tier, tiers, p, numeral=True):
    st = STYLE[fam]
    key, _, baseA, baseB, glowA, glowB, accent = next(f for f in FAMILIES if f[0] == fam)
    glow = mixhex(glowA, glowB, p)
    rim, field = mat(st["rim"]), mat(st["field"])
    # back plate (rim) + raised enamel field
    outline_obj("rim", shield(1.0), 0.07, 0.035, rim, z=0.0)
    outline_obj("field", shield(0.83), 0.075, 0.012, field, z=0.035)
    inner = outline_obj("inner_rim", shield(0.74), 0.012, 0.012, rim, z=0.10)
    inner.data.fill_mode = "NONE"
    inner.data.bevel_depth = 0.014
    # wings (behind the shield)
    if "wings" in st:
        wm = mat(st["wings"])
        big = st.get("big_wings", False)
        n = 5 if big else 4
        for side in (-1, 1):
            for i in range(n):
                ang = math.radians(8 + i * (17 if big else 15))
                L = (1.0 if big else 0.82) - i * 0.08
                Wd = 0.17 if big else 0.15
                pts = [(side * x, y) for x, y in feather(L, Wd)]
                if side < 0:
                    pts = pts[::-1]
                outline_obj("feather", pts, 0.025, 0.012, wm, z=-0.07 - 0.012 * i,
                            loc=(side * 0.55, 0.30 - i * 0.02), rot=side * ang)
    if st.get("flames"):
        fm = glow_glass("flame", "#FF7A1A", 4.0, ior=1.3)
        for side in (-1, 1):
            for i in range(3):
                pts = [(side * x, y) for x, y in feather(0.55 - i * 0.08, 0.07)]
                if side < 0:
                    pts = pts[::-1]
                outline_obj("flame", pts, 0.02, 0.008, fm, z=-0.05, loc=(side * 0.45, 0.85 - i * 0.18),
                            rot=side * math.radians(55 + 12 * i))
    if "shards" in st:
        sm = glow_glass("shardmat", st["shards"], 2.0, ior=1.5)
        for i, (x, y, l, w) in enumerate(((-0.78, 0.55, 0.55, 0.07), (0.80, 0.50, 0.6, 0.075), (-0.55, 0.95, 0.45, 0.06),
                                          (0.58, 1.0, 0.42, 0.055), (0.0, 1.12, 0.5, 0.07))):
            d = Vector((x * 0.6, 0, 1.0)).normalized()
            base = Vector((x * 0.8, 0.08, y - 0.15))
            shard(base, base + d * l, w, sm)
    if "laurel" in st:
        lm = mat(st["laurel"])
        R, cy = 1.0, -0.10
        for side in (-1, 1):
            for i in range(7):
                a = math.radians(-74 + i * 14)
                x, y = R * math.cos(a), cy + R * math.sin(a)
                rot = a + math.pi / 2 + 0.55
                if side < 0:
                    x, rot = -x, math.pi - rot
                outline_obj("leaf", leaf(0.26, 0.075), 0.022, 0.012, lm, z=-0.04, loc=(x, y), rot=rot)
    # centre: star or faceted gem
    if st["icon"] == "star":
        outline_obj("star", star(5, 0.40, 0.17), 0.05, 0.03, mat(st["icon_mat"]), z=0.12, loc=(0, 0.06))
    else:
        r = 0.36 if st.get("gem_big") else 0.30
        setting = outline_obj("setting", star(12, r + 0.09, r + 0.035, rot=90), 0.04, 0.015, rim, z=0.11, loc=(0, 0.06))
        gem(r, st["gem"], 0.16, (0, 0.06), glow=st.get("gem_glow", 0.5))
    # crown above the shield
    if "crown" in st:
        cm = mat(st["crown"])
        outline_pts, tips = crown_outline(0.86, 0.46, 5)
        outline_obj("crown", outline_pts, 0.08, 0.03, cm, z=0.0, loc=(0, 0.98))
        band = [(-0.45, -0.02), (0.45, -0.02), (0.45, 0.12), (-0.45, 0.12)]
        outline_obj("crownband", band, 0.10, 0.025, cm, z=0.02, loc=(0, 0.98))
        jewels = ["#E11D48", "#2563EB"]
        for i, (x, y) in enumerate(tips):
            sphere(0.05, cm, (x, -0.05, 0.98 + y + 0.035))
        for i, x in enumerate((-0.27, 0.0, 0.27)):
            sphere(0.045, glow_glass("jewel%d" % (i % 2), jewels[i % 2], 0.6), (x, -0.16, 1.03))
    # rim studs: one per tier, along the top edge
    if "studs" in st and tiers > 1:
        sm_ = mat(st["studs"]) if st["studs"] != "magenta_gem" else mat("magenta_gem")
        for i in range(tier):
            x = (i - (tier - 1) / 2) * 0.17
            y = 0.98 + 0.07 * math.cos(math.pi * x / 1.6) - 0.06
            sphere(0.035, sm_, (x, -0.08, y))
    # ribbon with the numeral
    if numeral:
        rb_m = mat(st["ribbon"])
        for side in (-1, 1):
            outline_obj("tail", ribbon_tail(side), 0.03, 0.01, rb_m, z=0.10, loc=(0, -0.80))
        outline_obj("ribbon", ribbon(), 0.04, 0.014, rb_m, z=0.16, loc=(0, -0.78))
        edge = outline_obj("ribbon_edge", ribbon(1.22, 0.29), 0.008, 0.006, mat(st["num"]), z=0.21, loc=(0, -0.78))
        edge.data.fill_mode = "NONE"
        label = ROMAN[tier] if tiers > 1 else "★"
        if tiers > 1:
            text_obj(label, 0.36, 0.025, mat(st["num"]), 0.22, (0, -0.80), spacing=1.05)
        else:
            outline_obj("rstar", star(5, 0.11, 0.045), 0.02, 0.012, mat(st["num"]), z=0.22, loc=(0, -0.78))
            for dx in (-0.3, 0.3):
                outline_obj("rstar", star(5, 0.07, 0.03), 0.02, 0.01, mat(st["num"]), z=0.22, loc=(dx, -0.78))


def frame_ortho(cam, height, center_z=0.0):
    cam.data.type = "ORTHO"
    cam.rotation_mode = "XYZ"          # the trophy pass leaves the camera in quaternion mode
    cam.data.ortho_scale = height
    cam.location = (0, -6, center_z)
    cam.rotation_euler = (math.radians(90), 0, 0)


# ----------------------------------------------------------------------------- trophy

def lathe(profile, material, segs=72, z0=0.0):
    bm = bmesh.new()
    vs = [bm.verts.new((r, 0, z)) for r, z in profile]
    es = [bm.edges.new((vs[i], vs[i + 1])) for i in range(len(vs) - 1)]
    bmesh.ops.spin(bm, geom=vs + es, cent=(0, 0, 0), axis=(0, 0, 1), angle=2 * math.pi, steps=segs,
                   use_merge=True)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    me = bpy.data.meshes.new("lathe")
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new("lathe", me)
    for p_ in o.data.polygons:
        p_.use_smooth = True
    o.data.materials.append(material)
    o.location = (0, 0, z0)
    sub = o.modifiers.new("sub", "SUBSURF")
    sub.levels = 1
    sub.render_levels = 2
    return M.link(o, M.collection(COLL))


def handle(side, material, z=1.25, w=0.55, h=0.45, r=0.035):
    cu = bpy.data.curves.new("handle", "CURVE")
    cu.dimensions = "3D"
    cu.bevel_depth = r
    cu.bevel_resolution = 6
    sp = cu.splines.new("BEZIER")
    sp.bezier_points.add(2)
    s = side
    pts = [(s * 0.40, 0, z + h * 0.45), (s * (0.40 + w * 0.55), 0, z + h * 0.15), (s * 0.34, 0, z - h * 0.55)]
    for bp, co in zip(sp.bezier_points, pts):
        bp.co = co
        bp.handle_left_type = bp.handle_right_type = "AUTO"
    o = bpy.data.objects.new("handle", cu)
    o.data.materials.append(material)
    return M.link(o, M.collection(COLL))


def build_trophy(fam, tier, tiers, p):
    st = STYLE[fam]
    if fam == "wood":
        body = mat("wood_light")
    elif fam in ("obsidian", "black_crystal"):
        body = mat(st["field"])          # volcanic glass with glowing veins
    else:
        body = mat(st["rim"])
    trim = mat(st.get("wings", st["rim"]) if fam != "wood" else "brass")
    rank = [f[0] for f in FAMILIES].index(fam)
    tall = 1.0 + 0.04 * rank
    # plinth
    M.box("plinth", (0, 0, 0.16), (0.95, 0.95, 0.32), mat("dark") if fam != "wood" else mat("wood_dark"),
          M.collection(COLL), bevel=0.03)
    M.box("plinth2", (0, 0, 0.36), (0.78, 0.78, 0.10), trim, M.collection(COLL), bevel=0.02)
    # blank plaque: the app engraves the tier numeral, so one render serves the whole family
    M.box("plaque", (0, -0.478, 0.16), (0.56, 0.02, 0.2), trim, M.collection(COLL), bevel=0.006)
    # cup: stem, knot, bowl (lathe profile), radius r(z)
    bowl_w = 0.52 + 0.02 * min(rank, 6)
    prof = [(0.0, 0.41), (0.30, 0.41), (0.28, 0.46), (0.10, 0.52), (0.065, 0.62), (0.065, 0.78), (0.13, 0.82),
            (0.13, 0.86), (0.06, 0.90), (0.06, 0.98), (0.12, 1.02 * tall), (0.30, 1.10 * tall),
            (bowl_w * 0.85, 1.30 * tall), (bowl_w, 1.62 * tall), (bowl_w + 0.04, 1.72 * tall),
            (bowl_w - 0.03, 1.72 * tall), (bowl_w * 0.9, 1.40 * tall), (0.0, 1.16 * tall)]
    lathe(prof, body)
    if rank >= 1:
        for side in (-1, 1):
            handle(side, trim, z=1.42 * tall, w=0.62, h=0.55)
    # front emblem on the bowl
    if st["icon"] == "gem":
        gem(0.13, st["gem"], 0.0, (0, 1.40 * tall), glow=st.get("gem_glow", 0.5)).location.y = -(bowl_w * 0.93)
    else:
        o = outline_obj("cstar", star(5, 0.14, 0.06), 0.02, 0.01, mat(st.get("icon_mat", "gold")),
                        z=bowl_w * 0.92, loc=(0, 1.40 * tall))
    # lid + finial for Gold and up
    if rank >= 3:
        lathe([(0.0, 1.70 * tall), (bowl_w + 0.02, 1.70 * tall), (bowl_w * 0.7, 1.80 * tall), (0.12, 1.92 * tall),
               (0.06, 1.98 * tall), (0.0, 2.0 * tall)], trim)
        if st["icon"] == "gem":
            g = gem(0.10, st["gem"], 0, (0, 0), glow=st.get("gem_glow", 0.5))
            g.matrix_world = Matrix.Translation((0, 0, 2.12 * tall)) @ Matrix.Rotation(math.radians(90), 4, "X")
        else:
            sphere(0.07, trim, (0, 0, 2.06 * tall))
    if "wings" in st and rank >= 6:
        wm = mat(st["wings"])
        for side in (-1, 1):
            for i in range(4):
                pts = [(side * x, y) for x, y in feather(0.55 - i * 0.06, 0.08)]
                if side < 0:
                    pts = pts[::-1]
                outline_obj("tfeather", pts, 0.02, 0.01, wm, z=-0.06 - 0.01 * i,
                            loc=(side * (bowl_w * 0.8), 1.38 * tall + i * 0.03), rot=side * math.radians(18 + i * 16))
    if "shards" in st:
        sm = glow_glass("tshard", st["shards"], 2.0, ior=1.5)
        for x, l in ((-0.38, 0.5), (0.36, 0.55), (-0.18, 0.4), (0.2, 0.42)):
            shard((x, 0.25, 0.40), (x * 1.6, 0.30, 0.40 + l), 0.06, sm)


def medal_text(title, tier):
    """Raised lettering across the medal face, one or two lines, scaled to fit inside the rim."""
    inks = ["bronze_ink", "silver_ink", "gold_ink", "crystal_ink"]
    words = title.upper().split()
    lines = [title.upper()] if len(words) == 1 or len(title) <= 9 else [" ".join(words[:len(words) // 2 + len(words) % 2]),
                                                                       " ".join(words[len(words) // 2 + len(words) % 2:])]
    face_c = (0.0, -0.20)
    max_w = 0.66
    size = 0.30 if len(lines) == 1 else 0.24
    objs = []
    for i, line in enumerate(lines):
        dy = 0.0 if len(lines) == 1 else (0.125 if i == 0 else -0.125)
        o = text_obj(line, size, 0.014, mat(inks[tier]), 0.075, (face_c[0], face_c[1] + dy), font=FONT_ATHLETIC,
                     spacing=1.08)
        objs.append(o)
    bpy.context.view_layer.update()
    widest = max(o.dimensions.x for o in objs)
    if widest > max_w:
        k = max_w / widest
        for o in objs:
            o.scale = (k, k, k)
    # small engraved stars under single-line titles
    if len(lines) == 1:
        for dx in (-0.09, 0.0, 0.09):
            outline_obj("mstar", star(5, 0.035, 0.015), 0.01, 0.004, mat(inks[tier]), z=0.07,
                        loc=(dx, face_c[1] - 0.19))
    return objs


def build_medal(tier):
    metals = ["bronze_bright", "silver", "gold", "crystal_metal"]
    ribbons = [("#7C2D12", 0.4), ("#1E3A8A", 0.4), ("#991B1B", 0.4), ("#0F766E", 0.4)]
    m = mat(metals[tier])
    rbm = mat(ribbons[tier])
    # disc with a raised rim (lathe around Y = toward camera)
    prof = [(0.0, 0.0), (0.50, 0.0), (0.56, 0.03), (0.56, 0.08), (0.50, 0.10), (0.46, 0.065), (0.0, 0.055)]
    o = lathe(prof, m)
    o.matrix_world = Matrix.Translation((0, 0, -0.20)) @ Matrix.Rotation(math.radians(-90), 4, "X")
    # ribbon straps (V shape) above
    for side in (-1, 1):
        pts = [(side * 0.06, 0.25), (side * 0.30, 0.25), (side * 0.52, 1.05), (side * 0.20, 1.05)]
        if side < 0:
            pts = pts[::-1]
        outline_obj("strap", pts, 0.012, 0.004, rbm, z=-0.02, loc=(0, 0))
        stripe = [(side * 0.15, 0.25), (side * 0.20, 0.25), (side * 0.39, 1.05), (side * 0.34, 1.05)]
        if side < 0:
            stripe = stripe[::-1]
        outline_obj("stripe", stripe, 0.004, 0.002, mat(("#F8FAFC", 0.4)), z=0.0, loc=(0, 0))
    # bail ring
    bpy.ops.mesh.primitive_torus_add(major_radius=0.1, minor_radius=0.025, location=(0, 0, 0.38),
                                     rotation=(0, math.radians(90), 0))
    ring = bpy.context.active_object
    ring.data.materials.append(m)
    for p_ in ring.data.polygons:
        p_.use_smooth = True
    for c in ring.users_collection:
        c.objects.unlink(ring)
    M.link(ring, M.collection(COLL))
    if tier == 3:
        gem(0.07, "#5EEAD4", 0.12, (0, 0.38), glow=0.8)


# ----------------------------------------------------------------------------- main

def league_list():
    out = []
    for fam, tiers, *_ in FAMILIES:
        for t in range(1, tiers + 1):
            key = "%s_%d" % (fam, t) if tiers > 1 else fam
            p = (t - 1) / (tiers - 1) if tiers > 1 else 0.0
            out.append((key, fam, t, tiers, p))
    return out


def render(scene, path):
    scene.render.filepath = path
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    bpy.ops.render.render(write_still=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", required=True)
    ap.add_argument("--only", default="emblems,trophies,medals")
    ap.add_argument("--keys", default="")
    ap.add_argument("--res", type=int, default=512)
    ap.add_argument("--samples", type=int, default=48)
    a = ap.parse_args()
    only = a.only.split(",")
    keys = a.keys.split(",") if a.keys else None
    scene, cam = art_scene(a.res, a.samples)
    for sub in ("emblems", "trophies", "medals"):
        os.makedirs(os.path.join(a.out, sub), exist_ok=True)
    if "emblems" in only:
        frame_ortho(cam, 2.9, 0.08)
        for key, fam, t, tiers, p in league_list():
            if keys and key not in keys:
                continue
            clear_art()
            build_emblem(fam, t, tiers, p, numeral=True)
            render(scene, os.path.join(a.out, "emblems", key + ".png"))
            if t == 1:
                clear_art()
                build_emblem(fam, t, tiers, p, numeral=False)
                render(scene, os.path.join(a.out, "emblems", "plain_%s.png" % fam))
            print("emblem", key, flush=True)
    meta = {}
    if "trophies" in only:
        world_gradient(1.6)
        cam.data.type = "PERSP"
        cam.data.lens = 82
        meta["trophies"] = {}
        for fam, tiers, *_ in FAMILIES:
            if keys and fam not in keys:
                continue
            clear_art()
            build_trophy(fam, 1, tiers, 0.0)
            rank = [f[0] for f in FAMILIES].index(fam)
            top = (2.25 if rank >= 3 else 1.80) * (1.0 + 0.04 * rank) + 0.10
            target = Vector((0, 0, top / 2))
            cam.location = (0.0, -7.6, top / 2 + 0.9)
            cam.rotation_mode = "QUATERNION"
            cam.rotation_quaternion = (target - cam.location).to_track_quat("-Z", "Y")
            bpy.context.view_layer.update()
            render(scene, os.path.join(a.out, "trophies", fam + ".png"))
            tl = project01(scene, cam, (-0.28, -0.49, 0.26))
            br = project01(scene, cam, (0.28, -0.49, 0.06))
            meta["trophies"][fam] = {"plaque": tl + br}
            print("trophy", fam, flush=True)
    if "medals" in only:
        frame_ortho(cam, 2.0, 0.15)
        bpy.context.view_layer.update()
        c = project01(scene, cam, (0, -0.1, -0.20))
        meta["medal"] = {"center": c, "radius": round(0.47 / 2.0, 4)}
        for tier in range(4):
            clear_art()
            build_medal(tier)
            render(scene, os.path.join(a.out, "medals", "medal_%d.png" % tier))
            print("medal", tier, flush=True)
        for key, title, tier in ACHIEVEMENTS:
            if keys and key not in keys:
                continue
            clear_art()
            build_medal(tier)
            medal_text(title, tier)
            render(scene, os.path.join(a.out, "medals", "ach_%s.png" % key))
            print("medal", key, flush=True)
    if meta:
        import json
        path = os.path.join(a.out, "meta.json")
        old = json.load(open(path)) if os.path.exists(path) else {}
        old.update(meta)
        json.dump(old, open(path, "w"), indent=1)


if __name__ == "__main__":
    main()
