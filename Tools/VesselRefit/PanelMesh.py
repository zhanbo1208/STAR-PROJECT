"""Hard-surface sections in ship centimetres and traced plates in registered plan pixels."""

import numpy as np


def build_panels(cameras, uv_for, profiles):
    ox, oy, scale, dist, roll = cameras[2]

    def plan(u, v, h, side=-1):
        # Undo the plan camera perspective at the height of each physical panel.
        u, v = u - ox, v - oy
        x = -((u * np.cos(roll) + v * np.sin(roll)) / scale) * (1 - h / dist)
        y = abs((-u * np.sin(roll) + v * np.cos(roll)) / scale) * (1 - h / dist)
        return np.array([x, side * y, h])

    class Mesh:
        def __init__(self):
            self.vertices = []
            self.faces = []
            self.uv = []

        def face(self, points, out, view=None):
            p = np.asarray(points, float)
            normal = np.cross(p[1] - p[0], p[2] - p[0])
            if np.linalg.norm(normal) < 1.0e-5:
                return
            if normal @ out < 0:
                p = p[::-1]
                normal = -normal
            if view is None:
                x, y, z = normal
                view = (2, 3, 4, 5, 6)[np.argmax([z, abs(y) * 0.82, x * 0.67, -x * 0.67, -z])]
            # Triangulate from a boundary vertex. Plan outlines here are convex.
            i = len(self.vertices)
            self.vertices.extend(p)
            for k in range(1, len(p) - 1):
                tri = [i, i + k, i + k + 1]
                self.faces.append(tri)
                self.uv.append(uv_for(p[[0, k, k + 1]], view))

        def plate(self, top, thickness, bevel=3.0, topview=2):
            top = np.array(top)
            centre = top.mean(0)
            offset = top[:, :2] - centre[:2]
            inset = offset * min(0.08, bevel / max(1.0, np.mean(np.linalg.norm(offset, axis=1))))
            shoulder = top.copy()
            shoulder[:, :2] -= inset
            shoulder[:, 2] += bevel * 0.48
            base = top.copy()
            base[:, 2] -= thickness
            self.face(shoulder, [0, 0, 1], topview)
            self.face(base, [0, 0, -1], 6)
            for i in range(len(top)):
                j = (i + 1) % len(top)
                out = (top[i] + top[j]) * 0.5 - centre
                out[2] = 0.0
                self.face([top[i], top[j], shoulder[j], shoulder[i]], out + [0, 0, 5], topview)
                self.face([base[i], base[j], top[j], top[i]], out)

        def arrays(self):
            return dict(
                vertices=np.float32(self.vertices), faces=np.int32(self.faces), uv=np.float32(self.uv)
            )

    hull = Mesh()
    # Chine, sill, sloping shoulder and narrow roof run continuously down the pressure hull.
    # The forward pressure glazing and round vestibule are supplied by the native interior.
    stations = [
        # X, half breadth, keel, chine, sill, shoulder, ridge
        (948, 57, -52, -45, -39, -27, -24),
        (838, 83, -81, -61, -30, -3, 0),
        (565, 144, -142, -90, 28, 130, 150),
        (351, 154, -155, -102, 68, 132, 152),
        (95, 176, -159, -106, 70, 149, 167),
        (-120, 203, -170, -101, 73, 155, 174),
        (-326, 213, -184, -93, 66, 144, 162),
        (-554, 196, -163, -72, 61, 115, 138),
        (-699, 149, -116, -43, 53, 91, 101),
        (-735, 101, -54, -29, 46, 66, 77),
    ]

    def halfrow(q, s):
        x, w, keel, chine, sill, shoulder, ridge = q
        return np.array(
            [
                (x, 0, keel),
                (x, s * w * 0.69, keel + 7),
                (x, s * w * 0.95, chine),
                (x, s * w, sill),
                (x, s * w * 0.67, shoulder),
                (x, s * w * 0.34, ridge),
                (x, 0, ridge + 1.5),
            ]
        )

    for sign in (-1, 1):
        rows = [halfrow(st, sign) for st in stations]
        for i, (first, last) in enumerate(zip(rows, rows[1:])):
            for k in range(6):
                if i < 3 and k >= 3:
                    continue
                if i == 3 and sign < 0 and k in (1, 2, 3, 4):
                    continue
                quad = [first[k], last[k], last[k + 1], first[k + 1]]
                out = np.array(
                    [0, sign if k in (1, 2, 3, 4) else 0, -1 if k < 2 else 0 if k == 2 else 1]
                )
                hull.face(quad, out, 6 if k == 0 else 3 if k in (1, 2) else 2)
        hull.face(rows[-1], [-1, 0, 0], 5)
        hull.face(rows[0][:4], [1, 0, 0], 4)

    # Joined stern longerons, open fork and chamfered transom, with daylight through each boom.
    def plate(mesh, coords, z, thick, sign, bevel=3.0):
        mesh.plate([plan(u, v, z(u, v) if callable(z) else z, sign) for u, v in coords], thick, bevel)

    for sign in (-1, 1):
        for outline, ztop, depth in [
            ([(529, 204), (551, 205), (669, 234), (674, 243), (651, 243), (551, 218)], 77, 41),
            ([(528, 206), (553, 216), (577, 232), (563, 239), (541, 230), (514, 219)], 83, 46),
            ([(553, 222), (574, 232), (655, 246), (655, 252), (559, 245), (539, 237)], 59, 43),
            ([(648, 238), (673, 233), (678, 249), (668, 257), (647, 251)], 73, 46),
            ([(553, 245), (663, 246), (682, 252), (683, 261), (563, 263), (539, 257)], 67, 74),
            ([(659, 250), (680, 248), (691, 257), (686, 266), (662, 264), (650, 258)], 81, 39),
            ([(669, 258), (686, 257), (689, 286.8), (679, 286.8), (675, 276)], 40, 74),
            ([(543, 227), (557, 224), (592, 234), (583, 237), (552, 235)], 88, 10),
        ]:
            plate(hull, outline, ztop, depth, sign)
        # High cheek shield clears the standing pilot and leaves the pressure collar uncovered.
        plate(
            hull,
            [(397, 237), (434, 211), (461, 195), (483, 197), (526, 230), (506, 243), (438, 249)],
            lambda u, v: 140.0 + (249 - v) * 0.70,
            20,
            sign,
            5.0,
        )
        plate(
            hull,
            [(425, 235), (447, 216), (467, 204), (484, 208), (511, 227), (497, 236), (445, 243)],
            lambda u, v: 145.0 + (249 - v) * 0.70,
            5,
            sign,
        )
        plate(
            hull,
            [(445, 232), (459, 218), (472, 213), (483, 216), (487, 222), (471, 230)],
            174,
            5,
            sign,
            1.0,
        )
    for sign in (-1, 1):
        # Engine shoulder and dual recessed nozzle cassettes. The open stern bridge
        # remains visible behind the exhaust housings from above and below.
        plate(
            hull,
            [(521, 224), (541, 213), (572, 216), (626, 231), (619, 235), (552, 226), (530, 232)],
            lambda u, v: 124.0 - 0.39 * (u - 525),
            37,
            sign,
        )
        for y in (52, 108):
            C = np.array([-713.0, sign * y, 10.0])
            outline = np.array(
                [[-22, -41], [22, -41], [28, -30], [28, 31], [18, 40], [-19, 40], [-28, 30], [-28, -30]]
            )
            frame = np.array([C + [0, sign * u, z] for u, z in outline])
            mouth = np.array([C + [8, sign * u * 0.72, z * 0.72] for u, z in outline])
            for k in range(8):
                j = (k + 1) % 8
                hull.face([frame[k], frame[j], mouth[j], mouth[k]], [-1, 0, 0], 5)
            hull.face(mouth, [-1, 0, 0], 5)
        # The pilot's rear pressure bulkhead is visible through the forward glass.
        # Brackets, cable slots and insulation remain behind the seated eye.
        for z in (-42.0, 12.0, 71.0, 116.0):
            panel = np.array(
                [
                    [99, sign * 13, z],
                    [99, sign * 63, z],
                    [99, sign * 70, z + 7],
                    [99, sign * 66, z + 23],
                    [99, sign * 11, z + 23],
                ]
            )
            hull.face(panel, [1, 0, 0], 4)
        for y in (31.0, 66.0):
            hull.face(
                [
                    [101, sign * (y - 2), -61],
                    [101, sign * (y + 2), -61],
                    [101, sign * (y + 2), 124],
                    [101, sign * (y - 2), 124],
                ],
                [1, 0, 0],
                4,
            )
    # Longitudinal raised dorsal cassette, grille bays and belly heat shield.
    for sign in (-1, 1):
        plate(
            hull,
            [(400, 285.6), (418, 273), (484, 267), (548, 270), (556, 280), (553, 285.6)],
            lambda u, v: 173.0 + 0.07 * (u - 418),
            12,
            sign,
        )
        plate(hull, [(552, 285.6), (556, 267), (592, 268), (629, 275), (634, 285.6)], 132, 13, sign)
        for i in range(4):
            u = 417 + i * 23.0
            plate(
                hull,
                [(u, 283.5), (u + 1, 277), (u + 17, 275), (u + 19, 283.5)],
                177.0 + i * 1.9,
                3,
                sign,
                1.0,
            )
    # The gold ventral skid plate visible on the underside is a raised solid fairing.
    for sign in (-1, 1):
        plate(hull, [(357, 285.6), (380, 271), (437, 266), (507, 271), (510, 285.6)], -153, 15, sign)

    # Flush side glazing frames, crown panels and the paired bow rails visible from
    # the three-quarter view. Keep the centre windshield open in front of the eye.
    for sign in (-1, 1):

        def P(x, y, z):
            return [x, sign * y, z]

        def skin(points, n, view):
            hull.face([P(*pt) for pt in points], n, view)

        skin(
            [(354, 11, 142), (354, 86, 142), (422, 83, 132), (563, 55, 108), (557, 12, 109)],
            [0, 0, 1],
            2,
        )
        skin([(570, 16, 106), (570, 59, 106), (617, 53, 87), (633, 28, 81)], [0, 0, 1], 2)
        skin([(625, 19, 85), (630, 34, 83), (680, 30, 65), (679, 17, 65)], [0, 0, 1], 2)
        skin(
            [(563, 91, 104), (610, 84, 87), (713, 74, 45), (731, 72, 36), (704, 80, 38), (598, 98, 77)],
            [0, sign, 1],
            3,
        )
        skin(
            [
                (352, 151, 65),
                (450, 145, 51),
                (556, 136, 30),
                (600, 127, 19),
                (591, 128, 10),
                (450, 148, 39),
                (353, 154, 52),
            ],
            [0, sign, 1],
            3,
        )
        skin(
            [(841, 48, -1), (913, 29, -19), (942, 20, -27), (940, 8, -24), (908, 17, -16), (844, 37, 1)],
            [0, 0, 1],
            2,
        )
        # Narrow raised belly fairings collect the fore rails into the gold lower prow.
        skin(
            [
                (915, 29, -55),
                (852, 54, -85),
                (693, 88, -128),
                (615, 75, -145),
                (703, 38, -134),
                (865, 18, -88),
            ],
            [0, sign, -1],
            6,
        )
        # Gear doors and spaced service ribs frame the lower hull rather than flattening it.
        for x, z in [
            (439, -145),
            (329, -156),
            (219, -163),
            (109, -170),
            (-1, -173),
            (-111, -177),
            (-221, -181),
        ]:
            skin(
                [(x, 47, z + 3), (x, 86, z + 5), (x - 54, 92, z + 2), (x - 65, 50, z - 2)], [0, 0, -1], 6
            )
    # Separate hard chine pods carry the engine trunk, lower damping strut and fore
    # fairing. Split the port fore fairing at actual panel joints to clear the stairs.
    port_skin = Mesh()

    def pod_ring(x, inner, outer, z0, z1, sign):
        width = outer - inner
        h = z1 - z0
        return np.array(
            [
                (x, sign * y, z)
                for y, z in [
                    (inner, z0 + 0.18 * h),
                    (inner + 0.16 * width, z0),
                    (inner + 0.67 * width, z0 + 0.06 * h),
                    (outer, z0 + 0.30 * h),
                    (outer, z0 + 0.65 * h),
                    (inner + 0.77 * width, z1 - 0.08 * h),
                    (inner + 0.34 * width, z1),
                    (inner, z1 - 0.12 * h),
                ]
            ]
        )

    pod_rows = [
        (-946, 118, 144, -35, 55),
        (-900, 108, 183, -97, 69),
        (-830, 116, 191, -115, 72),
        (-710, 129, 200, -125, 68),
        (-556, 130, 220, -143, 74),
        (-398, 135, 263, -138, 105),
        (-238, 141, 308, -125, 133),
        (-77, 142, 351, -118, 141),
        (82, 144, 345, -111, 145),
        (95, 145, 341, -110, 143),
        (210, 148, 316, -109, 127),
        (349, 148, 220, -105, 107),
        (416, 142, 195, -101, 81),
        (550, 135, 152, -88, 37),
    ]
    for sign in (-1, 1):
        rings = [pod_ring(*r, sign) for r in pod_rows]
        for i, (r, t) in enumerate(zip(rings, rings[1:])):
            moving = sign < 0 and 95 <= pod_rows[i][0] < 349
            group = port_skin if moving else hull
            # Outer fairing has an open inboard face against the pressure collar.
            for k in range(7 if moving else 8):
                j = (k + 1) % 8
                if not moving and sign < 0 and 82 <= pod_rows[i][0] < 95 and k == 7:
                    continue
                mid = (r[k] + r[j]) * 0.5 - r.mean(0)
                chart = 2 if k in (4, 5, 6) else 6 if k in (0, 1) else 3
                if 95 <= pod_rows[i][0] < 349 and k in (2, 3, 4):
                    chart = 9
                # The inward taper exposes the chamfered forward faces head-on.
                # Keep the painted side insert continuous on the flat flank.
                if pod_rows[i][0] >= 210 and k in (2, 4, 5):
                    chart = 4
                group.face([r[k], t[k], t[j], r[j]], mid, chart)
            if moving and pod_rows[i][0] == 95:
                group.face(r, [-1, 0, 0], 3)
            if moving and pod_rows[i + 1][0] == 349:
                group.face(t, [1, 0, 0], 3)
        hull.face(rings[0], [-1, 0, 0], 5)
        hull.face(rings[-1], [1, 0, 0], 4)
    # Three formed faces collect the lower nose into the gold ventral intake.
    hull.face([[579, -44, -141], [579, 44, -141], [551, 26, -118], [551, -26, -118]], [1, 0, -1], 4)
    for sign in (-1, 1):
        hull.face(
            [
                [579, sign * 44, -141],
                [551, sign * 26, -118],
                [511, sign * 33, -121],
                [522, sign * 56, -145],
            ],
            [0, sign, -1],
            4,
        )
    pieces = {"Backbone": hull.arrays(), "PortFairing": port_skin.arrays()}
    for sign, name in [(-1, "Port"), (1, "Starboard")]:
        for upper, level in [(True, "Upper"), (False, "Lower")]:
            wing = Mesh()
            spans = (
                [
                    199,
                    221,
                    255,
                    293,
                    327,
                    360,
                    397,
                    436,
                    480,
                    548,
                    633,
                    720,
                    816,
                    917,
                    1000,
                    1050,
                    1090,
                    1110,
                ]
                if upper
                else [199, 232, 267, 305, 347, 393, 450, 529, 617, 710, 776, 802, 823]
            )
            rings = []
            for span in spans:
                row = profiles.span(span, upper)
                if row is not None:
                    row[:, 1] *= -sign
                    rings.append(row)
            if upper:
                # At an overlap the lower blade appears in the upper plan silhouette.
                # Trace the exposed upper trailing edge to keep the outer foil a straight taper.
                rings = [r for r in rings if abs(r[0, 1]) <= 397.0]
                plan_rows = [
                    (196, 482, 543),
                    (187, 490, 552),
                    (175, 505, 564),
                    (160, 522, 579),
                    (139, 547, 600),
                    (117, 573, 622),
                    (93, 602, 646),
                    (67, 633, 672),
                    (44, 660, 695),
                    (31, 676, 708),
                    (19, 692, 720),
                    (13, 700, 724),
                    (11, 711, 722),
                ]
                for v, lead, trail in plan_rows:
                    a = (oy - v) / scale
                    z = (119.0 + 0.223 * a) / (1.0 + 0.223 * a / dist)
                    L = plan(lead, v, z, sign)
                    R = plan(trail, v, z, sign)
                    depth = np.interp(v, [11, 15, 24, 60, 117, 160, 196], [2, 9, 18, 27, 37, 43, 48])
                    edge = R - L
                    row = [
                        L + u * edge + [0, 0, -d * depth]
                        for u, d in [
                            (0, 0.4),
                            (0.09, 0.12),
                            (0.49, 0.0),
                            (0.83, 0.06),
                            (1, 0.32),
                            (1, 0.67),
                            (0.83, 0.94),
                            (0.4, 1.0),
                            (0.09, 0.86),
                        ]
                    ]
                    rings.append(np.array(row))
            for index, (inner, outer) in enumerate(zip(rings, rings[1:])):
                for k in range(len(inner)):
                    j = (k + 1) % len(inner)
                    normal = (
                        [0, 0, 1 if k < 4 else -1] if k not in (4, 8) else [-1 if k == 4 else 1, 0, 0]
                    )
                    q = np.array([inner[k], outer[k], outer[j], inner[j]])
                    n = np.cross(q[1] - q[0], q[2] - q[0])
                    chart = None if abs(n[2]) < 0.82 * max(abs(n[0]), abs(n[1])) else 2 if k < 4 else 6
                    if not upper and k < 4 and index >= 3:
                        chart = 1
                    wing.face(q, normal, chart)
                # Reinforced narrow leading bevel. Its surface follows the real section at both ends.
                if index > 3 and index < len(rings) - 3:
                    band = np.array(
                        [
                            inner[0] * 0.25 + inner[1] * 0.75,
                            outer[0] * 0.25 + outer[1] * 0.75,
                            outer[1],
                            inner[1],
                        ]
                    )
                    band[:, 2] += 1.1
                    wing.face(band, [0, 0, 1], 2 if upper else 1)
            wing.face(rings[0], [0, -sign, 0], 3)
            wing.face(rings[-1], [0, sign, 0], 3)
            pieces[name + level] = wing.arrays()
    return pieces
