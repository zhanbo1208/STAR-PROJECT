"""Compare registered, native cockpit renders and five exterior views to the photos.

Run with the two reference directories, the Survey test profile's Saved directory,
and an output directory. Only cockpit hardware is marked in the occupied reference.
"""

import argparse
import json
from pathlib import Path

import cv2
import numpy as np
from scipy import ndimage

from Compare import compare
from Turntable import cameras, images


# Front photograph in its original aspect, working width 1100. Exclude gaps through
# which the reference studio, hangar, or planet can legitimately look different.
FRONT = {
    "head restraint": [
        (506, 37),
        (527, 12),
        (574, 12),
        (595, 40),
        (595, 87),
        (584, 105),
        (516, 105),
        (503, 89),
    ],
    "split shoulder pads": [(477, 107), (508, 103), (591, 103), (625, 111), (623, 184), (477, 184)],
    "lumbar and bolsters": [(476, 183), (624, 183), (650, 379), (623, 405), (480, 405), (451, 381)],
    "seat pan": [(492, 385), (609, 385), (650, 485), (632, 513), (470, 513), (446, 478)],
    "left control": [
        (292, 256),
        (354, 242),
        (373, 255),
        (376, 281),
        (352, 326),
        (376, 354),
        (376, 381),
        (316, 399),
        (307, 362),
        (330, 321),
        (296, 293),
    ],
    "left armrest": [(321, 398), (373, 392), (400, 432), (361, 518), (280, 488), (298, 433)],
    "left hoop": [
        (371, 0),
        (474, 0),
        (386, 185),
        (393, 278),
        (454, 370),
        (435, 401),
        (357, 326),
        (327, 248),
        (318, 183),
    ],
    "left sill": [(0, 248), (258, 194), (344, 185), (349, 231), (256, 254), (0, 325)],
    "forward guard": [
        (352, 483),
        (471, 515),
        (500, 507),
        (603, 507),
        (626, 516),
        (745, 483),
        (743, 520),
        (629, 570),
        (624, 616),
        (474, 616),
        (467, 568),
        (358, 524),
    ],
}
for k in list(FRONT):
    if k.startswith("left"):
        FRONT[k.replace("left", "right")] = [(1100 - x, y) for x, y in FRONT[k]]


def front_edges(reference, render):
    def edges(im):
        lab = cv2.cvtColor(im, cv2.COLOR_BGR2LAB)[:, :, 0]
        # Local contrast normalisation preserves registered joints across lighting rigs.
        image = cv2.createCLAHE(clipLimit=2.0, tileGridSize=(12, 8)).apply(lab)
        return cv2.Canny(cv2.GaussianBlur(image, (3, 3), 0.8), 27, 59) > 0

    a, b = edges(reference), edges(render)
    result = {}
    for name, poly in FRONT.items():
        zone = np.zeros(a.shape, np.uint8)
        cv2.fillPoly(zone, [np.array(poly, np.int32)], 1)
        x, y = a & (zone > 0), b & (zone > 0)
        recall = np.mean(ndimage.distance_transform_edt(~b)[x] <= 3)
        precision = np.mean(ndimage.distance_transform_edt(~a)[y] <= 3)
        result[name] = round(float(2 * precision * recall / max(precision + recall, 1.0e-8)), 4)
    return result


def texture_orientation(ref, model, common):
    """Compare the orientation of local panel and texture relief in corresponding patches."""

    def gradients(im):
        l = cv2.cvtColor(im, cv2.COLOR_BGR2LAB)[:, :, 0]
        l = cv2.GaussianBlur(l, (3, 3), 0.7)
        dx = cv2.Sobel(l, cv2.CV_32F, 1, 0)
        dy = cv2.Sobel(l, cv2.CV_32F, 0, 1)
        a = np.mod(np.arctan2(dy, dx), np.pi) * 8 / np.pi
        return dx, dy, a

    def histogram(g, sl, ok):
        dx, dy, a = [f[sl][ok] for f in g]
        mag = np.hypot(dx, dy)
        floor = np.floor(a).astype(int) % 8
        w = a - np.floor(a)
        return np.bincount(floor, mag * (1 - w), minlength=8) + np.bincount(
            (floor + 1) % 8, mag * w, minlength=8
        )

    a, b = gradients(ref), gradients(model)
    samples = []
    for y in range(0, common.shape[0] - 24, 24):
        for x in range(0, common.shape[1] - 24, 24):
            sl = np.s_[y : y + 24, x : x + 24]
            ok = common[sl]
            if ok.mean() < 0.75:
                continue
            ha, hb = histogram(a, sl, ok), histogram(b, sl, ok)
            if ha.sum() < ok.sum() * 6:
                continue
            samples.append(float(ha @ hb / max(np.linalg.norm(ha) * np.linalg.norm(hb), 1.0e-8)))
    return {"patches": len(samples), "mean_cosine": float(np.mean(samples))}


def service_edge_width(render):
    """Measure 10–90% edge transitions on the plated region in actual viewport pixels."""
    grey = cv2.cvtColor(render, cv2.COLOR_BGR2GRAY).astype(np.float32)
    h, w = grey.shape
    roi = grey[int(0.39 * h) : int(0.86 * h), int(0.05 * w) : int(0.57 * w)]
    lines = cv2.createLineSegmentDetector(cv2.LSD_REFINE_STD).detect(roi.astype(np.uint8))[0]
    widths = []
    if lines is not None:
        steps = np.linspace(-4.5, 4.5, 73, dtype=np.float32)
        for x1, y1, x2, y2 in lines.reshape(-1, 4):
            vec = np.array([x2 - x1, y2 - y1])
            length = np.linalg.norm(vec)
            if length < 11:
                continue
            n = np.array([-vec[1], vec[0]]) / length
            for t in (0.25, 0.5, 0.75):
                centre = np.array([x1, y1]) + t * vec
                if np.any(centre < 6) or np.any(centre > np.array(roi.shape[::-1]) - 7):
                    continue
                q = centre[:, None] + n[:, None] * steps[None, :]
                vals = cv2.remap(
                    roi, q[0].astype(np.float32)[None, :], q[1].astype(np.float32)[None, :], cv2.INTER_LINEAR
                )[0]
                if vals[-1] < vals[0]:
                    vals = vals[::-1]
                lo, hi = np.median(vals[:7]), np.median(vals[-7:])
                if hi - lo < 16:
                    continue
                profile = (vals - lo) / (hi - lo)
                if np.maximum(-np.diff(profile), 0).sum() > 0.32:
                    continue
                t10, t90 = np.interp([0.1, 0.9], np.maximum.accumulate(profile), steps)
                if t90 > t10:
                    widths.append(t90 - t10)
    return {"profiles": len(widths), "median_render_pixels": float(np.median(widths)) if widths else None}


def main():
    parser = argparse.ArgumentParser()
    for key in ("cockpit", "hull", "saved", "out"):
        parser.add_argument(key, type=Path)
    args = parser.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    shots = next(p.parent for p in (args.saved / "Screenshots").glob("*/FlightStationFront.png"))
    ref = cv2.resize(cv2.imread(str(args.cockpit / "image-1.png")), (1100, 619), interpolation=cv2.INTER_AREA)
    front = cv2.resize(
        cv2.imread(str(shots / "FlightStationFront.png")), (1100, 619), interpolation=cv2.INTER_AREA
    )
    report = {"front_element_edge_F1": front_edges(ref, front)}
    report["front_mean_F1"] = float(np.mean(list(report["front_element_edge_F1"].values())))
    report["close_panel_edge_spread"] = service_edge_width(cv2.imread(str(shots / "HullPanel.png")))
    cv2.imwrite(str(args.out / "PilotFront.jpg"), np.vstack([ref, front]), [cv2.IMWRITE_JPEG_QUALITY, 95])
    ref2 = cv2.resize(cv2.imread(str(args.cockpit / "image-2.png")), (480, 782), interpolation=cv2.INTER_AREA)
    shoulder = cv2.imread(str(shots / "FlightStationShoulder.png"))
    h, w = shoulder.shape[:2]
    cw = round(h * 960 / 1564)
    x = (w - cw) // 2
    shoulder = cv2.resize(shoulder[:, x : x + cw], (480, 782), interpolation=cv2.INTER_AREA)
    cv2.imwrite(
        str(args.out / "PilotShoulder.jpg"), np.hstack([ref2, shoulder]), [cv2.IMWRITE_JPEG_QUALITY, 96]
    )
    captures = args.saved / "AirframeEvidence"
    refs = images(args.hull)
    compare(refs, captures, args.out)
    raw = json.loads((args.out / "Comparison.json").read_text())
    for (v, cam), name in zip(cameras().items(), ["Top", "Port", "Bow", "Stern", "Belly"]):
        photo, mask = refs[v]
        lit = cv2.imread(str(captures / (name + "-lit.png")), -1)
        paint = cv2.imread(str(captures / (name + "-paint.png")))
        h, w = lit.shape[:2]
        mat = cv2.getRotationMatrix2D((w * 0.5, h * 0.5), -np.rad2deg(cam[4]), 1.0)
        mat[:, 2] += cam[:2] - [w * 0.5, h * 0.5]
        size = (photo.shape[1], photo.shape[0])
        common = (cv2.warpAffine(lit[:, :, 3], mat, size) >= 128) & mask.astype(bool)
        zone = cv2.erode(common.astype(np.uint8), np.ones((7, 7), np.uint8)) > 0
        raw[name].update(texture_orientation(photo, cv2.warpAffine(paint, mat, size), zone))
    report["hull"] = raw
    (args.out / "Inspection.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
