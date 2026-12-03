"""Render the polar dust and thermal transport benchmarks from the checked CSVs."""
import csv
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
from matplotlib import pyplot as plt
from matplotlib.ticker import FuncFormatter

DATA = Path(__file__).resolve().parents[2] / "Docs/EnvironmentValidation"
RINGS = (6, 12, 24)
INK = "#243445"
BLUE = "#00659a"
ORANGE = "#af470d"


def read_rows(filename):
    with (DATA / filename).open(newline="", encoding="utf-8") as source:
        return list(csv.DictReader(source))


def series(rows, field, **filters):
    matches = [r for r in rows if all(r[k] == v for k, v in filters.items())]
    ordered = sorted(matches, key=lambda row: int(row["rings"]))
    if [int(row["rings"]) for row in ordered] != list(RINGS):
        raise ValueError(f"Expected one value per resolution for {field}, {filters}")
    return [float(row[field]) for row in ordered]


def main():
    dust = read_rows("dust_advection.csv")
    heat = read_rows("tilted_heat.csv")
    plt.rcParams.update({"font.family": "DejaVu Sans", "font.size": 9, "text.color": INK,
                         "axes.labelcolor": INK, "xtick.color": INK, "ytick.color": INK,
                         "svg.fonttype": "none", "svg.hashsalt": "star-project-transport"})
    fig, axes = plt.subplots(1, 3, figsize=(10.8, 3.75))
    fig.subplots_adjust(left=.064, right=.981, top=.72, bottom=.225, wspace=.31)
    title = "Polar transport on Meridian"
    fig.text(.038, .917, title, size=19, weight="bold")
    titles = ("Dust peak retained", "Dust centroid error", "Air temperature error")
    subtitles = ("After one full circuit", "After one quarter circuit", "Global RMS after a 120° transit")
    for ax, heading, subtitle in zip(axes, titles, subtitles):
        ax.text(0., 1.16, heading, transform=ax.transAxes, fontsize=12, weight="bold")
        ax.text(0., 1.045, subtitle, transform=ax.transAxes, fontsize=9)
        ax.set_xlim(-.12, 2.12)
        ax.set_xticks(range(3), [f"{2*r*r+2:,}" for r in RINGS])
        ax.set_xlabel("Grid cells", labelpad=5)
        ax.grid(axis="y", color="#d9e0e6", lw=.7)
        ax.set_axisbelow(True)
        ax.tick_params(length=0, pad=4)
        for side in ("left", "top", "right"):
            ax.spines[side].set_visible(False)
        ax.spines["bottom"].set_color("#8796a1")
    specs = [(0, "full_turn_peak_retention", 100., "%", [0, 10, 20, 30, 40]),
             (1, "quarter_centroid_error_deg", 1., "°", [0, 4, 8, 12, 16])]
    for panel, field, scale, unit, ticks in specs:
        ax = axes[panel]
        ax.set_ylim(0, ticks[-1])
        ax.set_yticks(ticks)
        ax.yaxis.set_major_formatter(FuncFormatter(lambda y, pos, u=unit: f"{y:g}{u}"))
        for method, name, color, marker, line in (
                ("donor", "Donor cell", BLUE, "o", "-"),
                ("flux_corrected", "Flux corrected", ORANGE, "s", "--")):
            values = [v*scale for v in series(dust, field, axis="y", method=method)]
            ax.plot(range(3), values, color=color, marker=marker, ls=line, lw=2, ms=5, label=name)
            ax.annotate(f"{values[1]:.1f}{unit}", (1, values[1]),
                        xytext=(0, -13 if method == "donor" else 7), textcoords="offset points",
                        ha="center", color=color, fontsize=9, weight="bold")
    thermal = series(heat, "rms_K", face_rule="centre", wind_m_s="60", steps="2048")
    axes[2].set_ylim(0, 2.)
    axes[2].set_yticks([0., .5, 1., 1.5, 2.])
    axes[2].yaxis.set_major_formatter(FuncFormatter(lambda y, pos: f"{y:g} K"))
    axes[2].plot(range(3), thermal, color=INK, marker="D", lw=2, ms=5, label="Default heat transport")
    axes[2].annotate(f"{thermal[1]:.2f} K", (1, thermal[1]), xytext=(8, 8),
                     textcoords="offset points", color=INK, weight="bold")
    handles = axes[0].lines + axes[2].lines
    fig.legend(handles, [h.get_label() for h in handles], loc="lower center",
               bbox_to_anchor=(.5, .016), frameon=False, ncol=3, handlelength=2.6, columnspacing=2.)
    description = ("Polar dust and thermal transport at 74, 290 and 1154 cells. "
                   "On the 290-cell grid flux correction retains 19.9% of the dust peak compared "
                   "with 6.4% for donor cell, while the quarter-turn centroid error rises from "
                   "4.7 to 6.6 degrees. The default thermal RMS error is 1.05 kelvins.")
    out = DATA / "transport_accuracy.svg"
    fig.savefig(out, metadata={"Date": None, "Title": title, "Description": description})
    plt.close(fig)
    # Supply a native SVG accessible name in addition to Matplotlib's RDF metadata.
    svg = out.read_text(encoding="utf-8").replace("<svg ", '<svg role="img" aria-labelledby="title description" ', 1)
    svg = svg.replace("<title>", '<title id="title">', 1)
    svg = svg.replace("</title>", f'</title>\n <desc id="description">{description}</desc>', 1)
    svg = "\n".join(line.rstrip() for line in svg.splitlines()) + "\n"
    out.write_text(svg, encoding="utf-8")


if __name__ == "__main__":
    main()
