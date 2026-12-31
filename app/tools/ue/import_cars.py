r"""Waehlbare Autos importieren (Quelle: tools/art/convert_cars.py).

  UnrealEditor-Cmd.exe "<uproject>" -run=pythonscript -script="<abs>/import_cars.py" -AllowCommandletRendering -unattended -nopause -nosplash

Ziele je Auto unter /Game/Cars/Pack/<id>/: SM_<id>_{body,wheel_*},
T_<id>_{blue,orange,orm,n}, MI_<id>_{blue,orange} (Parent /Game/Cars/M_CarPBR,
beleuchtet mit Klarlack; wird hier neu erzeugt).
"""
import os

import unreal

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "art", "out", "cars"))
# Eigenleuchten der Grundfarbe je Auto (Standard im Material: 0,4). Metalliclack
# lebt von Spiegelungen, das Leuchten macht ihn flach.
BODY_GLOW = {car: 0.15 for car in ("keiler", "mammut", "bueffel", "elch", "skorpion")}
PARTS = ["body", "wheel_FL", "wheel_FR", "wheel_RL", "wheel_RR"]


def import_file(src, dest, name):
    task = unreal.AssetImportTask()
    task.filename = src
    task.destination_path = dest
    task.destination_name = name
    task.automated = True
    task.save = True
    task.replace_existing = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    return task


def find_mesh(dest, name):
    for path in unreal.EditorAssetLibrary.list_assets(dest, recursive=True):
        asset = unreal.load_asset(path)
        if isinstance(asset, unreal.StaticMesh) and asset.get_name() == name:
            return asset, path.split(".")[0]
    return None, None


def import_texture(src, dest, name, kind):
    """kind: color | mask | normal"""
    import_file(os.path.join(src, name + ".png"), dest, name)
    tex = unreal.load_asset(f"{dest}/{name}")
    if tex is None:
        raise RuntimeError(f"Cars: Textur fehlt {name}")
    settings = unreal.TextureCompressionSettings
    tex.set_editor_property("srgb", kind == "color")
    tex.set_editor_property("compression_settings", {"color": settings.TC_DEFAULT, "mask": settings.TC_MASKS,
                                                     "normal": settings.TC_NORMALMAP}[kind])
    if kind == "normal":
        tex.set_editor_property("flip_green_channel", True)  # Blender backt OpenGL (+Y)
    unreal.EditorAssetLibrary.save_loaded_asset(tex)
    return tex


def create_material(sample):
    """M_CarPBR: Klarlack ueber Grundfarbe, ORM (A = Leuchten) und Normalmap."""
    path = "/Game/Cars/M_CarPBR"
    mel = unreal.MaterialEditingLibrary
    mat = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if mat is None:
        mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            "M_CarPBR", "/Game/Cars", unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(mat)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLEAR_COAT)
    mat.set_editor_property("two_sided", True)  # Quellmodelle sind doubleSided
    prop = unreal.MaterialProperty

    def expr(cls, x, y, **values):
        e = mel.create_material_expression(mat, cls, x, y)
        for key, value in values.items():
            e.set_editor_property(key, value)
        return e

    def link(a, out, b, name):
        if not mel.connect_material_expressions(a, out, b, name):
            raise RuntimeError(f"Cars: Material-Verbindung {out}->{name} fehlgeschlagen")

    def output(a, out, target):
        if not mel.connect_material_property(a, out, target):
            raise RuntimeError(f"Cars: Material-Ausgang {target} fehlgeschlagen")

    sampler = unreal.MaterialSamplerType
    tex = unreal.MaterialExpressionTextureSampleParameter2D
    base = expr(tex, -900, -300, parameter_name="Tex", texture=sample["color"], sampler_type=sampler.SAMPLERTYPE_COLOR)
    orm = expr(tex, -900, 0, parameter_name="ORM", texture=sample["mask"], sampler_type=sampler.SAMPLERTYPE_MASKS)
    nrm = expr(tex, -900, 400, parameter_name="Normal", texture=sample["normal"], sampler_type=sampler.SAMPLERTYPE_NORMAL)
    output(base, "RGB", prop.MP_BASE_COLOR)
    output(orm, "R", prop.MP_AMBIENT_OCCLUSION)
    output(orm, "G", prop.MP_ROUGHNESS)
    output(orm, "B", prop.MP_METALLIC)
    output(nrm, "RGB", prop.MP_NORMAL)
    # Klarlack nur auf glatten Flaechen (Lack, Folie, Glas), nicht auf Gummi/Kunststoff.
    inv = expr(unreal.MaterialExpressionSubtract, -500, 150, const_a=0.46)
    link(orm, "G", inv, "B")
    gain = expr(unreal.MaterialExpressionMultiply, -350, 150, const_b=9.0)
    link(inv, "", gain, "A")
    sat = expr(unreal.MaterialExpressionSaturate, -200, 150)
    link(gain, "", sat, "")
    output(sat, "", prop.MP_CUSTOM_DATA0)
    output(expr(unreal.MaterialExpressionScalarParameter, -200, 260, parameter_name="CoatRoughness", default_value=0.06),
           "", prop.MP_CUSTOM_DATA1)
    # Leuchten: feste Belichtung EV100=1,5, Faktor 3 entspricht Texturhelligkeit.
    # BodyGlow haelt die Teamfarbe auch nachts auf dem dunklen Feld erkennbar.
    glow = expr(unreal.MaterialExpressionMultiply, -500, -450)
    link(base, "RGB", glow, "A")
    level = expr(unreal.MaterialExpressionLinearInterpolate, -650, -450)
    link(expr(unreal.MaterialExpressionScalarParameter, -900, -600, parameter_name="BodyGlow", default_value=0.4),
         "", level, "A")
    link(expr(unreal.MaterialExpressionScalarParameter, -900, -500, parameter_name="LightGlow", default_value=6.0),
         "", level, "B")
    link(orm, "A", level, "Alpha")
    link(level, "", glow, "B")
    output(glow, "", prop.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    return mat


def main():
    parent = None
    mel = unreal.MaterialEditingLibrary
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    # Umgebungsvariable BF_CARS="standard,pudim": nur diese Autos (Material bleibt).
    only = [c for c in os.environ.get("BF_CARS", "").split(",") if c]
    if only:
        parent = unreal.load_asset("/Game/Cars/M_CarPBR")
        if parent is None:
            raise RuntimeError("Cars: M_CarPBR fehlt, erst alle Autos importieren")
    for car in only or sorted(os.listdir(ROOT)):
        src = os.path.join(ROOT, car)
        dest = f"/Game/Cars/Pack/{car}"
        if unreal.EditorAssetLibrary.does_directory_exist(dest):
            unreal.EditorAssetLibrary.delete_directory(dest)
            disk = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()), "Cars", "Pack", car)
            left = [f for f in os.listdir(disk) if f.endswith(".uasset")] if os.path.isdir(disk) else []
            if left:
                raise RuntimeError(f"Cars: {car} gesperrt (laeuft das Spiel noch?): {left}")
        instances = {}
        orm = import_texture(src, dest, f"T_{car}_orm", "mask")
        nrm = import_texture(src, dest, f"T_{car}_n", "normal")
        for team in ("blue", "orange"):
            tex_name = f"T_{car}_{team}"
            tex = import_texture(src, dest, tex_name, "color")
            if parent is None:
                parent = create_material({"color": tex, "mask": orm, "normal": nrm})
            mi = tools.create_asset(f"MI_{car}_{team}", dest, unreal.MaterialInstanceConstant,
                                    unreal.MaterialInstanceConstantFactoryNew())
            mel.set_material_instance_parent(mi, parent)
            mel.set_material_instance_texture_parameter_value(mi, "Tex", tex)
            mel.set_material_instance_texture_parameter_value(mi, "ORM", orm)
            mel.set_material_instance_texture_parameter_value(mi, "Normal", nrm)
            if car in BODY_GLOW:
                mel.set_material_instance_scalar_parameter_value(mi, "BodyGlow", BODY_GLOW[car])
            unreal.EditorAssetLibrary.save_loaded_asset(mi)
            instances[team] = mi
        for part in PARTS:
            name = f"SM_{car}_{part}"
            import_file(os.path.join(src, name + ".glb"), dest, name)
            mesh, path = find_mesh(dest, name)
            if mesh is None:
                raise RuntimeError(f"Cars: Mesh fehlt {name}: {unreal.EditorAssetLibrary.list_assets(dest)}")
            if path != f"{dest}/{name}":
                if not unreal.EditorAssetLibrary.rename_asset(path, f"{dest}/{name}"):
                    raise RuntimeError(f"Cars: Umbenennen fehlgeschlagen {path}")
                mesh = unreal.load_asset(f"{dest}/{name}")
            if car in BODY_GLOW:  # Eigene Modelle: Nanite vereinfacht kleine Lampen zu Dreiecken
                nanite = mesh.get_editor_property("nanite_settings")
                nanite.set_editor_property("enabled", False)
                mesh.set_editor_property("nanite_settings", nanite)
            mesh.set_material(0, instances["blue"])
            unreal.EditorAssetLibrary.save_loaded_asset(mesh)
            box = mesh.get_bounding_box()
            unreal.log(f"CARS {name} min=({box.min.x:.1f},{box.min.y:.1f},{box.min.z:.1f}) "
                       f"max=({box.max.x:.1f},{box.max.y:.1f},{box.max.z:.1f}) slots={len(mesh.static_materials)}")
    unreal.log("CARS OK")


try:
    main()
except Exception as exc:
    unreal.log_error(f"CARS FEHLER: {exc}")
    raise
