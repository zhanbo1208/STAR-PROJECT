"""Plot published regional traces. Requires matplotlib; the solver does not."""
import argparse
import csv
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
from matplotlib import pyplot as plt


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path, help="directory produced by run.py")
    parser.add_argument("output", type=Path, help="output SVG or PNG")
    args = parser.parse_args()
    with (args.data / "regional.csv").open(newline="") as handle:
        rows = [r for r in csv.DictReader(handle) if r["scenario"] == "gust"]
    times = sorted({int(r["s"]) for r in rows})
    if not times:
        parser.error("gust records unavailable")
    hours = [t/3600 for t in times]
    plt.rcParams.update({"svg.fonttype": "none", "svg.hashsalt": "star-layered-v1",
                         "font.size": 9, "axes.spines.top": False, "axes.spines.right": False})
    fig, (mass, haze) = plt.subplots(1, 2, figsize=(8.4, 3.5), layout="constrained")
    for grain, color, label in [("fine", "#176785", "2 µm"), ("coarse", "#aa4c28", "12 µm")]:
        values = [sum(float(r[grain+"_lower_kg_m2"]) + float(r[grain+"_upper_kg_m2"])
                      for r in rows if int(r["s"]) == t) for t in times]
        mass.plot(hours, values, color=color, label=label, marker=".", markersize=3)
    mass.set(title="Suspended mineral across four boxes", ylabel="Sum of column loads (kg/m²)")
    for box, color, label in [(0, "#6f527d", "Gust source"), (1, "#48704a", "Downwind box")]:
        values = {int(r["s"]): float(r["local_extinction_m_inv"])*1000.
                  for r in rows if int(r["box"]) == box}
        haze.plot(hours, [values[t] for t in times], color=color, label=label, marker=".", markersize=3)
    haze.set(title="Lower-layer optical extinction", ylabel="Extinction coefficient (1/km)")
    for ax in [mass, haze]:
        ax.axvspan(0, .5, color="#888888", alpha=.14, zorder=0)
        ax.set(xlabel="Elapsed time (h)", xlim=(0, 12), ylim=(0, None))
        ax.legend(frameon=False)
        ax.grid(axis="y", alpha=.16)
    meta = {"Date": None} if args.output.suffix.lower() == ".svg" else {}
    fig.savefig(args.output, dpi=150, metadata=meta)


if __name__ == "__main__":
    main()

