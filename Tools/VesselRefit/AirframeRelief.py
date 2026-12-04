"""Carve registered photographs' apertures and pockets directly into the articulated airframe.

Cut each intersected triangle in the reference camera plane. Carry interpolated UVs and
depth through the cut, so neighbouring skins and the pre-existing paint still meet.
The underside photograph shows both the open space beside the ram and two blind covers.
"""

import numpy as np
from Turntable import project

MATERIALS = ("FlightShell", "M_Composite", "M_Alloy", "M_FlightArmour")
VIEW_AXIS = {2: (0, 0, 1), 3: (0, -1, 0), 5: (-1, 0, 0), 6: (0, 0, -1)}

LOWER_SLOT = [
    (536, 184),
    (543, 178),
    (589, 145),
    (592, 144),
    (595, 148),
    (593, 152),
    (558, 186),
    (547, 192),
    (540, 190),
]
LOWER_ROOT = [
    (491, 207),
    (512, 192),
    (519, 190),
    (524, 193),
    (529, 201),
    (527, 207),
    (504, 226),
    (497, 229),
    (491, 220),
]
LOWER_TIP = [
    (603, 122),
    (615, 113),
    (628, 106),
    (644, 111),
    (647, 116),
    (644, 122),
    (620, 142),
    (614, 142),
    (603, 130),
]
SHOULDER = [(434, 226), (458, 205), (469, 198), (481, 200), (505, 220), (500, 224), (456, 225)]
TAIL_SLIT = [(581, 218), (586, 218), (660, 236), (663, 238), (652, 237), (586, 222)]
SIDE_INTAKE = [(270, 358), (301, 353), (324, 354), (357, 364), (357, 372), (319, 382), (309, 382), (278, 370)]


def cross2(a, b):
    return a[..., 0] * b[..., 1] - a[..., 1] * b[..., 0]


class Body:
    def __init__(self, data):
        self.tris = data["vertices"][data["faces"]].astype(float)
        self.uv = data["uv"].astype(float)
        self.mats = np.zeros(len(self.tris), int)
        self.added = []
        self.added_uv = []
        self.added_mat = []

    def face(self, points, mat, uv=None, facing=None):
        points = np.asarray(points)
        for k in range(1, len(points) - 1):
            p = points[[0, k, k + 1]]
            normal = np.cross(p[1] - p[0], p[2] - p[0])
            if np.linalg.norm(normal) < 0.01:
                continue
            if facing is not None and normal @ facing < 0:
                p = p[::-1]
            self.added.append(p)
            axes = [j for j in range(3) if j != np.abs(normal).argmax()]
            self.added_uv.append(uv[[0, k, k + 1]] if uv is not None else p[:, axes] / 24.0)
            self.added_mat.append(mat)

    def flush(self, keep):
        self.tris = np.concatenate([self.tris[keep], np.array(self.added).reshape(-1, 3, 3)])
        self.uv = np.concatenate([self.uv[keep], np.array(self.added_uv).reshape(-1, 3, 2)])
        self.mats = np.r_[self.mats[keep], np.array(self.added_mat, int)]
        self.added.clear()
        self.added_uv.clear()
        self.added_mat.clear()

    def strut(self, a, b, r, mat, second=None, sides=12):
        a, b = np.array(a), np.array(b)
        axis = (b - a) / np.linalg.norm(b - a)
        u = np.cross(axis, [0, 1, 0] if abs(axis[1]) < 0.85 else [0, 0, 1])
        u /= np.linalg.norm(u)
        v = np.cross(axis, u)
        t = np.arange(sides) * 2 * np.pi / sides
        ring = np.cos(t)[:, None] * u + np.sin(t)[:, None] * v
        top = a + ring * r
        bottom = b + ring * (r if second is None else second)
        for k in range(sides):
            j = (k + 1) % sides
            self.face([top[k], top[j], bottom[j], bottom[k]], mat)
        self.face(top[::-1], mat)
        self.face(bottom, mat)

    def export(self):
        self.flush(np.ones(len(self.tris), bool))
        # Two intersecting cuts can leave the same corner a fraction of a
        # millimetre apart. Stitch all neighbouring faces to the same point.
        from scipy.spatial import cKDTree
        from scipy.sparse import coo_matrix
        from scipy.sparse.csgraph import connected_components

        points, indices = np.unique(self.tris.reshape(-1, 3), axis=0, return_inverse=True)
        pairs = cKDTree(points).query_pairs(0.035, output_type="ndarray")
        graph = coo_matrix((np.ones(len(pairs)), pairs.T), shape=(len(points), len(points)))
        groups, labels = connected_components(graph, directed=False)
        centres = np.zeros((groups, 3))
        np.add.at(centres, labels, points)
        centres /= np.bincount(labels)[:, None]
        triangles = centres[labels[indices]].reshape(-1, 3, 3)
        keep = (
            np.linalg.norm(
                np.cross(triangles[:, 1] - triangles[:, 0], triangles[:, 2] - triangles[:, 0]), axis=1
            )
            > 0.01
        )
        triangles = triangles[keep]
        return dict(
            vertices=triangles.reshape(-1, 3).astype("float32"),
            faces=np.arange(triangles.size // 3, dtype="int32").reshape(-1, 3),
            uv=self.uv[keep].astype("float32"),
            materials=self.mats[keep].astype("int32"),
        )


class CutView:
    def __init__(self, body, view, cam, mirror):
        self.body, self.view, self.cam = body, view, cam
        self.flip = np.array([1.0, mirror, 1.0])
        self.axis = np.array(VIEW_AXIS[view]) * self.flip
        self.xyz = body.tris
        self.q = project((self.xyz * self.flip).reshape(-1, 3), view, cam).reshape(-1, 3, 2)
        self.w = 1.0 - (self.xyz @ self.axis) / cam[3]
        self.lo, self.hi = self.q.min(1), self.q.max(1)
        self.a = self.q[:, 1] - self.q[:, 0]
        self.b = self.q[:, 2] - self.q[:, 0]
        self.det = cross2(self.a, self.b)

    def hits(self, point):
        ids = np.flatnonzero(
            ((self.lo - 0.002 <= point) & (self.hi + 0.002 >= point)).all(1) & (abs(self.det) > 1.0e-8)
        )
        q = point - self.q[ids, 0]
        u = cross2(q, self.b[ids]) / self.det[ids]
        v = cross2(self.a[ids], q) / self.det[ids]
        weights = np.column_stack((1 - u - v, u, v))
        ok = weights.min(1) > -0.0002
        weights = weights[ok] / self.w[ids[ok]]
        weights /= weights.sum(1)[:, None]
        points = (self.xyz[ids[ok]] * weights[:, :, None]).sum(1)
        return points[np.argsort(points @ self.axis)]

    @staticmethod
    def split(poly, a, b):
        side = cross2(b - a, poly[:, :2] - a)
        if np.all(side >= -1.0e-8):
            return poly, None
        if np.all(side <= 1.0e-8):
            return None, poly
        pos, neg = [], []
        for k, d in enumerate(side):
            j = (k + 1) % len(poly)
            p = poly[k]
            if d >= -1.0e-8:
                pos.append(p)
            if d <= 1.0e-8:
                neg.append(p)
            if d * side[j] < -1.0e-14:
                intersection = p + (poly[j] - p) * (d / (d - side[j]))
                pos.append(intersection)
                neg.append(intersection)
        return np.array(pos), np.array(neg)

    def cut(self, path, depth, back=1):
        """depth=None pierces the complete part; positive depth leaves a machined floor."""
        path = np.asarray(path, dtype=float)
        if cross2(path, np.roll(path, -1, axis=0)).sum() < 0:
            path = path[::-1]
        # Paths are convex. Collinear trace points do not create a secondary boundary.
        turns = cross2(np.roll(path, -1, 0) - path, np.roll(path, -2, 0) - np.roll(path, -1, 0))
        if turns.min() < -0.1:
            from scipy.spatial import ConvexHull

            path = path[ConvexHull(path).vertices]
        edges = list(zip(path, np.roll(path, -1, axis=0)))
        marks = [[0.0, 1.0] for _ in edges]
        keep = np.ones(len(self.xyz), bool)
        ids = np.flatnonzero(
            ((self.hi >= path.min(0)) & (self.lo <= path.max(0))).all(1) & (abs(self.det) > 1.0e-8)
        )
        affected = 0
        for i in ids:
            w = self.w[i, :, None]
            poly = np.column_stack((self.q[i], 1 / w, self.xyz[i] / w, self.body.uv[i] / w))
            pieces = []
            for a, b in edges:
                poly, out = self.split(poly, a, b)
                if out is not None and len(out) >= 3:
                    pieces.append(out)
                if poly is None or len(poly) < 3:
                    break
            if (
                poly is None
                or len(poly) < 3
                or abs(cross2(poly[:, :2], np.roll(poly[:, :2], -1, axis=0)).sum()) < 1.0e-6
            ):
                continue
            q = poly[:, :2].mean(0)
            xyz = poly[:, 3:6] / poly[:, 2:3]
            if depth is not None:
                hits = self.hits(q)
                if not len(hits) or (hits[-1] - xyz.mean(0)) @ self.axis > max(3.0, depth + 2.0):
                    continue
            keep[i] = False
            affected += 1
            for piece in pieces:
                self.body.face(piece[:, 3:6] / piece[:, 2:3], self.body.mats[i], piece[:, 6:] / piece[:, 2:3])
            if depth is not None:
                self.body.face(
                    xyz - depth * self.axis, back, poly[:, 6:] / poly[:, 2:3] if back == 0 else None
                )
            for ix, (a, b) in enumerate(edges):
                edge = b - a
                length = np.linalg.norm(edge)
                for xy in poly[:, :2]:
                    if abs(cross2(edge, xy - a)) / length < 0.001:
                        marks[ix].append(float(np.clip((xy - a) @ edge / (length * length), 0, 1)))
        if not affected:
            raise ValueError(f"Cut missed the skin in view {self.view}: {path}")
        centre = path.mean(0)
        for ix, (a, b) in enumerate(edges):
            ts = np.unique(np.round(marks[ix], 6))
            previous = None
            for t in ts:
                xy = a + t * (b - a)
                h = self.hits(xy)
                if not len(h):
                    previous = None
                    continue
                top = h[-1]
                bottom = h[0] if depth is None else top - self.axis * depth
                inward = self.hits(xy + (centre - xy) * 0.032)
                raised = depth is not None and depth < 0
                lip = (inward[-1] if len(inward) else top) + self.axis * (1.65 if raised else -1.65)
                if previous is not None:
                    pt, pl, pb = previous
                    inward_normal = (lip - top) - self.axis * ((lip - top) @ self.axis)
                    self.body.face([pt, top, lip, pl], 2, facing=self.axis)
                    self.body.face(
                        [pl, lip, bottom, pb], 1, facing=-inward_normal if raised else inward_normal
                    )
                previous = (top, lip, bottom)
        self.body.flush(keep)

    def at(self, xy, offset=0):
        h = self.hits(np.array(xy))
        if not len(h):
            raise ValueError(f"No surface at {xy} in reference {self.view}")
        return h[-1] + offset * self.axis


def intake(body, cam, side):
    """Pressed intake cassette on the chin of the pod, below the boarding passage."""
    ox, oy, scale, dist, roll = cam

    def point(xy, z):
        x, y = xy
        depth = np.interp(y, [350, 365, 383], [291.0, 248.0, 176.0]) + z
        gain = scale / (1.0 - depth / dist)
        return np.array(
            [
                -((x - ox) * np.cos(roll) + (y - oy) * np.sin(roll)) / gain,
                side * depth,
                ((x - ox) * np.sin(roll) - (y - oy) * np.cos(roll)) / gain,
            ]
        )

    path = np.array(SIDE_INTAKE, float)
    centre = path.mean(0)
    outward = np.array([0.0, side, 0.0])
    loops = [
        [point(centre + (q - centre) * s, h) for q in path]
        for s, h in [(1.13, -3), (1.08, 2.5), (1.0, 3.8), (0.94, -1), (0.90, -12)]
    ]
    for i, (a, b) in enumerate(zip(loops, loops[1:])):
        for k in range(len(a)):
            j = (k + 1) % len(a)
            body.face([a[k], a[j], b[j], b[k]], (3, 2, 3, 1)[i], facing=outward)
    body.face(loops[-1], 1, facing=outward)
    for x in range(287, 345, 7):
        a = point((x, 363), -9)
        b = point((x + 4, 370), -7)
        body.strut(a, b, 1.65, 3, sides=6)
    body.flush(np.ones(len(body.tris), bool))


def sculpt(part, data, cameras):
    body = Body(data)

    def view(index, mirror):
        return CutView(body, index, cameras[index], mirror)

    if part.endswith("Lower"):
        sign = 1 if part.startswith("Starboard") else -1
        for panel, depth in [(LOWER_ROOT, 7.0), (LOWER_TIP, 6.0)]:
            view(6, sign).cut(panel, depth, 0)
        v = view(6, sign)
        pin = v.at((545, 185), -3)
        end = v.at((590, 149), -9)
        v.cut(LOWER_SLOT, None)
        # One telescopic actuator runs beside the open triangular daylight slot.
        span = end - pin
        body.strut(pin, pin + span * 0.54, 5.0, 1)
        body.strut(pin + span * 0.52, end, 2.55, 2)
        body.strut(pin + span * 0.46, pin + span * 0.56, 5.7, 3)
        for p, r in [(pin, 8.0), (end, 5.0)]:
            body.strut(p - v.axis * 5, p + v.axis * 2, r, 3)
            body.strut(p + v.axis * 2, p + v.axis * 3, r * 0.46, 2)
    elif part.endswith("Upper"):
        # Recessed trailing-edge service tracks flanking the yellow recognition band.
        sign = 1 if part.startswith("Port") else -1
        view(2, sign).cut([(570, 145), (574, 137), (635, 83), (641, 80), (640, 85), (578, 143)], 5.0, 0)
    elif part == "Backbone":
        # Rectangular equipment bay aft of the canopy, with separate raised modules
        # and transverse retaining bands sitting inside the sunken carrier.
        view(2, 1).cut(
            [(467, 279), (473, 275), (536, 275), (545, 279), (545, 295), (538, 300), (473, 300), (467, 296)],
            10.0,
            0,
        )
        for x, w in [(478, 9), (495, 11), (519, 15)]:
            view(2, 1).cut(
                [
                    (x, 280),
                    (x + 2, 278),
                    (x + w, 278),
                    (x + w + 2, 280),
                    (x + w + 2, 294),
                    (x + w, 296),
                    (x + 2, 296),
                    (x, 294),
                ],
                -7.0,
                0,
            )
            v = view(2, 1)
            body.strut(v.at((x + w - 2, 279), 1.2), v.at((x + w - 2, 295), 1.2), 1.8, 2, sides=8)
            body.flush(np.ones(len(body.tris), bool))
        # The gold ventral keel stands proud of its painted surround. Its small
        # access window sits below that new face, on the same physical part.
        view(6, 1).cut(
            [
                (325, 294),
                (331, 290),
                (368, 282),
                (417, 282),
                (483, 287),
                (487, 290),
                (487, 307),
                (479, 311),
                (375, 317),
                (334, 309),
                (325, 304),
            ],
            -7.0,
            0,
        )
        view(6, 1).cut(
            [(445, 293), (449, 291), (477, 292), (480, 294), (480, 303), (477, 306), (446, 307), (444, 304)],
            4.5,
            0,
        )
        for sign in (1, -1):
            view(2, sign).cut(SHOULDER, 6.0, 0)
            view(2, sign).cut(TAIL_SLIT, None)
            if sign < 0:
                view(3, sign).cut(SIDE_INTAKE, 13.0, 1)
        intake(body, cameras[3], 1)
        # The vertical stern exchanger has four sunk rectangular exhaust cells.
        for cx in (478, 502, 528, 552):
            panel = [(cx - 7, 337), (cx - 5, 333), (cx + 5, 333), (cx + 7, 336), (cx + 7, 348), (cx - 7, 348)]
            view(5, 1).cut(panel, 14.0, 1)
    elif part == "PortFairing":
        # The outer leaf carries the same service face through its complete travel.
        v = view(3, 1)
        mid = v.q.reshape(-1, 2)
        centre = (mid.min(0) + mid.max(0)) * 0.5
        x, y = centre
        view(3, 1).cut(
            [
                (x - 19, y - 7),
                (x + 13, y - 7),
                (x + 19, y - 2),
                (x + 17, y + 5),
                (x - 17, y + 5),
                (x - 19, y + 2),
            ],
            3.0,
            0,
        )
        view(3, 1).cut(SIDE_INTAKE, 15.0, 1)
        intake(body, cameras[3], -1)
    return body.export()
