import sys, json
from pathlib import Path
import cv2
import numpy as np
from Turntable import cameras, images
from Compare import compare
from scipy.ndimage import distance_transform_edt


def check(refs, baseline, result, out):
    out.mkdir(exist_ok=True, parents=True)
    views = images(refs)
    names = {2: "Top", 3: "Port", 5: "Stern", 6: "Belly"}
    cams = cameras()
    # Independently traced on the reference plates at their registered width of 1030 px.
    # Each polygon is a visible material boundary, not a mask taken from the new render.
    features = [
        (
            6,
            "actuator bay",
            [(538, 183), (546, 177), (587, 148), (592, 145), (594, 150), (559, 185), (549, 192), (541, 189)],
            1,
            True,
        ),
        (
            6,
            "inboard access recess",
            [(491, 207), (515, 192), (521, 191), (528, 200), (527, 206), (505, 226), (497, 227)],
            1,
            True,
        ),
        (
            6,
            "outboard access recess",
            [(604, 122), (625, 108), (630, 108), (645, 113), (646, 118), (620, 141), (615, 140), (604, 131)],
            1,
            True,
        ),
        (
            6,
            "ventral keel",
            [
                (326, 294),
                (335, 290),
                (374, 282),
                (416, 283),
                (483, 288),
                (486, 292),
                (485, 307),
                (479, 310),
                (378, 317),
                (337, 310),
                (327, 305),
            ],
            -1,
            False,
        ),
        (
            2,
            "shoulder shield well",
            [(434, 225), (463, 201), (470, 198), (481, 200), (505, 220), (498, 224), (455, 225)],
            1,
            True,
        ),
        (
            2,
            "stern boom opening",
            [(581, 218), (586, 218), (660, 235), (661, 238), (652, 237), (585, 222)],
            1,
            True,
        ),
        (
            2,
            "upper foil track",
            [(570, 145), (574, 137), (635, 83), (640, 81), (640, 85), (578, 143)],
            1,
            True,
        ),
        (
            2,
            "dorsal equipment carrier",
            [(468, 280), (474, 275), (537, 275), (545, 280), (545, 295), (537, 300), (474, 299), (468, 295)],
            1,
            False,
        ),
        (
            3,
            "side intake",
            [(270, 357), (303, 352), (325, 354), (358, 364), (357, 372), (318, 382), (309, 382), (279, 370)],
            1,
            False,
        ),
    ]
    for cx in (478, 502, 528, 552):
        features.append(
            (
                5,
                "exhaust " + str(cx),
                [(cx - 7, 337), (cx - 5, 333), (cx + 5, 333), (cx + 7, 336), (cx + 7, 348), (cx - 7, 348)],
                1,
                False,
            )
        )
    metrics = {}
    montage = []

    def depth(path):
        im = cv2.imread(str(path))
        return im[:, :, 2].astype(np.int32) * 256 + im[:, :, 1]

    for v, name in names.items():
        ref, mask = views[v]
        size = ref.shape[1::-1]
        a, b = [depth(d / (name + "-depth.png")) for d in (baseline, result)]
        h, w = a.shape
        cam = cams[v]
        m = cv2.getRotationMatrix2D((w / 2, h / 2), -np.rad2deg(cam[4]), 1.0)
        m[:, 2] += cam[:2] - [w / 2, h / 2]

        def warp(im):
            return cv2.warpAffine(im, m, size, flags=cv2.INTER_NEAREST)

        a, b = warp(a.astype(np.float32)), warp(b.astype(np.float32))
        to_sky = (a > 0) & (b == 0)
        finite = (a > 0) & (b > 0)
        d = np.where(finite, b - a, 0.0)
        # Sky has no measurable depth. Show it explicitly in cyan.
        signed = np.sign(d) * np.log1p(np.abs(d))
        depth_color = cv2.applyColorMap(np.uint8(np.clip(128 + signed * 17, 0, 255)), cv2.COLORMAP_TURBO)
        depth_color[to_sky] = (250, 225, 25)
        depth_color[(a == 0) & (b == 0)] = 0
        paint = warp(cv2.imread(str(result / (name + "-paint.png"))))
        for view, label, coords, sign, paired in features:
            if view != v:
                continue
            for mirrored in range(1 + paired):
                xy = np.array(coords, float)
                if mirrored:
                    # Reflection in the registered image's real, slightly rolled vessel centreline.
                    ang = cam[4]
                    axis = np.array([np.cos(ang), np.sin(ang)])
                    perp = np.array([-axis[1], axis[0]])
                    xy -= 2 * ((xy - cam[:2]) @ perp)[:, None] * perp
                xy = np.rint(xy).astype(np.int32)
                roi = np.zeros(a.shape, np.uint8)
                cv2.fillPoly(roi, [xy], 1)
                x, y, W, H = cv2.boundingRect(xy)
                sl = np.s_[max(0, y - 3) : y + H + 3, max(0, x - 3) : x + W + 3]
                expected = roi[sl].astype(bool)
                # Cassettes combine a proud frame and a recessed floor.
                movement = (
                    np.abs(d[sl]) if label in ("side intake", "dorsal equipment carrier") else sign * d[sl]
                )
                changed = (movement > 18) | (to_sky[sl] & (sign > 0))
                # Outline precision and recall are evaluated within 2 px of the annotated material boundary.
                edge = lambda im: im & ~cv2.erode(im.astype(np.uint8), np.ones((3, 3), np.uint8)).astype(bool)
                P = edge(changed)
                G = edge(expected)

                def near(first, second):
                    return (
                        np.mean(distance_transform_edt(~second)[first] <= 2.0)
                        if first.any() and second.any()
                        else 0.0
                    )

                recall = near(G, P)
                precision = near(P, G)
                f1 = 2 * precision * recall / max(precision + recall, 1.0e-8)
                key = label + (" / opposite" if mirrored else "")
                finite_delta = d[sl][expected & finite[sl]]
                metrics[key] = {
                    "outline_F1": round(float(f1), 3),
                    "surface_changed": round(float(changed[expected].mean()), 3),
                    "open_to_background": round(float(to_sky[sl][expected].mean()), 3),
                    "median_depth_change_cm": round(float(np.median(finite_delta) * 0.1), 2)
                    if finite_delta.size
                    else None,
                }
                cells = []
                for img in [ref, paint, depth_color]:
                    region = img[sl]
                    factor = min(134 / region.shape[1], 96 / region.shape[0])
                    cell = np.zeros((96, 134, 3), np.uint8)
                    resized = cv2.resize(region, None, fx=factor, fy=factor, interpolation=cv2.INTER_NEAREST)
                    cell[: resized.shape[0], : resized.shape[1]] = resized
                    cells.append(cell)
                montage.append((key, np.hstack(cells)))
    scores = [item["outline_F1"] for item in metrics.values()]
    (out / "Relief.json").write_text(
        json.dumps(
            {
                "reference_regions": len(scores),
                "mean_outline_F1": round(float(np.mean(scores)), 4),
                "edge_tolerance_px": 2,
                "depth_change_threshold_cm": 1.8,
                "features": metrics,
            },
            indent=2,
        )
    )
    rows = []
    for key, img in montage:
        row = cv2.copyMakeBorder(img, 18, 0, 0, 0, cv2.BORDER_CONSTANT)
        cv2.putText(row, key, (3, 13), cv2.FONT_HERSHEY_SIMPLEX, 0.39, (210, 220, 220), 1, cv2.LINE_AA)
        rows.append(row)
    if len(rows) % 2:
        rows.append(np.zeros_like(rows[0]))
    sheet = np.vstack([np.hstack(rows[i : i + 2]) for i in range(0, len(rows), 2)])
    sheet = cv2.copyMakeBorder(sheet, 26, 0, 0, 0, cv2.BORDER_CONSTANT)
    cv2.putText(
        sheet,
        "Reference  |  UE paint  |  depth change (warm: recessed, cool: raised, cyan: through)",
        (8, 18),
        cv2.FONT_HERSHEY_SIMPLEX,
        0.48,
        (225, 225, 225),
        1,
        cv2.LINE_AA,
    )
    cv2.imwrite(str(out / "DepthComparison.jpg"), sheet)
    compare(views, result, out)
    print(json.dumps(metrics, indent=2))


if __name__ == "__main__":
    check(*(Path(p) for p in sys.argv[1:]))
