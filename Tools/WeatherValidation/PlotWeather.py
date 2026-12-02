"""Plot cell-centred samples. Run WeatherMap first and pass its CSV and a PNG output path."""
import argparse
import csv
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

PLANETS = ["Meridian", "Ferrum", "Rime", "Cinder"]


def plot(data, target):
    figure, axes = plt.subplots(4, 3, figsize=(12, 9), layout="constrained")
    summary = [
        ("ground_K", "Surface temperature (K)", "inferno"),
        ("speed", "Horizontal wind (m/s)", "viridis"),
        ("airborne_dust_kg_m2", "Airborne dust (mg/m²)", "cividis"),
    ]
    for body, row in enumerate(axes):
        fields = [s for s in data if s["planet"] == body]
        def values(key):
            return np.array([s[key] for s in fields])
        x, y = values("lon_deg"), values("lat_deg")
        for ax, (key, title, palette) in zip(row, summary):
            if key == "speed":
                values_to_plot = np.hypot(values("wind_east_ms"), values("wind_north_ms"))
            else:
                values_to_plot = values(key) * (1e6 if key == "airborne_dust_kg_m2" else 1.)
            points = ax.scatter(x, y, c=values_to_plot, cmap=palette, s=17)
            ax.set(xlim=(-186, 186), ylim=(-96, 96), xticks=[-180, 0, 180], yticks=[-90, 0, 90])
            ax.tick_params(labelsize=8)
            bar = figure.colorbar(points, ax=ax, shrink=.76)
            bar.formatter.set_useOffset(False)
            if body == 0:
                ax.set_title(title)
            if body == 3:
                ax.set_xlabel("Longitude (°)")
        row[0].set_ylabel(f"{PLANETS[body]}\nLatitude (°)")
    figure.suptitle("Four planetary environments after one local rotation\n"
                    "290 cell centres per world • independent colour scales", fontsize=15)
    figure.savefig(target, dpi=150)
    plt.close(figure)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    with args.csv.open() as source:
        samples = [{key: float(val) for key, val in s.items()} for s in csv.DictReader(source)]
    plot(samples, args.output)
