"""Blender background authoring of the pilot station. Arguments: output FBX, surface masks JSON.

The front inspection photograph registers the visible trim. Each shell, grip, bolster,
and bearing has independent depth in centimetres and a finished reverse side.
"""

import json
import math
import sys
from pathlib import Path

import bpy
import numpy as np
from mathutils import Vector
from mathutils.geometry import tessellate_polygon

out, masks = map(Path, sys.argv[sys.argv.index("--") + 1 :])
bpy.ops.wm.read_factory_settings(use_empty=True)
verts, faces, texcoords, finishes, islands = [], [], [], [], []
materials = [
    "M_StationSurface",
    "M_MouldedRubber",
    "M_Composite",
    "M_Alloy",
    "M_FlightArmour",
    "M_IceLight",
    "M_AmberLight",
]
surface, rubber, carbon, alloy, enamel, blue, amber = range(len(materials))
camera = np.array([622.0, 0.0, 31.0])
angle = math.radians(9)
forward = np.array([-math.cos(angle), 0.0, -math.sin(angle)])
vertical = np.array([-math.sin(angle), 0.0, math.cos(angle)])
right = np.array([0.0, -1.0, 0.0])
focal = 560.0


def point(u, v, x):
    ray = forward + (u - 550) / focal * right + (309.375 - v) / focal * vertical
    return camera + ray * ((x - camera[0]) / ray[0])


def pixels(p):
    delta = p - camera
    return np.array(
        [
            550 + focal * (delta @ right) / (delta @ forward),
            309.375 - focal * (delta @ vertical) / (delta @ forward),
        ]
    )


def face(points, normal, mat):
    points = np.array(points)
    cross = np.cross(points[1] - points[0], points[2] - points[0])
    if np.linalg.norm(cross) < 1.0e-8:
        return
    if np.dot(cross, normal) < 0:
        points = points[::-1]
    base = len(verts)
    verts.extend(points)
    faces.append(list(range(base, base + len(points)))[::-1])
    machined = mat in (rubber, carbon, alloy, enamel)
    finishes.append(surface if machined else mat)
    uv = []
    axes = [(1, 2), (0, 2), (0, 1)][int(np.abs(cross).argmax())]
    flat = points[:, list(axes)]
    origin = flat.min(axis=0)
    density = min(8.0, 472.0 / max(1.0, float(np.ptp(flat, axis=0).max())))
    for p in points[::-1]:
        if mat == surface:
            u, v = pixels(p)
            uv.append((u / 1100, 1 - (v / 618.75) * 0.5625))
        elif machined:
            q = (p[list(axes)] - origin) * density + 18
            uv.append((((mat - 1) * 512 + q[0]) / 2048.0, 1 - (1420.0 + q[1]) / 2048.0))
        else:
            uv.append((p[axes[0]] / 18, p[axes[1]] / 18))
    texcoords.extend(uv)


def panel(outline, x, depth, bevel=0.7, skin="metal", back=carbon, back_axis=(-1, 0, 0)):
    """A shallow formed part. The chamfer terminates in an inset front surface."""
    points = np.array([point(u, v, x(u, v) if callable(x) else x) for u, v in outline])
    centre = points.mean(axis=0)
    edge = points - centre
    inner = points - edge * np.minimum(0.11, bevel / np.maximum(1.0, np.linalg.norm(edge, axis=1)))[:, None]
    axis = np.asarray(back_axis, dtype=float)
    radial = edge - np.outer(edge @ axis, axis)
    inner -= axis * min(0.55, bevel * 0.45)
    rear = points + axis * depth - radial * (0.15 if depth >= 4 else 0.05)
    shoulder = points + axis * depth * 0.52 - radial * 0.022
    islands.append((skin, outline))
    # Triangulate the actual face outline, including concave shoulder and brow notches.
    contour = [Vector((u, v, 0)) for u, v in outline]
    for tri in tessellate_polygon([contour]):
        face(inner[list(tri)], -axis, surface)
        face(rear[list(tri)], axis, back)
    for k in range(len(points)):
        j = (k + 1) % len(points)
        normal = 0.5 * (edge[k] + edge[j])
        face([inner[k], inner[j], points[j], points[k]], -axis, surface)
        face([points[k], points[j], shoulder[j], shoulder[k]], normal, back)
        face([shoulder[k], shoulder[j], rear[j], rear[k]], normal, back)


def rod(a, b, radius, mat, end_radius=None, sides=12):
    a, b = np.array(a), np.array(b)
    axis = b - a
    axis = axis / np.linalg.norm(axis)
    u = np.cross(axis, [0, 1, 0] if abs(axis[1]) < 0.8 else [0, 0, 1])
    u /= np.linalg.norm(u)
    v = np.cross(axis, u)
    ring = [u * math.cos(i * math.tau / sides) + v * math.sin(i * math.tau / sides) for i in range(sides)]
    far = end_radius if end_radius is not None else radius
    for i, n in enumerate(ring):
        m = ring[(i + 1) % sides]
        face([a + radius * n, a + radius * m, b + far * m, b + far * n], n + m, mat)
    face([a + radius * n for n in ring], -axis, mat)
    face([b + far * n for n in ring], axis, mat)


def reflected(path, side):
    return [(550 + side * (u - 550), v) for u, v in path]


def spar(a, b, w, h):
    """Closed rectangular canopy extrusion with chamfered corners and a bonded silver lip."""
    a, b = np.array(a, dtype=float), np.array(b, dtype=float)
    axis = (b - a) / np.linalg.norm(b - a)
    u = np.cross(axis, [0, 0, 1])
    u /= np.linalg.norm(u)
    v = np.cross(axis, u)
    section = [(-0.72, -1), (0.72, -1), (1, -0.68), (1, 0.68), (0.72, 1), (-0.72, 1), (-1, 0.68), (-1, -0.68)]
    loop = [w * 0.5 * x * u + h * 0.5 * y * v for x, y in section]
    for k, n in enumerate(loop):
        m = loop[(k + 1) % 8]
        face([a + n, a + m, b + m, b + n], n + m, alloy if k == 5 else carbon)
    face([a + n for n in loop], -axis, enamel)
    face([b + n for n in loop], axis, enamel)


# Back shell, head restraint, divided shoulder pads and perforated lumbar cushion.
panel(
    [
        (487, 109),
        (512, 92),
        (584, 92),
        (615, 109),
        (628, 210),
        (646, 379),
        (630, 416),
        (471, 416),
        (451, 379),
        (472, 211),
    ],
    lambda u, v: 478 + 0.045 * v,
    5.0,
    1.6,
    "polymer",
)
panel(
    [(511, 39), (530, 15), (571, 15), (590, 38), (594, 77), (585, 101), (516, 102), (506, 85)],
    482,
    8,
    1.1,
    "leather",
)
panel([(532, 43), (542, 34), (559, 34), (570, 46), (570, 89), (534, 91)], 483.4, 2, 0.4, "leather")
panel(
    [(495, 185), (605, 185), (618, 314), (614, 375), (595, 397), (503, 397), (484, 371)],
    lambda u, v: 482 + 0.055 * v,
    4,
    0.55,
    "leather",
)
panel(
    [(521, 317), (531, 309), (569, 309), (580, 320), (583, 381), (573, 404), (527, 404), (517, 382)],
    lambda u, v: 487 + 0.052 * v,
    3,
    0.8,
    "leather",
)
for side in (-1, 1):

    def part(path, x, depth, bevel=0.7, skin="metal", back=carbon, back_axis=(-1, 0, 0)):
        panel(reflected(path, side), x, depth, bevel, skin, back, back_axis)

    part([(475, 91), (484, 86), (503, 87), (520, 107), (515, 151), (476, 153)], 484, 6, 0.7)
    part([(477, 119), (509, 105), (549, 106), (549, 187), (526, 187), (478, 178)], 490, 4, 0.9, "leather")
    part(
        [(478, 182), (502, 183), (507, 218), (500, 309), (493, 380), (465, 395), (455, 383)],
        lambda u, v: 485 + 0.064 * v,
        7,
        1.0,
        "leather",
    )
    part(
        [(456, 389), (493, 378), (518, 377), (517, 406), (483, 454), (445, 472), (430, 454)],
        lambda u, v: 507 + 0.24 * (v - 380),
        5,
        1,
        "leather",
    )
    # Silver facet inside the structural hoop; the negative space behind it stays open.
    part(
        [
            (372, -12),
            (467, -12),
            (454, 22),
            (373, 170),
            (371, 209),
            (384, 291),
            (405, 321),
            (458, 374),
            (438, 406),
            (408, 392),
            (347, 320),
            (329, 264),
            (318, 181),
            (330, 116),
        ],
        424,
        7,
        1.1,
        "metal",
        enamel,
    )
    part(
        [
            (461, -8),
            (477, -8),
            (460, 31),
            (380, 178),
            (379, 210),
            (391, 282),
            (409, 311),
            (459, 368),
            (445, 386),
            (386, 321),
            (368, 292),
            (353, 207),
            (356, 169),
        ],
        426,
        4,
        0.55,
    )
    # Seat carriage and longitudinal sill. The fore ends continue to the instrument pedestals.
    part(
        [(-40, 249), (234, 196), (343, 191), (351, 206), (348, 233), (259, 252), (-30, 327)],
        lambda u, v: 480 + max(0, 355 - min(u, 1100 - u)) * 0.26,
        5,
        0.8,
        "metal",
        back_axis=(0, 0, -1),
    )
    part(
        [
            (31, 572),
            (89, 480),
            (211, 353),
            (260, 328),
            (305, 333),
            (303, 352),
            (246, 395),
            (173, 480),
            (112, 550),
            (45, 608),
        ],
        lambda u, v: 526 + 0.18 * (v - 331),
        6,
        1,
    )
    part(
        [(153, 617), (209, 527), (300, 447), (333, 438), (327, 485), (253, 570), (208, 619)],
        lambda u, v: 530 + 0.16 * (v - 440),
        4,
        0.65,
    )
    # Gimbal riser, collar, flexible boot, angled stem, red trigger and separate thumb cap.
    part(
        [
            (282, 477),
            (308, 409),
            (323, 397),
            (365, 395),
            (384, 406),
            (391, 432),
            (376, 487),
            (351, 522),
            (290, 501),
        ],
        lambda u, v: 543 + 0.095 * (v - 398),
        8,
        0.9,
    )
    part(
        [(302, 466), (317, 418), (328, 411), (362, 410), (373, 421), (359, 466), (346, 493)],
        550,
        4,
        0.5,
        "polymer",
    )
    part([(319, 398), (323, 385), (336, 379), (362, 382), (372, 392), (367, 403), (337, 412)], 547, 5, 0.35)
    part([(310, 363), (315, 356), (357, 350), (374, 358), (375, 368), (360, 380), (323, 380)], 547.5, 4, 0.35)
    part(
        [(327, 279), (348, 273), (361, 290), (353, 325), (350, 359), (339, 368), (331, 362), (335, 325)],
        lambda u, v: 550 - (v - 280) * 0.045,
        4.8,
        0.55,
        "polymer",
        rubber,
    )
    part([(327, 288), (336, 289), (341, 300), (338, 322), (331, 318)], 551.2, 2, 0.35)
    part(
        [
            (296, 263),
            (307, 252),
            (324, 248),
            (346, 245),
            (360, 249),
            (368, 258),
            (370, 277),
            (359, 289),
            (333, 296),
            (309, 293),
            (297, 284),
        ],
        552.8,
        6.2,
        0.85,
    )
    part(
        [(300, 264), (316, 256), (340, 251), (352, 252), (359, 258), (350, 267), (317, 273), (302, 270)],
        554.3,
        2.3,
        0.4,
    )
    part(
        [
            (370, 486),
            (384, 477),
            (405, 485),
            (466, 514),
            (493, 522),
            (502, 553),
            (491, 576),
            (464, 569),
            (400, 541),
            (355, 520),
        ],
        lambda u, v: 548 + 0.16 * (v - 487),
        5,
        0.65,
    )
    # Ribbed curved safety handle beside the pan.
    path = [(383, 427), (402, 435), (451, 450), (469, 463), (471, 485), (466, 509)]
    pts = [point(*reflected([(u, v)], side)[0], 548 + 0.15 * (v - 427)) for u, v in path]
    for a, b in zip(pts, pts[1:]):
        rod(a, b, 1.45, alloy)
        for t in (0.17, 0.47, 0.77):
            rod(a * (1 - t) + b * t, a * (1 - t - 0.03) + b * (t + 0.03), 1.49, rubber)
    # Functional viewing volume lies between these canopy longerons and instrument posts.
    s = side
    for a, b, r in [
        ((489, s * 77, 99), (566, s * 68, 94), 2.9),
        ((566, s * 68, 94), (639, s * 51, 69), 2.8),
        ((639, s * 51, 69), (678, s * 42, 44), 2.35),
        ((678, s * 42, 44), (638, s * 45, 4), 2.2),
        ((638, s * 45, 4), (581, s * 40, -36), 2.0),
        ((499, s * 81, 22), (609, s * 70, 18), 2.7),
    ]:
        rod(a, b, r, carbon, sides=8)
    rod((638, s * 45, 3), (639, s * 45, 6), 1.15, blue)
    for x in (486, 503, 521, 537):
        rod((x, s * 27, -61), (x + 10, s * 27, -61), 1.7, alloy)
    for z in (-31, -14, 4, 21, 38):
        rod((479, s * 18, z), (476, s * 18, z + 10), 1.35, alloy)

    # Formed sill pan and closed side trims below the glass on either side of the chair.
    def sideface(poly, normal, material):
        face([(x, s * y, z) for x, y, z in poly], normal, material)

    sideface(
        [(465, 71, 25), (543, 80, 25), (606, 68, 16), (605, 73, -54), (547, 81, -76), (465, 71, -71)],
        (0, -s, 0),
        carbon,
    )
    sideface(
        [(465, 71, 25), (542, 80, 25), (606, 68, 16), (602, 73, 24), (543, 86, 33), (465, 79, 34)],
        (0, 0, 1),
        enamel,
    )
    sideface(
        [(466, 71, -70), (546, 81, -75), (605, 73, -55), (583, 52, -67), (468, 47, -82)], (0, 0, 1), carbon
    )
    for x in (481, 519, 555, 582):
        rod((x, s * 71, -41), (x + 15, s * 73, -34), 1.1, enamel)
    # Backshell, a replaceable ribbed side bolster, and two palm-side switch housings.
    sideface(
        [(483, 23, -38), (478, 22, 36), (480, 15, 63), (487, 15, 61), (498, 22, 21), (504, 26, -35)],
        (0, s, 0),
        rubber,
    )
    for z in (-19, -8, 3, 14, 25, 36):
        rod((483, s * 22, z), (496, s * 23, z - 4), 0.9, carbon)

    def hand(u, v, x):
        return point(*reflected([(u, v)], side)[0], x)

    rod(hand(333, 272, 547), hand(333, 272, 551), 3.05, rubber, 3.5)
    rod(hand(313, 265, 545.5), hand(313, 265, 546.8), 1.25, alloy)
    rod(hand(313, 265, 545.2), hand(313, 265, 545.8), 0.82, amber)
    rod(hand(347, 261, 545.1), hand(347, 261, 546), 1.07, carbon)
    # Thumb hat and stepped guard on the side visible to a seated pilot.
    rod(hand(331, 270, 543.4), hand(331, 270, 546.9), 2.35, carbon, 2.95)
    rod(hand(331, 270, 542.7), hand(331, 270, 543.9), 1.77, alloy, 1.94)
    rod(hand(331, 270, 542.3), hand(331, 270, 542.9), 1.40, rubber)
    rod(hand(353, 285, 544), hand(353, 285, 548), 0.94, enamel, 1.2)
    for k in range(4):
        v = 308 + k * 10
        rod(hand(341, v, 543), hand(341, v + 3, 543), 1.7, rubber)

panel(
    [(516, 393), (583, 393), (599, 413), (624, 449), (615, 469), (486, 469), (476, 451), (506, 410)],
    lambda u, v: 506 + 0.31 * (v - 392),
    4,
    0.85,
    "leather",
)
panel(
    [(485, 460), (617, 460), (637, 478), (648, 506), (617, 523), (489, 523), (455, 501), (465, 480)],
    lambda u, v: 531 + 0.30 * (v - 460),
    4,
    0.8,
    "leather",
)
panel([(479, 521), (498, 506), (605, 506), (620, 522), (626, 627), (474, 627)], 556, 6, 0.9)
panel([(515, 532), (527, 520), (579, 520), (591, 533), (592, 628), (508, 628)], 558, 3, 0.65)
# Floor carriage and backshell visible when walking up to the controls.
for s in (-1, 1):
    rod((472, s * 23, -91), (565, s * 23, -91), 2.6, alloy)
    rod((495, s * 19, -90), (527, s * 23, -27), 3.6, carbon)
    rod((539, s * 22, -87), (509, s * 21, -37), 2.8, alloy)
    # The gimbal pedestal terminates under its bearing, with a closed skirt at the floor.
    top = point(550 + s * (339 - 550), 403, 542.0)
    base = np.array([531.0, top[1], -62.0])
    rod(base, top, 4.4, carbon, 3.3)
    rod(base - [0, 0, 3], base, 5.1, alloy, 4.4)
    face(
        [(468, s * 22, -79), (603, s * 21, -79), (635, s * 38, -73), (605, s * 69, -64), (476, s * 67, -69)],
        (0, 0, 1),
        carbon,
    )
    face(
        [(469, 0, -80), (469, s * 24, -80), (600, s * 24, -80), (627, s * 18, -66), (627, 0, -65)],
        (0, 0, 1),
        rubber,
    )
    for x in (575, 582, 589, 596):
        rod((x, s * 26, -76), (x + 2, s * 36, -75), 0.6, alloy, sides=8)
    # Padded rear jambs are part of the pilot hoop. The centre stays open to the aisle.
    face(
        [
            (417, s * 43, -60),
            (417, s * 58, 34),
            (419, s * 66, 102),
            (421, s * 73, 80),
            (423, s * 76, 1),
            (422, s * 62, -77),
        ],
        (1, 0, 0),
        carbon,
    )
    # Two windshield uprights and their lower return arms carry the forward glass.
    for a, b, w, h in [
        ((521, s * 17, 96), (554, s * 16, 86), 3.8, 4.4),
        ((554, s * 16, 86), (600, s * 19, 74), 3.8, 4.4),
        ((600, s * 19, 74), (700, s * 21, 16), 3.5, 4.0),
        ((700, s * 21, 16), (626, s * 23, -15), 3.4, 4.0),
        ((626, s * 23, -15), (585, s * 27, -38), 3.0, 3.8),
        ((554, s * 16, 86), (554, s * 64, 89), 3.1, 3.4),
        ((600, s * 19, 74), (600, s * 86, 77), 3.5, 3.8),
        ((700, s * 21, 16), (671, s * 66, 22), 3.0, 3.2),
    ]:
        spar(a, b, w, h)
    rod((696, s * 21, 17), (699, s * 21, 17), 1.65, carbon, sides=12)
    rod((695.6, s * 21, 17), (696.2, s * 21, 17), 1.0, blue, sides=12)
    for x, z in [(553, 85), (598, 74), (626, -14)]:
        rod((x, s * 19, z), (x, s * 21, z), 0.64, alloy, sides=8)
spar((554, -16, 86), (554, 16, 86), 3.1, 3.4)
spar((600, -19, 74), (600, 19, 74), 3.5, 3.8)
rod((478, 0, -53), (478, 0, 52), 8.5, carbon, 6, sides=8)
# Two stamped rear plates keep the empty cabin credible from over the shoulder.
for side in (-1, 1):
    face(
        [(474, side * 2, -35), (474, side * 19, -32), (469, side * 18, 21), (469, side * 2, 30)],
        (-1, 0, 0),
        enamel,
    )
    face(
        [
            (470, side * 2, 32),
            (470, side * 17, 24),
            (471, side * 18, 47),
            (473, side * 13, 60),
            (473, side * 2, 61),
        ],
        (-1, 0, 0),
        rubber,
    )
    for z in (-19, 22, 52):
        rod((468.8, side * 12, z), (470.3, side * 12, z), 0.78, alloy)

mesh = bpy.data.meshes.new("Pilot station")
mesh.from_pydata([(x * 0.01, -y * 0.01, z * 0.01) for x, y, z in verts], [], faces)
mesh.update()
obj = bpy.data.objects.new("SM_PilotStation", mesh)
bpy.context.collection.objects.link(obj)
for name in materials:
    mesh.materials.append(bpy.data.materials.new(name))
mesh.polygons.foreach_set("material_index", finishes)
mesh.uv_layers.new(name="Formed trim").data.foreach_set("uv", np.float32(texcoords).ravel())
mesh.calc_loop_triangles()
# Write triangles with a well-defined UV tangent on the narrow bevel returns as well.
tris = [t for t in mesh.loop_triangles if t.area > 1.0e-10]
tri_mesh = bpy.data.meshes.new("Pilot station formed panels")
tri_mesh.from_pydata([v.co for v in mesh.vertices], [], [list(t.vertices) for t in tris])
for m in mesh.materials:
    tri_mesh.materials.append(m)
tri_mesh.polygons.foreach_set("material_index", [mesh.polygons[t.polygon_index].material_index for t in tris])
tri_uv = []
source_uv = mesh.uv_layers.active.data
for t in tris:
    uv = np.array([source_uv[i].uv[:] for i in t.loops])
    du, dv = uv[1] - uv[0], uv[2] - uv[0]
    if abs(du[0] * dv[1] - du[1] * dv[0]) < 2.0e-8:
        # These sub-texel lateral faces have no distinct marking to preserve.
        c = uv.mean(axis=0)
        uv = c + np.array([[0, 0], [1.6 / 2048, 0], [0, 1.6 / 2048]])
    tri_uv.extend(uv)
tri_mesh.uv_layers.new(name="Formed trim").data.foreach_set("uv", np.float32(tri_uv).ravel())
tri_mesh.update()
obj.data = tri_mesh
bpy.ops.export_scene.fbx(
    filepath=str(out.resolve()),
    axis_forward="-Y",
    axis_up="Z",
    bake_anim=False,
    mesh_smooth_type="FACE",
    use_triangles=True,
    use_tspace=True,
)
masks.write_text(json.dumps(islands))
