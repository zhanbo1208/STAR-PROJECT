# Four-planet environment mission report

## A. Executive summary

The root game now has one clock and four independent weather states, backed by the expedition's solver. This branch adds root runtime integration, corrected dynamic-column hydrostatics, bounded transport, deterministic replay, quantitative diagnostics and a renderer interface. Default operation and temperature/pressure inputs remain tied to the existing four authored worlds. Linux numerical validation is complete for the reported scenarios. A Windows game run is the next release gate.

## B. Repository status

The baseline is upstream `c1f23bcf846ee7434c0ff124ebc315e0a0a1fd71`. The review branch is `codex/dynamic-planetary-environment`; see [draft PR #13](https://github.com/zhanbo1208/STAR-PROJECT/pull/13) for its current head. The owner controls merging. The Linux checkout and GitHub use matching Git trees. The GitHub Git Data API recreated local checkpoint commits with service-side authorship/timestamps, so local and published commit IDs can differ. Binary assets from the game were not modified.

## C. Scientific research

The existing column formulation and equal-area globe provide continuity with the project’s established physics. A reduced horizontal weather model supports all four worlds at gameplay cost. Fully compressible 3-D dynamics and an additional vertical prognostic layer need separate physical calibration. Sources actually consulted include NCAR's primitive-equation treatment, NIST gas phase data, MITgcm transport documentation, the E3SM solid-body transport benchmark, and published Rayleigh cross-sections. See the linked derivations, assumptions and applicability bounds in [AtmosphereNumericalMethods.md](AtmosphereNumericalMethods.md).

## D. Mathematical implementation

The evolved column stores species mass, enthalpy, dust and horizontal velocity. Conservative face exchange transfers equal and opposite fluxes between neighbors; an outgoing advective/diffusive CFL bound limits substeps. The surface exchanges sensible and latent heat with the atmosphere. Diagnostic vertical gas pressure is recovered with altitude-dependent gravity and local temperature/composition; gravity remains available above the gas cutoff. Surface condensed inventory does not specify a cloud layer aloft.

## E. Software architecture

See [DynamicPlanetaryEnvironment.md](DynamicPlanetaryEnvironment.md) for the frame-to-sample path and [AtmosphereCheckpoints.md](AtmosphereCheckpoints.md) for the full serialization contract. One root world subsystem advances four 290-cell globes at 15 s intervals. A caller can sample any body at explicit local coordinates. Prime-meridian and pole conventions are defined in the [interface](AtmosphereRenderingInterface.md). Weather fields use the latest integrated state, interpolated in space; illumination and cloud phase advance within the step. The journal supports legacy snapshots and rejects corrupted updates before touching the live globes.

## F. Validation

All four default globes completed 100 of their own rotations, three million fixed steps total. Relative inventory drift peaked at 6.98e-13. The native host checkpoint ran in two processes and reproduced the continued four-body trajectory and cloud drift. The standalone replay also covered a frame stall, pause and different render rates. All twelve body/resolution timestep-refinement cases passed. The zonal wave RMS error fell from 3.48e-4 to 1.95e-4 to 1.05e-4 kg/m² over 74, 290 and 1,154 cells. See [experiments and timing](AtmosphereValidation.md), [numerical outputs](EnvironmentValidation/Numerics/) and [zonal tracer results](EnvironmentValidation/zonal_transport.csv). A tilted full-turn compact plume loses most of its peak; localized gameplay dust requires a separate scale and physical budget.

An [opt-in face-wind quadrature](EnvironmentValidation/FaceQuadrature/README.md) reduced the production kernel’s constant-tracer error after a full tilted rotation from 1.327% to 3.03e-14, with paired medium-grid cost 17.99 → 19.45 μs per step. It reduced spurious divergence for a nonrigid flow, but had little effect on the compact plume’s RMS error. It is selectable for numerical studies; the stored game configuration continues to use the reference rule.

## G. Performance

A complete default 15 s step on one planet averaged 20.79–31.94 μs in the reference Linux host run. Four medium globes used 494,720 bytes on the final opt-in-capable build (494,624 before adding the optional stencil container) of measured host object/array capacity and 111,360 bytes of serialized column doubles; journal and engine overhead are additional. Default full-column altitude sampling averaged 0.27–0.31 μs per query. These CPU measurements exclude the game thread scheduler, GPU and disk. Profile frame tails on target hardware with catch-up active before selecting a production quality setting.

## H. Gameplay integration

Source integrations include the root V cockpit/foot instrument, time-driven photosphere, directional light and fixed star field, global aerosol optics and normal checkpoint entry points. The equilibrium column remains in service for existing gameplay-critical pressure and flight calibration. The historical browser preview smoke passed. Surface flight, docking, UI layout, four-skid contact, transit, quantum guidance and cloud appearance in the actual game require a Windows build.

## I. Windows build

The Linux runner has a C++ compiler and Git LFS. It lacks the matching UE 5.8.4 Win64 editor, UHT, SDK, cooked asset payloads and graphics-equipped Windows session. No UE build, shader cook, package, pilot traversal or native journal restart result is claimed for this revision. The cook staging fix includes the shared solver sources. [WindowsAcceptance.md](../Tools/WeatherValidation/WindowsAcceptance.md) describes the driver for a fresh build or an existing package, required tests, logs and failure behavior.

## J. Claude integration handoff

Use the documented typed adapter for PR #10 and the environment snapshot. The root environment owns simulated time and the persisted anchor-wind displacement; consume these directly in the visual component. Keep global Mie scaling attached to the area mean and draw only the residual haze locally. The existing cloud deck is authored. Integration trials against the recorded heads found textual conflicts with #10 (`SurveyWorld.cpp`) and #9 (`SurveyWorld.cpp` and `Config/DefaultGame.ini`). Resolve against the current head, deliberately choose how the two cloud renderers share mineral opacity, cook #10's dynamic assets, and run the atmosphere suite in a packaged build. See [AtmosphereRenderingInterface.md](AtmosphereRenderingInterface.md).

## K. Remaining research and next acceptance

1. Build on a graphics-capable Windows UE 5.8.4 host. Verify the full suite and Port/Field/Orbit restarts. Then fly from Meridian's surface through the 3–7 km deck toward the station using normal controls. Record calibration, lighting/cockpit agreement, docking and saves; identify any camera-only evidence separately. Repeat with Claude's adapter and cooked materials on the exact combined revisions.
2. Default winds on Meridian, Ferrum and Rime do not sustain their suspended mineral loads in the 100-rotation scenarios. Decide on physically budgeted emission and deposition inputs for long-term haze and validate them against constraints from the intended worlds. Ground nitrogen/CO₂ phase exchange alone supplies no airborne water cloud inventory.
3. The [first-rotation heat ledger](EnvironmentValidation/thermal_budget.csv) now closes the default four-body global thermal budget. A [manufactured regional heat wave](EnvironmentValidation/regional_heat.csv) now measures single-step zonal advection error (13.1–13.2% on the default grid). The [first-rotation terminator audit](EnvironmentValidation/day_night_heat.csv) measures signed day/night enthalpy transport in the evolving four-body reference at three resolutions. Ferrum exports air enthalpy from night to day in every one of [32 successive rotations on all three grids](EnvironmentValidation/ferrum_heat_series.csv). The component relative to the authored 310 K reference has the opposite sign. Equilibrated transport, tilted trajectories and unresolved mixing remain open. The global kernel can supply boundary data to a terrain-aware local dust model. The [Redbank host probe](EnvironmentValidation/redbank_plume.csv) validates the expedition’s existing walking-scale plume with evolving Ferrum wind. Its load/air/deposit reservoirs are closed locally. The [open-boundary experiment](EnvironmentValidation/redbank_exchange.csv) books incoming and outgoing dust to the cells containing the actual Redbank boundary faces; four resolutions exercise both distinct and shared parent cells. The [fresh-process mine replay](EnvironmentValidation/redbank_replay.csv) covers open-inventory gain and loss with the Ferrum parent globe. Physical shallow-layer calibration and coupled serialization in the expedition’s Unreal journal are pending before gameplay integration.
4. An upper prognostic layer, local terrain heating and adaptive regional refinement remain research items. The four-globe synchronous reference has predictable step cost. Introduce asynchronous or far-body scheduling only if a matched profiler trace justifies the additional replay complexity.

## L. Reproduction

From the repository root, use Python 3, a C++20 compiler and zlib development headers for the Linux host checks. NumPy and Matplotlib are required for the independent oracle and maps. The output directory in these examples is disposable.

```sh
python3 Tools/WeatherValidation/run.py /tmp/star-weather --rotations 10
python3 Tools/WeatherValidation/run.py /tmp/star-weather-stress --rotations 100
python3 Tools/WeatherValidation/Checkpoint/run.py
python3 Tools/WeatherValidation/TiltedTracer.py
python3 Tools/WeatherValidation/map.py /tmp/star-weather-maps
c++ -std=c++20 -O2 -I Tools/WeatherValidation/Standalone -I Source/StarProject \
  Source/StarProject/SurveyAtmosphereModel.cpp Source/StarProject/SurveyWeather.cpp \
  Tools/WeatherValidation/TransportExperiment.cpp -o /tmp/star-tracer
/tmp/star-tracer
node Preview/smoke.cjs
```

On Windows, hydrate the tracked Unreal assets with `git lfs pull`, then use the matching UE installation:

```powershell
py -3 Tools/WeatherValidation/WindowsAcceptance.py --engine "C:/Program Files/Epic Games/UE_5.8"
```
