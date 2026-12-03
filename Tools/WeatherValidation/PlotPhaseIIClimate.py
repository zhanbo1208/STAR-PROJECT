"""Plot verified Ferrum counterflows from PhaseIIClimate.py output."""
import csv
import sys
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt


def main(directory):
    with (directory / "ferrum.csv").open() as stream:
        rows = [r for r in csv.DictReader(stream) if r["config"] == "reference"
                and r["reference_K"] == "310.0"]
    figure, (flux, temperatures) = plt.subplots(2, 1, figsize=(8, 6.5), constrained_layout=True)
    for key, label, color in (
            ("true_net_W_m2", "Absolute enthalpy transport", "#15496d"),
            ("anomaly_W_m2", "310 K anomaly transport", "#c75c13"),
            ("matched_capacity_W_m2", "Balanced counterflow", "#26775c")):
        subset = [r for r in rows if r["rings"] == "6"]
        flux.plot([int(r["rotation"]) for r in subset], [float(r[key]) for r in subset],
                  color=color, label=label, lw=2)
    flux.axhline(0, color="#707070", lw=.7)
    flux.set(xlabel="Ferrum rotations", ylabel="Into night (W m⁻²)", title="Ferrum · 74 cells")
    flux.legend(frameon=False)
    colors = ("#15496d", "#c75c13", "#26775c")
    for rings, color in zip((6, 12, 24), colors):
        subset = [r for r in rows if r["rings"] == str(rings)]
        temperatures.plot([int(r["rotation"]) for r in subset],
                          [float(r["crossing_K"]) for r in subset], color=color, lw=2,
                          label=f"{2*rings*rings+2:,} cells")
    temperatures.axhline(310, ls="--", color="#606060", label="Authored 310 K reference")
    temperatures.set(xlabel="Ferrum rotations", ylabel="Zero-anomaly reference (K)")
    temperatures.legend(frameon=False, ncols=2)
    for axis in (flux, temperatures):
        axis.grid(axis="y", alpha=.2)
        axis.spines[["top", "right"]].set_visible(False)
    figure.savefig(directory / "ferrum_transport.png", dpi=145)
    plt.close(figure)


if __name__ == "__main__":
    main(Path(sys.argv[1]))
