"""Reimport the six articulated exterior parts with collision and their registered materials."""

from pathlib import Path
import unreal as u


def import_airframe():
    folder = "/Game/Survey/Vessel"
    src = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / "ArtSource" / "Vessel"
    tools = u.AssetToolsHelpers.get_asset_tools()
    u.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")
    for part in ("Backbone", "PortFairing", "PortUpper", "PortLower", "StarboardUpper", "StarboardLower"):
        name = "SM_Flight" + part
        opt = u.FbxImportUI()
        opt.import_materials = opt.import_textures = False
        opt.static_mesh_import_data.auto_generate_collision = False
        opt.static_mesh_import_data.generate_lightmap_u_vs = False
        opt.static_mesh_import_data.normal_import_method = (
            u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS
        )
        task = u.AssetImportTask()
        task.filename = str(src / (name + ".fbx"))
        task.destination_path = folder
        task.automated = task.replace_existing = task.save = True
        task.options = opt
        tools.import_asset_tasks([task])
        mesh = u.load_asset(folder + "/" + name)
        assert mesh and task.imported_object_paths, name
        editor = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
        settings = editor.get_lod_build_settings(mesh, 0)
        settings.use_full_precision_u_vs = True
        settings.recompute_normals = settings.recompute_tangents = False
        editor.set_lod_build_settings(mesh, 0, settings)
        for i, slot in enumerate(mesh.get_editor_property("static_materials")):
            matname = str(slot.get_editor_property("imported_material_slot_name"))
            asset = "M_FlightShell" if matname in ("FlightShell", "M_FlightShell") else matname
            mat = u.load_asset(folder + "/" + asset)
            assert mat, (name, matname)
            mesh.set_material(i, mat)
        mesh.get_editor_property("body_setup").set_editor_property(
            "collision_trace_flag", u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE
        )
        assert u.EditorAssetLibrary.save_loaded_asset(mesh, False)
        u.log("Imported relief " + name)


if __name__ == "__main__":
    import_airframe()
