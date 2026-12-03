# Four-planet environment mission report

## A. Executive summary

The [full mission and acceptance criteria](AtmosphereMission.md) remain active. The latest physical checkpoint integrates ten-year settling and exact-sphere 550 nm extinction over lognormal size modes. Broadening the mode to geometric width 2.0 forces the number median to 15–19% of the monodisperse diameter, but Meridian and Rime remain at least 1.59 times more opaque per unit mass than the current 430 m²/kg coefficient; Ferrum remains strongly composition-dependent. Distribution width therefore does not supply one universal physical closure. Remote Git LFS object loss is cleared: all 122 root assets, including the 75 previously recorded as missing, were hash-verified. The Linux checkout remains unhydrated and lacks UE/Windows, so build, cook and real-game acceptance remain open. Defaults remain tied to the existing four authored worlds; the aerosol studies are diagnostic only.

## B. Repository status

This continuation resumed from published review checkpoint `c790f27abf9d21a1a2a8ab5db0bcbde482a8a75c`. The game baseline remains upstream `c1f23bcf846ee7434c0ff124ebc315e0a0a1fd71`. The review branch is `codex/dynamic-planetary-environment`; see [draft PR #13](https://github.com/zhanbo1208/STAR-PROJECT/pull/13) for its current head. The concurrent climate, Meridian visual and orbit-gallery branches remained at `7e21e6a`, `650a445` and `9bcba52`. Their implementation and assets were not merged. The distribution experiment consumes the committed residence table and exact-sphere helper without touching renderer files. The owner controls merging. The Linux checkout and GitHub began this checkpoint at matching Git trees. The GitHub Git Data API can recreate local checkpoint commits with service-side authorship/timestamps, so local and published commit IDs can differ.

## C. Scientific research

The existing column formulation and equal-area globe provide continuity with the project’s established physics. A reduced horizontal weather model supports all four worlds at gameplay cost. Fully compressible 3-D dynamics and an additional vertical prognostic layer need separate physical calibration. Sources actually consulted include NCAR's primitive-equation treatment, NIST gas phase data, MITgcm transport documentation, the E3SM solid-body transport benchmark, and published Rayleigh cross-sections. See the linked derivations, assumptions and applicability bounds in [AtmosphereNumericalMethods.md](AtmosphereNumericalMethods.md).

The optical query uses line-integrated Beer–Lambert attenuation at 550 nm. The terrain experiment computes the overlap of a parent exponential mineral profile and a shallow road-capture model. The road geometry is measured from source and its capture efficiency is a modeling assumption. The transport investigation pairs an analytic solid rotation with a multidimensional flux limiter. [Optical reference and comparisons](EnvironmentValidation/OpticalPaths.md) · [Redbank model and terrain](EnvironmentValidation/RedbankLayer.md) · [Flux correction and source](EnvironmentValidation/DustAdvection.md)

## D. Mathematical implementation

The evolved column stores species mass, enthalpy, dust and horizontal velocity. Conservative face exchange transfers equal and opposite fluxes between neighbors; an outgoing advective/diffusive CFL bound limits substeps. The surface exchanges sensible and latent heat with the atmosphere. Diagnostic vertical gas pressure is recovered with altitude-dependent gravity and local temperature/composition; gravity remains available above the gas cutoff. Surface condensed inventory does not specify a cloud layer aloft.

A new controlled thermal experiment isolates simultaneous sensible-heat exchange and transport by prescribing a 280 K surface and steady rotating wind. The exact cell-average temperature is a rotating, exponentially damped dipole. This comparison tests signs, magnitudes and polar errors. An opt-in dust operator limits equal-and-opposite antidiffusive transfers against the combined requests of all faces of each cell. The standard thermal and mineral configurations retain their original transport scheme. [Heat derivation and controls](EnvironmentValidation/TiltedHeat.md) · [Dust bounds and tests](EnvironmentValidation/DustAdvection.md)

## E. Software architecture

See [DynamicPlanetaryEnvironment.md](DynamicPlanetaryEnvironment.md) for the frame-to-sample path and [AtmosphereCheckpoints.md](AtmosphereCheckpoints.md) for the full serialization contract. One root world subsystem advances four 290-cell globes at 15 s intervals. A caller can sample any body at explicit local coordinates. Prime-meridian and pole conventions are defined in the [interface](AtmosphereRenderingInterface.md). Weather fields use the latest integrated state, interpolated in space; illumination and cloud phase advance within the step. The journal supports legacy snapshots and rejects corrupted updates before touching the live globes.

The root subsystem exposes `SampleGreenPath` for a same-body pair of body-local centimetre endpoints. It integrates a frozen regional weather field and the map opacity multiplier. Root save schema 3 captures the initial body-fixed stellar direction. The two earlier weather schemas restore using the map bearing. The host reader also accepts golden CRCs generated by the previous code. [Renderer contract](AtmosphereRenderingInterface.md) · [Save format](AtmosphereCheckpoints.md)

## F. Validation

All four default globes completed 100 of their own rotations, three million fixed steps total. Relative inventory drift peaked at 6.98e-13. The native host checkpoint ran in two processes and reproduced the continued four-body trajectory and cloud drift. The standalone replay also covered a frame stall, pause and different render rates. All twelve body/resolution timestep-refinement cases passed. The zonal wave RMS error fell from 3.48e-4 to 1.95e-4 to 1.05e-4 kg/m² over 74, 290 and 1,154 cells. See [experiments and timing](AtmosphereValidation.md), [numerical outputs](EnvironmentValidation/Numerics/) and [zonal tracer results](EnvironmentValidation/zonal_transport.csv). A tilted full-turn compact plume loses most of its peak; localized gameplay dust requires a separate scale and physical budget.

An [opt-in face-wind quadrature](EnvironmentValidation/FaceQuadrature/README.md) reduced the production kernel’s constant-tracer error after a full tilted rotation from 1.327% to 3.03e-14, with paired medium-grid cost 17.99 → 19.45 μs per step. It reduced spurious divergence for a nonrigid flow, but had little effect on the compact plume’s RMS error. It is selectable for numerical studies; the stored game configuration continues to use the reference rule.

The updated candidate reproduced every physical field of the committed 100-rotation CSV at stored precision, plus 19 deterministic host reports byte for byte. The maximum relative inventory drift was 6.97335e−13. A second host process with a different map sun reproduced all four continued weather grids, clock and cloud displacement. Eight invalid snapshots were rejected atomically. Both legacy weather schemas passed migration. [Current century run](EnvironmentValidation/century_replay.csv)

![Polar plume accuracy and thermal error measured at three grid resolutions](EnvironmentValidation/transport_accuracy.svg)

| New experiment | Measured result |
|---|---|
| Polar thermal anomaly | Default-grid RMS error 1.050 K. Refining the grid from 290 to 1,154 cells reduced it to 0.597 K. [11 cases](EnvironmentValidation/tilted_heat.csv) |
| Suspended mineral plume | With the same prescribed winds, the optional limiter improved compact-plume L1 error in all nine grid/route pairs. On the 290-cell pole-crossing route, peak retention increased from 6.44% to 19.91%. Quarter-turn centroid error rose from 4.75° to 6.58°. [18 runs](EnvironmentValidation/dust_advection.csv) |
| Regional optical depth | On the tested 32-panel radial and limb queries, maximum relative errors were 0.3614% and 0.000892%, respectively. [48 comparisons](EnvironmentValidation/optical_paths.csv) |
| Terrain-driven ore-road experiment | 928 samples of the detailed Ferrum inlet terrain yielded heights of 0.954–2.536 m above datum. With the experimental capture profile, the 290-cell parent exchanged 0.045016 kg into the road and 1.213257 kg out over ten crusher cycles. [Geometry and fluxes](EnvironmentValidation/redbank_terrain.csv) |
| Ore-road capture sensitivity | Across three matched vertical profiles, profile shape changed import by at most 1.534% at a fixed tested depth. Varying the unresolved effective depth from 0.25 to 30 m changed import by a factor of 118.17. All 18 scenarios remained net exporters. [Assumptions and evidence](EnvironmentValidation/RedbankSensitivity.md) |
| Century aerosol support budget | Untouched Meridian, Ferrum and Rime retained less than 6.45e-18 of their authored airborne column after 100 rotations; maintaining it required +1.009e-9, +1.615e-9 and +2.019e-10 kg/m²/s. Cinder naturally reached 6.038 times its authored mean and required −2.929e-10 kg/m²/s. The paired diagnostic conserved total dust to 1.20e-13 and left every non-dust state bitwise identical. [Method and evidence](EnvironmentValidation/AerosolSupport.md) |
| Active-area haze support | All 27 calm-world cases met the global budget for 100 rotations, but 5.17% active coverage produced local columns up to 19.91 times the target. Even 95.17% coverage left inactive cells at 0.4–3.4% of target; global activation held every cell within 0.8%. Maximum inventory error was 6.13e-13. [Coverage experiment](EnvironmentValidation/AerosolCoverage.md) |
| Supported mixing range | Raising dust diffusivity from 800 to the 1.0e6 m²/s API cap reduced 50%-coverage RMS haze error, but final errors remained 13.7% on Meridian, 50.6% on Ferrum and 21.7% on Rime. Ferrum still ranged from 0.310 to 1.969 times target. All 18 century cases closed inventory within 1.27e-14. [Mixing sensitivity](EnvironmentValidation/AerosolMixing.md) |
| Particle residence sensitivity | With default 800 m²/s mixing and 50% source coverage, one-year residence still left RMS errors of 19.8%, 10.3% and 31.6%. Ten years was the first tested residence below 5% on all three worlds, while local peaks remained up to 1.235 times target. All 21 cases closed inventory within 1.26e-14. [Residence sensitivity](EnvironmentValidation/AerosolResidence.md) |
| Particle-size feasibility | Across density 1,000–5,000 kg/m³ and viscosity 1.0e-5–2.0e-5 Pa s, the ten-year quiet-air inversion gave 0.287–1.026 µm on Meridian, 0.0109–0.0539 µm on Ferrum and 0.275–1.042 µm on Rime. All 72 inversions stayed below Reynolds 0.03684; two published slip fits differed by at most 1.448%. [Particle envelope](EnvironmentValidation/ParticleResidence.md) |
| Size-dependent extinction | Exact-sphere Mie calculations evaluated 144 residence/composition cases at 550 nm. For ten-year particles, mass extinction was 2.54–19.50 times the game coefficient on Meridian, 0.0168–1.016 on Ferrum and 2.315–17.310 on Rime. Twenty extra series orders changed extinction by at most 1.65e-10 relative. [Optical envelope](EnvironmentValidation/ParticleOptics.md) |
| Lognormal size modes | Across 144 ten-year distribution cases, width 2.0 reduced the number median to 15.0–18.6% of the matching monodisperse size. Meridian and Rime still remained at least 1.614 and 1.593 times the game coefficient. Maximum 384/512-point optical quadrature difference was 4.66e-4 relative. [Distribution sweep](EnvironmentValidation/ParticleDistribution.md) |
| Remote Unreal assets | Authenticated GitHub Actions downloaded all 122 canonical root LFS objects and matched pointer size and SHA-256, including all 75 historical missing paths. The mission and climate pointer inventories are identical. Remote re-upload is not required. [Hosted and local evidence](EnvironmentValidation/RemoteLFS.md) |

## G. Performance

On the updated 100-rotation Linux run, a default 15 s step averaged 20.88–25.98 µs per planet. Four medium globes occupied 494,912 bytes of host object/array capacity and used 111,360 bytes for serialized column doubles. Journal and engine overhead are additional. Full-column point samples averaged 0.27–0.32 µs. On an AMD EPYC 9V74 using GCC 14.2 at -O2, a separate paired test on 290 cells with face-integrated winds gave 21.94 µs per donor-cell step and 26.23 µs with dust limiting. A 32-panel surface-grazing path across 2,000 km took 10.75 µs median process CPU. Use this path as a selected-ray diagnostic. [Four-body run](EnvironmentValidation/century_replay.csv) · [Dust cost](EnvironmentValidation/dust_cost.csv) · [Sightline cost](EnvironmentValidation/optical_path_cost.csv)

These CPU measurements exclude the game thread scheduler, GPU and disk. Profile frame tails on target hardware with catch-up active before selecting a production quality setting.

## H. Gameplay integration

Source integrations include the root V cockpit/foot instrument, time-driven photosphere, directional light and fixed star field, global aerosol optics and normal checkpoint entry points. The equilibrium column remains in service for existing gameplay-critical pressure and flight calibration. The historical browser preview smoke passed. Surface flight, docking, UI layout, four-skid contact, transit, quantum guidance and cloud appearance in the actual game require a Windows build.

## I. Windows build

The updated driver requires six distinct case/phase/profile-matched restart records and an express-route run with both a successful engine report and six ordered route milestones. Ten host-side evidence-parser tests passed. The local Windows driver returned exit 2 on the Linux host, as designed. All 122 LFS-managed files under root Content were pointers in this checkout.

The Linux runner has a C++ compiler and Git LFS. It lacks the matching UE 5.8.4 Win64 editor, UHT, SDK, hydrated local payloads and graphics-equipped Windows session. No UE build, shader cook, package, pilot traversal or native journal restart result is claimed for this revision. However, authenticated [remote verification](EnvironmentValidation/RemoteLFS.md) downloaded and hash-checked all 122 required root assets, including the 75 previously reported missing. Their path/OID/size inventory is identical on this mission head. Remote object loss and owner re-upload are therefore cleared; the Windows host must hydrate them with `git lfs pull`, pass `git lfs fsck`, and then run the driver. The cook staging fix includes the shared solver sources. [WindowsAcceptance.md](../Tools/WeatherValidation/WindowsAcceptance.md) describes required tests, logs and failure behavior.

## J. Claude integration handoff

Use the documented typed adapter for PR #10 and the environment snapshot. The root environment owns simulated time and the persisted anchor-wind displacement; consume these directly in the visual component. Keep global Mie scaling attached to the area mean and draw only the residual haze locally. The existing cloud deck is authored. Integration trials against the recorded heads found textual conflicts with #10 (`SurveyWorld.cpp`) and #9 (`SurveyWorld.cpp` and `Config/DefaultGame.ini`). The #10 site floor in the implementation is terrain-relative. Sample at its actual placed floor and use only residual regional extinction there. Neither visual material has a dimensionless direct-beam-path input. Resolve against the current head, deliberately choose how the two cloud renderers share mineral opacity, cook #10's dynamic assets, and run the atmosphere suite in a packaged build. See [AtmosphereRenderingInterface.md](AtmosphereRenderingInterface.md).

## K. Remaining research and next acceptance

1. On a graphics-capable Windows UE 5.8.4 host, check out the exact combined candidate, run `git lfs pull --include="Content/**"` and `git lfs fsck`, and confirm all 122 root paths are binaries rather than pointer text. The official remote store has already verified every object; retain exact OID/HTTP evidence if hydration nevertheless fails. Then verify the full suite, six-phase Port/Field/Orbit restart and instrumented express-train journey. Fly from Meridian's surface through the 3–7 km deck toward the station using normal controls. Record calibration, lighting/cockpit agreement, docking and saves; identify camera-only evidence separately. Repeat with Claude's adapter and cooked materials on the exact combined revisions.
2. The [century aerosol budget](EnvironmentValidation/AerosolSupport.md) measures the signed transfer required to hold each authored global haze. The [active-area sweep](EnvironmentValidation/AerosolCoverage.md) shows that meeting this global budget with localized sources is insufficient. The [mixing sweep](EnvironmentValidation/AerosolMixing.md) rules out the full supported diffusivity range as a uniformity fix. The [residence sweep](EnvironmentValidation/AerosolResidence.md) finds that one year is still insufficient and that an uncalibrated ten-year value is the first tested case below 5% RMS on all three source worlds. The [particle envelope](EnvironmentValidation/ParticleResidence.md) maps that threshold to submicron particles on Meridian and Rime but ultrafine 11–54 nm particles on Ferrum. The [exact-sphere optical sweep](EnvironmentValidation/ParticleOptics.md) rejects the fixed 430 m²/kg coefficient and nominal universal 93/7 scale split across monodisperse sizes. The [lognormal sweep](EnvironmentValidation/ParticleDistribution.md) shows that width alone does not reconcile them. World building must now specify world-specific composition, modal mass fractions, sources/sinks and an acceptable local optical-depth range before a conservative multi-class gameplay experiment. Cinder separately needs a net sink. Ground nitrogen/CO₂ phase exchange alone supplies no airborne water cloud inventory.
3. The [first-rotation heat ledger](EnvironmentValidation/thermal_budget.csv) now closes the default four-body global thermal budget. A [manufactured regional heat wave](EnvironmentValidation/regional_heat.csv) now measures single-step zonal advection error (13.1–13.2% on the default grid). The [first-rotation terminator audit](EnvironmentValidation/day_night_heat.csv) measures signed day/night enthalpy transport in the evolving four-body reference at three resolutions. Ferrum exports air enthalpy from night to day in every one of [32 successive rotations on all three grids](EnvironmentValidation/ferrum_heat_series.csv). The component relative to the authored 310 K reference has the opposite sign. The manufactured tilted thermal trajectory now has an analytic reference. Equilibrated climate transport and unresolved mixing remain open. The global kernel can supply boundary data to a terrain-aware local dust model. The [Redbank host probe](EnvironmentValidation/redbank_plume.csv) validates the expedition’s existing walking-scale plume with evolving Ferrum wind. Its load/air/deposit reservoirs are closed locally. The [open-boundary experiment](EnvironmentValidation/redbank_exchange.csv) books incoming and outgoing dust to the cells containing the actual Redbank boundary faces; four resolutions exercise both distinct and shared parent cells. The [fresh-process mine replay](EnvironmentValidation/redbank_replay.csv) covers open-inventory gain and loss with the Ferrum parent globe. The inlet height now comes from the triangulated game terrain. [Matched-profile sensitivity](EnvironmentValidation/RedbankSensitivity.md) shows that effective capture depth dominates profile shape and terrain correction. A physical near-surface capture-depth model and native coupled journal still need validation before gameplay activation.
4. An upper prognostic layer, local terrain heating and adaptive regional refinement remain research items. The four-globe synchronous reference has predictable step cost. Introduce asynchronous or far-body scheduling only if a matched profiler trace justifies the additional replay complexity.

## L. Reproduction

From the repository root, use Python 3, a C++20 compiler and zlib development headers for the Linux host checks. NumPy, SciPy and Matplotlib are required for the independent oracle, exact-sphere optics and maps. The output directory in these examples is disposable.

```sh
python3 Tools/WeatherValidation/run.py /tmp/star-weather --rotations 10
python3 Tools/WeatherValidation/run.py /tmp/star-weather-stress --rotations 100 --ferrum-heat-series
python3 Tools/WeatherValidation/run.py /tmp/star-coverage --rotations 100 --aerosol-coverage
python3 Tools/WeatherValidation/run.py /tmp/star-mixing --rotations 100 --aerosol-mixing
python3 Tools/WeatherValidation/run.py /tmp/star-residence --rotations 100 --aerosol-residence
python3 Tools/WeatherValidation/run.py /tmp/star-particles --rotations 1 --particle-residence
python3 Tools/WeatherValidation/run.py /tmp/star-particle-optics --rotations 1 --particle-residence --particle-optics
python3 Tools/WeatherValidation/run.py /tmp/star-particle-distribution --rotations 1 --particle-residence --particle-distribution
python3 Tools/WeatherValidation/Checkpoint/run.py
python3 -B Tools/WeatherValidation/WindowsAcceptanceTest.py
python3 Tools/WeatherValidation/PlotTransportAccuracy.py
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
