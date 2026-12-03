"""Prepare the pinned Meridian visual consumer inside a separate engineering checkout."""
import argparse
import hashlib
from pathlib import Path
import re
import subprocess
import tempfile


VISUAL_REVISION = "ec7904283bb7a7c71fc7a1b28ab175e3182624c3"
PATCH = Path(__file__).with_name("EnvironmentIntegration.patch")
VISUAL_SOURCE = (
    "Source/StarProject/AtmosphereVisuals.h", "Source/StarProject/AtmosphereVisuals.cpp",
    "Source/StarProject/Tests/AtmosphereVisualConfig.cpp", "Source/StarProject/Tests/AtmosphereViews.cpp",
    "Tools/CloudNoise/Generate.py", "Tools/CreateMeridianCloud.py", "Tools/SurfaceShaders/MeridianCloud.ush",
    "Tools/CaptureAtmosphereViews.ps1", "Tools/AnalyzeCloudFilm.py", "Tools/ComposeAtmosphereComparison.py",
)
VISUAL_CONTENT = tuple("Content/Survey/Atmosphere/" + name + ".uasset" for name in (
    "M_MeridianCloud", "T_CloudNoiseAtlas", "VT_CloudNoise"))
ENGINEERING_SOURCE = ("Config/DefaultGame.ini", "Source/StarProject/SurveyWorld.h",
                      "Source/StarProject/SurveyWorld.cpp", "Source/StarProject/Tests/BasinTraverse.cpp")


def blob(repo, revision, path):
    return subprocess.check_output(["git", "-C", str(repo), "show", f"{revision}:{path}"])


def prepare(project, visual, apply):
    if apply and project.resolve() in (PATCH.resolve().parents[3], visual.resolve()):
        raise ValueError("Choose a separate integration worktree for --apply.")
    if not (project / "Source/StarProject/PlanetEnvironmentSubsystem.h").is_file():
        raise ValueError("Target must contain the engineering environment subsystem.")
    inputs = {}
    for name in ENGINEERING_SOURCE:
        content = (project / name).read_bytes().replace(b"\r\n", b"\n")
        if content != blob(project, "HEAD", name).replace(b"\r\n", b"\n"):
            raise ValueError(f"Target has a local change to {name}. Preserve it in a commit first.")
        inputs[name] = content
    for name in VISUAL_SOURCE:
        inputs[name] = blob(visual, VISUAL_REVISION, name)
    for name in VISUAL_CONTENT:
        pointer = blob(visual, VISUAL_REVISION, name)
        digest = re.search(rb"^oid sha256:([0-9a-f]{64})$", pointer, re.M)[1].decode()
        size = int(re.search(rb"^size (\d+)$", pointer, re.M)[1])
        data = (visual / name).read_bytes()
        if len(data) != size or hashlib.sha256(data).hexdigest() != digest:
            raise ValueError(f"Hydrate the pinned visual worktree's {name} with Git LFS.")
        inputs[name] = data
    for name in (*VISUAL_SOURCE, *VISUAL_CONTENT):
        if (project / name).exists():
            raise ValueError(f"Target already contains {name}. Start from a fresh engineering checkout.")
    with tempfile.TemporaryDirectory() as temp:
        stage = Path(temp)
        for name, content in inputs.items():
            dest = stage / name
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(content)
        subprocess.run(["git", "apply", "--no-index", "--whitespace=error", str(PATCH)], cwd=stage, check=True)
        if apply:
            for name in inputs:
                dest = project / name
                dest.parent.mkdir(parents=True, exist_ok=True)
                dest.write_bytes((stage / name).read_bytes())
    print(f"{'Applied' if apply else 'Verified'} {len(inputs)} inputs, including three SHA-256-verified authored assets.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--project", type=Path, required=True, help="Engineering checkout (separate worktree for --apply)")
    parser.add_argument("--visual", type=Path, required=True, help="Hydrated PR 10 checkout containing the pinned commit")
    parser.add_argument("--apply", action="store_true", help="Write the complete verified overlay into --project")
    options = parser.parse_args()
    prepare(options.project, options.visual, options.apply)

