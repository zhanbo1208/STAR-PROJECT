"""Apply the opt-in orbital gallery to an isolated engineering or Meridian visual checkout."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile


HERE = Path(__file__).resolve().parent
ENGINEERING_FILES = ("Config/DefaultGame.ini", "StarProject.uproject",
                     "Source/StarProject/SurveyWorld.cpp", "Source/StarProject/SurveyWorld.h")


def prepare(project, visual, apply):
    if apply and project.resolve() in (HERE.parents[2], visual.resolve()):
        raise ValueError("Choose a separate engineering worktree for --apply.")
    if not (project / "Source/StarProject/PlanetEnvironmentSubsystem.h").is_file():
        raise ValueError("The engineering subsystem is required.")
    pinned = json.loads((HERE / "PinnedSources.json").read_text(encoding="utf-8"))
    inputs = {name: (project / name).read_bytes().replace(b"\r\n", b"\n") for name in ENGINEERING_FILES}
    for name, sha in pinned.items():
        if (project / name).exists():
            raise ValueError(f"The target already contains {name}. Use a fresh integration worktree.")
        data = (visual / name).read_bytes().replace(b"\r\n", b"\n")
        oid = hashlib.sha1(b"blob " + str(len(data)).encode() + b"\0" + data).hexdigest()
        if oid != sha:
            raise ValueError(f"Wrong PR 9 source revision for {name}.")
        inputs[name] = data
    with tempfile.TemporaryDirectory() as tmp:
        stage = Path(tmp)
        for name, data in inputs.items():
            path = stage / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
        subprocess.run(["git", "apply", "--no-index", "--whitespace=error", str(HERE / "EnvironmentGallery.patch")],
                       cwd=stage, check=True)
        if apply:
            for name in inputs:
                path = project / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes((stage / name).read_bytes())
    print(f"{'Applied' if apply else 'Verified'} {len(inputs)} gallery inputs. The playable Meridian cloud assets are untouched.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--project", type=Path, required=True)
    parser.add_argument("--visual", type=Path, required=True, help="PR 9 checkout at 4fd5ff93daaf8d87e2089d1d9c331cdf9266e9a5")
    parser.add_argument("--apply", action="store_true")
    args = parser.parse_args()
    prepare(args.project, args.visual, args.apply)

