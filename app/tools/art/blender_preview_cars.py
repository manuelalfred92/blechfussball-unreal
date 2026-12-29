r"""Vorschau der konvertierten Autos (Ergebnis von convert_cars.py) mit PBR-Texturen.

  blender --background --factory-startup --python tools/art/blender_preview_cars.py -- <ziel.png> <blue|orange> [id ...]

Je Auto eine Zeile: schraeg vorn und schraeg hinten.
"""
import math
import os
import sys

import bpy
from mathutils import Vector

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out", "cars")
args = sys.argv[sys.argv.index("--") + 1:]
target, team, ids = args[0], args[1], args[2:] or sorted(os.listdir(OUT))

bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene


def material(car):
    m = bpy.data.materials.new(car)
    m.use_nodes = True
    nt = m.node_tree
    bsdf = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")

    def tex(suffix, linear):
        n = nt.nodes.new("ShaderNodeTexImage")
        n.image = bpy.data.images.load(os.path.join(OUT, car, f"T_{car}_{suffix}.png"))
        if linear:
            n.image.colorspace_settings.name = "Non-Color"
            n.image.alpha_mode = "CHANNEL_PACKED"
        return n

    base, orm, nrm = tex(team, False), tex("orm", True), tex("n", True)
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(orm.outputs[0], sep.inputs[0])
    nt.links.new(base.outputs[0], bsdf.inputs["Base Color"])
    nt.links.new(sep.outputs[1], bsdf.inputs["Roughness"])
    nt.links.new(sep.outputs[2], bsdf.inputs["Metallic"])
    nt.links.new(base.outputs[0], bsdf.inputs["Emission Color"])
    nt.links.new(orm.outputs["Alpha"], bsdf.inputs["Emission Strength"])
    nm = nt.nodes.new("ShaderNodeNormalMap")
    nt.links.new(nrm.outputs[0], nm.inputs["Color"])
    nt.links.new(nm.outputs[0], bsdf.inputs["Normal"])
    bsdf.inputs["Coat Weight"].default_value = 0.5
    return m


def wheel_offsets(car):
    header = os.path.join(os.path.dirname(OUT), "..", "..", "..", "Source", "Blechfussball", "BFCarCatalog.h")
    for line in open(header, encoding="ascii"):
        if f'TEXT("{car}")' in line:
            nums = [[float(v.strip(" f")) for v in g.split("}")[0].split(",")] for g in line.split("{")[2:5]]
            return [(x / 100, -y / 100, z / 100) for x, y, z in zip(*nums)]
    raise RuntimeError(car)


for row, car in enumerate(ids):
    mat = material(car)
    for col, yaw in enumerate((-38, 142)):
        root = bpy.data.objects.new(f"{car}{col}", None)
        sc.collection.objects.link(root)
        root.location = (col * 1.75, 0, -row * 1.12)
        root.rotation_euler = (math.radians(24), 0, math.radians(0))
        spin = bpy.data.objects.new("spin", None)
        sc.collection.objects.link(spin)
        spin.parent = root
        spin.rotation_euler = (0, 0, math.radians(yaw))
        offs = [(0, 0, 0)] + wheel_offsets(car)
        for part, off in zip(("body", "wheel_FL", "wheel_FR", "wheel_RL", "wheel_RR"), offs):
            before = set(bpy.data.objects)
            bpy.ops.import_scene.gltf(filepath=os.path.join(OUT, car, f"SM_{car}_{part}.glb"))
            for o in set(bpy.data.objects) - before:
                if o.type == "MESH":
                    o.data.materials.clear()
                    o.data.materials.append(mat)
                    o.parent = spin
                    o.location = off

cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
sc.collection.objects.link(cam)
cam.data.type = "ORTHO"
rows = len(ids)
cam.location = (0.875, -10, -(rows - 1) * 0.56 + 0.2)
cam.rotation_euler = (math.radians(90), 0, 0)
sc.render.resolution_x = 1100
sc.render.resolution_y = int(1100 * rows * 1.12 / 3.5)
cam.data.ortho_scale = max(3.5, rows * 1.12)
sc.camera = cam
sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
sun.data.energy = 3
sun.rotation_euler = Vector((-0.5, 0.6, -0.8)).to_track_quat("-Z", "Y").to_euler()
sc.collection.objects.link(sun)
world = bpy.data.worlds.new("w")
sc.world = world
world.use_nodes = True
nt = world.node_tree
bg = next(n for n in nt.nodes if n.type == "BACKGROUND")
grad = nt.nodes.new("ShaderNodeTexGradient")
coord = nt.nodes.new("ShaderNodeTexCoord")
rot = nt.nodes.new("ShaderNodeMapping")
rot.inputs["Rotation"].default_value = (0, math.radians(90), 0)
rot.inputs["Location"].default_value = (0.5, 0, 0)
ramp = nt.nodes.new("ShaderNodeValToRGB")
ramp.color_ramp.elements[0].color = (0.10, 0.12, 0.09, 1)
ramp.color_ramp.elements[1].color = (0.55, 0.72, 1.0, 1)
ramp.color_ramp.elements[0].position = 0.45
ramp.color_ramp.elements[1].position = 0.55
nt.links.new(coord.outputs["Generated"], rot.inputs[0])
nt.links.new(rot.outputs[0], grad.inputs[0])
nt.links.new(grad.outputs[0], ramp.inputs[0])
nt.links.new(ramp.outputs[0], bg.inputs[0])
sc.render.engine = "CYCLES"
sc.cycles.samples = 48
sc.view_settings.view_transform = "Standard"
sc.render.filepath = os.path.abspath(target)
bpy.ops.render.render(write_still=True)
