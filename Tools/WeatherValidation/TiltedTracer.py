"""Independent spherical finite-volume check. Run with Python 3 and NumPy."""

import csv
import math
import sys

import numpy as np


def normal_at(z, longitude):
    radius = math.sqrt(max(0.0, 1.0 - z * z))
    return np.array([radius * math.cos(longitude), radius * math.sin(longitude), z])


def make_grid(rings):
    sectors = 2 * rings
    cells = rings * sectors + 2
    cap_height = 2.0 / cells
    ring_height = sectors * cap_height
    width = math.tau / sectors
    normals = [normal_at(-1.0, 0.0)]
    faces = []

    def index(row, sector):
        return 1 + row * sectors + sector % sectors

    for row in range(rings):
        low = -1.0 + cap_height + row * ring_height
        high = low + ring_height
        for sector in range(sectors):
            left = width * (sector - 0.5)
            right = width * (sector + 0.5)
            normals.append(normal_at((low + high) / 2.0, sector * width))
            a = index(row, sector)
            # Store the oriented difference between face endpoints as well as its length.
            faces.append((a, index(row, sector + 1), math.asin(high) - math.asin(low),
                          normal_at(high, right) - normal_at(low, right)))
            if row == 0:
                faces.append((0, a, math.sqrt(1.0 - low * low) * width,
                              normal_at(low, left) - normal_at(low, right)))
            north = cells - 1 if row == rings - 1 else index(row + 1, sector)
            faces.append((a, north, math.sqrt(1.0 - high * high) * width,
                          normal_at(high, left) - normal_at(high, right)))

    normals.append(normal_at(1.0, 0.0))
    return np.array(normals), faces


def run(rings, axis, exact_face_flux):
    normals, faces = make_grid(rings)
    cells = len(normals)
    area = 4.0 * math.pi / cells
    left, right, lengths, endpoints = zip(*faces)
    left, right = np.asarray(left), np.asarray(right)
    if exact_face_flux:
        # Integral for solid-body u = axis cross n on the unit sphere.
        # Endpoint differences telescope around each closed cell.
        flux = (np.asarray(endpoints) @ axis) / area
    else:
        wind = np.cross(axis, normals)
        across = normals[right] - normals[left]
        across /= np.linalg.norm(across, axis=1)[:, None]
        flux = np.sum((wind[left] + wind[right]) * across, axis=1) * 0.5 * lengths / area

    donor = np.where(flux > 0.0, left, right)
    outgoing = np.bincount(donor, weights=np.abs(flux), minlength=cells)
    steps = math.ceil(math.tau * np.max(outgoing) / 0.25)
    courant = flux * (math.tau / steps)
    angle = np.arccos(np.clip(-normals[:, 0], -1.0, 1.0))
    initial = np.where(angle < math.pi / 6, (1.0 + np.cos(6.0 * angle)) / 2.0, 0.0)
    initial /= initial.max()
    bell, uniform = initial.copy(), np.ones(cells)

    def advance(q):
        transfer = courant * q[donor]
        gain = np.bincount(right, weights=transfer, minlength=cells)
        loss = np.bincount(left, weights=transfer, minlength=cells)
        q += gain - loss

    for _ in range(steps):
        advance(bell)
        advance(uniform)

    relative_mass_drift = abs(bell.sum() - initial.sum()) / initial.sum()
    uniform_error = np.max(abs(uniform - 1.0))
    if relative_mass_drift > 1e-12 or bell.min() < -1e-14:
        raise ArithmeticError("Mass or positivity failure")
    if exact_face_flux and uniform_error > 1e-12:
        raise ArithmeticError("Integrated face flux failed the free-stream check")
    return (steps, uniform_error, bell.max(), np.sum(np.abs(bell - initial)) / initial.sum(),
            relative_mass_drift)


if __name__ == "__main__":
    output = csv.writer(sys.stdout, lineterminator="\n")
    output.writerow(("axis", "flux", "rings", "steps", "uniform_max_error", "peak_retention",
                     "relative_L1_error", "relative_bell_mass_drift"))
    for name, axis in (("z", [0., 0., 1.]), ("y", [0., 1., 0.])):
        for exact in (False, True):
            for rings in (6, 12, 24):
                result = run(rings, axis, exact)
                output.writerow((name, "exact_rigid" if exact else "midpoint", rings,
                                 result[0], *(format(v, ".9g") for v in result[1:])))
