"""Build the articulated airframe from the five calibrated turntable plates.

Usage: python BuildShell.py <reference directory> <work directory> <art directory>.
Registered plan outlines and span sections locate the physical plates and hinges.
The pressure cabin, inner hatch and telescopic stair are built at runtime.
"""

import argparse
from pathlib import Path
import cv2
import numpy as np
from scipy import ndimage as nd
from PanelMesh import build_panels
from Sections import Sections
from Turntable import cameras, images, project

p = argparse.ArgumentParser()
for key in ("refs", "work", "art"):
    p.add_argument(key, type=Path)
p.add_argument(
    "--hatch-video", type=Path, help="Refresh the pressure door face from the supplied walkaround"
)
a = p.parse_args()
a.work.mkdir(parents=True, exist_ok=True)
a.art.mkdir(parents=True, exist_ok=True)
cams = cameras()
views = images(a.refs)
# The dorsal view occludes much of the lower foil. Register its exposed paint
# separately from the three-quarter photo so the upper wing's gold stripes do not repeat.
foil = cv2.resize(cv2.imread(str(a.refs / "image-1.png")), (1030, 579), interpolation=cv2.INTER_AREA)
foil_mask = np.zeros(foil.shape[:2], np.uint8)
cv2.fillPoly(
    foil_mask,
    [
        np.int32(
            [
                (482, 408),
                (513, 398),
                (568, 398),
                (627, 391),
                (649, 395),
                (806, 395),
                (787, 426),
                (652, 439),
                (558, 443),
                (505, 443),
                (490, 438),
            ]
        )
    ],
    1,
)
views[1] = (foil, foil_mask)
# Image-space coordinates within each square tile (raw captures are 2560 wide).
boxes = {
    2: (270, 0, 740, 578),
    3: (8, 84, 1027, 431),
    4: (0, 135, 1030, 432),
    5: (0, 132, 1030, 399),
    6: (229, 8, 705, 575),
    1: (468, 383, 815, 452),
}
cells = {2: (0, 0), 6: (1, 0), 3: (2, 0), 4: (3, 0), 5: (0, 1), 1: (1, 1)}
tile = 1024
base = np.full((2 * tile, 4 * tile, 3), (62, 49, 37), np.uint8)
masks = np.full_like(base, (255, 112, 124))
normal = np.full_like(base, (255, 128, 128))
for v, (im, mask) in views.items():
    cv2.imwrite(str(a.work / f"mask{v}.png"), mask * 255)
    x0, y0, x1, y1 = boxes[v]
    tx, ty = cells[v]
    raw = cv2.imread(str(a.refs / f"image-{v}.png"))
    raw = cv2.resize(raw, (2060, 1158), interpolation=cv2.INTER_AREA)[2 * y0 : 2 * y1, 2 * x0 : 2 * x1]
    rgb = cv2.resize(raw, (tile, tile), interpolation=cv2.INTER_AREA)
    mt = cv2.resize(mask[y0:y1, x0:x1], (tile, tile), interpolation=cv2.INTER_NEAREST)
    # Extend ship paint under UV borders. Space, stars and watermarks aren't part of the finish.
    mt = cv2.erode(mt, np.ones((3, 3), np.uint8))
    _, idx = nd.distance_transform_edt(1 - mt, return_indices=True)
    rgb = rgb[idx[0], idx[1]].astype(np.float32) / 255.0
    value = rgb.max(2)
    broad = cv2.GaussianBlur(value, (0, 0), 18)
    # Reduce baked lighting while retaining the markings, worn edges and recessed joints.
    rgb = np.clip(rgb * (0.82 / (0.68 + 0.45 * broad[:, :, None])) + 0.015, 0, 1)
    detail = value - broad
    rough = np.clip(0.63 - 0.14 * detail - 0.10 * value, 0.43, 0.72)
    metal = np.clip(0.23 + 0.22 * value + 0.12 * detail, 0.20, 0.52)
    yy = slice(ty * tile, (ty + 1) * tile)
    xx = slice(tx * tile, (tx + 1) * tile)
    base[yy, xx] = np.uint8(rgb * 255)
    masks[yy, xx] = np.uint8(np.stack((np.ones_like(value), metal, rough), 2) * 255)
    micro = cv2.GaussianBlur(value, (0, 0), 0.85) - cv2.GaussianBlur(value, (0, 0), 3.5)
    dy, dx = np.gradient(micro)
    n = np.stack((-dx * 0.5, dy * 0.5, np.ones_like(dx)), 2)
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    normal[yy, xx] = np.uint8((n[:, :, ::-1] * 0.5 + 0.5) * 255)
# The front-on walkaround frame resolves the machined lock cap and release markings.
badge_path = a.art / "AirlockFace.png"
if a.hatch_video:
    clip = cv2.VideoCapture(str(a.hatch_video))
    clip.set(cv2.CAP_PROP_POS_MSEC, 56400.0)
    ok, frame = clip.read()
    clip.release()
    if not ok:
        raise ValueError("Cannot read the port hatch frame")
    h, w = frame.shape[:2]
    centre = (515 * w / 960.0, 173 * h / 540.0)
    half = 131 * w / 960.0
    source = cv2.getRectSubPix(frame, (round(2 * half), round(2 * half)), centre)
    lab = cv2.cvtColor(source, cv2.COLOR_BGR2LAB).astype(np.float32)
    lab[:, :, 0] = np.clip(lab[:, :, 0] * 1.45 + 10, 0, 255)
    lab[:, :, 1:] = 128.0 + (lab[:, :, 1:] - 128.0) * 0.38
    badge = cv2.cvtColor(lab.astype(np.uint8), cv2.COLOR_LAB2BGR)
    cv2.imwrite(str(badge_path), badge)
badge = cv2.imread(str(badge_path))
if badge is None:
    raise ValueError("Supply --hatch-video to generate the airlock face")
base[tile:, 2 * tile : 3 * tile] = cv2.resize(badge, (tile, tile), interpolation=cv2.INTER_CUBIC)
masks[tile:, 2 * tile : 3 * tile] = (255, 96, 150)
# Rectify the painted port-side insert seen in the folded three-quarter reference.
# Each facet uses the same material coordinates when the fairing travels aft.
flank = cv2.imread(str(a.refs / "image-9.png"))
fh, fw = flank.shape[:2]
corners = np.float32([[517, 313], [690, 310], [675, 357], [443, 357]]) * np.float32(
    [fw / 1030.0, fh / 579.0]
)
target = np.float32([[0, 0], [tile - 1, 0], [tile - 1, tile - 1], [0, tile - 1]])
insert = cv2.warpPerspective(flank, cv2.getPerspectiveTransform(corners, target), (tile, tile))
base[tile:, 3 * tile :] = insert
masks[tile:, 3 * tile :] = (255, 89, 146)
for name, img in [("Skin", base), ("Finish", masks), ("Normal", normal)]:
    cv2.imwrite(str(a.art / f"T_FlightShell{name}.png"), img)


def uv_for(pts, v):
    q = pts.copy()
    if v == 9:
        u = np.clip((349.0 - q[:, 0]) / 254.0, 0.001, 0.999)
        vcoord = np.clip((143.0 - q[:, 2]) / 253.0, 0.001, 0.999)
        return np.column_stack(((3.0 + u) * 0.25, (1.0 + vcoord) * 0.5))
    if v == 3:
        q[:, 1] = -np.abs(q[:, 1])
    if v == 1:
        q[:, 1] = -np.abs(q[:, 1])
        direction = np.array([0.508668, -0.630280, 0.586519])
        up = np.array([-0.389034, 0.439461, 0.809646])
        right = np.cross(up, -direction)
        gain = 0.353209 / (1.0 - q @ direction / 4135.36)
        uv = np.column_stack((392.38 + gain * (q @ right), 365.17 - gain * (q @ up)))
    else:
        uv = project(q, v, cams[v])
    x0, y0, x1, y1 = boxes[v]
    cx, cy = cells[v]
    uv = np.clip((uv - [x0, y0]) / [x1 - x0, y1 - y0], 0.002, 0.998)
    return (uv + [cx, cy]) / [4, 2]


for name, data in build_panels(cams, uv_for, Sections(cams, views)).items():
    np.savez_compressed(a.work / (name + ".npz"), **data)
    print(name, len(data["faces"]), flush=True)
