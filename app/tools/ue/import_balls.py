r"""Ball-Materialien und Lederball importieren.

  UnrealEditor-Cmd.exe "<uproject>" -run=pythonscript -script="<abs>/import_balls.py" -AllowCommandletRendering -unattended -nopause -nosplash

M_BallBlech (Color, Metallic, Roughness, Glow) fuer den im Code erzeugten
Blechball. Lederball "Dirty Football" von Rohit Seervi (Poly Haven, CC0),
Quellen in tools/art/ball_ph (L9 30.12.2026: 4K, 4096x4096) -> /Game/Ball/Leder.
"""
import os

import unreal

SRC = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "art", "ball_ph"))
DEST = "/Game/Ball/Leder"
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def import_file(src, dest, name):
    task = unreal.AssetImportTask()
    task.filename = src
    task.destination_path = dest
    task.destination_name = name
    task.automated = True
    task.save = True
    task.replace_existing = True
    tools.import_asset_tasks([task])


def texture(filename, name, srgb, compression):
    import_file(os.path.join(SRC, filename), DEST, name)
    tex = unreal.load_asset(f"{DEST}/{name}")
    if tex is None:
        raise RuntimeError(f"Ball: Textur fehlt {name}")
    tex.set_editor_property("srgb", srgb)
    tex.set_editor_property("compression_settings", compression)
    unreal.EditorAssetLibrary.save_loaded_asset(tex)
    return tex


def material(path, name):
    mat = tools.create_asset(name, path, unreal.Material, unreal.MaterialFactoryNew())
    if mat is None:
        raise RuntimeError(f"Ball: Material {name} nicht angelegt")
    return mat


def expr(mat, cls, x, y, **values):
    e = mel.create_material_expression(mat, cls, x, y)
    for key, value in values.items():
        e.set_editor_property(key, value)
    return e


def output(node, pin, target):
    if not mel.connect_material_property(node, pin, target):
        raise RuntimeError(f"Ball: Materialausgang {target}")


def main():
    for path in ("/Game/Ball/Leder",):
        if unreal.EditorAssetLibrary.does_directory_exist(path):
            unreal.EditorAssetLibrary.delete_directory(path)
    if unreal.EditorAssetLibrary.does_asset_exist("/Game/Ball/M_BallBlech"):
        unreal.EditorAssetLibrary.delete_asset("/Game/Ball/M_BallBlech")
    prop = unreal.MaterialProperty

    blech = material("/Game/Ball", "M_BallBlech")
    color = expr(blech, unreal.MaterialExpressionVectorParameter, -400, -200, parameter_name="Color",
                 default_value=unreal.LinearColor(0.5, 0.55, 0.62, 1))
    output(color, "", prop.MP_BASE_COLOR)
    output(expr(blech, unreal.MaterialExpressionScalarParameter, -400, 0, parameter_name="Metallic", default_value=0.9),
           "", prop.MP_METALLIC)
    output(expr(blech, unreal.MaterialExpressionScalarParameter, -400, 100, parameter_name="Roughness", default_value=0.33),
           "", prop.MP_ROUGHNESS)
    output(expr(blech, unreal.MaterialExpressionVectorParameter, -400, 220, parameter_name="Glow",
                default_value=unreal.LinearColor(0, 0, 0, 1)), "", prop.MP_EMISSIVE_COLOR)
    mel.recompile_material(blech)
    unreal.EditorAssetLibrary.save_loaded_asset(blech)

    settings = unreal.TextureCompressionSettings
    diff = texture("leder_diff.jpg", "T_BallLeder_D", True, settings.TC_DEFAULT)
    normal = texture("leder_nor_dx.jpg", "T_BallLeder_N", False, settings.TC_NORMALMAP)
    arm = texture("leder_arm.jpg", "T_BallLeder_ARM", False, settings.TC_MASKS)

    leder = material(DEST, "M_BallLeder")
    sample = unreal.MaterialExpressionTextureSample
    sampler = unreal.MaterialSamplerType
    # Aufgehellt und mit leichtem Eigenlicht, sonst im Gegenlicht kaum sichtbar.
    albedo = expr(leder, sample, -700, -250, texture=diff, sampler_type=sampler.SAMPLERTYPE_COLOR)
    for factor, y, target in ((1.7, -300, prop.MP_BASE_COLOR), (0.3, -150, prop.MP_EMISSIVE_COLOR)):
        scaled = expr(leder, unreal.MaterialExpressionMultiply, -350, y, const_b=factor)
        if not mel.connect_material_expressions(albedo, "RGB", scaled, "A"):
            raise RuntimeError("Ball: Lederfarbe nicht verbunden")
        output(scaled, "", target)
    orm = expr(leder, sample, -500, 0, texture=arm, sampler_type=sampler.SAMPLERTYPE_MASKS)
    output(orm, "R", prop.MP_AMBIENT_OCCLUSION)
    output(orm, "G", prop.MP_ROUGHNESS)
    output(orm, "B", prop.MP_METALLIC)
    output(expr(leder, sample, -500, 300, texture=normal, sampler_type=sampler.SAMPLERTYPE_NORMAL), "RGB", prop.MP_NORMAL)
    mel.recompile_material(leder)
    unreal.EditorAssetLibrary.save_loaded_asset(leder)

    import_file(os.path.join(SRC, "dirty_football.fbx"), DEST, "SM_BallLeder")
    meshes = []
    for path in unreal.EditorAssetLibrary.list_assets(DEST, recursive=True):
        asset = unreal.load_asset(path)
        if isinstance(asset, unreal.StaticMesh):
            meshes.append((path.split(".")[0], asset))
    # Die FBX bringt Detailstufen mit (LOD0..3); verwendet wird die feinste.
    meshes = [(p, a) for p, a in meshes if p.endswith("_LOD0")]
    if len(meshes) != 1:
        raise RuntimeError(f"Ball: LOD0 fehlt: {unreal.EditorAssetLibrary.list_assets(DEST, recursive=True)}")
    path, mesh = meshes[0]
    if path != f"{DEST}/SM_BallLeder":
        unreal.EditorAssetLibrary.rename_asset(path, f"{DEST}/SM_BallLeder")
        mesh = unreal.load_asset(f"{DEST}/SM_BallLeder")
    for slot in range(len(mesh.static_materials)):
        mesh.set_material(slot, leder)
    unreal.EditorAssetLibrary.save_loaded_asset(mesh)
    # Vom Import mitgebrachte Materialien/Texturen entfernen, nur die eigenen bleiben.
    keep = {"SM_BallLeder", "M_BallLeder", "T_BallLeder_D", "T_BallLeder_N", "T_BallLeder_ARM"}
    for path in unreal.EditorAssetLibrary.list_assets(DEST, recursive=True):
        if path.split(".")[-1] not in keep:
            unreal.EditorAssetLibrary.delete_asset(path.split(".")[0])
    box = mesh.get_bounding_box()
    unreal.log(f"BALLS OK min=({box.min.x:.2f},{box.min.y:.2f},{box.min.z:.2f}) max=({box.max.x:.2f},{box.max.y:.2f},{box.max.z:.2f}) "
               f"assets={unreal.EditorAssetLibrary.list_assets(DEST, recursive=True)}")


try:
    main()
except Exception as exc:
    unreal.log_error(f"BALLS FEHLER: {exc}")
    raise