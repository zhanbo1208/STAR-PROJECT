"""Recover chord sections from all five reference silhouettes at fixed span stations."""

import numpy as np
from scipy import ndimage as nd
from Turntable import VIEWS, project


class Sections:
    def __init__(self, cameras, images):
        self.cameras = cameras
        self.fields = {
            v: nd.distance_transform_edt(mask) - nd.distance_transform_edt(1 - mask)
            for v, (_, mask) in images.items()
        }

    def distance(self, points):
        distances = []
        for v in VIEWS:
            cam = self.cameras[v]
            uv = project(points, v, cam)
            sd = nd.map_coordinates(self.fields[v], uv[:, ::-1].T, order=1, mode="constant", cval=-100.0)
            if v in (2, 6):
                uv = project(points * np.array([1.0, -1.0, 1.0]), v, cam)
                sd = np.maximum(
                    sd,
                    nd.map_coordinates(
                        self.fields[v], uv[:, ::-1].T, order=1, mode="constant", cval=-100.0
                    ),
                )
            distances.append(sd / cam[2])
        first, second = np.partition(np.array(distances), 1, axis=0)[:2]
        blend = np.clip((abs(points[:, 1]) - 260.0) / 500.0, 0.0, 1.0) * 0.44
        return first + (second - first) * blend

    def span(self, y, upper):
        xs = np.arange(-1130.0, 450.0, 4.0)
        zs = np.arange(18.0, 414.0, 3.0) if upper else np.arange(-164.0, 18.0, 3.0)
        X, Z = np.meshgrid(xs, zs)
        points = np.stack((X, np.full_like(X, -y), Z), axis=-1).reshape(-1, 3)
        x = points[:, 0]
        # Fixed stern longerons end at the hinge cut. The forward side of each lower
        # root leaves shoulder clearance for a person walking up the port steps.
        valid = y > np.maximum(190.0, 188.0 + np.maximum(0.0, -x - 115.0) * 0.52)
        valid &= x < 72.0
        valid &= self.distance(points) > -2.5
        if not np.any(valid):
            return None
        keep = points[valid]
        lo, hi = np.percentile(keep[:, 0], [0.15, 99.85])
        ordered = []
        for fraction, top in [
            (1, 0.46),
            (0.91, 0.89),
            (0.51, 0.99),
            (0.17, 0.95),
            (0, 0.61),
            (0, 0.37),
            (0.17, 0.04),
            (0.60, 0.02),
            (0.91, 0.12),
        ]:
            col = lo + (hi - lo) * fraction
            band = keep[np.abs(keep[:, 0] - col) < max(6.0, (hi - lo) * 0.055), 2]
            if not len(band):
                band = keep[np.argmin(np.abs(keep[:, 0] - col)), 2:3]
            ordered.append([col, -y, np.quantile(band, top)])
        return np.array(ordered)
