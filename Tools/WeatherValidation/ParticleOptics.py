#!/usr/bin/env python3
"""Map residence-compatible spherical particles to 550 nm extinction.

This is a diagnostic experiment.  The two optical constants are terrestrial mineral
dust analogues, not claims about the fictional planets or production defaults.
"""

from __future__ import annotations

import argparse
import csv
import math
from pathlib import Path
import sys

import numpy as np
from scipy.special import spherical_jn, spherical_yn


WAVELENGTH_M = 550e-9
GAME_MASS_EXTINCTION_M2_KG = 430.0
COMPOSITIONS = (
    ("weak_absorption", complex(1.51, 0.0021)),
    ("strong_absorption", complex(1.61, 0.0213)),
)


def require(value: bool, message: str) -> None:
    if not value:
        raise ValueError(message)


def mie_efficiencies(size_parameter: float, refractive_index: complex,
                     extra_orders: int = 0) -> tuple[float, float, float, int]:
    """Return Qext, Qsca, Qabs and series order for one homogeneous sphere."""
    require(size_parameter > 0.0 and math.isfinite(size_parameter),
            "invalid size parameter")
    require(refractive_index.real > 1.0 and refractive_index.imag >= 0.0,
            "invalid refractive index")
    order = math.ceil(size_parameter + 4.0 * size_parameter ** (1.0 / 3.0) + 2.0)
    order += extra_orders
    n = np.arange(1, order + 1)
    x = size_parameter
    mx = refractive_index * x

    jx = spherical_jn(n, x)
    yx = spherical_yn(n, x)
    jx_prime = spherical_jn(n, x, derivative=True)
    yx_prime = spherical_yn(n, x, derivative=True)
    jmx = spherical_jn(n, mx)
    jmx_prime = spherical_jn(n, mx, derivative=True)

    psi_x = x * jx
    psi_x_prime = jx + x * jx_prime
    psi_mx = mx * jmx
    psi_mx_prime = jmx + mx * jmx_prime
    xi_x = x * (jx + 1j * yx)
    xi_x_prime = jx + 1j * yx + x * (jx_prime + 1j * yx_prime)

    a = (refractive_index * psi_mx * psi_x_prime - psi_x * psi_mx_prime) / (
        refractive_index * psi_mx * xi_x_prime - xi_x * psi_mx_prime)
    b = (psi_mx * psi_x_prime - refractive_index * psi_x * psi_mx_prime) / (
        psi_mx * xi_x_prime - refractive_index * xi_x * psi_mx_prime)
    weights = 2.0 * n + 1.0
    q_ext = float(2.0 / x**2 * np.sum(weights * np.real(a + b)))
    q_sca = float(2.0 / x**2 * np.sum(weights * (np.abs(a)**2 + np.abs(b)**2)))
    q_abs = q_ext - q_sca
    require(all(math.isfinite(value) for value in (q_ext, q_sca, q_abs)),
            "nonfinite Mie efficiency")
    require(q_ext > 0.0 and q_sca >= 0.0 and q_abs >= -2e-11 * q_ext,
            "invalid Mie energy balance")
    return q_ext, q_sca, max(0.0, q_abs), order


def rayleigh_extinction(size_parameter: float, refractive_index: complex) -> float:
    contrast = (refractive_index**2 - 1.0) / (refractive_index**2 + 2.0)
    return (4.0 * size_parameter * contrast.imag
            + 8.0 / 3.0 * size_parameter**4 * abs(contrast)**2)


def self_test() -> None:
    # The exact series must recover the independent small-sphere limit.
    for _, refractive_index in COMPOSITIONS:
        exact = mie_efficiencies(1e-3, refractive_index)[0]
        rayleigh = rayleigh_extinction(1e-3, refractive_index)
        require(abs(exact - rayleigh) / rayleigh < 3e-6,
                "Rayleigh-limit validation failed")

    # A nonabsorbing sphere must conserve energy over the experiment's x range.
    for size_parameter in (0.003, 0.1, 1.0, 10.0, 350.0):
        q_ext, q_sca, q_abs, _ = mie_efficiencies(size_parameter, complex(1.51, 0.0))
        require(abs(q_ext - q_sca) < 3e-10 * max(1.0, q_ext),
                "lossless-sphere energy validation failed")
        require(q_abs == 0.0, "lossless sphere produced absorption")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("residence_csv", type=Path,
                        help="ParticleResidence CSV containing authored optical depth")
    args = parser.parse_args()
    self_test()

    columns = (
        "body", "target_residence_days", "particle_density_kg_m3", "viscosity_Pa_s",
        "davies_diameter_um", "composition", "refractive_index_real",
        "refractive_index_imag", "wavelength_nm", "size_parameter", "mie_orders",
        "q_ext", "q_sca", "q_abs", "single_scattering_albedo",
        "mass_extinction_m2_kg", "relative_to_game_430",
        "authored_optical_depth", "game_implied_column_kg_m2",
        "mie_required_column_kg_m2", "required_to_game_column_ratio",
        "series_extension_relative_error",
    )
    writer = csv.DictWriter(sys.stdout, fieldnames=columns, lineterminator="\n")
    writer.writeheader()
    maximum_extension_error = 0.0
    rows = 0
    with args.residence_csv.open(newline="") as stream:
        for source in csv.DictReader(stream):
            diameter_m = float(source["davies_diameter_um"]) * 1e-6
            particle_density = float(source["particle_density_kg_m3"])
            authored_depth = float(source["authored_optical_depth"])
            size_parameter = math.pi * diameter_m / WAVELENGTH_M
            for composition, refractive_index in COMPOSITIONS:
                q_ext, q_sca, q_abs, order = mie_efficiencies(
                    size_parameter, refractive_index)
                q_extended = mie_efficiencies(size_parameter, refractive_index, 20)[0]
                extension_error = abs(q_extended - q_ext) / q_ext
                maximum_extension_error = max(maximum_extension_error, extension_error)
                mass_extinction = 3.0 * q_ext / (
                    2.0 * particle_density * diameter_m)
                game_column = authored_depth / GAME_MASS_EXTINCTION_M2_KG
                required_column = authored_depth / mass_extinction
                writer.writerow({
                    "body": source["body"],
                    "target_residence_days": source["target_residence_days"],
                    "particle_density_kg_m3": source["particle_density_kg_m3"],
                    "viscosity_Pa_s": source["viscosity_Pa_s"],
                    "davies_diameter_um": f"{diameter_m * 1e6:.12g}",
                    "composition": composition,
                    "refractive_index_real": f"{refractive_index.real:.12g}",
                    "refractive_index_imag": f"{refractive_index.imag:.12g}",
                    "wavelength_nm": "550",
                    "size_parameter": f"{size_parameter:.12g}",
                    "mie_orders": order,
                    "q_ext": f"{q_ext:.12g}",
                    "q_sca": f"{q_sca:.12g}",
                    "q_abs": f"{q_abs:.12g}",
                    "single_scattering_albedo": f"{q_sca / q_ext:.12g}",
                    "mass_extinction_m2_kg": f"{mass_extinction:.12g}",
                    "relative_to_game_430": f"{mass_extinction / GAME_MASS_EXTINCTION_M2_KG:.12g}",
                    "authored_optical_depth": f"{authored_depth:.12g}",
                    "game_implied_column_kg_m2": f"{game_column:.12g}",
                    "mie_required_column_kg_m2": f"{required_column:.12g}",
                    "required_to_game_column_ratio": f"{required_column / game_column:.12g}",
                    "series_extension_relative_error": f"{extension_error:.12g}",
                })
                rows += 1
    require(rows == 144, "unexpected optical sweep row count")
    require(maximum_extension_error < 1e-9, "Mie series did not converge")


if __name__ == "__main__":
    main()
