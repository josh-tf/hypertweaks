"""The art for the banner and logo: a control panel and a switch box, in the sister mods' look (painted orange, dark
steel, hazard stripes, coloured light). Hypertweaks adds no buildings, so these are only ever pictures.
    blender -b --factory-startup --python scripts/make-media.py [-- samples]
writes docs/media/render-{panel,switch}.png; then scripts/make-banner.mjs."""
import math
import sys
from pathlib import Path

import bpy
from mathutils import Vector

MEDIA = Path(__file__).resolve().parent.parent / "docs/media"
SAMPLES = int(sys.argv[sys.argv.index("--") + 1]) if "--" in sys.argv else 384


def linear(hexa):
    parts = [int(hexa[i:i + 2], 16) / 255 for i in (1, 3, 5)]
    return (*[c / 12.92 if c <= .04045 else ((c + .055) / 1.055) ** 2.4 for c in parts], 1)


def material(name, colour, metal=0., rough=.5, glow=0., wear=True):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    bsdf = nodes["Principled BSDF"]
    bsdf.inputs["Base Color"].default_value = linear(colour)
    bsdf.inputs["Metallic"].default_value, bsdf.inputs["Roughness"].default_value = metal, rough
    if glow:
        bsdf.inputs["Emission Color"].default_value, bsdf.inputs["Emission Strength"].default_value = linear(colour), glow
    elif wear:  # scuffed paint: uneven gloss, and a fine grain
        noise, ramp, bump = nodes.new("ShaderNodeTexNoise"), nodes.new("ShaderNodeMapRange"), nodes.new("ShaderNodeBump")
        noise.inputs["Scale"].default_value, noise.inputs["Detail"].default_value = 3.5, 9
        ramp.inputs["To Min"].default_value, ramp.inputs["To Max"].default_value = rough - .16, rough + .2
        bump.inputs["Strength"].default_value = .06
        links.new(noise.outputs["Fac"], ramp.inputs["Value"])
        links.new(ramp.outputs["Result"], bsdf.inputs["Roughness"])
        links.new(noise.outputs["Fac"], bump.inputs["Height"])
        links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    return mat


def finish(obj, mat, bevel, segments=3):
    obj.data.materials.append(mat)
    if bevel:
        mod = obj.modifiers.new("bevel", "BEVEL")
        mod.width, mod.segments, mod.limit_method = bevel, segments, "ANGLE"
    for face in obj.data.polygons:
        face.use_smooth = True
    obj.modifiers.new("normals", "WEIGHTED_NORMAL")
    return obj


# x: right, z: up, -y: towards the viewer
def box(x, y, z, w, d, h, mat, bevel=.08, turn=(0, 0, 0)):
    bpy.ops.mesh.primitive_cube_add(size=1, location=(x, y, z), rotation=turn)
    obj = bpy.context.object
    obj.scale = (w, d, h)
    bpy.ops.object.transform_apply(location=False, rotation=False)
    return finish(obj, mat, bevel)


def rod(x, y, z, radius, length, mat, axis="y", bevel=.04, sides=48):
    turn = {"x": (0, math.pi / 2, 0), "y": (math.pi / 2, 0, 0), "z": (0, 0, 0)}[axis]
    bpy.ops.mesh.primitive_cylinder_add(radius=radius, depth=length, vertices=sides, location=(x, y, z), rotation=turn)
    return finish(bpy.context.object, mat, bevel)


def hazard(x0, x1, y, z, h):
    """Yellow and black stripes along x."""
    box((x0 + x1) / 2, y, z, x1 - x0, .06, h, M["black"], .01)
    step, lean = .62, h * .7
    x = x0 + .12
    while x + step / 2 + lean < x1:
        mesh = bpy.data.meshes.new("stripe")
        front = y - .036
        mesh.from_pydata([(x, front, z - h / 2 + .03), (x + step / 2, front, z - h / 2 + .03), (x + step / 2 + lean, front, z + h / 2 - .03), (x + lean, front, z + h / 2 - .03)], [], [(0, 1, 2, 3)])
        obj = bpy.data.objects.new("stripe", mesh)
        bpy.context.collection.objects.link(obj)
        mesh.materials.append(M["yellow"])
        x += step


def body(w, h):
    """The case both share: orange shell, steel corner posts with bolts, dark face."""
    box(0, .1, 0, w, 1.7, h, M["orange"], .22)
    box(0, -.72, .22, w - 1.1, .2, h - 1.5, M["steel"], .1)           # bezel
    box(0, -.80, .22, w - 1.45, .12, h - 1.85, M["black"], .05)       # face
    for sx in (-1, 1):
        box(sx * (w / 2 - .06), 0, 0, .34, 2.1, h + .34, M["dark"], .1)
        for sz in (-1, 1):
            box(sx * (w / 2 - .3), 0, sz * (h / 2 - .1), .95, 2.16, .5, M["steel"], .1)
            rod(sx * (w / 2 - .25), -1.1, sz * (h / 2 - .1), .13, .12, M["bolt"], sides=6, bevel=.02)
        for i in range(4):                                            # side vents
            box(sx * (w / 2 + .1), .05, -.75 + i * .5, .12, 1.1, .16, M["black"], .03)
    hazard(-w / 2 + .95, w / 2 - .95, -.79, -h / 2 + .38, .34)


def panel():
    w, h = 11.4, 7.4
    body(w, h)
    for z, at, light in ((2.0, .78, "cyan"), (.55, .36, "amber"), (-.9, .60, "violet")):
        x0, x1 = -4.55, 2.35
        knob = x0 + (x1 - x0) * at
        box((x0 + x1) / 2, -.9, z, x1 - x0 + .3, .14, .46, M["steel"], .07)
        box((x0 + x1) / 2, -.95, z, x1 - x0, .12, .24, M["black"], .03)
        box((x0 + knob) / 2, -1.0, z, knob - x0, .12, .2, M[light], .05)
        for i in range(11):
            box(x0 + (x1 - x0) * i / 10, -.88, z - .42, .05, .06, .2 if i % 5 else .3, M["mark"], 0)
        box(knob, -1.16, z, .62, .5, 1.0, M["grip"], .1)               # knob: steel, orange cap, lit line
        box(knob, -1.42, z, .46, .16, .84, M["orange"], .06)
        box(knob, -1.51, z, .09, .04, .56, M[light], .01)
    for z, on, light in ((2.0, True, "cyan"), (.55, False, "amber"), (-.9, True, "violet")):  # switches
        x = 3.95
        box(x, -.9, z, 1.5, .16, .84, M["steel"], .1)
        box(x, -.97, z, 1.26, .1, .6, M[light] if on else M["black"], .08)
        box(x + (.32 if on else -.32), -1.12, z, .56, .34, .7, M["grip"], .09)
    for x in (-3.6, 3.6):                                              # conduits out of the top
        rod(x, .2, h / 2 + .25, .34, .7, M["steel"], "z")
        rod(x, .2, h / 2 + .5, .42, .18, M["dark"], "z")


def switch():
    w, h = 5.2, 7.4
    body(w, h)
    box(0, -.92, .3, 1.5, .2, 3.9, M["steel"], .12)
    box(0, -1.0, .3, .8, .16, 3.3, M["black"], .05)
    rod(0, -1.05, .1, .55, 1.0, M["dark"], "x")                        # pivot, arm and grip, thrown up
    box(0, -1.75, .95, .34, .34, 2.2, M["bolt"], .08, (math.radians(38), 0, 0))
    rod(0, -2.45, 1.85, .4, 2.3, M["orange"], "x", .1)
    for x in (-.75, .75):
        rod(x, -2.45, 1.85, .43, .14, M["black"], "x")
    for x in (-1.45, 1.45):
        for i, light in enumerate(("violet", "amber", "cyan")):
            rod(x, -.9, -1.05 + i * 1.35, .3, .2, M["steel"])
            rod(x, -.98, -1.05 + i * 1.35, .2, .2, M[light])
    rod(0, .2, h / 2 + .25, .34, .7, M["steel"], "z")
    rod(0, .2, h / 2 + .5, .42, .18, M["dark"], "z")


def render(name, build):
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete()
    build()
    scene = bpy.context.scene
    points = [o.matrix_world @ Vector(c) for o in scene.objects for c in o.bound_box]
    bpy.context.view_layer.update()
    points = [o.matrix_world @ Vector(c) for o in scene.objects for c in o.bound_box]
    look = Vector((.62, 1, -.36)).normalized()                         # from the left and above, as the others
    for direction, energy, tint in ((Vector((.9, 1, -1.1)), 3.2, (1, .96, .9)), (Vector((-1, .6, -.3)), 1.5, (.75, .85, 1)), (Vector((.2, -1, -.9)), 2.6, (.85, .9, 1))):
        light = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
        light.data.energy, light.data.angle, light.data.color = energy, .25, tint
        light.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
        scene.collection.objects.link(light)
    camera = bpy.data.objects.new("camera", bpy.data.cameras.new("camera"))
    camera.data.lens = 85
    camera.rotation_euler = look.to_track_quat("-Z", "Y").to_euler()
    scene.collection.objects.link(camera)
    scene.camera = camera
    middle = sum(points, Vector()) / len(points)
    back, half = camera.rotation_euler.to_quaternion().inverted(), math.tan(math.atan(18 / 85)) / 1.04
    local = [back @ (p - middle) for p in points]
    centre = Vector(((min(p.x for p in local) + max(p.x for p in local)) / 2, (min(p.y for p in local) + max(p.y for p in local)) / 2, 0))
    distance = max(max(abs(p.x - centre.x), abs(p.y - centre.y)) / half + p.z for p in local)
    camera.location = middle + camera.rotation_euler.to_quaternion() @ Vector((centre.x, centre.y, distance))
    scene.render.filepath = str(MEDIA / ("render-%s.png" % name))
    bpy.ops.render.render(write_still=True)


M = {"orange": material("orange", "#e8781e", .1, .42), "steel": material("steel", "#8c939b", .85, .4), "dark": material("dark", "#34383e", .7, .5),
     "grip": material("grip", "#a9b0b8", .8, .35), "bolt": material("bolt", "#c4c9ce", .9, .3), "black": material("black", "#15181c", .3, .55),
     "yellow": material("yellow", "#f0b41e", 0, .55), "mark": material("mark", "#7f97aa", 0, .6, wear=False),
     "cyan": material("cyan", "#28d7ff", glow=.95), "amber": material("amber", "#ffaa1e", glow=.95), "violet": material("violet", "#965aff", glow=1.15)}
scene = bpy.context.scene
scene.render.engine, scene.cycles.device, scene.cycles.samples = "CYCLES", "CPU", SAMPLES
scene.cycles.use_denoising = False
scene.render.film_transparent, scene.render.resolution_x, scene.render.resolution_y = True, 1024, 1024
scene.render.threads_mode, scene.render.threads = "FIXED", 8
scene.view_settings.view_transform = "Standard"
scene.world = scene.world or bpy.data.worlds.new("world")
scene.world.use_nodes = True
scene.world.node_tree.nodes["Background"].inputs[0].default_value = (.32, .38, .46, 1)
scene.world.node_tree.nodes["Background"].inputs[1].default_value = .55
render("panel", panel)
render("switch", switch)
