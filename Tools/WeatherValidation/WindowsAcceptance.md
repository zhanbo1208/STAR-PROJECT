# Windows atmospheric environment acceptance

Run these commands on a Windows graphics workstation from the root STAR-PROJECT checkout. The target is the root game's Win64 Development build on Unreal Engine 5.8.4. The reference engine changelist is 58902052. Install Python 3, Git LFS and the repository's Visual Studio C++ and Windows SDK dependencies. Use a checkout path in which the existing packaging script can create directory junctions.

To build the editor, cook the game, package the candidate and run both checks:

```powershell
git lfs pull --include="Content/**"
py -3 Tools/WeatherValidation/WindowsAcceptance.py --engine "C:/Program Files/Epic Games/UE_5.8"
```

To test an existing package built from this candidate:

```powershell
py -3 Tools/WeatherValidation/WindowsAcceptance.py --game "D:/STAR-PROJECT/Build/Native/Windows/StarProject.exe"
```

Use the outer launcher in the root game's package. The build path records the checkout SHA and status, engine version, and runtime executable SHA-256. Reuse mode records the checkout and executable separately. Those identifiers alone do not establish package provenance. For release evidence retain the original cook log and package.

## Evidence and failure handling

Each invocation creates a fresh `Build/AtmosphereAcceptance/<date>-<id>/` directory. Supply `--output D:/Evidence` to choose another parent.

1. In build mode the driver calls `BuildEditor.ps1` and then `PackageWindows.ps1` in separate processes and archives this run's package. Their exit codes and logs cover editor build, UHT, game build, cooker and packaging. A missing LFS payload or toolchain error prevents that candidate from running.
2. The packaged game runs `Automation RunTests StarProject.` with a fresh survey profile and hardware rendering offscreen. The driver checks each discovered root C++ test declaration against Unreal's JSON report, including `Atmosphere.EnvironmentRuntime` and `Journal.EnvironmentCompatibility`. Missing, failed, skipped or incomplete cases fail validation. Warning counts are reported separately. Inspect `suite.log` and `suite-report/index.json` for assertions and timing. Some performance tests gate additional captures behind their own switches.
3. The driver calls `Tools/TestCheckpointRestart.ps1` separately, even after a suite failure. That script writes and reads Port, Field and Orbit journals in six game processes, checking each success marker and process exit code. Its test profiles are unique to the run. The driver verifies all six log files in `restart/`. The ordinary suite's ProcessRestart invocation has no write/read phase and cannot replace these checks.
4. `acceptance.json` records the outcome. A nonzero driver exit requires investigation. Defaults are 120 minutes for the editor build, 300 for packaging, 60 for the suite, and 90 seconds per individual restart process. Override the suite timeout with `--suite-minutes`. On timeout the runner terminates its own process tree. Preserve failed runs and compare against the original baseline before changing gameplay or test tolerances.

The automated basin, docking and city cases exercise simulated controls and scripted cameras. An unaided human playthrough and an interactive review of the day-night lighting remain separate evidence. See Epic's [Automation Test Framework report format](https://dev.epicgames.com/documentation/unreal-engine/review-test-results-in-unreal-engine).
