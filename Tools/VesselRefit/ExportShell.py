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
    for name in ("FlightShell", "M_Composite", "M_Alloy", "M_FlightArmour"):
        mesh.materials.append(bpy.data.materials.new(name))
    mesh.polygons.foreach_set("material_index", data["materials"])
    layer = mesh.uv_layers.new(name="Panel atlas")
    uv = data["uv"][:, ::-1, :].copy()
    uv[:, :, 1] = 1 - uv[:, :, 1]
    # A grazing reference view can map a bevel to a line. Keep the paint along
    # its longest edge and give its third corner one texel of transverse span.
    for chart in uv:
        edges = np.roll(chart, -1, axis=0) - chart
        i = np.linalg.norm(edges, axis=1).argmax()
        along = edges[i]
        length = np.linalg.norm(along)
        k = (i + 2) % 3
        if length < 1.0 / 8192:
            chart[:] = chart.mean(axis=0) + np.array([[0, 0], [1, 0], [0, 2]]) / 8192
        else:
            normal = np.array([-along[1], along[0]]) / length
            span = (chart[k] - chart[i]) @ normal
            if abs(span) < 1.0 / 8192:
                chart[k] += normal * (np.copysign(1.0 / 8192, span) - span)
    layer.data.foreach_set("uv", uv.ravel())
    mesh.calc_tangents(uvmap=layer.name)
    assert all(loop.tangent.length_squared > 0.5 for loop in mesh.loops), part
    # Flat face normals preserve the formed plate edges and wing chines.
    bpy.ops.export_scene.fbx(
        filepath=str(art / ("SM_Flight" + part + ".fbx")),
        axis_forward="-Y",
        axis_up="Z",
        bake_anim=False,
        mesh_smooth_type="FACE",
        use_triangles=True,
        use_tspace=True,
    )
