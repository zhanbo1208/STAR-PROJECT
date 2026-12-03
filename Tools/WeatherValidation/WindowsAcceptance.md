# Windows atmospheric environment acceptance

Run these commands on a Windows graphics workstation from the root STAR-PROJECT checkout. The target is the root game's Win64 Development build on Unreal Engine 5.8.4. The reference engine changelist is 58902052. Install Python 3, Git LFS and the repository's Visual Studio C++ and Windows SDK dependencies. Use a checkout path in which the existing packaging script can create directory junctions.

To build the editor, cook the game, package the candidate and run the acceptance checks:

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
3. The driver calls `Tools/TestCheckpointRestart.ps1` separately, even after a suite failure. The script writes and reads Port, Field and Orbit journals in six game processes. Each process must exit successfully. Each log must contain one successful `ProcessRestart` result and one `SurveyRestartExercised` record matching the requested site, phase and run-specific profile. The engine emits this record from the journal test after exercising that phase. The ordinary suite's unphased test also returns success, so its result alone cannot verify a restart. The driver records the names of all six verified logs in `acceptance.json`. Packages built before phase records were added must be rebuilt from the candidate to provide this evidence.
4. A dedicated game process starts the existing `ExpressToExchange` test with a fresh profile, `-RouteAudit` and `-SurfaceMetricsOnly`. In this mode the player is placed at the airport, then the automated controller rides the express, walks to the lift and glass bridge, accepts the Quarry 04 dispatch and opens the journal. The driver requires a passing Unreal test report and an ordered per-frame trace from `01-Ride` to `15-Journal` in `express-route/frametimes.csv`. The ordinary suite invocation reports success even when this route is disabled. Route measurements include the simulated journey and omit movie capture.
5. `acceptance.json` records the outcome of each stage. A nonzero driver exit requires investigation. Defaults are 120 minutes for the editor build, 300 for packaging, 60 for the suite, 20 for the isolated express journey, and 90 seconds per individual restart process. Override the suite timeout with `--suite-minutes`. On timeout the runner terminates its own process tree. Preserve failed runs and compare against the original baseline before changing gameplay or test tolerances.

The automated basin, docking and city cases exercise simulated controls and scripted cameras. An unaided human playthrough and an interactive review of the day-night lighting remain separate evidence. See Epic's [Automation Test Framework report format](https://dev.epicgames.com/documentation/unreal-engine/review-test-results-in-unreal-engine).

Run `python Tools/WeatherValidation/WindowsAcceptanceTest.py` from the repository root to exercise both verifiers with synthetic evidence. The restart regressions use UTF-8 and UTF-16 traces with missing phases, mislabeled logs, mismatched runs and conflicting completion records. Route regressions check missing stages, invalid chronology, missing files and failed gameplay assertions. A real journal restore and express journey require the packaged game processes above.

The preflight records all missing tracked maps/assets and unhydrated LFS pointers in package_inputs. A failure to read Git provenance is recorded as a failed stage while other independent preflight work continues. See [the Windows Phase II evidence](../../Docs/EnvironmentValidation/WindowsPhaseII/README.md) for source, compiler and binary identities from a native build.
