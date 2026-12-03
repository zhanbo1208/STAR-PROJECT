#!/usr/bin/env python3
"""Convert diagnostic particle extinction into altitude-dependent visibility bounds.

The candidate column mass is the mass implied by each world's unchanged authored
optical depth and the production 430 m2/kg coefficient.  This makes the result a
sensitivity envelope, not a proposed gameplay calibration.
"""

from __future__ import annotations

import argparse
import csv
import math
from pathlib import Path
import sys

from ParticleOptics import GAME_MASS_EXTINCTION_M2_KG, require


ALTITUDES_KM = (0.0, 3.0, 7.0)
HORIZONTAL_PATH_KM = 10.0
CONTRAST_THRESHOLD = 0.02
SOURCE_WORLDS = ("Meridian", "Ferrum", "Rime")


def load_world_columns(path: Path) -> dict[str, tuple[float, float]]:
    """Return authored optical depth and dust scale height for each source world."""
    worlds: dict[str, tuple[float, float]] = {}
    with path.open(newline="") as stream:
        for row in csv.DictReader(stream):
            body = row["body"]
            if body not in SOURCE_WORLDS:
                continue
            values = (float(row["authored_optical_depth"]),
                      float(row["dust_height_m"]))
            if body in worlds:
                require(all(math.isclose(a, b, rel_tol=0.0, abs_tol=1e-10)
                            for a, b in zip(worlds[body], values)),
                        f"inconsistent column metadata for {body}")
            else:
                worlds[body] = values
    require(tuple(worlds) == SOURCE_WORLDS, "missing source-world column metadata")
    return worlds


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("distribution_csv", type=Path)
    parser.add_argument("residence_csv", type=Path)
    args = parser.parse_args()
    worlds = load_world_columns(args.residence_csv)

    fields = (
        "body", "particle_density_kg_m3", "viscosity_Pa_s",
        "geometric_standard_deviation", "composition", "altitude_km",
        "mass_extinction_m2_kg", "relative_to_game_430",
        "authored_optical_depth", "game_implied_column_kg_m2",
        "candidate_column_optical_depth", "dust_height_km",
        "game_local_extinction_per_km", "candidate_local_extinction_per_km",
        "game_2pct_visibility_km", "candidate_2pct_visibility_km",
        "candidate_10km_horizontal_transmission",
        "candidate_remaining_vertical_optical_depth",
        "candidate_remaining_vertical_transmission",
    )
    writer = csv.DictWriter(sys.stdout, fieldnames=fields, lineterminator="\n")
    writer.writeheader()

    count = 0
    maximum_ratio_error = 0.0
    maximum_visibility_identity_error = 0.0
    with args.distribution_csv.open(newline="") as stream:
        for source in csv.DictReader(stream):
            body = source["body"]
            require(body in worlds, f"unexpected world {body}")
            authored_tau, dust_height_m = worlds[body]
            dust_height_km = dust_height_m / 1000.0
            mass_extinction = float(source["mass_extinction_m2_kg"])
            ratio = float(source["relative_to_game_430"])
            game_column = authored_tau / GAME_MASS_EXTINCTION_M2_KG
            candidate_tau = mass_extinction * game_column
            maximum_ratio_error = max(
                maximum_ratio_error,
                abs(candidate_tau / authored_tau - ratio) / ratio)

            for altitude_km in ALTITUDES_KM:
                vertical_factor = math.exp(-altitude_km / dust_height_km)
                game_extinction = authored_tau * vertical_factor / dust_height_km
                candidate_extinction = candidate_tau * vertical_factor / dust_height_km
                game_visibility = -math.log(CONTRAST_THRESHOLD) / game_extinction
                candidate_visibility = -math.log(CONTRAST_THRESHOLD) / candidate_extinction
                identity = candidate_visibility * ratio / game_visibility
                maximum_visibility_identity_error = max(
                    maximum_visibility_identity_error, abs(identity - 1.0))
                remaining_tau = candidate_tau * vertical_factor
                writer.writerow({
                    "body": body,
                    "particle_density_kg_m3": source["particle_density_kg_m3"],
                    "viscosity_Pa_s": source["viscosity_Pa_s"],
                    "geometric_standard_deviation": source[
                        "geometric_standard_deviation"],
                    "composition": source["composition"],
                    "altitude_km": f"{altitude_km:.12g}",
                    "mass_extinction_m2_kg": f"{mass_extinction:.12g}",
                    "relative_to_game_430": f"{ratio:.12g}",
                    "authored_optical_depth": f"{authored_tau:.12g}",
                    "game_implied_column_kg_m2": f"{game_column:.12g}",
                    "candidate_column_optical_depth": f"{candidate_tau:.12g}",
                    "dust_height_km": f"{dust_height_km:.12g}",
                    "game_local_extinction_per_km": f"{game_extinction:.12g}",
                    "candidate_local_extinction_per_km": f"{candidate_extinction:.12g}",
                    "game_2pct_visibility_km": f"{game_visibility:.12g}",
                    "candidate_2pct_visibility_km": f"{candidate_visibility:.12g}",
                    "candidate_10km_horizontal_transmission":
                        f"{math.exp(-candidate_extinction * HORIZONTAL_PATH_KM):.12g}",
                    "candidate_remaining_vertical_optical_depth": f"{remaining_tau:.12g}",
                    "candidate_remaining_vertical_transmission":
                        f"{math.exp(-remaining_tau):.12g}",
                })
                count += 1

    require(count == 432, "unexpected visibility-envelope row count")
    require(maximum_ratio_error < 2e-11, "column optical-depth identity failed")
    require(maximum_visibility_identity_error < 2e-11,
            "visibility scaling identity failed")


if __name__ == "__main__":
    main()
