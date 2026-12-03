"""Blender background exporter: blender -b -P ExportShell.py -- work art"""

import bpy, sys
import numpy as np
from pathlib import Path

work, art = map(Path, sys.argv[sys.argv.index("--") + 1 :])
for part in ("Backbone", "PortFairing", "PortUpper", "PortLower", "StarboardUpper", "StarboardLower"):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    data = np.load(work / (part + ".npz"))
    verts = data["vertices"].copy() * 0.01
    verts[:, 1] *= -1
    faces = data["faces"][:, ::-1]
    mesh = bpy.data.meshes.new(part)
    mesh.from_pydata(verts.tolist(), [], faces.tolist())
    mesh.update()
    obj = bpy.data.objects.new("SM_Flight" + part, mesh)
    bpy.context.collection.objects.link(obj)
    mat = bpy.data.materials.new("FlightShell")
    mesh.materials.append(mat)
    layer = mesh.uv_layers.new(name="Panel atlas")
    uv = data["uv"][:, ::-1, :].reshape(-1, 2).copy()
    uv[:, 1] = 1 - uv[:, 1]
    layer.data.foreach_set("uv", uv.ravel())
    # Flat face normals preserve the formed plate edges and wing chines.
    bpy.ops.export_scene.fbx(
        filepath=str(art / ("SM_Flight" + part + ".fbx")),
        axis_forward="-Y",
        axis_up="Z",
        bake_anim=False,
        mesh_smooth_type="FACE",
        use_triangles=True,
    )
