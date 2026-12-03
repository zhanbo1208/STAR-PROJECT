"""First-order conservative remapping of a scalar column on FGlobe grids.

All angles are body-fixed. The input stores one area mean per cell (e.g. kg/m�
or J/m�); row-major ordering and polar caps match SurveyWeatherKernel.inl.
"""
import csv
import math
import statistics
import sys
import time
from collections import namedtuple

Overlap = namedtuple("Overlap", "source target fraction")


def cell_count(rings):
    if type(rings) is not int or not 4 <= rings <= 48:
        raise ValueError("FGlobe supports integer ring counts from 4 through 48")
    return 2 * rings * rings + 2


def latitude_bands(rings, units):
    count = cell_count(rings)
    one = units // count
    yield 0, one, 0, 1
    sectors = 2 * rings
    for row in range(rings):
        start = (1 + row * sectors) * one
        yield start, start + sectors * one, 1 + row * sectors, sectors
    yield units - one, units, count - 1, 1


def longitude_pieces(start, sectors, units):
    if sectors == 1:
        yield 0, units, start
        return
    half = units // (2 * sectors)
    yield 0, half, start
    for col in range(1, sectors):
        yield (2 * col - 1) * half, (2 * col + 1) * half, start + col
    yield units - half, units, start


def intersections(left, right):
    i = j = 0
    while i < len(left) and j < len(right):
        a, b = left[i], right[j]
        width = min(a[1], b[1]) - max(a[0], b[0])
        if width > 0:
            yield width, a, b
        if a[1] <= b[1]:
            i += 1
        if b[1] <= a[1]:
            j += 1


class GridRemap:
    """Sparse overlap of equal-area cells using exact integer interval arithmetic."""

    def __init__(self, source_rings, target_rings):
        self.source_count = cell_count(source_rings)
        self.target_count = cell_count(target_rings)
        lat_units = math.lcm(self.source_count, self.target_count)
        lon_units = math.lcm(4 * source_rings, 4 * target_rings)
        total_units = lat_units * lon_units
        source_area = total_units // self.source_count
        target_area = total_units // self.target_count
        source_coverage = [0] * self.source_count
        target_coverage = [0] * self.target_count
        weights = {}
        for dz, a, b in intersections(list(latitude_bands(source_rings, lat_units)),
                                      list(latitude_bands(target_rings, lat_units))):
            source = list(longitude_pieces(a[2], a[3], lon_units))
            target = list(longitude_pieces(b[2], b[3], lon_units))
            for dl, left, right in intersections(source, target):
                i, j, overlap = left[2], right[2], dz * dl
                source_coverage[i] += overlap
                target_coverage[j] += overlap
                weights[i, j] = weights.get((i, j), 0) + overlap
        if min(source_coverage) != max(source_coverage) or source_coverage[0] != source_area:
            raise ArithmeticError("source areas do not partition exactly")
        if min(target_coverage) != max(target_coverage) or target_coverage[0] != target_area:
            raise ArithmeticError("target areas do not partition exactly")
        self.overlaps = tuple(Overlap(i, j, area / target_area)
                              for (i, j), area in weights.items())

    def apply(self, column):
        if len(column) != self.source_count or not all(map(math.isfinite, column)):
            raise ValueError("expected a finite scalar mean per source cell")
        target = [0.] * self.target_count
        for i, j, weight in self.overlaps:
            target[j] += column[i] * weight
        return target


def dipole(rings):
    """Exact area average of 1 + 0.7 * ((x + z) / sqrt(2)); unit sphere."""
    count, sectors = cell_count(rings), 2 * rings
    width = math.tau / sectors
    cap_dz = 2. / count

    def primitive(z):
        return .5 * (z * math.sqrt(max(0., 1. - z*z)) + math.asin(z))

    def value(x, z):
        return 1. + .7 * (x + z) / math.sqrt(2.)

    output = [value(0., -1. + .5 * cap_dz)]
    for row in range(rings):
        low = -1. + cap_dz * (1 + row * sectors)
        high = low + cap_dz * sectors
        horizontal = ((primitive(high) - primitive(low)) / (high - low)
                      * math.sin(.5 * width) / (.5 * width))
        output.extend(value(horizontal * math.cos(i * width), .5 * (low + high))
                      for i in range(sectors))
    output.append(value(0., 1. - .5 * cap_dz))
    return output


def verify():
    out = csv.writer(sys.stdout, lineterminator="\n")
    out.writerow(("source_cells", "target_cells", "overlaps", "uniform_error",
                  "max_inventory_relative_error", "dipole_rms", "roundtrip_dipole_rms",
                  "source_peak_return_fraction", "median_apply_us", "p95_apply_us"))
    for a, b in [(6, 12), (12, 24), (24, 12), (12, 6), (7, 13), (12, 12)]:
        forward, inverse = GridRemap(a, b), GridRemap(b, a)
        n, m = forward.source_count, forward.target_count
        initial = dipole(a)
        field = forward.apply(initial)
        uniform_error = max(abs(q - 1.) for q in forward.apply([1.] * n))
        worst_drift = 0.
        # Two polar caps and the sector-zero cell crossing the longitude seam.
        for index in (0, 1 + a * a, n - 1):
            impulse = [0.] * n
            impulse[index] = 1.
            mapped = forward.apply(impulse)
            if min(mapped) < 0. or max(mapped) > 1. + 1.e-14:
                raise AssertionError("impulse bounds")
            worst_drift = max(worst_drift, abs(math.fsum(mapped) * n / m - 1.))
        dipole_drift = abs(math.fsum(initial) / n - math.fsum(field) / m)
        worst_drift = max(worst_drift, dipole_drift / (math.fsum(initial) / n))
        if min(field) < min(initial) - 1.e-13 or max(field) > max(initial) + 1.e-13:
            raise AssertionError("positive weighted averages must remain bounded")
        if worst_drift > 1.e-12 or uniform_error > 1.e-13:
            raise AssertionError("overlap invariant")
        def rms(x, y):
            return math.sqrt(math.fsum((v - w)**2 for v, w in zip(x, y)) / len(x))
        returned = inverse.apply(field)
        if forward.apply(initial) != field or (a == b and returned != initial):
            raise AssertionError("identity or deterministic repeat")
        costs = []
        for _ in range(31):
            start = time.perf_counter_ns()
            forward.apply(initial)
            costs.append((time.perf_counter_ns() - start) / 1000.)
        out.writerow((n, m, len(forward.overlaps), uniform_error, worst_drift, rms(field, dipole(b)),
                      rms(returned, initial), max(returned)/max(initial), statistics.median(costs),
                      sorted(costs)[math.ceil(.95 * len(costs)) - 1]))
    for data in ([], [float("nan")] * cell_count(6)):
        try:
            GridRemap(6, 12).apply(data)
        except ValueError:
            continue
        raise AssertionError("invalid input accepted")


def check_weather_export(path):
    """Transfer eight native column fields after 24 simulated hours on each world."""
    required = ("nitrogen_kg_m2", "co2_kg_m2", "inert_kg_m2", "condensed_n_kg_m2",
                "condensed_co2_kg_m2", "air_heat_j_m2", "air_dust_kg_m2", "surface_dust_kg_m2")
    with open(path, newline="") as stream:
        rows = list(csv.DictReader(stream))
    count = cell_count(12)
    if len(rows) != count * 4:
        raise ValueError("expected a complete four-body weather export")
    by_cell = {(int(row["body"]), int(row["cell"])): row for row in rows}
    out = csv.writer(sys.stdout, lineterminator="\n")
    out.writerow(("body", "field", "target_cells", "source_mean", "target_mean",
                  "relative_inventory_drift", "max_roundtrip_change", "relative_roundtrip_rms"))
    for target in (6, 24):
        forward, inverse = GridRemap(12, target), GridRemap(target, 12)
        for body in range(4):
            records = [by_cell[body, i] for i in range(count)]
            if any(row["rings"] != "12" for row in records):
                raise ValueError("expected 12-ring reference grid")
            for field in required:
                original = [float(row[field]) for row in records]
                if min(original) < 0:
                    raise ValueError("negative native column")
                transferred = forward.apply(original)
                returned = inverse.apply(transferred)
                if returned != inverse.apply(forward.apply(original)):
                    raise AssertionError("resolution transition is not repeatable")
                a = math.fsum(original) / count
                b = math.fsum(transferred) / len(transferred)
                drift = abs(b - a) / a if a else abs(b)
                differences = [q - p for p, q in zip(original, returned)]
                rms = math.sqrt(math.fsum(x*x for x in differences) / count)
                if drift > 1.e-12 or min(returned) < 0:
                    raise AssertionError("native transfer inventory or positivity failure")
                out.writerow((body, field, len(transferred), a, b, drift, max(map(abs, differences)),
                              rms / a if a else rms))


if __name__ == "__main__":
    if len(sys.argv) == 1:
        verify()
    elif len(sys.argv) == 3 and sys.argv[1] == "--fixture":
        check_weather_export(sys.argv[2])
    else:
        sys.exit("usage: ConservativeGridRemap.py [--fixture native_fixture.csv]")
