# Owner-merged flight baseline compatibility

## Scope

Upstream `main` advanced from `c1f23bc` to merge commit `ea9d7d6` when PR #15 added
the independent `Playtests/OrbitsAndFlight` UE 5.8.4 project. The environment mission
was 58 commits ahead and two commits behind the new main. A trial merge found one
overlapping path: `README.md`. The resolution retains both the owner-merged flight-project
entry and the dynamic-environment documentation entry. No file inside the new project
was edited.

The upstream change contains 2,263 paths: 2,262 under `Playtests/OrbitsAndFlight` and
the root README. PR #15 reports that package revision 30 ran 74 tests, with 65 direct passes and
9 warning passes. It also states that later hatch, cruise-camera and distant-terrain
changes still require a complete packaged retest. This checkpoint does not reinterpret
that historical evidence as validation of the merged candidate.

## LFS inventory and resource bound

The owner-merged project introduces 1,706 LFS pointer paths referencing 1,703 unique
objects and 2,084,642,725 expected bytes. Its pointer types are:

| Type | Paths |
|---|---:|
| Unreal assets (`uasset`) | 1,075 |
| PNG | 329 |
| FBX | 154 |
| JPEG | 54 |
| WAV | 43 |
| Binary tables | 28 |
| Blender | 15 |
| OBJ | 6 |
| Unreal maps (`umap`) | 2 |

Together with the root project's 122 already verified LFS paths, the combined checkout
contains 1,828 pointer paths and 1,815 unique objects. Ten object IDs occur in both
scopes. The unique expected payload is 2,249,515,288 bytes. The earlier hosted verifier
proved availability only for the 122 root `Content/**` objects; it does not prove remote
availability of the 1,703 flight-project objects. Downloading roughly 2.25 GB merely to
repeat a Linux inventory was outside this mission's resource bound.

## Combined host validation

A no-commit trial merge was resolved in a disposable worktree before the dedicated
branch was changed. On that exact combined tree:

- the complete one-rotation four-world host runner passed;
- residence, distribution and visibility CSVs reproduced the committed files byte for
  byte;
- fresh-process four-body checkpoint replay passed, including schema 1/2 migration and
  eight atomic rejection cases;
- all 10 Windows evidence-parser tests passed;
- the historical gameplay preview smoke passed.

`git diff --check` reports pre-existing whitespace in owner-merged generated PDFs and
several flight-project sources. The mission does not rewrite those contributed files.
The resolved root README itself passes the whitespace check.

## Environment integration boundary

The new flight project already has an independent four-globe weather implementation,
its own save fields, a pawn-local `VisibilityM` calculation, local Redbank dust and a
renderer update through `SetWeatherDust`. The mission root instead owns the authoritative
environment subsystem and `SampleGreenPath`, while sharing its more configurable weather
kernel with Mission Guidance. Their direct weather headers and sources are not identical.

Do not replace the flight project's weather files wholesale. The first combined Windows
candidate must use a small, reviewed adapter or an intentional shared-kernel migration
that preserves the flight save schema, ephemeris-driven absorbed flux, Redbank local dust,
airframe sampling and existing automation behavior. Claude retains ownership of visual
materials and artistic haze choices.

## Exact native gate

On a graphics-capable Windows UE 5.8.4 machine:

1. Check out the exact mission head and run
   `git lfs pull --include="Content/**,Playtests/OrbitsAndFlight/**"`, followed by
   `git lfs fsck`. Confirm all 1,828 paths are payloads rather than pointer text. Record
   path, OID, expected size and server response for every unavailable object.
2. Build and package both the root project and `Playtests/OrbitsAndFlight`. For the
   flight project, run the complete `StarProject.` automation group and retain the test
   index. Require 74 or more executed tests, zero failed, zero not-run and zero in-process;
   explain every warning rather than counting it as a clean pass.
3. Run the mission's six-process Port/Field/Orbit restart and the flight project's
   `Tools/TestCheckpointRestart.ps1` on fresh slots.
4. Complete the express route and a piloted Meridian surface-to-station traversal. Log
   authoritative environment records below, inside and above the 3–7 km deck. Apply the
   numerical tolerances in [ParticleVisibility.md](ParticleVisibility.md).
5. Verify that the area-mean mineral column, flight project's local Redbank field and
   Claude's material residual each have one documented owner and are not double applied.

This is now the native release blocker. The Linux compatibility result establishes that
the upstream merge did not change the mission's numerical evidence; it does not claim a
successful Unreal build, LFS hydration or rendered integration.
