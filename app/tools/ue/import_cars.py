r"""Waehlbare Autos importieren (Quelle: tools/art/convert_cars.py).

  UnrealEditor-Cmd.exe "<uproject>" -run=pythonscript -script="<abs>\import_cars.py" -unattended -nopause -nosplash

Ziele je Auto unter /Game/Cars/Pack/<id>/: SM_<id>_{body,wheel_*},
T_<id>_{blue,orange}, MI_<id>_{blue,orange} (Parent /Game/Cars/M_CarStylized).
"""
import os

import unreal

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "art", "out", "cars"))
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


def main():
    parent = unreal.load_asset("/Game/Cars/M_CarStylized")
    if parent is None:
        raise RuntimeError("Cars: /Game/Cars/M_CarStylized fehlt")
    mel = unreal.MaterialEditingLibrary
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    for car in sorted(os.listdir(ROOT)):
        src = os.path.join(ROOT, car)
        dest = f"/Game/Cars/Pack/{car}"
        if unreal.EditorAssetLibrary.does_directory_exist(dest):
            unreal.EditorAssetLibrary.delete_directory(dest)
        instances = {}
        for team in ("blue", "orange"):
            tex_name = f"T_{car}_{team}"
            import_file(os.path.join(src, tex_name + ".png"), dest, tex_name)
            tex = unreal.load_asset(f"{dest}/{tex_name}")
            if tex is None:
                raise RuntimeError(f"Cars: Textur fehlt {tex_name}")
            mi = tools.create_asset(f"MI_{car}_{team}", dest, unreal.MaterialInstanceConstant,
                                    unreal.MaterialInstanceConstantFactoryNew())
            mel.set_material_instance_parent(mi, parent)
            mel.set_material_instance_texture_parameter_value(mi, "Tex", tex)
            mel.set_material_instance_scalar_parameter_value(mi, "Brightness", 3.0)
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
