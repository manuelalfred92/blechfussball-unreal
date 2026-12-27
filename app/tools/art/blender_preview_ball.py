# -*- coding: utf-8 -*-
# blender_preview_ball.py - Headless-Vorschau des Ball-Sichtmodells mit Blender.
# Aufruf:
#   blender.exe --background --python tools/art/blender_preview_ball.py
# Ergebnis: .ai/grafik/blender_ball_preview.png (800x800, Cycles CPU)
import os
import bpy
import math
from mathutils import Vector

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OBJ = os.path.join(ROOT, "tools", "art", "out", "bf_ball_user.obj")
OUT = os.path.join(ROOT, ".ai", "grafik", "blender_ball_preview.png")

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.wm.obj_import(filepath=OBJ)

def make_tex_material(name, image_path):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    mat.use_backface_culling = False
    nt = mat.node_tree
    bsdf = nt.nodes.get("Principled BSDF")
    tex = nt.nodes.new("ShaderNodeTexImage")
    img = bpy.data.images.load(image_path)
    tex.image = img
    if bsdf:
        nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
        bsdf.inputs["Roughness"].default_value = 0.45
        if "Specular IOR Level" in bsdf.inputs:
            bsdf.inputs["Specular IOR Level"].default_value = 0.45
    return mat

mat_white = make_tex_material("BallWhite", os.path.join(ROOT, "tools", "art", "out", "bf_ball_white.jpg"))
mat_black = make_tex_material("BallBlack", os.path.join(ROOT, "tools", "art", "out", "bf_ball_black.jpg"))
for obj in bpy.context.selected_objects:
    if obj.type == "MESH":
        obj.rotation_mode = "XYZ"
        for i, mat in enumerate(obj.data.materials):
            nm = (mat.name if mat else "").lower()
            obj.data.materials[i] = mat_black if "black" in nm else mat_white
        # Vorschau: Geometrie-Normalen nach aussen richten (die OBJ-Windung ist
        # fuer Unreal gedreht; Blender wuerde sonst die Innenseite beleuchten).
        bpy.context.view_layer.objects.active = obj
        obj.select_set(True)
        try:
            bpy.ops.mesh.customdata_custom_splitnormals_clear()
        except Exception:
            pass
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.mesh.normals_make_consistent(inside=False)
        bpy.ops.object.mode_set(mode="OBJECT")

# Kamera
cam_data = bpy.data.cameras.new("Cam")
cam = bpy.data.objects.new("Cam", cam_data)
bpy.context.collection.objects.link(cam)
cam.location = (0.0, -380.0, 90.0)
direction = Vector((0.0, 0.0, 0.0)) - cam.location
cam.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
cam_data.lens = 50
bpy.context.scene.camera = cam

# Licht
sun_data = bpy.data.lights.new("Sun", type="SUN")
sun_data.energy = 3.0
sun = bpy.data.objects.new("Sun", sun_data)
bpy.context.collection.objects.link(sun)
sun.rotation_euler = (math.radians(50), 0.0, math.radians(30))
key_data = bpy.data.lights.new("Area", type="AREA")
key_data.energy = 8000.0
key_data.size = 200.0
key = bpy.data.objects.new("Area", key_data)
bpy.context.collection.objects.link(key)
key.location = (160.0, -180.0, 180.0)
key.rotation_euler = (Vector((0, 0, 0)) - key.location).to_track_quat("-Z", "Y").to_euler()

world = bpy.data.worlds.new("World")
bpy.context.scene.world = world
world.use_nodes = True
bg = world.node_tree.nodes.get("Background")
if bg:
    bg.inputs[0].default_value = (0.045, 0.055, 0.07, 1.0)
    bg.inputs[1].default_value = 1.0

scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.cycles.device = "CPU"
scene.cycles.samples = 48
scene.render.resolution_x = 800
scene.render.resolution_y = 800
scene.render.film_transparent = False
scene.render.filepath = OUT
scene.render.image_settings.file_format = "PNG"
bpy.ops.render.render(write_still=True)
print("BLENDER_PREVIEW_OK", OUT)
