"""Rewindz's front, rendered in Blender 5.x (Cycles).

    python tools/panel_paint.py
    blender -b -P tools/render_plates.py -- --all [--draft]
    blender -b -P tools/render_plates.py -- --page DECK [--page TAPE ...] [--draft]

Writes tools/chassis/plate_<page>.png, reels.png (24 pictures of the cassette, its hubs a little further each time) and
pointer.json. The normal build never runs Blender: the plates are checked in.
All geometry is original; positions come from panel_geom.py in screen pixels.
"""
import json
import math
import sys
from pathlib import Path

import bmesh
import bpy
from mathutils import Vector

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
import panel_geom as G  # noqa: E402

ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
DRAFT = "--draft" in ARGS
RUN_ALL = "--all" in ARGS
PAGES_TO_RENDER = G.PAGES if RUN_ALL else [b for a, b in zip(ARGS, ARGS[1:]) if a == "--page"]
OUT = TOOLS / "chassis"
T = math.radians(G.TILT)
ST, CT = math.sin(T), math.cos(T)
Z = G.PANEL_Z
B = Z + G.PLATE_Z                 # the top of a plate: knobs, glasses and keys stand on it
EXPOSURE = 0.30


def wx(px):
    return (px - G.W / 2.0) / G.PPU


def wy(py, z):
    return ((G.H / 2.0 - py) / G.PPU - z * ST) / CT


def srgb(c):
    return tuple(((v / 255.0) / 12.92) if v / 255.0 <= 0.04045 else (((v / 255.0) + 0.055) / 1.055) ** 2.4 for v in c)


def setup_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 48 if DRAFT else 192
    scene.cycles.use_denoising = True
    prefs = bpy.context.preferences.addons["cycles"].preferences
    for backend in ("OPTIX", "CUDA", "HIP", "METAL"):
        try:
            prefs.compute_device_type = backend
            prefs.refresh_devices()
            if any(dev.type == backend for dev in prefs.devices):
                for dev in prefs.devices:
                    dev.use = dev.type == backend
                scene.cycles.device = "GPU"
                break
        except (TypeError, RuntimeError):
            continue
    scene.render.resolution_x, scene.render.resolution_y = G.W, G.H
    scene.render.resolution_percentage = 100
    scene.render.image_settings.color_mode = "RGB"
    scene.world = bpy.data.worlds.new("Studio")
    scene.world.use_nodes = True
    scene.world.node_tree.nodes["Background"].inputs[0].default_value = (0.60, 0.62, 0.66, 1)
    scene.world.node_tree.nodes["Background"].inputs[1].default_value = 0.55
    scene.view_settings.view_transform = "Standard"
    scene.view_settings.look = "None"
    scene.view_settings.exposure = EXPOSURE
    return scene


def material(name, color, metal=0.0, rough=0.4, coat=0.0, spec=None):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*color, 1)
    p.inputs["Metallic"].default_value = metal
    p.inputs["Roughness"].default_value = rough
    if coat:
        p.inputs["Coat Weight"].default_value = coat
        p.inputs["Coat Roughness"].default_value = 0.10
    if spec is not None:
        p.inputs["Specular IOR Level"].default_value = spec
    return m


def grain(m, scale, strength):
    nt = m.node_tree
    noise = nt.nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = scale
    bump = nt.nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = strength
    bump.inputs["Distance"].default_value = 0.01
    nt.links.new(noise.outputs["Fac"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], nt.nodes["Principled BSDF"].inputs["Normal"])
    return m


def projected(m, picture, x0, y0, w, h, z, top_only=None, emit=0.0):
    nt = m.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    geo = nt.nodes.new("ShaderNodeNewGeometry")
    mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (G.PPU / w, G.PPU * CT / h, 1)
    mp.inputs["Location"].default_value = ((G.W / 2.0 - x0) / w, 1.0 - (G.H / 2.0 - y0) / h + z * ST * G.PPU / h, 0)
    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = bpy.data.images.load(str(OUT / picture))
    tex.extension = "EXTEND"
    tex.interpolation = "Cubic"
    nt.links.new(geo.outputs["Position"], mp.inputs["Vector"])
    nt.links.new(mp.outputs["Vector"], tex.inputs["Vector"])
    out = tex.outputs["Color"]
    if top_only is not None:
        sep = nt.nodes.new("ShaderNodeSeparateXYZ")
        top = nt.nodes.new("ShaderNodeMapRange")
        top.inputs["From Min"].default_value, top.inputs["From Max"].default_value = 0.55, 0.90
        mix = nt.nodes.new("ShaderNodeMix")
        mix.data_type = "RGBA"
        mix.inputs["A"].default_value = (*top_only, 1)
        nt.links.new(geo.outputs["Normal"], sep.inputs["Vector"])
        nt.links.new(sep.outputs["Z"], top.inputs["Value"])
        nt.links.new(top.outputs["Result"], mix.inputs["Factor"])
        nt.links.new(out, mix.inputs["B"])
        out = mix.outputs["Result"]
    nt.links.new(out, bsdf.inputs["Base Color"])
    if emit:
        nt.links.new(out, bsdf.inputs["Emission Color"])
        bsdf.inputs["Emission Strength"].default_value = emit
    return m


def finish(o, name, mat, bevel=0.0, segments=4):
    o.name = name
    o.data.materials.append(mat)
    if bevel:
        mod = o.modifiers.new("Rolled edge", "BEVEL")
        mod.width, mod.segments = bevel, segments
        normal = o.modifiers.new("Machined normals", "WEIGHTED_NORMAL")
        normal.keep_sharp = True
    return o


def box(name, loc, dims, mat, bevel=0.03, segments=4):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc)
    o = bpy.context.object
    o.dimensions = dims
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    return finish(o, name, mat, bevel, segments)


def slab(name, x0, y0, x1, y1, z1, h, mat, bevel=0.03, segments=4):
    ya, yb = wy(y0, z1), wy(y1, z1)
    return box(name, (wx((x0 + x1) / 2.0), (ya + yb) / 2.0, z1 - h / 2.0),
               ((x1 - x0) / G.PPU, ya - yb, h), mat, bevel, segments)


def lathe(scene, name, x, y, z0, profile, mat, flutes=0, depth=0.0, seg=200):
    bm = bmesh.new()
    loops = []
    for zf, rf, kw in profile:
        loop = []
        for i in range(seg):
            a = i * math.tau / seg
            g = (0.5 - 0.5 * math.cos(flutes * a)) ** 1.6 if flutes else 0.0
            r = rf * (1.0 - depth * kw * g)
            loop.append(bm.verts.new((r * math.cos(a), r * math.sin(a), zf)))
        loops.append(loop)
    for la, lb in zip(loops, loops[1:]):
        for i in range(seg):
            j = (i + 1) % seg
            bm.faces.new((la[i], la[j], lb[j], lb[i]))
    bm.faces.new(loops[-1])
    bm.faces.new(list(reversed(loops[0])))
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    for f in me.polygons:
        f.use_smooth = len(f.vertices) == 4
    o = bpy.data.objects.new(name, me)
    o.location = (x, y, z0)
    scene.collection.objects.link(o)
    me.materials.append(mat)
    return o


def lights():
    def area(name, loc, power, color, size, height, aim=(0, 0, 0.3)):
        bpy.ops.object.light_add(type="AREA", location=loc)
        o = bpy.context.object
        o.name = name
        o.rotation_euler = (Vector(aim) - o.location).to_track_quat("-Z", "Y").to_euler()
        o.data.energy, o.data.color = power, color
        o.data.shape = "RECTANGLE"
        o.data.size, o.data.size_y = size, height
    area("Key softbox", (-8, 6, 15), 760, (1.0, 0.985, 0.96), 14, 8)
    area("Front fill", (2, -12, 9), 260, (1.0, 0.99, 0.98), 14, 4)
    area("Right edge", (12, 2, 7), 200, (0.92, 0.96, 1.0), 4, 8)
    area("Back strip", (0, 10, 7), 220, (1.0, 0.98, 0.95), 13, 1.2)


def camera(scene, x, y, z, units):
    bpy.ops.object.camera_add(location=(x, y - ST * 40, z + CT * 40), rotation=(T, 0, 0))
    cam = bpy.context.object
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = units
    cam.data.clip_end = 500
    scene.camera = cam


def render_page(page_name):
    scene = setup_scene()
    CASE, PLATE = srgb(G.CASE), srgb(G.PLATE)
    black = material("Knob black", srgb((26, 26, 29)), 0.0, 0.34, 0.12, 0.40)
    skirt = material("Knob skirt", (0.62, 0.63, 0.65), 1.0, 0.24)
    rim = material("Window rim", (0.012, 0.012, 0.014), 0.0, 0.30, 0.3)
    slot = material("Slot", (0.002, 0.002, 0.003), 0.0, 0.8)
    glass = material("Readout glass", (0.0030, 0.0060, 0.0065), 0.0, 0.40, 0.0, 0.10)
    steel = material("Screw", (0.45, 0.46, 0.48), 1.0, 0.30)
    base = material("Chassis", (0.006, 0.006, 0.007), 0.0, 0.6)
    gloss = material("Black glass", (0.0060, 0.0064, 0.0075), 0.0, 0.22, 0.5, 0.35)

    R, KH = G.KNOB

    def knob(px, py):
        """a black cap with fine flutes on a polished skirt"""
        x, y, h = wx(px), wy(py, B), KH
        lathe(scene, "Skirt", x, y, B, [
            (0, 0.99 * R, 0), (0.05 * h, R, 0), (0.09 * h, 0.985 * R, 0), (0.12 * h, 0.94 * R, 0), (0.13 * h, 0.84 * R, 0)], skirt)
        lathe(scene, "Cap", x, y, B, [
            (0.10 * h, 0.885 * R, 1), (0.16 * h, 0.89 * R, 1), (0.82 * h, 0.855 * R, 1), (0.91 * h, 0.835 * R, .6), (0.965 * h, 0.80 * R, 0),
            (0.995 * h, 0.755 * R, 0), (1.0 * h, 0.71 * R, 0), (0.975 * h, 0.60 * R, 0), (0.96 * h, 0.30 * R, 0), (0.955 * h, 0.02 * R, 0)],
            black, flutes=44, depth=0.030, seg=440)

    def window(q):
        x0, y0, x1, y1 = q
        slab("Well", x0 - 2, y0 - 2, x1 + 2, y1 + 2, B + 0.004, 0.02, slot, 0)
        slab("Glass", x0, y0, x1, y1, B + 0.012, 0.02, glass, 0)
        w = 4
        for a in ((x0 - w, y0 - w, x1 + w, y0), (x0 - w, y1, x1 + w, y1 + w),
                  (x0 - w, y0 - w, x0, y1 + w), (x1, y0 - w, x1 + w, y1 + w)):
            slab("Rim", *a, B + 0.040, 0.06, rim, 0.014, 3)

    def bezel(q, z, high, b, mat):
        x0, y0, x1, y1 = q
        for a in ((x0 - b, y0 - b, x1 + b, y0), (x0 - b, y1, x1 + b, y1 + b),
                  (x0 - b, y0 - b, x0, y1 + b), (x1, y0 - b, x1 + b, y1 + b)):
            slab("Bezel", *a, z + high, high + 0.03, mat, 0.020, 4)

    def key(name, q, z):
        x0, y0, x1, y1 = q
        slab("Key well", x0 - 3, y0 - 3, x1 + 3, y1 + 3, z + 0.006, 0.02, slot, 0)
        cap = srgb(G.BLACK if name == "power" else G.KEYCAP)
        m = material("Key " + name, cap, 0.0, 0.40, 0.10) if name == "power" else material("Key " + name, cap, 0.55, 0.38, 0.0)
        m = projected(m, "key_%s.png" % name, x0, y0, x1 - x0, y1 - y0, z + 0.13, top_only=cap)
        slab("Key cap", x0, y0, x1, y1, z + 0.13, 0.15, m, 0.034, 6)

    def screw(px, py, z, r=0.055, turn=0.0):
        x, y = wx(px), wy(py, z)
        lathe(scene, "Screw", x, y, z, [(0, r, 0), (0.012, r, 0), (0.022, 0.8 * r, 0), (0.026, 0.5 * r, 0), (0.026, 0.01, 0)], steel, seg=40)
        for q in (0, math.pi / 2):
            o = box("Screw slot", (x, y, z + 0.026), (1.2 * r, 0.24 * r, 0.02), slot, 0)
            o.rotation_euler = (0, 0, turn + q)

    slab("Chassis", -120, -120, G.W + 120, G.H + 160, 0.10, 0.4, base, 0)
    page_print = "print_%s.png" % page_name.lower()
    case = projected(material("Case", CASE, 0.62, 0.42, 0.0, 0.4), page_print, 0, 0, G.W, G.H, Z, top_only=CASE)
    slab("Panel", G.CHEEK - 2, -60, G.W - G.CHEEK + 2, G.H + 90, Z, 0.30, case, 0.02, 3)
    side = grain(material("Side", srgb((26, 26, 29)), 0.0, 0.50, 0.0, 0.3), 60.0, 0.06)
    for x0, x1 in ((-60, G.CHEEK - 4), (G.W - G.CHEEK + 4, G.W + 60)):               # black side panels with cooling slots
        slab("Side", x0, -90, x1, G.H + 140, Z + 0.16, 0.7, side, 0.05, 6)
        for n in range(20):
            y = 14 + 30.6 * n
            slab("Slot", max(x0, 7) if x0 < 0 else x0 + 7, y, min(x1, G.CHEEK - 11) if x0 < 0 else G.W - 7, y + 15, Z + 0.163, 0.02, slot, 0)
    plate = projected(material("Plate", PLATE, 0.62, 0.36, 0.0, 0.4), page_print, 0, 0, G.W, G.H, B, top_only=PLATE)
    for n, (x0, y0, x1, y1) in enumerate(G.plates(page_name)):
        slab("Plate", x0, y0, x1, y1, B, 0.05, plate, 0.010, 3)
        for q, (px, py) in enumerate(((x0 + 12, y0 + 14), (x1 - 12, y0 + 14), (x0 + 12, y1 - 11), (x1 - 12, y1 - 11))):
            screw(px, py, B, 0.05, 1.3 * n + 0.9 * q)

    for i, cell in G.cells(page_name):
        p = G.parts(cell)
        knob(*p["knob"])
        window(p["window"])
    hubs = []
    for name, q in G.keys(page_name).items():
        key(name, q, B if name == "power" else B + 0.05)
    if page_name == "DECK":
        slab("Black block", *G.DECK_FRAME, B + 0.05, 0.10, gloss, 0.020, 4)
        zb = B + 0.05
        # the cassette, a little way in
        q = G.CASSETTE
        slab("Shaft", q[0] - 3, q[1] - 3, q[2] + 3, q[3] + 3, zb + 0.004, 0.02, slot, 0)
        zc = zb + 0.05
        shell = projected(material("Cassette", srgb((27, 27, 30)), 0.0, 0.50, 0.0, 0.18), "cassette.png", q[0], q[1], q[2] - q[0], q[3] - q[1], zc, top_only=srgb((27, 27, 30)))
        slab("Cassette", q[0] + 4, q[1] + 3, q[2] - 4, q[3] - 3, zc, 0.05, shell, 0.012, 3)
        bezel(q, zb, 0.13, 6, rim)
        pack = material("Tape", (0.020, 0.013, 0.010), 0.0, 0.28, 0.4)
        hub = material("Hub", srgb((226, 224, 214)), 0.0, 0.42, 0.1)
        grey = material("Window plastic", (0.0035, 0.0035, 0.0045), 0.0, 0.40, 0.0, 0.15)
        for (hx, hy), full in zip(G.HUBS, (0.565, 0.36)):
            s = G.HUB_WIN
            slab("Reel window", hx - s, hy - s, hx + s, hy + s, zc + 0.004, 0.02, grey, 0)
            bezel((hx - s, hy - s, hx + s, hy + s), zc, 0.018, 3, side)
            x, y = wx(hx), wy(hy, zc)
            rings = [(0, full, 0), (0.008, full, 0)]
            for n in range(9):                                                         # the wound tape shines in rings
                r = full - (full - 0.24) * (n + 1) / 9
                rings += [(0.0095 if n % 2 else 0.0080, r + 0.004, 0), (0.0080 if n % 2 else 0.0095, r, 0)]
            lathe(scene, "Pack", x, y, zc + 0.004, rings, pack, seg=160)
            bpy.ops.object.empty_add(location=(x, y, zc))
            turn = bpy.context.object
            parts = [lathe(scene, "Hub", x, y, zc, [(0.012, .245, 0), (.035, .245, 0), (.045, .235, 0), (.045, .160, 0), (.035, .150, 0), (0.014, .150, 0)], hub, seg=96),
                     lathe(scene, "Spindle hole", x, y, zc, [(0.012, .152, 0), (0.0145, .150, 0), (0.0145, .004, 0)], slot, seg=64)]
            for n in range(3):
                a = n * math.tau / 3
                o = box("Tooth", (x + .125 * math.cos(a), y + .125 * math.sin(a), zc + .028), (.075, .040, .030), hub, 0.006, 2)
                o.rotation_euler = (0, 0, a)
                parts.append(o)
                o = box("Mark", (x + .200 * math.cos(a), y + .200 * math.sin(a), zc + .045), (.060, .016, .004), slot, 0)
                o.rotation_euler = (0, 0, a)
                parts.append(o)
            bpy.context.view_layer.update()
            for o in parts:
                o.parent = turn
                o.matrix_parent_inverse = turn.matrix_world.inverted()
            hubs.append(turn)
        slab("Display well", G.DISPLAY[0] - 2, G.DISPLAY[1] - 2, G.DISPLAY[2] + 2, G.DISPLAY[3] + 2, zb + 0.004, 0.02, slot, 0)
        slab("Display", *G.DISPLAY, zb + 0.010, 0.02, glass, 0)
        bezel(G.DISPLAY, zb, 0.045, 4, rim)
    lights()
    camera(scene, 0, 0, 0, G.W / G.PPU)
    (OUT / "pointer.json").write_text(json.dumps(dict(
        dy=round(-KH * 0.97 * ST * G.PPU, 2), rx=round(R * G.CAP * G.PPU, 2), ry=round(R * G.CAP * CT * G.PPU, 2)), indent=1) + "\n")
    name = ("draft_%s.png" if DRAFT else "plate_%s.png") % page_name.lower()
    scene.render.filepath = str(OUT / name)
    bpy.ops.render.render(write_still=True)
    if hubs and not DRAFT:                                                             # the reels, one tooth further in 24 pictures
        x0, y0, x1, y1 = G.CASSETTE
        r = scene.render
        r.use_border = r.use_crop_to_border = True
        r.border_min_x, r.border_max_x = x0 / G.W, x1 / G.W
        r.border_min_y, r.border_max_y = 1 - y1 / G.H, 1 - y0 / G.H
        scene.cycles.samples = 96
        for f in range(24):
            for h in hubs:
                h.rotation_euler = (0, 0, math.radians(5 * f))
            r.filepath = str(OUT / "reels" / ("%02d.png" % f))
            bpy.ops.render.render(write_still=True)


for pname in PAGES_TO_RENDER:
    print("Rendering", pname, flush=True)
    render_page(pname)
