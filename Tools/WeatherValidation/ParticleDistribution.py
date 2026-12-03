#!/usr/bin/env python3
"""Integrate ten-year settling and 550 nm optics over lognormal size modes."""

from __future__ import annotations

import argparse
import csv
from functools import lru_cache
import math
from pathlib import Path
import sys

import numpy as np
from numpy.polynomial.hermite import hermgauss
from numpy.polynomial.legendre import leggauss

from ParticleOptics import (COMPOSITIONS, GAME_MASS_EXTINCTION_M2_KG,
                            WAVELENGTH_M, mie_efficiencies, require)


SECONDS_PER_DAY = 86400.0
SOURCE_WORLDS = ("Meridian", "Ferrum", "Rime")
GEOMETRIC_STANDARD_DEVIATIONS = (1.0, 1.2, 1.6, 2.0)
DAVIES = (1.257, 0.4, 1.1)


def mass_expectation(number_median: float, sigma_g: float, function,
                     order: int) -> float:
    """Return a mass-weighted expectation for a lognormal number mode."""
    log_sigma = math.log(sigma_g)
    nodes, weights = hermgauss(order)
    # Multiplication by d^3 shifts the normal mean of ln(d) by 3 ln(sigma_g)^2.
    diameters = number_median * np.exp(
        3.0 * log_sigma**2 + math.sqrt(2.0) * log_sigma * nodes)
    values = np.asarray([function(float(diameter)) for diameter in diameters])
    return float(np.dot(weights, values) / math.sqrt(math.pi))


def slip_correction(diameter: float, mean_path: float) -> float:
    alpha, beta, gamma = DAVIES
    knudsen = 2.0 * mean_path / diameter
    return 1.0 + knudsen * (alpha + beta * math.exp(-gamma / knudsen))


def settling_velocity(diameter: float, particle_density: float, gas_density: float,
                      gravity: float, viscosity: float, mean_path: float) -> float:
    return (max(0.0, particle_density - gas_density) * gravity * diameter**2
            * slip_correction(diameter, mean_path) / (18.0 * viscosity))


def median_for_residence(target_seconds: float, sigma_g: float,
                         particle_density: float, gas_density: float, gravity: float,
                         viscosity: float, mean_path: float, dust_height: float,
                         order: int = 32) -> float:
    target_velocity = dust_height / target_seconds

    def bulk_velocity(number_median: float) -> float:
        return mass_expectation(
            number_median, sigma_g,
            lambda diameter: settling_velocity(
                diameter, particle_density, gas_density, gravity, viscosity, mean_path),
            order)

    lower, upper = 1e-12, 1e-3
    require(bulk_velocity(lower) < target_velocity, "lower distribution settles too fast")
    require(bulk_velocity(upper) > target_velocity, "upper distribution settles too slowly")
    for _ in range(100):
        middle = math.sqrt(lower * upper)
        if bulk_velocity(middle) < target_velocity:
            lower = middle
        else:
            upper = middle
    return math.sqrt(lower * upper)


@lru_cache(maxsize=None)
def normal_legendre(order: int) -> tuple[np.ndarray, np.ndarray]:
    """Nodes and probability weights for a standard normal truncated at ±7 sigma."""
    nodes, weights = leggauss(order)
    z = 7.0 * nodes
    probability_weights = (7.0 * weights * np.exp(-0.5 * z**2)
                           / math.sqrt(2.0 * math.pi))
    return z, probability_weights


def distribution_optics(number_median: float, sigma_g: float, particle_density: float,
                        refractive_index: complex, order: int) -> tuple[float, float]:
    def coefficients(diameter: float) -> tuple[float, float]:
        size_parameter = math.pi * diameter / WAVELENGTH_M
        q_ext, q_sca, _, _ = mie_efficiencies(size_parameter, refractive_index)
        factor = 3.0 / (2.0 * particle_density * diameter)
        return factor * q_ext, factor * q_sca

    log_sigma = math.log(sigma_g)
    if log_sigma == 0.0:
        return coefficients(number_median)
    z, probability_weights = normal_legendre(order)
    diameters = number_median * np.exp(
        3.0 * log_sigma**2 + log_sigma * z)
    ext = []
    sca = []
    for diameter in diameters:
        k_ext, k_sca = coefficients(float(diameter))
        ext.append(k_ext)
        sca.append(k_sca)
    return (float(np.dot(probability_weights, ext)),
            float(np.dot(probability_weights, sca)))


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("residence_csv", type=Path)
    args = parser.parse_args()
    fields = (
        "body", "target_residence_days", "particle_density_kg_m3", "viscosity_Pa_s",
        "geometric_standard_deviation", "monodisperse_diameter_um",
        "number_median_diameter_um", "mass_median_diameter_um",
        "effective_diameter_um", "number_median_to_monodisperse",
        "composition", "refractive_index_real", "refractive_index_imag",
        "bulk_residence_days", "relative_residence_error",
        "mass_extinction_m2_kg", "relative_to_game_430",
        "single_scattering_albedo", "quadrature_relative_error",
    )
    writer = csv.DictWriter(sys.stdout, fieldnames=fields, lineterminator="\n")
    writer.writeheader()
    output_rows = 0
    maximum_residence_error = 0.0
    maximum_quadrature_error = 0.0
    maximum_monodisperse_error = 0.0

    with args.residence_csv.open(newline="") as stream:
        for source in csv.DictReader(stream):
            if source["body"] not in SOURCE_WORLDS:
                continue
            target_days = float(source["target_residence_days"])
            if target_days != 3650.0:
                continue
            particle_density = float(source["particle_density_kg_m3"])
            viscosity = float(source["viscosity_Pa_s"])
            gas_density = float(source["gas_density_kg_m3"])
            gravity = float(source["gravity_m_s2"])
            dust_height = float(source["dust_height_m"])
            mean_path = float(source["mean_free_path_m"])
            monodisperse = float(source["davies_diameter_um"]) * 1e-6
            target_seconds = target_days * SECONDS_PER_DAY

            for sigma_g in GEOMETRIC_STANDARD_DEVIATIONS:
                median = median_for_residence(
                    target_seconds, sigma_g, particle_density, gas_density, gravity,
                    viscosity, mean_path, dust_height)
                bulk_velocity = mass_expectation(
                    median, sigma_g,
                    lambda diameter: settling_velocity(
                        diameter, particle_density, gas_density, gravity, viscosity, mean_path),
                    40)
                residence_days = dust_height / bulk_velocity / SECONDS_PER_DAY
                residence_error = abs(residence_days - target_days) / target_days
                maximum_residence_error = max(maximum_residence_error, residence_error)
                if sigma_g == 1.0:
                    maximum_monodisperse_error = max(
                        maximum_monodisperse_error, abs(median - monodisperse) / monodisperse)

                log_sigma = math.log(sigma_g)
                mass_median = median * math.exp(3.0 * log_sigma**2)
                effective_diameter = median * math.exp(2.5 * log_sigma**2)
                for composition, refractive_index in COMPOSITIONS:
                    coarse_ext, coarse_sca = distribution_optics(
                        median, sigma_g, particle_density, refractive_index, 384)
                    k_ext, k_sca = distribution_optics(
                        median, sigma_g, particle_density, refractive_index, 512)
                    quadrature_error = max(
                        abs(k_ext - coarse_ext) / k_ext,
                        abs(k_sca - coarse_sca) / k_sca)
                    maximum_quadrature_error = max(maximum_quadrature_error, quadrature_error)
                    writer.writerow({
                        "body": source["body"],
                        "target_residence_days": f"{target_days:.12g}",
                        "particle_density_kg_m3": source["particle_density_kg_m3"],
                        "viscosity_Pa_s": source["viscosity_Pa_s"],
                        "geometric_standard_deviation": f"{sigma_g:.12g}",
                        "monodisperse_diameter_um": f"{monodisperse * 1e6:.12g}",
                        "number_median_diameter_um": f"{median * 1e6:.12g}",
                        "mass_median_diameter_um": f"{mass_median * 1e6:.12g}",
                        "effective_diameter_um": f"{effective_diameter * 1e6:.12g}",
                        "number_median_to_monodisperse": f"{median / monodisperse:.12g}",
                        "composition": composition,
                        "refractive_index_real": f"{refractive_index.real:.12g}",
                        "refractive_index_imag": f"{refractive_index.imag:.12g}",
                        "bulk_residence_days": f"{residence_days:.12g}",
                        "relative_residence_error": f"{residence_error:.12g}",
                        "mass_extinction_m2_kg": f"{k_ext:.12g}",
                        "relative_to_game_430": f"{k_ext / GAME_MASS_EXTINCTION_M2_KG:.12g}",
                        "single_scattering_albedo": f"{k_sca / k_ext:.12g}",
                        "quadrature_relative_error": f"{quadrature_error:.12g}",
                    })
                    output_rows += 1

    require(output_rows == 144, "unexpected distribution row count")
    require(maximum_residence_error < 1e-11, "bulk residence inversion inaccurate")
    require(maximum_monodisperse_error < 2e-10, "monodisperse inversion mismatch")
    require(maximum_quadrature_error < 5e-4, "distribution optics quadrature not converged")


if __name__ == "__main__":
    main()
