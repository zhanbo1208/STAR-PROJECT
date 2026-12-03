"""Verify the shipped atlas cell picker against compiled FGlobe on all three resolutions."""
import os
from pathlib import Path
import subprocess
import tempfile

VERIFY = """
const fs = require("node:fs");
const atlas = require(process.argv[1]);
const lines = fs.readFileSync(0, "utf8").trim().split(/\\r?\\n/);
let centers = 0, points = 0, max = 0;
for (const line of lines) {
    const [kind, ...values] = line.split(",");
    const [rings, index, x, y, z] = values.map(Number);
    if (kind === "center") {
        const normal = atlas.center(rings, index);
        const error = Math.hypot(normal[0] - x, normal[1] - y, normal[2] - z);
        if (!(error < 4e-14)) throw Error("centre does not match kernel: " + line);
        max = Math.max(max, error);
        centers++;
    } else if (kind === "point") {
        const got = atlas.indexAt(rings, x, y);
        if (got !== index) throw Error("boundary ownership mismatch: " + line + " browser=" + got);
        points++;
    } else {
        throw Error("malformed oracle row");
    }
}
if (centers !== 1518 || points !== 4*(7*12 + 13*24 + 25*48) + 51) throw Error("coverage");
console.log(centers + " native centres and " + points + " native cell assignments passed. Max vector error " + max);
"""


def main():
    here = Path(__file__).resolve().parent
    root = here.parents[1]
    source = root / "Source" / "StarProject"
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / ("atlas_oracle.exe" if os.name == "nt" else "atlas_oracle")
        subprocess.run([os.environ.get("CXX", "c++"), "-std=c++20", "-O2", "-I", here / "Standalone", "-I", source,
                        here / "AtlasGridOracle.cpp", source / "SurveyWeather.cpp", source / "SurveyAtmosphereModel.cpp",
                        "-o", exe], check=True)
        data = subprocess.check_output([exe], timeout=30)
    subprocess.run(["node", "-e", VERIFY, root / "Preview" / "Observatory" / "data.js"], input=data, check=True)


if __name__ == "__main__":
    main()
