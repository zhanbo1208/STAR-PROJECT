"""Recessed joints, countersunk hardware and enamel relief for the existing UV charts."""

import cv2
import numpy as np


def stamp_fastener(height, head, x, y, radius, angle):
    """A flush six-lobe drive, a chamfered rim and a shallow annular seat."""
    n = int(np.ceil(radius * 1.7))
    x, y = round(x), round(y)
    if x < n or y < n or x + n >= height.shape[1] or y + n >= height.shape[0]:
        return
    dy, dx = np.mgrid[-n : n + 1, -n : n + 1] / radius
    r = np.hypot(dx, dy)
    a = np.arctan2(dy, dx) + angle
    drive = 0.35 + 0.075 * np.cos(6 * a)
    lip = 0.18 * np.exp(-(((r - 0.81) / 0.16) ** 2))
    recess = -0.59 * np.exp(-(((r - 1.02) / 0.17) ** 2)) - 0.22 * np.clip((0.89 - r) * 5, 0, 1)
    socket = -0.70 * np.clip((drive - r) * 9, 0, 1)
    sy, sx = slice(y - n, y + n + 1), slice(x - n, x + n + 1)
    height[sy, sx] += lip + recess + socket
    head[sy, sx] = np.maximum(head[sy, sx], np.clip((0.87 - r) * 5, 0, 1))


def tooling_tile(destination):
    """A repeatable signed relief field. The ship material samples it in local centimetres."""
    size = 2048
    scale = np.array([size / 224, size / 178])
    h = np.zeros((size, size), np.float32)
    head = np.zeros_like(h)
    rng = np.random.default_rng(4403)
    outlines = [
        (
            [(14, 36), (22, 29), (59, 29), (63, 33), (63, 48), (57, 54), (16, 54), (14, 52), (14, 36)],
            [(18, 37), (24, 32), (53, 32), (59, 46), (51, 51), (20, 51)],
        ),
        (
            [(102, 110), (119, 110), (123, 114), (123, 122), (108, 122), (102, 119), (102, 110)],
            [(105, 113), (119, 118)],
        ),
        ([(139, 15), (163, 15), (169, 20), (195, 20)], [(143, 17), (161, 17), (188, 22)]),
        ([(19, 144), (47, 144), (51, 139), (88, 139)], [(25, 146), (46, 146), (79, 141)]),
        (
            [(82, 0), (82, 18), (91, 27), (91, 59), (87, 63), (87, 86), (108, 86), (121, 95), (164, 95)],
            [(84, 11), (93, 31), (93, 54), (90, 81), (105, 83), (128, 92), (155, 92)],
        ),
        (
            [(149, 177.9), (149, 162), (158, 152), (198, 152), (209, 141), (224, 141)],
            [(152, 166), (161, 154), (192, 154), (211, 144)],
        ),
    ]
    for outline, fasteners in outlines:
        xy = np.int32(np.rint(np.array(outline) * scale))
        cv2.polylines(h, [xy], False, -0.61, 2, cv2.LINE_AA)
        cv2.polylines(h, [xy + [0, -2]], False, 0.14, 1, cv2.LINE_AA)
        for x, y in fasteners:
            stamp_fastener(h, head, *(np.array([x, y]) * scale), 3.8, rng.uniform(0, 3))
    # Minor forming and fine stipple persist between the isolated service panels.
    grain = rng.standard_normal(h.shape, dtype=np.float32)
    brush = cv2.GaussianBlur(grain, (11, 3), 3.2, 0.55)
    relief = h + 0.065 * brush + 0.035 * cv2.GaussianBlur(grain, (3, 3), 0.52)
    dy, dx = np.gradient(cv2.GaussianBlur(relief, (3, 3), 0.38))
    ink = np.zeros(h.shape, np.uint8)
    # Small enamel witness marks belong to their inspection cover.
    for x, y, legend in [(24, 42, "ACCESS  04"), (106, 116, "LOCK")]:
        xy = tuple(np.rint(np.array([x, y]) * scale).astype(int))
        cv2.putText(ink, legend, xy, cv2.FONT_HERSHEY_SIMPLEX, 0.34, 100, 1, cv2.LINE_AA)
    packed = np.stack(
        [
            0.5 + 0.44 * h + ink / 255.0 + 0.014 * brush,
            0.5 + dy * 0.70,
            0.5 - dx * 0.70,
            0.53 + 0.026 * brush - 0.19 * head + 0.06 * np.maximum(-h, 0),
        ],
        axis=2,
    )
    cv2.imwrite(str(destination / "T_FlightTooling.png"), np.uint8(np.clip(packed, 0, 1) * 255))


def service_insert(source):
    """Re-engrave the bevels, latches and stencil in the rectified port insert.

    The original view has very few pixels across the short direction of this panel.
    Its colour variation is useful; its enlarged lettering cannot supply close-up detail.
    Coordinates are landmarks on the 560-unit rectified service plate.
    """
    size = source.shape[0]
    s = size / 560
    height = np.zeros((size, size), np.float32)
    head = np.zeros_like(height)
    # Above the cover the photograph sees the frame nearly edge-on. Rebuild its
    # folded steel lip and gasket rather than stretching those few rows of paint.
    tone = cv2.cvtColor(source, cv2.COLOR_BGR2GRAY)
    paint = np.empty_like(source)
    paint[:] = (0.25, 0.22, 0.18)
    paint *= (0.88 + 0.22 * paint_zones(tone))[:, :, None]

    def pts(path):
        return np.rint(np.array(path) * s).astype(np.int32)

    def fill(path, color):
        cv2.fillPoly(paint, [pts(path)], color, cv2.LINE_AA)

    def stroke(path, width, color):
        cv2.polylines(paint, [pts(path)], False, color, max(1, round(width * s)), cv2.LINE_AA)

    def seam(path, width=1.0):
        p = pts(path)
        stroke(path, width + 1, (0.201, 0.177, 0.139))
        stroke(path, width, (0.132, 0.115, 0.085))
        cv2.polylines(height, [p], False, -0.64, max(1, round(width * s)), cv2.LINE_AA)
        cv2.polylines(height, [p + [1, -2]], False, 0.19, 1, cv2.LINE_AA)

    lip = [(40, -19), (493, 211), (530, 231), (548, 222), (563, 233)]
    stroke(lip, 17, (0.114, 0.097, 0.081))
    stroke([(x, y - 4) for x, y in lip], 5, (0.35, 0.31, 0.26))
    stroke([(x, y + 4) for x, y in lip], 2, (0.49, 0.43, 0.34))
    body = [(24, -16), (533, 262), (546, 278), (558, 551), (503, 567), (34, 565)]
    fill(body, (0.359, 0.312, 0.259))
    access = [
        (48, 44),
        (160, 109),
        (216, 258),
        (215, 502),
        (222, 516),
        (357, 516),
        (369, 546),
        (497, 545),
        (516, 487),
        (539, 489),
        (544, 551),
        (63, 563),
        (57, 454),
        (84, 450),
        (95, 413),
        (54, 328),
    ]
    fill(access, (0.375, 0.33, 0.269))
    seam(access + [access[0]], 1.65)
    seam([(32, -2), (42, 318), (44, 457), (49, 565)], 2.0)
    seam([(54, 443), (121, 555), (63, 556), (54, 443)], 1.05)
    for i in range(3):
        xy = [(122 + i * 18, 404), (126 + i * 18, 412), (133 + i * 18, 500), (131 + i * 18, 493)]
        fill(xy, (0.18, 0.144, 0.102))
        cv2.fillPoly(height, [pts(xy)], -0.47)
    seam([(215, 438), (288, 440), (295, 397), (374, 402), (388, 420), (405, 450)], 1.0)
    seam([(216, 444), (402, 453)], 0.65)
    for x in (311, 362):
        fill([(x, 427), (x + 8, 428), (x + 11, 445), (x + 2, 444)], (0.167, 0.137, 0.102))
    fill([(57, 350), (89, 409), (82, 450), (59, 420)], (0.15, 0.136, 0.112))
    fill([(65, 391), (80, 407), (79, 430), (68, 416)], (0.114, 0.38, 0.53))
    seam([(57, 349), (92, 408), (84, 451), (58, 420), (57, 349)], 0.9)
    for offset in (0, 6, 12):
        path = [(66, -17 + offset), (499, 210 + offset), (533, 225 + offset), (550, 215 + offset)]
        seam(path, 1.45)
    # Stencilled, interrupted strokes retain a hard paint boundary at grazing views.
    ink = (0.78, 0.77, 0.74)
    for path in [
        [(402, 374), (415, 374), (421, 388), (424, 410), (420, 425), (411, 432), (421, 479)],
        [(402, 374), (414, 486)],
        [(439, 376), (429, 375), (430, 404), (444, 436), (449, 477), (437, 477)],
        [(452, 375), (466, 481)],
        [(483, 446), (506, 448)],
    ]:
        stroke(path, 4.2, ink)
    for x in range(269, 313, 4):
        stroke([(x, 505), (x + 1.3, 511)], 0.65, (0.61, 0.60, 0.55))
    stroke([(314, 509), (329, 510)], 1.8, (0.64, 0.63, 0.59))
    for x, y in [
        (64, 91),
        (165, 145),
        (206, 251),
        (205, 326),
        (205, 413),
        (228, 502),
        (342, 503),
        (377, 533),
        (486, 530),
        (520, 501),
        (518, 296),
        (476, 278),
        (389, 228),
        (305, 183),
        (242, 149),
        (72, 537),
        (116, 539),
        (69, 469),
        (305, 407),
        (370, 412),
    ]:
        stamp_fastener(height, head, x * s, y * s, 1.45 * s, (x + y) * 0.22)
    # Retain the reference's broad colour and gloss gradient, without enlarging the source penumbra.
    yy, xx = np.ogrid[0:size, 0:size]
    shade = 0.98 + 0.071 * (1 - xx / size) - 0.055 * yy / size
    rng = np.random.default_rng(904)
    grain = cv2.GaussianBlur(rng.standard_normal(height.shape, dtype=np.float32), (3, 3), 0.50)
    delta = 0.009 * grain + 0.093 * height + 0.016 * head
    paint = np.clip(paint * shade[:, :, None] + delta[:, :, None], 0, 1)
    dy, dx = np.gradient(cv2.GaussianBlur(height + 0.056 * grain, (3, 3), 0.47))
    n = np.stack([-dx, dy, np.ones_like(dx)], axis=2)
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    rough = np.clip(0.53 + 0.026 * grain + 0.065 * np.maximum(-height, 0) - 0.17 * head, 0, 1)
    return (
        np.uint8(paint * 255),
        np.uint8(np.stack([np.ones_like(head), 0.38 + 0.24 * head, rough], axis=2) * 255),
        np.uint8((n[:, :, ::-1] * 0.5 + 0.5) * 255),
    )


def paint_zones(lum):
    """Trace the four enamel values as nested paths; store the close-up coating in finish blue."""
    work = 768
    small = cv2.resize(np.uint8(lum * 255), (work, work), interpolation=cv2.INTER_AREA)
    filtered = cv2.bilateralFilter(small, 9, 21, 4.5)
    coat = np.full(lum.shape, 45, np.uint8)
    scale = lum.shape[0] / work
    for level, reflectance in [(34, 76), (82, 110), (143, 149), (202, 191)]:
        band = np.uint8(filtered > level)
        band = cv2.morphologyEx(band, cv2.MORPH_CLOSE, np.ones((3, 3), np.uint8))
        contours, _ = cv2.findContours(band, cv2.RETR_LIST, cv2.CHAIN_APPROX_SIMPLE)
        paths = []
        for contour in contours:
            if cv2.contourArea(contour) < 7:
                continue
            outline = cv2.approxPolyDP(contour, 1.05, True)
            if len(outline) >= 3:
                paths.append(np.int32(np.rint(outline * scale * 16)))
        cv2.fillPoly(coat, paths, reflectance, cv2.LINE_AA, 4)
    return coat.astype(np.float32) / 255


def finish_chart(rgb, mask, seed, inset=False):
    size = rgb.shape[0]
    rng = np.random.default_rng(seed)
    lum = cv2.cvtColor(rgb, cv2.COLOR_BGR2GRAY)
    # Detect existing manufactured edges at the same design scale in every chart.
    work = 768
    small = cv2.resize(lum, (work, work), interpolation=cv2.INTER_AREA)
    smallmask = cv2.resize(mask, (work, work), interpolation=cv2.INTER_NEAREST)
    interior = cv2.erode(smallmask, np.ones((13, 13), np.uint8))
    inside = cv2.resize(mask.astype(np.float32), (size, size), interpolation=cv2.INTER_NEAREST)
    lines = cv2.createLineSegmentDetector(cv2.LSD_REFINE_STD).detect(np.uint8(small * 255))[0]
    height = np.zeros_like(lum)
    head = np.zeros_like(lum)
    occupied = np.zeros((work, work), np.uint8)
    if lines is not None:
        lines = sorted(lines.reshape(-1, 4), key=lambda xy: -np.hypot(xy[2] - xy[0], xy[3] - xy[1]))
        for x1, y1, x2, y2 in lines:
            d = np.array([x2 - x1, y2 - y1])
            length = np.linalg.norm(d)
            if length < (16 if inset else 21):
                break
            middle = np.array([(x1 + x2) / 2, (y1 + y2) / 2])
            if np.any(middle < 4) or np.any(middle >= work - 4):
                continue
            if not interior[round(middle[1]), round(middle[0])]:
                continue
            direction = d / length
            n = np.array([-direction[1], direction[0]])
            a, b = np.rint([middle - n * 3, middle + n * 3]).astype(int)
            if (
                min(small[a[1], a[0]], small[b[1], b[0]]) < 0.075
                or abs(small[a[1], a[0]] - small[b[1], b[0]]) > 0.28
            ):
                continue
            if small[a[1], a[0]] > small[b[1], b[0]]:
                n *= -1
            ends = np.array([[x1, y1], [x2, y2]])
            scale = size / work
            # Seat the relief on the observed edge and put the screw axis inside the plate.
            start, end = np.rint(ends * scale * 16).astype(int)
            cv2.line(height, start, end, -0.30, 2, cv2.LINE_AA, 4)
            if length < 32 or rng.random() > 0.62:
                continue
            offset = 2.4 if inset else 1.85
            positions = (
                [7.5, length - 7.5] if length < 92 else np.linspace(7.5, length - 7.5, int(length / 40) + 1)
            )
            for dist in positions:
                xy = ends[0] + direction * dist + n * offset
                x, y = np.rint(xy).astype(int)
                if not (0 <= x < work and 0 <= y < work):
                    continue
                if not interior[y, x] or occupied[y, x]:
                    continue
                stamp_fastener(
                    height,
                    head,
                    *(xy * scale),
                    rng.uniform(3.6, 5.1) if inset else rng.uniform(2.1, 3.45),
                    rng.uniform(0, np.pi),
                )
                cv2.circle(occupied, (x, y), 12, 1, -1)
    # Fine relief follows paint boundaries; the countersink darkens only its local paint.
    fine = lum - cv2.GaussianBlur(lum, (0, 0), 1.5)
    mid = lum - cv2.GaussianBlur(lum, (0, 0), 4.0)
    grain = rng.normal(0, 1, lum.shape).astype(np.float32)
    grain = cv2.GaussianBlur(grain, (3, 3), 0.47)
    value = np.clip(
        rgb
        + ((0.46 * fine + 0.16 * mid + 0.010 * grain + 0.092 * height + 0.013 * head) * inside)[:, :, None],
        0,
        1,
    )
    relief = (height + 0.54 * mid + 0.055 * grain) * inside
    dy, dx = np.gradient(cv2.GaussianBlur(relief, (3, 3), 0.40))
    normals = np.stack((-dx, dy, np.ones_like(lum)), axis=2)
    normals /= np.linalg.norm(normals, axis=2, keepdims=True)
    rough = np.clip(
        0.56
        - 0.14 * lum
        - 0.18 * mid
        + 0.023 * grain * inside
        + 0.085 * np.maximum(-height, 0)
        - 0.16 * head,
        0.23,
        0.78,
    )
    metal = np.clip(0.27 + 0.22 * lum + 0.17 * mid + 0.23 * head, 0.19, 0.74)
    return (
        np.uint8(value * 255),
        np.uint8(np.stack((paint_zones(lum), metal, rough), axis=2) * 255),
        np.uint8((normals[:, :, ::-1] * 0.5 + 0.5) * 255),
    )
