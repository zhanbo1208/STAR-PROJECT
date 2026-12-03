"""Measure CPU kernels and verify determinism for a fixed four-worker experiment."""
import argparse
import csv
import io
import math
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    here = Path(__file__).resolve().parent
    source = here.parents[1] / "Source" / "StarProject"
    cxx = os.environ.get("CXX", "c++")
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / ("cost.exe" if os.name == "nt" else "cost")
        stage = Path(tmp)
        for name in ("SurveyEnvironmentSave.h", "SurveyEnvironmentSave.cpp"):
            shutil.copyfile(source / name, stage / name)
        for name in ("PlanetEnvironmentSubsystem.h", "SurveyEnvironmentSave.generated.h", "SurveyCoordinates.h", "Misc/Crc.h"):
            header = stage / name
            header.parent.mkdir(exist_ok=True)
            header.write_text('#include "Adapter.h"\n', encoding="utf8")
        subprocess.run([cxx, "-std=c++20", "-O2", "-pthread", "-I", stage, "-I", here / "Checkpoint",
                        "-I", here / "Standalone", "-I", source,
                        here / "PhaseIICost.cpp", source / "SurveyWeather.cpp", source / "SurveyAtmosphereModel.cpp",
                        stage / "SurveyEnvironmentSave.cpp", "-lz", "-o", exe], check=True)
        data = subprocess.check_output([exe], text=True, timeout=180)
    operations = {"init_and_destroy_4", "step_4_serial", "step_4_fixed_workers", "pack_reused_4", "pack_fresh_4",
                  "validate_columns_4", "unpack_validated_4", "point_at_2km_1", "optical_path32_1", "backlog_8x4_serial"}
    rows = list(csv.DictReader(io.StringIO(data)))
    expected = {(str(c), op) for c in (74, 290, 1154) for op in operations}
    expected.update({("290", op) for op in ("schema3_capture_crc_4", "schema3_validate_crc_4", "schema3_restore_4")})
    if len(rows) != len(expected) or {(r["cells_per_body"], r["operation"]) for r in rows} != expected:
        raise ValueError("incomplete cost matrix")
    for r in rows:
        median, p95 = float(r["p50_us"]), float(r["p95_us"])
        if not (math.isfinite(p95) and 0 < median <= p95 and int(r["samples"]) == 31):
            raise ValueError("invalid timing distribution")
        if int(r["packed_bytes_4"]) != 4 * 12 * 8 * int(r["cells_per_body"]):
            raise ValueError("wrong serialized size")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(data.encode("ascii"))
    print(f"{len(rows)} timing groups and three deterministic scheduling comparisons passed.")


if __name__ == "__main__":
    main()
