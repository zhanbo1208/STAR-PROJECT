"""Register supplied turntable views in centimetres. Coordinates below are landmarks
on 1030-wide reference plates. Opposite wings constrain the perspective solve.
"""

from pathlib import Path
import cv2
import numpy as np
from scipy.optimize import least_squares

VIEWS = (2, 3, 4, 5, 6)


# Each camera has its own framing, focal length and distance. Minor roll is common
# to the two plan photographs. The origin stays at the existing cabin datum.
def project(points, view, cam):
    x, y, z = np.asarray(points).T
    ox, oy, scale, dist, roll = cam
    if view == 2:
        a, b, depth = -x, y, z
    if view == 6:
        a, b, depth = -x, -y, -z
    if view == 3:
        a, b, depth = -x, -z, -y
    if view == 4:
        a, b, depth = y, -z, x
    if view == 5:
        a, b, depth = -y, -z, -x
    s = scale / (1 - depth / dist)
    c, t = np.cos(roll), np.sin(roll)
    return np.column_stack((ox + s * (a * c - b * t), oy + s * (a * t + b * c)))


def cameras():
    # Fixed nose and transom, then upper/lower wing lamps, dorsal pivot and belly prow.
    points = np.array(
        [
            [950, 0, -43],
            [-950, 0, 10],
            [-1060, -1220, 405],
            [-800, -830, -47],
            [50, -452, 125],
            [70, 0, 198],
            [470, 0, -122],
        ],
        float,
    )
    obs = [
        [(282, 286), (686, 286), (725, 12), (660, 124), (467, 194), None, None],
        [(21, 345), (800, 310), (1002, 108), (848, 363), None, None, None],
        [None, None, (16, 156), (130, 365), (284, 221), None, None],
        [None, None, (1016, 151), (849, 352), None, None, None],
        [(242, 298), (679, 298), (691, 555), (663, 483), (469, 396), None, None],
    ]
    start = np.array(
        [
            [486, 286, 0.213, 4200, 0],
            [410, 328, 0.413, 3000, 0],
            [515, 342, 0.40, 4500, 0],
            [515, 327, 0.345, 6500, 0],
            [460, 298, 0.23, 5400, 0],
        ]
    )

    def unpack(data):
        cams = data[:25].reshape(5, 5)
        pts = points.copy()
        pts[2:5] = data[25:].reshape(-1, 3)
        return cams, pts

    def residual(data):
        cams, pts = unpack(data)
        out = []
        for j, (view, cam) in enumerate(zip(VIEWS, cams)):
            for k, goal in enumerate(obs[j]):
                if goal is not None:
                    out.extend(project(pts[k : k + 1], view, cam)[0] - goal)
                    if k in (2, 3, 4) and view != 3:
                        mirror = pts[k : k + 1] * [1, -1, 1]
                        if view in (4, 5):
                            reverse = (1030 - goal[0], goal[1])
                        else:
                            reverse = (goal[0], 2 * (286.8 if view == 2 else 298.5) - goal[1])
                        out.extend(project(mirror, view, cam)[0] - reverse)
            out.extend([(cam[2] - start[j, 2]) / 0.045, (cam[3] - start[j, 3]) / 2400, cam[4] / 0.006])
        out.extend(((pts[2:5] - points[2:5]) / np.array([100, 100, 55])).ravel())
        return out

    data = np.r_[start.ravel(), points[2:5].ravel()]
    lower = np.r_[np.tile([0, 100, 0.12, 1500, -0.04], 5), np.full(9, -3000)]
    upper = np.r_[np.tile([850, 490, 0.9, 30000, 0.04], 5), np.full(9, 3000)]
    cam, pts = unpack(least_squares(residual, data, bounds=(lower, upper), max_nfev=500).x)
    return dict(zip(VIEWS, cam))


# Loose hand traces only initialize colour segmentation; no CAD silhouette is
# used to label the comparison images. The two plan views contain real openings.
top = [
    (280, 273),
    (391, 244),
    (430, 209),
    (462, 190),
    (432, 190),
    (431, 182),
    (475, 180),
    (482, 191),
    (687, 16),
    (727, 10),
    (626, 112),
    (661, 123),
    (563, 206),
    (581, 207),
    (676, 235),
    (680, 252),
    (689, 257),
    (690, 288),
]
belly = [
    (240, 282),
    (373, 249),
    (423, 204),
    (408, 196),
    (408, 185),
    (456, 182),
    (466, 192),
    (650, 29),
    (699, 22),
    (621, 99),
    (670, 105),
    (558, 208),
    (577, 209),
    (671, 238),
    (682, 266),
    (683, 300),
]
front = [(15, 154), (322, 203), (377, 211), (393, 225), (455, 225), (476, 231), (494, 225), (515, 227)]
frontLower = [
    (1013, 157),
    (746, 217),
    (775, 244),
    (752, 253),
    (746, 272),
    (705, 309),
    (681, 304),
    (657, 337),
    (899, 359),
    (905, 370),
    (757, 375),
    (753, 394),
    (749, 423),
    (733, 424),
    (737, 392),
    (715, 390),
    (645, 372),
    (610, 383),
    (591, 401),
    (570, 411),
    (515, 416),
]
rear = [(9, 150), (379, 249), (430, 255), (449, 272), (488, 273), (500, 262), (515, 262)]
rearLower = [
    (1020, 153),
    (676, 254),
    (674, 281),
    (643, 307),
    (612, 315),
    (606, 327),
    (846, 343),
    (855, 352),
    (846, 358),
    (692, 359),
    (687, 390),
    (677, 392),
    (675, 366),
    (611, 351),
    (586, 352),
    (572, 372),
    (550, 384),
    (515, 384),
]
side = [
    (18, 340),
    (149, 288),
    (179, 282),
    (255, 274),
    (317, 258),
    (380, 236),
    (408, 234),
    (525, 210),
    (863, 119),
    (921, 110),
    (923, 100),
    (978, 97),
    (1015, 108),
    (810, 173),
    (748, 190),
    (752, 197),
    (613, 248),
    (535, 254),
    (550, 274),
    (736, 285),
    (780, 280),
    (816, 288),
    (801, 318),
    (729, 328),
    (676, 341),
    (699, 348),
    (807, 350),
    (842, 353),
    (857, 364),
    (838, 371),
    (677, 375),
    (646, 389),
    (592, 393),
    (580, 416),
    (526, 416),
    (529, 403),
    (405, 407),
    (258, 405),
    (183, 396),
    (140, 387),
    (18, 350),
]


def poly(view):
    if view in (2, 6):
        half = top if view == 2 else belly
        cy = 286.8 if view == 2 else 298.5
        return half + [(x, round(2 * cy - y)) for x, y in half[::-1]]
    if view == 3:
        return side
    h, l = (front, frontLower) if view == 4 else (rear, rearLower)
    return h + [(1030 - x, y) for x, y in h[::-1]] + l + [(1030 - x, y) for x, y in l[::-1]]


def images(folder):
    out = {}
    for view in VIEWS:
        raw = cv2.imread(str(Path(folder) / f"image-{view}.png"))
        im = cv2.resize(raw, (1030, 579), interpolation=cv2.INTER_AREA)
        inside = np.zeros(im.shape[:2], np.uint8)
        cv2.fillPoly(inside, [np.int32(poly(view))], 1)
        mask = np.zeros_like(inside)
        mask[cv2.dilate(inside, np.ones((29, 29), np.uint8)) > 0] = cv2.GC_PR_BGD
        mask[inside > 0] = cv2.GC_PR_FGD
        mask[(cv2.erode(inside, np.ones((7, 7), np.uint8)) > 0) & (im.max(2) > 44)] = cv2.GC_FGD
        if view in (2, 6):
            holes = (
                [[(638, 264), (661, 264), (673, 280), (674, 291), (666, 310), (638, 311)]]
                if view == 2
                else [[(626, 274), (658, 274), (668, 289), (668, 305), (656, 323), (622, 323)]]
            )
            for hole in holes:
                cv2.fillPoly(mask, [np.int32(hole)], cv2.GC_BGD)
        cv2.setRNGSeed(752)
        cv2.grabCut(im, mask, None, np.zeros((1, 65)), np.zeros((1, 65)), 4, cv2.GC_INIT_WITH_MASK)
        fg = (mask % 2).astype(np.uint8)
        count, labels, stats, _ = cv2.connectedComponentsWithStats(fg)
        keep = np.flatnonzero(stats[:, cv2.CC_STAT_AREA] > 15)
        keep = keep[keep != 0]
        fg = np.isin(labels, keep).astype(np.uint8)
        out[view] = (im, fg)
    return out
