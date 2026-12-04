"""Bake finish only on the formed pilot-station parts from the registered front plate."""

from pathlib import Path
import argparse
import json

import cv2
import numpy as np
from scipy import ndimage

p = argparse.ArgumentParser()
for name in ("reference", "islands", "art"):
    p.add_argument(name, type=Path)
a = p.parse_args()
w, h = 2048, 1152
rgb = (
    cv2.resize(cv2.imread(str(a.reference)), (w, h), interpolation=cv2.INTER_LANCZOS4).astype(np.float32)
    / 255.0
)
labels = np.zeros((h, w), np.uint8)
for finish, outline in json.loads(a.islands.read_text()):
    path = np.int32(np.rint(np.array(outline) * w / 1100))
    cv2.fillPoly(labels, [path], {"metal": 1, "leather": 2, "polymer": 3}[finish])
mask = labels > 0
# Extend edge pixels into the gutter, so mip filtering cannot draw background into the trim.
_, near = ndimage.distance_transform_edt(~mask, return_indices=True)
rgb = rgb[near[0], near[1]]
labels = labels[near[0], near[1]]
lum = cv2.cvtColor(rgb, cv2.COLOR_BGR2GRAY)
fine = lum - cv2.GaussianBlur(lum, (0, 0), 1.3)
broad = cv2.GaussianBlur(lum, (0, 0), 16)
leather = labels == 2
color = np.clip(rgb * (0.91 + 0.12 * (1 - broad[:, :, None])) + 0.25 * fine[:, :, None], 0, 1)
color *= np.where(leather, 0.83, np.where(labels == 3, 0.88, 1.0))[:, :, None]
rough = np.where(leather, 0.62, np.where(labels == 3, 0.47, 0.37)) - 0.25 * fine
metal = np.where(labels == 1, np.clip(0.40 + 0.33 * lum, 0.4, 0.73), 0.045)
dy, dx = np.gradient((lum - cv2.GaussianBlur(lum, (0, 0), 3)) * np.where(leather, 2.1, 1.4))
n = np.stack((-dx, dy, np.ones_like(lum)), axis=2)
n /= np.linalg.norm(n, axis=2, keepdims=True)
for suffix, data, pad in [
    ("Skin", color, (0.1, 0.1, 0.1)),
    ("Finish", np.stack([np.ones_like(lum), metal, rough], axis=2), (1, 0, 0.6)),
    ("Normal", n[:, :, ::-1] * 0.5 + 0.5, (1, 0.5, 0.5)),
]:
    canvas = np.zeros((w, w, 3), np.uint8)
    canvas[:] = np.uint8(np.array(pad) * 255)
    canvas[:h] = np.uint8(np.clip(data, 0, 1) * 255)
    canvas[h : h + 12] = canvas[h - 1]
    # Separate tiles for the backs and edge returns, with leather grain, bead-blasted
    # graphite, brushed titanium and blue-black enamel at a consistent physical scale.
    rng = np.random.default_rng(560)
    for i, (tone, roughness, metallic) in enumerate(
        [
            ((0.104, 0.100, 0.099), 0.73, 0.025),
            ((0.135, 0.126, 0.121), 0.55, 0.19),
            ((0.345, 0.324, 0.298), 0.42, 0.65),
            ((0.193, 0.141, 0.101), 0.42, 0.39),
        ]
    ):
        noise = rng.standard_normal((512, 512), dtype=np.float32)
        micro = cv2.GaussianBlur(noise, (3, 3), 0.65)
        if i == 2:
            micro = cv2.GaussianBlur(noise, (15, 3), 4, 0.45)
        dy, dx = np.gradient(micro * (0.16 if i == 0 else 0.075))
        n = np.stack([-dx, dy, np.ones_like(dx)], axis=2)
        n /= np.linalg.norm(n, axis=2, keepdims=True)
        layers = {
            "Skin": np.array(tone) + micro[:, :, None] * 0.023,
            "Finish": np.stack(
                [np.ones_like(dx), np.full_like(dx, metallic), roughness + 0.04 * micro], axis=2
            ),
            "Normal": n[:, :, ::-1] * 0.5 + 0.5,
        }
        canvas[1420:1932, i * 512 : (i + 1) * 512] = np.uint8(np.clip(layers[suffix], 0, 1) * 255)
    cv2.imwrite(str(a.art / ("T_PilotStation" + suffix + ".png")), canvas)
